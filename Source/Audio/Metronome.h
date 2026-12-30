#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tr256
{

/**
    Sample-accurate metronome click generator (pure standard C++, no JUCE),
    designed to run inside the audio callback after the master limiter.

    Beats are aligned to the timeline: beat k falls at k * (60 / bpm) seconds
    from position 0, so the clicks stay in sync with the playhead across
    play/pause/seek/overdub. Every 4th beat (4/4) is accented with a higher,
    louder click. The clicks are only scheduled while the transport is playing
    or recording and the metronome is enabled; a click already sounding is
    allowed to finish its short envelope. Nothing is written to the track WAVs
    or to the exported mix.
*/
class Metronome final
{
public:
    static constexpr int beatsPerBar = 4;

    void prepare (double newSampleRate) noexcept;

    /** Silences any click in progress (called on device restart). */
    void reset() noexcept;

    /** Mixes the clicks for this block into left/right (clamped to +-1).
        blockStartSample is the timeline position (in samples) of sample 0 of
        this block; transportRunning is true only in PLAY/REC; volume (0..1)
        scales the click amplitude (0 = silent, 1 = full level). */
    void process (float* left, float* right, int numSamples,
                  std::int64_t blockStartSample,
                  bool transportRunning, bool enabled, float bpm,
                  float volume = 1.0f) noexcept;

private:
    struct Voice
    {
        bool active { false };
        float phase { 0.0f };
        float phaseDelta { 0.0f };
        float peakAmplitude { 0.0f };
        int elapsed { 0 };
        int totalSamples { 0 };
        int attackSamples { 1 };
        int releaseSamples { 1 };
    };

    void startVoice (bool accent, float volumeGain) noexcept;
    void renderVoice (float* left, float* right, int from, int to) noexcept;

    Voice voice;
    double sampleRate { 44100.0 };
};

} // namespace tr256
