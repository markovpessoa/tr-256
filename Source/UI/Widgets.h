#pragma once

#include <functional>
#include <utility>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/MixSettings.h"
#include "Skin3D.h"
#include "Theme.h"

namespace tr256
{

/** Maps a linear peak to the 0..1 LED meter scale (-48 dB .. +3 dB). */
float meterNormFromPeak (float linearPeak) noexcept;

/** Formatting helpers for the transient parameter tooltips shown while a
    knob is dragged or adjusted with the wheel. */
namespace valueFormat
{
    juce::String signedDb (float db);
    juce::String gainDb (float linearGain);
    juce::String hz (float frequencyHz);
    juce::String ms (float milliseconds, int decimals = 1);
    juce::String percent (float normalisedValue);
    juce::String pan (float normalisedValue);
}

/** Knob drawn like the HTML panel: ticks, value arc, ring, pointer and caption.
    Horizontal drag up/down (140 px = full range), double-click resets. */
class Knob final : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    /** Text of the transient value tooltip while the knob is being adjusted. */
    using ValueFormatter = std::function<juce::String (float)>;

    /** Installs the window callbacks used to display/hide the value tooltip. */
    static void setValueTipCallbacks (std::function<void (const juce::String&, juce::Point<int>)> show,
                                      std::function<void()> hide);

    /** Optional custom name shown before the value in the transient tooltip
        (defaults to the knob caption). */
    void setValueTipName (const juce::String& name) { valueTipName = name; }

    /** Maps the normalised 0..1 knob value to its display text. */
    void setValueFormatter (ValueFormatter formatter) { valueFormatter = std::move (formatter); }
    /** showCaption = false hides the caption and makes the component just the
        knob (diameter) tall; customDiameter overrides the 38/46 px presets
        (used by the compact metronome volume knob in the toolbar). */
    Knob (const juce::String& captionText, juce::Colour accentColour,
          float initialValue = 0.5f, bool bigKnob = false,
          bool showCaption = true, float customDiameter = 0.0f);

    void setValue (float newValue, bool notify = false);
    float getValue() const noexcept { return value; }
    void setDefaultValue (float newDefault) noexcept
    {
        defaultValue = juce::jlimit (0.0f, 1.0f, newDefault);
    }
    void setAccentColour (juce::Colour newAccent) { accent = newAccent; repaint(); }

    float getPreferredWidth() const noexcept { return preferredWidth; }
    float getPreferredHeight() const noexcept { return showCaption ? diameter + 2.0f + 13.0f : diameter; }
    float getDiameter() const noexcept { return diameter; }

    /** 3D faceplate skin: the knob artwork is baked into the Blender render,
        so the component only draws the live coloured pointer on top. */
    void setSkin3D (bool on) { skin3D = on; repaint(); }

    /** Analog_01 skin: draw this exported knob rotation sequence (100 frames)
        instead of the vector pointer. */
    void setSkinKnobSeries (skin3d::KnobSeries series)
    {
        knobSeries = series;
        useKnobSeries = true;
        repaint();
    }

    /** With setSkin3D(true): draws a complete small virtual 3D knob + caption
        (used for controls that have no baked knob in the render). */
    void setSkinOwnHead (bool on) { skinOwnHead = on; repaint(); }

    /** Vector knob drawn over the light metal toolbar instead of a dark panel. */
    void setLightSurface (bool on) { lightSurface = on; repaint(); }

    /** Dark marker stroke on the Analog_01 skin (used for the light HPF knob). */
    void setDarkKnobMarker (bool on) { darkKnobMarker = on; repaint(); }

    std::function<void (float)> onValueChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void showValueTip();
    void hideValueTip();
    void scheduleValueTipHide();

    juce::String caption;
    juce::String valueTipName;
    ValueFormatter valueFormatter;
    juce::uint64 valueTipToken { 0 };
    juce::Colour accent;
    float value;
    float defaultValue;
    float diameter;
    bool showCaption { true };
    bool skin3D { false };
    bool skinOwnHead { false };
    bool lightSurface { false };
    bool darkKnobMarker { false };
    bool useKnobSeries { false };
    skin3d::KnobSeries knobSeries { skin3d::KnobSeries::other };
    float preferredWidth { 40.0f };
    bool dragging { false };
    float dragStartY { 0.0f };
    float dragStartValue { 0.0f };
    juce::Font labelFont;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

/** Vertical fader with the tick rulers on both sides and outlined thumb. */
class Fader final : public juce::Component
{
public:
    Fader (juce::Colour accentColour, float initialValue = 0.7f);

    void setValue (float newValue, bool notify = false);
    float getValue() const noexcept { return value; }
    void setAccentColour (juce::Colour newAccent) { accent = newAccent; repaint(); }

    /** 3D faceplate skin: draws the rendered cap image moving along the baked
        track (with a small coloured grip line) instead of the vector cap. */
    void setSkin3D (bool on) { skin3D = on; repaint(); }

    /** Explicit cap-centre travel range in component-local Y coordinates
        (top = value 1, bottom = value 0). Used when the fader path comes from
        ui_layout.svg so the cap centre follows the path limits. */
    void setSkinCenterTravel (float topCenterY, float bottomCenterY);
    void clearSkinCenterTravel() noexcept;

    static constexpr float preferredWidth = 46.0f;
    // Classic analogue-console fader cap: tall and narrow (height/width ~1.55).
    static constexpr float thumbWidth = 22.0f;
    static constexpr float thumbHeight = 34.0f;

    std::function<void (float)> onValueChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    float travelRangePixels() const noexcept;

    juce::Colour accent;
    float value;
    float defaultValue;
    float centerTravelTop { 0.0f };
    float centerTravelBottom { 0.0f };
    float dragStartY { 0.0f };
    float dragStartValue { 0.0f };
    bool dragging { false };
    bool skin3D { false };
    bool customCenterTravel { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Fader)
};

/** Analog_01 SSL-style Bus Comp gain-reduction needle. It is drawn over the
    baked blue meter face and clipped to the SVG `bus-comp-screen` rectangle,
    pivoting at `bus-comp-center`: 0 dB reduction points to 0, 20 dB to 20. */
class BusCompMeter final : public juce::Component
{
public:
    BusCompMeter() { setInterceptsMouseClicks (false, false); }

    void setGeometry (juce::Point<float> pivotLocal, float length);
    void setReductionDb (float reductionDb);
    void paint (juce::Graphics&) override;

private:
    float reductionDb { 0.0f };
    juce::Point<float> pivot { 0.0f, 0.0f };
    float needleLength { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BusCompMeter)
};

/** Segmented LED bar meter (16 orange segments, top two in a lighter orange when lit). */
class LedMeter final : public juce::Component
{
public:
    LedMeter (bool wideSegments = false, int numSegments = 16);

    /** Light recessed meter well (channel strips) vs dark well (master). */
    void setLightSlot (bool on) { lightSlot = on; repaint(); }

    /** level is 0..1; dt is the frame time used for the release decay. */
    void setLevelNorm (float level, float dt);
    void reset();

    void paint (juce::Graphics&) override;

private:
    bool wide;
    bool lightSlot { false };
    int segments;
    float lit { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LedMeter)
};

/** Compact stereo master output LED meter for the Analog_01 `OUT` slot beside
    GAIN OUT: two columns (L/R), 12 segments each, green/yellow/red, fed by
    the master output peaks (post-limiter, pre-MONITOR OUT). */
class OutputMeter final : public juce::Component
{
public:
    OutputMeter() { setInterceptsMouseClicks (false, false); }

    /** peakLeft/peakRight are linear master peaks; dt is the frame time used
        for the release decay. */
    void setLevels (float peakLeftLinear, float peakRightLinear, float dt);
    void paint (juce::Graphics&) override;

    static constexpr int segments = 12;

private:
    float litLeft { 0.0f };
    float litRight { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OutputMeter)
};

/** Vertical gain-reduction LED bar for the Analog_01 master limiter display
    (the `Limiter Gain reduction` slot beside GAIN OUT): all 12 red segments,
    lights from top to bottom, enough segments for 0..12 dB of limiter
    reduction. */
class LimiterGrMeter final : public juce::Component
{
public:
    LimiterGrMeter() { setInterceptsMouseClicks (false, false); }

    /** reductionDb = limiter gain reduction (0 or more dB); dt drives the
        display's short release decay. */
    void setReductionDb (float reductionDb, float dt);
    void paint (juce::Graphics&) override;

    static constexpr float fullScaleDb = 12.0f;
    static constexpr int segments = 12;

private:
    float reductionDb { 0.0f };
    float lit { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterGrMeter)
};

/** Four small LEDs showing gain reduction of a compressor. */
class GrLeds final : public juce::Component
{
public:
    GrLeds() { setInterceptsMouseClicks (false, false); }

    void setReductionDb (float reductionDb);
    void setCompMeterFrames (bool on) { compMeterFrames = on; repaint(); }
    void paint (juce::Graphics&) override;

private:
    float reductionDb { 0.0f };
    int litCount { 0 };
    bool compMeterFrames { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrLeds)
};

/** Glyph drawn inside a MiniToggleButton. */
enum class MiniButtonIcon { recordDot, letterM, letterS };

/** Small square toggle placed beside the faders: a dot for REC/arm, "M" for
    mute and "S" for solo (auto-toggling on click). */
class MiniToggleButton final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    MiniToggleButton (MiniButtonIcon iconToDraw, juce::Colour accentColour);

    void setToggled (bool on);
    bool isToggled() const noexcept { return toggled; }
    void setAccentColour (juce::Colour newAccent) { accent = newAccent; repaint(); }

    static constexpr float preferredSize = 22.0f;

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

private:
    MiniButtonIcon icon;
    juce::Colour accent;
    bool toggled { false };
    bool pressed { false };
    bool hover { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MiniToggleButton)
};

/** Optional external "EQ IN" switch (Analog_01): draws the exported state
    bitmap for the active skin and toggles the channel's 3-band EQ. */
class EqInButton final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    EqInButton();

    void setToggled (bool on);
    bool isToggled() const noexcept { return toggled; }

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

private:
    bool toggled { true };
    bool pressed { false };
    bool hover { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EqInButton)
};

/** Compact plate key used for the timeline marker actions (IN, OUT and PUNCH
    toggle) in the top-right corner of the waveform container. */
class MarkerButton final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    MarkerButton (const juce::String& text, juce::Colour accentColour);

    void setActive (bool on);
    void setLabel (const juce::String& newLabel);
    void setMarkerEnabled (bool shouldEnable);
    void setAccentColour (juce::Colour newAccent) { accent = newAccent; repaint(); }

    /** Waveform marker buttons sit on the orange display strip and use a
        dark pill with cream text instead of the dark-panel outline style. */
    void setOnOrangeSurface (bool on) { onOrangeSurface = on; repaint(); }

    /** Side drawers (projects/lyrics) use warm cream/gray neutrals for their
        inactive outlines and labels instead of the default blue-tinted slate. */
    void setWarmNeutralStyle (bool on) { warmNeutral = on; repaint(); }

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; pressed = false; repaint(); }

private:
    juce::String label;
    juce::Colour accent;
    bool active { false };
    bool enabled { true };
    bool pressed { false };
    bool hover { false };
    bool onOrangeSurface { false };
    bool warmNeutral { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MarkerButton)
};

/** Wide left/right arrow button at the base of the first/last visible channel
    strip used to switch between channel banks (channels 1-6 / 7-12). */
class ChannelBankButton final : public juce::Component,
                                public juce::SettableTooltipClient
{
public:
    explicit ChannelBankButton (int moveDirection);

    void setCanSwitch (bool shouldAllow);

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; pressed = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    int direction { 1 };
    bool canSwitch { true };
    bool hover { false };
    bool pressed { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelBankButton)
};

/** Inline editable track name (double-click to edit, uppercase on commit). */
class InlineName final : public juce::Label
{
public:
    InlineName();

    void setNameText (const juce::String& name);
    std::function<void (const juce::String&)> onNameCommitted;
    std::function<void()> onEditFinished;
    std::function<void()> onContextMenu;
    std::function<void()> onShiftClick;

private:
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void textWasEdited() override;
    void editorAboutToBeHidden (juce::TextEditor* editor) override;

    juce::String storedText;
    bool shiftClickActive { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InlineName)
};

/** Small dropdown badge showing the recording source of a track. Clicking
    opens a compact menu to pick an input (IN1/IN2/IN1+2), an internal
    instrument (PIANO/S.PIANO/S.BASS) or a drum kit. The amp is a separate
    per-channel insert activated in the side AMP panel. */
class InputBadge final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    InputBadge();

    static constexpr int numSources = numSourceOptions;

    static const juce::String& sourceLabel (int source);

    void setSource (int source);
    int getSource() const noexcept { return source; }

    /** Enables/disables opening the dropdown (visual + interaction state). */
    void setSelectionEnabled (bool shouldEnable);
    bool isSelectionEnabled() const noexcept { return selectionEnabled; }

    static float preferredWidth();

    /** Called when the user picks a different source in the dropdown. */
    std::function<void (int)> onSourceSelected;
    /** Shift+left-click is forwarded to the channel header selection toggle. */
    std::function<void()> onShiftClick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

private:
    void showSourceMenu();

    int source { 0 };
    bool hover { false };
    bool pressed { false };
    bool menuOpen { false };
    bool selectionEnabled { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InputBadge)
};

} // namespace tr256
