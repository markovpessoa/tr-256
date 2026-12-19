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

    /** Click on the waveform brings the playhead to that position (0..1). */
    std::function<void (double)> onSeekRequested;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    static constexpr float waveHeight = 70.0f;
    static constexpr int rollingCount = 120;
    static constexpr float horizontalPadding = 14.0f;

    std::vector<float> overviewPeaks;
    double playheadNormalised { 0.0 };
    bool hasAudio { false };
    bool rollingMode { false };
    std::deque<float> rolling;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformPanel)
};

} // namespace seis
