#include "VirtualPiano.h"

#include <cmath>

namespace tr256
{

namespace
{
    constexpr int maxPartials = 8;
    constexpr double twoPi = 6.28318530717958647692;
    constexpr double decayToMinus60Db = 6.907755278982137;
    // Clears a voice once its fundamental is around -60 dB below the initial
    // partial weight (inaudible), freeing it for new notes.
    constexpr float voiceEndThreshold = 0.0005f;

    class PianoSound final : public juce::SynthesiserSound
    {
    public:
        bool appliesToNote (int) override { return true; }
        bool appliesToChannel (int) override { return true; }
    };

    class PianoVoice final : public juce::SynthesiserVoice
    {
    public:
        bool canPlaySound (juce::SynthesiserSound* sound) override
        {
            return dynamic_cast<PianoSound*> (sound) != nullptr;
        }

        void startNote (int midiNoteNumber, float velocity,
                        juce::SynthesiserSound*, int) override
        {
            const double sr = getSampleRate() > 1000.0 ? getSampleRate() : 48000.0;
            const int note = juce::jlimit (0, 127, midiNoteNumber);
            const double frequency = 440.0 * std::pow (2.0, ((double) note - 69.0) / 12.0);
            velocity = juce::jlimit (0.02f, 1.0f, velocity);

            const double pitch01 = juce::jlimit (0.0, 1.0, ((double) note - 21.0) / 87.0);
            const int requestedPartials = (int) std::lround (8.0 - 5.0 * pitch01);
            const double inharmonicity = 0.00018 + 0.0011 * pitch01 * pitch01;
            const double baseT60 = juce::jlimit (1.6, 12.0,
                                                 8.0 * std::pow (261.6256 / frequency, 0.40));
            const double maxFrequency = sr * 0.45;

            partialCount = 0;
            double sumAmplitude = 0.0;

            for (int k = 1; k <= requestedPartials; ++k)
            {
                const double partialFrequency = frequency * (double) k
                                                * std::sqrt (1.0 + inharmonicity * (double) (k * k));

                if (partialFrequency >= maxFrequency)
                    break;

                const double harmonicAmp = std::pow ((double) k, -1.25);
                const double brightness = k == 1 ? 1.0 : (0.25 + 0.55 * (double) velocity);
                const double amp = harmonicAmp * brightness;
                const double partialT60 = baseT60 / (1.0 + 0.40 * (double) (k - 1));
                const double decay = std::exp (-decayToMinus60Db / (partialT60 * sr));

                const int index = partialCount++;
                partialPhase[(size_t) index] = 0.0;
                partialIncrement[(size_t) index] = twoPi * partialFrequency / sr;
                partialAmplitude[(size_t) index] = amp;
                partialDecay[(size_t) index] = decay;
                sumAmplitude += amp;
            }

            if (partialCount <= 0 || sumAmplitude <= 0.0)
            {
                partialCount = 0;
                finished = true;
                clearCurrentNote();
                return;
            }

            for (int k = 0; k < partialCount; ++k)
                partialAmplitude[(size_t) k] /= sumAmplitude;

            // Velocity controls loudness and brightness (partial weights above
            // are brighter for harder hits).
            scale = 0.32f * std::pow (velocity, 1.30f);
            const double attackSeconds = 0.0025 - 0.0010 * (double) velocity;
            attackGain = 0.0f;
            attackIncrement = (float) (1.0 / (attackSeconds * sr));
            releaseGain = 1.0f;
            releaseMultiplier = 1.0f;
            releasing = false;
            finished = false;
        }

        void stopNote (float, bool allowTailOff) override
        {
            if (! allowTailOff || finished)
            {
                partialCount = 0;
                releasing = false;
                finished = true;
                releaseGain = 0.0f;
                clearCurrentNote();
                return;
            }

            if (! releasing)
            {
                releasing = true;
                const double sr = getSampleRate() > 1000.0 ? getSampleRate() : 48000.0;
                constexpr double releaseSeconds = 0.18;
                releaseMultiplier = (float) std::exp (-decayToMinus60Db / (releaseSeconds * sr));
            }
        }

        void pitchWheelMoved (int) override {}
        void controllerMoved (int, int) override {}

        void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                              int startSample, int numSamples) override
        {
            if (finished || partialCount <= 0 || numSamples <= 0)
                return;

            const int channels = outputBuffer.getNumChannels();

            if (channels <= 0)
                return;

            float* left = outputBuffer.getWritePointer (0, startSample);
            float* right = channels > 1 ? outputBuffer.getWritePointer (1, startSample) : nullptr;

            for (int i = 0; i < numSamples; ++i)
            {
                if (attackGain < 1.0f)
                    attackGain = juce::jmin (1.0f, attackGain + attackIncrement);

                double sum = 0.0;

                for (int k = 0; k < partialCount; ++k)
                {
                    const auto index = (size_t) k;
                    sum += partialAmplitude[index] * std::sin (partialPhase[index]);
                    partialPhase[index] += partialIncrement[index];

                    if (partialPhase[index] >= twoPi)
                        partialPhase[index] -= twoPi;

                    partialAmplitude[index] *= partialDecay[index];
                }

                if (releasing)
                    releaseGain *= releaseMultiplier;

                const float sample = (float) (sum * (double) scale
                                              * (double) attackGain * (double) releaseGain);
                left[i] += sample;

                if (right != nullptr)
                    right[i] += sample;

                if (partialAmplitude[0] * attackGain * releaseGain < voiceEndThreshold)
                {
                    partialCount = 0;
                    releasing = false;
                    finished = true;
                    clearCurrentNote();
                    return;
                }
            }
        }

    private:
        int partialCount { 0 };
        double partialPhase[maxPartials] {};
        double partialIncrement[maxPartials] {};
        double partialAmplitude[maxPartials] {};
        double partialDecay[maxPartials] {};
        float scale { 0.0f };
        float attackGain { 0.0f };
        float attackIncrement { 1.0f };
        float releaseGain { 1.0f };
        float releaseMultiplier { 1.0f };
        bool releasing { false };
        bool finished { true };
    };
} // namespace

VirtualPiano::VirtualPiano()
{
    synth.addSound (new PianoSound());

    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new PianoVoice());

    synth.setNoteStealingEnabled (true);
}

void VirtualPiano::prepare (double sampleRate)
{
    const double sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    synth.setCurrentPlaybackSampleRate (sr);
    synth.allNotesOff (0, false);
}

void VirtualPiano::reset() noexcept
{
    synth.allNotesOff (0, false);
}

void VirtualPiano::renderNextBlock (juce::AudioBuffer<float>& output,
                                     const juce::MidiBuffer& midi,
                                     int numSamples) noexcept
{
    if (numSamples <= 0 || output.getNumChannels() <= 0)
        return;

    const int n = juce::jmin (numSamples, output.getNumSamples());
    output.clear (0, n);
    synth.renderNextBlock (output, midi, 0, n);
}

} // namespace tr256
