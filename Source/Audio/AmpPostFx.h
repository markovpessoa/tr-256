#pragma once

#include <array>

namespace seis
{

/**
    Small post-amp effects block: stereo chorus followed by a stereo delay
    with damped feedback.

    Signal path (stereo in, stereo out, in-place safe):
      modulated short delay chorus (two LFO phases, dry + wet blend) ->
      dual-tap delay (left/right times, low-passed feedback, dry + wet blend).

    Only the two mix controls (normalised 0..1; 0 = off) are exposed. Delay
    and modulation times are fixed. All buffers are fixed-size members and
    reset() is O(1), so it is safe to call every block for idle tracks and
    from the real-time audio callback (no allocation, locks or virtual calls).
*/
class AmpPostFx final
{
public:
    static constexpr float defaultChorusMix = 0.30f;
    static constexpr float defaultDelayMix = 0.20f;

    AmpPostFx() = default;

    /** Sets the processing sample rate, rebuilds coefficients and resets. */
    void prepare (double newSampleRate) noexcept;

    /** Clears the delay/chorus history and smoothed mix state in O(1). */
    void reset() noexcept;

    /** Processes numSamples in place: left/right are the amp output buffers.
        chorusMix / delayMix are normalised 0..1 (0 disables that effect). */
    void process (float chorusMix, float delayMix,
                  float* left, float* right, int numSamples) noexcept;

private:
    static constexpr int chorusBufferSize = 8192;   // power of two
    static constexpr int chorusBufferMask = chorusBufferSize - 1;
    static constexpr int delayBufferSize = 65536;   // power of two
    static constexpr int delayBufferMask = delayBufferSize - 1;

    static float readDelayed (const float* ring, int writeIndex, float delaySamples,
                              int size, int mask, int written) noexcept;

    double sampleRate { 48000.0 };

    std::array<float, (size_t) chorusBufferSize> chorusL {};
    std::array<float, (size_t) chorusBufferSize> chorusR {};
    int chorusWrite { 0 };
    int chorusWritten { 0 };
    float chorusPhase { 0.0f };
    float chorusPhaseIncrement { 0.0f };
    float chorusBaseSamples { 0.0f };
    float chorusDepthSamples { 0.0f };

    std::array<float, (size_t) delayBufferSize> delayL {};
    std::array<float, (size_t) delayBufferSize> delayR {};
    int delayWrite { 0 };
    int delayWritten { 0 };
    float delaySamplesL { 0.0f };
    float delaySamplesR { 0.0f };
    float delayFeedbackGain { 0.36f };
    float delayLpCoeff { 0.0f };
    float delayLpStateL { 0.0f };
    float delayLpStateR { 0.0f };

    float chorusMixCurrent { 0.0f };
    float delayMixCurrent { 0.0f };
};

} // namespace seis
