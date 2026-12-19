#pragma once

#include <array>
#include <deque>
#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/Parameters.h"
#include "Audio/Transport.h"
#include "Widgets.h"

namespace seis
{

enum class TransportAction { rew, stop, play, ff, rec };

/** Tape reels panel (vector SVG look-alike) with eased spin animation. */
class ReelPanel final : public juce::Component
{
public:
    ReelPanel() { setInterceptsMouseClicks (false, false); }

    void advance (double dtSeconds, TransportState state, double scrubDirection);
    void paint (juce::Graphics&) override;

private:
    void drawReel (juce::Graphics& g, float cx, float cy, float size, double angleDeg) const;

    double bigAngle { 0.0 };
    double smallAngle { 0.0 };
    double bigVelocity { 0.0 };
    double smallVelocity { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReelPanel)
};

/** VU meter: printed arc, red zone, dashed ticks and a coral needle. */
class VuPanel final : public juce::Component
{
public:
    explicit VuPanel (const juce::String& captionText);

    void setLevel (float normalisedLevel)
    {
        if (std::abs (level - normalisedLevel) > 0.0005f)
        {
            level = normalisedLevel;
            repaint();
        }
    }

    void paint (juce::Graphics&) override;

private:
    juce::String caption;
    float level { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VuPanel)
};

/** Counter + waveform strip. Shows the mix overview with a playhead, or a
    rolling envelope while recording. */
class MonitorPanel final : public juce::Component
{
public:
    MonitorPanel() { setInterceptsMouseClicks (false, false); }

    void setCounterText (const juce::String& text);
    void setOverview (const std::vector<float>& peaks, double playheadPosition, bool hasAudio);
    void setRollingMode (bool shouldRoll);
    void pushRolling (float amplitude);

    void paint (juce::Graphics&) override;

private:
    juce::String counterText { "00:00:00" };
    std::vector<float> overviewPeaks;
    double playheadNormalised { 0.0 };
    bool hasAudio { false };
    bool rollingMode { false };
    std::deque<float> rolling;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonitorPanel)
};

/** One of the five transport keys (REW/STOP/PLAY/FF/REC). */
class TransportButton final : public juce::Component
{
public:
    explicit TransportButton (TransportAction transportAction);

    void setActive (bool on);
    void setHeld (bool on);

    std::function<void()> onPress;
    std::function<void()> onRelease;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    TransportAction action;
    bool active { false };
    bool down { false };
    bool held { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportButton)
};

/** Right-hand deck column: tape reels, VU meters, counter/waveform and the
    transport keys. (The reverb return panel now lives above the master strip,
    and the old status row was moved to the toolbar.) */
class DeckPanel final : public juce::Component
{
public:
    explicit DeckPanel (Parameters& parameters);

    void setCounterSeconds (double seconds);
    void setOverview (const std::vector<float>& peaks, double playheadNormalised, bool hasAudio);
    void setRollingMode (bool shouldRoll) { monitor.setRollingMode (shouldRoll); }
    void pushRollingPeak (float amplitude) { monitor.pushRolling (amplitude); }

    void setVuPeaks (float leftPeak, float rightPeak) noexcept
    {
        vuPeakLeft = leftPeak;
        vuPeakRight = rightPeak;
    }

    /** Called every UI frame: advances reels, VU ballistics and button lamps. */
    void advance (double dtSeconds, TransportState state, double scrubDirection);
    void setHeld (TransportAction action, bool held);

    /** Shows a short transport/status message. The deck no longer paints a
        status row (the reels panel is top-aligned with the channel strips),
        so the deck forwards these messages to the toolbar. */
    void flashStatus (const juce::String& text, juce::Colour colour);

    std::function<void (TransportAction)> onPress;
    std::function<void (TransportAction)> onRelease;
    std::function<void (const juce::String&, juce::Colour)> onStatusFlash;
    /** Click on the waveform brings the playhead to that position (0..1). */
    std::function<void (double)> onSeekRequested;

    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    Parameters& params;

    ReelPanel reels;
    VuPanel vuLeft;
    VuPanel vuRight;
    MonitorPanel monitor;

    TransportButton rewButton;
    TransportButton stopButton;
    TransportButton playButton;
    TransportButton ffButton;
    TransportButton recButton;

    TransportState currentState { TransportState::stopped };
    float vuPeakLeft { 0.0f };
    float vuPeakRight { 0.0f };
    float vuLevelLeft { 0.0f };
    float vuLevelRight { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeckPanel)
};

} // namespace seis
