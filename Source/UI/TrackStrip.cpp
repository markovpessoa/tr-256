#include "TrackStrip.h"

#include <cmath>

#include "Skin3D.h"

namespace seis
{

namespace
{
    // Knobs are baked into the 3D faceplate; the live component is a square
    // hit/pointer box centred on the rendered knob.
    constexpr float knobBox = 62.0f;

    juce::Rectangle<int> toRect (float x, float y, float w, float h)
    {
        return juce::Rectangle<int> ((int) std::lround (x), (int) std::lround (y),
                                     (int) std::lround (w), (int) std::lround (h));
    }
}

TrackStrip::TrackStrip (int trackIndex, Parameters& parameters)
    : index (trackIndex),
      params (parameters),
      inputKnob ("Input", theme::colours::blue, 0.5f, false, true, 38.0f),
      hpKnob ("HPF", theme::colours::blue, 0.0f, false, true, 38.0f),
      highKnob ("High", theme::colours::coral, 0.5f, false, true, 38.0f),
      midKnob ("Mid", theme::colours::coral, 0.5f, false, true, 38.0f),
      lowKnob ("Low", theme::colours::coral, 0.5f, false, true, 38.0f),
      compKnob ("Comp", theme::colours::green, 0.3f, false, true, 38.0f),
      reverbKnob ("Reverb", theme::colours::orange, 0.2f, false, true, 38.0f),
      panKnob ("Pan", theme::colours::blue, 0.5f, false, true, 38.0f),
      armButton (MiniButtonIcon::recordDot, theme::colours::coral),
      muteButton (MiniButtonIcon::letterM, theme::colours::blue),
      soloButton (MiniButtonIcon::letterS, theme::colours::orange),
      meter (false, 16),
      fader (theme::colours::green, 0.7f)
{
    setOpaque (false);

    armButton.setTooltip ("Record (arms the track)");
    muteButton.setTooltip ("Mute");
    soloButton.setTooltip ("Solo");

    for (auto* knob : { &inputKnob, &hpKnob, &highKnob, &midKnob, &lowKnob, &compKnob, &reverbKnob, &panKnob })
        knob->setSkin3D (true);

    fader.setSkin3D (true);

    nameLabel.setFont (theme::font (theme::Weight::semibold, 11.0f, 0.06f));
    nameLabel.setColour (juce::Label::textColourId, theme::colours::green);

    addAndMakeVisible (nameLabel);
    addAndMakeVisible (inputBadge);

    for (auto* knob : { &inputKnob, &hpKnob, &highKnob, &midKnob, &lowKnob, &compKnob, &reverbKnob, &panKnob })
        addAndMakeVisible (*knob);

    addAndMakeVisible (grLeds);
    addAndMakeVisible (armButton);
    addAndMakeVisible (muteButton);
    addAndMakeVisible (soloButton);
    addAndMakeVisible (meter);
    addAndMakeVisible (fader);

    auto& tp = params.tracks[(size_t) index];

    inputKnob.onValueChange = [this] (float v) { params.tracks[(size_t) index].inputGain.store (v, std::memory_order_relaxed); notifyChanged(); };
    hpKnob.onValueChange = [this] (float v) { params.tracks[(size_t) index].highPass.store (v, std::memory_order_relaxed); notifyChanged(); };
    highKnob.onValueChange = [this] (float v) { params.tracks[(size_t) index].eqHigh.store (v, std::memory_order_relaxed); notifyChanged(); };
    midKnob.onValueChange = [this] (float v) { params.tracks[(size_t) index].eqMid.store (v, std::memory_order_relaxed); notifyChanged(); };
    lowKnob.onValueChange = [this] (float v) { params.tracks[(size_t) index].eqLow.store (v, std::memory_order_relaxed); notifyChanged(); };
    compKnob.onValueChange = [this] (float v) { params.tracks[(size_t) index].compAmount.store (v, std::memory_order_relaxed); notifyChanged(); };
    reverbKnob.onValueChange = [this] (float v) { params.tracks[(size_t) index].reverbSend.store (v, std::memory_order_relaxed); notifyChanged(); };
    panKnob.onValueChange = [this] (float v) { params.tracks[(size_t) index].pan.store (v, std::memory_order_relaxed); notifyChanged(); };

    fader.onValueChange = [this] (float v) { params.tracks[(size_t) index].fader.store (v, std::memory_order_relaxed); notifyChanged(); };

    armButton.onClick = [this]
    {
        params.tracks[(size_t) index].setArmed (armButton.isToggled());
        notifyChanged();
    };

    muteButton.onClick = [this]
    {
        params.tracks[(size_t) index].mute.store (muteButton.isToggled(), std::memory_order_relaxed);
        notifyChanged();
    };

    soloButton.onClick = [this]
    {
        params.tracks[(size_t) index].solo.store (soloButton.isToggled(), std::memory_order_relaxed);
        notifyChanged();
    };

    inputBadge.onClick = [this]
    {
        params.tracks[(size_t) index].inputSource.store (inputBadge.getSource(), std::memory_order_relaxed);
        notifyChanged();
    };

    nameLabel.onNameCommitted = [this] (const juce::String& name)
    {
        if (onNameChanged != nullptr)
            onNameChanged (index, name);
    };

    nameLabel.onEditFinished = [this]
    {
        if (onEditFinished != nullptr)
            onEditFinished();
    };

    nameLabel.onContextMenu = [this]
    {
        if (onContextMenu != nullptr)
            onContextMenu (index);
    };

    juce::ignoreUnused (tp);
    syncFromParameters();
}

void TrackStrip::notifyChanged()
{
    if (onParameterChanged != nullptr)
        onParameterChanged();
}

void TrackStrip::syncFromParameters()
{
    const auto s = params.tracks[(size_t) index].snapshot();

    inputKnob.setValue (s.inputGain);
    hpKnob.setValue (s.highPass);
    highKnob.setValue (s.eqHigh);
    midKnob.setValue (s.eqMid);
    lowKnob.setValue (s.eqLow);
    compKnob.setValue (s.compAmount);
    reverbKnob.setValue (s.reverbSend);
    panKnob.setValue (s.pan);
    fader.setValue (s.fader);

    armButton.setToggled (s.armed);
    muteButton.setToggled (s.mute);
    soloButton.setToggled (s.solo);
    inputBadge.setSource (s.inputSource);
}

void TrackStrip::setName (const juce::String& name)
{
    nameLabel.setNameText (name);
}

void TrackStrip::setArmEnabled (bool shouldEnable)
{
    armButton.setEnabled (shouldEnable);
    inputBadge.setCycleEnabled (shouldEnable);
}

void TrackStrip::setMeters (float peakLinear, float reductionDb, float dt)
{
    meter.setLevelNorm (meterNormFromPeak (peakLinear), dt);
    grLeds.setReductionDb (reductionDb);
}

void TrackStrip::resized()
{
    const float W = (float) getWidth();

    // ---- 3D faceplate skin ---------------------------------------------------
    // Everything visual (panel, knob bodies, printed labels, fader track) is
    // baked into the Blender render; the children are transparent hit/overlay
    // controls positioned over the rendered controls.
    const float colCenterWorld = -2.2625f + (float) index * 0.435f;

    auto placeKnob = [this] (Knob& knob, float worldX, float worldZ)
    {
        const auto canvas = skin3d::fromWorld (worldX, worldZ);
        knob.setBounds (toRect (canvas.x - (float) getX() - knobBox * 0.5f,
                                canvas.y - (float) getY() - knobBox * 0.5f,
                                knobBox, knobBox));
    };

    struct KnobSpec { Knob* knob; float dx; float worldZ; };
    const KnobSpec specs[] = {
        { &inputKnob,  -0.0875f, 1.10f },
        { &hpKnob,      0.0825f, 0.91f },
        { &highKnob,   -0.0875f, 0.72f },
        { &midKnob,     0.0825f, 0.53f },
        { &lowKnob,    -0.0875f, 0.34f },
        { &compKnob,    0.0825f, 0.15f },
        { &reverbKnob, -0.0875f, -0.04f },
        { &panKnob,     0.0825f, -0.22f },
    };

    for (const auto& spec : specs)
        placeKnob (*spec.knob, colCenterWorld + spec.dx, spec.worldZ);

    // Fader / meter / arm-mute-solo area below the baked PAN label. The fader
    // is centred on the exact pixel column of the baked track line.
    const float trackLocalX = skin3d::channelFaderCanvasX[juce::jlimit (0, 5, index)]
                              - (float) getX();
    const float faderTop = skin3d::channelFaderTopCanvasY - (float) getY();
    const float faderH = skin3d::channelFaderBottomCanvasY - skin3d::channelFaderTopCanvasY;
    const float faderX = trackLocalX - 32.0f;

    fader.setBounds (toRect (faderX, faderTop, 64.0f, faderH));
    meter.setBounds (toRect (faderX - 13.0f, faderTop, 8.0f, faderH));

    const float btnSize = MiniToggleButton::preferredSize;
    const float btnGap = 6.0f;
    const float buttonsX = trackLocalX + 38.0f;

    armButton.setBounds (toRect (buttonsX, faderTop, btnSize, btnSize));
    muteButton.setBounds (toRect (buttonsX, faderTop + btnSize + btnGap, btnSize, btnSize));
    soloButton.setBounds (toRect (buttonsX, faderTop + 2.0f * (btnSize + btnGap), btnSize, btnSize));

    // Compressor gain-reduction LEDs between the PAN label and the fader top.
    grLeds.setBounds (toRect (trackLocalX - 20.0f, faderTop - 27.0f, 40.0f, 6.0f));

    // Name / input source inside the baked top display window.
    const float winX = 15.0f;
    const float winY = 14.0f;
    const float winH = 31.0f;
    const float badgeW = InputBadge::preferredWidth();
    const float badgeX = W - 18.0f - badgeW;
    const float labelX = winX + 14.0f;

    nameLabel.setBounds (toRect (labelX, winY, juce::jmax (20.0f, badgeX - 5.0f - labelX), winH));
    inputBadge.setBounds (toRect (badgeX, winY + (winH - 18.0f) * 0.5f, badgeW, 18.0f));

    badgeArea = { winX, winY, 12.0f, winH };
    headLineY = 0.0f;
}

void TrackStrip::paint (juce::Graphics& g)
{
    // Channel number inside the baked display window (the 3D faceplate itself
    // is painted once by Stage behind all strips).
    theme::drawText (g, juce::String (index + 1), { 17.0f, 14.0f, 12.0f, 31.0f },
                     juce::Justification::centred,
                     theme::font (theme::Weight::semibold, 11.0f, 0.0f),
                     theme::colours::green.withAlpha (0.75f));
}

} // namespace seis
