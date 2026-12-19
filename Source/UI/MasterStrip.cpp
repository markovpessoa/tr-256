#include "MasterStrip.h"

#include <cmath>

namespace seis
{

namespace
{
    constexpr float masterKnobDiameter = 64.0f;

    juce::Rectangle<int> toIntRect (float x, float y, float w, float h)
    {
        return juce::Rectangle<int> ((int) std::lround (x), (int) std::lround (y),
                                     (int) std::lround (w), (int) std::lround (h));
    }
}

MasterStrip::MasterStrip (Parameters& parameters)
    : params (parameters),
      eqHighKnob ("High", theme::colours::coral, 0.5f, false, true, masterKnobDiameter),
      eqMidKnob ("Mid", theme::colours::coral, 0.5f, false, true, masterKnobDiameter),
      eqLowKnob ("Low", theme::colours::coral, 0.5f, false, true, masterKnobDiameter),
      compThreshKnob ("Thresh", theme::colours::green, 0.3f, false, true, masterKnobDiameter),
      compMakeupKnob ("Gain", theme::colours::green, 0.4f, false, true, masterKnobDiameter),
      satKnob ("Sat", theme::colours::orange, 0.35f, false, true, masterKnobDiameter),
      meterL (true, 16),
      meterR (true, 16),
      fader (theme::colours::coral, 0.72f)
{
    addAndMakeVisible (eqHighKnob);
    addAndMakeVisible (eqMidKnob);
    addAndMakeVisible (eqLowKnob);
    addAndMakeVisible (compThreshKnob);
    addAndMakeVisible (compMakeupKnob);
    addAndMakeVisible (satKnob);
    addAndMakeVisible (grLeds);
    addAndMakeVisible (meterL);
    addAndMakeVisible (meterR);
    addAndMakeVisible (fader);

    eqHighKnob.onValueChange = [this] (float v) { params.masterEqHigh.store (v, std::memory_order_relaxed); notifyChanged(); };
    eqMidKnob.onValueChange = [this] (float v) { params.masterEqMid.store (v, std::memory_order_relaxed); notifyChanged(); };
    eqLowKnob.onValueChange = [this] (float v) { params.masterEqLow.store (v, std::memory_order_relaxed); notifyChanged(); };
    compThreshKnob.onValueChange = [this] (float v) { params.masterCompThresh.store (v, std::memory_order_relaxed); notifyChanged(); };
    compMakeupKnob.onValueChange = [this] (float v) { params.masterCompMakeup.store (v, std::memory_order_relaxed); notifyChanged(); };
    satKnob.onValueChange = [this] (float v) { params.masterSaturation.store (v, std::memory_order_relaxed); notifyChanged(); };
    fader.onValueChange = [this] (float v) { params.masterFader.store (v, std::memory_order_relaxed); notifyChanged(); };

    syncFromParameters();
}

void MasterStrip::notifyChanged()
{
    if (onParameterChanged != nullptr)
        onParameterChanged();
}

void MasterStrip::syncFromParameters()
{
    eqHighKnob.setValue (params.masterEqHigh.load (std::memory_order_relaxed));
    eqMidKnob.setValue (params.masterEqMid.load (std::memory_order_relaxed));
    eqLowKnob.setValue (params.masterEqLow.load (std::memory_order_relaxed));
    compThreshKnob.setValue (params.masterCompThresh.load (std::memory_order_relaxed));
    compMakeupKnob.setValue (params.masterCompMakeup.load (std::memory_order_relaxed));
    satKnob.setValue (params.masterSaturation.load (std::memory_order_relaxed));
    fader.setValue (params.masterFader.load (std::memory_order_relaxed));
}

void MasterStrip::setMeters (float peakLeft, float peakRight, float reductionDb, float dt)
{
    meterL.setLevelNorm (meterNormFromPeak (peakLeft), dt);
    meterR.setLevelNorm (meterNormFromPeak (peakRight), dt);
    grLeds.setReductionDb (reductionDb);
}

void MasterStrip::resized()
{
    const float W = (float) getWidth();
    const float H = (float) getHeight();
    const float cx = W * 0.5f;
    const float contentLeft = 12.0f;
    const float faderH = 180.0f;
    const float faderTop = H - 12.0f - faderH;

    badgeArea = { contentLeft, 10.0f, 24.0f, 24.0f };
    headLineY = 10.0f + 35.0f - 1.0f - 0.5f;

    // No group legends: the master strip is a clean stack of EQ knobs,
    // compressor (Thresh + Gain + GR LEDs), tape saturation knob and the
    // fader/meters, spread evenly over the height it receives below the
    // reverb-return panel. The fader is 180 px so the 64 px knobs fit.
    const float bigH = eqHighKnob.getPreferredHeight(); // 79 (64 + 2 + 13)
    const float upperTop = 10.0f + 35.0f;
    const float eqH = 3.0f * bigH + 2.0f * 2.0f;  // 241
    const float compH = bigH + 4.0f + 6.0f;       // 89
    const float fitaH = bigH;                     // 79
    const float gap = juce::jmax (4.0f, (faderTop - upperTop - (eqH + compH + fitaH)) / 4.0f);

    // ---- EQ (three stacked knobs) ------------------------------------------
    float y = upperTop + gap;
    float ky = y;

    for (auto* knob : { &eqHighKnob, &eqMidKnob, &eqLowKnob })
    {
        knob->setBounds (toIntRect (cx - knob->getPreferredWidth() * 0.5f, ky,
                                    knob->getPreferredWidth(), knob->getPreferredHeight()));
        ky += bigH + 2.0f;
    }

    y += eqH + gap;

    // ---- Compressor: Thresh + Gain + GR LEDs -------------------------------
    {
        const float gapKnobs = 8.0f;
        const float total = compThreshKnob.getPreferredWidth() + gapKnobs + compMakeupKnob.getPreferredWidth();
        float x = cx - total * 0.5f;
        compThreshKnob.setBounds (toIntRect (x, y, compThreshKnob.getPreferredWidth(), compThreshKnob.getPreferredHeight()));
        x += compThreshKnob.getPreferredWidth() + gapKnobs;
        compMakeupKnob.setBounds (toIntRect (x, y, compMakeupKnob.getPreferredWidth(), compMakeupKnob.getPreferredHeight()));
    }

    grLeds.setBounds (toIntRect (cx - 20.0f, y + bigH + 4.0f, 40.0f, 6.0f));

    y += compH + gap;

    // ---- Fita (saturation) --------------------------------------------------
    satKnob.setBounds (toIntRect (cx - satKnob.getPreferredWidth() * 0.5f, y,
                                  satKnob.getPreferredWidth(), satKnob.getPreferredHeight()));

    // ---- Fader + wide meters (bottom aligned, margin-top: 0) --------------
    const float totalW = 12.0f + 10.0f + 12.0f + 10.0f + Fader::preferredWidth;
    const float x0 = cx - totalW * 0.5f;
    meterL.setBounds (toIntRect (x0, faderTop, 12.0f, faderH));
    meterR.setBounds (toIntRect (x0 + 22.0f, faderTop, 12.0f, faderH));
    fader.setBounds (toIntRect (x0 + 44.0f, faderTop, Fader::preferredWidth, faderH));
}

void MasterStrip::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), 12.0f, 1.5f);

    g.setColour (theme::colours::stroke2);
    g.fillRect (12.0f, headLineY, (float) getWidth() - 24.0f, 1.0f);

    // "M" badge in blue.
    g.setColour (theme::colours::blue);
    g.drawRoundedRectangle (badgeArea.reduced (0.75f), 7.0f, 1.5f);
    theme::drawText (g, "M", badgeArea, juce::Justification::centred,
                     theme::font (theme::Weight::medium, 12.0f, 0.0f), theme::colours::blue);

    theme::drawText (g, "MASTER", { 44.0f, 10.0f, (float) getWidth() - 56.0f, 24.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 13.0f, 0.07f), theme::colours::text);
}

} // namespace seis
