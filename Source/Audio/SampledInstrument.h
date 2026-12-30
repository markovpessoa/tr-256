#pragma once

#include <cstddef>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace tr256
{

/**
    Lightweight sample-based virtual instrument using juce::Synthesiser.

    Samples and their key/velocity zones come from compact embedded packs
    ("TR256PK1": header + table of FLAC blobs + zone table) generated from the
    CC-BY 3.0 Salamander Grand Piano V3 (FreePats FLAC edition), the CC0
    Finger Bass YR set and the drum WAVs in the workspace Drums folder. Each
    16-bit FLAC sample is decoded once, outside the audio callback, into a
    compact mono int16 array.

    Melodic mode (piano/bass) pitches by playback rate, uses cubic
    interpolation, velocity gain, a short attack fade, natural sample decay,
    sustain pedal (CC64 via Synthesiser) and a release fade on note-off.

    Drum modes use one-shot voices: Note Off never fades the hit, all zones
    matching note+velocity (velocity layers and round-robin takes) are chosen
    at random, and the hi-hat mode additionally chokes open-hat voices when a
    closed/pedal hi-hat note (GM 42/44) starts.

    Real-time safety: voices and sample storage are prepared before audio
    starts; renderNextBlock performs no allocation, locking or disk I/O.
*/
class SampledInstrument final
{
public:
    enum class Mode
    {
        melodic,
        drums,
        hiHat
    };

    explicit SampledInstrument (int numVoicesToUse = 16,
                                float outputGainToUse = 0.4f,
                                float velocityExponentToUse = 1.2f,
                                float releaseSecondsToUse = 0.2f,
                                float attackSecondsToUse = 0.002f,
                                bool allowFallbackOutsideRangeToUse = false,
                                Mode modeToUse = Mode::melodic);
    ~SampledInstrument();

    /** Loads all FLAC samples and zones from an embedded pack (message thread,
        before the audio device starts). Returns false on invalid data. */
    bool loadFromPackedMemory (const void* data, size_t size);

    /** Sets the playback sample rate and silences voices (audio stopped). */
    void prepare (double sampleRate);

    /** Immediately stops all voices (message thread / stopped device). */
    void reset() noexcept;

    /** Renders numSamples of stereo audio for the MIDI events in midi into
        output (clearing that region first). */
    void renderNextBlock (juce::AudioBuffer<float>& output,
                          const juce::MidiBuffer& midi,
                          int numSamples) noexcept;

    bool isLoaded() const noexcept { return loaded; }
    int getNumSamplesLoaded() const noexcept { return (int) samples.size(); }
    int getNumZones() const noexcept { return (int) zones.size(); }

    /** Number of voices still sounding (self-tests / diagnostics). */
    int getNumActiveVoices() const noexcept;

private:
    struct Sample
    {
        // Packed 16-bit samples: half the RAM of float buffers, plenty for
        // the 16-bit FLAC sources; converted to float during interpolation.
        std::vector<juce::int16> pcm;
        double sampleRate { 48000.0 };
    };

    struct Zone
    {
        int lowKey { 0 };
        int highKey { 127 };
        int rootKey { 60 };
        int velLow { 1 };
        int velHigh { 127 };
        int sampleIndex { -1 };
        float gain { 1.0f };
    };

    class SampledVoice;
    void chokeOpenHats() noexcept;

    juce::uint32 nextRandom() noexcept
    {
        randomState = randomState * 1664525u + 1013904223u;
        return randomState >> 8;
    }

    int numVoices { 16 };
    float outputGain { 0.4f };
    float velocityExponent { 1.2f };
    float releaseSeconds { 0.2f };
    float attackSeconds { 0.002f };
    bool allowFallbackOutsideRange { false };
    Mode mode { Mode::melodic };
    juce::uint32 randomState { 0x9e3779b9u };
    bool loaded { false };
    std::vector<Sample> samples;
    std::vector<Zone> zones;
    juce::Synthesiser synth;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampledInstrument)
};

} // namespace tr256
