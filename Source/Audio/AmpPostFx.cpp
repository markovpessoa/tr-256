#include "AmpPostFx.h"

#include <algorithm>
#include <cmath>

#include "MixSettings.h"

namespace tr256
{

namespace
{
    constexpr float pi = 3.14159265358979323846f;

    inline float rampValue (float start, float step, int sampleIndex) noexcept
    {
        return start + step * (float) (sampleIndex + 1);
    }
}

float AmpPostFx::readDelayed (const float* ring, int writeIndex, float delaySamples,
                              int size, int mask, int written) noexcept
{
    // The ring holds valid history from index 0..written-1. Allowing the
    // read as soon as floor(delaySamples) samples exist preserves fractional
    // delays (e.g. 260.0 ms at 44.1/48 kHz) without dropping the first echo.
    if (ring == nullptr || written < (int) std::floor (delaySamples))
        return 0.0f;

    // Keep the wrap-around arithmetic in double: at 131072 samples a float
    // cannot represent 131071.999 and would round to the stale last slot.
    double pos = (double) writeIndex - (double) delaySamples;

    if (pos < 0.0)
        pos += (double) size;

    const int i0 = ((int) std::floor (pos)) & mask;
    const int i1 = (i0 + 1) & mask;
    const float frac = (float) (pos - std::floor (pos));
    return ring[i0] + (ring[i1] - ring[i0]) * frac;
}

float AmpPostFx::chorusRateHz (float v) noexcept
{
    return chorusRateMinHz + clamp01 (v) * (chorusRateMaxHz - chorusRateMinHz);
}

float AmpPostFx::chorusDepthMs (float v) noexcept
{
    return clamp01 (v) * chorusDepthMaxMs;
}

float AmpPostFx::delayTimeMs (float v) noexcept
{
    return delayMinMs + clamp01 (v) * (delayMaxMs - delayMinMs);
}

float AmpPostFx::delayFeedbackGain (float v) noexcept
{
    return clamp01 (v) * delayFeedbackMax;
}

float AmpPostFx::delayToneHz (float v) noexcept
{
    return delayToneMinHz * std::pow (delayToneMaxHz / delayToneMinHz, clamp01 (v));
}

void AmpPostFx::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate > 1000.0 ? newSampleRate : 48000.0;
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
    chorusRateCurrent = 0.0f;
    chorusDepthCurrent = 0.0f;
    delayTimeCurrent = 0.0f;
    delayFeedbackCurrent = 0.0f;
    delayToneCurrent = 0.0f;
    paramsPrimed = false;
}

void AmpPostFx::process (const AmpPostFxSettings& settings,
                         float* left, float* right, int numSamples) noexcept
{
    if (numSamples <= 0 || left == nullptr || right == nullptr)
        return;

    const float sr = (float) sampleRate;
    const float targetChorus = settings.chorusOn ? clamp01 (settings.chorusMix) : 0.0f;
    const float targetDelay = settings.delayOn ? clamp01 (settings.delayMix) : 0.0f;

    if (targetChorus < 1.0e-4f && targetDelay < 1.0e-4f
        && chorusMixCurrent < 1.0e-4f && delayMixCurrent < 1.0e-4f)
    {
        reset();
        return;
    }

    // Delay buffers are fixed-size: keep the requested time inside the ring
    // (only matters at very high sample rates such as 192 kHz). Synced mode
    // drops the +60 ms right offset so both channels lock to the metronome.
    const float rightExtraMs = settings.delaySync ? 0.0f : delayRightExtraMs;
    const float bufferMaxMs = (float) ((double) (delayBufferSize - 16) * 1000.0 / sampleRate);
    const float maxBaseTimeMs = std::max (delayMinMs, bufferMaxMs - rightExtraMs);
    const float targetRateHz = chorusRateHz (settings.chorusRate);
    const float targetDepthMs = chorusDepthMs (settings.chorusDepth);
    const float requestedTimeMs = settings.delaySync
                                      ? delaySyncTimeMsFor (settings.delayDivision, settings.delayBpm)
                                      : delayTimeMs (settings.delayTime);
    const float targetTimeMs = std::clamp (requestedTimeMs,
                                           delayMinMs, maxBaseTimeMs);
    const float targetFeedback = delayFeedbackGain (settings.delayFeedback);
    const float targetToneHz = delayToneHz (settings.delayTone);

    if (! paramsPrimed)
    {
        // First block after reset/prepare starts on target values; only the
        // wet amounts ramp in from zero so enabling never clicks.
        chorusRateCurrent = targetRateHz;
        chorusDepthCurrent = targetDepthMs;
        delayTimeCurrent = targetTimeMs;
        delayFeedbackCurrent = targetFeedback;
        delayToneCurrent = targetToneHz;
        paramsPrimed = true;
    }

    const float startChorus = chorusMixCurrent;
    const float startDelay = delayMixCurrent;
    const float stepChorus = (targetChorus - startChorus) / (float) numSamples;
    const float stepDelay = (targetDelay - startDelay) / (float) numSamples;
    const float stepRate = (targetRateHz - chorusRateCurrent) / (float) numSamples;
    const float stepDepth = (targetDepthMs - chorusDepthCurrent) / (float) numSamples;
    const float stepTime = (targetTimeMs - delayTimeCurrent) / (float) numSamples;
    const float stepFeedback = (targetFeedback - delayFeedbackCurrent) / (float) numSamples;
    const float stepTone = (targetToneHz - delayToneCurrent) / (float) numSamples;

    const float chorusBaseSamples = std::min (chorusBaseMs * 0.001f * sr,
                                              (float) (chorusBufferSize - 256));
    const float chorusMaxDepthSamples = std::max (0.0f,
        std::min (chorusDepthMaxMs * 0.001f * sr,
                  (float) (chorusBufferSize - 128) - chorusBaseSamples));
    const float delayMaxSamples = (float) (delayBufferSize - 8);
    const float rightExtraSamples = rightExtraMs * 0.001f * sr;
    const bool chorusWasActive = chorusMixCurrent > 1.0e-5f;
    const bool delayWasActive = delayMixCurrent > 1.0e-5f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float chorusAmount = rampValue (startChorus, stepChorus, i);
        const float delayAmount = rampValue (startDelay, stepDelay, i);
        const float rateHz = rampValue (chorusRateCurrent, stepRate, i);
        const float depthMs = rampValue (chorusDepthCurrent, stepDepth, i);
        const float timeMs = rampValue (delayTimeCurrent, stepTime, i);
        const float feedbackGain = rampValue (delayFeedbackCurrent, stepFeedback, i);
        const float toneHz = rampValue (delayToneCurrent, stepTone, i);

        const float inL = left[i];
        const float inR = right[i];
        float yL = inL;
        float yR = inR;

        // ---- Chorus --------------------------------------------------------
        if (chorusAmount > 1.0e-5f || chorusWasActive)
        {
            const int cw = chorusWrite;
            chorusL[(size_t) cw] = inL;
            chorusR[(size_t) cw] = inR;

            const float depthSamples = std::min (depthMs * 0.001f * sr,
                                                 chorusMaxDepthSamples);
            const float modL = std::sin (chorusPhase);
            const float modR = std::sin (chorusPhase + 0.5f * pi);
            const float wetL = readDelayed (chorusL.data(), cw,
                                            chorusBaseSamples + depthSamples * modL,
                                            chorusBufferSize, chorusBufferMask, chorusWritten);
            const float wetR = readDelayed (chorusR.data(), cw,
                                            chorusBaseSamples + depthSamples * modR,
                                            chorusBufferSize, chorusBufferMask, chorusWritten);

            chorusPhase += (2.0f * pi * rateHz) / sr;

            if (chorusPhase >= 2.0f * pi)
                chorusPhase -= 2.0f * pi;

            chorusWrite = (cw + 1) & chorusBufferMask;

            if (chorusWritten < chorusBufferSize)
                ++chorusWritten;

            const float chorusDry = 1.0f - 0.35f * chorusAmount;
            const float chorusWet = 0.65f * chorusAmount;
            yL = inL * chorusDry + wetL * chorusWet;
            yR = inR * chorusDry + wetR * chorusWet;
        }
        else if (chorusWritten != 0)
        {
            chorusWrite = 0;
            chorusWritten = 0;
            chorusPhase = 0.0f;
        }

        // ---- Delay ---------------------------------------------------------
        if (delayAmount > 1.0e-5f || delayWasActive)
        {
            const int dw = delayWrite;
            const float baseSamples = std::min (timeMs * 0.001f * sr, delayMaxSamples);
            const float rightSamples = std::min (baseSamples + rightExtraSamples,
                                                 delayMaxSamples);
            const float echoL = readDelayed (delayL.data(), dw, baseSamples,
                                             delayBufferSize, delayBufferMask, delayWritten);
            const float echoR = readDelayed (delayR.data(), dw, rightSamples,
                                             delayBufferSize, delayBufferMask, delayWritten);

            const float lpCoeff = 1.0f - std::exp (-2.0f * pi * toneHz / sr);
            delayLpStateL += lpCoeff * (echoL - delayLpStateL);
            delayLpStateR += lpCoeff * (echoR - delayLpStateR);

            delayL[(size_t) dw] = yL + delayLpStateL * feedbackGain;
            delayR[(size_t) dw] = yR + delayLpStateR * feedbackGain;
            delayWrite = (dw + 1) & delayBufferMask;

            if (delayWritten < delayBufferSize)
                ++delayWritten;

            const float delayWet = 0.72f * delayAmount;
            yL += echoL * delayWet;
            yR += echoR * delayWet;
        }
        else if (delayWritten != 0)
        {
            delayWrite = 0;
            delayWritten = 0;
            delayLpStateL = 0.0f;
            delayLpStateR = 0.0f;
        }

        left[i] = yL;
        right[i] = yR;
    }

    chorusMixCurrent = targetChorus;
    delayMixCurrent = targetDelay;
    chorusRateCurrent = targetRateHz;
    chorusDepthCurrent = targetDepthMs;
    delayTimeCurrent = targetTimeMs;
    delayFeedbackCurrent = targetFeedback;
    delayToneCurrent = targetToneHz;
}

} // namespace tr256
