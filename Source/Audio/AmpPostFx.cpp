#include "AmpPostFx.h"

#include <algorithm>
#include <cmath>

namespace seis
{

namespace
{
    constexpr float pi = 3.14159265358979323846f;

    inline float clamp01 (float v) noexcept
    {
        return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
    }
}

float AmpPostFx::readDelayed (const float* ring, int writeIndex, float delaySamples,
                              int size, int mask, int written) noexcept
{
    if (ring == nullptr || written < (int) std::ceil (delaySamples))
        return 0.0f;

    float pos = (float) writeIndex - delaySamples;

    if (pos < 0.0f)
        pos += (float) size;

    const int i0 = std::clamp ((int) pos, 0, size - 1);
    const int i1 = (i0 + 1) & mask;
    const float frac = pos - std::floor (pos);
    return ring[i0] + (ring[i1] - ring[i0]) * frac;
}

void AmpPostFx::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate > 1000.0 ? newSampleRate : 48000.0;
    const float sr = (float) sampleRate;

    // Chorus: 12 ms base delay +-4.5 ms around 0.45 Hz.
    chorusBaseSamples = std::min (0.012f * sr, (float) (chorusBufferSize - 256));
    chorusDepthSamples = std::max (0.0f, std::min (0.0045f * sr,
                                                    (float) (chorusBufferSize - 128) - chorusBaseSamples));
    chorusPhaseIncrement = (2.0f * pi * 0.45f) / sr;

    // Delay: 260 ms left / 320 ms right with damped feedback.
    delaySamplesL = std::min (0.26f * sr, (float) (delayBufferSize - 8));
    delaySamplesR = std::min (0.32f * sr, (float) (delayBufferSize - 8));
    delayFeedbackGain = 0.36f;
    delayLpCoeff = 1.0f - std::exp (-2.0f * pi * 2800.0f / sr);

    reset();
}

void AmpPostFx::reset() noexcept
{
    // O(1): history validity is tracked by the written counters, so old
    // buffer contents are ignored until overwritten by fresh samples.
    chorusWrite = 0;
    chorusWritten = 0;
    chorusPhase = 0.0f;
    delayWrite = 0;
    delayWritten = 0;
    delayLpStateL = 0.0f;
    delayLpStateR = 0.0f;
    chorusMixCurrent = 0.0f;
    delayMixCurrent = 0.0f;
}

void AmpPostFx::process (float chorusMix, float delayMix,
                         float* left, float* right, int numSamples) noexcept
{
    if (numSamples <= 0 || left == nullptr || right == nullptr)
        return;

    const float targetChorus = clamp01 (chorusMix);
    const float targetDelay = clamp01 (delayMix);

    if (targetChorus < 1.0e-4f && targetDelay < 1.0e-4f
        && chorusMixCurrent < 1.0e-4f && delayMixCurrent < 1.0e-4f)
    {
        reset();
        return;
    }

    const float startChorus = chorusMixCurrent;
    const float startDelay = delayMixCurrent;
    const float stepChorus = (targetChorus - startChorus) / (float) numSamples;
    const float stepDelay = (targetDelay - startDelay) / (float) numSamples;

    for (int i = 0; i < numSamples; ++i)
    {
        const float chorusAmount = startChorus + stepChorus * (float) (i + 1);
        const float delayAmount = startDelay + stepDelay * (float) (i + 1);

        const float inL = left[i];
        const float inR = right[i];

        // ---- Chorus --------------------------------------------------------
        const int cw = chorusWrite;
        chorusL[(size_t) cw] = inL;
        chorusR[(size_t) cw] = inR;

        const float modL = std::sin (chorusPhase);
        const float modR = std::sin (chorusPhase + 0.5f * pi);
        const float wetL = readDelayed (chorusL.data(), cw,
                                        chorusBaseSamples + chorusDepthSamples * modL,
                                        chorusBufferSize, chorusBufferMask, chorusWritten);
        const float wetR = readDelayed (chorusR.data(), cw,
                                        chorusBaseSamples + chorusDepthSamples * modR,
                                        chorusBufferSize, chorusBufferMask, chorusWritten);

        chorusPhase += chorusPhaseIncrement;

        if (chorusPhase >= 2.0f * pi)
            chorusPhase -= 2.0f * pi;

        chorusWrite = (cw + 1) & chorusBufferMask;

        if (chorusWritten < chorusBufferSize)
            ++chorusWritten;

        const float chorusDry = 1.0f - 0.35f * chorusAmount;
        const float chorusWet = 0.65f * chorusAmount;
        float yL = inL * chorusDry + wetL * chorusWet;
        float yR = inR * chorusDry + wetR * chorusWet;

        // ---- Delay ---------------------------------------------------------
        const int dw = delayWrite;
        const float echoL = readDelayed (delayL.data(), dw, delaySamplesL,
                                         delayBufferSize, delayBufferMask, delayWritten);
        const float echoR = readDelayed (delayR.data(), dw, delaySamplesR,
                                         delayBufferSize, delayBufferMask, delayWritten);

        delayLpStateL += delayLpCoeff * (echoL - delayLpStateL);
        delayLpStateR += delayLpCoeff * (echoR - delayLpStateR);

        delayL[(size_t) dw] = yL + delayLpStateL * delayFeedbackGain;
        delayR[(size_t) dw] = yR + delayLpStateR * delayFeedbackGain;
        delayWrite = (dw + 1) & delayBufferMask;

        if (delayWritten < delayBufferSize)
            ++delayWritten;

        const float delayWet = 0.72f * delayAmount;
        yL += echoL * delayWet;
        yR += echoR * delayWet;

        left[i] = yL;
        right[i] = yR;
    }

    chorusMixCurrent = targetChorus;
    delayMixCurrent = targetDelay;
}

} // namespace seis
