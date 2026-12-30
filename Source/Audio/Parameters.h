#pragma once

#include <array>
#include <atomic>

#include "MixSettings.h"

namespace tr256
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
    std::atomic<int>   channelColour { 0 };
    std::atomic<bool>  ampInsert   { false };
    std::atomic<float> ampGain     { 0.45f };
    std::atomic<float> ampBass     { 0.5f };
    std::atomic<float> ampMid      { 0.5f };
    std::atomic<float> ampTreble   { 0.5f };
    std::atomic<float> ampPresence { 0.5f };
    std::atomic<float> ampMaster   { 0.6f };
    std::atomic<bool>  ampCab      { true };
    std::atomic<bool>  ampBypass   { false };
    std::atomic<int>   ampModel    { 0 };
    std::atomic<int>   ampInput    { 0 };
    std::atomic<bool>  ampChorusOn      { true };
    std::atomic<float> ampChorus        { 0.30f };
    std::atomic<float> ampChorusRate    { 0.07142857f };
    std::atomic<float> ampChorusDepth   { 0.75f };
    std::atomic<bool>  ampDelayOn       { true };
    std::atomic<float> ampDelay         { 0.20f };
    std::atomic<float> ampDelayTime     { 0.23809524f };
    std::atomic<bool>  ampDelaySync     { false };
    std::atomic<int>   ampDelayDivision { defaultAmpDelayDivision };
    std::atomic<float> ampDelayFeedback { 0.40f };
    std::atomic<float> ampDelayTone     { 0.54406804f };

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
        s.channelColour = channelColour.load (std::memory_order_relaxed);
        s.ampInsert   = ampInsert.load (std::memory_order_relaxed);
        s.ampGain     = ampGain.load (std::memory_order_relaxed);
        s.ampBass     = ampBass.load (std::memory_order_relaxed);
        s.ampMid      = ampMid.load (std::memory_order_relaxed);
        s.ampTreble   = ampTreble.load (std::memory_order_relaxed);
        s.ampPresence = ampPresence.load (std::memory_order_relaxed);
        s.ampMaster   = ampMaster.load (std::memory_order_relaxed);
        s.ampCab      = ampCab.load (std::memory_order_relaxed);
        s.ampBypass   = ampBypass.load (std::memory_order_relaxed);
        s.ampModel    = ampModel.load (std::memory_order_relaxed);
        s.ampInput    = ampInput.load (std::memory_order_relaxed);
        s.ampChorusOn      = ampChorusOn.load (std::memory_order_relaxed);
        s.ampChorus        = ampChorus.load (std::memory_order_relaxed);
        s.ampChorusRate    = ampChorusRate.load (std::memory_order_relaxed);
        s.ampChorusDepth   = ampChorusDepth.load (std::memory_order_relaxed);
        s.ampDelayOn       = ampDelayOn.load (std::memory_order_relaxed);
        s.ampDelay         = ampDelay.load (std::memory_order_relaxed);
        s.ampDelayTime     = ampDelayTime.load (std::memory_order_relaxed);
        s.ampDelaySync     = ampDelaySync.load (std::memory_order_relaxed);
        s.ampDelayDivision = ampDelayDivision.load (std::memory_order_relaxed);
        s.ampDelayFeedback = ampDelayFeedback.load (std::memory_order_relaxed);
        s.ampDelayTone     = ampDelayTone.load (std::memory_order_relaxed);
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
        channelColour.store (s.channelColour, std::memory_order_relaxed);
        ampInsert.store (s.ampInsert, std::memory_order_relaxed);
        ampGain.store (s.ampGain, std::memory_order_relaxed);
        ampBass.store (s.ampBass, std::memory_order_relaxed);
        ampMid.store (s.ampMid, std::memory_order_relaxed);
        ampTreble.store (s.ampTreble, std::memory_order_relaxed);
        ampPresence.store (s.ampPresence, std::memory_order_relaxed);
        ampMaster.store (s.ampMaster, std::memory_order_relaxed);
        ampCab.store (s.ampCab, std::memory_order_relaxed);
        ampBypass.store (s.ampBypass, std::memory_order_relaxed);
        ampModel.store (s.ampModel, std::memory_order_relaxed);
        ampInput.store (s.ampInput, std::memory_order_relaxed);
        ampChorusOn.store (s.ampChorusOn, std::memory_order_relaxed);
        ampChorus.store (s.ampChorus, std::memory_order_relaxed);
        ampChorusRate.store (s.ampChorusRate, std::memory_order_relaxed);
        ampChorusDepth.store (s.ampChorusDepth, std::memory_order_relaxed);
        ampDelayOn.store (s.ampDelayOn, std::memory_order_relaxed);
        ampDelay.store (s.ampDelay, std::memory_order_relaxed);
        ampDelayTime.store (s.ampDelayTime, std::memory_order_relaxed);
        ampDelaySync.store (s.ampDelaySync, std::memory_order_relaxed);
        ampDelayDivision.store (s.ampDelayDivision, std::memory_order_relaxed);
        ampDelayFeedback.store (s.ampDelayFeedback, std::memory_order_relaxed);
        ampDelayTone.store (s.ampDelayTone, std::memory_order_relaxed);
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

    // Global mix bypass: bypasses channel EQ/HPF/compressor, amp insert and
    // post-amp FX, reverb and master EQ/comp/sat/limiter while keeping faders,
    // pans, mutes/solos, input trim and clip gain. Session-only.
    std::atomic<bool>  mixBypass { false };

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

        s.reverb.level    = reverbLevel.load (std::memory_order_relaxed);
        s.reverb.time     = reverbTime.load (std::memory_order_relaxed);
        s.reverb.preDelay = reverbPreDelay.load (std::memory_order_relaxed);
        s.reverb.tone     = reverbTone.load (std::memory_order_relaxed);

        s.bypass = mixBypass.load (std::memory_order_relaxed);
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

        reverbLevel.store (s.reverb.level, std::memory_order_relaxed);
        reverbTime.store (s.reverb.time, std::memory_order_relaxed);
        reverbPreDelay.store (s.reverb.preDelay, std::memory_order_relaxed);
        reverbTone.store (s.reverb.tone, std::memory_order_relaxed);
    }
};

} // namespace tr256
