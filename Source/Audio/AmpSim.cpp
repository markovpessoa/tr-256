#include "AmpSim.h"

#include <algorithm>
#include <cmath>

namespace tr256
{

namespace
{
    constexpr float pi = 3.14159265358979323846f;

    inline float clamp01 (float v) noexcept
    {
        return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
    }

    inline float dbToGain (float db) noexcept
    {
        return std::pow (10.0f, db * 0.05f);
    }
}

const char* AmpSim::modelName (int modelIndex) noexcept
{
    static const char* names[4] = { "CLEAN", "CRUNCH", "LEAD", "BASS" };
    return names[std::clamp (modelIndex, 0, 3)];
}

void AmpSim::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate > 1000.0 ? newSampleRate : 48000.0;
    dcR = std::clamp (1.0f - (2.0f * pi * 15.0f) / (float) sampleRate, 0.99f, 0.9999f);
    reset();
}

void AmpSim::reset() noexcept
{
    lowShelf.reset();
    midPeak.reset();
    highShelf.reset();
    presenceShelf.reset();
    cabHighPass.reset();
    cabLowPass1.reset();
    cabLowPass2.reset();
    dcX1 = 0.0f;
    dcY1 = 0.0f;
}

// ---- Biquad coefficient builders (RBJ Audio EQ Cookbook) -------------------

void AmpSim::Biquad::setLowShelf (double sr, float frequency, float gainDb) noexcept
{
    const float A = std::pow (10.0f, gainDb / 40.0f);
    const float w0 = 2.0f * pi * frequency / (float) sr;
    const float cw = std::cos (w0);
    const float sw = std::sin (w0);
    const float alpha = sw * 0.5f * 1.41421356f; // shelf slope S = 1
    const float beta = 2.0f * std::sqrt (A) * alpha;

    const float a0 = (A + 1.0f) + (A - 1.0f) * cw + beta;
    b0 = A * ((A + 1.0f) - (A - 1.0f) * cw + beta) / a0;
    b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cw) / a0;
    b2 = A * ((A + 1.0f) - (A - 1.0f) * cw - beta) / a0;
    a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cw) / a0;
    a2 = ((A + 1.0f) + (A - 1.0f) * cw - beta) / a0;
}

void AmpSim::Biquad::setPeaking (double sr, float frequency, float q, float gainDb) noexcept
{
    const float A = std::pow (10.0f, gainDb / 40.0f);
    const float w0 = 2.0f * pi * frequency / (float) sr;
    const float cw = std::cos (w0);
    const float sw = std::sin (w0);
    const float alpha = sw / (2.0f * std::max (0.1f, q));

    const float a0 = 1.0f + alpha / A;
    b0 = (1.0f + alpha * A) / a0;
    b1 = (-2.0f * cw) / a0;
    b2 = (1.0f - alpha * A) / a0;
    a1 = (-2.0f * cw) / a0;
    a2 = (1.0f - alpha / A) / a0;
}

void AmpSim::Biquad::setHighShelf (double sr, float frequency, float gainDb) noexcept
{
    const float A = std::pow (10.0f, gainDb / 40.0f);
    const float w0 = 2.0f * pi * frequency / (float) sr;
    const float cw = std::cos (w0);
    const float sw = std::sin (w0);
    const float alpha = sw * 0.5f * 1.41421356f;
    const float beta = 2.0f * std::sqrt (A) * alpha;

    const float a0 = (A + 1.0f) - (A - 1.0f) * cw + beta;
    b0 = A * ((A + 1.0f) + (A - 1.0f) * cw + beta) / a0;
    b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cw) / a0;
    b2 = A * ((A + 1.0f) + (A - 1.0f) * cw - beta) / a0;
    a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cw) / a0;
    a2 = ((A + 1.0f) - (A - 1.0f) * cw - beta) / a0;
}

void AmpSim::Biquad::setHighPass (double sr, float frequency, float q) noexcept
{
    const float w0 = 2.0f * pi * frequency / (float) sr;
    const float cw = std::cos (w0);
    const float sw = std::sin (w0);
    const float alpha = sw / (2.0f * std::max (0.1f, q));
    const float a0 = 1.0f + alpha;

    b0 = ((1.0f + cw) * 0.5f) / a0;
    b1 = -(1.0f + cw) / a0;
    b2 = ((1.0f + cw) * 0.5f) / a0;
    a1 = (-2.0f * cw) / a0;
    a2 = (1.0f - alpha) / a0;
}

void AmpSim::Biquad::setLowPass (double sr, float frequency, float q) noexcept
{
    const float w0 = 2.0f * pi * frequency / (float) sr;
    const float cw = std::cos (w0);
    const float sw = std::sin (w0);
    const float alpha = sw / (2.0f * std::max (0.1f, q));
    const float a0 = 1.0f + alpha;

    b0 = ((1.0f - cw) * 0.5f) / a0;
    b1 = (1.0f - cw) / a0;
    b2 = ((1.0f - cw) * 0.5f) / a0;
    a1 = (-2.0f * cw) / a0;
    a2 = (1.0f - alpha) / a0;
}

void AmpSim::updateCoefficients (int modelIndex, float bass, float mid,
                                 float treble, float presence) noexcept
{
    const int model = std::clamp (modelIndex, 0, 3);
    const bool bassModel = model == 3;

    const float lowFreq = bassModel ? 100.0f : 120.0f;
    const float midFreq = bassModel ? 600.0f : (model == 2 ? 850.0f : 750.0f);
    const float highFreq = bassModel ? 2800.0f : 3200.0f;
    const float presenceFreq = bassModel ? 3600.0f : 4500.0f;

    // Mild model voicing: crunch/lead carry a built-in mid scoop, bass is
    // rounder; the MID knob still sweeps +/-12 dB around that voicing.
    const float midVoicingDb = model == 1 ? -1.5f : (model == 2 ? -3.0f : (bassModel ? -0.5f : 0.0f));

    lowShelf.setLowShelf (sampleRate, lowFreq, (clamp01 (bass) - 0.5f) * 24.0f);
    midPeak.setPeaking (sampleRate, midFreq, 0.85f,
                        (clamp01 (mid) - 0.5f) * 24.0f + midVoicingDb);
    highShelf.setHighShelf (sampleRate, highFreq, (clamp01 (treble) - 0.5f) * 24.0f);
    presenceShelf.setHighShelf (sampleRate, presenceFreq, (clamp01 (presence) - 0.5f) * 18.0f);

    const float cabHp = bassModel ? 45.0f : 85.0f;
    const float cabLp = model == 0 ? 5200.0f : (model == 1 ? 4500.0f
                                                 : (model == 2 ? 4200.0f : 3000.0f));
    cabHighPass.setHighPass (sampleRate, cabHp, 0.707f);
    cabLowPass1.setLowPass (sampleRate, cabLp, 0.707f);
    // Second LP stage steepens the cabinet roll-off to ~24 dB/oct.
    cabLowPass2.setLowPass (sampleRate, cabLp * 1.05f, 0.707f);
}

void AmpSim::process (int modelIndex,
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
                      int numSamples) noexcept
{
    if (numSamples <= 0 || input == nullptr || outL == nullptr || outR == nullptr)
        return;

    if (bypass)
    {
        reset();
        std::copy (input, input + numSamples, outL);
        std::copy (input, input + numSamples, outR);
        return;
    }

    const int model = std::clamp (modelIndex, 0, 3);
    updateCoefficients (model, bass, mid, treble, presence);

    // Model drive curves: CLEAN stays mostly linear until the gain is pushed,
    // CRUNCH/LEAD reach saturated levels much earlier, BASS stays rounder.
    static constexpr float baseDriveDb[4] = { -10.0f, -4.0f, 2.0f, -10.0f };
    static constexpr float driveRangeDb[4] = { 30.0f, 38.0f, 42.0f, 30.0f };
    static constexpr float asymmetry[4] = { 0.04f, 0.08f, 0.12f, 0.03f };
    static constexpr float outputTrim[4] = { 0.95f, 0.85f, 0.80f, 1.00f };

    const float drive = dbToGain (baseDriveDb[model] + clamp01 (gain) * driveRangeDb[model]);
    const float bias = asymmetry[model];
    const float biasOff = std::tanh (bias);
    const float masterGain = std::pow (clamp01 (master), 1.25f) * 1.65f * outputTrim[model];

    if (! cabEnabled)
    {
        // Keep the cabinet history near silence while off so toggling it back
        // on never replays stale audio.
        cabHighPass.reset();
        cabLowPass1.reset();
        cabLowPass2.reset();
    }

    for (int i = 0; i < numSamples; ++i)
    {
        float x = input[i] * drive;
        x = std::tanh (x + bias) - biasOff;

        // DC blocker (removes the offset introduced by the asymmetric clip).
        const float dc = x - dcX1 + dcR * dcY1;
        dcX1 = x;
        dcY1 = dc;

        float y = lowShelf.process (dc);
        y = midPeak.process (y);
        y = highShelf.process (y);
        y = presenceShelf.process (y);

        if (cabEnabled)
        {
            y = cabHighPass.process (y);
            y = cabLowPass1.process (y);
            y = cabLowPass2.process (y);
        }

        y *= masterGain;
        outL[i] = y;
        outR[i] = y;
    }
}

void AmpSim::processStereoSum (int modelIndex,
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
                               int numSamples) noexcept
{
    if (numSamples <= 0 || inL == nullptr || inR == nullptr
        || outL == nullptr || outR == nullptr || monoScratch == nullptr)
        return;

    for (int i = 0; i < numSamples; ++i)
        monoScratch[i] = 0.5f * (inL[i] + inR[i]);

    process (modelIndex, cabEnabled, false, gain, bass, mid, treble, presence, master,
             monoScratch, outL, outR, numSamples);
}

} // namespace tr256
