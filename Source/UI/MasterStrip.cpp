#include "MasterStrip.h"

#include <cmath>

#include "Skin3D.h"

namespace tr256
{

namespace
{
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
      satKnob ("Sat", theme::colours::orange, 0.35f, false, true, 38.0f),
      gainOutKnob ("Gain Out", theme::colours::blue, 0.5f, false, true, 38.0f),
      monitorOutKnob ("Monitor Out", theme::colours::blue, 1.0f, false, true, 125.0f),
      meterL (true, 16),
      meterR (true, 16),
      fader (theme::colours::coral, 0.5f)
{
    for (auto* knob : { &eqHighKnob, &eqMidKnob, &eqLowKnob, &compThreshKnob, &satKnob,
                        &gainOutKnob, &monitorOutKnob })
    {
        knob->setSkin3D (true);
    }

    eqHighKnob.setSkinKnobSeries (skin3d::KnobSeries::masterHigh);
    eqMidKnob.setSkinKnobSeries (skin3d::KnobSeries::masterMid);
    eqLowKnob.setSkinKnobSeries (skin3d::KnobSeries::masterLow);
    compThreshKnob.setSkinKnobSeries (skin3d::KnobSeries::masterComp);
    satKnob.setSkinKnobSeries (skin3d::KnobSeries::masterSat);
    gainOutKnob.setSkinKnobSeries (skin3d::KnobSeries::masterGainOut);
    monitorOutKnob.setSkinKnobSeries (skin3d::KnobSeries::masterMonitorOut);

    gainOutKnob.setTooltip ("GAIN OUT (master output gain before the limiter; 0 dB at the centre, up to +12 dB)");
    monitorOutKnob.setTooltip ("MONITOR OUT (live monitoring attenuator; max = unity 0 dB, no output clipping)");

    fader.setSkin3D (true);

    addAndMakeVisible (eqHighKnob);
    addAndMakeVisible (eqMidKnob);
    addAndMakeVisible (eqLowKnob);
    addAndMakeVisible (compThreshKnob);
    addAndMakeVisible (satKnob);
    addAndMakeVisible (gainOutKnob);
    addAndMakeVisible (monitorOutKnob);
    addAndMakeVisible (grLeds);
    addAndMakeVisible (compMeter);
    compMeter.setVisible (false);
    addAndMakeVisible (meterL);
    addAndMakeVisible (meterR);
    addAndMakeVisible (fader);
    addAndMakeVisible (outputMeter);
    outputMeter.setVisible (false);
    addAndMakeVisible (limiterMeter);
    limiterMeter.setVisible (false);

    eqHighKnob.setValueFormatter ([] (float v) { return valueFormat::signedDb (eqDbForKnob (v)); });
    eqMidKnob.setValueFormatter ([] (float v) { return valueFormat::signedDb (eqDbForKnob (v)); });
    eqLowKnob.setValueFormatter ([] (float v) { return valueFormat::signedDb (eqDbForKnob (v)); });
    compThreshKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::signedDb (compressorThresholdDbForKnob (v));
    });
    satKnob.setValueFormatter ([] (float v) { return valueFormat::percent (v); });
    gainOutKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::gainDb (masterFaderGainForValue (v));
    });
    monitorOutKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::gainDb (monitorOutGainForValue (v));
    });

    eqHighKnob.onValueChange = [this] (float v) { params.masterEqHigh.store (v, std::memory_order_relaxed); notifyChanged(); };
    eqMidKnob.onValueChange = [this] (float v) { params.masterEqMid.store (v, std::memory_order_relaxed); notifyChanged(); };
    eqLowKnob.onValueChange = [this] (float v) { params.masterEqLow.store (v, std::memory_order_relaxed); notifyChanged(); };
    compThreshKnob.onValueChange = [this] (float v) { params.masterCompThresh.store (v, std::memory_order_relaxed); notifyChanged(); };
    satKnob.onValueChange = [this] (float v) { params.masterSaturation.store (v, std::memory_order_relaxed); notifyChanged(); };
    gainOutKnob.onValueChange = [this] (float v) { params.masterFader.store (v, std::memory_order_relaxed); notifyChanged(); };
    monitorOutKnob.onValueChange = [this] (float v)
    {
        params.masterMonitorOut.store (monitorOutParamForKnob (v), std::memory_order_relaxed);

        if (onMonitorOutChanged != nullptr)
            onMonitorOutChanged();
    };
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
    satKnob.setValue (params.masterSaturation.load (std::memory_order_relaxed));
    gainOutKnob.setValue (params.masterFader.load (std::memory_order_relaxed));
    monitorOutKnob.setValue (monitorOutKnobForParam (params.masterMonitorOut.load (std::memory_order_relaxed)));
    fader.setValue (params.masterFader.load (std::memory_order_relaxed));
}

void MasterStrip::refreshThemeColours()
{
    eqHighKnob.setAccentColour (theme::colours::coral);
    eqMidKnob.setAccentColour (theme::colours::coral);
    eqLowKnob.setAccentColour (theme::colours::coral);
    compThreshKnob.setAccentColour (theme::colours::green);
    satKnob.setAccentColour (theme::colours::orange);
    gainOutKnob.setAccentColour (theme::colours::blue);
    monitorOutKnob.setAccentColour (theme::colours::blue);
    fader.setAccentColour (theme::colours::coral);
    repaint();
}

void MasterStrip::setMeters (float peakLeft, float peakRight, float reductionDb,
                             float limiterReductionDb, float dt)
{
    meterL.setLevelNorm (meterNormFromPeak (peakLeft), dt);
    meterR.setLevelNorm (meterNormFromPeak (peakRight), dt);
    outputMeter.setLevels (peakLeft, peakRight, dt);
    grLeds.setReductionDb (reductionDb);
    compMeter.setReductionDb (reductionDb);
    limiterMeter.setReductionDb (limiterReductionDb, dt);
}

void MasterStrip::resized()
{
    const float W = (float) getWidth();
    const float cx = W * 0.5f;

    // 3D faceplate skin: the master column (labels/knobs/fader track) is
    // baked into the Blender render. Place transparent overlay controls over
    // the rendered knobs (the old virtual GAIN knob was removed).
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
                // The external background/mapping may omit a legacy control
                // (the new Analog_01 master layout has no MID knob, and an old
                // SVG has no GAIN OUT/MONITOR OUT): hide it instead of leaving
                // an old embedded knob floating.
                knob.setVisible (false);
                return;
            }

            // Fallback for the legacy embedded export (old Bounds mapping).
            const auto topLeft = skin3d::analog01KnobBoundsTopLeft (series);
            knob.setVisible (true);
            knob.setBounds (toIntRect (topLeft.x - (float) getX(), topLeft.y - (float) getY(),
                                       box, box));
            return;
        }

        knob.setVisible (true);
        knob.setBounds (toIntRect (canvasCenter.x - (float) getX() - box * 0.5f,
                                   canvasCenter.y - (float) getY() - box * 0.5f,
                                   box, box));
    };

    placeKnob (eqHighKnob,     skin3d::KnobSeries::masterHigh, skin3d::masterHighCenter);
    placeKnob (eqMidKnob,      skin3d::KnobSeries::masterMid,  skin3d::masterMidCenter);
    placeKnob (eqLowKnob,      skin3d::KnobSeries::masterLow,  skin3d::masterLowCenter);
    placeKnob (compThreshKnob, skin3d::KnobSeries::masterComp, skin3d::masterCompCenter);
    placeKnob (satKnob,        skin3d::KnobSeries::masterSat,  skin3d::masterSatCenter);

    // New master output controls only exist in the updated Analog_01 layout
    // (`knob-gain-out` / `knob-monitor-out` in ui_layout.svg). Keep them
    // hidden in the Light skin and in older Analog_01 mappings.
    if (skin == skin3d::Skin::analog01)
    {
        placeKnob (gainOutKnob,    skin3d::KnobSeries::masterGainOut,    skin3d::masterGainOutCenter);
        placeKnob (monitorOutKnob, skin3d::KnobSeries::masterMonitorOut, skin3d::masterMonitorOutCenter);
    }
    else
    {
        gainOutKnob.setVisible (false);
        monitorOutKnob.setVisible (false);
    }

    // Fader + LED meters beside the baked track, centred on its measured
    // pixel column. The Analog_01 faceplate bakes one wider black meter slot
    // for the master (29.60 px); the stereo L/R bars share it side by side
    // (12 px each, 2 px gap, ~2 px inset from each edge). When
    // ui_layout.svg provides fader-path-master, its X centre and Y limits
    // drive the cap centre. The updated Analog_01 master replaced the fader
    // with the GAIN OUT knob and removed Meter-Master, so those legacy
    // overlays are hidden when the SVG mapping says they are absent.
    const auto activeSkin = skin;
    const auto capLayout = skin3d::faderCapLayout (activeSkin);
    const float trackLocalX = skin3d::masterFaderCenterX (activeSkin) - (float) getX();
    const float faderTop = skin3d::masterFaderTopCanvasY - (float) getY();
    const float faderH = skin3d::masterFaderBottomCanvasY - skin3d::masterFaderTopCanvasY;
    skin3d::FaderTrackLayout svgTrack;

    if (skin3d::svgFaderTrack (activeSkin, true, 0, svgTrack))
    {
        const float capH = (float) juce::jmax (1, skin3d::faderCap().getHeight());
        const float topCanvas = std::floor (svgTrack.topY - capH * 0.5f);
        const float bottomCanvas = std::ceil (svgTrack.bottomY + capH * 0.5f);
        const float faderX = svgTrack.centerX - capLayout.bodyCenterFromLeft - (float) getX();

        fader.setVisible (true);
        fader.setBounds (toIntRect (faderX, topCanvas - (float) getY(),
                                    capLayout.width, bottomCanvas - topCanvas));
        fader.setSkinCenterTravel (svgTrack.topY - topCanvas,
                                   svgTrack.bottomY - topCanvas);
    }
    else if (activeSkin == skin3d::Skin::analog01 && skin3d::hasSvgMapping (activeSkin))
    {
        fader.setVisible (false);
        fader.clearSkinCenterTravel();
    }
    else
    {
        const float faderX = trackLocalX - capLayout.bodyCenterFromLeft;
        fader.setVisible (true);
        fader.clearSkinCenterTravel();
        fader.setBounds (toIntRect (faderX, faderTop, capLayout.width, faderH));
    }

    juce::Rectangle<float> masterMeterRect;
    const bool hasMasterMeterPath = skin3d::svgPathBounds (activeSkin, "Meter-Master", masterMeterRect);

    if (activeSkin == skin3d::Skin::analog01
        && skin3d::hasSvgMapping (activeSkin) && ! hasMasterMeterPath)
    {
        meterL.setVisible (false);
        meterR.setVisible (false);
    }
    else
    {
        const float meterCenterX = skin3d::masterMeterCenterX (activeSkin) - (float) getX();
        const float meterTop = skin3d::meterSlotTopCanvasY + 4.0f - (float) getY();
        const float meterH = (skin3d::meterSlotBottomCanvasY - skin3d::meterSlotTopCanvasY) - 8.0f;

        const float usableW = skin3d::masterMeterSlotWidth (activeSkin) - 4.0f;
        const float meterGap = 2.0f;
        const float meterW = (usableW - meterGap) * 0.5f;
        const float barsLeft = meterCenterX - usableW * 0.5f;

        meterL.setBounds (toIntRect (barsLeft, meterTop, meterW, meterH));
        meterR.setBounds (toIntRect (barsLeft + meterW + meterGap, meterTop, meterW, meterH));
        meterL.setVisible (true);
        meterR.setVisible (true);
    }

    grLeds.setBounds (toIntRect (cx - 20.0f, faderTop - 25.0f, 40.0f, 6.0f));

    // Analog_01 SSL-style Bus Comp meter: needle clipped to the SVG screen
    // box, pivoting below the scale at bus-comp-center. When this meter is
    // present the old four master GR dots are hidden (the new faceplate has
    // no LED recesses above the master fader).
    skin3d::BusCompMeterLayout busCompLayout;

    if (skin3d::svgBusCompMeter (activeSkin, busCompLayout))
    {
        const auto screenInt = busCompLayout.screen.getSmallestIntegerContainer();
        const float needleLength = juce::jmax (8.0f,
                                               (busCompLayout.pivot.y - busCompLayout.screen.getY())
                                                   * 0.74f);
        compMeter.setBounds (screenInt.translated (-getX(), -getY()));
        compMeter.setGeometry ({ busCompLayout.pivot.x - (float) screenInt.getX(),
                                 busCompLayout.pivot.y - (float) screenInt.getY() },
                               needleLength);
        compMeter.setVisible (true);
        grLeds.setVisible (false);
    }
    else
    {
        compMeter.setVisible (false);
        grLeds.setVisible (true);
    }

    // Analog_01 updated master: stereo output meter inside the `output meter`
    // slot left of GAIN OUT (path id has a leading space in the export; the
    // SVG lookup also matches trimmed ids).
    juce::Rectangle<float> outputMeterRect;

    if (activeSkin == skin3d::Skin::analog01
        && skin3d::svgPathBounds (activeSkin, "output meter", outputMeterRect))
    {
        outputMeter.setBounds (outputMeterRect.toNearestInt().translated (-getX(), -getY()));
        outputMeter.setVisible (true);
    }
    else
    {
        outputMeter.setVisible (false);
    }

    // Analog_01 updated master: limiter gain-reduction display inside the
    // `Limiter Gain reduction` slot beside GAIN OUT.
    juce::Rectangle<float> limiterRect;

    if (activeSkin == skin3d::Skin::analog01
        && skin3d::svgPathBounds (activeSkin, "Limiter Gain reduction", limiterRect))
    {
        limiterMeter.setBounds (limiterRect.toNearestInt().translated (-getX(), -getY()));
        limiterMeter.setVisible (true);
    }
    else
    {
        limiterMeter.setVisible (false);
    }

    badgeArea = {};
    headLineY = 0.0f;
}

void MasterStrip::paint (juce::Graphics&)
{
    // Fully baked by the 3D faceplate; child overlays draw the live parts.
}

} // namespace tr256
