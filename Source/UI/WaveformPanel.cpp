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

    if (values.size() < 2)
    {
        // Empty state: a flat centre line instead of a row of dots.
        g.setColour (theme::colours::green.withAlpha (0.65f));
        g.fillRoundedRectangle (waveX, cy - 1.0f, waveW, 2.0f, 1.0f);
        return;
    }

    // Traditional filled waveform: a symmetric envelope (top edge left to
    // right, bottom edge right back to left) closed and filled with the accent
    // colour, plus a thin brighter outline for crisp edges.
    juce::Path shape;
    const auto n = values.size();
    const auto xAt = [waveX, waveW, n] (size_t i) -> float
    {
        return n > 1 ? waveX + (float) i / (float) (n - 1) * waveW : waveX + waveW * 0.5f;
    };
    const auto halfAt = [&values, ampScale] (size_t i) -> float
    {
        return juce::jmax (0.7f, juce::jlimit (0.02f, 1.0f, values[i]) * ampScale);
    };

    shape.startNewSubPath (xAt (0), cy - halfAt (0));

    for (size_t i = 1; i < n; ++i)
        shape.lineTo (xAt (i), cy - halfAt (i));

    for (size_t i = n; i-- > 0;)
        shape.lineTo (xAt (i), cy + halfAt (i));

    shape.closeSubPath();

    g.setColour (theme::colours::green.withAlpha (0.80f));
    g.fillPath (shape);
    g.setColour (theme::colours::green);
    g.strokePath (shape, juce::PathStrokeType (1.1f,
                                               juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    if (! rollingMode && hasAudio)
    {
        const float px = waveX + juce::jlimit (0.0f, 1.0f, (float) playheadNormalised) * waveW;
        g.setColour (theme::colours::text.withAlpha (0.85f));
        g.drawLine (px, waveY - 4.0f, px, waveY + waveH + 4.0f, 1.8f);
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
