#include "ReverbPanel.h"

#include <cmath>

#include "Skin3D.h"

namespace tr256
{

namespace
{
    constexpr float reverbKnobDiameter = 38.0f;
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

    levelKnob.setSkinKnobSeries (skin3d::KnobSeries::reverbLevel);
    timeKnob.setSkinKnobSeries (skin3d::KnobSeries::reverbTime);
    preDelayKnob.setSkinKnobSeries (skin3d::KnobSeries::reverbPreDelay);
    toneKnob.setSkinKnobSeries (skin3d::KnobSeries::reverbTone);

    levelKnob.setValueFormatter ([] (float v) { return valueFormat::percent (v); });
    timeKnob.setValueFormatter ([] (float v) { return valueFormat::percent (v); });
    preDelayKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::ms (reverbPreDelayMsForKnob (v), 0);
    });
    toneKnob.setValueFormatter ([] (float v) { return valueFormat::percent (v); });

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

void ReverbPanel::refreshThemeColours()
{
    for (auto* knob : { &levelKnob, &timeKnob, &preDelayKnob, &toneKnob })
        knob->setAccentColour (theme::colours::orange);

    repaint();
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
    const auto skin = skin3d::activeSkin();
    const float box = skin3d::knobOverlayBox (skin);

    auto placeKnob = [this, skin, box] (Knob& knob, skin3d::KnobSeries series,
                                         const skin3d::KnobCenter& canvasCenter)
    {
        if (skin == skin3d::Skin::analog01)
        {
            const auto sprite = skin3d::analog01KnobSpriteBounds (series, -1);

            if (! sprite.isEmpty())
            {
                knob.setVisible (true);
                knob.setBounds (sprite.translated (-getX(), -getY()));
                return;
            }

            if (skin3d::hasSvgMapping (skin))
            {
                knob.setVisible (false);
                return;
            }

            // Fallback for the legacy embedded export (old Bounds mapping).
            const auto topLeft = skin3d::analog01KnobBoundsTopLeft (series);
            knob.setVisible (true);
            knob.setBounds ((int) std::lround (topLeft.x - (float) getX()),
                            (int) std::lround (topLeft.y - (float) getY()),
                            (int) std::lround (box), (int) std::lround (box));
            return;
        }

        knob.setVisible (true);
        knob.setBounds ((int) std::lround (canvasCenter.x - (float) getX() - box * 0.5f),
                        (int) std::lround (canvasCenter.y - (float) getY() - box * 0.5f),
                        (int) std::lround (box), (int) std::lround (box));
    };

    placeKnob (levelKnob,    skin3d::KnobSeries::reverbLevel,
               skin3d::reverbLevelCenterFor (skin));
    placeKnob (timeKnob,     skin3d::KnobSeries::reverbTime,
               skin3d::reverbTimeCenterFor (skin));
    placeKnob (preDelayKnob, skin3d::KnobSeries::reverbPreDelay,
               skin3d::reverbPreDelayCenterFor (skin));
    placeKnob (toneKnob,     skin3d::KnobSeries::reverbTone,
               skin3d::reverbToneCenterFor (skin));

    titleArea = {};
}

} // namespace tr256
