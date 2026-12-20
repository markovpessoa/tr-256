#include "MasterStrip.h"

#include <cmath>

#include "Skin3D.h"

namespace seis
{

namespace
{
    constexpr float masterKnobBox = 62.0f;

    juce::Rectangle<int> toIntRect (float x, float y, float w, float h)
    {
        return juce::Rectangle<int> ((int) std::lround (x), (int) std::lround (y),
                                     (int) std::lround (w), (int) std::lround (h));
    }
}

MasterStrip::MasterStrip (Parameters& parameters)
    : params (parameters),
      eqHighKnob ("High", theme::colours::coral, 0.5f, false, true, 38.0f),
      eqMidKnob ("Mid", theme::colours::coral, 0.5f, false, true, 38.0f),
      eqLowKnob ("Low", theme::colours::coral, 0.5f, false, true, 38.0f),
      compThreshKnob ("Thresh", theme::colours::green, 0.3f, false, true, 38.0f),
      compMakeupKnob ("Gain", theme::colours::green, 0.4f, false, true, 38.0f),
      satKnob ("Sat", theme::colours::orange, 0.35f, false, true, 38.0f),
      meterL (true, 16),
      meterR (true, 16),
      fader (theme::colours::coral, 0.72f)
{
    for (auto* knob : { &eqHighKnob, &eqMidKnob, &eqLowKnob, &compThreshKnob,
                        &compMakeupKnob, &satKnob })
        knob->setSkin3D (true);

    compMakeupKnob.setSkinOwnHead (true);
    fader.setSkin3D (true);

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
    const float cx = W * 0.5f;

    // 3D faceplate skin: the master column (labels/knobs/fader track) is
    // baked into the Blender render. Place transparent overlay controls over
    // the rendered knobs and add a small virtual GAIN knob (compressor makeup).
    auto placeKnob = [this] (Knob& knob, float worldX, float worldZ, float box)
    {
        const auto canvas = skin3d::fromWorld (worldX, worldZ);
        knob.setBounds (toIntRect (canvas.x - (float) getX() - box * 0.5f,
                                   canvas.y - (float) getY() - box * 0.5f,
                                   box, box));
    };

    placeKnob (eqHighKnob,     0.283f,  0.538f, masterKnobBox);
    placeKnob (eqMidKnob,      0.500f,  0.375f, masterKnobBox);
    placeKnob (eqLowKnob,      0.283f,  0.175f, masterKnobBox);
    placeKnob (compThreshKnob, 0.500f, -0.022f, masterKnobBox);
    placeKnob (satKnob,        0.283f, -0.232f, masterKnobBox);

    // Fader + two LED meters beside the baked track.
    const float colCenterWorld = 0.3775f;
    const float faderTopCanvas = skin3d::fromWorld (colCenterWorld, -0.464f).y;
    const float faderBottomCanvas = skin3d::fromWorld (colCenterWorld, -1.043f).y;
    const float faderTop = faderTopCanvas - (float) getY();
    const float faderH = juce::jmax (120.0f, faderBottomCanvas - faderTopCanvas);
    const float faderX = cx - 32.0f;

    fader.setBounds (toIntRect (faderX, faderTop, 64.0f, faderH));
    meterL.setBounds (toIntRect (faderX - 18.0f, faderTop, 8.0f, faderH));
    meterR.setBounds (toIntRect (faderX - 8.0f, faderTop, 8.0f, faderH));

    // Virtual GAIN knob in the free space at the lower right of the master
    // column (COMP is at the right column above, SAT at the left).
    compMakeupKnob.setBounds (toIntRect (cx + 19.0f, faderTop - 96.0f, 52.0f, 64.0f));

    grLeds.setBounds (toIntRect (cx - 20.0f, faderTop - 25.0f, 40.0f, 6.0f));

    badgeArea = {};
    headLineY = 0.0f;
}

void MasterStrip::paint (juce::Graphics&)
{
    // Fully baked by the 3D faceplate; child overlays draw the live parts.
}

} // namespace seis
