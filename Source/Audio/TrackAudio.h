#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>

namespace tr256
{

/**
    Audio storage for one track layer.

    Two backing modes are supported:
    - RAM: fixed-size stereo float chunks (the audio thread never allocates and
      the message thread can grow the capacity ahead of the playhead).
    - Read-only memory-mapped PCM WAV: project WAVs are mapped from disk so
      long recordings do not consume RAM. Any mutating operation materializes
      the mapped content into RAM chunks first (copy-on-write).

    Each RAM chunk keeps 16384 samples per channel: [0, chunkSamples) is the
    left channel and [chunkSamples, 2*chunkSamples) the right one. Structural
    changes (clear / ensureCapacity / resample / load / materialize) must
    happen while the engine's structural lock is held and the audio callback is
    not touching the buffer.
*/
class TrackAudio
{
public:
    static constexpr int chunkSamples = 16384;
    static constexpr int maxChunks = 16384; // RAM fallback/edit limit (~93 min at 48 kHz)

    TrackAudio() { chunks.reserve (1024); }
    ~TrackAudio();

    /** Allocates zero-filled chunks without touching the track: lets the
        message thread do the expensive allocation outside the engine's audio
        lock so the callback never has to drop a block while buffers grow. */
    static std::vector<std::unique_ptr<float[]>> allocateZeroedChunks (int count);

    /** Appends chunks created by allocateZeroedChunks (fast, no allocation of
        the sample data; used under the engine's structural lock). */
    void appendChunks (std::vector<std::unique_ptr<float[]>>&& extra);

    /** Releases every chunk and any mapped file: the track becomes empty. */
    void clear();

    /** Grows the capacity (zero-filled chunks) without changing the length. */
    void ensureCapacity (juce::int64 samples);

    juce::int64 getCapacitySamples() const noexcept
    {
        if (mapped != nullptr)
            return ((getLengthSamples() + chunkSamples - 1) / chunkSamples) * chunkSamples;

        return (juce::int64) chunks.size() * (juce::int64) chunkSamples;
    }

    juce::int64 getLengthSamples() const noexcept
    {
        return lengthSamples.load (std::memory_order_relaxed);
    }

    void setLengthSamples (juce::int64 samples) noexcept
    {
        lengthSamples.store (juce::jmax ((juce::int64) 0, samples), std::memory_order_relaxed);
    }

    double getSampleRate() const noexcept { return sampleRate; }
    void setSampleRate (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 1000.0 ? newSampleRate : 48000.0;
    }

    double getDurationSeconds() const noexcept
    {
        return sampleRate > 0.0 ? (double) getLengthSamples() / sampleRate : 0.0;
    }

    bool hasAudio() const noexcept { return getLengthSamples() > 0; }

    /** True when the samples live in a read-only memory-mapped WAV file. */
    bool isFileBacked() const noexcept { return mapped != nullptr; }

    /** Mapped source file, or an empty File for RAM-backed audio. */
    juce::File getSourceFile() const noexcept;

    /** Maps a 16/24/32-bit PCM mono/stereo WAV at targetSampleRate instead of
        loading it into RAM. Returns false (leaving the track empty) when the
        file format or sample rate is not supported by the mapped path. */
    bool loadWavMapped (const juce::File& file, double targetSampleRate, juce::String& error);

    /** Real-time safe. Writes stereo samples starting at startSample, growing
        the visible length as needed. Returns how many samples fit in the
        already allocated capacity (0 when the buffer is full). */
    int writeBlock (juce::int64 startSample, const float* left, const float* right,
                    int numSamples) noexcept;

    /** Real-time safe. Copies stereo samples into dstL/dstR; samples outside
        [0, length) are written as silence. */
    void readBlock (juce::int64 startSample, float* dstL, float* dstR,
                    int numSamples) const noexcept;

    /** Zeros both channels in [startSample, endSample) without changing the
        buffer length (message thread, under the engine's structural lock). */
    void clearRange (juce::int64 startSample, juce::int64 endSample) noexcept;

    /** Linear-interpolation resample of the whole buffer (message thread). */
    void resampleTo (double newSampleRate);

    /** Replaces the content with a WAV file, converted to targetSampleRate.
        Mono files are duplicated to stereo. Uses the mapped path when the
        file is PCM and already at targetSampleRate. */
    bool loadWav (const juce::File& file, double targetSampleRate, juce::String& error);

    /** Peak magnitude (both channels) over [startSample, endSample), probing
        at most maxProbe evenly spaced frames. */
    float peakInRange (juce::int64 startSample, juce::int64 endSample, int maxProbe) const noexcept;

    /** Constant-time exchange of the contents with another buffer. */
    void swapWith (TrackAudio& other) noexcept
    {
        chunks.swap (other.chunks);
        mapped.swap (other.mapped);
        const auto mine = lengthSamples.exchange (other.lengthSamples.load (std::memory_order_relaxed),
                                                  std::memory_order_relaxed);
        other.lengthSamples.store (mine, std::memory_order_relaxed);
        std::swap (sampleRate, other.sampleRate);
    }

    /** Deep copy of the current audio (used by recording undo/redo snapshots).
        Mapped audio is shared read-only instead of being copied into RAM. */
    std::unique_ptr<TrackAudio> clone() const;

    /** Exact content comparison of the valid sample range (used to skip
        unnecessary audio restores/WAV rewrites during undo/redo). */
    bool contentEquals (const TrackAudio& other) const noexcept;

private:
    struct MappedWav;

    float* chunkPtr (int index) const noexcept { return chunks[(size_t) index].get(); }

    float sampleAt (int channel, juce::int64 index) const noexcept;
    void materializeMapped();

    std::vector<std::unique_ptr<float[]>> chunks;
    std::shared_ptr<MappedWav> mapped;
    std::atomic<juce::int64> lengthSamples { 0 };
    double sampleRate { 48000.0 };

    JUCE_DECLARE_NON_COPYABLE (TrackAudio)
};

} // namespace tr256
