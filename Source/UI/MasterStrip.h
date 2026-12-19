#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/Parameters.h"
#include "Widgets.h"

namespace seis
{

/** Master strip: global 3-band EQ, compressor (Limiar + Ganho) with GR LEDs,
    tape saturation, stereo LED meters and master fader. */
class MasterStrip final : public juce::Component
{
public:
    explicit MasterStrip (Parameters& parameters);

    void syncFromParameters();
    void setMeters (float peakLeft, float peakRight, float reductionDb, float dt);

    std::function<void()> onParameterChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void notifyChanged();

    Parameters& params;

    Knob eqHighKnob;
    Knob eqMidKnob;
    Knob eqLowKnob;
    Knob compThreshKnob;
    Knob compMakeupKnob;
    Knob satKnob;

    GrLeds grLeds;
    LedMeter meterL;
    LedMeter meterR;
    Fader fader;

    juce::Rectangle<float> badgeArea;
    float headLineY { 44.5f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterStrip)
};

} // namespace seis
