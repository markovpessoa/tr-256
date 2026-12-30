#pragma once

#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "../Audio/Clip.h"
#include "Widgets.h"

namespace tr256
{

/** Compact vertical-zoom dial shown beside the waveform GRID button. It is
    enabled only while a channel is in Solo mode and changes the visual
    amplitude of the waveform envelope (no audio/export effect). Values run
    0..1 with 0.5 = 1x; dragging up/down, mouse wheel and double-click work
    like the larger console knobs. */
class WaveformZoomKnob final : public juce::Component,
                              public juce::SettableTooltipClient
{
public:
    WaveformZoomKnob();

    void setValue (float newValue, bool notify = false);
    float getValue() const noexcept { return value; }

    static constexpr float defaultValue = 0.5f;

    std::function<void (float)> onValueChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; dragging = false; repaint(); }

private:
    float value { defaultValue };
    bool dragging { false };
    bool hover { false };
    float dragStartY { 0.0f };
    float dragStartValue { defaultValue };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformZoomKnob)
};

/**
    Full-width waveform strip below the whole console (channels, master and
    deck). Shows the mix overview with a playhead; while recording, keeps the
    current view/overview and overlays the live captured envelope only on the
    recorded time range. A click/drag seeks the playhead to that position.
    The zoom dial and the IN / OUT / PUNCH IN / PUNCH OUT marker buttons sit in
    its top-right corner.
*/
class WaveformPanel final : public juce::Component,
                            public juce::SettableTooltipClient
{
public:
    /** One soloed track's clip overlay lane. It is drawn as a single row with
        the effective (top-layer) clip segments; clips hidden under a higher
        layer take are not stacked as separate rows. */
    struct ClipLane
    {
        int trackIndex { -1 };
        juce::String name;
        juce::Colour colour { 0xff1b110c };
        std::vector<TrackClip> clips;
        std::vector<int> layers;
    };

    WaveformPanel();

    /** peaksTimelineSeconds is the duration represented by peaks (may be
        shorter than timelineSeconds while a take extends the timeline). */
    void setOverview (const std::vector<float>& peaks, double playheadPosition,
                      bool hasAudio, double peaksTimelineSeconds = 0.0);

    /** Live capture overlay: begins at startSeconds, grows with
        updateLiveCaptureEnd()/pushLiveCapturePeak() and only replaces the
        waveform inside [start, end], keeping the rest of the overview/view. */
    void beginLiveCapture (double startSeconds);
    void updateLiveCaptureEnd (double endSeconds);
    void pushLiveCapturePeak (double timeSeconds, float amplitude);
    void clearLiveCapture();
    bool isLiveCaptureActive() const noexcept { return liveCaptureActive; }

    /** Normalised 0..1 audible trim range (IN/OUT). 0..1 = whole timeline. */
    void setTrim (double startNormalised, double endNormalised);

    /** Independent punch-in marker (0..1) drawn in orange over the waveform. */
    void setPunchMarker (double normalisedPosition, bool visible);

    /** Independent punch-out marker (0..1) drawn in orange over the waveform. */
    void setPunchOutMarker (double normalisedPosition, bool visible);

    /** Minimalist bar/beat tick grid (4/4 at the metronome BPM) drawn as
        short ticks at the top/bottom edges of the visor. Enables snapping of
        clip edits to the bar grid too; holding Alt while dragging bypasses it
        temporarily. */
    void setGridEnabled (bool shouldShow);
    bool isGridEnabled() const noexcept { return gridEnabled; }
    void toggleGrid();
    void setGridBpm (float bpm);

    /** When enabled, keeps the playhead centered in the waveform display and
        scrolls the waveform through it as playback/recording advances. */
    void setCenterPlayheadEnabled (bool shouldCenter);
    bool isCenterPlayheadEnabled() const noexcept { return centerPlayheadEnabled; }
    void toggleCenterPlayhead();

    /** When enabled (and IN/OUT is marked), the waveform view zooms to fit
        exactly the IN..OUT region filling the display. Toggling off restores
        the previous view. */
    void setTrimOnlyEnabled (bool shouldShow);
    bool isTrimOnlyEnabled() const noexcept { return trimOnlyEnabled; }
    /** Same action as clicking the [--] button (ignored without active IN/OUT). */
    void toggleTrimOnly();
    void setTimelineSeconds (double seconds);

    /** Horizontal waveform zoom/pan (mouse wheel zooms around the pointer,
        middle-button drag pans). resetView() fits the whole timeline again. */
    void resetView();
    bool isViewZoomed() const noexcept;

    void setPunchActive (bool active) { punchButton.setActive (active); }
    void setPunchOutActive (bool active) { punchOutButton.setActive (active); }
    void setMarkerButtonsEnabled (bool shouldEnable);
    void refreshThemeColours();

    /** Shows clip lanes for the currently soloed tracks; empty hides them. */
    void setClipLanes (std::vector<ClipLane> newLanes);
    void setClipEditingEnabled (bool shouldEnable);

    /** Enables the visual vertical-zoom knob while at least one channel is
        in Solo mode. The knob value is kept (and persisted globally by
        MainComponent via onVerticalZoomChanged); outside Solo it is not
        applied to the waveform. */
    void setSoloModeActive (bool active);
    bool isSoloModeActive() const noexcept { return soloModeActive; }
    void setVerticalZoom (float value);
    float getVerticalZoom() const noexcept { return zoomKnob.getValue(); }

    /** Called when the user changes the vertical-zoom knob (0..1, 0.5 = 1x). */
    std::function<void (float)> onVerticalZoomChanged;

    /** Called when a clip side is dragged; new bounds are already clamped to
        the clip's original full range and same-layer neighbours. */
    std::function<void (int trackIndex, int clipIndex, double newStart, double newEnd)> onClipTrimmed;
    /** Called when a clip body is dragged to a new timeline start (same source
        audio, full bounds shifted with the clip). */
    std::function<void (int trackIndex, int clipIndex, double newStart)> onClipMoved;
    /** Called continuously while Ctrl+dragging the clip gain line (updates the
        live project/audio without recording an undo step yet). */
    std::function<void (int trackIndex, int clipIndex, float gainDb)> onClipGainChanging;
    /** Called once on release after a Ctrl+drag changed a clip's gain. */
    std::function<void (int trackIndex, int clipIndex, float gainDb)> onClipGainChanged;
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

    /** Called when the user toggles the GRID (button or `/` shortcut), so the
        project-level grid state can be persisted in the `.rec`. */
    std::function<void (bool)> onGridChanged;

    /** Called when the user toggles the IN/OUT-only view ([--]) button via the
        UI, so the preference can be persisted. */
    std::function<void (bool)> onTrimOnlyChanged;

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

    struct VisibleClipSegment
    {
        int clipIndex { -1 };
        double startSeconds { 0.0 };
        double endSeconds { 0.0 };
    };

    /** Resolves the layered clips of one soloed track into the time segments
        that are actually heard/exported (highest layer wins); lower-layer
        clips hidden under a top take are not shown. */
    std::vector<VisibleClipSegment> visibleClipSegments (int laneIndex) const;
    juce::Rectangle<float> clipRectForSpan (int laneIndex, double startSeconds,
                                            double endSeconds) const;
    void drawClipLanes (juce::Graphics& g, float waveX, float waveW) const;
    double clipTimeFromX (float x) const noexcept;
    double barGridSeconds() const noexcept;
    bool shouldSnap (const juce::ModifierKeys& mods) const noexcept;
    double playheadSeconds() const noexcept;
    double visibleSpan() const noexcept;
    double minimumVisibleSpan() const noexcept;
    double defaultCenterSpanSeconds() const noexcept;
    void applyCenteredPlayheadView (double normalisedPlayhead);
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
    bool ctrlHover { false };
    bool gainDragActive { false };
    int gainDragLane { -1 };
    int gainDragClip { -1 };
    float gainDragStartY { 0.0f };
    float gainDragStartDb { 0.0f };
    bool gainDragChanged { false };
    int selectedLane { -1 };
    int selectedClip { -1 };
    std::vector<ClipLane> clipLanes;
    bool clipEditingEnabled { true };
    bool trimOnlyEnabled { false };
    bool hasSavedTrimOnlyView { false };
    double savedViewStartSeconds { 0.0 };
    double savedViewEndSeconds { 0.0 };
    bool savedViewFollowsTimeline { true };
    static constexpr float waveHeight = 64.0f;
    static constexpr float horizontalPadding = 4.0f;

    struct LivePeak
    {
        double timeSeconds { 0.0 };
        float amplitude { 0.0f };
    };

    float liveAmplitudeAt (double timeSeconds) const noexcept;

    std::vector<float> overviewPeaks;
    double overviewTimelineSeconds { 0.0 };
    double playheadNormalised { 0.0 };
    bool hasAudio { false };
    bool liveCaptureActive { false };
    double liveCaptureStartSeconds { 0.0 };
    double liveCaptureEndSeconds { 0.0 };
    std::vector<LivePeak> livePeaks;
    double trimStart { 0.0 };
    double trimEnd { 1.0 };
    double punchMarker { 0.0 };
    bool punchMarkerVisible { false };
    double punchOutMarker { 0.0 };
    bool punchOutMarkerVisible { false };
    bool gridEnabled { false };
    float gridBpm { 120.0f };
    bool centerPlayheadEnabled { false };
    double centerSpanSeconds { 0.0 };
    bool soloModeActive { false };
    double timelineSeconds { 0.0 };
    double viewStartSeconds { 0.0 };
    double viewEndSeconds { 0.0 };
    bool viewFollowsTimeline { true };

    WaveformZoomKnob zoomKnob;
    MarkerButton gridButton;
    MarkerButton centerButton;
    MarkerButton trimOnlyButton;
    MarkerButton markInButton;
    MarkerButton markOutButton;
    MarkerButton punchButton;
    MarkerButton punchOutButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformPanel)
};

} // namespace tr256
