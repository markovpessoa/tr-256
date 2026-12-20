#pragma once

#include <deque>
#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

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
class WaveformPanel final : public juce::Component
{
public:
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
    void setGridBpm (float bpm);
    void setTimelineSeconds (double seconds);

    void setPunchActive (bool active) { punchButton.setActive (active); }
    void setPunchOutActive (bool active) { punchOutButton.setActive (active); }
    void setMarkerButtonsEnabled (bool shouldEnable);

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

private:
    void seekFromPosition (juce::Point<float> position);
    bool seeking { false };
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

    MarkerButton gridButton;
    MarkerButton markInButton;
    MarkerButton markOutButton;
    MarkerButton punchButton;
    MarkerButton punchOutButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformPanel)
};

} // namespace seis
