#include "SampledInstrument.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

#include <juce_audio_formats/juce_audio_formats.h>

namespace tr256
{

namespace
{
    constexpr double decayToMinus60Db = 6.907755278982137;

    float readFloatLE (const juce::uint8* p) noexcept
    {
        const juce::uint32 bits = (juce::uint32) p[0]
                                  | ((juce::uint32) p[1] << 8)
                                  | ((juce::uint32) p[2] << 16)
                                  | ((juce::uint32) p[3] << 24);
        float value = 0.0f;
        std::memcpy (&value, &bits, sizeof (value));
        return value;
    }

    class SampledSound final : public juce::SynthesiserSound
    {
    public:
        bool appliesToNote (int) override { return true; }
        bool appliesToChannel (int) override { return true; }
    };
} // namespace

class SampledInstrument::SampledVoice final : public juce::SynthesiserVoice
{
public:
    explicit SampledVoice (SampledInstrument& ownerToUse) : owner (ownerToUse) {}

    bool canPlaySound (juce::SynthesiserSound* sound) override
    {
        return dynamic_cast<SampledSound*> (sound) != nullptr;
    }

    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound* sound, int) override
    {
        active = false;
        chokeGroup = 0;

        if (dynamic_cast<SampledSound*> (sound) == nullptr
            || owner.zones.empty() || owner.samples.empty())
        {
            clearCurrentNote();
            return;
        }

        const int note = juce::jlimit (0, 127, midiNoteNumber);
        velocity = juce::jlimit (0.0f, 1.0f, velocity);
        const int velInt = juce::jlimit (1, 127, (int) std::lround (velocity * 127.0f));

        auto zoneMatches = [note, velInt] (const Zone& zone) noexcept
        {
            return note >= zone.lowKey && note <= zone.highKey
                   && velInt >= zone.velLow && velInt <= zone.velHigh;
        };

        const Zone* chosen = nullptr;

        if (owner.mode != Mode::melodic)
        {
            // Drums: every matching zone is a velocity layer / round-robin
            // take; pick one at random so repeated hits vary naturally.
            int matchCount = 0;

            for (const auto& zone : owner.zones)
                if (zoneMatches (zone))
                    ++matchCount;

            if (matchCount > 0)
            {
                const int target = (int) (owner.nextRandom() % (juce::uint32) matchCount);
                int seen = 0;

                for (const auto& zone : owner.zones)
                {
                    if (! zoneMatches (zone))
                        continue;

                    if (seen == target)
                    {
                        chosen = &zone;
                        break;
                    }

                    ++seen;
                }
            }
        }
        else
        {
            for (const auto& zone : owner.zones)
            {
                if (zoneMatches (zone))
                {
                    chosen = &zone;
                    break;
                }
            }

            if (chosen == nullptr && owner.allowFallbackOutsideRange)
            {
                int bestDistance = std::numeric_limits<int>::max();

                for (const auto& zone : owner.zones)
                {
                    if (velInt < zone.velLow || velInt > zone.velHigh)
                        continue;

                    const int distance = std::abs (note - zone.rootKey);

                    if (distance < bestDistance)
                    {
                        bestDistance = distance;
                        chosen = &zone;
                    }
                }
            }
        }

        if (chosen == nullptr || chosen->sampleIndex < 0
            || chosen->sampleIndex >= (int) owner.samples.size())
        {
            clearCurrentNote();
            return;
        }

        const auto& sample = owner.samples[(size_t) chosen->sampleIndex];

        if (sample.pcm.size() < 2 || sample.sampleRate <= 1000.0)
        {
            clearCurrentNote();
            return;
        }

        if (owner.mode == Mode::hiHat)
        {
            // GM 42 (closed) / 44 (pedal) choke any ringing open hi-hat
            // (GM 46) voice before the new closed hit starts.
            if (note == 42 || note == 44)
                owner.chokeOpenHats();
            else if (note == 46)
                chokeGroup = 2;
        }

        const double engineRate = getSampleRate() > 1000.0 ? getSampleRate() : 48000.0;
        const double pitch = std::pow (2.0, ((double) note - (double) chosen->rootKey) / 12.0);

        currentSample = chosen->sampleIndex;
        position = 0.0;
        increment = (sample.sampleRate / engineRate) * pitch;
        gain = owner.outputGain * chosen->gain * std::pow (velocity, owner.velocityExponent);
        attackGain = 0.0f;
        attackIncrement = (float) (1.0 / (juce::jmax (0.0005, (double) owner.attackSeconds) * engineRate));
        releaseGain = 1.0f;
        releaseMultiplier = 1.0f;
        releasing = false;
        finished = false;
        active = true;
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (owner.mode != Mode::melodic)
        {
            // One-shot drums ignore Note Off so the hit rings to its natural
            // end; only a hard stop (reset / voice reuse) silences a voice.
            if (! allowTailOff)
            {
                active = false;
                releasing = false;
                finished = true;
                releaseGain = 0.0f;
                chokeGroup = 0;
                clearCurrentNote();
            }

            return;
        }

        if (! active || ! allowTailOff || finished)
        {
            active = false;
            releasing = false;
            finished = true;
            releaseGain = 0.0f;
            clearCurrentNote();
            return;
        }

        if (! releasing)
        {
            releasing = true;
            const double engineRate = getSampleRate() > 1000.0 ? getSampleRate() : 48000.0;
            const double release = juce::jmax (0.02, (double) owner.releaseSeconds);
            releaseMultiplier = (float) std::exp (-decayToMinus60Db / (release * engineRate));
        }
    }

    /** Fast fade used by the hi-hat choke when a closed/pedal hit lands. */
    void chokeIfOpenHat() noexcept
    {
        if (! active || finished || chokeGroup != 2 || releasing)
            return;

        const double engineRate = getSampleRate() > 1000.0 ? getSampleRate() : 48000.0;
        constexpr double chokeSeconds = 0.025;
        releaseMultiplier = (float) std::exp (-decayToMinus60Db / (chokeSeconds * engineRate));
        releasing = true;
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                          int startSample, int numSamples) override
    {
        if (! active || finished || numSamples <= 0)
            return;

        if (currentSample < 0 || currentSample >= (int) owner.samples.size())
        {
            finish();
            return;
        }

        const auto& pcm = owner.samples[(size_t) currentSample].pcm;
        const int frames = (int) pcm.size();

        if (frames < 2)
        {
            finish();
            return;
        }

        const int channels = outputBuffer.getNumChannels();

        if (channels <= 0)
            return;

        float* left = outputBuffer.getWritePointer (0, startSample);
        float* right = channels > 1 ? outputBuffer.getWritePointer (1, startSample) : nullptr;
        const auto* data = pcm.data();

        auto sampleAt = [data, frames] (int index) noexcept -> float
        {
            return (float) data[juce::jlimit (0, frames - 1, index)] * (1.0f / 32768.0f);
        };

        for (int i = 0; i < numSamples; ++i)
        {
            if (position >= (double) (frames - 1))
            {
                finish();
                return;
            }

            if (attackGain < 1.0f)
                attackGain = juce::jmin (1.0f, attackGain + attackIncrement);

            if (releasing)
                releaseGain *= releaseMultiplier;

            const int index = (int) position;
            const float fraction = (float) (position - (double) index);

            // 4-point cubic Hermite interpolation between sample frames.
            const float y0 = sampleAt (index - 1);
            const float y1 = sampleAt (index);
            const float y2 = sampleAt (index + 1);
            const float y3 = sampleAt (index + 2);
            const float c0 = y1;
            const float c1 = 0.5f * (y2 - y0);
            const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
            const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            const float interpolated = ((c3 * fraction + c2) * fraction + c1) * fraction + c0;

            const double remaining = (double) (frames - 1) - position;
            const float endFade = remaining < 512.0
                                      ? (float) juce::jlimit (0.0, 1.0, remaining / 512.0)
                                      : 1.0f;
            const float out = interpolated * gain * attackGain * releaseGain * endFade;

            left[i] += out;

            if (right != nullptr)
                right[i] += out;

            position += increment;

            if (releasing && releaseGain < 0.0005f)
            {
                finish();
                return;
            }
        }
    }

private:
    void finish() noexcept
    {
        active = false;
        releasing = false;
        finished = true;
        chokeGroup = 0;
        clearCurrentNote();
    }

    SampledInstrument& owner;
    int currentSample { -1 };
    double position { 0.0 };
    double increment { 1.3 };
    float gain { 0.0f };
    float attackGain { 0.0f };
    float attackIncrement { 1.0f };
    float releaseGain { 1.0f };
    float releaseMultiplier { 1.0f };
    int chokeGroup { 0 };
    bool releasing { false };
    bool finished { true };
    bool active { false };
};

void SampledInstrument::chokeOpenHats() noexcept
{
    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = static_cast<SampledVoice*> (synth.getVoice (i)))
            voice->chokeIfOpenHat();
}

SampledInstrument::SampledInstrument (int numVoicesToUse,
                                      float outputGainToUse,
                                      float velocityExponentToUse,
                                      float releaseSecondsToUse,
                                      float attackSecondsToUse,
                                      bool allowFallbackOutsideRangeToUse,
                                      Mode modeToUse)
    : numVoices (juce::jmax (1, numVoicesToUse)),
      outputGain (outputGainToUse),
      velocityExponent (velocityExponentToUse),
      releaseSeconds (releaseSecondsToUse),
      attackSeconds (attackSecondsToUse),
      allowFallbackOutsideRange (allowFallbackOutsideRangeToUse),
      mode (modeToUse)
{
    synth.addSound (new SampledSound());

    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new SampledVoice (*this));

    synth.setNoteStealingEnabled (true);
}

SampledInstrument::~SampledInstrument() = default;

bool SampledInstrument::loadFromPackedMemory (const void* data, size_t size)
{
    loaded = false;
    samples.clear();
    zones.clear();

    if (data == nullptr || size < 32)
        return false;

    const auto* bytes = static_cast<const juce::uint8*> (data);

    if (std::memcmp (bytes, "TR256PK1", 8) != 0)
        return false;

    auto rd32 = [bytes] (size_t offset) noexcept -> juce::uint32
    {
        return (juce::uint32) bytes[offset]
               | ((juce::uint32) bytes[offset + 1] << 8)
               | ((juce::uint32) bytes[offset + 2] << 16)
               | ((juce::uint32) bytes[offset + 3] << 24);
    };
    auto rd16 = [bytes] (size_t offset) noexcept -> juce::int16
    {
        const juce::uint16 v = (juce::uint16) bytes[offset]
                               | (juce::uint16) ((juce::uint16) bytes[offset + 1] << 8);
        return (juce::int16) v;
    };

    const juce::uint32 sampleCount = rd32 (8);
    const juce::uint32 zoneCount = rd32 (12);
    const juce::uint32 sampleTableOffset = rd32 (16);
    const juce::uint32 zoneTableOffset = rd32 (20);

    if (sampleCount == 0 || sampleCount > 10000 || zoneCount == 0 || zoneCount > 100000)
        return false;

    if ((juce::uint64) sampleTableOffset + (juce::uint64) sampleCount * 8 > size
        || (juce::uint64) zoneTableOffset + (juce::uint64) zoneCount * 16 > size)
        return false;

    std::vector<Sample> newSamples;
    newSamples.reserve (sampleCount);
    juce::FlacAudioFormat flac;

    for (juce::uint32 i = 0; i < sampleCount; ++i)
    {
        const size_t entry = (size_t) sampleTableOffset + (size_t) i * 8;
        const juce::uint32 offset = rd32 (entry);
        const juce::uint32 length = rd32 (entry + 4);

        if (length < 4 || (juce::uint64) offset + (juce::uint64) length > size)
            return false;

        auto* stream = new juce::MemoryInputStream (bytes + offset, (int) length, false);
        std::unique_ptr<juce::AudioFormatReader> reader (flac.createReaderFor (stream, true));

        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 1000.0)
            return false;

        const int channels = juce::jmax (1, (int) reader->numChannels);
        const int frames = (int) juce::jmin ((juce::int64) reader->lengthInSamples,
                                             (juce::int64) 30000000);

        if (frames <= 0)
            return false;

        juce::AudioBuffer<float> buffer (channels, frames);

        if (! reader->read (&buffer, 0, frames, 0, true, true))
            return false;

        Sample sample;
        sample.sampleRate = reader->sampleRate;
        sample.pcm.resize ((size_t) frames);

        auto toInt16 = [] (float value) noexcept -> juce::int16
        {
            return (juce::int16) juce::jlimit (-32768, 32767,
                                               (int) std::lround (value * 32768.0f));
        };

        if (channels == 1)
        {
            const auto* p = buffer.getReadPointer (0);

            for (int n = 0; n < frames; ++n)
                sample.pcm[(size_t) n] = toInt16 (p[n]);
        }
        else
        {
            const float scale = 1.0f / (float) channels;

            for (int n = 0; n < frames; ++n)
            {
                float sum = 0.0f;

                for (int ch = 0; ch < channels; ++ch)
                    sum += buffer.getSample (ch, n);

                sample.pcm[(size_t) n] = toInt16 (sum * scale);
            }
        }

        newSamples.push_back (std::move (sample));
    }

    std::vector<Zone> newZones;
    newZones.reserve (zoneCount);

    for (juce::uint32 i = 0; i < zoneCount; ++i)
    {
        const size_t entry = (size_t) zoneTableOffset + (size_t) i * 16;
        Zone zone;
        zone.lowKey = rd16 (entry + 0);
        zone.highKey = rd16 (entry + 2);
        zone.rootKey = rd16 (entry + 4);
        zone.velLow = rd16 (entry + 6);
        zone.velHigh = rd16 (entry + 8);
        zone.sampleIndex = rd16 (entry + 10);
        zone.gain = readFloatLE (bytes + entry + 12);

        if (zone.lowKey < 0 || zone.highKey > 127 || zone.lowKey > zone.highKey
            || zone.rootKey < 0 || zone.rootKey > 127
            || zone.velLow < 1 || zone.velHigh > 127 || zone.velLow > zone.velHigh
            || zone.sampleIndex < 0 || zone.sampleIndex >= (int) newSamples.size()
            || ! std::isfinite (zone.gain))
            return false;

        newZones.push_back (zone);
    }

    samples = std::move (newSamples);
    zones = std::move (newZones);
    randomState = 0x9e3779b9u;
    loaded = true;
    return true;
}

void SampledInstrument::prepare (double sampleRate)
{
    const double sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    synth.setCurrentPlaybackSampleRate (sr);
    synth.allNotesOff (0, false);
}

int SampledInstrument::getNumActiveVoices() const noexcept
{
    int count = 0;

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = synth.getVoice (i); voice != nullptr && voice->isVoiceActive())
            ++count;

    return count;
}

void SampledInstrument::reset() noexcept
{
    synth.allNotesOff (0, false);
}

void SampledInstrument::renderNextBlock (juce::AudioBuffer<float>& output,
                                          const juce::MidiBuffer& midi,
                                          int numSamples) noexcept
{
    if (numSamples <= 0 || output.getNumChannels() <= 0)
        return;

    const int n = juce::jmin (numSamples, output.getNumSamples());
    output.clear (0, n);

    if (! loaded)
        return;

    synth.renderNextBlock (output, midi, 0, n);
}

} // namespace tr256
