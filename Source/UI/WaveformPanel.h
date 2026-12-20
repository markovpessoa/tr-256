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
    recording. A click seeks the playhead to that horizontal position. The
    IN / OUT / PUNCH marker buttons sit in its top-right corner.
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

    void setPunchActive (bool active) { punchButton.setActive (active); }
    void setMarkerButtonsEnabled (bool shouldEnable);

    /** Click/drag on the waveform brings the playhead to that position (0..1). */
    std::function<void (double)> onSeekRequested;

    /** True while the playhead is being dragged (used to fade playback). */
    std::function<void (bool)> onSeekScrubChanged;

    /** IN / OUT mark the trim range at the playhead; PUNCH toggles punch-in
        arming at the playhead. */
    std::function<void()> onMarkIn;
    std::function<void()> onMarkOut;
    std::function<void()> onPunchToggle;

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

    MarkerButton markInButton;
    MarkerButton markOutButton;
    MarkerButton punchButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformPanel)
};

} // namespace seis
