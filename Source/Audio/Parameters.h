#pragma once

#include <array>
#include <atomic>

#include "MixSettings.h"

namespace seis
{

/**
    Lock-free parameter block shared by the UI and the audio engine.

    The UI writes atomics from the message thread; the audio callback reads a
    snapshot once per block. No locks, allocations or virtual calls happen on
    the real-time path. The raw track WAVs are captured before the track
    controls (non-destructive), exactly like the single-track Tape Recorder.
*/
struct TrackParameters
{
    std::atomic<float> inputGain  { 0.5f };
    std::atomic<float> highPass   { 0.0f };
    std::atomic<float> eqHigh     { 0.5f };
    std::atomic<float> eqMid      { 0.5f };
    std::atomic<float> eqLow      { 0.5f };
    std::atomic<float> compAmount { 0.3f };
    std::atomic<float> reverbSend { 0.2f };
    std::atomic<float> pan        { 0.5f };
    std::atomic<float> fader      { 0.7f };
    std::atomic<bool>  eqEnabled  { true };
    std::atomic<bool>  mute       { false };
    std::atomic<bool>  solo       { false };
    std::atomic<bool>  armed      { false };
    std::atomic<int>   inputSource { 0 };

    TrackSettings snapshot() const noexcept
    {
        TrackSettings s;
        s.inputGain  = inputGain.load (std::memory_order_relaxed);
        s.highPass   = highPass.load (std::memory_order_relaxed);
        s.eqHigh     = eqHigh.load (std::memory_order_relaxed);
        s.eqMid      = eqMid.load (std::memory_order_relaxed);
        s.eqLow      = eqLow.load (std::memory_order_relaxed);
        s.compAmount = compAmount.load (std::memory_order_relaxed);
        s.reverbSend = reverbSend.load (std::memory_order_relaxed);
        s.pan        = pan.load (std::memory_order_relaxed);
        s.fader      = fader.load (std::memory_order_relaxed);
        s.eqEnabled  = eqEnabled.load (std::memory_order_relaxed);
        s.mute       = mute.load (std::memory_order_relaxed);
        s.solo       = solo.load (std::memory_order_relaxed);
        s.armed      = armed.load (std::memory_order_relaxed);
        s.inputSource = inputSource.load (std::memory_order_relaxed);
        s.clampToRanges();
        return s;
    }

    void apply (const TrackSettings& in) noexcept
    {
        TrackSettings s = in;
        s.clampToRanges();
        inputGain.store (s.inputGain, std::memory_order_relaxed);
        highPass.store (s.highPass, std::memory_order_relaxed);
        eqHigh.store (s.eqHigh, std::memory_order_relaxed);
        eqMid.store (s.eqMid, std::memory_order_relaxed);
        eqLow.store (s.eqLow, std::memory_order_relaxed);
        compAmount.store (s.compAmount, std::memory_order_relaxed);
        reverbSend.store (s.reverbSend, std::memory_order_relaxed);
        pan.store (s.pan, std::memory_order_relaxed);
        fader.store (s.fader, std::memory_order_relaxed);
        eqEnabled.store (s.eqEnabled, std::memory_order_relaxed);
        mute.store (s.mute, std::memory_order_relaxed);
        solo.store (s.solo, std::memory_order_relaxed);
        armed.store (s.armed, std::memory_order_relaxed);
        inputSource.store (s.inputSource, std::memory_order_relaxed);
    }

    void setArmed (bool shouldArm) noexcept { armed.store (shouldArm, std::memory_order_relaxed); }
};

struct Parameters
{
    std::array<TrackParameters, numTracks> tracks;

    // Master / reverb return controls (all normalised 0..1).
    std::atomic<float> masterEqHigh     { 0.5f };
    std::atomic<float> masterEqMid      { 0.5f };
    std::atomic<float> masterEqLow      { 0.5f };
    std::atomic<float> masterCompThresh { 0.3f };
    std::atomic<float> masterCompMakeup { 0.4f };
    std::atomic<float> masterSaturation { 0.35f };
    std::atomic<float> masterFader      { 0.72f };
    std::atomic<float> masterMonitorOut { monitorOutUnityValue };

    std::atomic<float> reverbLevel      { 0.4f };
    std::atomic<float> reverbTime       { 0.55f };
    std::atomic<float> reverbPreDelay   { 0.3f };
    std::atomic<float> reverbTone       { 0.6f };

    // Metronome (mixed after the limiter; never recorded or exported).
    std::atomic<bool>  metronomeEnabled { false };
    std::atomic<float> metronomeBpm     { 120.0f };
    std::atomic<float> metronomeVolume  { 0.8f };

    MixSnapshot snapshot() const noexcept
    {
        MixSnapshot s;

        for (int t = 0; t < numTracks; ++t)
            s.tracks[t] = tracks[(size_t) t].snapshot();

        s.master.eqHigh        = masterEqHigh.load (std::memory_order_relaxed);
        s.master.eqMid         = masterEqMid.load (std::memory_order_relaxed);
        s.master.eqLow         = masterEqLow.load (std::memory_order_relaxed);
        s.master.compThreshold = masterCompThresh.load (std::memory_order_relaxed);
        s.master.compMakeup    = masterCompMakeup.load (std::memory_order_relaxed);
        s.master.saturation    = masterSaturation.load (std::memory_order_relaxed);
        s.master.fader         = masterFader.load (std::memory_order_relaxed);
        s.master.monitorOut    = masterMonitorOut.load (std::memory_order_relaxed);

        s.reverb.level    = reverbLevel.load (std::memory_order_relaxed);
        s.reverb.time     = reverbTime.load (std::memory_order_relaxed);
        s.reverb.preDelay = reverbPreDelay.load (std::memory_order_relaxed);
        s.reverb.tone     = reverbTone.load (std::memory_order_relaxed);

        s.clampToRanges();
        return s;
    }

    void apply (const MixSnapshot& in) noexcept
    {
        MixSnapshot s = in;
        s.clampToRanges();

        for (int t = 0; t < numTracks; ++t)
            tracks[(size_t) t].apply (s.tracks[t]);

        masterEqHigh.store (s.master.eqHigh, std::memory_order_relaxed);
        masterEqMid.store (s.master.eqMid, std::memory_order_relaxed);
        masterEqLow.store (s.master.eqLow, std::memory_order_relaxed);
        masterCompThresh.store (s.master.compThreshold, std::memory_order_relaxed);
        masterCompMakeup.store (s.master.compMakeup, std::memory_order_relaxed);
        masterSaturation.store (s.master.saturation, std::memory_order_relaxed);
        masterFader.store (s.master.fader, std::memory_order_relaxed);
        masterMonitorOut.store (s.master.monitorOut, std::memory_order_relaxed);

        reverbLevel.store (s.reverb.level, std::memory_order_relaxed);
        reverbTime.store (s.reverb.time, std::memory_order_relaxed);
        reverbPreDelay.store (s.reverb.preDelay, std::memory_order_relaxed);
        reverbTone.store (s.reverb.tone, std::memory_order_relaxed);
    }
};

} // namespace seis
