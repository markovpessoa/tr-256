#include "TrackStrip.h"

#include <cmath>
#include <utility>

#include "Skin3D.h"

namespace seis
{

namespace
{
    // Knobs are baked/overlaid on the 3D faceplate; the live component is a
    // square hit/pointer box centred on the knob (70 px for the Analog_01
    // export's larger transparent sprites, 62 px for Light).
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

    inputKnob.setSkinKnobSeries (skin3d::KnobSeries::input);
    hpKnob.setSkinKnobSeries (skin3d::KnobSeries::hpf);
    highKnob.setSkinKnobSeries (skin3d::KnobSeries::high);
    midKnob.setSkinKnobSeries (skin3d::KnobSeries::mid);
    lowKnob.setSkinKnobSeries (skin3d::KnobSeries::low);
    compKnob.setSkinKnobSeries (skin3d::KnobSeries::comp);
    reverbKnob.setSkinKnobSeries (skin3d::KnobSeries::reverb);
    panKnob.setSkinKnobSeries (skin3d::KnobSeries::pan);

    // The HPF knob is light silver on the Analog_01 background, so its fallback
    // vector marker stroke uses dark gray.
    hpKnob.setDarkKnobMarker (true);
    grLeds.setCompMeterFrames (true);

    fader.setSkin3D (true);

    nameLabel.setFont (theme::font (theme::Weight::semibold, 11.0f, 0.06f));

    addAndMakeVisible (nameLabel);
    addAndMakeVisible (inputBadge);

    for (auto* knob : { &inputKnob, &hpKnob, &highKnob, &midKnob, &lowKnob, &compKnob, &reverbKnob, &panKnob })
        addAndMakeVisible (*knob);

    addAndMakeVisible (grLeds);
    addAndMakeVisible (armButton);
    addAndMakeVisible (muteButton);
    addAndMakeVisible (soloButton);
    addAndMakeVisible (eqInButton);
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
        notifyToggled();
    };

    muteButton.onClick = [this]
    {
        params.tracks[(size_t) index].mute.store (muteButton.isToggled(), std::memory_order_relaxed);
        notifyToggled();
    };

    soloButton.onClick = [this]
    {
        params.tracks[(size_t) index].solo.store (soloButton.isToggled(), std::memory_order_relaxed);
        notifyToggled();
    };

    eqInButton.onClick = [this]
    {
        params.tracks[(size_t) index].eqEnabled.store (eqInButton.isToggled(), std::memory_order_relaxed);
        notifyToggled();
    };

    inputBadge.onSourceSelected = [this] (int newSource)
    {
        params.tracks[(size_t) index].inputSource.store (newSource, std::memory_order_relaxed);
        notifyChanged();

        if (onSourceChanged != nullptr)
            onSourceChanged (index, newSource);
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
    applySkin();
    syncFromParameters();
}

void TrackStrip::applySkin()
{
    const bool dark = skin3d::isDark();
    nameLabel.setColour (juce::Label::textColourId,
                         dark ? theme::dark::displayGreen
                              : theme::accentOnLight (theme::colours::orange));
    inputKnob.setAccentColour (theme::colours::blue);
    hpKnob.setAccentColour (theme::colours::blue);
    highKnob.setAccentColour (theme::colours::coral);
    midKnob.setAccentColour (theme::colours::coral);
    lowKnob.setAccentColour (theme::colours::coral);
    compKnob.setAccentColour (theme::colours::green);
    reverbKnob.setAccentColour (theme::colours::orange);
    panKnob.setAccentColour (theme::colours::blue);
    armButton.setAccentColour (theme::colours::coral);
    muteButton.setAccentColour (theme::colours::blue);
    soloButton.setAccentColour (theme::colours::orange);
    fader.setAccentColour (theme::colours::green);
    meter.setLightSlot (! dark);
    resized();
    repaint();
}

void TrackStrip::notifyChanged()
{
    if (onParameterChanged != nullptr)
        onParameterChanged();
}

void TrackStrip::notifyToggled()
{
    if (onToggleChanged != nullptr)
        onToggleChanged();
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
    eqInButton.setToggled (s.eqEnabled);
    inputBadge.setSource (s.inputSource);
}

void TrackStrip::setName (const juce::String& name)
{
    nameLabel.setNameText (name);
}

void TrackStrip::setArmed (bool armed)
{
    armButton.setToggled (armed);
}

void TrackStrip::setArmEnabled (bool shouldEnable)
{
    armButton.setEnabled (shouldEnable);
    inputBadge.setSelectionEnabled (shouldEnable);
}

void TrackStrip::setMeters (float peakLinear, float reductionDb, float dt)
{
    meter.setLevelNorm (meterNormFromPeak (peakLinear), dt);
    grLeds.setReductionDb (reductionDb);
}

void TrackStrip::resized()
{
    // ---- 3D faceplate skin ---------------------------------------------------
    // Everything visual (panel, knob bodies, printed labels, fader track) is
    // baked into the Blender render; the children are transparent hit/overlay
    // controls positioned over the rendered controls.
    const auto skin = skin3d::activeSkin();
    const float knobBox = skin3d::knobOverlayBox (skin);

    auto placeKnob = [this, skin, knobBox] (Knob& knob, const skin3d::KnobCenter& canvasCenter,
                                            int channel, int slot)
    {
        if (skin == skin3d::Skin::analog01)
        {
            const auto sprite = skin3d::analog01KnobSpriteBounds (
                (skin3d::KnobSeries) slot, channel);

            if (! sprite.isEmpty())
            {
                knob.setVisible (true);
                knob.setBounds (sprite.translated (-getX(), -getY()));
                return;
            }

            if (skin3d::hasSvgMapping (skin))
            {
                // A control absent from the external SVG is not part of this
                // skin layout; do not draw the legacy embedded knob fallback.
                knob.setVisible (false);
                return;
            }

            // Fallback for the legacy embedded export (old Bounds mapping).
            const auto topLeft = skin3d::analog01ChannelKnobTopLeft (channel, slot);
            knob.setVisible (true);
            knob.setBounds (toRect (topLeft.x - (float) getX(), topLeft.y - (float) getY(),
                                    knobBox, knobBox));
            return;
        }

        knob.setVisible (true);
        knob.setBounds (toRect (canvasCenter.x - (float) getX() - knobBox * 0.5f,
                                canvasCenter.y - (float) getY() - knobBox * 0.5f,
                                knobBox, knobBox));
    };

    // Knob order matches the SVG hitbox mapping: INPUT, HPF, HIGH, MID,
    // LOW, COMP, REVERB, PAN.
    const std::pair<Knob*, int> knobSlots[] = {
        { &inputKnob, 0 }, { &hpKnob, 1 }, { &highKnob, 2 }, { &midKnob, 3 },
        { &lowKnob, 4 }, { &compKnob, 5 }, { &reverbKnob, 6 }, { &panKnob, 7 },
    };

    const int channel = juce::jlimit (0, 5, index);

    for (const auto& slot : knobSlots)
        placeKnob (*slot.first, skin3d::channelKnobCenter (skin, channel, slot.second),
                   channel, slot.second);

    // Fader / meter / arm-mute-solo area below the baked PAN label. The
    // exported cap bitmap is centred on the measured groove column of the
    // faceplate (fader hit area y=698.44..915.91). When areas_clique.svg
    // provides fader-path-chN, the cap centre follows the box's X centre and
    // its top/bottom Y limits.
    const auto capLayout = skin3d::faderCapLayout (skin);
    const float trackLocalX = skin3d::channelFaderCenterX (skin, index)
                              - (float) getX();
    const float faderTop = skin3d::channelFaderTopCanvasY - (float) getY();
    const float faderH = skin3d::channelFaderBottomCanvasY - skin3d::channelFaderTopCanvasY;
    skin3d::FaderTrackLayout svgTrack;

    if (skin3d::svgFaderTrack (skin, false, index, svgTrack))
    {
        const float capH = (float) juce::jmax (1, skin3d::faderCap().getHeight());
        const float topCanvas = std::floor (svgTrack.topY - capH * 0.5f);
        const float bottomCanvas = std::ceil (svgTrack.bottomY + capH * 0.5f);
        const float faderX = svgTrack.centerX - capLayout.bodyCenterFromLeft - (float) getX();

        fader.setBounds (toRect (faderX, topCanvas - (float) getY(),
                                 capLayout.width, bottomCanvas - topCanvas));
        fader.setSkinCenterTravel (svgTrack.topY - topCanvas,
                                   svgTrack.bottomY - topCanvas);
    }
    else
    {
        const float faderX = trackLocalX - capLayout.bodyCenterFromLeft;
        fader.clearSkinCenterTravel();
        fader.setBounds (toRect (faderX, faderTop, capLayout.width, faderH));
    }

    // Use the centred column inside the skin's LED slot (Light 18.34 px,
    // Analog_01 ~15.9 px), inset 4 px vertically.
    const float meterCenterX = skin3d::channelMeterCenterX (skin, index)
                               - (float) getX();
    const float meterTop = skin3d::meterSlotTopCanvasY + 4.0f - (float) getY();
    const float meterH = (skin3d::meterSlotBottomCanvasY - skin3d::meterSlotTopCanvasY) - 8.0f;
    const float meterW = skin3d::channelMeterSlotWidth (skin) - 4.0f;

    meter.setBounds (toRect (meterCenterX - meterW * 0.5f, meterTop, meterW, meterH));

    // External Rec/Mute/Solo sprites (Analog_01 export) use their exported
    // position/size; otherwise keep the compact vector buttons centred on
    // the baked recesses (top = REC/arm, middle = MUTE, bottom = SOLO).
    auto placeToggle = [this, skin, channel] (MiniToggleButton& button,
                                              skin3d::ChannelButton kind, int row)
    {
        const auto sprite = skin3d::channelButtonSpriteBounds (skin, kind, channel);

        if (! sprite.isEmpty())
        {
            button.setBounds (toRect (sprite.getX() - (float) getX(),
                                      sprite.getY() - (float) getY(),
                                      sprite.getWidth(), sprite.getHeight()));
            return;
        }

        const float btnSize = MiniToggleButton::preferredSize;
        const float btnX = skin3d::channelButtonCenterX (skin, index)
                           - (float) getX() - btnSize * 0.5f;
        button.setBounds (toRect (btnX, skin3d::channelButtonCenterY (skin, row)
                                         - (float) getY() - btnSize * 0.5f,
                                  btnSize, btnSize));
    };

    placeToggle (armButton, skin3d::ChannelButton::rec, 0);
    placeToggle (muteButton, skin3d::ChannelButton::mute, 1);
    placeToggle (soloButton, skin3d::ChannelButton::solo, 2);

    const auto eqBounds = skin3d::eqInButtonSpriteBounds (skin, channel);
    eqInButton.setVisible (! eqBounds.isEmpty());

    if (! eqBounds.isEmpty())
        eqInButton.setBounds (eqBounds.translated (-getX(), -getY()));

    // Compressor gain-reduction meter: Analog_01 uses the exported 30-frame
    // LED sequence in the left column; Light keeps the four small dots near
    // the fader top.
    if (skin3d::isDark())
    {
        const float compX = skin3d::channelCompMeterCanvasX[channel] - (float) getX();
        const float compY = skin3d::compMeterCanvasY - (float) getY();
        grLeds.setBounds (toRect (compX, compY, skin3d::compMeterWidth, skin3d::compMeterHeight));
    }
    else
    {
        grLeds.setBounds (toRect (trackLocalX - 20.0f, faderTop - 27.0f, 40.0f, 6.0f));
    }

    // Name / input source inside the rendered light track-name recess
    // (export_ui/areas_clique.svg track-name-1..6, matching the background).
    // The left gutter holds the channel number; the badge keeps 7 px from the
    // recess's right edge.
    const auto nameBox = skin3d::trackNameBounds (juce::jlimit (0, 5, index));
    const float winX = (float) nameBox.getX() - (float) getX();
    const float winY = (float) nameBox.getY() - (float) getY();
    const float winW = (float) nameBox.getWidth();
    const float winH = (float) nameBox.getHeight();
    constexpr float numberBadgeSize = 18.0f;
    constexpr float numberBadgeInset = 5.0f;
    const float labelX = winX + numberBadgeInset + numberBadgeSize + 5.0f;
    const float badgeW = InputBadge::preferredWidth();
    const float badgeH = 18.0f;
    const float badgeX = winX + winW - 7.0f - badgeW;

    nameLabel.setBounds (toRect (labelX, winY, juce::jmax (20.0f, badgeX - 4.0f - labelX), winH));
    inputBadge.setBounds (toRect (badgeX, winY + (winH - badgeH) * 0.5f, badgeW, badgeH));

    badgeArea = { winX + numberBadgeInset,
                  winY + (winH - numberBadgeSize) * 0.5f,
                  numberBadgeSize, numberBadgeSize };
    headLineY = 0.0f;
}

void TrackStrip::paint (juce::Graphics& g)
{
    // Channel number inside a rounded square filled with the same colour used
    // for this track's clip lanes in Solo mode.
    const auto nameBox = skin3d::trackNameBounds (juce::jlimit (0, 5, index));
    constexpr float numberBadgeSize = 18.0f;
    constexpr float numberBadgeInset = 5.0f;
    const float winX = (float) nameBox.getX() - (float) getX();
    const float winY = (float) nameBox.getY() - (float) getY();
    const float winH = (float) nameBox.getHeight();
    const auto clipColour = skin3d::clipColourForTrack (index);
    const juce::Rectangle<float> numberBox (winX + numberBadgeInset,
                                            winY + (winH - numberBadgeSize) * 0.5f,
                                            numberBadgeSize, numberBadgeSize);

    g.setColour (clipColour);
    g.fillRoundedRectangle (numberBox, 4.5f);

    const auto numberColour = clipColour.getPerceivedBrightness() > 0.34f
                                  ? juce::Colour (0xff15171b)
                                  : theme::light::cream;
    theme::drawText (g, juce::String (index + 1), numberBox,
                     juce::Justification::centred,
                     theme::font (theme::Weight::semibold, 10.8f, 0.0f),
                     numberColour);
}

} // namespace seis
