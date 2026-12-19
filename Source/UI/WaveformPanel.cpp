#include "WaveformPanel.h"

#include <cmath>

namespace seis
{

namespace
{
    // Content box inside the rounded panel border (1.5 px border + 14 px padding).
    constexpr float contentInset = 1.5f + 14.0f;
}

void WaveformPanel::setOverview (const std::vector<float>& peaks, double playheadPosition, bool hasAudioIn)
{
    const bool changed = overviewPeaks != peaks
                         || std::abs (playheadPosition - playheadNormalised) > 0.0005
                         || hasAudio != hasAudioIn;

    overviewPeaks = peaks;
    playheadNormalised = playheadPosition;
    hasAudio = hasAudioIn;

    if (changed)
        repaint();
}

void WaveformPanel::setRollingMode (bool shouldRoll)
{
    if (rollingMode != shouldRoll)
    {
        rollingMode = shouldRoll;
        rolling.clear();
        repaint();
    }
}

void WaveformPanel::pushRollingPeak (float amplitude)
{
    rolling.push_back (juce::jlimit (0.0f, 1.0f, amplitude));

    while ((int) rolling.size() > rollingCount)
        rolling.pop_front();

    repaint();
}

void WaveformPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, 12.0f, 1.5f);

    const float waveX = contentInset;
    const float waveY = bounds.getCentreY() - waveHeight * 0.5f;
    const float waveW = bounds.getWidth() - 2.0f * contentInset;
    const float waveH = waveHeight;

    if (waveW <= 2.0f || waveH <= 2.0f)
        return;

    const float cy = waveY + waveH * 0.5f;
    const float ampScale = (18.0f / 40.0f) * waveH;

    std::vector<float> values;

    if (rollingMode)
    {
        values.assign ((size_t) juce::jmax (0, rollingCount - (int) rolling.size()), 0.04f);
        values.insert (values.end(), rolling.begin(), rolling.end());
    }
    else if (hasAudio && overviewPeaks.size() >= 2)
    {
        values = overviewPeaks;
    }
    else
    {
        values.assign (160, 0.04f);
    }

    if (! values.empty())
    {
        juce::Path wave;
        const auto n = (float) values.size();

        for (size_t i = 0; i < values.size(); ++i)
        {
            const float x = waveX + ((float) i + 0.5f) * waveW / n;
            const float half = juce::jmax (0.9f, juce::jlimit (0.02f, 1.0f, values[i]) * ampScale);
            wave.startNewSubPath (x, cy - half);
            wave.lineTo (x, cy + half);
        }

        g.setColour (theme::colours::green);
        g.strokePath (wave, juce::PathStrokeType (2.0f,
                                                  juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
    }

    if (! rollingMode && hasAudio)
    {
        const float px = waveX + juce::jlimit (0.0f, 1.0f, (float) playheadNormalised) * waveW;
        g.setColour (theme::colours::green.withAlpha (0.55f));
        g.drawLine (px, waveY - 3.0f, px, waveY + waveH + 3.0f, 1.8f);
    }
}

void WaveformPanel::mouseDown (const juce::MouseEvent& e)
{
    const float waveX = contentInset;
    const float waveW = (float) getWidth() - 2.0f * contentInset;
    const float waveY = (float) getHeight() * 0.5f - waveHeight * 0.5f;

    if (e.position.y < waveY - 4.0f || e.position.y > waveY + waveHeight + 4.0f || waveW <= 1.0f)
        return;

    const double normalised = juce::jlimit (0.0, 1.0, (double) (e.position.x - waveX) / (double) waveW);

    if (onSeekRequested != nullptr)
        onSeekRequested (normalised);
}

} // namespace seis
