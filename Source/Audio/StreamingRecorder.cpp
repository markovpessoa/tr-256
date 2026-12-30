#include "StreamingRecorder.h"

#include <algorithm>
#include <cmath>

namespace tr256
{

namespace
{
    constexpr int writerBlockFrames = 4096;
    constexpr double ringSeconds = 4.0;
}

StreamingRecorder::StreamingRecorder (double sampleRateToUse,
                                      std::vector<Target> targetsToRecord)
    : juce::Thread ("TR-256 stream recorder"),
      sampleRate (sampleRateToUse > 1000.0 ? sampleRateToUse : 48000.0)
{
    const int capacityFrames = juce::jmax (4096, (int) std::lround (ringSeconds * sampleRate));
    slots.reserve (targetsToRecord.size());

    for (auto& target : targetsToRecord)
        if (target.track >= 0 && target.destination != juce::File())
            slots.push_back (std::make_unique<Slot> (std::move (target), capacityFrames));
}

StreamingRecorder::~StreamingRecorder()
{
    cancel();
}

bool StreamingRecorder::start (juce::String& error)
{
    error.clear();

    if (started)
        return true;

    if (slots.empty())
    {
        error = "No recording targets";
        return false;
    }

    finishRequested.store (false, std::memory_order_relaxed);
    overflow.store (false, std::memory_order_relaxed);

    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}
                             .withSampleRate (sampleRate)
                             .withNumChannels (2)
                             .withBitsPerSample (24);

    for (auto& slotPtr : slots)
    {
        auto& slot = *slotPtr;
        slot.target.destination.getParentDirectory().createDirectory();
        slot.tempFile = slot.target.destination.getSiblingFile (
            slot.target.destination.getFileName() + ".recording");
        slot.tempFile.deleteFile();
        slot.capturedFrames = 0;
        slot.ok.store (true, std::memory_order_relaxed);
        slot.error.clear();

        auto fileStream = std::make_unique<juce::FileOutputStream> (slot.tempFile);

        if (! fileStream->openedOk())
        {
            error = "Could not create recording file: " + slot.tempFile.getFileName();
            closeWriters();
            cancel();
            return false;
        }

        slot.stream = std::move (fileStream);
        slot.writer = wav.createWriterFor (slot.stream, options);

        if (slot.writer == nullptr)
        {
            error = "Could not create WAV writer: " + slot.tempFile.getFileName();
            closeWriters();
            cancel();
            return false;
        }
    }

    started = true;

    if (! startThread())
    {
        started = false;
        error = "Could not start the recording writer";
        closeWriters();
        cancel();
        return false;
    }

    return true;
}

bool StreamingRecorder::pushBlock (int track, const float* left, const float* right,
                                   int numSamples) noexcept
{
    if (! started || numSamples <= 0 || left == nullptr || right == nullptr)
        return true;

    for (auto& slotPtr : slots)
    {
        auto& slot = *slotPtr;

        if (slot.target.track != track)
            continue;

        if (! slot.ok.load (std::memory_order_relaxed))
            return false;

        const int freeSpace = slot.fifo.getFreeSpace();
        const int count = juce::jmin (numSamples, freeSpace);

        if (count < numSamples)
            overflow.store (true, std::memory_order_relaxed);

        if (count > 0)
        {
            int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
            slot.fifo.prepareToWrite (count, start1, size1, start2, size2);

            if (size1 > 0)
            {
                std::copy (left, left + size1, slot.ringL.data() + start1);
                std::copy (right, right + size1, slot.ringR.data() + start1);
            }

            if (size2 > 0)
            {
                std::copy (left + size1, left + size1 + size2, slot.ringL.data() + start2);
                std::copy (right + size1, right + size1 + size2, slot.ringR.data() + start2);
            }

            slot.fifo.finishedWrite (size1 + size2);
        }

        return count == numSamples;
    }

    return true;
}

bool StreamingRecorder::writeLeadingSilence (Slot& slot, juce::AudioBuffer<float>& buffer)
{
    buffer.clear();
    auto* writer = slot.writer.get();
    auto remaining = slot.target.leadingSilenceFrames;

    while (remaining > 0 && ! threadShouldExit())
    {
        const int count = (int) juce::jmin ((juce::int64) buffer.getNumSamples(), remaining);

        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (buffer, 0, count))
        {
            slot.ok.store (false, std::memory_order_relaxed);
            slot.error = "Failed to write the leading silence for " + slot.target.destination.getFileName();
            return false;
        }

        remaining -= count;
    }

    return remaining <= 0;
}

void StreamingRecorder::run()
{
    juce::AudioBuffer<float> buffer (2, writerBlockFrames);
    buffer.clear();

    for (auto& slotPtr : slots)
    {
        if (threadShouldExit())
            break;

        auto& slot = *slotPtr;

        if (slot.target.leadingSilenceFrames > 0 && ! writeLeadingSilence (slot, buffer))
            break;
    }

    while (! threadShouldExit())
    {
        bool didWork = false;

        for (auto& slotPtr : slots)
        {
            auto& slot = *slotPtr;

            if (! slot.ok.load (std::memory_order_relaxed) || slot.writer == nullptr)
                continue;

            int ready = slot.fifo.getNumReady();

            while (ready > 0 && ! threadShouldExit())
            {
                const int count = juce::jmin (ready, writerBlockFrames);
                int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
                slot.fifo.prepareToRead (count, start1, size1, start2, size2);

                auto* dstL = buffer.getWritePointer (0);
                auto* dstR = buffer.getWritePointer (1);

                if (size1 > 0)
                {
                    std::copy (slot.ringL.data() + start1, slot.ringL.data() + start1 + size1, dstL);
                    std::copy (slot.ringR.data() + start1, slot.ringR.data() + start1 + size1, dstR);
                }

                if (size2 > 0)
                {
                    std::copy (slot.ringL.data() + start2, slot.ringL.data() + start2 + size2, dstL + size1);
                    std::copy (slot.ringR.data() + start2, slot.ringR.data() + start2 + size2, dstR + size1);
                }

                slot.fifo.finishedRead (size1 + size2);

                if (! slot.writer->writeFromAudioSampleBuffer (buffer, 0, size1 + size2))
                {
                    slot.ok.store (false, std::memory_order_relaxed);
                    slot.error = "Failed to write " + slot.target.destination.getFileName();
                    break;
                }

                slot.capturedFrames += size1 + size2;
                didWork = true;
                ready = slot.fifo.getNumReady();
            }
        }

        if (finishRequested.load (std::memory_order_acquire))
        {
            bool pending = false;

            for (auto& slotPtr : slots)
            {
                auto& slot = *slotPtr;

                if (slot.ok.load (std::memory_order_relaxed) && slot.fifo.getNumReady() > 0)
                {
                    pending = true;
                    break;
                }
            }

            if (! pending)
                break;
        }

        if (! didWork)
            wait (2);
    }

    closeWriters();
}

void StreamingRecorder::closeWriters()
{
    for (auto& slotPtr : slots)
    {
        auto& slot = *slotPtr;

        if (slot.writer != nullptr)
        {
            slot.writer->flush();
            slot.writer.reset();
        }

        slot.stream.reset();
    }
}

bool StreamingRecorder::finish (std::vector<Result>& results, juce::String& error)
{
    error.clear();
    results.clear();

    if (! started)
        return false;

    finishRequested.store (true, std::memory_order_release);
    waitForThreadToExit();

    started = false;
    bool anyOk = false;

    for (auto& slotPtr : slots)
    {
        auto& slot = *slotPtr;
        Result result;
        result.track = slot.target.track;
        result.layer = slot.target.layer;
        result.ok = slot.ok.load (std::memory_order_relaxed);
        result.capturedFrames = slot.capturedFrames;
        result.leadingSilenceFrames = slot.target.leadingSilenceFrames;
        result.destination = slot.target.destination;
        result.tempFile = slot.tempFile;
        slot.tempFile = juce::File(); // ownership passes to the caller's Result
        result.error = slot.error;

        if (! result.ok && error.isEmpty())
            error = result.error.isNotEmpty()
                        ? result.error
                        : ("Recording failed for " + slot.target.destination.getFileName());

        anyOk = anyOk || result.ok;
        results.push_back (std::move (result));
    }

    return anyOk && error.isEmpty();
}

void StreamingRecorder::cancel() noexcept
{
    if (started)
    {
        signalThreadShouldExit();
        waitForThreadToExit();
        started = false;
    }

    closeWriters();

    for (auto& slotPtr : slots)
    {
        auto& slot = *slotPtr;

        if (slot.tempFile != juce::File())
        {
            slot.tempFile.deleteFile();
            slot.tempFile = juce::File();
        }
    }
}

} // namespace tr256
