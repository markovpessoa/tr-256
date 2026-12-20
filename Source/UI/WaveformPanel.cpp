#include "WaveformPanel.h"

#include <cmath>

namespace seis
{

namespace
{
    // Content inset inside the full-width display window of the 3D deck.
    constexpr float contentInset = 4.0f;

    float waveTopFor (float panelHeight, float waveHeight)
    {
        // Vertically centred inside the full-width display window, filling it
        // with only a small margin.
        return (panelHeight - waveHeight) * 0.5f;
    }
}

WaveformPanel::WaveformPanel()
    : gridButton ("GRID", theme::colours::orange),
      markInButton ("IN", theme::colours::coral),
      markOutButton ("OUT", theme::colours::coral),
      punchButton ("PUNCH IN", theme::colours::orange),
      punchOutButton ("PUNCH OUT", theme::colours::orange)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);

    for (auto* button : { &gridButton, &markInButton, &markOutButton, &punchButton, &punchOutButton })
        addAndMakeVisible (*button);

    gridButton.setTooltip ("Show minimalist bar grid (4/4 at the metronome BPM)");
    markInButton.setTooltip ("Set IN (trim start) at the playhead");
    markOutButton.setTooltip ("Set OUT (trim end) at the playhead");
    punchButton.setTooltip ("Arm punch-in at the playhead: REC pre-rolls, then records from the punch-in point");
    punchOutButton.setTooltip ("Arm punch-out at the playhead: recording leaves REC automatically here and keeps playing");

    gridButton.onClick = [this] { setGridEnabled (! gridEnabled); };
    markInButton.onClick = [this] { if (onMarkIn != nullptr) onMarkIn(); };
    markOutButton.onClick = [this] { if (onMarkOut != nullptr) onMarkOut(); };
    punchButton.onClick = [this] { if (onPunchToggle != nullptr) onPunchToggle(); };
    punchOutButton.onClick = [this] { if (onPunchOutToggle != nullptr) onPunchOutToggle(); };
}

void WaveformPanel::setGridEnabled (bool shouldShow)
{
    if (gridEnabled != shouldShow)
    {
        gridEnabled = shouldShow;
        gridButton.setActive (gridEnabled);
        repaint();
    }
}

void WaveformPanel::setGridBpm (float bpm)
{
    bpm = juce::jlimit (30.0f, 300.0f, bpm);

    if (std::abs (bpm - gridBpm) > 0.001f)
    {
        gridBpm = bpm;

        if (gridEnabled)
            repaint();
    }
}

void WaveformPanel::setTimelineSeconds (double seconds)
{
    seconds = juce::jmax (0.0, seconds);

    if (std::abs (seconds - timelineSeconds) > 1.0e-6)
    {
        timelineSeconds = seconds;

        if (gridEnabled)
            repaint();
    }
}

void WaveformPanel::setMarkerButtonsEnabled (bool shouldEnable)
{
    markInButton.setMarkerEnabled (shouldEnable);
    markOutButton.setMarkerEnabled (shouldEnable);
    punchButton.setMarkerEnabled (shouldEnable);
    punchOutButton.setMarkerEnabled (shouldEnable);
}

void WaveformPanel::resized()
{
    // Compact marker/view buttons tucked into the top-right corner of the screen.
    const float gap = 4.0f;
    const float gridW = 46.0f;
    const float gridGap = 10.0f;
    const float inW = 34.0f;
    const float outW = 36.0f;
    const float punchInW = 62.0f;
    const float punchOutW = 70.0f;
    const float totalW = gridW + gridGap + inW + gap + outW + gap + punchInW + gap + punchOutW;
    const float btnH = 18.0f;
    const float y = 3.0f;
    float x = (float) getWidth() - 8.0f - totalW;

    gridButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                          (int) std::lround (gridW), (int) std::lround (btnH));
    x += gridW + gridGap;
    markInButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                            (int) std::lround (inW), (int) std::lround (btnH));
    x += inW + gap;
    markOutButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                             (int) std::lround (outW), (int) std::lround (btnH));
    x += outW + gap;
    punchButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                           (int) std::lround (punchInW), (int) std::lround (btnH));
    x += punchInW + gap;
    punchOutButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                              (int) std::lround (punchOutW), (int) std::lround (btnH));
}

void WaveformPanel::setOverview (const std::vector<float>& peaks, double playheadPosition, bool hasAudioIn)
{
    // Repaint when the playhead has moved at least ~1/4 pixel on screen. The
    // stored position is only advanced when repainting, so slow movement on
    // long timelines accumulates instead of being swallowed every tick.
    const double width = (double) juce::jmax (1, getWidth());
    const bool playheadMoved = std::abs (playheadPosition - playheadNormalised) * width >= 0.25;
    const bool changed = overviewPeaks != peaks
                         || playheadMoved
                         || hasAudio != hasAudioIn;

    overviewPeaks = peaks;
    hasAudio = hasAudioIn;

    if (changed)
    {
        playheadNormalised = playheadPosition;
        repaint();
    }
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

void WaveformPanel::setTrim (double startNormalised, double endNormalised)
{
    startNormalised = juce::jlimit (0.0, 1.0, startNormalised);
    endNormalised = juce::jlimit (startNormalised, 1.0, endNormalised);

    if (std::abs (startNormalised - trimStart) < 1.0e-6
        && std::abs (endNormalised - trimEnd) < 1.0e-6)
        return;

    trimStart = startNormalised;
    trimEnd = endNormalised;
    repaint();
}

void WaveformPanel::setPunchMarker (double normalisedPosition, bool visible)
{
    normalisedPosition = juce::jlimit (0.0, 1.0, normalisedPosition);

    if (visible == punchMarkerVisible
        && std::abs (normalisedPosition - punchMarker) < 1.0e-6)
        return;

    punchMarker = normalisedPosition;
    punchMarkerVisible = visible;
    repaint();
}

void WaveformPanel::setPunchOutMarker (double normalisedPosition, bool visible)
{
    normalisedPosition = juce::jlimit (0.0, 1.0, normalisedPosition);

    if (visible == punchOutMarkerVisible
        && std::abs (normalisedPosition - punchOutMarker) < 1.0e-6)
        return;

    punchOutMarker = normalisedPosition;
    punchOutMarkerVisible = visible;
    repaint();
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

    const float waveX = contentInset;
    const float waveY = waveTopFor (bounds.getHeight(), waveHeight);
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
        g.setColour (theme::colours::orange.withAlpha (0.65f));
        g.fillRoundedRectangle (waveX, cy - 1.0f, waveW, 2.0f, 1.0f);
    }
    else
    {
        // Traditional filled waveform: a symmetric envelope (top edge left to
        // right, bottom edge right back to left) closed and filled with the
        // accent colour, plus a thin brighter outline for crisp edges.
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

        g.setColour (theme::colours::orange.withAlpha (0.80f));
        g.fillPath (shape);
        g.setColour (theme::colours::orange);
        g.strokePath (shape, juce::PathStrokeType (1.1f,
                                                   juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    // ---- Minimalist bar-only grid -------------------------------------------
    if (gridEnabled && ! rollingMode && timelineSeconds > 0.0)
    {
        const double bpm = (double) juce::jlimit (30.0f, 300.0f, gridBpm);
        const double barSeconds = 4.0 * 60.0 / bpm;
        const int lastBar = (int) std::floor (timelineSeconds / barSeconds + 1.0e-9);
        const float gridTop = 2.0f;
        const float gridBottom = (float) getHeight() - 2.0f;

        g.setColour (theme::colours::text.withAlpha (0.18f));

        for (int bar = 0; bar <= lastBar; ++bar)
        {
            const double barTime = (double) bar * barSeconds;
            const float x = waveX + (float) (barTime / timelineSeconds) * waveW;

            if (x < waveX - 0.5f || x > waveX + waveW + 0.5f)
                continue;

            g.drawLine (x, gridTop, x, gridBottom, 1.0f);
        }
    }

    // ---- IN / OUT trim range ------------------------------------------------
    const float lineTop = waveY - 5.0f;
    const float lineBottom = waveY + waveH + 4.0f;
    const bool hasTrimIn = trimStart > 1.0e-6;
    const bool hasTrimOut = trimEnd < 1.0 - 1.0e-6;
    const float inX = waveX + (float) trimStart * waveW;
    const float outX = waveX + (float) trimEnd * waveW;
    const auto labelFont = theme::font (theme::Weight::medium, 9.0f, 0.08f);

    {
        // No frame here: the black glass display window is baked into the 3D
        // faceplate behind this component.
        if (hasTrimIn)
        {
            g.setColour (theme::colours::bg.withAlpha (0.78f));
            g.fillRect (juce::Rectangle<float> (waveX, lineTop, inX - waveX, lineBottom - lineTop));
            g.setColour (theme::colours::coral);
            g.drawLine (inX, lineTop, inX, lineBottom, 1.6f);

            juce::Path flag;
            flag.addTriangle (inX, lineTop, inX + 8.0f, lineTop + 4.0f, inX, lineTop + 8.0f);
            g.fillPath (flag);
            theme::drawText (g, "IN", { inX + 5.0f, lineTop + 8.0f, 34.0f, 12.0f },
                             juce::Justification::centredLeft, labelFont, theme::colours::coral);
        }

        if (hasTrimOut)
        {
            g.setColour (theme::colours::bg.withAlpha (0.78f));
            g.fillRect (juce::Rectangle<float> (outX, lineTop, waveX + waveW - outX, lineBottom - lineTop));
            g.setColour (theme::colours::coral);
            g.drawLine (outX, lineTop, outX, lineBottom, 1.6f);

            juce::Path flag;
            flag.addTriangle (outX, lineTop, outX - 8.0f, lineTop + 4.0f, outX, lineTop + 8.0f);
            g.fillPath (flag);
            theme::drawText (g, "OUT", { outX - 41.0f, lineTop + 8.0f, 36.0f, 12.0f },
                             juce::Justification::centredRight, labelFont, theme::colours::coral);
        }

        if (punchMarkerVisible)
        {
            const float punchX = waveX + (float) punchMarker * waveW;
            const juce::Colour punchColour = juce::Colour (0xffffa53a);

            g.setColour (punchColour.withAlpha (0.20f));
            g.drawLine (punchX, lineTop, punchX, lineBottom, 4.0f);
            g.setColour (punchColour);
            g.drawLine (punchX, lineTop, punchX, lineBottom, 1.6f);

            juce::Path flag;
            flag.addTriangle (punchX, lineTop, punchX + 8.0f, lineTop + 4.0f, punchX, lineTop + 8.0f);
            g.fillPath (flag);
            theme::drawText (g, "PUNCH IN", { punchX + 5.0f, lineTop + 8.0f, 62.0f, 12.0f },
                             juce::Justification::centredLeft, labelFont, punchColour);
        }

        if (punchOutMarkerVisible)
        {
            const float punchOutX = waveX + (float) punchOutMarker * waveW;
            const juce::Colour punchOutColour = juce::Colour (0xffffa53a);

            g.setColour (punchOutColour.withAlpha (0.20f));
            g.drawLine (punchOutX, lineTop, punchOutX, lineBottom, 4.0f);
            g.setColour (punchOutColour);
            g.drawLine (punchOutX, lineTop, punchOutX, lineBottom, 1.6f);

            juce::Path flag;
            flag.addTriangle (punchOutX, lineTop, punchOutX - 8.0f, lineTop + 4.0f, punchOutX, lineTop + 8.0f);
            g.fillPath (flag);
            theme::drawText (g, "PUNCH OUT", { punchOutX - 70.0f, lineTop + 8.0f, 64.0f, 12.0f },
                             juce::Justification::centredRight, labelFont, punchOutColour);
        }
    }

    if (! rollingMode && hasAudio)
    {
        const float px = waveX + juce::jlimit (0.0f, 1.0f, (float) playheadNormalised) * waveW;
        g.setColour (theme::colours::text.withAlpha (0.85f));
        g.drawLine (px, waveY - 4.0f, px, waveY + waveH + 4.0f, 1.8f);
    }
}

void WaveformPanel::seekFromPosition (juce::Point<float> position)
{
    const float waveX = contentInset;
    const float waveW = (float) getWidth() - 2.0f * contentInset;

    if (waveW <= 1.0f)
        return;

    const double normalised = juce::jlimit (0.0, 1.0, (double) (position.x - waveX) / (double) waveW);

    if (onSeekRequested != nullptr)
        onSeekRequested (normalised);
}

void WaveformPanel::mouseDown (const juce::MouseEvent& e)
{
    seeking = true;

    if (onSeekScrubChanged != nullptr)
        onSeekScrubChanged (true);

    seekFromPosition (e.position);
}

void WaveformPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (seeking)
        seekFromPosition (e.position);
}

void WaveformPanel::mouseUp (const juce::MouseEvent&)
{
    if (seeking)
    {
        seeking = false;

        if (onSeekScrubChanged != nullptr)
            onSeekScrubChanged (false);
    }
}

} // namespace seis
