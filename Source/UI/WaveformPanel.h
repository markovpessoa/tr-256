#pragma once

#include <deque>
#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "../Audio/Clip.h"
#include "Widgets.h"

namespace seis
{

/**
    Full-width waveform strip below the whole console (channels, master and
    deck). Shows the mix overview with a playhead, or a rolling envelope while
    recording. A click/drag seeks the playhead to that horizontal position.
    The IN / OUT / PUNCH IN / PUNCH OUT marker buttons sit in its top-right
    corner.
*/
class WaveformPanel final : public juce::Component,
                            public juce::SettableTooltipClient
{
public:
    /** One soloed track's clip overlay lane. Each distinct clip layer is drawn
        as a stacked sub-row, top layer first (highest layer on the top row). */
    struct ClipLane
    {
        int trackIndex { -1 };
        juce::String name;
        juce::Colour colour { 0xff1b110c };
        std::vector<TrackClip> clips;
        std::vector<int> layers;
    };

    WaveformPanel();

    void setOverview (const std::vector<float>& peaks, double playheadPosition, bool hasAudio);
    void setRollingMode (bool shouldRoll);
    void pushRollingPeak (float amplitude);

    /** Normalised 0..1 audible trim range (IN/OUT). 0..1 = whole timeline. */
    void setTrim (double startNormalised, double endNormalised);

    /** Independent punch-in marker (0..1) drawn in orange over the waveform. */
    void setPunchMarker (double normalisedPosition, bool visible);

    /** Independent punch-out marker (0..1) drawn in orange over the waveform. */
    void setPunchOutMarker (double normalisedPosition, bool visible);

    /** Minimalist bar-only grid (4/4 at the metronome BPM) in the visor. */
    void setGridEnabled (bool shouldShow);
    bool isGridEnabled() const noexcept { return gridEnabled; }

    /** Snaps clip edits (move, trim, slice, duplicate) to the bar grid.
        Enabled by default; hold Alt while dragging to bypass it temporarily. */
    void setSnapEnabled (bool shouldSnap);
    bool isSnapEnabled() const noexcept { return snapEnabled; }
    void setGridBpm (float bpm);

    /** When enabled (and IN/OUT is marked), the waveform view zooms to fit
        exactly the IN..OUT region filling the display. Toggling off restores
        the previous view. */
    void setTrimOnlyEnabled (bool shouldShow);
    bool isTrimOnlyEnabled() const noexcept { return trimOnlyEnabled; }
    void setTimelineSeconds (double seconds);

    /** Horizontal waveform zoom/pan (mouse wheel zooms around the pointer,
        middle-button drag pans). resetView() fits the whole timeline again. */
    void resetView();
    bool isViewZoomed() const noexcept;

    void setPunchActive (bool active) { punchButton.setActive (active); }
    void setPunchOutActive (bool active) { punchOutButton.setActive (active); }
    void setMarkerButtonsEnabled (bool shouldEnable);

    /** Shows clip lanes for the currently soloed tracks; empty hides them. */
    void setClipLanes (std::vector<ClipLane> newLanes);
    void setClipEditingEnabled (bool shouldEnable);

    /** Called when a clip side is dragged; new bounds are already clamped to
        the clip's original full range and same-layer neighbours. */
    std::function<void (int trackIndex, int clipIndex, double newStart, double newEnd)> onClipTrimmed;
    /** Called when a clip body is dragged to a new timeline start (same source
        audio, full bounds shifted with the clip). */
    std::function<void (int trackIndex, int clipIndex, double newStart)> onClipMoved;
    /** Called when the selected clip is sliced at cutSeconds (playhead, snapped
        to the bar grid when snap is active unless bypassSnap). */
    std::function<void (int trackIndex, int clipIndex, double cutSeconds)> onClipSliceRequested;
    /** Called to duplicate the selected clip; gridSeconds == 0 means free
        placement right after the clip, otherwise the copy starts on a grid line. */
    std::function<void (int trackIndex, int clipIndex, double gridSeconds)> onClipDuplicateRequested;
    /** Called when the selected clip is deleted (context menu or Delete key). */
    std::function<void (int trackIndex, int clipIndex)> onClipDeleteRequested;

    /** Deletes the selected clip (if any) and returns true when handled. */
    bool deleteSelectedClip();
    bool sliceSelectedClip (bool bypassSnap = false);
    bool duplicateSelectedClip (bool bypassSnap = false);
    bool hasSelectedClip() const noexcept
    {
        return selectedLane >= 0 && selectedClip >= 0;
    }

    /** Click/drag on the waveform brings the playhead to that position (0..1). */
    std::function<void (double)> onSeekRequested;

    /** True while the playhead is being dragged (used to fade playback). */
    std::function<void (bool)> onSeekScrubChanged;

    /** IN / OUT mark the trim range at the playhead; PUNCH IN / PUNCH OUT
        toggle the punch markers at the playhead. */
    std::function<void()> onMarkIn;
    std::function<void()> onMarkOut;
    std::function<void()> onPunchToggle;
    std::function<void()> onPunchOutToggle;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void seekFromPosition (juce::Point<float> position);
    bool findClipEdgeAt (juce::Point<float> position, int& laneIndex, int& clipIndex,
                         bool& leftEdge) const;
    bool findClipAt (juce::Point<float> position, int& laneIndex, int& clipIndex) const;
    juce::Rectangle<float> clipRectFor (int laneIndex, int clipIndex, bool applyDrag) const;
    void drawClipLanes (juce::Graphics& g, float waveX, float waveW) const;
    double clipTimeFromX (float x) const noexcept;
    double barGridSeconds() const noexcept;
    bool shouldSnap (const juce::ModifierKeys& mods) const noexcept;
    double playheadSeconds() const noexcept;
    double visibleSpan() const noexcept;
    double minimumVisibleSpan() const noexcept;
    bool hasActiveTrim() const noexcept;
    void fitViewToTrimRange();
    void updateTrimOnlyButton();
    float xForTime (double seconds) const noexcept;
    double timeFromX (float x) const noexcept;
    void zoomAtX (float x, double zoomFactor);
    void beginPan (const juce::MouseEvent& e);
    bool seeking { false };
    bool panning { false };
    float panStartMouseX { 0.0f };
    double panStartViewStart { 0.0 };
    double panStartViewEnd { 0.0 };
    bool draggingClip { false };
    int dragLane { -1 };
    int dragClip { -1 };
    bool dragLeftEdge { false };
    bool dragWholeClip { false };
    bool pendingClipClick { false };
    int pendingLane { -1 };
    int pendingClip { -1 };
    juce::Point<float> pendingClickPos;
    double pendingClickTime { 0.0 };
    double dragMouseStartTime { 0.0 };
    double dragOrigStart { 0.0 };
    double dragOrigEnd { 0.0 };
    double dragNewStart { 0.0 };
    double dragNewEnd { 0.0 };
    int hoverLane { -1 };
    int hoverClip { -1 };
    bool hoverLeftEdge { false };
    int selectedLane { -1 };
    int selectedClip { -1 };
    std::vector<ClipLane> clipLanes;
    bool clipEditingEnabled { true };
    bool snapEnabled { true };
    bool trimOnlyEnabled { false };
    bool hasSavedTrimOnlyView { false };
    double savedViewStartSeconds { 0.0 };
    double savedViewEndSeconds { 0.0 };
    bool savedViewFollowsTimeline { true };
    static constexpr float waveHeight = 64.0f;
    static constexpr int rollingCount = 360;
    static constexpr float horizontalPadding = 4.0f;

    std::vector<float> overviewPeaks;
    double playheadNormalised { 0.0 };
    bool hasAudio { false };
    bool rollingMode { false };
    std::deque<float> rolling;
    double trimStart { 0.0 };
    double trimEnd { 1.0 };
    double punchMarker { 0.0 };
    bool punchMarkerVisible { false };
    double punchOutMarker { 0.0 };
    bool punchOutMarkerVisible { false };
    bool gridEnabled { false };
    float gridBpm { 120.0f };
    double timelineSeconds { 0.0 };
    double viewStartSeconds { 0.0 };
    double viewEndSeconds { 0.0 };
    bool viewFollowsTimeline { true };

    MarkerButton gridButton;
    MarkerButton snapButton;
    MarkerButton trimOnlyButton;
    MarkerButton markInButton;
    MarkerButton markOutButton;
    MarkerButton punchButton;
    MarkerButton punchOutButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformPanel)
};

} // namespace seis
