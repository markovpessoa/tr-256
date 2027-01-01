#pragma once

#include <initializer_list>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/Parameters.h"
#include "Widgets.h"

namespace tr256
{

class ChannelColourBadge;
class ChannelMoveButton;

/** One channel strip of the mixer: name, input source, trim, high-pass,
    3-band EQ, compressor + GR LEDs, reverb send, pan, REC/MUTE/SOLO,
    fader and LED meter. Mirrors the <template id="strip"> of the design. */
class TrackStrip final : public juce::Component
{
public:
    TrackStrip (int trackIndex, Parameters& parameters);
    ~TrackStrip() override;

    /** Copies the current Parameters atomics into the widgets. */
    void syncFromParameters();

    enum class Control
    {
        inputGain,
        highPass,
        eqHigh,
        eqMid,
        eqLow,
        compAmount,
        reverbSend,
        pan,
        fader
    };

    enum class ToggleControl
    {
        rec,
        mute,
        solo
    };

    void setName (const juce::String& name);
    void setArmed (bool armed);
    void setArmEnabled (bool shouldEnable);
    void setMeters (float peakLinear, float reductionDb, float dt);
    void applySkin();

    /** Yellow outline around the channel name display toggled with Shift+click. */
    void setSelected (bool shouldSelect);
    bool isSelected() const noexcept { return selected; }

    /** Applies a linked fader/knob value without firing onControlChanged. */
    void applyLinkedControl (Control control, float value);
    float getControlValue (Control control) const noexcept;

    /** Applies a linked REC/MUTE/SOLO state without firing link callbacks. */
    void applyLinkedToggle (ToggleControl toggle, bool state);

    std::function<void()> onParameterChanged;
    std::function<void()> onToggleChanged;
    std::function<void (int, const juce::String&)> onNameChanged;
    std::function<void()> onEditFinished;
    std::function<void (int)> onContextMenu;
    std::function<void (int, int)> onSourceChanged;
    /** (channel slot, direction -1 left / +1 right) from the arrows under the name. */
    std::function<void (int, int)> onMoveRequested;
    /** Shift+left-click on the channel name display. */
    std::function<void (int)> onSelectionToggled;
    /** A continuous channel-strip control (knob or fader) changed by the user.
        The float is the relative delta since the previous value. */
    std::function<void (int, Control, float)> onControlChanged;
    /** A linked REC/MUTE/SOLO toggle changed by the user. */
    std::function<void (int, ToggleControl, bool)> onToggleLinkChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void notifyChanged();
    void notifyToggled();
    void setControlFromUi (Control control, float value);
    void setControlValue (Control control, float value);
    void setToggleFromUi (ToggleControl toggle, bool state);
    void setToggleValue (ToggleControl toggle, bool state);

    int index;
    Parameters& params;

    InlineName nameLabel;
    InputBadge inputBadge;
    std::unique_ptr<ChannelColourBadge> colourBadge;
    std::unique_ptr<ChannelMoveButton> moveLeftButton;
    std::unique_ptr<ChannelMoveButton> moveRightButton;

    Knob inputKnob;
    Knob hpKnob;
    Knob highKnob;
    Knob midKnob;
    Knob lowKnob;
    Knob compKnob;
    Knob reverbKnob;
    Knob panKnob;

    GrLeds grLeds;
    MiniToggleButton armButton;
    MiniToggleButton muteButton;
    MiniToggleButton soloButton;
    EqInButton eqInButton;
    LedMeter meter;
    Fader fader;

    juce::Rectangle<float> badgeArea;
    juce::Rectangle<float> nameDisplayArea;
    float headLineY { 44.0f };
    bool selected { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackStrip)
};

} // namespace tr256
