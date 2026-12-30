#include "Metronome.h"

namespace tr256
{

namespace
{
    constexpr double twoPi = 6.28318530717958647692;
    constexpr float decaySeconds = 0.011f;
    constexpr float accentHz = 1568.0f;
    constexpr float normalHz = 1046.5f;
    constexpr float accentAmplitude = 0.42f;
    constexpr float normalAmplitude = 0.28f;
}

void Metronome::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate > 1000.0 ? newSampleRate : 44100.0;
    reset();
}

void Metronome::reset() noexcept
{
    voice = Voice {};
}

void Metronome::startVoice (bool accent, float volumeGain) noexcept
{
    const double durationSeconds = accent ? 0.055 : 0.045;

    voice.active = true;
    voice.phase = 0.0f;
    voice.phaseDelta = (float) (twoPi * (double) (accent ? accentHz : normalHz) / sampleRate);
    voice.peakAmplitude = (accent ? accentAmplitude : normalAmplitude) * volumeGain;
    voice.elapsed = 0;
    voice.totalSamples = std::max (1, (int) std::lround (durationSeconds * sampleRate));
    voice.attackSamples = std::max (1, (int) std::lround (0.0012 * sampleRate));
    voice.releaseSamples = std::max (1, (int) std::lround (0.005 * sampleRate));
}

void Metronome::renderVoice (float* left, float* right, int from, int to) noexcept
{
    if (! voice.active || from >= to)
        return;

    for (int i = from; i < to && voice.active; ++i)
    {
        const float t = (float) ((double) voice.elapsed / sampleRate);
        float env = voice.peakAmplitude * std::exp (-t / decaySeconds);

        // 1.2 ms anti-click attack and 5 ms release so the burst starts and
        // ends at zero without pops.
        if (voice.elapsed < voice.attackSamples)
            env *= (float) voice.elapsed / (float) voice.attackSamples;

        const int remaining = voice.totalSamples - voice.elapsed;

        if (remaining < voice.releaseSamples)
            env *= (float) remaining / (float) voice.releaseSamples;

        const float sample = std::sin (voice.phase) * env;
        left[i] = std::clamp (left[i] + sample, -1.0f, 1.0f);
        right[i] = std::clamp (right[i] + sample, -1.0f, 1.0f);

        voice.phase += voice.phaseDelta;

        if (voice.phase >= (float) twoPi)
            voice.phase -= (float) twoPi;

        ++voice.elapsed;

        if (voice.elapsed >= voice.totalSamples)
            voice.active = false;
    }
}

void Metronome::process (float* left, float* right, int numSamples,
                         std::int64_t blockStartSample,
                         bool transportRunning, bool enabled, float bpm,
                         float volume) noexcept
{
    if (left == nullptr || right == nullptr || numSamples <= 0)
        return;

    bpm = std::clamp (bpm, 30.0f, 300.0f);
    volume = std::clamp (volume, 0.0f, 1.0f);
    const double beatSamples = 60.0 / (double) bpm * sampleRate;

    // Beat positions that fall inside this block (normally 0 or 1).
    int offsets[8];
    bool accents[8];
    int count = 0;

    if (enabled && transportRunning && volume > 0.0005f && beatSamples > 1.0)
    {
        // First beat k with llround(k * beatSamples) >= blockStartSample.
        std::int64_t k = (std::int64_t) std::floor ((double) blockStartSample / beatSamples) - 1;

        if (k < 0)
            k = 0;

        while ((std::int64_t) std::llround ((double) k * beatSamples) < blockStartSample)
            ++k;

        for (; count < 8; ++k)
        {
            const auto beatSample = (std::int64_t) std::llround ((double) k * beatSamples);

            if (beatSample >= blockStartSample + (std::int64_t) numSamples)
                break;

            const auto offset = beatSample - blockStartSample;

            if (offset >= 0 && offset < (std::int64_t) numSamples)
            {
                offsets[count] = (int) offset;
                accents[count] = (k % beatsPerBar) == 0;
                ++count;
            }
        }
    }

    int cursor = 0;

    for (int i = 0; i < count; ++i)
    {
        renderVoice (left, right, cursor, offsets[i]);

        // A new click restarts the single voice (the previous one is shorter
        // than 60 ms and can never overlap the next beat at 30..300 BPM).
        startVoice (accents[i], volume);
        cursor = offsets[i];
    }

    renderVoice (left, right, cursor, numSamples);
}

} // namespace tr256
