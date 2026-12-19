#pragma once

#include <deque>
#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"

namespace seis
{

/**
    Full-width waveform strip below the whole console (channels, master and
    deck). Shows the mix overview with a playhead, or a rolling envelope while
    recording. A click seeks the playhead to that horizontal position.
*/
class WaveformPanel final : public juce::Component
{
public:
    WaveformPanel() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void setOverview (const std::vector<float>& peaks, double playheadPosition, bool hasAudio);
    void setRollingMode (bool shouldRoll);
    void pushRollingPeak (float amplitude);

    /** Normalised 0..1 audible trim range (IN/OUT). 0..1 = whole timeline. */
    void setTrim (double startNormalised, double endNormalised);

    /** Independent punch-in marker (0..1) drawn in orange over the waveform. */
    void setPunchMarker (double normalisedPosition, bool visible);

    /** Click on the waveform brings the playhead to that position (0..1). */
    std::function<void (double)> onSeekRequested;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    static constexpr float waveHeight = 72.0f;
    static constexpr int rollingCount = 360;
    static constexpr float horizontalPadding = 14.0f;

    std::vector<float> overviewPeaks;
    double playheadNormalised { 0.0 };
    bool hasAudio { false };
    bool rollingMode { false };
    std::deque<float> rolling;
    double trimStart { 0.0 };
    double trimEnd { 1.0 };
    double punchMarker { 0.0 };
    bool punchMarkerVisible { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformPanel)
};

} // namespace seis
