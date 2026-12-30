#pragma once

#include <array>
#include <atomic>

#include <juce_audio_basics/juce_audio_basics.h>

#include "MixSettings.h"

namespace tr256
{

/**
    The complete 12-track mix engine: per-track channel strips (trim, high-pass,
    3-band EQ, compressor, pan, fader, reverb send) summed into a master bus
    with global EQ, compressor, tape saturation, master fader, limiter and a
    shared reverb return.

    The same class runs on the audio thread (live monitoring) and on the
    export thread (offline mixdown), so the exported file is processed exactly
    like what is being heard. Everything is allocation-free after prepare().
*/
class MixProcessor
{
public:
    MixProcessor() = default;

    void prepare (double newSampleRate, int maximumBlockSize);
    void reset();

    /** Processes one block. trackLeft/trackRight hold numTracks pointers (may
        be null = silence). outLeft/outRight receive the processed master mix. */
    void processBlock (const MixSnapshot& snapshot,
                       const float* const* trackLeft,
                       const float* const* trackRight,
                       float* outLeft, float* outRight,
                       int numSamples) noexcept;

    float getTrackReductionDb (int track) const noexcept
    {
        return trackReductionDb[(size_t) track].load (std::memory_order_relaxed);
    }

    float getTrackPeak (int track) const noexcept
    {
        return trackPeak[(size_t) track].load (std::memory_order_relaxed);
    }

    float getMasterReductionDb() const noexcept
    {
        return masterReductionDb.load (std::memory_order_relaxed);
    }

    float getLimiterReductionDb() const noexcept
    {
        return limiterReductionDb.load (std::memory_order_relaxed);
    }

    static constexpr float limiterCeilingDb = -0.1f;
    static constexpr float limiterReleaseMs = 80.0f;

private:
    struct Biquad
    {
        float b0 { 1.0f }, b1 { 0.0f }, b2 { 0.0f }, a1 { 0.0f }, a2 { 0.0f };
        float x1 { 0.0f }, x2 { 0.0f }, y1 { 0.0f }, y2 { 0.0f };

        inline void set (float nb0, float nb1, float nb2, float na1, float na2) noexcept
        {
            b0 = nb0; b1 = nb1; b2 = nb2; a1 = na1; a2 = na2;
        }

        inline float process (float x) noexcept
        {
            const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x;
            y2 = y1; y1 = y;
            return y;
        }

        inline void reset() noexcept { x1 = x2 = y1 = y2 = 0.0f; }
    };

    struct TrackDsp
    {
        Biquad filters[2][4]; // 0 high-pass, 1 low shelf, 2 mid bell, 3 high shelf
        juce::SmoothedValue<float> inputGain;
        juce::SmoothedValue<float> gainL;
        juce::SmoothedValue<float> gainR;
        juce::SmoothedValue<float> send;
        float compGainDb { 0.0f };
    };

    static void setIdentity (Biquad& f) noexcept { f.set (1.0f, 0.0f, 0.0f, 0.0f, 0.0f); }
    static void setHighPass (Biquad& f, double frequency, double sampleRate) noexcept;
    static void setLowShelf (Biquad& f, double frequency, double gainDb, double sampleRate) noexcept;
    static void setMidBell (Biquad& f, double frequency, double gainDb, double sampleRate) noexcept;
    static void setHighShelf (Biquad& f, double frequency, double gainDb, double sampleRate) noexcept;

    void updateTrackFilters (TrackDsp& d, const TrackSettings& s) noexcept;
    void updateMasterFilters (const MasterSettings& m) noexcept;

    double sampleRate { 48000.0 };
    int maxBlock { 0 };

    TrackDsp trackDsp[numTracks];
    Biquad masterFilters[2][3]; // low shelf, mid bell, high shelf
    juce::SmoothedValue<float> masterFader;

    float trackCompAttackCoeff { 0.0f };
    float trackCompReleaseCoeff { 0.0f };
    float masterCompAttackCoeff { 0.0f };
    float masterCompReleaseCoeff { 0.0f };
    float masterCompGainDb { 0.0f };
    float limiterGain { 1.0f };
    float limiterCeiling { 0.9885f };
    float limiterReleaseCoeff { 0.0f };
    float satTanhDrive { 1.0f };

    juce::Reverb reverb;
    juce::AudioBuffer<float> preDelayBuffer;
    int preDelayWriteIndex { 0 };
    juce::AudioBuffer<float> busBuffer;    // 2 x maxBlock (master bus)
    juce::AudioBuffer<float> sendBuffer;   // 2 x maxBlock (reverb send)
    juce::AudioBuffer<float> reverbBuffer; // 2 x maxBlock (wet)

    bool snapNext { true };

    std::array<std::atomic<float>, numTracks> trackReductionDb {};
    std::array<std::atomic<float>, numTracks> trackPeak {};
    std::atomic<float> masterReductionDb { 0.0f };
    std::atomic<float> limiterReductionDb { 0.0f };

    JUCE_DECLARE_NON_COPYABLE (MixProcessor)
};

} // namespace tr256
