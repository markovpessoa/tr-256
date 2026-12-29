#include "WaveformPanel.h"

#include <algorithm>
#include <cmath>

#include "../Audio/ClipEditing.h"
#include "Skin3D.h"

namespace seis
{

namespace
{
    // Content inset inside the full-width display window of the 3D deck.
    constexpr float contentInset = 4.0f;
    constexpr const char* waveformTooltipText =
        "Waveform: mouse wheel zooms horizontally, middle-button drag pans, "
        "double-click fits the whole timeline";

    /** Active waveform-screen controls share the waveform trace colour so they
        follow the skin/colors.json waveform tone instead of a fixed accent. */
    juce::Colour waveformInkColour()
    {
        return skin3d::isDark() ? theme::dark::waveformInk : theme::light::waveformInk;
    }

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

// ---------------------------------------------------------------------------
// WaveformZoomKnob
// ---------------------------------------------------------------------------

WaveformZoomKnob::WaveformZoomKnob()
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void WaveformZoomKnob::setValue (float newValue, bool notify)
{
    newValue = juce::jlimit (0.0f, 1.0f, newValue);

    if (std::abs (newValue - value) < 1.0e-5f)
        return;

    value = newValue;
    repaint();

    if (notify && onValueChange != nullptr)
        onValueChange (value);
}

void WaveformZoomKnob::paint (juce::Graphics& g)
{
    const float d = (float) juce::jmin (getWidth(), getHeight());

    if (d <= 4.0f)
        return;

    const auto bounds = getLocalBounds().toFloat();
    const auto circle = juce::Rectangle<float> (d, d)
                            .withCentre (bounds.getCentre())
                            .reduced (1.0f);
    const bool enabled = isEnabled();
    const float alpha = enabled ? 1.0f : 0.36f;
    const bool active = enabled && std::abs (value - defaultValue) > 0.005f;
    const bool hot = enabled && (hover || dragging);
    const bool dark = skin3d::isDark();
    const auto cream = theme::light::cream;

    juce::Colour border;
    juce::Colour pointerColour;
    juce::Colour tickColour;

    if (! dark)
    {
        // Dark dial matching the marker pills over the orange display.
        const auto pill = theme::light::ink;
        g.setColour (pill.withAlpha ((hot ? 0.95f : 0.80f) * alpha));
        g.fillEllipse (circle);

        border = active ? theme::colours::green.brighter (0.18f)
                        : cream.withAlpha (hot ? 0.65f : 0.42f);
        pointerColour = active ? theme::colours::green.brighter (0.30f)
                               : cream.withAlpha (0.95f);
        tickColour = cream.withAlpha (0.48f);
    }
    else
    {
        // Analog_01: solid dark dial over the brown waveform, with the display
        // ink colour marking the active vertical zoom.
        const auto mark = theme::dark::waveformInk;
        const auto pill = theme::light::ink;
        g.setColour (pill.withAlpha ((hot ? 0.96f : 0.88f) * alpha));
        g.fillEllipse (circle);

        border = active ? mark : cream.withAlpha (hot ? 0.66f : 0.45f);
        pointerColour = active ? mark : cream.withAlpha (0.92f);
        tickColour = cream.withAlpha (0.44f);
    }

    g.setColour (border.withMultipliedAlpha (alpha));
    g.drawEllipse (circle, 1.1f);

    const float cx = circle.getCentreX();
    const float cy = circle.getCentreY();
    const float radius = circle.getWidth() * 0.5f;
    const float pi = juce::MathConstants<float>::pi;

    for (int i = 0; i < 5; ++i)
    {
        const float angle = (-135.0f + (float) i * 67.5f) * pi / 180.0f;
        const float sn = std::sin (angle);
        const float cs = std::cos (angle);

        g.setColour (tickColour.withMultipliedAlpha (alpha));
        g.drawLine (cx + sn * (radius - 2.7f), cy - cs * (radius - 2.7f),
                    cx + sn * (radius - 1.2f), cy - cs * (radius - 1.2f), 1.0f);
    }

    const float pointerAngle = (-135.0f + value * 270.0f) * pi / 180.0f;
    g.setColour (pointerColour.withMultipliedAlpha (alpha));
    g.drawLine (cx, cy,
                cx + std::sin (pointerAngle) * radius * 0.52f,
                cy - std::cos (pointerAngle) * radius * 0.52f, 1.7f);
}

void WaveformZoomKnob::mouseDown (const juce::MouseEvent& e)
{
    if (! isEnabled())
        return;

    dragging = true;
    dragStartY = e.position.y;
    dragStartValue = value;
    repaint();
}

void WaveformZoomKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (! isEnabled() || ! dragging)
        return;

    const float range = e.mods.isShiftDown() ? 500.0f : 120.0f;
    setValue (dragStartValue + (dragStartY - e.position.y) / range, true);
}

void WaveformZoomKnob::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
    {
        dragging = false;
        repaint();
    }
}

void WaveformZoomKnob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (isEnabled())
        setValue (defaultValue, true);
}

void WaveformZoomKnob::mouseWheelMove (const juce::MouseEvent& e,
                                       const juce::MouseWheelDetails& wheel)
{
    if (! isEnabled())
        return;

    const float delta = std::abs (wheel.deltaY) > 0.0f ? wheel.deltaY : wheel.deltaX;

    if (std::abs (delta) <= 1.0e-7f)
        return;

    const float step = e.mods.isShiftDown() ? 0.015f : 0.05f;
    setValue (value + (delta > 0.0f ? step : -step), true);
}

WaveformPanel::WaveformPanel()
    : gridButton ("GRID", waveformInkColour()),
      centerButton ("CENTER", waveformInkColour()),
      trimOnlyButton ("[--]", waveformInkColour()),
      markInButton ("IN", waveformInkColour()),
      markOutButton ("OUT", waveformInkColour()),
      punchButton ("PUNCH IN", waveformInkColour()),
      punchOutButton ("PUNCH OUT", waveformInkColour())
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);

    zoomKnob.setEnabled (false);
    zoomKnob.setTooltip ("Waveform vertical zoom (Solo only): drag up/down, mouse wheel or double-click resets");
    zoomKnob.onValueChange = [this] (float value)
    {
        repaint();

        if (onVerticalZoomChanged != nullptr)
            onVerticalZoomChanged (value);
    };
    addAndMakeVisible (zoomKnob);

    for (auto* button : { &gridButton, &centerButton, &trimOnlyButton, &markInButton,
                          &markOutButton, &punchButton, &punchOutButton })
    {
        button->setOnOrangeSurface (true);
        addAndMakeVisible (*button);
    }

    gridButton.setTooltip ("Show minimalist bar/beat tick grid and enable bar snap (4/4 at the metronome BPM); hold Alt while dragging to bypass snap");
    centerButton.setTooltip ("Keep the playhead centered and scroll the waveform through it during playback/recording");
    trimOnlyButton.setTooltip ("Zoom waveform to IN/OUT and limit playback/playhead to that range when on; when off the playhead can go before IN and playback runs the full timeline (requires IN and/or OUT marked)");
    trimOnlyButton.setMarkerEnabled (false);
    markInButton.setTooltip ("Set IN (trim start) at the playhead; click again to clear IN");
    markOutButton.setTooltip ("Set OUT (trim end) at the playhead; click again to clear OUT");
    punchButton.setTooltip ("Arm punch-in at the playhead: REC pre-rolls, then records from the punch-in point");
    punchOutButton.setTooltip ("Arm punch-out at the playhead: recording leaves REC automatically here and keeps playing");
    setTooltip (waveformTooltipText);

    gridButton.onClick = [this] { toggleGrid(); };
    centerButton.onClick = [this] { toggleCenterPlayhead(); };
    trimOnlyButton.onClick = [this] { toggleTrimOnly(); };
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

void WaveformPanel::toggleGrid()
{
    setGridEnabled (! gridEnabled);
}

void WaveformPanel::setCenterPlayheadEnabled (bool shouldCenter)
{
    if (centerPlayheadEnabled == shouldCenter)
    {
        centerButton.setActive (centerPlayheadEnabled);
        return;
    }

    centerPlayheadEnabled = shouldCenter;
    centerButton.setActive (centerPlayheadEnabled);

    if (centerPlayheadEnabled)
    {
        const bool trimLocked = trimOnlyEnabled && hasActiveTrim();
        const double rangeStart = trimLocked ? juce::jlimit (0.0, timelineSeconds, trimStart * timelineSeconds) : 0.0;
        const double rangeEnd = trimLocked ? juce::jlimit (rangeStart, timelineSeconds, trimEnd * timelineSeconds) : timelineSeconds;
        const double rangeSpan = rangeEnd - rangeStart;

        if (rangeSpan > 1.0e-6)
        {
            const double currentSpan = visibleSpan();
            const double minSpan = juce::jmin (minimumVisibleSpan(), rangeSpan);

            if (currentSpan <= 1.0e-6 || currentSpan >= rangeSpan - 1.0e-5)
                centerSpanSeconds = defaultCenterSpanSeconds();
            else
                centerSpanSeconds = currentSpan;

            centerSpanSeconds = juce::jlimit (minSpan, rangeSpan, centerSpanSeconds);
            applyCenteredPlayheadView (playheadNormalised);
        }
        else
        {
            centerSpanSeconds = 4.0;
        }
    }

    repaint();
}

void WaveformPanel::toggleCenterPlayhead()
{
    setCenterPlayheadEnabled (! centerPlayheadEnabled);
}

void WaveformPanel::toggleTrimOnly()
{
    if (! hasActiveTrim())
    {
        setTrimOnlyEnabled (false);
        return;
    }

    setTrimOnlyEnabled (! trimOnlyEnabled);

    if (onTrimOnlyChanged != nullptr)
        onTrimOnlyChanged (trimOnlyEnabled);
}

bool WaveformPanel::hasActiveTrim() const noexcept
{
    return timelineSeconds > 1.0e-6
           && (trimStart > 1.0e-6 || trimEnd < 1.0 - 1.0e-6);
}

void WaveformPanel::fitViewToTrimRange()
{
    if (timelineSeconds <= 1.0e-6)
        return;

    const double start = juce::jlimit (0.0, timelineSeconds, trimStart * timelineSeconds);
    const double end = juce::jlimit (start, timelineSeconds, trimEnd * timelineSeconds);

    if (end <= start + 1.0e-6)
        return;

    viewStartSeconds = start;
    viewEndSeconds = end;
    viewFollowsTimeline = start <= 1.0e-5 && end >= timelineSeconds - 1.0e-5;

    if (centerPlayheadEnabled)
    {
        centerSpanSeconds = defaultCenterSpanSeconds();
        applyCenteredPlayheadView (playheadNormalised);
    }

    repaint();
}

void WaveformPanel::updateTrimOnlyButton()
{
    const bool available = hasActiveTrim();
    trimOnlyButton.setMarkerEnabled (available);

    if (! available && trimOnlyEnabled)
        setTrimOnlyEnabled (false);
}

void WaveformPanel::setTrimOnlyEnabled (bool shouldShow)
{
    if (trimOnlyEnabled == shouldShow)
    {
        trimOnlyButton.setActive (trimOnlyEnabled);
        return;
    }

    if (shouldShow && ! hasActiveTrim())
    {
        trimOnlyEnabled = false;
        trimOnlyButton.setActive (false);
        return;
    }

    trimOnlyEnabled = shouldShow;
    trimOnlyButton.setActive (trimOnlyEnabled);

    if (trimOnlyEnabled)
    {
        savedViewStartSeconds = viewStartSeconds;
        savedViewEndSeconds = viewEndSeconds;
        savedViewFollowsTimeline = viewFollowsTimeline;
        hasSavedTrimOnlyView = true;
        fitViewToTrimRange();
    }
    else
    {
        if (hasSavedTrimOnlyView)
        {
            hasSavedTrimOnlyView = false;

            if (timelineSeconds <= 1.0e-6)
            {
                viewStartSeconds = 0.0;
                viewEndSeconds = 0.0;
                viewFollowsTimeline = true;
            }
            else
            {
                const double span = juce::jlimit (0.0, timelineSeconds,
                                                  savedViewEndSeconds - savedViewStartSeconds);
                const double start = juce::jlimit (0.0, juce::jmax (0.0, timelineSeconds - span),
                                                   savedViewStartSeconds);
                viewStartSeconds = start;
                viewEndSeconds = start + span;
                viewFollowsTimeline = savedViewFollowsTimeline
                                      || span >= timelineSeconds - 1.0e-5;
            }

            repaint();
        }
        else
        {
            repaint();
        }
    }

    if (centerPlayheadEnabled)
    {
        centerSpanSeconds = defaultCenterSpanSeconds();
        applyCenteredPlayheadView (playheadNormalised);
        repaint();
    }
}

double WaveformPanel::barGridSeconds() const noexcept
{
    return clipedit::barGridSecondsForBpm (gridBpm);
}

bool WaveformPanel::shouldSnap (const juce::ModifierKeys& mods) const noexcept
{
    return gridEnabled && ! mods.isAltDown();
}

bool WaveformPanel::isViewZoomed() const noexcept
{
    if (timelineSeconds <= 1.0e-6)
        return false;

    return viewStartSeconds > 1.0e-5
           || viewEndSeconds < timelineSeconds - 1.0e-5;
}

double WaveformPanel::visibleSpan() const noexcept
{
    if (timelineSeconds <= 1.0e-6)
        return 0.0;

    return juce::jmax (1.0e-6, viewEndSeconds - viewStartSeconds);
}

double WaveformPanel::minimumVisibleSpan() const noexcept
{
    return juce::jmin (timelineSeconds, 0.25);
}

double WaveformPanel::defaultCenterSpanSeconds() const noexcept
{
    if (timelineSeconds <= 1.0e-6)
        return 4.0;

    const bool trimLocked = trimOnlyEnabled && hasActiveTrim();
    const double rangeStart = trimLocked ? juce::jlimit (0.0, timelineSeconds, trimStart * timelineSeconds) : 0.0;
    const double rangeEnd = trimLocked ? juce::jlimit (rangeStart, timelineSeconds, trimEnd * timelineSeconds) : timelineSeconds;
    const double rangeSpan = juce::jmax (1.0e-6, rangeEnd - rangeStart);

    return juce::jmin (rangeSpan, juce::jlimit (1.0, 8.0, rangeSpan * 0.5));
}

void WaveformPanel::applyCenteredPlayheadView (double normalisedPlayhead)
{
    if (timelineSeconds <= 1.0e-6)
    {
        viewStartSeconds = 0.0;
        viewEndSeconds = 0.0;
        viewFollowsTimeline = true;
        return;
    }

    const bool trimLocked = trimOnlyEnabled && hasActiveTrim();
    const double rangeStart = trimLocked ? juce::jlimit (0.0, timelineSeconds, trimStart * timelineSeconds) : 0.0;
    const double rangeEnd = trimLocked ? juce::jlimit (rangeStart, timelineSeconds, trimEnd * timelineSeconds) : timelineSeconds;
    const double rangeSpan = rangeEnd - rangeStart;

    if (rangeSpan <= 1.0e-6)
        return;

    const double minSpan = juce::jmin (minimumVisibleSpan(), rangeSpan);
    const double desiredSpan = centerSpanSeconds > 1.0e-6 ? centerSpanSeconds
                                                          : defaultCenterSpanSeconds();
    const double span = juce::jlimit (minSpan, rangeSpan, desiredSpan);
    const double playheadSec = juce::jlimit (0.0, 1.0, normalisedPlayhead) * timelineSeconds;
    const double start = juce::jlimit (rangeStart,
                                       juce::jmax (rangeStart, rangeEnd - span),
                                       playheadSec - span * 0.5);

    viewStartSeconds = start;
    viewEndSeconds = start + span;
    viewFollowsTimeline = span >= timelineSeconds - 1.0e-5
                          && start <= 1.0e-5;
}

float WaveformPanel::xForTime (double seconds) const noexcept
{
    const float waveX = contentInset;
    const float waveW = (float) juce::jmax (0, getWidth()) - 2.0f * contentInset;
    const double span = visibleSpan();

    if (waveW <= 1.0f || span <= 0.0)
        return waveX;

    return waveX + (float) ((seconds - viewStartSeconds) / span) * waveW;
}

double WaveformPanel::timeFromX (float x) const noexcept
{
    const float waveX = contentInset;
    const float waveW = (float) juce::jmax (0, getWidth()) - 2.0f * contentInset;
    const double span = visibleSpan();

    if (waveW <= 1.0f || span <= 0.0)
        return 0.0;

    const double norm = juce::jlimit (0.0, 1.0, (double) (x - waveX) / (double) waveW);
    return viewStartSeconds + norm * span;
}

double WaveformPanel::clipTimeFromX (float x) const noexcept
{
    if (timelineSeconds <= 0.0)
        return 0.0;

    return juce::jlimit (0.0, timelineSeconds, timeFromX (x));
}

void WaveformPanel::resetView()
{
    panning = false;

    if (centerPlayheadEnabled)
    {
        centerSpanSeconds = defaultCenterSpanSeconds();
        applyCenteredPlayheadView (playheadNormalised);
        repaint();
        return;
    }

    if (trimOnlyEnabled && hasActiveTrim())
    {
        fitViewToTrimRange();
        return;
    }

    viewFollowsTimeline = true;
    viewStartSeconds = 0.0;
    viewEndSeconds = juce::jmax (0.0, timelineSeconds);
    repaint();
}

void WaveformPanel::zoomAtX (float x, double zoomFactor)
{
    if (timelineSeconds <= 1.0e-6 || zoomFactor <= 0.0)
        return;

    const bool trimLocked = trimOnlyEnabled && hasActiveTrim();
    const double rangeStart = trimLocked ? trimStart * timelineSeconds : 0.0;
    const double rangeEnd = trimLocked ? trimEnd * timelineSeconds : timelineSeconds;
    const double rangeSpan = rangeEnd - rangeStart;

    if (rangeSpan <= 1.0e-6)
        return;

    const double oldSpan = visibleSpan();
    const double minSpan = juce::jmin (minimumVisibleSpan(), rangeSpan);
    const double newSpan = juce::jlimit (minSpan, rangeSpan, oldSpan / zoomFactor);

    if (std::abs (newSpan - oldSpan) < 1.0e-9)
        return;

    if (centerPlayheadEnabled)
    {
        centerSpanSeconds = newSpan;
        applyCenteredPlayheadView (playheadNormalised);
        repaint();
        return;
    }

    const float waveX = contentInset;
    const float waveW = (float) juce::jmax (0, getWidth()) - 2.0f * contentInset;
    const double anchorFraction = waveW > 1.0f
                                      ? juce::jlimit (0.0, 1.0, (double) (x - waveX) / (double) waveW)
                                      : 0.5;
    const double anchorTime = viewStartSeconds + anchorFraction * oldSpan;
    double newStart = anchorTime - anchorFraction * newSpan;
    newStart = juce::jlimit (rangeStart, juce::jmax (rangeStart, rangeEnd - newSpan), newStart);

    viewStartSeconds = newStart;
    viewEndSeconds = newStart + newSpan;
    viewFollowsTimeline = newSpan >= timelineSeconds - 1.0e-5
                          && viewStartSeconds <= 1.0e-5;
    repaint();
}

void WaveformPanel::beginPan (const juce::MouseEvent& e)
{
    if (centerPlayheadEnabled)
        return;

    panning = true;
    seeking = false;
    pendingClipClick = false;
    pendingLane = -1;
    pendingClip = -1;
    ctrlHover = false;
    gainDragActive = false;
    gainDragLane = -1;
    gainDragClip = -1;
    gainDragChanged = false;
    panStartMouseX = e.position.x;
    panStartViewStart = viewStartSeconds;
    panStartViewEnd = viewEndSeconds;
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

double WaveformPanel::playheadSeconds() const noexcept
{
    return juce::jlimit (0.0, 1.0, playheadNormalised) * timelineSeconds;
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
                    || std::abs (a.clips[c].sourceStartSeconds - b.clips[c].sourceStartSeconds) > 1.0e-6
                    || std::abs (a.clips[c].gainDb - b.clips[c].gainDb) > 0.001f
                    || a.clips[c].layer != b.clips[c].layer)
                    return false;
        }

        return true;
    };

    if (lanesEqual())
        return;

    const int previousTrack = (selectedLane >= 0 && selectedLane < (int) clipLanes.size())
                                  ? clipLanes[(size_t) selectedLane].trackIndex
                                  : -1;
    const int previousClip = selectedClip;

    clipLanes = std::move (newLanes);
    draggingClip = false;
    dragLane = -1;
    dragClip = -1;
    dragWholeClip = false;
    pendingClipClick = false;
    pendingLane = -1;
    pendingClip = -1;
    hoverLane = -1;
    hoverClip = -1;
    hoverLeftEdge = false;
    ctrlHover = false;
    gainDragActive = false;
    gainDragLane = -1;
    gainDragClip = -1;
    gainDragChanged = false;
    selectedLane = -1;
    selectedClip = -1;

    // Keep the selection on the same track/clip while editing (trim, move,
    // slice keeps the left piece at the same index, repeated duplicate keeps
    // the source selected).
    if (previousTrack >= 0 && previousClip >= 0)
    {
        for (int li = 0; li < (int) clipLanes.size(); ++li)
        {
            const auto& lane = clipLanes[(size_t) li];

            if (lane.trackIndex == previousTrack && previousClip < (int) lane.clips.size())
            {
                selectedLane = li;
                selectedClip = previousClip;
                break;
            }
        }
    }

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
    dragWholeClip = false;
    pendingClipClick = false;
    hoverLane = -1;
    hoverClip = -1;
    hoverLeftEdge = false;
    ctrlHover = false;
    gainDragActive = false;
    gainDragLane = -1;
    gainDragClip = -1;
    gainDragChanged = false;
    lane.clips.erase (lane.clips.begin() + clipIndex);
    updateLaneLayers (lane);

    if (lane.clips.empty())
        clipLanes.erase (clipLanes.begin() + laneIndex);

    repaint();

    if (onClipDeleteRequested != nullptr)
        onClipDeleteRequested (trackIndex, clipIndex);

    return true;
}

bool WaveformPanel::sliceSelectedClip (bool bypassSnap)
{
    if (! clipEditingEnabled || ! hasSelectedClip())
        return false;

    if (selectedLane < 0 || selectedLane >= (int) clipLanes.size())
        return false;

    const auto& lane = clipLanes[(size_t) selectedLane];

    if (selectedClip < 0 || selectedClip >= (int) lane.clips.size())
        return false;

    const auto& clip = lane.clips[(size_t) selectedClip];
    const double rawCut = playheadSeconds();
    double cut = rawCut;

    if (! bypassSnap && gridEnabled)
    {
        const double grid = barGridSeconds();

        if (grid > 1.0e-6)
        {
            const double length = clip.endSeconds - clip.startSeconds;
            const double minLength = juce::jmin (clipedit::minClipSeconds, length * 0.25);
            const double snapped = clipedit::snapToGrid (rawCut, grid);

            if (snapped > clip.startSeconds + minLength
                && snapped < clip.endSeconds - minLength)
                cut = snapped;
        }
    }

    if (onClipSliceRequested != nullptr)
        onClipSliceRequested (lane.trackIndex, selectedClip, cut);

    return true;
}

bool WaveformPanel::duplicateSelectedClip (bool bypassSnap)
{
    if (! clipEditingEnabled || ! hasSelectedClip())
        return false;

    if (selectedLane < 0 || selectedLane >= (int) clipLanes.size())
        return false;

    const auto& lane = clipLanes[(size_t) selectedLane];

    if (selectedClip < 0 || selectedClip >= (int) lane.clips.size())
        return false;

    const double grid = (! bypassSnap && gridEnabled) ? barGridSeconds() : 0.0;

    if (onClipDuplicateRequested != nullptr)
        onClipDuplicateRequested (lane.trackIndex, selectedClip, grid);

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
        dragWholeClip = false;
        pendingClipClick = false;
        hoverLane = -1;
        hoverClip = -1;
        hoverLeftEdge = false;
        ctrlHover = false;
        gainDragActive = false;
        gainDragLane = -1;
        gainDragClip = -1;
        gainDragChanged = false;
        selectedLane = -1;
        selectedClip = -1;
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        repaint();
    }
}

void WaveformPanel::setSoloModeActive (bool active)
{
    if (soloModeActive == active)
        return;

    soloModeActive = active;
    zoomKnob.setEnabled (soloModeActive);
    zoomKnob.setMouseCursor (soloModeActive ? juce::MouseCursor::UpDownResizeCursor
                                            : juce::MouseCursor::NormalCursor);
    zoomKnob.repaint();
    repaint();
}

void WaveformPanel::setVerticalZoom (float value)
{
    zoomKnob.setValue (juce::jlimit (0.0f, 1.0f, value), false);
    repaint();
}

std::vector<WaveformPanel::VisibleClipSegment> WaveformPanel::visibleClipSegments (int laneIndex) const
{
    std::vector<VisibleClipSegment> result;

    if (laneIndex < 0 || laneIndex >= (int) clipLanes.size() || timelineSeconds <= 0.0)
        return result;

    const auto& lane = clipLanes[(size_t) laneIndex];
    std::vector<int> layers = lane.layers;
    std::sort (layers.begin(), layers.end(), [] (int a, int b) { return a > b; });
    std::vector<std::pair<double, double>> covered;

    for (int layer : layers)
    {
        for (int ci = 0; ci < (int) lane.clips.size(); ++ci)
        {
            const auto& clip = lane.clips[(size_t) ci];

            if (clip.layer != layer || clip.endSeconds <= clip.startSeconds + 1.0e-7)
                continue;

            std::vector<std::pair<double, double>> pieces;
            pieces.emplace_back (clip.startSeconds, clip.endSeconds);

            for (const auto& blocked : covered)
            {
                if (pieces.empty())
                    break;

                std::vector<std::pair<double, double>> next;

                for (const auto& piece : pieces)
                {
                    if (blocked.second <= piece.first + 1.0e-7
                        || blocked.first >= piece.second - 1.0e-7)
                    {
                        next.push_back (piece);
                        continue;
                    }

                    if (piece.first < blocked.first - 1.0e-7)
                        next.emplace_back (piece.first, std::min (piece.second, blocked.first));

                    if (piece.second > blocked.second + 1.0e-7)
                        next.emplace_back (std::max (piece.first, blocked.second), piece.second);
                }

                pieces.swap (next);
            }

            for (const auto& piece : pieces)
                if (piece.second > piece.first + 1.0e-7)
                    result.push_back ({ ci, piece.first, piece.second });

            covered.emplace_back (clip.startSeconds, clip.endSeconds);
        }
    }

    std::sort (result.begin(), result.end(),
               [] (const VisibleClipSegment& a, const VisibleClipSegment& b)
               {
                   if (std::abs (a.startSeconds - b.startSeconds) > 1.0e-9)
                       return a.startSeconds < b.startSeconds;

                   return a.clipIndex < b.clipIndex;
               });
    return result;
}

juce::Rectangle<float> WaveformPanel::clipRectForSpan (int laneIndex, double startSeconds,
                                                       double endSeconds) const
{
    if (laneIndex < 0 || laneIndex >= (int) clipLanes.size() || timelineSeconds <= 0.0)
        return {};

    const int laneCount = (int) clipLanes.size();
    const float totalH = (float) getHeight() - 4.0f;
    const float slotH = totalH / (float) juce::jmax (1, laneCount);
    const float gap = laneCount > 1 ? 2.0f : 0.0f;
    const float laneY = 2.0f + (float) laneIndex * slotH + gap * 0.5f;
    const float laneH = juce::jmax (4.0f, slotH - gap);
    const float x0 = xForTime (startSeconds);
    const float x1 = xForTime (endSeconds);

    return { x0, laneY, juce::jmax (2.0f, x1 - x0), laneH };
}

bool WaveformPanel::findClipAt (juce::Point<float> position, int& laneIndex, int& clipIndex) const
{
    if (clipLanes.empty() || timelineSeconds <= 0.0)
        return false;

    for (int li = 0; li < (int) clipLanes.size(); ++li)
    {
        for (const auto& segment : visibleClipSegments (li))
        {
            const auto rect = clipRectForSpan (li, segment.startSeconds, segment.endSeconds);

            if (rect.contains (position))
            {
                laneIndex = li;
                clipIndex = segment.clipIndex;
                return true;
            }
        }
    }

    return false;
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
        for (const auto& segment : visibleClipSegments (li))
        {
            const auto rect = clipRectForSpan (li, segment.startSeconds, segment.endSeconds);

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
                clipIndex = segment.clipIndex;
                leftEdge = true;
                found = true;
            }
            else if (dr <= handleW && dr < bestDistance)
            {
                bestDistance = dr;
                laneIndex = li;
                clipIndex = segment.clipIndex;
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

    const bool dark = skin3d::isDark();
    const auto ink = theme::light::ink;
    const int laneCount = (int) clipLanes.size();

    auto drawClip = [&] (int li, int ci, juce::Rectangle<float> rect, bool preview)
    {
        const auto& lane = clipLanes[(size_t) li];

        if (ci < 0 || ci >= (int) lane.clips.size())
            return;

        const auto& clip = lane.clips[(size_t) ci];
        const float radius = juce::jmin (8.0f, rect.getHeight() * 0.28f);
        const bool isDragged = preview || (draggingClip && li == dragLane && ci == dragClip);
        const bool isHovered = ! preview && hoverLane == li && hoverClip == ci;
        const bool isSelected = ! preview && selectedLane == li && selectedClip == ci;
        const bool isGainDrag = gainDragActive && li == gainDragLane && ci == gainDragClip;
        const bool showGainLine = isGainDrag || (ctrlHover && isHovered);

        g.setColour (dark ? lane.colour.withAlpha (isDragged || isSelected || isGainDrag ? 0.18f : 0.11f)
                          : ink.withAlpha (isDragged || isSelected || isGainDrag ? 0.24f : 0.14f));
        g.fillRoundedRectangle (rect, radius);
        g.setColour (lane.colour.withAlpha (isDragged || isHovered || isSelected || isGainDrag ? 1.0f : (dark ? 0.85f : 0.88f)));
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
            theme::drawText (g, lane.name.toUpperCase(),
                             { rect.getX() + 8.0f, rect.getY() + 3.4f,
                               rect.getWidth() - 16.0f, juce::jmin (12.0f, rect.getHeight() - 4.0f) },
                             juce::Justification::centredLeft,
                             theme::font (theme::Weight::medium, 8.5f, 0.08f),
                             lane.colour.withAlpha (dark ? 0.90f : 0.95f));
        }

        if (showGainLine && rect.getWidth() >= 18.0f && rect.getHeight() >= 10.0f)
        {
            const float margin = juce::jmin (6.0f, rect.getHeight() * 0.22f);
            const float usable = juce::jmax (2.0f, rect.getHeight() - 2.0f * margin);
            const float lineY = rect.getBottom() - margin
                                - clipGainNormalised (clip.gainDb) * usable;
            const float lineX0 = rect.getX() + 5.0f;
            const float lineX1 = rect.getRight() - 5.0f;
            const auto lineColour = dark ? theme::light::cream : ink;

            g.setColour (juce::Colours::black.withAlpha (dark ? 0.55f : 0.24f));
            g.drawLine (lineX0, lineY + 1.0f, lineX1, lineY + 1.0f, 2.6f);
            g.setColour (lineColour.withAlpha (0.95f));
            g.drawLine (lineX0, lineY, lineX1, lineY, 1.5f);

            const float handleX = rect.getCentreX();
            const float handleR = juce::jlimit (2.4f, 3.8f, rect.getHeight() * 0.11f);
            g.setColour (lineColour);
            g.fillEllipse (handleX - handleR, lineY - handleR, handleR * 2.0f, handleR * 2.0f);
            g.setColour (lane.colour);
            g.drawEllipse (handleX - handleR, lineY - handleR, handleR * 2.0f, handleR * 2.0f, 1.2f);

            if (rect.getWidth() >= 78.0f && rect.getHeight() >= 20.0f)
            {
                constexpr float tagW = 58.0f;
                constexpr float tagH = 13.0f;
                const juce::Rectangle<float> tag (
                    rect.getRight() - tagW - 4.0f,
                    juce::jlimit (rect.getY() + 2.0f,
                                  juce::jmax (rect.getY() + 2.0f, rect.getBottom() - tagH - 2.0f),
                                  lineY - tagH * 0.5f),
                    tagW, tagH);

                g.setColour (juce::Colour (0xff151515).withAlpha (0.88f));
                g.fillRoundedRectangle (tag, 3.5f);
                g.setColour (lineColour.withAlpha (0.85f));
                g.drawRoundedRectangle (tag, 3.5f, 1.0f);
                theme::drawText (g, clipGainDbText (clip.gainDb), tag,
                                 juce::Justification::centred,
                                 theme::font (theme::Weight::semibold, 8.0f, 0.04f),
                                 lineColour);
            }
        }
    };

    // One row per soloed track: clips are resolved by layer priority (highest
    // layer wins where it covers the timeline), so overdub/punch takes replace
    // the affected segment instead of being stacked in separate rows.
    for (int li = 0; li < laneCount; ++li)
    {
        for (const auto& segment : visibleClipSegments (li))
        {
            if (draggingClip && li == dragLane && segment.clipIndex == dragClip)
                continue;

            drawClip (li, segment.clipIndex,
                      clipRectForSpan (li, segment.startSeconds, segment.endSeconds), false);
        }

        if (draggingClip && li == dragLane)
            drawClip (li, dragClip, clipRectForSpan (li, dragNewStart, dragNewEnd), true);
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

    if (std::abs (seconds - timelineSeconds) <= 1.0e-6)
        return;

    const double previous = timelineSeconds;
    timelineSeconds = seconds;

    if (timelineSeconds <= 1.0e-6)
    {
        viewStartSeconds = 0.0;
        viewEndSeconds = 0.0;
        viewFollowsTimeline = true;
    }
    else if (centerPlayheadEnabled)
    {
        if (centerSpanSeconds <= 1.0e-6)
            centerSpanSeconds = defaultCenterSpanSeconds();

        applyCenteredPlayheadView (playheadNormalised);
    }
    else if (viewFollowsTimeline || previous <= 1.0e-6)
    {
        viewStartSeconds = 0.0;
        viewEndSeconds = timelineSeconds;
        viewFollowsTimeline = true;
    }
    else
    {
        const double span = juce::jlimit (minimumVisibleSpan(), timelineSeconds,
                                          juce::jmax (1.0e-6, viewEndSeconds - viewStartSeconds));
        const double start = juce::jlimit (0.0, juce::jmax (0.0, timelineSeconds - span),
                                           viewStartSeconds);
        viewStartSeconds = start;
        viewEndSeconds = start + span;
        viewFollowsTimeline = span >= timelineSeconds - 1.0e-5 && start <= 1.0e-5;
    }

    if (centerPlayheadEnabled)
    {
        updateTrimOnlyButton();
        applyCenteredPlayheadView (playheadNormalised);
    }
    else if (trimOnlyEnabled && hasActiveTrim())
    {
        fitViewToTrimRange();
    }
    else
    {
        updateTrimOnlyButton();
    }

    repaint();
}

void WaveformPanel::setMarkerButtonsEnabled (bool shouldEnable)
{
    markInButton.setMarkerEnabled (shouldEnable);
    markOutButton.setMarkerEnabled (shouldEnable);
    punchButton.setMarkerEnabled (shouldEnable);
    punchOutButton.setMarkerEnabled (shouldEnable);
}

void WaveformPanel::refreshThemeColours()
{
    const auto waveformInk = waveformInkColour();

    gridButton.setAccentColour (waveformInk);
    centerButton.setAccentColour (waveformInk);
    trimOnlyButton.setAccentColour (waveformInk);
    markInButton.setAccentColour (waveformInk);
    markOutButton.setAccentColour (waveformInk);
    punchButton.setAccentColour (waveformInk);
    punchOutButton.setAccentColour (waveformInk);
    zoomKnob.repaint();
    repaint();
}

void WaveformPanel::resized()
{
    // Compact marker/view buttons tucked into the top-right corner of the screen.
    const float gap = 4.0f;
    const float zoomW = 20.0f;
    const float zoomGap = 6.0f;
    const float gridW = 46.0f;
    const float viewGap = 4.0f;
    const float centerW = 54.0f;
    const float gridGap = 10.0f;
    const float onlyW = 34.0f;
    const float inW = 34.0f;
    const float outW = 36.0f;
    const float punchInW = 62.0f;
    const float punchOutW = 70.0f;
    const float totalW = zoomW + zoomGap + gridW + viewGap + centerW + gridGap
                         + inW + gap + onlyW + gap + outW + gap + punchInW + gap + punchOutW;
    const float btnH = 18.0f;
    const float y = 3.0f;
    float x = (float) getWidth() - 8.0f - totalW;

    zoomKnob.setBounds ((int) std::lround (x),
                        (int) std::lround (y + (btnH - zoomW) * 0.5f),
                        (int) std::lround (zoomW), (int) std::lround (zoomW));
    x += zoomW + zoomGap;

    gridButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                          (int) std::lround (gridW), (int) std::lround (btnH));
    x += gridW + viewGap;
    centerButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                            (int) std::lround (centerW), (int) std::lround (btnH));
    x += centerW + gridGap;
    markInButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                            (int) std::lround (inW), (int) std::lround (btnH));
    x += inW + gap;
    trimOnlyButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                              (int) std::lround (onlyW), (int) std::lround (btnH));
    x += onlyW + gap;
    markOutButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                             (int) std::lround (outW), (int) std::lround (btnH));
    x += outW + gap;
    punchButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                           (int) std::lround (punchInW), (int) std::lround (btnH));
    x += punchInW + gap;
    punchOutButton.setBounds ((int) std::lround (x), (int) std::lround (y),
                              (int) std::lround (punchOutW), (int) std::lround (btnH));
}

void WaveformPanel::setOverview (const std::vector<float>& peaks, double playheadPosition,
                                 bool hasAudioIn, double peaksTimelineSeconds)
{
    // Repaint when the playhead has moved at least ~1/4 pixel on screen. The
    // stored position is only advanced when repainting, so slow movement on
    // long timelines accumulates instead of being swallowed every tick.
    const double width = (double) juce::jmax (1, getWidth());
    const double clampedPlayhead = juce::jlimit (0.0, 1.0, playheadPosition);
    const double visibleFraction = timelineSeconds > 1.0e-6
                                       ? juce::jlimit (1.0e-6, 1.0, visibleSpan() / timelineSeconds)
                                       : 1.0;
    const double onScreenWidth = width / visibleFraction;
    const bool playheadMoved = std::abs (clampedPlayhead - playheadNormalised) * onScreenWidth >= 0.25;
    const double newOverviewSeconds = peaksTimelineSeconds > 0.0
                                          ? peaksTimelineSeconds
                                          : (peaks.empty() ? 0.0 : timelineSeconds);
    bool viewMoved = false;

    if (centerPlayheadEnabled && ! seeking)
    {
        const double oldViewStart = viewStartSeconds;
        const double oldViewEnd = viewEndSeconds;

        applyCenteredPlayheadView (clampedPlayhead);
        viewMoved = std::abs (viewStartSeconds - oldViewStart) > 1.0e-9
                    || std::abs (viewEndSeconds - oldViewEnd) > 1.0e-9;
    }

    const bool changed = overviewPeaks != peaks
                         || playheadMoved
                         || viewMoved
                         || hasAudio != hasAudioIn
                         || std::abs (newOverviewSeconds - overviewTimelineSeconds) > 1.0e-6;

    overviewPeaks = peaks;
    overviewTimelineSeconds = newOverviewSeconds;
    hasAudio = hasAudioIn;

    if (changed)
    {
        playheadNormalised = clampedPlayhead;
        repaint();
    }
}

void WaveformPanel::beginLiveCapture (double startSeconds)
{
    liveCaptureActive = true;
    liveCaptureStartSeconds = juce::jmax (0.0, startSeconds);
    liveCaptureEndSeconds = liveCaptureStartSeconds;
    livePeaks.clear();
    repaint();
}

void WaveformPanel::updateLiveCaptureEnd (double endSeconds)
{
    if (! liveCaptureActive)
        return;

    const double clamped = juce::jmax (liveCaptureStartSeconds, endSeconds);

    if (clamped > liveCaptureEndSeconds)
        liveCaptureEndSeconds = clamped;
}

void WaveformPanel::pushLiveCapturePeak (double timeSeconds, float amplitude)
{
    if (! liveCaptureActive)
        return;

    LivePeak peak;
    peak.timeSeconds = juce::jmax (liveCaptureStartSeconds, timeSeconds);
    peak.amplitude = juce::jlimit (0.0f, 1.0f, amplitude);

    if (! livePeaks.empty() && peak.timeSeconds < livePeaks.back().timeSeconds)
        peak.timeSeconds = livePeaks.back().timeSeconds;

    livePeaks.push_back (peak);
    liveCaptureEndSeconds = juce::jmax (liveCaptureEndSeconds, peak.timeSeconds);
    repaint();
}

void WaveformPanel::clearLiveCapture()
{
    if (! liveCaptureActive && livePeaks.empty())
        return;

    liveCaptureActive = false;
    liveCaptureStartSeconds = 0.0;
    liveCaptureEndSeconds = 0.0;
    livePeaks.clear();
    repaint();
}

float WaveformPanel::liveAmplitudeAt (double timeSeconds) const noexcept
{
    if (livePeaks.empty())
        return 0.0f;

    if (timeSeconds <= livePeaks.front().timeSeconds)
        return livePeaks.front().amplitude;

    if (timeSeconds >= livePeaks.back().timeSeconds)
        return livePeaks.back().amplitude;

    auto it = std::lower_bound (livePeaks.begin(), livePeaks.end(), timeSeconds,
                                [] (const LivePeak& peak, double time)
                                {
                                    return peak.timeSeconds < time;
                                });

    if (it == livePeaks.begin())
        return it->amplitude;

    if (it == livePeaks.end())
        return livePeaks.back().amplitude;

    const auto& hi = *it;
    const auto& lo = *(it - 1);
    const double span = hi.timeSeconds - lo.timeSeconds;

    if (span <= 1.0e-9)
        return hi.amplitude;

    const float mix = (float) ((timeSeconds - lo.timeSeconds) / span);
    return lo.amplitude + (hi.amplitude - lo.amplitude) * mix;
}

void WaveformPanel::setTrim (double startNormalised, double endNormalised)
{
    startNormalised = juce::jlimit (0.0, 1.0, startNormalised);
    endNormalised = juce::jlimit (startNormalised, 1.0, endNormalised);

    // IN / OUT buttons are toggles lit while their marker is active.
    markInButton.setActive (startNormalised > 1.0e-6);
    markOutButton.setActive (endNormalised < 1.0 - 1.0e-6);

    if (std::abs (startNormalised - trimStart) < 1.0e-6
        && std::abs (endNormalised - trimEnd) < 1.0e-6)
    {
        updateTrimOnlyButton();
        return;
    }

    trimStart = startNormalised;
    trimEnd = endNormalised;

    if (! hasActiveTrim())
    {
        if (trimOnlyEnabled)
            setTrimOnlyEnabled (false);

        updateTrimOnlyButton();
    }
    else
    {
        updateTrimOnlyButton();

        if (trimOnlyEnabled)
            fitViewToTrimRange();
    }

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
    const float verticalZoomFactor = soloModeActive
                                         ? std::pow (2.0f, (zoomKnob.getValue()
                                                            - WaveformZoomKnob::defaultValue) * 4.0f)
                                         : 1.0f;
    const float ampScale = (18.0f / 40.0f) * waveH * verticalZoomFactor;
    const bool dark = skin3d::isDark();

    const bool hasOverview = hasAudio && overviewPeaks.size() >= 2
                             && overviewTimelineSeconds > 1.0e-6;
    const double liveEnd = juce::jmax (liveCaptureEndSeconds,
                                       livePeaks.empty() ? liveCaptureStartSeconds
                                                         : livePeaks.back().timeSeconds);
    const bool hasLive = liveCaptureActive && ! livePeaks.empty()
                         && timelineSeconds > 1.0e-6
                         && liveEnd > liveCaptureStartSeconds + 1.0e-9;
    std::vector<float> values;

    if (hasOverview || hasLive)
    {
        // Resample the overview to the pixel width across the visible time
        // range; when recording, replace only the live-captured time interval
        // with the incoming waveform (the rest of the overview/view stays put).
        const int sampleCount = juce::jlimit (2, 4096, (int) std::ceil (waveW) + 1);
        values.assign ((size_t) sampleCount, 0.0f);
        const double span = viewEndSeconds - viewStartSeconds;
        const double overviewN = (double) overviewPeaks.size();

        for (int i = 0; i < sampleCount; ++i)
        {
            const double t = (double) i / (double) (sampleCount - 1);
            const double time = viewStartSeconds + span * t;
            float value = 0.0f;

            if (hasOverview && time >= 0.0 && time <= overviewTimelineSeconds + 1.0e-9)
            {
                const double u = juce::jlimit (0.0, 1.0, time / overviewTimelineSeconds);
                const double bin = juce::jlimit (0.0, overviewN - 1.0, u * (overviewN - 1.0));
                const int i0 = (int) std::floor (bin);
                const int i1 = juce::jmin ((int) overviewN - 1, i0 + 1);
                const double frac = bin - (double) i0;
                value = (float) (overviewPeaks[(size_t) i0]
                                 + (overviewPeaks[(size_t) i1]
                                    - overviewPeaks[(size_t) i0]) * frac);
            }

            if (hasLive && time >= liveCaptureStartSeconds && time <= liveEnd + 1.0e-9)
                value = liveAmplitudeAt (time);

            values[(size_t) i] = value;
        }
    }

    const float viewLeft = waveX;
    const float viewRight = waveX + waveW;
    const float lineTop = waveY - 5.0f;
    const float lineBottom = waveY + waveH + 4.0f;
    const bool hasTrimIn = trimStart > 1.0e-6;
    const bool hasTrimOut = trimEnd < 1.0 - 1.0e-6;
    const float inX = xForTime (trimStart * timelineSeconds);
    const float outX = xForTime (trimEnd * timelineSeconds);
    const bool hideOutsideTrim = trimOnlyEnabled && timelineSeconds > 0.0
                                 && (hasTrimIn || hasTrimOut);
    const float trimClipLeft = hideOutsideTrim ? juce::jlimit (viewLeft, viewRight, inX) : viewLeft;
    const float trimClipRight = hideOutsideTrim ? juce::jlimit (viewLeft, viewRight, outX) : viewRight;
    const bool trimClipValid = trimClipRight > trimClipLeft + 0.01f;

    auto clipToTrimIfNeeded = [&] (juce::Graphics& gr)
    {
        if (! hideOutsideTrim)
            return;

        gr.reduceClipRegion ((int) std::floor (trimClipLeft), 0,
                             (int) std::ceil (trimClipRight - trimClipLeft) + 1,
                             getHeight());
    };

    // ---- Waveform envelope --------------------------------------------------
    if (! (hideOutsideTrim && ! trimClipValid))
    {
        g.saveState();
        clipToTrimIfNeeded (g);

        if (values.size() < 2)
        {
            // Empty state: a flat centre line instead of a row of dots.
            g.setColour (dark ? theme::dark::waveformInk.withAlpha (0.65f)
                              : theme::light::waveformInk.withAlpha (0.62f));
            g.fillRoundedRectangle (waveX, cy - 1.0f, waveW, 2.0f, 1.0f);
        }
        else
        {
            // Traditional filled waveform: a symmetric envelope (top edge left
            // to right, bottom edge right back to left) closed and filled with
            // the accent colour, plus a thin brighter outline for crisp edges.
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

            const auto waveColour = dark ? theme::dark::waveformInk : theme::light::waveformInk;
            g.setColour (waveColour.withAlpha (dark ? 0.80f : 0.76f));
            g.fillPath (shape);
            g.setColour (waveColour);
            g.strokePath (shape, juce::PathStrokeType (1.1f,
                                                       juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }

        g.restoreState();
    }

    // All waveform/overlay drawing below is clipped to the visor area so a
    // zoomed clip or marker outside the visible range never leaks over the
    // surrounding faceplate or corner buttons.
    g.saveState();
    g.reduceClipRegion ((int) std::floor (viewLeft), 0,
                        (int) std::ceil (waveW) + 1, getHeight());

    if (hideOutsideTrim)
    {
        if (! trimClipValid)
        {
            g.restoreState();
            return;
        }

        clipToTrimIfNeeded (g);
    }

    // ---- Minimalist bar/beat tick grid --------------------------------------
    if (gridEnabled && timelineSeconds > 0.0)
    {
        const double bpm = (double) juce::jlimit (30.0f, 300.0f, gridBpm);
        const double beatSeconds = 60.0 / bpm;
        const double barSeconds = 4.0 * beatSeconds;
        const double viewSpan = viewEndSeconds - viewStartSeconds;
        const float height = (float) getHeight();
        const float edgeInset = 2.0f;
        const float barTickLength = juce::jlimit (8.0f, 13.0f, height * 0.16f);
        const float beatTickLength = juce::jmax (4.0f, barTickLength * 0.55f);
        const float beatSpacingPx = viewSpan > 1.0e-9
                                        ? (float) (beatSeconds / viewSpan) * waveW
                                        : 0.0f;
        const bool showBeatTicks = beatSpacingPx >= 6.0f;
        const auto gridColour = dark ? theme::dark::waveformInk
                                     : theme::light::waveformInk;

        auto drawEdgeTick = [&] (double timeSeconds, float length, float thickness, float alpha)
        {
            const float x = xForTime (timeSeconds);

            if (x < viewLeft - 0.5f || x > viewRight + 0.5f)
                return;

            g.setColour (gridColour.withAlpha (alpha));
            g.drawLine (x, edgeInset, x, edgeInset + length, thickness);
            g.drawLine (x, height - edgeInset - length, x, height - edgeInset, thickness);
        };

        if (showBeatTicks)
        {
            const int firstBeat = juce::jmax (0, (int) std::floor (viewStartSeconds / beatSeconds + 1.0e-9));
            const int lastBeat = (int) std::floor (viewEndSeconds / beatSeconds + 1.0e-9);

            for (int beat = firstBeat; beat <= lastBeat; ++beat)
            {
                if (beat % 4 == 0)
                    continue;

                drawEdgeTick ((double) beat * beatSeconds, beatTickLength, 1.0f, 0.26f);
            }
        }

        const int firstBar = juce::jmax (0, (int) std::floor (viewStartSeconds / barSeconds + 1.0e-9));
        const int lastBar = (int) std::floor (viewEndSeconds / barSeconds + 1.0e-9);

        for (int bar = firstBar; bar <= lastBar; ++bar)
            drawEdgeTick ((double) bar * barSeconds, barTickLength, 1.3f, 0.52f);
    }

    // ---- Solo clip lanes ----------------------------------------------------
    drawClipLanes (g, waveX, waveW);

    // ---- IN / OUT trim range ------------------------------------------------
    // No frame here: the black glass display window is baked into the 3D
    // faceplate behind this component.
    auto drawTrimRangeMarkers = [&] (bool drawShading, bool drawMarkers)
    {
        if (hasTrimIn)
        {
            const auto trimColour = dark ? theme::colours::coral : theme::light::waveformTrim;
            const float shadeRight = juce::jlimit (viewLeft, viewRight, inX);

            if (drawShading && shadeRight > viewLeft)
            {
                g.setColour (dark ? theme::colours::bg.withAlpha (0.78f)
                                  : theme::light::waveformInk.withAlpha (0.40f));
                g.fillRect (juce::Rectangle<float> (viewLeft, lineTop, shadeRight - viewLeft,
                                                    lineBottom - lineTop));
            }

            if (drawMarkers && inX >= viewLeft - 0.5f && inX <= viewRight + 0.5f)
            {
                g.setColour (trimColour);
                g.drawLine (inX, lineTop, inX, lineBottom, 1.8f);

                juce::Path flag;
                flag.addTriangle (inX, lineTop, inX + 8.0f, lineTop + 4.0f, inX, lineTop + 8.0f);
                g.fillPath (flag);
                theme::drawText (g, "IN", { inX + 5.0f, lineTop + 8.0f, 34.0f, 12.0f },
                                 juce::Justification::centredLeft,
                                 theme::font (theme::Weight::semibold, 9.0f, 0.08f), trimColour);
            }
        }

        if (hasTrimOut)
        {
            const auto trimColour = dark ? theme::colours::coral : theme::light::waveformTrim;
            const float shadeLeft = juce::jlimit (viewLeft, viewRight, outX);

            if (drawShading && shadeLeft < viewRight)
            {
                g.setColour (dark ? theme::colours::bg.withAlpha (0.78f)
                                  : theme::light::waveformInk.withAlpha (0.40f));
                g.fillRect (juce::Rectangle<float> (shadeLeft, lineTop, viewRight - shadeLeft,
                                                    lineBottom - lineTop));
            }

            if (drawMarkers && outX >= viewLeft - 0.5f && outX <= viewRight + 0.5f)
            {
                g.setColour (trimColour);
                g.drawLine (outX, lineTop, outX, lineBottom, 1.8f);

                juce::Path flag;
                flag.addTriangle (outX, lineTop, outX - 8.0f, lineTop + 4.0f, outX, lineTop + 8.0f);
                g.fillPath (flag);
                theme::drawText (g, "OUT", { outX - 41.0f, lineTop + 8.0f, 36.0f, 12.0f },
                                 juce::Justification::centredRight,
                                 theme::font (theme::Weight::semibold, 9.0f, 0.08f), trimColour);
            }
        }
    };

    drawTrimRangeMarkers (! hideOutsideTrim, ! hideOutsideTrim);

    if (punchMarkerVisible)
    {
        {
            const float punchX = xForTime (punchMarker * timelineSeconds);
            const juce::Colour punchColour = dark ? theme::colours::green
                                                  : theme::light::waveformPunch;

            if (punchX >= viewLeft - 0.5f && punchX <= viewRight + 0.5f)
            {
                g.setColour (punchColour.withAlpha (0.22f));
                g.drawLine (punchX, lineTop, punchX, lineBottom, 4.0f);
                g.setColour (punchColour);
                g.drawLine (punchX, lineTop, punchX, lineBottom, 1.8f);

                juce::Path flag;
                flag.addTriangle (punchX, lineTop, punchX + 8.0f, lineTop + 4.0f, punchX, lineTop + 8.0f);
                g.fillPath (flag);
                theme::drawText (g, "PUNCH IN", { punchX + 5.0f, lineTop + 8.0f, 62.0f, 12.0f },
                                 juce::Justification::centredLeft,
                                 theme::font (theme::Weight::semibold, 9.0f, 0.08f), punchColour);
            }
        }

        if (punchOutMarkerVisible)
        {
            const float punchOutX = xForTime (punchOutMarker * timelineSeconds);
            const juce::Colour punchOutColour = dark ? theme::colours::green
                                                     : theme::light::waveformPunch;

            if (punchOutX >= viewLeft - 0.5f && punchOutX <= viewRight + 0.5f)
            {
                g.setColour (punchOutColour.withAlpha (0.22f));
                g.drawLine (punchOutX, lineTop, punchOutX, lineBottom, 4.0f);
                g.setColour (punchOutColour);
                g.drawLine (punchOutX, lineTop, punchOutX, lineBottom, 1.8f);

                juce::Path flag;
                flag.addTriangle (punchOutX, lineTop, punchOutX - 8.0f, lineTop + 4.0f, punchOutX, lineTop + 8.0f);
                g.fillPath (flag);
                theme::drawText (g, "PUNCH OUT", { punchOutX - 70.0f, lineTop + 8.0f, 64.0f, 12.0f },
                                 juce::Justification::centredRight,
                                 theme::font (theme::Weight::semibold, 9.0f, 0.08f), punchOutColour);
            }
        }
    }

    if (hasAudio || hasLive)
    {
        const float px = xForTime (playheadNormalised * timelineSeconds);

        if (px >= viewLeft - 0.5f && px <= viewRight + 0.5f)
        {
            g.setColour (dark ? theme::dark::waveformInk.withAlpha (0.95f)
                              : theme::light::waveformInk.withAlpha (0.90f));
            g.drawLine (px, waveY - 4.0f, px, waveY + waveH + 4.0f, 1.8f);
        }
    }

    g.restoreState();
}

void WaveformPanel::seekFromPosition (juce::Point<float> position)
{
    if (timelineSeconds <= 0.0)
        return;

    const double normalised = juce::jlimit (0.0, 1.0, timeFromX (position.x) / timelineSeconds);

    if (onSeekRequested != nullptr)
        onSeekRequested (normalised);
}

void WaveformPanel::mouseDown (const juce::MouseEvent& e)
{
    if (zoomKnob.getBounds().contains (e.getPosition()))
        return;

    if (e.mods.isPopupMenu())
    {
        int lane = -1;
        int clip = -1;

        if (clipEditingEnabled && findClipAt (e.position, lane, clip))
        {
            selectedLane = lane;
            selectedClip = clip;
            repaint();

            const auto& c = clipLanes[(size_t) lane].clips[(size_t) clip];
            const double length = c.endSeconds - c.startSeconds;
            const double minLength = juce::jmin (clipedit::minClipSeconds, length * 0.25);
            const double ph = playheadSeconds();
            const bool canSlice = length > minLength * 2.0
                                  && ph > c.startSeconds + minLength
                                  && ph < c.endSeconds - minLength;

            juce::PopupMenu menu;
            menu.addItem (1, "Slice at playhead (S)", canSlice);
            menu.addItem (2, "Duplicate clip (Ctrl+D)");
            menu.addSeparator();
            menu.addItem (3, "Delete clip");

            juce::Component::SafePointer<WaveformPanel> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options()
                                    .withTargetComponent (this)
                                    .withMousePosition(),
                                [safe] (int result)
                                {
                                    if (safe == nullptr || result == 0)
                                        return;

                                    if (result == 1)
                                        safe->sliceSelectedClip();
                                    else if (result == 2)
                                        safe->duplicateSelectedClip();
                                    else if (result == 3)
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

    if (e.mods.isMiddleButtonDown())
    {
        beginPan (e);
        return;
    }

    // Ctrl + click over a clip starts dragging its clip gain line (vertical
    // mouse movement, 0.5 dB/px or 0.1 dB/px with Shift).
    if (clipEditingEnabled && e.mods.isCommandDown() && ! clipLanes.empty())
    {
        int gainLane = -1;
        int gainClip = -1;

        if (findClipAt (e.position, gainLane, gainClip))
        {
            setTooltip ({});
            selectedLane = gainLane;
            selectedClip = gainClip;
            hoverLane = gainLane;
            hoverClip = gainClip;
            hoverLeftEdge = false;
            ctrlHover = true;
            pendingClipClick = false;
            draggingClip = false;
            dragWholeClip = false;
            seeking = false;
            gainDragActive = true;
            gainDragLane = gainLane;
            gainDragClip = gainClip;
            gainDragStartY = e.position.y;
            gainDragStartDb = clampClipGainDb (
                clipLanes[(size_t) gainLane].clips[(size_t) gainClip].gainDb);
            gainDragChanged = false;
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            repaint();
            return;
        }

        ctrlHover = false;
    }

    pendingClipClick = false;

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
            dragWholeClip = false;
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

        if (bodyLane >= 0 && bodyClip >= 0)
        {
            // Body press: select + remember a potential move drag; a plain
            // click (no drag) seeks to the clicked position on mouseUp.
            pendingClipClick = true;
            pendingLane = bodyLane;
            pendingClip = bodyClip;
            pendingClickPos = e.position;
            pendingClickTime = clipTimeFromX (e.position.x);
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
    if (panning)
    {
        if (timelineSeconds <= 1.0e-6)
            return;

        const float waveW = (float) getWidth() - 2.0f * contentInset;
        const double span = panStartViewEnd - panStartViewStart;
        const bool trimLocked = trimOnlyEnabled && hasActiveTrim();
        const double rangeStart = trimLocked ? trimStart * timelineSeconds : 0.0;
        const double rangeEnd = trimLocked ? trimEnd * timelineSeconds : timelineSeconds;
        const double rangeSpan = rangeEnd - rangeStart;

        if (waveW <= 1.0f || span <= 0.0 || span >= rangeSpan - 1.0e-5)
            return;

        const double deltaSeconds = -((double) (e.position.x - panStartMouseX) / (double) waveW) * span;
        const double newStart = juce::jlimit (rangeStart,
                                              juce::jmax (rangeStart, rangeEnd - span),
                                              panStartViewStart + deltaSeconds);
        viewStartSeconds = newStart;
        viewEndSeconds = newStart + span;
        viewFollowsTimeline = false;
        repaint();
        return;
    }

    if (gainDragActive)
    {
        if (gainDragLane < 0 || gainDragLane >= (int) clipLanes.size()
            || gainDragClip < 0
            || gainDragClip >= (int) clipLanes[(size_t) gainDragLane].clips.size())
            return;

        auto& lane = clipLanes[(size_t) gainDragLane];
        auto& clip = lane.clips[(size_t) gainDragClip];
        const float dbPerPixel = e.mods.isShiftDown() ? 0.1f : 0.5f;
        float newDb = clampClipGainDb (gainDragStartDb
                                       + (gainDragStartY - e.position.y) * dbPerPixel);

        if (std::abs (newDb) < 0.20f)
            newDb = 0.0f;

        if (std::abs (newDb - clip.gainDb) > 0.005f)
        {
            clip.gainDb = newDb;
            gainDragChanged = true;

            if (onClipGainChanging != nullptr)
                onClipGainChanging (lane.trackIndex, gainDragClip, newDb);

            repaint();
        }

        return;
    }

    if (pendingClipClick && ! draggingClip)
    {
        if (pendingClickPos.getDistanceFrom (e.position) <= 3.0f)
            return;

        if (pendingLane >= 0 && pendingLane < (int) clipLanes.size()
            && pendingClip >= 0 && pendingClip < (int) clipLanes[(size_t) pendingLane].clips.size())
        {
            draggingClip = true;
            dragWholeClip = true;
            dragLane = pendingLane;
            dragClip = pendingClip;
            dragLeftEdge = false;
            const auto& c = clipLanes[(size_t) dragLane].clips[(size_t) dragClip];
            dragOrigStart = dragNewStart = c.startSeconds;
            dragOrigEnd = dragNewEnd = c.endSeconds;
            dragMouseStartTime = pendingClickTime;
            pendingClipClick = false;
            pendingLane = -1;
            pendingClip = -1;
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            repaint();
        }
        else
        {
            pendingClipClick = false;
            pendingLane = -1;
            pendingClip = -1;
            return;
        }
    }

    if (draggingClip)
    {
        if (dragLane < 0 || dragLane >= (int) clipLanes.size() || timelineSeconds <= 0.0)
            return;

        auto& lane = clipLanes[(size_t) dragLane];
        const int clipCount = (int) lane.clips.size();

        if (dragClip < 0 || dragClip >= clipCount)
            return;

        const auto& clip = lane.clips[(size_t) dragClip];
        const double tMouse = clipTimeFromX (e.position.x);
        const double grid = barGridSeconds();
        const bool snap = shouldSnap (e.mods) && grid > 1.0e-6;

        if (dragWholeClip)
        {
            const double length = dragOrigEnd - dragOrigStart;
            double rawStart = dragOrigStart + (tMouse - dragMouseStartTime);

            if (snap)
                rawStart = clipedit::snapToGrid (rawStart, grid);

            double previousEnd = 0.0;
            double nextStart = 0.0;
            bool hasNext = false;

            for (int i = 0; i < clipCount; ++i)
            {
                if (i == dragClip)
                    continue;

                const auto& other = lane.clips[(size_t) i];

                if (other.layer != clip.layer)
                    continue;

                if (other.endSeconds <= dragOrigStart + clipedit::epsilon)
                    previousEnd = juce::jmax (previousEnd, other.endSeconds);
                else if (other.startSeconds >= dragOrigEnd - clipedit::epsilon)
                {
                    if (! hasNext || other.startSeconds < nextStart)
                    {
                        nextStart = other.startSeconds;
                        hasNext = true;
                    }
                }
            }

            const double minStart = juce::jmax (0.0, previousEnd);
            double maxStart = timelineSeconds - length;

            if (hasNext)
                maxStart = juce::jmin (maxStart, nextStart - length);

            maxStart = juce::jmin (maxStart, timelineSeconds - length);

            if (maxStart < minStart)
                maxStart = minStart;

            dragNewStart = juce::jlimit (minStart, maxStart, rawStart);
            dragNewEnd = dragNewStart + length;
        }
        else
        {
            double t = tMouse;

            if (snap)
                t = clipedit::snapToGrid (t, grid);

            if (dragLeftEdge)
            {
                dragNewStart = t;
                dragNewEnd = dragOrigEnd;
            }
            else
            {
                dragNewStart = dragOrigStart;
                dragNewEnd = t;
            }

            clipedit::clampTrimRange (lane.clips, dragClip, dragNewStart, dragNewEnd);
        }

        repaint();
        return;
    }

    if (seeking)
        seekFromPosition (e.position);
}

void WaveformPanel::mouseUp (const juce::MouseEvent& e)
{
    if (panning)
    {
        panning = false;
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        repaint();
        return;
    }

    if (gainDragActive)
    {
        const int laneIndex = gainDragLane;
        const int clipIndex = gainDragClip;
        const bool changed = gainDragChanged;
        gainDragActive = false;
        gainDragLane = -1;
        gainDragClip = -1;
        gainDragChanged = false;

        if (laneIndex >= 0 && laneIndex < (int) clipLanes.size()
            && clipIndex >= 0 && clipIndex < (int) clipLanes[(size_t) laneIndex].clips.size())
        {
            auto& lane = clipLanes[(size_t) laneIndex];
            auto& clip = lane.clips[(size_t) clipIndex];
            const int trackIndex = lane.trackIndex;

            if (changed)
            {
                if (std::abs (clip.gainDb - gainDragStartDb) <= 0.05f)
                {
                    clip.gainDb = gainDragStartDb;

                    if (onClipGainChanging != nullptr)
                        onClipGainChanging (trackIndex, clipIndex, gainDragStartDb);
                }
                else if (onClipGainChanged != nullptr)
                {
                    onClipGainChanged (trackIndex, clipIndex, clip.gainDb);
                }
            }
        }

        ctrlHover = false;

        if (e.mods.isCommandDown())
        {
            int lane = -1;
            int clip = -1;

            if (clipEditingEnabled && findClipAt (e.position, lane, clip))
            {
                hoverLane = lane;
                hoverClip = clip;
                ctrlHover = true;
            }
        }

        setMouseCursor (e.mods.isCommandDown() ? juce::MouseCursor::UpDownResizeCursor
                                               : juce::MouseCursor::PointingHandCursor);
        setTooltip (ctrlHover ? juce::String() : juce::String (waveformTooltipText));
        repaint();
        return;
    }

    if (pendingClipClick && ! draggingClip)
    {
        pendingClipClick = false;
        pendingLane = -1;
        pendingClip = -1;
        // Plain click on a clip selects it and moves the playhead there, so a
        // second click/S can slice at the clicked position.
        seekFromPosition (e.position);
        repaint();
        return;
    }

    if (draggingClip)
    {
        const bool whole = dragWholeClip;
        const int laneIndex = dragLane;
        const int clipIndex = dragClip;
        const double newStart = dragNewStart;
        const double newEnd = dragNewEnd;
        draggingClip = false;
        dragWholeClip = false;
        dragLane = -1;
        dragClip = -1;

        if (laneIndex >= 0 && laneIndex < (int) clipLanes.size()
            && clipIndex >= 0 && clipIndex < (int) clipLanes[(size_t) laneIndex].clips.size())
        {
            auto& lane = clipLanes[(size_t) laneIndex];
            const int trackIndex = lane.trackIndex;
            bool changed = false;

            if (whole)
                changed = clipedit::moveClip (lane.clips, clipIndex, newStart);
            else
                changed = clipedit::trimClip (lane.clips, clipIndex, newStart, newEnd);

            if (changed)
            {
                const auto& c = lane.clips[(size_t) clipIndex];

                if (whole)
                {
                    if (onClipMoved != nullptr)
                        onClipMoved (trackIndex, clipIndex, c.startSeconds);
                }
                else if (onClipTrimmed != nullptr)
                {
                    onClipTrimmed (trackIndex, clipIndex, c.startSeconds, c.endSeconds);
                }
            }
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
    if (panning || gainDragActive || draggingClip || pendingClipClick)
        return;

    if (e.mods.isCommandDown())
    {
        int lane = -1;
        int clip = -1;
        const bool clipHit = clipEditingEnabled && ! clipLanes.empty()
                             && findClipAt (e.position, lane, clip);
        const int newHoverLane = clipHit ? lane : -1;
        const int newHoverClip = clipHit ? clip : -1;
        const bool newCtrlHover = clipHit;
        setTooltip (clipHit ? juce::String() : juce::String (waveformTooltipText));

        if (newHoverLane != hoverLane || newHoverClip != hoverClip
            || hoverLeftEdge || newCtrlHover != ctrlHover)
        {
            hoverLane = newHoverLane;
            hoverClip = newHoverClip;
            hoverLeftEdge = false;
            ctrlHover = newCtrlHover;
            repaint();
        }

        setMouseCursor (clipHit ? juce::MouseCursor::UpDownResizeCursor
                                : juce::MouseCursor::PointingHandCursor);
        return;
    }

    setTooltip (waveformTooltipText);
    const bool hadCtrlHover = ctrlHover;
    ctrlHover = false;

    int lane = -1;
    int clip = -1;
    bool left = false;
    bool edgeHit = clipEditingEnabled && ! clipLanes.empty()
                   && findClipEdgeAt (e.position, lane, clip, left);
    bool bodyHit = false;

    if (! edgeHit && clipEditingEnabled && ! clipLanes.empty())
        bodyHit = findClipAt (e.position, lane, clip);

    const int newHoverLane = (edgeHit || bodyHit) ? lane : -1;
    const int newHoverClip = (edgeHit || bodyHit) ? clip : -1;
    const bool newHoverLeft = edgeHit && left;

    if (newHoverLane != hoverLane || newHoverClip != hoverClip
        || newHoverLeft != hoverLeftEdge || hadCtrlHover)
    {
        hoverLane = newHoverLane;
        hoverClip = newHoverClip;
        hoverLeftEdge = newHoverLeft;
        repaint();
    }

    setMouseCursor (edgeHit ? juce::MouseCursor::LeftRightResizeCursor
                            : (bodyHit ? juce::MouseCursor::DraggingHandCursor
                                       : juce::MouseCursor::PointingHandCursor));
}

void WaveformPanel::mouseExit (const juce::MouseEvent&)
{
    setTooltip (waveformTooltipText);

    if (hoverLane != -1 || hoverClip != -1 || hoverLeftEdge || ctrlHover)
    {
        hoverLane = -1;
        hoverClip = -1;
        hoverLeftEdge = false;
        ctrlHover = false;
        repaint();
    }

    if (! draggingClip && ! gainDragActive && ! pendingClipClick && ! panning)
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void WaveformPanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (timelineSeconds <= 1.0e-6 || zoomKnob.getBounds().contains (e.getPosition()))
        return;

    const float delta = std::abs (wheel.deltaY) > 0.0f ? wheel.deltaY : wheel.deltaX;

    if (std::abs (delta) <= 1.0e-7f)
        return;

    // Wheel up zooms in around the pointer; wheel down zooms back out.
    const double factor = std::pow (2.0, (double) delta * 1.5);
    zoomAtX (e.position.x, factor);
}

void WaveformPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isMiddleButtonDown()
        || zoomKnob.getBounds().contains (e.getPosition()))
        return;

    if (isViewZoomed())
        resetView();
}

} // namespace seis
