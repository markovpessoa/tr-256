#include "DeckPanel.h"

#include <cmath>

#include <juce_audio_basics/juce_audio_basics.h>

namespace seis
{

namespace
{
    // Counter panel geometry (shared by DeckPanel::resized and CounterPanel::paint).
    constexpr float counterHeight = 68.0f;     // taller box for the bigger digits
    constexpr float counterFontHeight = 64.0f; // bigger time counter

    juce::String formatCounter (double seconds)
    {
        auto total = (long long) std::floor (juce::jmax (0.0, seconds) * 100.0 + 1.0e-6);
        const int cs = (int) (total % 100);
        total /= 100;
        const int s = (int) (total % 60);
        const int m = (int) juce::jlimit ((long long) 0, (long long) 99, total / 60);

        return juce::String (m).paddedLeft ('0', 2) + ":"
               + juce::String (s).paddedLeft ('0', 2) + ":"
               + juce::String (cs).paddedLeft ('0', 2);
    }
}

// ---------------------------------------------------------------------------
// ReelPanel
// ---------------------------------------------------------------------------

void ReelPanel::advance (double dtSeconds, TransportState state, double scrubDirection)
{
    // Both reels now have the same diameter and spin together.
    double target = 0.0;

    if (state == TransportState::playing || state == TransportState::recording)
        target = 200.0; // 1.8 s per turn
    else if (scrubDirection != 0.0)
        target = 720.0 * scrubDirection;

    const double dt = juce::jlimit (0.0, 0.1, dtSeconds);
    const double response = 1.0 - std::exp (-dt / 0.16);
    bigVelocity += (target - bigVelocity) * response;
    smallVelocity = bigVelocity;

    if (std::abs (target) < 0.001 && std::abs (bigVelocity) < 0.4)
        bigVelocity = 0.0;

    bigAngle = std::fmod (bigAngle + bigVelocity * dt + 3600.0, 360.0);
    smallAngle = bigAngle;
    repaint();
}

void ReelPanel::drawReel (juce::Graphics& g, float cx, float cy, float size, double angleDeg) const
{
    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::scale (size / 100.0f)
                        .rotated (juce::degreesToRadians ((float) angleDeg))
                        .translated (cx, cy));

    // Outer rim.
    g.setColour (theme::colours::text);
    g.drawEllipse (-46.0f, -46.0f, 92.0f, 92.0f, 2.5f);

    // Hub (coral ring).
    g.setColour (theme::colours::coral);
    g.drawEllipse (-12.0f, -12.0f, 24.0f, 24.0f, 2.5f);

    // Three spokes.
    juce::Path spokes;
    spokes.startNewSubPath (0.0f, -12.0f);
    spokes.lineTo (0.0f, -30.0f);
    spokes.startNewSubPath (10.4f, 6.0f);
    spokes.lineTo (26.0f, 15.0f);
    spokes.startNewSubPath (-10.4f, 6.0f);
    spokes.lineTo (-26.0f, 15.0f);

    g.setColour (theme::colours::text);
    g.strokePath (spokes, juce::PathStrokeType (6.0f,
                                                juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
}

void ReelPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, 12.0f, 1.5f);

    // Two large reels of the same size (280 px each, 36 px gap), centred in the
    // wide tape panel.
    constexpr float reelSize = 280.0f;
    constexpr float reelGap = 36.0f;
    const float total = reelSize * 2.0f + reelGap;
    const float startX = bounds.getCentreX() - total * 0.5f;
    const float cy = bounds.getCentreY();

    drawReel (g, startX + reelSize * 0.5f, cy, reelSize, bigAngle);
    drawReel (g, startX + reelSize + reelGap + reelSize * 0.5f, cy, reelSize, smallAngle);
}

// ---------------------------------------------------------------------------
// VuPanel
// ---------------------------------------------------------------------------

VuPanel::VuPanel (const juce::String& captionText)
    : caption (captionText.toUpperCase())
{
    setInterceptsMouseClicks (false, false);
}

void VuPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, 12.0f, 1.5f);

    // SVG viewBox 100 x 66 mapped into the padded content box. The scale is
    // limited by both width and height (the deck is wider now), and the meter
    // stays horizontally centred inside its panel.
    const float sx = 1.5f + 8.0f;
    const float sy = 1.5f + 10.0f;
    const float sw = bounds.getWidth() - 3.0f - 16.0f;
    const float availableH = bounds.getHeight() - (1.5f + 10.0f + 24.0f + 1.5f);

    if (sw <= 10.0f || availableH <= 10.0f)
        return;

    const float scale = juce::jmin (sw / 100.0f, availableH / 66.0f);
    const float centredX = sx + (sw - 100.0f * scale) * 0.5f;

    {
        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::scale (scale).translated (centredX, sy));

        const float deg = juce::MathConstants<float>::pi / 180.0f;

        // Main arc: radius 52 around (50, 72), from -40 to +40 deg.
        juce::Path mainArc;
        mainArc.addCentredArc (50.0f, 72.0f, 52.0f, 52.0f, 0.0f, -40.0f * deg, 40.0f * deg, true);
        g.setColour (theme::colours::text);
        g.strokePath (mainArc, juce::PathStrokeType (1.2f));

        // Red zone: +20 to +40 deg.
        juce::Path redArc;
        redArc.addCentredArc (50.0f, 72.0f, 52.0f, 52.0f, 0.0f, 20.0f * deg, 40.0f * deg, true);
        g.setColour (theme::colours::coral);
        g.strokePath (redArc, juce::PathStrokeType (2.4f));

        // Dashed tick arc at radius 46.
        juce::Path tickArc;
        tickArc.addCentredArc (50.0f, 72.0f, 46.0f, 46.0f, 0.0f, -40.0f * deg, 40.0f * deg, true);
        const float dashes[] = { 0.6f, 5.8f };
        juce::Path dashed;
        juce::PathStrokeType (4.0f).createDashedStroke (dashed, tickArc, dashes, 2);
        g.setColour (theme::colours::vuTicks);
        g.fillPath (dashed);

        // Needle: -40 deg at rest (left), +40 deg at 0 dBFS.
        const float angle = (-40.0f + level * 80.0f) * deg;
        juce::Graphics::ScopedSaveState needleState (g);
        g.addTransform (juce::AffineTransform::rotation (angle, 50.0f, 72.0f));

        juce::Path needle;
        needle.startNewSubPath (50.0f, 72.0f);
        needle.lineTo (50.0f, 28.0f);
        g.setColour (theme::colours::coral);
        g.strokePath (needle, juce::PathStrokeType (1.6f,
                                                    juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));
    }

    theme::drawText (g, caption, { 12.0f, bounds.getBottom() - 8.0f - 13.0f, bounds.getWidth() - 24.0f, 13.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 10.5f, 0.08f),
                     theme::colours::mute);
}

// ---------------------------------------------------------------------------
// CounterPanel
// ---------------------------------------------------------------------------

void CounterPanel::setCounterText (const juce::String& text)
{
    if (counterText != text)
    {
        counterText = text;
        repaint();
    }
}

void CounterPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, 12.0f, 1.5f);

    const float contentX = 1.5f + 14.0f;
    const float contentW = bounds.getWidth() - 3.0f - 28.0f;
    const float contentY = (bounds.getHeight() - counterHeight) * 0.5f;

    // Counter: bigger digits (64 px) in a 68 px box, vertically centred in the
    // panel (no caption: the strip below the console has its own waveform).
    theme::drawText (g, counterText, { contentX, contentY, contentW, counterHeight },
                     juce::Justification::centred,
                     theme::font (theme::Weight::medium, counterFontHeight, 0.06f),
                     theme::colours::green);
}

// ---------------------------------------------------------------------------
// MarkerButton
// ---------------------------------------------------------------------------

MarkerButton::MarkerButton (const juce::String& text, juce::Colour accentColour)
    : label (text.toUpperCase()), accent (accentColour)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void MarkerButton::setActive (bool on)
{
    if (active != on)
    {
        active = on;
        repaint();
    }
}

void MarkerButton::setMarkerEnabled (bool shouldEnable)
{
    if (enabled != shouldEnable)
    {
        enabled = shouldEnable;
        pressed = false;
        repaint();
    }
}

void MarkerButton::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.75f);
    const float alpha = enabled ? 1.0f : 0.38f;

    juce::Colour border = active ? accent : theme::colours::stroke;
    juce::Colour textColour = active ? accent : theme::colours::mute;

    if (enabled && hover)
    {
        border = active ? accent : theme::colours::mute;
        textColour = active ? accent : theme::colours::text;
    }

    if (active)
    {
        g.setColour (accent.withAlpha (0.14f));
        g.fillRoundedRectangle (area, 8.0f);
    }
    else if (pressed && enabled)
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (area, 8.0f);
    }

    g.setColour (border.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (area, 8.0f, 1.2f);

    theme::drawText (g, label, { 0.0f, 0.0f, (float) getWidth(), (float) getHeight() },
                     juce::Justification::centred,
                     theme::font (theme::Weight::medium, 10.5f, 0.07f),
                     textColour.withMultipliedAlpha (alpha));
}

void MarkerButton::mouseDown (const juce::MouseEvent&)
{
    if (! enabled)
        return;

    pressed = true;
    repaint();
}

void MarkerButton::mouseUp (const juce::MouseEvent& e)
{
    if (! enabled)
        return;

    const bool wasPressed = pressed;
    pressed = false;
    repaint();

    if (wasPressed && getLocalBounds().toFloat().contains (e.position) && onClick != nullptr)
        onClick();
}

// ---------------------------------------------------------------------------
// TransportButton
// ---------------------------------------------------------------------------

TransportButton::TransportButton (TransportAction transportAction)
    : action (transportAction)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void TransportButton::setActive (bool on)
{
    if (active != on)
    {
        active = on;
        repaint();
    }
}

void TransportButton::setHeld (bool on)
{
    if (held != on)
    {
        held = on;
        repaint();
    }
}

void TransportButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.75f);
    const bool isRec = action == TransportAction::rec;
    const bool isPlay = action == TransportAction::play;
    const bool hover = isMouseOver (true);

    juce::Colour fill = juce::Colours::transparentBlack;
    juce::Colour border = theme::colours::stroke;

    if (isPlay && active)
    {
        fill = theme::colours::green.withAlpha (0.12f);
        border = theme::colours::green;
    }
    else if (isRec && active)
    {
        fill = theme::colours::coral.withAlpha (0.16f);
        border = theme::colours::coral;
    }
    else if (hover || down || held)
    {
        border = theme::colours::mute;
    }

    if (! fill.isTransparent())
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, 10.0f);
    }

    g.setColour (border);
    g.drawRoundedRectangle (r, 10.0f, 1.5f);

    // Icon: 24 x 24 viewBox rendered at 20 x 20, stroke 1.6, round joins.
    const float cx = r.getCentreX();
    const float cy = r.getCentreY();
    const juce::Colour stroke = isRec ? theme::colours::coral : theme::colours::text;

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::scale (20.0f / 24.0f).translated (cx - 10.0f, cy - 10.0f));

    if (action == TransportAction::stop)
    {
        g.setColour (stroke);
        g.drawRoundedRectangle (6.0f, 6.0f, 12.0f, 12.0f, 1.0f, 1.6f);
        return;
    }

    if (isRec)
    {
        g.setColour (stroke);
        if (active)
        {
            g.fillEllipse (6.0f, 6.0f, 12.0f, 12.0f);
        }
        else
        {
            g.drawEllipse (6.0f, 6.0f, 12.0f, 12.0f, 1.6f);
        }

        return;
    }

    juce::Path icon;

    auto triangle = [&icon] (float x1, float y1, float x2, float y2, float x3, float y3)
    {
        icon.startNewSubPath (x1, y1);
        icon.lineTo (x2, y2);
        icon.lineTo (x3, y3);
        icon.closeSubPath();
    };

    switch (action)
    {
        case TransportAction::rew:
            triangle (11.0f, 7.0f, 11.0f, 17.0f, 3.0f, 12.0f);
            triangle (21.0f, 7.0f, 21.0f, 17.0f, 13.0f, 12.0f);
            break;

        case TransportAction::ff:
            triangle (13.0f, 7.0f, 13.0f, 17.0f, 21.0f, 12.0f);
            triangle (3.0f, 7.0f, 3.0f, 17.0f, 11.0f, 12.0f);
            break;

        case TransportAction::play:
            triangle (8.0f, 5.0f, 8.0f, 19.0f, 19.0f, 12.0f);
            break;

        default:
            break;
    }

    g.setColour (stroke);
    g.strokePath (icon, juce::PathStrokeType (1.6f,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
}

void TransportButton::mouseDown (const juce::MouseEvent&)
{
    down = true;
    repaint();

    if (onPress != nullptr)
        onPress();
}

void TransportButton::mouseUp (const juce::MouseEvent&)
{
    if (! down)
        return;

    down = false;
    repaint();

    if (onRelease != nullptr)
        onRelease();
}

// ---------------------------------------------------------------------------
// DeckPanel
// ---------------------------------------------------------------------------

DeckPanel::DeckPanel (Parameters& parameters)
    : params (parameters),
      vuLeft ("Left"),
      vuRight ("Right"),
      rewButton (TransportAction::rew),
      stopButton (TransportAction::stop),
      playButton (TransportAction::play),
      ffButton (TransportAction::ff),
      recButton (TransportAction::rec),
      markInButton ("IN", theme::colours::coral),
      markOutButton ("OUT", theme::colours::coral),
      punchButton ("PUNCH", theme::colours::orange)
{
    addAndMakeVisible (reels);
    addAndMakeVisible (vuLeft);
    addAndMakeVisible (vuRight);
    addAndMakeVisible (counter);

    for (auto* button : { &rewButton, &stopButton, &playButton, &ffButton, &recButton })
        addAndMakeVisible (*button);

    for (auto* button : { &markInButton, &markOutButton, &punchButton })
        addAndMakeVisible (*button);

    markInButton.setTooltip ("Set IN (trim start) at the playhead");
    markOutButton.setTooltip ("Set OUT (trim end) at the playhead");
    punchButton.setTooltip ("Arm punch-in at the playhead: REC pre-rolls, then records from the punch point");

    markInButton.onClick = [this] { if (onMarkIn != nullptr) onMarkIn(); };
    markOutButton.onClick = [this] { if (onMarkOut != nullptr) onMarkOut(); };
    punchButton.onClick = [this] { if (onPunchToggle != nullptr) onPunchToggle(); };

    auto wire = [this] (TransportButton& button, TransportAction action)
    {
        button.onPress = [this, action] { if (onPress != nullptr) onPress (action); };
        button.onRelease = [this, action] { if (onRelease != nullptr) onRelease (action); };
    };

    wire (rewButton, TransportAction::rew);
    wire (stopButton, TransportAction::stop);
    wire (playButton, TransportAction::play);
    wire (ffButton, TransportAction::ff);
    wire (recButton, TransportAction::rec);
}

void DeckPanel::setMarkerButtonsEnabled (bool shouldEnable)
{
    markInButton.setMarkerEnabled (shouldEnable);
    markOutButton.setMarkerEnabled (shouldEnable);
    punchButton.setMarkerEnabled (shouldEnable);
}

void DeckPanel::setCounterSeconds (double seconds)
{
    counter.setCounterText (formatCounter (seconds));
}

void DeckPanel::setHeld (TransportAction action, bool held)
{
    switch (action)
    {
        case TransportAction::rew:  rewButton.setHeld (held); break;
        case TransportAction::ff:   ffButton.setHeld (held); break;
        case TransportAction::stop: stopButton.setHeld (held); break;
        case TransportAction::play: playButton.setHeld (held); break;
        case TransportAction::rec:  recButton.setHeld (held); break;
    }
}

void DeckPanel::flashStatus (const juce::String& text, juce::Colour colour)
{
    if (onStatusFlash != nullptr)
        onStatusFlash (text, colour);
}

void DeckPanel::advance (double dtSeconds, TransportState state, double scrubDirection)
{
    if (state != currentState)
    {
        currentState = state;
        playButton.setActive (state == TransportState::playing || state == TransportState::recording);
        recButton.setActive (state == TransportState::recording);
    }

    reels.advance (dtSeconds, state, scrubDirection);

    auto targetFromPeak = [] (float peak) -> float
    {
        if (peak <= 1.0e-5f)
            return 0.0f;

        const float db = juce::Decibels::gainToDecibels (peak, -80.0f);
        return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
    };

    const double dt = juce::jlimit (0.0, 0.1, dtSeconds);

    auto follow = [dt] (float current, float target) -> float
    {
        if (target > current)
            return current + (target - current) * (float) (1.0 - std::exp (-dt / 0.055));

        return current + (target - current) * (float) (1.0 - std::exp (-dt / 0.30));
    };

    vuLevelLeft = follow (vuLevelLeft, targetFromPeak (vuPeakLeft));
    vuLevelRight = follow (vuLevelRight, targetFromPeak (vuPeakRight));
    vuLeft.setLevel (vuLevelLeft);
    vuRight.setLevel (vuLevelRight);
}

void DeckPanel::resized()
{
    const float W = (float) getWidth();
    const float H = (float) getHeight();

    // The deck holds four blocks (tape, VUs, counter, transport): the reverb
    // return lives above the master strip and the waveform moved out to its
    // own full-width container below the console. Gaps stay at 12 px; the
    // tape panel and VUs got a bit shorter, giving the counter panel (no
    // caption now) more height.
    const float reelsH = 384.0f;
    const float vuH = 220.0f;
    const float counterH = 156.0f;
    const float transH = 74.0f;

    // 384 + 220 + 156 + 74 + 3 * 12 = 870 px (exact fit at H = 870).
    const float gap = juce::jmax (8.0f, (H - reelsH - vuH - counterH - transH) / 3.0f);
    float y = 0.0f;

    reels.setBounds (0, 0, (int) W, (int) std::lround (reelsH));
    y += reelsH + gap;

    const int vuW = (int) std::floor ((W - 10.0f) * 0.5f);
    vuLeft.setBounds (0, (int) std::lround (y), vuW, (int) std::lround (vuH));
    vuRight.setBounds (vuW + 10, (int) std::lround (y), (int) W - vuW - 10, (int) std::lround (vuH));
    y += vuH + gap;

    counter.setBounds (0, (int) std::lround (y), (int) W, (int) std::lround (counterH));
    y += counterH + gap;

    // Transport keys + the marker actions (IN / OUT / PUNCH) on the right.
    const float keyGap = 6.0f;
    const float markerGap = 6.0f;
    const float separator = 12.0f;
    const float inW = 46.0f;
    const float outW = 46.0f;
    const float punchW = 68.0f;
    const float markersW = inW + markerGap + outW + markerGap + punchW;
    const float transportW = W - markersW - separator;
    const float buttonW = (transportW - 4.0f * keyGap) / 5.0f;
    TransportButton* buttons[5] = { &rewButton, &stopButton, &playButton, &ffButton, &recButton };

    for (int i = 0; i < 5; ++i)
        buttons[i]->setBounds ((int) std::lround ((float) i * (buttonW + keyGap)),
                               (int) std::lround (y),
                               (int) std::lround (buttonW),
                               (int) std::lround (transH));

    float mx = W - markersW;
    markInButton.setBounds ((int) std::lround (mx), (int) std::lround (y),
                            (int) std::lround (inW), (int) std::lround (transH));
    mx += inW + markerGap;
    markOutButton.setBounds ((int) std::lround (mx), (int) std::lround (y),
                             (int) std::lround (outW), (int) std::lround (transH));
    mx += outW + markerGap;
    punchButton.setBounds ((int) std::lround (mx), (int) std::lround (y),
                           (int) std::lround (punchW), (int) std::lround (transH));
}

} // namespace seis
