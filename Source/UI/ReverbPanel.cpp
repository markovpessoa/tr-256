#include "ReverbPanel.h"

#include <cmath>

#include "Skin3D.h"

namespace seis
{

namespace
{
    constexpr float reverbKnobDiameter = 38.0f;
    constexpr float reverbKnobBox = 62.0f;
}

ReverbPanel::ReverbPanel (Parameters& parameters)
    : params (parameters),
      levelKnob ("Level", theme::colours::orange, 0.4f, false, true, reverbKnobDiameter),
      timeKnob ("Time", theme::colours::orange, 0.55f, false, true, reverbKnobDiameter),
      preDelayKnob ("Pre-delay", theme::colours::orange, 0.3f, false, true, reverbKnobDiameter),
      toneKnob ("Tone", theme::colours::orange, 0.6f, false, true, reverbKnobDiameter)
{
    for (auto* knob : { &levelKnob, &timeKnob, &preDelayKnob, &toneKnob })
    {
        knob->setSkin3D (true);
        addAndMakeVisible (*knob);
    }

    levelKnob.onValueChange = [this] (float v)
    {
        params.reverbLevel.store (v, std::memory_order_relaxed);

        if (onReverbChanged != nullptr)
            onReverbChanged();
    };

    timeKnob.onValueChange = [this] (float v)
    {
        params.reverbTime.store (v, std::memory_order_relaxed);

        if (onReverbChanged != nullptr)
            onReverbChanged();
    };

    preDelayKnob.onValueChange = [this] (float v)
    {
        params.reverbPreDelay.store (v, std::memory_order_relaxed);

        if (onReverbChanged != nullptr)
            onReverbChanged();
    };

    toneKnob.onValueChange = [this] (float v)
    {
        params.reverbTone.store (v, std::memory_order_relaxed);

        if (onReverbChanged != nullptr)
            onReverbChanged();
    };

    syncFromParameters();
}

void ReverbPanel::syncFromParameters()
{
    levelKnob.setValue (params.reverbLevel.load (std::memory_order_relaxed));
    timeKnob.setValue (params.reverbTime.load (std::memory_order_relaxed));
    preDelayKnob.setValue (params.reverbPreDelay.load (std::memory_order_relaxed));
    toneKnob.setValue (params.reverbTone.load (std::memory_order_relaxed));
}

void ReverbPanel::paint (juce::Graphics&)
{
    // Fully baked by the 3D faceplate; the knob children draw live pointers.
}

void ReverbPanel::resized()
{
    auto placeKnob = [this] (Knob& knob, float worldX, float worldZ)
    {
        const auto canvas = skin3d::fromWorld (worldX, worldZ);
        knob.setBounds ((int) std::lround (canvas.x - (float) getX() - reverbKnobBox * 0.5f),
                        (int) std::lround (canvas.y - (float) getY() - reverbKnobBox * 0.5f),
                        (int) std::lround (reverbKnobBox), (int) std::lround (reverbKnobBox));
    };

    placeKnob (levelKnob,    0.273f, 1.187f);
    placeKnob (timeKnob,     0.500f, 1.187f);
    placeKnob (preDelayKnob, 0.273f, 0.951f);
    placeKnob (toneKnob,     0.500f, 0.951f);

    titleArea = {};
}

} // namespace seis
