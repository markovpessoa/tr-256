#include "MixProcessor.h"

#include <cmath>

namespace tr256
{

namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;
    constexpr float sqrt2 = 1.4142135623730951f;

    inline float normalise (float value, float a0) noexcept
    {
        return std::abs (a0) > 1.0e-12f ? value / a0 : 0.0f;
    }

    inline double clampFrequency (double frequency, double sampleRate) noexcept
    {
        return juce::jlimit (10.0, sampleRate * 0.45, frequency);
    }

    inline float compressorCoeff (double milliseconds, double sampleRate) noexcept
    {
        const double samples = juce::jmax (1.0, milliseconds * 0.001 * sampleRate);
        return (float) (1.0 - std::exp (-1.0 / samples));
    }
}

// ---------------------------------------------------------------------------
// RBJ biquads (same curves as the single-track Tape Recorder)
// ---------------------------------------------------------------------------

void MixProcessor::setHighPass (Biquad& f, double frequency, double sampleRate) noexcept
{
    const double w0 = 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;
    const double cosw = std::cos (w0);
    const double sinw = std::sin (w0);
    const double alpha = sinw / (2.0 * 0.7071067811865476);
    const double a0 = 1.0 + alpha;

    f.set ((float) ((1.0 + cosw) * 0.5 / a0),
           (float) (-(1.0 + cosw) / a0),
           (float) ((1.0 + cosw) * 0.5 / a0),
           (float) (-2.0 * cosw / a0),
           (float) ((1.0 - alpha) / a0));
}

void MixProcessor::setLowShelf (Biquad& f, double frequency, double gainDb, double sampleRate) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;
    const double cosw = std::cos (w0);
    const double sinw = std::sin (w0);
    const double sqrtA = std::sqrt (A);
    const double alpha = sinw * 0.5 * std::sqrt (2.0);
    const double a0 = (A + 1.0) + (A - 1.0) * cosw + 2.0 * sqrtA * alpha;

    f.set (normalise ((float) (A * ((A + 1.0) - (A - 1.0) * cosw + 2.0 * sqrtA * alpha)), (float) a0),
           normalise ((float) (2.0 * A * ((A - 1.0) - (A + 1.0) * cosw)), (float) a0),
           normalise ((float) (A * ((A + 1.0) - (A - 1.0) * cosw - 2.0 * sqrtA * alpha)), (float) a0),
           normalise ((float) (-2.0 * ((A - 1.0) + (A + 1.0) * cosw)), (float) a0),
           normalise ((float) ((A + 1.0) + (A - 1.0) * cosw - 2.0 * sqrtA * alpha), (float) a0));
}

void MixProcessor::setMidBell (Biquad& f, double frequency, double gainDb, double sampleRate) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;
    const double cosw = std::cos (w0);
    const double sinw = std::sin (w0);
    const double alpha = sinw / (2.0 * 0.8);
    const double a0 = 1.0 + alpha / A;

    f.set (normalise ((float) (1.0 + alpha * A), (float) a0),
           normalise ((float) (-2.0 * cosw), (float) a0),
           normalise ((float) (1.0 - alpha * A), (float) a0),
           normalise ((float) (-2.0 * cosw), (float) a0),
           normalise ((float) (1.0 - alpha / A), (float) a0));
}

void MixProcessor::setHighShelf (Biquad& f, double frequency, double gainDb, double sampleRate) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;
    const double cosw = std::cos (w0);
    const double sinw = std::sin (w0);
    const double sqrtA = std::sqrt (A);
    const double alpha = sinw * 0.5 * std::sqrt (2.0);
    const double a0 = (A + 1.0) - (A - 1.0) * cosw + 2.0 * sqrtA * alpha;

    f.set (normalise ((float) (A * ((A + 1.0) + (A - 1.0) * cosw + 2.0 * sqrtA * alpha)), (float) a0),
           normalise ((float) (-2.0 * A * ((A - 1.0) + (A + 1.0) * cosw)), (float) a0),
           normalise ((float) (A * ((A + 1.0) + (A - 1.0) * cosw - 2.0 * sqrtA * alpha)), (float) a0),
           normalise ((float) (2.0 * ((A - 1.0) - (A + 1.0) * cosw)), (float) a0),
           normalise ((float) ((A + 1.0) - (A - 1.0) * cosw - 2.0 * sqrtA * alpha), (float) a0));
}

// ---------------------------------------------------------------------------
// Setup
// ---------------------------------------------------------------------------

void MixProcessor::prepare (double newSampleRate, int maximumBlockSize)
{
    sampleRate = newSampleRate > 1000.0 ? newSampleRate : 48000.0;
    maxBlock = juce::jmax (64, maximumBlockSize);

    busBuffer.setSize (2, maxBlock, false, true, false);
    sendBuffer.setSize (2, maxBlock, false, true, false);
    reverbBuffer.setSize (2, maxBlock, false, true, false);
    busBuffer.clear();
    sendBuffer.clear();
    reverbBuffer.clear();

    const int maxPreDelay = juce::jmax (2, (int) std::ceil (0.085 * sampleRate) + 2);
    preDelayBuffer.setSize (2, maxPreDelay, false, true, false);
    preDelayBuffer.clear();
    preDelayWriteIndex = 0;

    trackCompAttackCoeff = compressorCoeff (5.0, sampleRate);
    trackCompReleaseCoeff = compressorCoeff (250.0, sampleRate);
    masterCompAttackCoeff = compressorCoeff (5.0, sampleRate);
    masterCompReleaseCoeff = compressorCoeff (180.0, sampleRate);

    limiterCeiling = juce::Decibels::decibelsToGain (limiterCeilingDb);
    limiterReleaseCoeff = compressorCoeff (limiterReleaseMs, sampleRate);

    for (auto& d : trackDsp)
    {
        for (auto& channelFilters : d.filters)
            for (auto& f : channelFilters)
                f.reset();

        d.compGainDb = 0.0f;
        d.inputGain.reset (sampleRate, 0.02);
        d.gainL.reset (sampleRate, 0.02);
        d.gainR.reset (sampleRate, 0.02);
        d.send.reset (sampleRate, 0.02);
        d.inputGain.setCurrentAndTargetValue (0.0f);
        d.gainL.setCurrentAndTargetValue (0.0f);
        d.gainR.setCurrentAndTargetValue (0.0f);
        d.send.setCurrentAndTargetValue (0.0f);
    }

    for (auto& channelFilters : masterFilters)
        for (auto& f : channelFilters)
            f.reset();

    masterFader.reset (sampleRate, 0.02);
    masterFader.setCurrentAndTargetValue (0.0f);
    masterCompGainDb = 0.0f;
    limiterGain = 1.0f;

    reverb.setSampleRate (sampleRate);
    reverb.reset();

    for (auto& v : trackReductionDb) v.store (0.0f, std::memory_order_relaxed);
    for (auto& v : trackPeak) v.store (0.0f, std::memory_order_relaxed);
    masterReductionDb.store (0.0f, std::memory_order_relaxed);
    limiterReductionDb.store (0.0f, std::memory_order_relaxed);

    snapNext = true;
}

void MixProcessor::reset()
{
    for (auto& d : trackDsp)
    {
        for (auto& channelFilters : d.filters)
            for (auto& f : channelFilters)
                f.reset();

        d.compGainDb = 0.0f;
    }

    for (auto& channelFilters : masterFilters)
        for (auto& f : channelFilters)
            f.reset();

    masterCompGainDb = 0.0f;
    limiterGain = 1.0f;
    reverb.reset();
    preDelayBuffer.clear();
    preDelayWriteIndex = 0;
    busBuffer.clear();
    sendBuffer.clear();
    reverbBuffer.clear();
    snapNext = true;
}

void MixProcessor::updateTrackFilters (TrackDsp& d, const TrackSettings& s) noexcept
{
    if (s.highPass < 0.01f)
    {
        setIdentity (d.filters[0][0]);
        setIdentity (d.filters[1][0]);
    }
    else
    {
        const double hz = clampFrequency (highPassHzForKnob (s.highPass), sampleRate);
        setHighPass (d.filters[0][0], hz, sampleRate);
        setHighPass (d.filters[1][0], hz, sampleRate);
    }

    if (! s.eqEnabled)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            setIdentity (d.filters[ch][1]);
            setIdentity (d.filters[ch][2]);
            setIdentity (d.filters[ch][3]);
            d.filters[ch][1].reset();
            d.filters[ch][2].reset();
            d.filters[ch][3].reset();
        }
    }
    else
    {
        const double lowDb = eqDbForKnob (s.eqLow);
        const double midDb = eqDbForKnob (s.eqMid);
        const double highDb = eqDbForKnob (s.eqHigh);

        setLowShelf (d.filters[0][1], clampFrequency (eqLowShelfHz, sampleRate), lowDb, sampleRate);
        setLowShelf (d.filters[1][1], clampFrequency (eqLowShelfHz, sampleRate), lowDb, sampleRate);
        setMidBell (d.filters[0][2], clampFrequency (eqMidBellHz, sampleRate), midDb, sampleRate);
        setMidBell (d.filters[1][2], clampFrequency (eqMidBellHz, sampleRate), midDb, sampleRate);
        setHighShelf (d.filters[0][3], clampFrequency (eqHighShelfHz, sampleRate), highDb, sampleRate);
        setHighShelf (d.filters[1][3], clampFrequency (eqHighShelfHz, sampleRate), highDb, sampleRate);
    }
}

void MixProcessor::updateMasterFilters (const MasterSettings& m) noexcept
{
    const double lowDb = eqDbForKnob (m.eqLow);
    const double midDb = eqDbForKnob (m.eqMid);
    const double highDb = eqDbForKnob (m.eqHigh);

    for (int ch = 0; ch < 2; ++ch)
    {
        setLowShelf (masterFilters[ch][0], clampFrequency (eqLowShelfHz, sampleRate), lowDb, sampleRate);
        setMidBell (masterFilters[ch][1], clampFrequency (eqMidBellHz, sampleRate), midDb, sampleRate);
        setHighShelf (masterFilters[ch][2], clampFrequency (eqHighShelfHz, sampleRate), highDb, sampleRate);
    }
}

// ---------------------------------------------------------------------------
// Processing
// ---------------------------------------------------------------------------

void MixProcessor::processBlock (const MixSnapshot& snapshot,
                                 const float* const* trackLeft,
                                 const float* const* trackRight,
                                 float* outLeft, float* outRight,
                                 int numSamples) noexcept
{
    if (outLeft == nullptr || outRight == nullptr || numSamples <= 0)
        return;

    numSamples = juce::jmin (numSamples, maxBlock);

    if (numSamples <= 0 || busBuffer.getNumSamples() < numSamples)
        return;

    auto* busL = busBuffer.getWritePointer (0);
    auto* busR = busBuffer.getWritePointer (1);
    auto* sendL = sendBuffer.getWritePointer (0);
    auto* sendR = sendBuffer.getWritePointer (1);
    auto* wetL = reverbBuffer.getWritePointer (0);
    auto* wetR = reverbBuffer.getWritePointer (1);

    juce::FloatVectorOperations::clear (busL, numSamples);
    juce::FloatVectorOperations::clear (busR, numSamples);
    juce::FloatVectorOperations::clear (sendL, numSamples);
    juce::FloatVectorOperations::clear (sendR, numSamples);

    bool anySolo = false;

    for (int t = 0; t < numTracks; ++t)
        anySolo = anySolo || snapshot.tracks[t].solo;

    const bool bypass = snapshot.bypass;

    // ---- Per-track channel strips -----------------------------------------
    for (int t = 0; t < numTracks; ++t)
    {
        TrackDsp& d = trackDsp[t];
        const TrackSettings& s = snapshot.tracks[t];

        const bool audible = ! s.mute && (! anySolo || s.solo);
        const float inputTarget = inputGainForKnob (s.inputGain);
        const float fader = faderGainForValue (s.fader);
        const float angle = clamp01 (s.pan) * pi * 0.5f;
        // Amp insert (when active and not bypassed) is a mono insert
        // (dual-mono output): keep the mono-source pan law but pass L/R
        // separately so post-amp chorus/delay can widen. With the insert off
        // or fully bypassed the source keeps its natural stereo/mono law.
        const bool stereoSource = s.inputSource >= 2;
        const bool ampMonoOutput = s.ampInsert && ! s.ampBypass;
        const bool stereo = stereoSource && ! ampMonoOutput;
        const bool processStereo = stereoSource || ampMonoOutput;
        float targetL, targetR;

        if (stereo)
        {
            targetL = fader * juce::jmin (1.0f, std::cos (angle) * sqrt2);
            targetR = fader * juce::jmin (1.0f, std::sin (angle) * sqrt2);
        }
        else
        {
            targetL = fader * std::cos (angle);
            targetR = fader * std::sin (angle);
        }

        if (! audible)
        {
            targetL = 0.0f;
            targetR = 0.0f;
        }

        const float sendTarget = bypass ? 0.0f : clamp01 (s.reverbSend);

        if (snapNext)
        {
            d.inputGain.setCurrentAndTargetValue (inputTarget);
            d.gainL.setCurrentAndTargetValue (targetL);
            d.gainR.setCurrentAndTargetValue (targetR);
            d.send.setCurrentAndTargetValue (sendTarget);
        }
        else
        {
            d.inputGain.setTargetValue (inputTarget);
            d.gainL.setTargetValue (targetL);
            d.gainR.setTargetValue (targetR);
            d.send.setTargetValue (sendTarget);
        }

        updateTrackFilters (d, s);

        if (bypass)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int stage = 0; stage < 4; ++stage)
                    d.filters[ch][stage].reset();
        }

        const float threshold = compressorThresholdDbForKnob (s.compAmount);
        const float makeup = trackCompressorMakeupDb (threshold);

        const float* srcL = trackLeft != nullptr ? trackLeft[t] : nullptr;
        const float* srcR = trackRight != nullptr ? trackRight[t] : nullptr;

        auto& fL = d.filters[0];
        auto& fR = d.filters[1];
        const bool hpActive = s.highPass >= 0.01f;
        const bool eqActive = s.eqEnabled;

        float peak = 0.0f;
        float compGain = d.compGainDb;

        for (int i = 0; i < numSamples; ++i)
        {
            const float ig = d.inputGain.getNextValue();
            float xl = srcL != nullptr ? srcL[i] * ig : 0.0f;
            float xr = srcR != nullptr ? srcR[i] * ig : 0.0f;

            if (! bypass)
            {
                if (hpActive)
                {
                    xl = fL[0].process (xl);
                    xr = fR[0].process (xr);
                }

                if (eqActive)
                {
                    xl = fL[1].process (xl);
                    xl = fL[2].process (xl);
                    xl = fL[3].process (xl);
                    xr = fR[1].process (xr);
                    xr = fR[2].process (xr);
                    xr = fR[3].process (xr);
                }

                // Compressor (fixed 4:1, 5 ms attack, 250 ms release).
                const float detector = juce::jmax (std::abs (xl), std::abs (xr));
                const float levelDb = juce::Decibels::gainToDecibels (detector, -100.0f);
                float targetReduction = 0.0f;

                if (levelDb > threshold)
                    targetReduction = (threshold - levelDb) * 0.75f;

                const float coeff = targetReduction < compGain ? trackCompAttackCoeff
                                                               : trackCompReleaseCoeff;
                compGain += (targetReduction - compGain) * coeff;

                const float cg = juce::Decibels::decibelsToGain (compGain + makeup);
                xl *= cg;
                xr *= cg;
            }
            else
            {
                compGain = 0.0f;
            }

            const float gl = d.gainL.getNextValue();
            const float gr = d.gainR.getNextValue();
            const float sg = d.send.getNextValue();

            float yl, yr;

            if (processStereo)
            {
                yl = xl * gl;
                yr = xr * gr;
            }
            else
            {
                yl = xl * gl;
                yr = xl * gr;
            }

            busL[i] += yl;
            busR[i] += yr;
            sendL[i] += yl * sg;
            sendR[i] += yr * sg;

            const float mag = juce::jmax (std::abs (yl), std::abs (yr));

            if (mag > peak)
                peak = mag;
        }

        d.compGainDb = bypass ? 0.0f : compGain;
        // A muted (or solo-muted) channel is not audible: its compressor GR
        // meter stays at zero instead of following the silent channel strip.
        trackReductionDb[(size_t) t].store ((bypass || ! audible) ? 0.0f
                                                                : juce::jmax (0.0f, -compGain),
                                            std::memory_order_relaxed);
        const float heldPeak = trackPeak[(size_t) t].load (std::memory_order_relaxed) * 0.88f;
        trackPeak[(size_t) t].store (juce::jmax (peak, heldPeak), std::memory_order_relaxed);
    }

    // ---- Shared reverb return (pre-delay -> Freeverb -> return level) ------
    if (! bypass)
    {
        const auto& rv = snapshot.reverb;
        const int ringSize = preDelayBuffer.getNumSamples();
        const int preDelaySamples = juce::jlimit (1, ringSize - 1,
            (int) std::lround (reverbPreDelayMsForKnob (rv.preDelay) * 0.001 * sampleRate));

        auto* delayL = preDelayBuffer.getWritePointer (0);
        auto* delayR = preDelayBuffer.getWritePointer (1);
        int write = preDelayWriteIndex;

        for (int i = 0; i < numSamples; ++i)
        {
            int read = write - preDelaySamples;

            if (read < 0)
                read += ringSize;

            wetL[i] = delayL[read];
            wetR[i] = delayR[read];
            delayL[write] = sendL[i];
            delayR[write] = sendR[i];

            if (++write >= ringSize)
                write = 0;
        }

        preDelayWriteIndex = write;

        juce::Reverb::Parameters rp;
        rp.roomSize = reverbRoomSizeForTime (rv.time);
        rp.damping = reverbDampingForTone (rv.tone);
        rp.wetLevel = 1.0f / 3.0f;
        rp.dryLevel = 0.0f;
        rp.width = 1.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.processStereo (wetL, wetR, numSamples);

        const float returnGain = reverbReturnGainForKnob (rv.level);

        for (int i = 0; i < numSamples; ++i)
        {
            busL[i] += wetL[i] * returnGain;
            busR[i] += wetR[i] * returnGain;
        }
    }
    else
    {
        reverb.reset();
        preDelayBuffer.clear();
        preDelayWriteIndex = 0;
    }

    // ---- Master bus --------------------------------------------------------
    {
        const MasterSettings& m = snapshot.master;
        updateMasterFilters (m);

        const float threshold = compressorThresholdDbForKnob (m.compThreshold);
        const float makeup = masterMakeupDbForKnob (m.compMakeup);
        const float faderTarget = masterFaderGainForValue (m.fader);
        const float sat = clamp01 (m.saturation);
        const float drive = 1.0f + 4.0f * sat;
        satTanhDrive = std::tanh (drive);
        const float satBlend = sat;

        if (snapNext)
            masterFader.setCurrentAndTargetValue (faderTarget);
        else
            masterFader.setTargetValue (faderTarget);

        if (bypass)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int stage = 0; stage < 3; ++stage)
                    masterFilters[ch][stage].reset();

            masterCompGainDb = 0.0f;
            limiterGain = 1.0f;

            for (int i = 0; i < numSamples; ++i)
            {
                const float fg = masterFader.getNextValue();
                outLeft[i] = busL[i] * fg;
                outRight[i] = busR[i] * fg;
            }

            masterReductionDb.store (0.0f, std::memory_order_relaxed);
            limiterReductionDb.store (0.0f, std::memory_order_relaxed);
        }
        else
        {
            float compGain = masterCompGainDb;
            float limGain = limiterGain;

            for (int i = 0; i < numSamples; ++i)
            {
                float xl = busL[i];
                float xr = busR[i];

                // Master EQ: low shelf -> mid bell -> high shelf.
                for (int stage = 0; stage < 3; ++stage)
                {
                    xl = masterFilters[0][stage].process (xl);
                    xr = masterFilters[1][stage].process (xr);
                }

                // Master compressor (4:1, 5 ms attack, 180 ms release, manual makeup).
                const float detector = juce::jmax (std::abs (xl), std::abs (xr));
                const float levelDb = juce::Decibels::gainToDecibels (detector, -100.0f);
                float targetReduction = 0.0f;

                if (levelDb > threshold)
                    targetReduction = (threshold - levelDb) * 0.75f;

                const float coeff = targetReduction < compGain ? masterCompAttackCoeff
                                                               : masterCompReleaseCoeff;
                compGain += (targetReduction - compGain) * coeff;

                const float cg = juce::Decibels::decibelsToGain (compGain + makeup);
                xl *= cg;
                xr *= cg;

                // Tape saturation: blend of clean and normalized tanh drive.
                if (satBlend > 0.0005f)
                {
                    const float satL = std::tanh (xl * drive) / satTanhDrive;
                    const float satR = std::tanh (xr * drive) / satTanhDrive;
                    xl = xl * (1.0f - satBlend) + satL * satBlend;
                    xr = xr * (1.0f - satBlend) + satR * satBlend;
                }

                const float fg = masterFader.getNextValue();
                xl *= fg;
                xr *= fg;

                // Brickwall limiter (-0.1 dBFS, instant attack, 80 ms release).
                const float det = juce::jmax (std::abs (xl), std::abs (xr));
                const float targetGain = det > limiterCeiling ? limiterCeiling / det : 1.0f;

                if (targetGain < limGain)
                    limGain = targetGain;
                else
                    limGain += (targetGain - limGain) * limiterReleaseCoeff;

                outLeft[i] = xl * limGain;
                outRight[i] = xr * limGain;
            }

            masterCompGainDb = compGain;
            limiterGain = limGain;

            masterReductionDb.store (juce::jmax (0.0f, -compGain), std::memory_order_relaxed);
            limiterReductionDb.store (juce::jmax (0.0f,
                    -juce::Decibels::gainToDecibels (limGain, -100.0f)),
                std::memory_order_relaxed);
        }
    }

    snapNext = false;
}

} // namespace tr256
