#pragma once

#include <atomic>
#include <functional>

#include <juce_audio_formats/juce_audio_formats.h>

#include "MixProcessor.h"
#include "MixSettings.h"

namespace seis
{

class AudioEngine;

/**
    Offline mixdown of the six tracks through the same MixProcessor used for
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
                double rangeStartSeconds = 0.0, double rangeEndSeconds = 0.0);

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
    std::atomic<bool> exporting { false };
    std::atomic<float> progress { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixdownExporter)
};

} // namespace seis
