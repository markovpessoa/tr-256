#include "TrackStrip.h"

#include <cmath>

namespace seis
{

namespace
{
    // Knobs staggered in two interleaved columns (zig-zag like an analogue
    // console), now 64 px thanks to the shorter English captions; the faders
    // keep their 240 px.
    constexpr float knobDiameter = 64.0f;

    juce::Rectangle<int> toRect (float x, float y, float w, float h)
    {
        return juce::Rectangle<int> ((int) std::lround (x), (int) std::lround (y),
                                     (int) std::lround (w), (int) std::lround (h));
    }
}

TrackStrip::TrackStrip (int trackIndex, Parameters& parameters)
    : index (trackIndex),
      params (parameters),
      inputKnob (utf8 ("Input"), theme::colours::blue, 0.5f, false, true, knobDiameter),
      hpKnob ("HPF", theme::colours::blue, 0.0f, false, true, knobDiameter),
      highKnob ("High", theme::colours::coral, 0.5f, false, true, knobDiameter),
      midKnob ("Mid", theme::colours::coral, 0.5f, false, true, knobDiameter),
      lowKnob ("Low", theme::colours::coral, 0.5f, false, true, knobDiameter),
      compKnob ("Amount", theme::colours::green, 0.3f, false, true, knobDiameter),
      reverbKnob ("Reverb", theme::colours::orange, 0.2f, false, true, knobDiameter),
      panKnob ("Pan", theme::colours::blue, 0.5f, false, true, knobDiameter),
      armButton (MiniButtonIcon::recordDot, theme::colours::coral),
      muteButton (MiniButtonIcon::letterM, theme::colours::blue),
      soloButton (MiniButtonIcon::letterS, theme::colours::orange),
      meter (false, 16),
      fader (theme::colours::green, 0.7f)
{
    setOpaque (false);

    armButton.setTooltip (utf8 ("Gravar (arma a pista)"));
    muteButton.setTooltip (utf8 ("Mudo"));
    soloButton.setTooltip (utf8 ("Solo"));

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
    const float H = (float) getHeight();
    const float cx = W * 0.5f;
    const float contentLeft = 12.0f;
    const float contentRight = W - 12.0f;
    const float faderH = 240.0f;
    const float faderTop = H - 12.0f - faderH;

    // ---- Head --------------------------------------------------------------
    badgeArea = { contentLeft, 10.0f, 24.0f, 24.0f };
    const float badgeW = InputBadge::preferredWidth();
    inputBadge.setBounds (toRect (contentRight - badgeW, 10.0f + 3.0f, badgeW, 18.0f));

    const float labelX = contentLeft + 24.0f + 6.0f;
    nameLabel.setBounds (toRect (labelX, 10.0f, contentRight - badgeW - 4.0f - labelX, 24.0f));
    headLineY = 10.0f + 35.0f - 1.0f - 0.5f;

    // ---- Upper section: eight knobs in a zig-zag (two interleaved columns) --
    // Input, High, Low and Reverb sit in the left column; HPF, Mid, Amount
    // (+ GR LEDs) and Pan in the right column. Each knob is 64 px and the
    // alternating pitch is 66 px, so the opposite-column knobs overlap in
    // height but clear each other horizontally; the stack is centred between
    // the head and the fader, saving vertical space compared with a single
    // column of the same knob size.
    const float upperTop = 10.0f + 35.0f;
    const float knobRowH = inputKnob.getPreferredHeight(); // 64 + 2 + 13 = 79
    const float knobD = inputKnob.getDiameter();            // 64
    const float colOffset = 30.0f;
    const float leftX = cx - colOffset;
    const float rightX = cx + colOffset;
    const float pitch = 66.0f;
    const float ledsH = 6.0f;
    const float stackH = 7.0f * pitch + knobRowH + 4.0f + ledsH;
    const float firstTop = upperTop + juce::jmax (4.0f, (faderTop - upperTop - stackH) * 0.5f);

    auto placeAt = [this] (Knob& knob, float centreX, float top)
    {
        knob.setBounds (toRect (centreX - knob.getPreferredWidth() * 0.5f, top,
                                knob.getPreferredWidth(), knob.getPreferredHeight()));
    };

    Knob* zigZag[8] = { &inputKnob, &hpKnob, &highKnob, &midKnob,
                        &lowKnob, &compKnob, &reverbKnob, &panKnob };

    float quantTop = firstTop;

    for (int i = 0; i < 8; ++i)
    {
        const float colX = (i % 2 == 0) ? leftX : rightX;
        const float top = firstTop + (float) i * pitch;

        placeAt (*zigZag[i], colX, top);

        if (zigZag[i] == &compKnob)
            quantTop = top;
    }

    // GR LEDs stay tucked right under the compressor knob, right column.
    grLeds.setBounds (toRect (rightX - 20.0f, quantTop + knobD + 2.0f + 13.0f + 3.0f, 40.0f, ledsH));

    // ---- Fader area: [meter] [fader] [● / M / S column] --------------------
    const float btnSize = MiniToggleButton::preferredSize;
    const float btnGap = 6.0f;
    const float totalW = 8.0f + 10.0f + Fader::preferredWidth + 10.0f + btnSize;
    const float x0 = cx - totalW * 0.5f;
    const float faderX = x0 + 8.0f + 10.0f;
    const float buttonsX = faderX + Fader::preferredWidth + 10.0f;

    meter.setBounds (toRect (x0, faderTop, 8.0f, faderH));
    fader.setBounds (toRect (faderX, faderTop, Fader::preferredWidth, faderH));

    // The button column starts at the very top of the fader.
    armButton.setBounds (toRect (buttonsX, faderTop, btnSize, btnSize));
    muteButton.setBounds (toRect (buttonsX, faderTop + btnSize + btnGap, btnSize, btnSize));
    soloButton.setBounds (toRect (buttonsX, faderTop + 2.0f * (btnSize + btnGap), btnSize, btnSize));
}

void TrackStrip::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), 12.0f, 1.5f);

    // Head separator line.
    g.setColour (theme::colours::stroke2);
    g.fillRect (12.0f, headLineY, (float) getWidth() - 24.0f, 1.0f);

    // Number badge (coral outline).
    g.setColour (theme::colours::coral);
    g.drawRoundedRectangle (badgeArea.reduced (0.75f), 7.0f, 1.5f);
    theme::drawText (g, juce::String (index + 1), badgeArea, juce::Justification::centred,
                     theme::font (theme::Weight::medium, 12.0f, 0.0f), theme::colours::coral);
}

} // namespace seis
