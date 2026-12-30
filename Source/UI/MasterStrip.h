#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/Parameters.h"
#include "Widgets.h"

namespace tr256
{

/** Master strip: global 3-band EQ, compressor (Threshold/makeup), tape
    saturation, gain out / master fader, limiter gain-reduction display,
    monitor out, stereo LED meters and the SSL-style Bus Comp meter. */
class MasterStrip final : public juce::Component
{
public:
    explicit MasterStrip (Parameters& parameters);

    void syncFromParameters();
    void refreshThemeColours();
    void setMeters (float peakLeft, float peakRight, float reductionDb,
                    float limiterReductionDb, float dt);

    std::function<void()> onParameterChanged;
    std::function<void()> onMonitorOutChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void notifyChanged();

    Parameters& params;

    Knob eqHighKnob;
    Knob eqMidKnob;
    Knob eqLowKnob;
    Knob compThreshKnob;
    Knob satKnob;
    Knob gainOutKnob;
    Knob monitorOutKnob;

    GrLeds grLeds;
    BusCompMeter compMeter;
    LedMeter meterL;
    LedMeter meterR;
    Fader fader;
    OutputMeter outputMeter;
    LimiterGrMeter limiterMeter;

    juce::Rectangle<float> badgeArea;
    float headLineY { 44.5f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterStrip)
};

} // namespace tr256
