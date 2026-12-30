#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/Parameters.h"
#include "Widgets.h"

namespace tr256
{

/**
    "Retorno do reverb" panel (Nível, Tempo, Pré-delay e Tom) in a 2 x 2 grid.
    It sits on top of the master strip in the master column, aligned with the
    top of the channel strips.
*/
class ReverbPanel final : public juce::Component
{
public:
    explicit ReverbPanel (Parameters& parameters);

    /** Copies the current Parameters atomics into the knobs. */
    void syncFromParameters();
    void refreshThemeColours();

    std::function<void()> onReverbChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Parameters& params;

    Knob levelKnob;
    Knob timeKnob;
    Knob preDelayKnob;
    Knob toneKnob;

    juce::Rectangle<float> titleArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbPanel)
};

} // namespace tr256
