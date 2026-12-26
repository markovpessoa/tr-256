#include "Exporter.h"

#include <cmath>
#include <memory>

#include <juce_events/juce_events.h>

#include "AmpPostFx.h"
#include "AmpSim.h"
#include "AudioEngine.h"

namespace seis
{

namespace
{
    constexpr double exportFadeSeconds = 0.005;
}

MixdownExporter::MixdownExporter()
    : juce::Thread ("Seis mixdown export")
{
}

MixdownExporter::~MixdownExporter()
{
    signalThreadShouldExit();
    stopThread (8000);
    exporting.store (false, std::memory_order_relaxed);
}

bool MixdownExporter::begin (AudioEngine& engineToUse, const MixSnapshot& newSnapshot,
                             const juce::File& destination,
                             double rangeStartSeconds, double rangeEndSeconds)
{
    if (isThreadRunning() || exporting.load (std::memory_order_relaxed))
        return false;

    engine = &engineToUse;
    snapshot = newSnapshot;
    snapshot.clampToRanges();
    destinationFile = destination;
    const double projectTimeline = engineToUse.getTimelineLengthSeconds();
    sampleRate = engineToUse.getSampleRate();

    if (projectTimeline <= 0.0 || sampleRate <= 1000.0)
        return false;

    // IN/OUT trim: render only the audible range (0 / <= 0 mean start / end).
    const double start = juce::jlimit (0.0, projectTimeline, rangeStartSeconds);
    const double end = rangeEndSeconds > 0.0
                           ? juce::jlimit (start, projectTimeline, rangeEndSeconds)
                           : projectTimeline;

    if (end - start <= 0.001)
        return false;

    renderStartSeconds = start;
    timelineSeconds = end - start;

    progress.store (0.0f, std::memory_order_relaxed);
    exporting.store (true, std::memory_order_relaxed);

    if (! startThread())
    {
        exporting.store (false, std::memory_order_relaxed);
        return false;
    }

    return true;
}

void MixdownExporter::finish (Result result)
{
    exporting.store (false, std::memory_order_relaxed);

    if (auto callback = onFinished)
        juce::MessageManager::callAsync ([callback, result] { callback (result); });
}

void MixdownExporter::run()
{
    const juce::ScopedNoDenormals noDenormals;

    if (engine == nullptr)
    {
        finish ({ false, "Audio engine unavailable.", {} });
        return;
    }

    destinationFile.getParentDirectory().createDirectory();

    auto fileStream = std::make_unique<juce::FileOutputStream> (destinationFile);

    if (! fileStream->openedOk())
    {
        finish ({ false, "Could not create the export file.", destinationFile });
        return;
    }

    std::unique_ptr<juce::OutputStream> stream = std::move (fileStream);

    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}
                             .withSampleRate (sampleRate)
                             .withNumChannels (2)
                             .withBitsPerSample (24);

    auto writer = wav.createWriterFor (stream, options);

    if (writer == nullptr)
    {
        destinationFile.deleteFile();
        finish ({ false, "Could not create the output WAV.", destinationFile });
        return;
    }

    constexpr int blockSize = 1024;
    const auto totalSamples = juce::jmax ((juce::int64) 1, (juce::int64) std::llround (timelineSeconds * sampleRate));
    const auto fadeSamples = juce::jmax (1, (int) std::lround (exportFadeSeconds * sampleRate));

    MixProcessor processor;
    processor.prepare (sampleRate, blockSize);

    // Offline instances of the per-track amp insert. The source tracks stay
    // dry on disk; the amp is applied to the rendered copy exactly like live
    // playback before MixProcessor.
    std::array<AmpSim, numTracks> ampSims;
    for (auto& amp : ampSims)
        amp.prepare (sampleRate);

    // Post-amp chorus + delay instances (heap: the delay lines are ~0.6 MB
    // per track) applied after each amp model on the rendered copy.
    auto ampPostFx = std::make_unique<std::array<AmpPostFx, numTracks>>();
    for (auto& fx : *ampPostFx)
        fx.prepare (sampleRate);

    juce::AudioBuffer<float> ampMonoBuffer (1, blockSize);
    ampMonoBuffer.clear();
    auto* ampMono = ampMonoBuffer.getWritePointer (0);

    std::array<juce::AudioBuffer<float>, numTracks> trackBuffers;

    for (auto& buffer : trackBuffers)
        buffer.setSize (2, blockSize, false, true, false);

    float* srcL[numTracks];
    float* srcR[numTracks];

    for (int t = 0; t < numTracks; ++t)
    {
        srcL[t] = trackBuffers[(size_t) t].getWritePointer (0);
        srcR[t] = trackBuffers[(size_t) t].getWritePointer (1);
    }

    juce::AudioBuffer<float> outBuffer (2, blockSize);
    auto* outL = outBuffer.getWritePointer (0);
    auto* outR = outBuffer.getWritePointer (1);

    bool writeOk = true;
    juce::int64 position = 0;
    const auto renderStartSample = (juce::int64) std::llround (renderStartSeconds * sampleRate);

    while (position < totalSamples && ! threadShouldExit())
    {
        const int count = (int) juce::jmin ((juce::int64) blockSize, totalSamples - position);

        for (auto& buffer : trackBuffers)
            buffer.clear();

        engine->readTracksBlock (renderStartSample + position, srcL, srcR, count);

        for (int t = 0; t < numTracks; ++t)
        {
            const auto& s = snapshot.tracks[t];

            if (isAmpSource (s.inputSource) && ! s.ampBypass)
            {
                ampSims[(size_t) t].processStereoSum (
                    s.ampModel, s.ampCab,
                    s.ampGain, s.ampBass, s.ampMid, s.ampTreble,
                    s.ampPresence, s.ampMaster,
                    srcL[t], srcR[t], srcL[t], srcR[t], ampMono, count);

                (*ampPostFx)[(size_t) t].process (ampPostFxSettingsFor (s),
                                                   srcL[t], srcR[t], count);
            }
        }

        processor.processBlock (snapshot, srcL, srcR, outL, outR, count);

        for (int i = 0; i < count; ++i)
        {
            const auto index = position + i;
            float gain = 1.0f;

            if (index < (juce::int64) fadeSamples)
                gain = juce::jmin (gain, (float) (index + 1) / (float) fadeSamples);

            const auto remaining = totalSamples - index;

            if (remaining < (juce::int64) fadeSamples)
                gain = juce::jmin (gain, (float) juce::jmax ((juce::int64) 0, remaining) / (float) fadeSamples);

            if (gain < 1.0f)
            {
                outL[i] *= gain;
                outR[i] *= gain;
            }
        }

        if (! writer->writeFromAudioSampleBuffer (outBuffer, 0, count))
        {
            writeOk = false;
            break;
        }

        position += count;
        progress.store ((float) ((double) position / (double) totalSamples), std::memory_order_relaxed);
    }

    if (writeOk)
        writer->flush();

    writer.reset();

    if (threadShouldExit())
    {
        destinationFile.deleteFile();
        finish ({ false, "Export cancelled.", {} });
        return;
    }

    if (! writeOk || position < totalSamples)
    {
        destinationFile.deleteFile();
        finish ({ false, "Failed to write the export file.", {} });
        return;
    }

    progress.store (1.0f, std::memory_order_relaxed);
    finish ({ true, {}, destinationFile });
}

} // namespace seis
