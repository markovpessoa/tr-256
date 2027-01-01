#pragma once

#include <algorithm>
#include <cmath>

#include "AmpPostFx.h"

namespace tr256
{

inline constexpr int numTracks = 12;
inline constexpr int tracksPerBank = 6; // channels shown on the console at once (1-6 / 7-12)
inline constexpr int numChannelBanks = numTracks / tracksPerBank;
inline constexpr int numChannelColours = 12; // predefined channel badge / clip colours

/** Recording source IDs. 0..2 hardware inputs, 3..10 virtual instruments.
    AMP is no longer a source: it is a per-channel insert (ampInsert) that can
    be enabled on any channel/source, including sampled instruments. The old
    AMP source 11 (and legacy model sources 11..14) is migrated on load. */
inline constexpr int numSourceOptions = 11;
inline constexpr int legacyAmpSource = 11;
inline constexpr int numAmpModels = 4;

// Metronome-synced delay note divisions (beat multiplier relative to a
// quarter note). The delay TIME knob selects one of these when SYNC is on.
inline constexpr int numDelaySyncDivisions = 8;
inline constexpr int defaultAmpDelayDivision = 3; // 1/8 note (~250 ms at 120 BPM)

struct DelaySyncDivisionInfo
{
    const char* name;
    float beats;
};

inline const DelaySyncDivisionInfo& delaySyncDivisionInfo (int index) noexcept
{
    static constexpr DelaySyncDivisionInfo divisions[(size_t) numDelaySyncDivisions] = {
        { "1/16",  0.25f },
        { "1/8T",  1.0f / 3.0f },
        { "1/16D", 0.375f },
        { "1/8",   0.5f },
        { "1/4T",  2.0f / 3.0f },
        { "1/8D",  0.75f },
        { "1/4",   1.0f },
        { "1/2",   2.0f }
    };
    return divisions[(size_t) std::clamp (index, 0, numDelaySyncDivisions - 1)];
}

inline const char* delaySyncDivisionName (int index) noexcept
{
    return delaySyncDivisionInfo (index).name;
}

inline float delaySyncTimeMsFor (int divisionIndex, float bpm) noexcept
{
    const float safeBpm = std::clamp (bpm, 30.0f, 300.0f);
    return (60000.0f / safeBpm) * delaySyncDivisionInfo (divisionIndex).beats;
}

inline int delaySyncDivisionIndexForNormalised (float v) noexcept
{
    return std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f)
                                          * (float) (numDelaySyncDivisions - 1)),
                       0, numDelaySyncDivisions - 1);
}

inline float delaySyncNormalisedForDivision (int index) noexcept
{
    return (float) std::clamp (index, 0, numDelaySyncDivisions - 1)
           / (float) (numDelaySyncDivisions - 1);
}

inline float clamp01 (float v) noexcept
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

/** Unity point of the track fader / MONITOR OUT taper:
    0.70710678 gives gain 1.0 (0 dB). The MONITOR OUT knob maps 0..1 to
    0..this value so its maximum is unity. GAIN OUT uses its own centred
    taper below (0 dB at 0.5). */
inline constexpr float unityFaderValue = 0.70710678f;
inline constexpr float monitorOutUnityValue = unityFaderValue;

/** GAIN OUT / master fader unity point: zero dB sits at the centre of the
    knob rotation; the lower half attenuates and the upper half boosts up to
    +12 dB at the top. */
inline constexpr float masterFaderUnityValue = 0.5f;

/**
    Normalised per-track controls (everything is 0..1, exactly like the
    positions of the knobs/faders on the panel). The mix engine maps them to
    gains, dB and Hz with the helpers below, so the .rec project stores the
    same values the UI shows.
*/
struct TrackSettings
{
    float inputGain  { 0.5f };   // 0.5 = 0 dB, 1.0 = +24 dB (trim, not printed)
    float highPass   { 0.0f };   // 0 = off, 0..1 -> 20..600 Hz
    float eqHigh     { 0.5f };   // 0.5 = 0 dB, 0..1 -> -15..+15 dB
    float eqMid      { 0.5f };
    float eqLow      { 0.5f };
    float compAmount { 0.3f };   // 0..1 -> limiar 0..-40 dB (ratio fixo 4:1)
    float reverbSend { 0.2f };   // 0..1 envio para o barramento de reverb
    float pan        { 0.5f };   // 0.5 = centro
    float fader      { 0.7f };   // 0.7 ~ unidade, 1.0 = +6 dB
    bool  eqEnabled  { true };   // EQ IN: 3-band HIGH/MID/LOW active (HPF separate)
    bool  mute       { false };
    bool  solo       { false };
    bool  armed      { false };
    int   inputSource { 0 };     // 0=IN1, 1=IN2, 2=IN1+2, 3=PIANO, 4=S.PIANO, 5=S.BASS, 6=KICK, 7=SNARE, 8=HI-HAT, 9=TOMS, 10=CYMBAL
    // Index into the 12 predefined channel colours (0..11). Used by the
    // number badge on the channel strip and by the Solo clip lanes.
    int   channelColour { 0 };

    // Per-channel amp simulator insert controls (normalised 0..1, stored per
    // track even while ampInsert is off so the amp settings are never lost).
    // ampInsert enables the amp chain on ANY source (hardware, synth or
    // sampled instruments): the raw capture stays dry and amp + cabinet +
    // post-amp FX are applied on monitoring, playback and export. ampModel
    // selects the type (0 CLEAN, 1 CRUNCH, 2 LEAD, 3 BASS).
    bool  ampInsert   { false };
    float ampGain     { 0.45f };
    float ampBass     { 0.5f };
    float ampMid      { 0.5f };
    float ampTreble   { 0.5f };
    float ampPresence { 0.5f };
    float ampMaster   { 0.6f };
    bool  ampCab      { true };  // legacy field kept true: cabinet is always part of the amp (bypass covers amp + cabinet)
    bool  ampBypass   { false }; // true = bypass amp + cabinet only (post-amp FX keep running)
    int   ampModel    { 0 };     // 0=CLEAN, 1=CRUNCH, 2=LEAD, 3=BASS
    int   ampInput    { 0 };     // 0 = IN1, 1 = IN2 (tuner monitor input; legacy AMP capture migration)
    // Post-amp FX after the amp model (raw capture stays dry; applied on
    // monitor, playback and export only). Each rack has its own enable toggle
    // and main parameters, all normalised 0..1.
    // Chorus: ampChorus = mix (default 0.30), ampChorusRate 0..1 -> 0.1..5 Hz
    // (0.0714 ~ 0.45 Hz), ampChorusDepth 0..1 -> 0..6 ms (0.75 = 4.5 ms).
    // Delay: ampDelay = mix (default 0.20), ampDelayTime 0..1 -> 60..900 ms
    // (0.2381 ~ 260 ms, right channel +60 ms), ampDelayFeedback 0..1 -> 0..0.9
    // (0.40 = 0.36), ampDelayTone 0..1 -> 800..8000 Hz feedback low-pass
    // (0.5441 ~ 2.8 kHz). With ampDelaySync on, the time locks to the global
    // metronome BPM using ampDelayDivision (delaySyncTimeMsFor; same L/R time)
    // and ampDelayTime is kept for when sync is turned off.
    bool  ampChorusOn       { true };
    float ampChorus         { 0.30f };
    float ampChorusRate     { 0.07142857f };
    float ampChorusDepth    { 0.75f };
    bool  ampDelayOn        { true };
    float ampDelay          { 0.20f };
    float ampDelayTime      { 0.23809524f };
    bool  ampDelaySync      { false };
    int   ampDelayDivision  { defaultAmpDelayDivision };
    float ampDelayFeedback  { 0.40f };
    float ampDelayTone      { 0.54406804f };

    void clampToRanges() noexcept
    {
        inputGain  = clamp01 (inputGain);
        highPass   = clamp01 (highPass);
        eqHigh     = clamp01 (eqHigh);
        eqMid      = clamp01 (eqMid);
        eqLow      = clamp01 (eqLow);
        compAmount = clamp01 (compAmount);
        reverbSend = clamp01 (reverbSend);
        pan        = clamp01 (pan);
        fader      = clamp01 (fader);
        inputSource = std::clamp (inputSource, 0, numSourceOptions - 1);
        channelColour = std::clamp (channelColour, 0, numChannelColours - 1);
        ampGain     = clamp01 (ampGain);
        ampBass     = clamp01 (ampBass);
        ampMid      = clamp01 (ampMid);
        ampTreble   = clamp01 (ampTreble);
        ampPresence = clamp01 (ampPresence);
        ampMaster   = clamp01 (ampMaster);
        ampModel    = std::clamp (ampModel, 0, numAmpModels - 1);
        ampInput    = std::clamp (ampInput, 0, 1);
        ampCab      = true; // cabinet no longer has a separate switch; BYPASS covers amp + cabinet
        ampChorus        = clamp01 (ampChorus);
        ampChorusRate    = clamp01 (ampChorusRate);
        ampChorusDepth   = clamp01 (ampChorusDepth);
        ampDelay         = clamp01 (ampDelay);
        ampDelayTime     = clamp01 (ampDelayTime);
        ampDelayDivision = std::clamp (ampDelayDivision, 0, numDelaySyncDivisions - 1);
        ampDelayFeedback = clamp01 (ampDelayFeedback);
        ampDelayTone     = clamp01 (ampDelayTone);
    }
};

/** Copies the per-channel post-amp FX controls into the DSP block input. */
inline AmpPostFxSettings ampPostFxSettingsFor (const TrackSettings& s,
                                               float metronomeBpm = 120.0f) noexcept
{
    AmpPostFxSettings fx;
    fx.chorusOn      = s.ampChorusOn;
    fx.chorusRate    = s.ampChorusRate;
    fx.chorusDepth   = s.ampChorusDepth;
    fx.chorusMix     = s.ampChorus;
    fx.delayOn       = s.ampDelayOn;
    fx.delayTime     = s.ampDelayTime;
    fx.delaySync     = s.ampDelaySync;
    fx.delayDivision = s.ampDelayDivision;
    fx.delayBpm      = std::clamp (metronomeBpm, 30.0f, 300.0f);
    fx.delayFeedback = s.ampDelayFeedback;
    fx.delayTone     = s.ampDelayTone;
    fx.delayMix      = s.ampDelay;
    return fx;
}

struct MasterSettings
{
    float eqHigh        { 0.5f };
    float eqMid         { 0.5f };
    float eqLow         { 0.5f };
    float compThreshold { 0.3f };  // 0..1 -> 0..-40 dB
    float compMakeup    { 0.4f };  // 0..1 -> 0..+12 dB
    float saturation    { 0.35f }; // 0..1 (0 = bypass)
    float fader         { 0.5f };  // GAIN OUT / master fader: 0 dB at centre (0.5), up to +12 dB at 1.0

    void clampToRanges() noexcept
    {
        eqHigh        = clamp01 (eqHigh);
        eqMid         = clamp01 (eqMid);
        eqLow         = clamp01 (eqLow);
        compThreshold = clamp01 (compThreshold);
        compMakeup    = clamp01 (compMakeup);
        saturation    = clamp01 (saturation);
        fader         = clamp01 (fader);
    }
};

struct ReverbSettings
{
    float level    { 0.4f };   // 0..1 -> retorno 0..1.2
    float time     { 0.55f };  // 0..1 -> tamanho
    float preDelay { 0.3f };   // 0..1 -> 0..80 ms
    float tone     { 0.6f };   // 0..1 -> 0 escuro .. 1 brilhante

    void clampToRanges() noexcept
    {
        level    = clamp01 (level);
        time     = clamp01 (time);
        preDelay = clamp01 (preDelay);
        tone     = clamp01 (tone);
    }
};

struct MixSnapshot
{
    TrackSettings tracks[numTracks];
    MasterSettings master;
    ReverbSettings reverb;
    /** Transient processing flag from Parameters::mixBypass: bypasses the
        channel/master processing chain while keeping faders, pans, mutes,
        solos, input trim and clip gain. Not part of Mix A/B snapshots. */
    bool bypass { false };

    void clampToRanges() noexcept
    {
        for (auto& t : tracks)
            t.clampToRanges();

        master.clampToRanges();
        reverb.clampToRanges();
    }
};

// ---- Mapping from the normalised UI values to physical values ---------------

/** 0..1 -> 0..10 knob, same taper as the Tape Recorder: linear below 5, then
    +4.8 dB per step, reaching +24 dB (~15.85x) at the top. 0.5 = unity. */
inline float inputGainForKnob (float u) noexcept
{
    const float k = clamp01 (u) * 10.0f;

    if (k <= 5.0f)
        return k * 0.2f;

    return std::pow (10.0f, (k - 5.0f) * 0.24f);
}

/** Fader taper: 2*v^2 so 0.707 is unity and 1.0 is +6 dB. */
inline float faderGainForValue (float v) noexcept
{
    v = clamp01 (v);
    return 2.0f * v * v;
}

/** MONITOR OUT gain: attenuation only, capped at unity (0 dB) so the monitor
    knob can never push the live output above the master limiter ceiling. */
inline float monitorOutGainForValue (float v) noexcept
{
    return std::min (1.0f, faderGainForValue (v));
}

/** GAIN OUT / master fader taper with 0 dB at the centre of the knob:
    below 0.5 attenuates quadratically down to silence; above 0.5 boosts up
    to +12 dB at the top. Track faders keep using faderGainForValue(). */
inline float masterFaderGainForValue (float v) noexcept
{
    v = clamp01 (v);

    if (v <= masterFaderUnityValue)
    {
        const float t = v / masterFaderUnityValue;
        return t * t;
    }

    const float t = (v - masterFaderUnityValue) / (1.0f - masterFaderUnityValue);
    return std::pow (10.0f, (t * 12.0f) / 20.0f);
}

/** Previous GAIN OUT taper (0 dB at 0.7071), used only to migrate older
    project files so their saved output gain is preserved on load. */
inline float legacyMasterFaderGainForValue (float v) noexcept
{
    v = clamp01 (v);

    if (v <= unityFaderValue)
        return faderGainForValue (v);

    const float t = (v - unityFaderValue) / (1.0f - unityFaderValue);
    return std::pow (10.0f, (t * 12.0f) / 20.0f);
}

/** Inverse of masterFaderGainForValue: linear gain -> centred knob value. */
inline float masterFaderValueForGain (float gain) noexcept
{
    if (gain <= 0.0f)
        return 0.0f;

    if (gain <= 1.0f)
        return masterFaderUnityValue * std::sqrt (gain);

    const float db = 20.0f * std::log10 (gain);
    return clamp01 (masterFaderUnityValue
                    + (1.0f - masterFaderUnityValue) * (db / 12.0f));
}

/** Knob position 0..1 -> stored monitorOut value (knob maximum = unity). */
inline float monitorOutParamForKnob (float knob) noexcept
{
    return clamp01 (knob) * monitorOutUnityValue;
}

/** Stored monitorOut value -> knob position 0..1 (legacy >unity clamps to max). */
inline float monitorOutKnobForParam (float value) noexcept
{
    return clamp01 (value / monitorOutUnityValue);
}

inline float eqDbForKnob (float u) noexcept
{
    return (clamp01 (u) - 0.5f) * 30.0f;
}

/** Fixed crossover points of the channel and master 3-band EQs. */
inline constexpr float eqLowShelfHz = 200.0f;
inline constexpr float eqMidBellHz = 1000.0f;
inline constexpr float eqHighShelfHz = 4000.0f;

inline float highPassHzForKnob (float u) noexcept
{
    return 20.0f + clamp01 (u) * 580.0f;
}

inline float compressorThresholdDbForKnob (float u) noexcept
{
    return -40.0f * clamp01 (u);
}

inline float masterMakeupDbForKnob (float u) noexcept
{
    return 12.0f * clamp01 (u);
}

/** Automatic makeup of the per-track compressor, following the amount. */
inline float trackCompressorMakeupDb (float thresholdDb) noexcept
{
    const float amountEquivalent = std::clamp ((-6.0f - thresholdDb) / 3.0f, 0.0f, 10.0f);
    return amountEquivalent * 0.35f;
}

inline float reverbReturnGainForKnob (float u) noexcept
{
    return clamp01 (u) * 1.2f;
}

inline float reverbPreDelayMsForKnob (float u) noexcept
{
    return clamp01 (u) * 80.0f;
}

/** JUCE Reverb damping: 0 = dark (high damping), 1 = bright (low damping). */
inline float reverbDampingForTone (float u) noexcept
{
    return 0.95f - clamp01 (u) * 0.85f;
}

inline float reverbRoomSizeForTime (float u) noexcept
{
    return clamp01 (u);
}

} // namespace tr256
