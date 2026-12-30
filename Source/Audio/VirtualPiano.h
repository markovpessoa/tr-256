#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace tr256
{

/**
    Built-in simple polyphonic piano used as a virtual audio input source.

    It is deliberately self-contained: no plugin hosting, no SoundFont/SFZ
    files and no external samples. Each note is synthesised additively from a
    handful of decaying partials with velocity response, natural piano-like
    decay, fast release and sustain pedal (CC64) handled by juce::Synthesiser.
    MIDI 1.0 channel messages (Note On/Off, CC64, all notes off) are enough.

    Real-time safety: voices, sounds and the sample rate are prepared before
    audio starts; renderNextBlock performs no allocation, disk I/O or locking
    in this class (the synthesiser's voices are fixed at construction).
*/
class VirtualPiano final
{
public:
    static constexpr int numVoices = 20;

    VirtualPiano();

    /** Sets the playback sample rate and silences any ringing note. Call from
        prepare()/audioDeviceAboutToStart, never from the audio callback. */
    void prepare (double sampleRate);

    /** Immediately stops all voices (message thread / stopped device). */
    void reset() noexcept;

    /** Renders numSamples of stereo audio for the MIDI events in midi into
        output (clearing that region first). Extra output channels are left
        untouched. */
    void renderNextBlock (juce::AudioBuffer<float>& output,
                          const juce::MidiBuffer& midi,
                          int numSamples) noexcept;

private:
    juce::Synthesiser synth;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VirtualPiano)
};

} // namespace tr256
