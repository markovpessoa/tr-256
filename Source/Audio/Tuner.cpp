#include "Tuner.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace tr256
{

namespace
{
    constexpr double targetAnalysisRate = 12000.0;
    constexpr float silenceRms = 0.0018f;
    constexpr double minFrequency = 30.0;
    constexpr double maxFrequency = 1500.0;
    constexpr int maxDecimatedSamples = 2048;
    constexpr int analysisWindow = 1024;
    constexpr int minWindow = 256;
}

TunerReading TunerAnalyzer::analyse (const float* samples, int numSamples, double sampleRate)
{
    TunerReading out;

    if (samples == nullptr || numSamples <= 0 || ! std::isfinite (sampleRate) || sampleRate < 1000.0)
        return out;

    // Boxcar-decimate to about 12 kHz so the lag search stays tiny.
    const int factor = juce::jmax (1, (int) std::lround (sampleRate / targetAnalysisRate));
    const double decimatedRate = sampleRate / (double) factor;
    const int rawWindow = juce::jmin (numSamples, maxDecimatedSamples * factor);
    const int start = numSamples - rawWindow;

    std::vector<float> x;
    x.reserve ((size_t) (rawWindow / factor));

    for (int i = start; i + factor <= numSamples; i += factor)
    {
        float sum = 0.0f;

        for (int k = 0; k < factor; ++k)
            sum += samples[i + k];

        x.push_back (sum / (float) factor);
    }

    if ((int) x.size() < 256)
        return out;

    // Remove DC and measure the signal level.
    double mean = 0.0;

    for (float v : x)
        mean += v;

    mean /= (double) x.size();

    double sumSquares = 0.0;

    for (float& v : x)
    {
        v -= (float) mean;
        sumSquares += (double) v * (double) v;
    }

    const float rms = (float) std::sqrt (sumSquares / (double) x.size());
    out.rms = rms;

    if (! std::isfinite (rms) || rms < silenceRms)
        return out;

    out.hasSignal = true;

    const int minLag = juce::jmax (2, (int) std::floor (decimatedRate / maxFrequency));
    const int maxLagPossible = juce::jmax (2, (int) std::ceil (decimatedRate / minFrequency));
    const int maxLag = juce::jmin (maxLagPossible, (int) x.size() - minWindow);

    if (maxLag <= minLag + 2)
        return out;

    const int window = juce::jmin (analysisWindow, (int) x.size() - maxLag);

    if (window < minWindow)
        return out;

    const int offset = (int) x.size() - (window + maxLag);

    std::vector<float> diff ((size_t) maxLag + 1, 0.0f);

    for (int tau = 1; tau <= maxLag; ++tau)
    {
        const float* a = x.data() + offset;
        const float* b = a + tau;
        double sum = 0.0;

        for (int j = 0; j < window; ++j)
        {
            const double d = (double) a[j] - (double) b[j];
            sum += d * d;
        }

        diff[(size_t) tau] = (float) sum;
    }

    std::vector<float> cmnd ((size_t) maxLag + 1, 1.0f);
    double runningSum = 0.0;

    for (int tau = 1; tau <= maxLag; ++tau)
    {
        runningSum += (double) diff[(size_t) tau];
        cmnd[(size_t) tau] = runningSum > 1.0e-12
                                 ? (float) ((double) diff[(size_t) tau] * (double) tau / runningSum)
                                 : 1.0f;
    }

    // YIN: first local dip below threshold; otherwise the global minimum if strong.
    int bestTau = -1;

    for (int tau = minLag; tau < maxLag; ++tau)
    {
        if (cmnd[(size_t) tau] < 0.20f
            && cmnd[(size_t) tau] <= cmnd[(size_t) (tau - 1)]
            && cmnd[(size_t) tau] <= cmnd[(size_t) (tau + 1)])
        {
            bestTau = tau;
            break;
        }
    }

    if (bestTau < 0)
    {
        float minVal = 1.0f;
        int minTau = -1;

        for (int tau = minLag; tau <= maxLag; ++tau)
        {
            if (cmnd[(size_t) tau] < minVal)
            {
                minVal = cmnd[(size_t) tau];
                minTau = tau;
            }
        }

        if (minTau > 0 && minVal < 0.35f)
            bestTau = minTau;
    }

    if (bestTau < 0)
        return out;

    const float y0 = cmnd[(size_t) juce::jmax (1, bestTau - 1)];
    const float y1 = cmnd[(size_t) bestTau];
    const float y2 = cmnd[(size_t) juce::jmin (maxLag, bestTau + 1)];
    const float denom = y0 - 2.0f * y1 + y2;
    float delta = std::abs (denom) > 1.0e-9f ? 0.5f * (y0 - y2) / denom : 0.0f;
    delta = juce::jlimit (-0.5f, 0.5f, delta);

    const double refinedTau = (double) bestTau + (double) delta;

    if (refinedTau <= 0.0)
        return out;

    const double frequency = decimatedRate / refinedTau;

    if (! std::isfinite (frequency) || frequency < 25.0 || frequency > 2000.0)
        return out;

    const double midiFloat = 69.0 + 12.0 * std::log2 (frequency / 440.0);
    const int midi = (int) std::lround (midiFloat);

    if (midi < 0 || midi > 127)
        return out;

    out.frequencyHz = (float) frequency;
    out.midiNote = midi;
    out.cents = (float) ((midiFloat - (double) midi) * 100.0);
    out.confidence = juce::jlimit (0.0f, 1.0f, 1.0f - y1);
    out.hasPitch = true;
    return out;
}

juce::String TunerAnalyzer::noteName (int midiNote)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F",
                                     "F#", "G", "G#", "A", "A#", "B" };

    if (midiNote < 0 || midiNote > 127)
        return "--";

    const int octave = midiNote / 12 - 1;
    return juce::String (names[midiNote % 12]) + juce::String (octave);
}

} // namespace tr256
