#include "WaveformPanel.h"

#include <algorithm>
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

    void updateLaneLayers (WaveformPanel::ClipLane& lane)
    {
        lane.layers.clear();

        for (const auto& clip : lane.clips)
            if (std::find (lane.layers.begin(), lane.layers.end(), clip.layer) == lane.layers.end())
                lane.layers.push_back (clip.layer);

        std::sort (lane.layers.begin(), lane.layers.end(),
                   [] (int a, int b) { return a > b; });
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

void WaveformPanel::setClipLanes (std::vector<ClipLane> newLanes)
{
    for (auto& lane : newLanes)
        updateLaneLayers (lane);

    auto lanesEqual = [this, &newLanes]
    {
        if (clipLanes.size() != newLanes.size())
            return false;

        for (size_t i = 0; i < clipLanes.size(); ++i)
        {
            const auto& a = clipLanes[i];
            const auto& b = newLanes[i];

            if (a.trackIndex != b.trackIndex || a.name != b.name || a.colour != b.colour
                || a.clips.size() != b.clips.size() || a.layers != b.layers)
                return false;

            for (size_t c = 0; c < a.clips.size(); ++c)
                if (std::abs (a.clips[c].startSeconds - b.clips[c].startSeconds) > 1.0e-6
                    || std::abs (a.clips[c].endSeconds - b.clips[c].endSeconds) > 1.0e-6
                    || std::abs (a.clips[c].fullStartSeconds - b.clips[c].fullStartSeconds) > 1.0e-6
                    || std::abs (a.clips[c].fullEndSeconds - b.clips[c].fullEndSeconds) > 1.0e-6
                    || a.clips[c].layer != b.clips[c].layer)
                    return false;
        }

        return true;
    };

    if (lanesEqual())
        return;

    clipLanes = std::move (newLanes);
    draggingClip = false;
    dragLane = -1;
    dragClip = -1;
    hoverLane = -1;
    hoverClip = -1;
    selectedLane = -1;
    selectedClip = -1;
    repaint();
}

bool WaveformPanel::deleteSelectedClip()
{
    if (! clipEditingEnabled || selectedLane < 0 || selectedLane >= (int) clipLanes.size())
        return false;

    auto& lane = clipLanes[(size_t) selectedLane];

    if (selectedClip < 0 || selectedClip >= (int) lane.clips.size())
        return false;

    const int trackIndex = lane.trackIndex;
    const int clipIndex = selectedClip;
    const int laneIndex = selectedLane;

    selectedLane = -1;
    selectedClip = -1;
    hoverLane = -1;
    hoverClip = -1;
    draggingClip = false;
    lane.clips.erase (lane.clips.begin() + clipIndex);
    updateLaneLayers (lane);

    if (lane.clips.empty())
        clipLanes.erase (clipLanes.begin() + laneIndex);

    repaint();

    if (onClipDeleteRequested != nullptr)
        onClipDeleteRequested (trackIndex, clipIndex);

    return true;
}

void WaveformPanel::setClipEditingEnabled (bool shouldEnable)
{
    if (clipEditingEnabled == shouldEnable)
        return;

    clipEditingEnabled = shouldEnable;

    if (! clipEditingEnabled)
    {
        draggingClip = false;
        dragLane = -1;
        dragClip = -1;
        hoverLane = -1;
        hoverClip = -1;
        selectedLane = -1;
        selectedClip = -1;
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        repaint();
    }
}

bool WaveformPanel::findClipAt (juce::Point<float> position, int& laneIndex, int& clipIndex) const
{
    if (clipLanes.empty() || timelineSeconds <= 0.0)
        return false;

    for (int li = 0; li < (int) clipLanes.size(); ++li)
    {
        const auto& lane = clipLanes[(size_t) li];

        for (int ci = 0; ci < (int) lane.clips.size(); ++ci)
        {
            const auto rect = clipRectFor (li, ci, false);

            if (rect.contains (position))
            {
                laneIndex = li;
                clipIndex = ci;
                return true;
            }
        }
    }

    return false;
}

juce::Rectangle<float> WaveformPanel::clipRectFor (int laneIndex, int clipIndex, bool applyDrag) const
{
    if (laneIndex < 0 || laneIndex >= (int) clipLanes.size() || timelineSeconds <= 0.0)
        return {};

    const auto& lane = clipLanes[(size_t) laneIndex];

    if (clipIndex < 0 || clipIndex >= (int) lane.clips.size())
        return {};

    const auto& clip = lane.clips[(size_t) clipIndex];
    double start = clip.startSeconds;
    double end = clip.endSeconds;

    if (applyDrag && draggingClip && laneIndex == dragLane && clipIndex == dragClip)
    {
        start = dragNewStart;
        end = dragNewEnd;
    }

    const float waveX = contentInset;
    const float waveW = (float) getWidth() - 2.0f * contentInset;
    const int laneCount = (int) clipLanes.size();
    const float totalH = (float) getHeight() - 4.0f;
    const float slotH = totalH / (float) juce::jmax (1, laneCount);
    const float gap = laneCount > 1 ? 2.0f : 0.0f;
    const float laneY = 2.0f + (float) laneIndex * slotH + gap * 0.5f;
    const float laneH = juce::jmax (4.0f, slotH - gap);

    int rowIndex = 0;

    for (int li = 0; li < (int) lane.layers.size(); ++li)
    {
        if (lane.layers[(size_t) li] == clip.layer)
        {
            rowIndex = li;
            break;
        }
    }

    const int rowCount = juce::jmax (1, (int) lane.layers.size());
    const float rowH = laneH / (float) rowCount;
    const float rowGap = rowCount > 1 ? 1.0f : 0.0f;
    const float clipY = laneY + (float) rowIndex * rowH + rowGap * 0.5f;
    const float clipH = juce::jmax (3.0f, rowH - rowGap);

    const float x0 = waveX + (float) (start / timelineSeconds) * waveW;
    const float x1 = waveX + (float) (end / timelineSeconds) * waveW;

    return { x0, clipY, juce::jmax (2.0f, x1 - x0), clipH };
}

bool WaveformPanel::findClipEdgeAt (juce::Point<float> position, int& laneIndex,
                                    int& clipIndex, bool& leftEdge) const
{
    if (clipLanes.empty() || timelineSeconds <= 0.0)
        return false;

    float bestDistance = 1.0e9f;
    bool found = false;

    for (int li = 0; li < (int) clipLanes.size(); ++li)
    {
        const auto& lane = clipLanes[(size_t) li];

        for (int ci = 0; ci < (int) lane.clips.size(); ++ci)
        {
            const auto rect = clipRectFor (li, ci, false);

            if (! rect.contains (position.x, position.y))
            {
                if (position.y < rect.getY() - 2.0f || position.y > rect.getBottom() + 2.0f
                    || position.x < rect.getX() - 2.0f || position.x > rect.getRight() + 2.0f)
                    continue;
            }

            const float handleW = juce::jmin (8.0f, rect.getWidth() * 0.5f);
            const float dl = std::abs (position.x - rect.getX());
            const float dr = std::abs (position.x - rect.getRight());

            if (dl <= handleW && dl <= dr && dl < bestDistance)
            {
                bestDistance = dl;
                laneIndex = li;
                clipIndex = ci;
                leftEdge = true;
                found = true;
            }
            else if (dr <= handleW && dr < bestDistance)
            {
                bestDistance = dr;
                laneIndex = li;
                clipIndex = ci;
                leftEdge = false;
                found = true;
            }
        }
    }

    return found;
}

void WaveformPanel::drawClipLanes (juce::Graphics& g, float waveX, float waveW) const
{
    juce::ignoreUnused (waveX, waveW);

    if (clipLanes.empty() || timelineSeconds <= 0.0)
        return;

    const int laneCount = (int) clipLanes.size();

    for (int li = 0; li < laneCount; ++li)
    {
        const auto& lane = clipLanes[(size_t) li];

        for (int ci = 0; ci < (int) lane.clips.size(); ++ci)
        {
            const auto rect = clipRectFor (li, ci, true);
            const float radius = juce::jmin (8.0f, rect.getHeight() * 0.28f);
            const bool isDragged = draggingClip && li == dragLane && ci == dragClip;
            const bool isHovered = hoverLane == li && hoverClip == ci;
            const bool isSelected = selectedLane == li && selectedClip == ci;

            g.setColour (lane.colour.withAlpha (isDragged || isSelected ? 0.18f : 0.11f));
            g.fillRoundedRectangle (rect, radius);
            g.setColour (lane.colour.withAlpha (isDragged || isHovered || isSelected ? 1.0f : 0.85f));
            g.drawRoundedRectangle (rect, radius,
                                    isSelected ? 2.4f : (isDragged || isHovered ? 2.0f : 1.6f));

            if (rect.getHeight() >= 18.0f && rect.getWidth() >= 22.0f)
            {
                const float gripAlpha = isDragged || isHovered ? 0.95f : 0.45f;
                const float top = rect.getY() + 5.0f;
                const float bottom = rect.getBottom() - 5.0f;

                if (! isHovered || hoverLeftEdge || isDragged)
                {
                    g.setColour (lane.colour.withAlpha (gripAlpha));
                    g.drawLine (rect.getX() + 4.0f, top, rect.getX() + 4.0f, bottom, 1.4f);
                }

                if (! isHovered || ! hoverLeftEdge || isDragged)
                {
                    g.setColour (lane.colour.withAlpha (gripAlpha));
                    g.drawLine (rect.getRight() - 4.0f, top, rect.getRight() - 4.0f, bottom, 1.4f);
                }
            }

            if (rect.getHeight() >= 16.0f && rect.getWidth() >= 54.0f)
            {
                auto label = lane.name.toUpperCase();

                if (lane.layers.size() > 1)
                    label << "  L" << juce::String (lane.clips[(size_t) ci].layer + 1);

                theme::drawText (g, label,
                                 { rect.getX() + 8.0f, rect.getY() + 3.4f,
                                   rect.getWidth() - 16.0f, juce::jmin (12.0f, rect.getHeight() - 4.0f) },
                                 juce::Justification::centredLeft,
                                 theme::font (theme::Weight::medium, 8.5f, 0.08f),
                                 lane.colour.withAlpha (0.90f));
            }
        }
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

    // ---- Solo clip lanes ----------------------------------------------------
    drawClipLanes (g, waveX, waveW);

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
    if (e.mods.isPopupMenu())
    {
        int lane = -1;
        int clip = -1;

        if (clipEditingEnabled && findClipAt (e.position, lane, clip))
        {
            selectedLane = lane;
            selectedClip = clip;
            repaint();

            juce::PopupMenu menu;
            menu.addItem (1, "Delete clip");
            juce::Component::SafePointer<WaveformPanel> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options()
                                    .withTargetComponent (this)
                                    .withMousePosition(),
                                [safe] (int result)
                                {
                                    if (safe != nullptr && result == 1)
                                        safe->deleteSelectedClip();
                                });
        }
        else
        {
            selectedLane = -1;
            selectedClip = -1;
            repaint();
        }

        return;
    }

    if (clipEditingEnabled && ! clipLanes.empty())
    {
        int bodyLane = -1;
        int bodyClip = -1;

        if (findClipAt (e.position, bodyLane, bodyClip))
        {
            if (selectedLane != bodyLane || selectedClip != bodyClip)
            {
                selectedLane = bodyLane;
                selectedClip = bodyClip;
                repaint();
            }
        }
        else if (selectedLane != -1 || selectedClip != -1)
        {
            selectedLane = -1;
            selectedClip = -1;
            repaint();
        }

        int lane = -1;
        int clip = -1;
        bool left = false;

        if (findClipEdgeAt (e.position, lane, clip, left))
        {
            selectedLane = lane;
            selectedClip = clip;
            draggingClip = true;
            seeking = false;
            dragLane = lane;
            dragClip = clip;
            dragLeftEdge = left;
            const auto& c = clipLanes[(size_t) lane].clips[(size_t) clip];
            dragOrigStart = dragNewStart = c.startSeconds;
            dragOrigEnd = dragNewEnd = c.endSeconds;
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
            repaint();
            return;
        }
    }
    else if (selectedLane != -1 || selectedClip != -1)
    {
        selectedLane = -1;
        selectedClip = -1;
        repaint();
    }

    seeking = true;

    if (onSeekScrubChanged != nullptr)
        onSeekScrubChanged (true);

    seekFromPosition (e.position);
}

void WaveformPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingClip)
    {
        if (dragLane < 0 || dragLane >= (int) clipLanes.size() || timelineSeconds <= 0.0)
            return;

        const auto& clip = clipLanes[(size_t) dragLane].clips[(size_t) dragClip];
        const double fullStart = juce::jmax (0.0, clip.fullStartSeconds);
        const double fullEnd = juce::jmin (timelineSeconds, clip.fullEndSeconds);
        const double fullLength = fullEnd - fullStart;

        if (fullLength <= 0.002)
            return;

        const float waveX = contentInset;
        const float waveW = (float) getWidth() - 2.0f * contentInset;

        if (waveW <= 1.0f)
            return;

        const double t = juce::jlimit (0.0, 1.0, (double) (e.position.x - waveX) / (double) waveW)
                         * timelineSeconds;
        const double minLength = juce::jmin (0.02, fullLength * 0.5);

        if (dragLeftEdge)
        {
            dragNewStart = juce::jlimit (fullStart, clip.endSeconds - minLength, t);
            dragNewEnd = clip.endSeconds;
        }
        else
        {
            dragNewStart = clip.startSeconds;
            dragNewEnd = juce::jlimit (clip.startSeconds + minLength, fullEnd, t);
        }

        repaint();
        return;
    }

    if (seeking)
        seekFromPosition (e.position);
}

void WaveformPanel::mouseUp (const juce::MouseEvent&)
{
    if (draggingClip)
    {
        draggingClip = false;
        const int lane = dragLane;
        const int clip = dragClip;
        const double newStart = dragNewStart;
        const double newEnd = dragNewEnd;
        const bool changed = std::abs (newStart - dragOrigStart) > 1.0e-5
                             || std::abs (newEnd - dragOrigEnd) > 1.0e-5;
        dragLane = -1;
        dragClip = -1;

        if (changed && lane >= 0 && lane < (int) clipLanes.size()
            && clip >= 0 && clip < (int) clipLanes[(size_t) lane].clips.size())
        {
            auto& c = clipLanes[(size_t) lane].clips[(size_t) clip];
            c.startSeconds = newStart;
            c.endSeconds = newEnd;

            if (onClipTrimmed != nullptr)
                onClipTrimmed (clipLanes[(size_t) lane].trackIndex, clip, newStart, newEnd);
        }

        repaint();
        return;
    }

    if (seeking)
    {
        seeking = false;

        if (onSeekScrubChanged != nullptr)
            onSeekScrubChanged (false);
    }
}

void WaveformPanel::mouseMove (const juce::MouseEvent& e)
{
    if (draggingClip)
        return;

    int lane = -1;
    int clip = -1;
    bool left = false;
    const bool hit = clipEditingEnabled && ! clipLanes.empty()
                     && findClipEdgeAt (e.position, lane, clip, left);

    if (lane != hoverLane || clip != hoverClip || left != hoverLeftEdge)
    {
        hoverLane = hit ? lane : -1;
        hoverClip = hit ? clip : -1;
        hoverLeftEdge = hit ? left : false;
        repaint();
    }

    setMouseCursor (hit ? juce::MouseCursor::LeftRightResizeCursor
                        : juce::MouseCursor::PointingHandCursor);
}

void WaveformPanel::mouseExit (const juce::MouseEvent&)
{
    if (hoverLane != -1 || hoverClip != -1)
    {
        hoverLane = -1;
        hoverClip = -1;
        repaint();
    }

    if (! draggingClip)
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

} // namespace seis
