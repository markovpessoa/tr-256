#pragma once

#include <array>

namespace tr256
{

/** Normalised post-amp FX controls (per channel, all 0..1 + enable flags). */
struct AmpPostFxSettings
{
    bool  chorusOn      { true };
    float chorusRate    { 0.07142857f }; // 0..1 -> 0.1..5.0 Hz (0.45 Hz)
    float chorusDepth   { 0.75f };      // 0..1 -> 0..6 ms (4.5 ms)
    float chorusMix     { 0.30f };      // 0..1 -> dry/wet blend
    bool  delayOn       { true };
    float delayTime     { 0.23809524f };// 0..1 -> 60..900 ms (260 ms; right +60 ms)
    bool  delaySync     { false };     // lock time to metronome BPM/division (same L/R)
    int   delayDivision { 3 };          // index into delaySyncDivisionInfo (3 = 1/8)
    float delayBpm      { 120.0f };     // metronome BPM used when delaySync is true
    float delayFeedback { 0.40f };      // 0..1 -> 0..0.9 (0.36)
    float delayTone     { 0.54406804f };// 0..1 -> 800..8000 Hz (2.8 kHz)
    float delayMix      { 0.20f };      // 0..1 -> dry/wet blend
};

/**
    Small post-amp effects rack block: stereo chorus followed by a stereo
    delay with damped feedback. Both effects have an independent enable flag
    and expose their main parameters (normalised 0..1 from the UI):

      Chorus: rate (0.1..5 Hz), depth (0..6 ms), mix.
              Modulated 12 ms delay, 90-degree L/R LFO phase.
      Delay:  time (60..900 ms; right channel +60 ms), feedback (0..0.9),
              tone (800..8000 Hz low-pass in the feedback path), mix.
              With delaySync enabled the delay time locks to the metronome
              BPM/note division (same time on L/R) instead of delayTime.

    Signal path (stereo in, stereo out, in-place safe):
      modulated short delay chorus (dry + wet blend) ->
      dual-tap delay (left/right times, low-passed feedback, dry + wet blend).

    All buffers are fixed-size members and reset() is O(1), so it is safe to
    call every block for idle tracks and from the real-time audio callback
    (no allocation, locks or virtual calls). Parameter changes and enable
    toggles are smoothed over each block to avoid clicks.
*/
class AmpPostFx final
{
public:
    static constexpr float chorusRateMinHz = 0.1f;
    static constexpr float chorusRateMaxHz = 5.0f;
    static constexpr float chorusDepthMaxMs = 6.0f;
    static constexpr float delayMinMs = 60.0f;
    static constexpr float delayMaxMs = 900.0f;
    static constexpr float delayFeedbackMax = 0.9f;
    static constexpr float delayToneMinHz = 800.0f;
    static constexpr float delayToneMaxHz = 8000.0f;
    static constexpr float delayRightExtraMs = 60.0f;
    static constexpr float chorusBaseMs = 12.0f;
    static constexpr float defaultChorusMix = 0.30f;
    static constexpr float defaultDelayMix = 0.20f;

    AmpPostFx() = default;

    /** Sets the processing sample rate and clears the filter state. */
    void prepare (double newSampleRate) noexcept;

    /** Clears the delay/chorus history and smoothed parameter state in O(1). */
    void reset() noexcept;

    /** Processes numSamples in place: left/right are the amp output buffers. */
    void process (const AmpPostFxSettings& settings,
                  float* left, float* right, int numSamples) noexcept;

private:
    static constexpr int chorusBufferSize = 8192;    // power of two
    static constexpr int chorusBufferMask = chorusBufferSize - 1;
    static constexpr int delayBufferSize = 131072;   // power of two (~2.7 s @ 48 kHz)
    static constexpr int delayBufferMask = delayBufferSize - 1;

    static float readDelayed (const float* ring, int writeIndex, float delaySamples,
                              int size, int mask, int written) noexcept;
    static float chorusRateHz (float v) noexcept;
    static float chorusDepthMs (float v) noexcept;
    static float delayTimeMs (float v) noexcept;
    static float delayFeedbackGain (float v) noexcept;
    static float delayToneHz (float v) noexcept;

    double sampleRate { 48000.0 };

    std::array<float, (size_t) chorusBufferSize> chorusL {};
    std::array<float, (size_t) chorusBufferSize> chorusR {};
    int chorusWrite { 0 };
    int chorusWritten { 0 };
    float chorusPhase { 0.0f };

    std::array<float, (size_t) delayBufferSize> delayL {};
    std::array<float, (size_t) delayBufferSize> delayR {};
    int delayWrite { 0 };
    int delayWritten { 0 };
    float delayLpStateL { 0.0f };
    float delayLpStateR { 0.0f };

    float chorusMixCurrent { 0.0f };
    float delayMixCurrent { 0.0f };
    float chorusRateCurrent { 0.0f };
    float chorusDepthCurrent { 0.0f };
    float delayTimeCurrent { 0.0f };
    float delayFeedbackCurrent { 0.0f };
    float delayToneCurrent { 0.0f };
    bool paramsPrimed { false };
};

} // namespace tr256
