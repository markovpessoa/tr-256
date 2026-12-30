#pragma once

#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

namespace tr256
{

/**
    Streams raw recording captures directly to 24-bit stereo WAV files.

    The audio callback only copies samples into a preallocated per-track SPSC
    ring buffer (no allocation, no file I/O). A background writer thread drains
    the rings to temporary WAV files in the project folder. At the end of the
    take the engine moves the temporary files into place and maps them
    read-only for playback, so recording memory stays bounded regardless of
    the take length.
*/
class StreamingRecorder final : private juce::Thread
{
public:
    struct Target
    {
        int track { -1 };
        int layer { 0 };
        juce::File destination;
        juce::int64 leadingSilenceFrames { 0 };
    };

    struct Result
    {
        int track { -1 };
        int layer { 0 };
        bool ok { false };
        juce::int64 capturedFrames { 0 };
        juce::int64 leadingSilenceFrames { 0 };
        juce::File destination;
        juce::File tempFile;
        juce::String error;
    };

    StreamingRecorder (double sampleRateToUse, std::vector<Target> targetsToRecord);
    ~StreamingRecorder() override;

    /** Opens all temporary files and starts the writer thread. */
    bool start (juce::String& error);

    /** Real-time safe. Appends frames to the track's ring; returns false when
        the ring was full and some frames had to be dropped. */
    bool pushBlock (int track, const float* left, const float* right, int numSamples) noexcept;

    bool hasOverflow() const noexcept { return overflow.load (std::memory_order_relaxed); }

    /** Finishes the take: drains every ring, closes the WAV files and returns
        the temporary files (not yet moved to their destinations). */
    bool finish (std::vector<Result>& results, juce::String& error);

    /** Stops immediately, closes files and deletes every temporary file. */
    void cancel() noexcept;

    int getSampleRate() const noexcept { return juce::jmax (1, (int) std::lround (sampleRate)); }

private:
    struct Slot
    {
        Target target;
        juce::AbstractFifo fifo;
        std::vector<float> ringL;
        std::vector<float> ringR;
        juce::File tempFile;
        std::unique_ptr<juce::OutputStream> stream;
        std::unique_ptr<juce::AudioFormatWriter> writer;
        std::atomic<bool> ok { true };
        juce::String error;
        juce::int64 capturedFrames { 0 };

        explicit Slot (Target targetToUse, int capacityFrames)
            : target (std::move (targetToUse)),
              fifo (capacityFrames),
              ringL ((size_t) capacityFrames, 0.0f),
              ringR ((size_t) capacityFrames, 0.0f)
        {
        }
    };

    void run() override;
    void closeWriters();
    bool writeLeadingSilence (Slot& slot, juce::AudioBuffer<float>& buffer);

    double sampleRate { 48000.0 };
    std::vector<std::unique_ptr<Slot>> slots;
    std::atomic<bool> finishRequested { false };
    std::atomic<bool> overflow { false };
    bool started { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StreamingRecorder)
};

} // namespace tr256
