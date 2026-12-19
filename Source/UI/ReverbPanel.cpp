#include "ReverbPanel.h"

#include <cmath>

#include "Theme.h"

namespace seis
{

namespace
{
    constexpr float reverbKnobDiameter = 64.0f;
}

ReverbPanel::ReverbPanel (Parameters& parameters)
    : params (parameters),
      levelKnob ("Level", theme::colours::orange, 0.4f, false, true, reverbKnobDiameter),
      timeKnob ("Time", theme::colours::orange, 0.55f, false, true, reverbKnobDiameter),
      preDelayKnob ("Pre-delay", theme::colours::orange, 0.3f, false, true, reverbKnobDiameter),
      toneKnob ("Tone", theme::colours::orange, 0.6f, false, true, reverbKnobDiameter)
{
    for (auto* knob : { &levelKnob, &timeKnob, &preDelayKnob, &toneKnob })
        addAndMakeVisible (*knob);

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

void ReverbPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), 12.0f, 1.5f);
    theme::drawSectionTitle (g, titleArea, utf8 ("Retorno do reverb"), theme::colours::orange);
}

void ReverbPanel::resized()
{
    const float W = (float) getWidth();
    const float bigH = levelKnob.getPreferredHeight();

    // Compact paddings so the 64 px knobs (2 x 2) fit in the 172 x 194 panel.
    titleArea = { 1.5f + 14.0f, 1.5f + 6.0f, W - 31.0f, 13.0f };
    const float row1Top = titleArea.getBottom() + 4.0f;

    auto centerRow = [W] (Knob& a, Knob& b, float rowY)
    {
        const float total = a.getPreferredWidth() + 16.0f + b.getPreferredWidth();
        float x = (W - total) * 0.5f;
        a.setBounds ((int) std::lround (x), (int) std::lround (rowY),
                     (int) std::lround (a.getPreferredWidth()), (int) std::lround (a.getPreferredHeight()));
        x += a.getPreferredWidth() + 16.0f;
        b.setBounds ((int) std::lround (x), (int) std::lround (rowY),
                     (int) std::lround (b.getPreferredWidth()), (int) std::lround (b.getPreferredHeight()));
    };

    centerRow (levelKnob, timeKnob, row1Top);
    centerRow (preDelayKnob, toneKnob, row1Top + bigH + 4.0f);
}

} // namespace seis
