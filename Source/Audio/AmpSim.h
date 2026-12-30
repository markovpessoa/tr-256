#pragma once

namespace tr256
{

/**
    Minimal real-time guitar/bass amp simulator.

    One instance lives per track and runs on the live input path when the
    insert (ampInsert; ampModel selects 0 CLEAN, 1 CRUNCH, 2 LEAD, 3 BASS,
    1 CRUNCH, 2 LEAD or 3 BASS. Raw input/track audio is captured dry; this
    DSP is applied to the monitoring copy, to playback and to the offline
    export mix (re-amping is non-destructive).

    Signal path (mono in, dual-mono out):
      input drive -> asymmetric tanh saturation -> DC blocker ->
      4-band tone stack (low shelf, mid peak, high shelf, presence) ->
      optional cabinet filter (2nd-order HP + 4th-order LP) -> master level.

    No allocation, locks, virtual calls or exceptions happen in process();
    coefficients are rebuilt once per audio block from the normalised 0..1
    controls. Bypass copies the raw input and resets the filter states.
*/
class AmpSim final
{
public:
    AmpSim() = default;

    /** Sets the processing sample rate and clears the filter state. */
    void prepare (double newSampleRate) noexcept;

    /** Clears every filter/delay state (audio callback or stopped audio). */
    void reset() noexcept;

    /** Renders numSamples of the selected mono input into outL/outR.
        modelIndex: 0 CLEAN, 1 CRUNCH, 2 LEAD, 3 BASS.
        gain/bass/mid/treble/presence/master are normalised 0..1. */
    void process (int modelIndex,
                  bool cabEnabled,
                  bool bypass,
                  float gain,
                  float bass,
                  float mid,
                  float treble,
                  float presence,
                  float master,
                  const float* input,
                  float* outL,
                  float* outR,
                  int numSamples) noexcept;

    /** Insert-mode helper: sums a stereo track buffer to mono in monoScratch
        and runs the amp into outL/outR (dual-mono output). inL/inR may alias
        outL/outR; monoScratch must hold numSamples floats. */
    void processStereoSum (int modelIndex,
                           bool cabEnabled,
                           float gain,
                           float bass,
                           float mid,
                           float treble,
                           float presence,
                           float master,
                           const float* inL,
                           const float* inR,
                           float* outL,
                           float* outR,
                           float* monoScratch,
                           int numSamples) noexcept;

    /** Human-readable model name ("CLEAN", "CRUNCH", "LEAD", "BASS"). */
    static const char* modelName (int modelIndex) noexcept;

private:
    struct Biquad
    {
        float b0 { 1.0f }, b1 { 0.0f }, b2 { 0.0f };
        float a1 { 0.0f }, a2 { 0.0f };
        float z1 { 0.0f }, z2 { 0.0f };

        inline float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void reset() noexcept { z1 = 0.0f; z2 = 0.0f; }

        void setLowShelf (double sampleRate, float frequency, float gainDb) noexcept;
        void setPeaking (double sampleRate, float frequency, float q, float gainDb) noexcept;
        void setHighShelf (double sampleRate, float frequency, float gainDb) noexcept;
        void setHighPass (double sampleRate, float frequency, float q) noexcept;
        void setLowPass (double sampleRate, float frequency, float q) noexcept;
    };

    void updateCoefficients (int modelIndex, float bass, float mid,
                             float treble, float presence) noexcept;

    double sampleRate { 48000.0 };
    Biquad lowShelf, midPeak, highShelf, presenceShelf;
    Biquad cabHighPass, cabLowPass1, cabLowPass2;
    float dcR { 0.998f };
    float dcX1 { 0.0f };
    float dcY1 { 0.0f };
};

} // namespace tr256
