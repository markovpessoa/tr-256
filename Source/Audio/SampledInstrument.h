#pragma once

#include <cstddef>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace seis
{

/**
    Lightweight sample-based virtual instrument using juce::Synthesiser.

    Samples and their key/velocity zones come from a compact embedded pack
    ("SEISPK01": header + table of FLAC blobs + zone table) generated from the
    CC0 FreePats Upright Piano KW and Finger Bass YR sets. Each sample is
    decoded once, outside the audio callback, into a mono float array; voices
    play the selected zone with pitch-shift by playback rate, cubic
    interpolation, velocity gain, a short attack fade, natural sample decay,
    sustain pedal (CC64 via Synthesiser) and a release fade on note-off.

    Real-time safety: voices and sample storage are prepared before audio
    starts; renderNextBlock performs no allocation, locking or disk I/O.
*/
class SampledInstrument final
{
public:
    explicit SampledInstrument (int numVoicesToUse = 16,
                                float outputGainToUse = 0.4f,
                                float velocityExponentToUse = 1.2f,
                                float releaseSecondsToUse = 0.2f,
                                float attackSecondsToUse = 0.002f,
                                bool allowFallbackOutsideRangeToUse = false);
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

private:
    struct Sample
    {
        std::vector<float> pcm;
        double sampleRate { 32000.0 };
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

    int numVoices { 16 };
    float outputGain { 0.4f };
    float velocityExponent { 1.2f };
    float releaseSeconds { 0.2f };
    float attackSeconds { 0.002f };
    bool allowFallbackOutsideRange { false };
    bool loaded { false };
    std::vector<Sample> samples;
    std::vector<Zone> zones;
    juce::Synthesiser synth;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampledInstrument)
};

} // namespace seis
