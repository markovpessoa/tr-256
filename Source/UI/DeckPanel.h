#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/Parameters.h"
#include "Audio/Transport.h"
#include "Widgets.h"

namespace tr256
{

enum class TransportAction { rew, stop, play, pause, ff, rec };

/** Tape/reel animation drawn from the exported Tape_XXXX.png frame sequence. */
class ReelPanel final : public juce::Component
{
public:
    ReelPanel() { setInterceptsMouseClicks (false, false); }

    void advance (double dtSeconds, TransportState state, double scrubDirection,
                  bool scrubHeld = false);
    void paint (juce::Graphics&) override;

private:
    double framePosition { 0.0 };
    double velocity { 0.0 };
    int displayedFrame { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReelPanel)
};

/** VU needle overlay over the baked 3D VU faces. */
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

    void setPivot (juce::Point<float> localPivot) { pivotLocal = localPivot; repaint(); }

    void paint (juce::Graphics&) override;

private:
    float level { 0.0f };
    juce::Point<float> pivotLocal { -1.0f, -1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VuPanel)
};

/** Tape counter digits drawn on the baked black display window. */
class CounterPanel final : public juce::Component
{
public:
    CounterPanel() { setInterceptsMouseClicks (false, false); }

    void setCounterText (const juce::String& text);
    void paint (juce::Graphics&) override;

private:
    juce::String counterText { "00:00:00" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CounterPanel)
};

/** One of the six 3D transport keys (REW/STOP/PLAY/PAUSE/FFW/REC). */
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

/** Right-hand deck column: tape reels, VU meters, tape counter and the
    transport keys, all overlaid on the Blender 3D faceplate. */
class DeckPanel final : public juce::Component
{
public:
    explicit DeckPanel (Parameters& parameters);

    void setCounterSeconds (double seconds);

    void setVuPeaks (float leftPeak, float rightPeak) noexcept
    {
        vuPeakLeft = leftPeak;
        vuPeakRight = rightPeak;
    }

    /** Called every UI frame: advances reels, VU ballistics and button lamps.
        scrubHeld is true while REW/FFW is physically held (so reels stop at
        the range boundary instead of falling back to playback spin). */
    void advance (double dtSeconds, TransportState state, double scrubDirection,
                  bool scrubHeld = false);
    void setHeld (TransportAction action, bool held);

    void flashStatus (const juce::String& text, juce::Colour colour);

    std::function<void (TransportAction)> onPress;
    std::function<void (TransportAction)> onRelease;
    std::function<void (const juce::String&, juce::Colour)> onStatusFlash;

    void resized() override;

private:
    Parameters& params;

    ReelPanel reels;
    VuPanel vuLeft;
    VuPanel vuRight;
    CounterPanel counter;

    TransportButton rewButton;
    TransportButton stopButton;
    TransportButton playButton;
    TransportButton pauseButton;
    TransportButton ffButton;
    TransportButton recButton;

    TransportState currentState { TransportState::stopped };
    float vuPeakLeft { 0.0f };
    float vuPeakRight { 0.0f };
    float vuLevelLeft { 0.0f };
    float vuLevelRight { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeckPanel)
};

} // namespace tr256
