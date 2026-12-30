#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>

#include "MixProcessor.h"
#include "MixSettings.h"

namespace tr256
{

class AudioEngine;

/**
    Offline mixdown of the twelve tracks through the same MixProcessor used for
    live monitoring. Runs on its own thread and writes a 24-bit stereo WAV
    (raw tracks are never modified). 5 ms fades at both ends of the range.
*/
class MixdownExporter final : public juce::Thread
{
public:
    struct Result
    {
        bool success { false };
        juce::String message;
        juce::File outputFile;
    };

    MixdownExporter();
    ~MixdownExporter() override;

    /** Renders the project timeline, or just [rangeStartSeconds, rangeEndSeconds]
        when the IN/OUT trim is set (end <= 0 means the timeline end). */
    bool begin (AudioEngine& engine, const MixSnapshot& snapshot, const juce::File& destination,
                double rangeStartSeconds = 0.0, double rangeEndSeconds = 0.0,
                float metronomeBpm = 120.0f);

    bool isExporting() const noexcept { return exporting.load (std::memory_order_relaxed); }
    float getProgress() const noexcept { return progress.load (std::memory_order_relaxed); }

    std::function<void (Result)> onFinished;

private:
    void run() override;
    void finish (Result result);

    AudioEngine* engine { nullptr };
    MixSnapshot snapshot;
    juce::File destinationFile;
    double timelineSeconds { 0.0 };
    double renderStartSeconds { 0.0 };
    double sampleRate { 48000.0 };
    float metronomeBpm { 120.0f };
    std::atomic<bool> exporting { false };
    std::atomic<float> progress { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixdownExporter)
};

/**
    Offline raw stem export: renders each of the twelve tracks exactly as stored
    in the timeline (clips/layers resolved, no EQ, compressor, amp/post-FX,
    fader, pan, reverb or master processing) to a 24-bit stereo WAV. Every
    stem uses the same full timeline length, zero-padded with silence when a
    track is shorter or empty. Runs on its own thread; destination files are
    written to temporary siblings first and moved into place only after all
    twelve stems are complete. Raw project WAVs are never modified.
*/
class StemExporter final : public juce::Thread
{
public:
    struct Result
    {
        bool success { false };
        juce::String message;
        std::vector<juce::File> outputFiles;
    };

    StemExporter();
    ~StemExporter() override;

    /** destinations[t] is the output WAV for track t (0..numTracks-1). */
    bool begin (AudioEngine& engine, const std::array<juce::File, numTracks>& destinations);

    bool isExporting() const noexcept { return exporting.load (std::memory_order_relaxed); }
    float getProgress() const noexcept { return progress.load (std::memory_order_relaxed); }

    std::function<void (Result)> onFinished;

private:
    void run() override;
    void finish (Result result);

    AudioEngine* engine { nullptr };
    std::array<juce::File, numTracks> destinationFiles;
    double timelineSeconds { 0.0 };
    double sampleRate { 48000.0 };
    std::atomic<bool> exporting { false };
    std::atomic<float> progress { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StemExporter)
};

} // namespace tr256
