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

    void setName (const juce::String& name);
    void setArmed (bool armed);
    void setArmEnabled (bool shouldEnable);
    void setMeters (float peakLinear, float reductionDb, float dt);
    void applySkin();

    std::function<void()> onParameterChanged;
    std::function<void()> onToggleChanged;
    std::function<void (int, const juce::String&)> onNameChanged;
    std::function<void()> onEditFinished;
    std::function<void (int)> onContextMenu;
    std::function<void (int, int)> onSourceChanged;
    /** (channel slot, direction -1 left / +1 right) from the arrows under the name. */
    std::function<void (int, int)> onMoveRequested;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void notifyChanged();
    void notifyToggled();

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
    float headLineY { 44.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackStrip)
};

} // namespace tr256
