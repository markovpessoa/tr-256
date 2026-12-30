#pragma once

#include <juce_core/juce_core.h>

namespace tr256
{

/** One chromatic-tuner analysis result from a block of mono input. */
struct TunerReading
{
    bool hasSignal { false };
    bool hasPitch { false };
    float frequencyHz { 0.0f };
    int midiNote { -1 };
    float cents { 0.0f };
    float confidence { 0.0f };
    float rms { 0.0f };
};

/**
    Lightweight chromatic pitch detector for the amp panel tuner.

    The input is decimated by simple averaging to roughly 12 kHz and analysed
    with the YIN cumulative mean normalised difference function over the most
    recent ~170 ms. It runs on the message thread (timer) on a snapshot of the
    raw hardware input; the audio callback only copies samples into a ring
    buffer. Range: ~30..1500 Hz (covers bass and guitar fundamentals).
*/
class TunerAnalyzer final
{
public:
    static TunerReading analyse (const float* samples, int numSamples, double sampleRate);

    /** Scientific pitch name for a MIDI note (e.g. 69 -> "A4"); "--" if invalid. */
    static juce::String noteName (int midiNote);
};

} // namespace tr256
