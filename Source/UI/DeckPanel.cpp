#include "DeckPanel.h"

#include <cmath>

#include <juce_audio_basics/juce_audio_basics.h>

#include "Skin3D.h"

namespace seis
{

namespace
{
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

void ReelPanel::paint (juce::Graphics& g)
{
    const auto& image = skin3d::faceplate();

    if (image.isNull())
        return;

    constexpr float radius = 129.5f;
    const float originX = skin3d::tapeWindowCanvasX;
    const float originY = skin3d::tapeWindowCanvasY;

    auto drawReelCrop = [&] (float canvasCx, float canvasCy, double angleDeg)
    {
        const float cx = canvasCx - originX;
        const float cy = canvasCy - originY;

        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
        g.reduceClipRegion (clip);
        g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians ((float) angleDeg), cx, cy));

        // The faceplate image lives at canvas (0, 40); in ReelPanel local
        // coordinates its top-left is (-originX, 40 - originY).
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageAt (image, -(int) originX, 40 - (int) originY, false);
    };

    drawReelCrop (skin3d::reelLeftCanvasX, skin3d::reelLeftCanvasY, bigAngle);
    drawReelCrop (skin3d::reelRightCanvasX, skin3d::reelRightCanvasY, smallAngle);
}

// ---------------------------------------------------------------------------
// VuPanel
// ---------------------------------------------------------------------------

VuPanel::VuPanel (const juce::String& captionText)
    : level (0.0f)
{
    juce::ignoreUnused (captionText);
    setInterceptsMouseClicks (false, false);
}

void VuPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    if (bounds.getWidth() < 10.0f || bounds.getHeight() < 10.0f)
        return;

    // The printed scale and "VU" text are baked into the 3D faceplate; draw
    // only the live needle pivoting near the bottom centre of each VU glass.
    const float pivotX = bounds.getCentreX();
    const float pivotY = bounds.getY() + bounds.getHeight() * 0.945f;
    const float length = bounds.getHeight() * 0.77f;
    const float angle = juce::degreesToRadians (-42.0f + juce::jlimit (0.0f, 1.0f, level) * 84.0f);

    const juce::Point<float> tip (pivotX + std::sin (angle) * length,
                                  pivotY - std::cos (angle) * length);

    juce::Path needle;
    needle.startNewSubPath (pivotX, pivotY);
    needle.lineTo (tip);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.strokePath (needle, juce::PathStrokeType (4.2f,
                                                juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
    g.setColour (theme::colours::coral);
    g.strokePath (needle, juce::PathStrokeType (1.9f,
                                                juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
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
    const juce::Colour orange = theme::colours::orange;

    // Digital Display 7-segment font sized to fit the baked black window and
    // centred using the glyph bounds; soft orange glow like an LCD panel.
    const juce::String referenceText ("88:88:88");
    const auto referenceFont = theme::displayFont (100.0f);
    const auto referenceBounds = juce::GlyphArrangement::getStringBounds (referenceFont, referenceText);
    const float referenceW = juce::jmax (1.0f, referenceBounds.getWidth());
    const float referenceH = juce::jmax (1.0f, referenceBounds.getHeight());
    const float fontHeight = 100.0f * juce::jmin ((bounds.getWidth() * 0.84f) / referenceW,
                                                 (bounds.getHeight() * 0.70f) / referenceH);

    juce::GlyphArrangement arrangement;
    arrangement.addLineOfText (theme::displayFont (fontHeight), counterText, 0.0f, 0.0f);
    const auto layout = arrangement.getBoundingBox (0, -1, true);
    arrangement.moveRangeOfGlyphs (0, -1,
                                   bounds.getCentreX() - layout.getCentreX(),
                                   bounds.getCentreY() - layout.getCentreY());

    juce::Path textPath;
    arrangement.createPath (textPath);

    juce::DropShadow outerGlow (orange.withAlpha (0.20f), 6, { 0, 0 });
    outerGlow.drawForPath (g, textPath);
    juce::DropShadow innerGlow (orange.withAlpha (0.32f), 2, { 0, 0 });
    innerGlow.drawForPath (g, textPath);

    g.setColour (orange);
    arrangement.draw (g);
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
    // Use the exported button state bitmaps (inactive / pressed / active)
    // directly, placed pixel-aligned over the baked keys.
    skin3d::ButtonIcon icon = skin3d::ButtonIcon::stop;

    switch (action)
    {
        case TransportAction::rew:   icon = skin3d::ButtonIcon::rew; break;
        case TransportAction::stop:  icon = skin3d::ButtonIcon::stop; break;
        case TransportAction::play:  icon = skin3d::ButtonIcon::play; break;
        case TransportAction::pause: icon = skin3d::ButtonIcon::pause; break;
        case TransportAction::ff:    icon = skin3d::ButtonIcon::ffw; break;
        case TransportAction::rec:   icon = skin3d::ButtonIcon::rec; break;
    }

    const auto& image = skin3d::buttonImage (icon, down || held, active);

    if (image.isNull())
        return;

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageAt (image, 0, 0, false);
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
      vuLeft (""),
      vuRight (""),
      rewButton (TransportAction::rew),
      stopButton (TransportAction::stop),
      playButton (TransportAction::play),
      pauseButton (TransportAction::pause),
      ffButton (TransportAction::ff),
      recButton (TransportAction::rec)
{
    juce::ignoreUnused (this->params);

    addAndMakeVisible (reels);
    addAndMakeVisible (vuLeft);
    addAndMakeVisible (vuRight);
    addAndMakeVisible (counter);

    for (auto* button : { &rewButton, &stopButton, &playButton, &pauseButton, &ffButton, &recButton })
        addAndMakeVisible (*button);

    auto wire = [this] (TransportButton& button, TransportAction action)
    {
        button.onPress = [this, action] { if (onPress != nullptr) onPress (action); };
        button.onRelease = [this, action] { if (onRelease != nullptr) onRelease (action); };
    };

    wire (rewButton, TransportAction::rew);
    wire (stopButton, TransportAction::stop);
    wire (playButton, TransportAction::play);
    wire (pauseButton, TransportAction::pause);
    wire (ffButton, TransportAction::ff);
    wire (recButton, TransportAction::rec);
}

void DeckPanel::setCounterSeconds (double seconds)
{
    counter.setCounterText (formatCounter (seconds));
}

void DeckPanel::setHeld (TransportAction action, bool held)
{
    switch (action)
    {
        case TransportAction::rew:   rewButton.setHeld (held); break;
        case TransportAction::stop:  stopButton.setHeld (held); break;
        case TransportAction::play:  playButton.setHeld (held); break;
        case TransportAction::pause: pauseButton.setHeld (held); break;
        case TransportAction::ff:    ffButton.setHeld (held); break;
        case TransportAction::rec:   recButton.setHeld (held); break;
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
        pauseButton.setActive (state == TransportState::paused);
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
    // 3D faceplate skin: children are positioned over the baked glass windows
    // (tape, VUs, display and transport keys), in local deck coordinates
    // (DeckPanel canvas origin = 1097, 96), updated from the new mapping
    // (export_ui/areas_clique.svg and coordenadas_imagens.txt).
    reels.setBounds ((int) std::lround (skin3d::tapeWindowCanvasX) - skin3d::deckCanvasX,
                     (int) std::lround (skin3d::tapeWindowCanvasY) - skin3d::deckCanvasY,
                     (int) std::lround (skin3d::tapeWindowWidth),
                     (int) std::lround (skin3d::tapeWindowHeight));

    // VU glass panels: canvas x=1110.85..1398.02 (left) and 1421.75..1708.92
    // (right), canvas y=504.68..702.57.
    vuLeft.setBounds (14, 409, 287, 198);
    vuRight.setBounds (325, 409, 287, 198);

    // Counter display: canvas x=1113.45..1708.14, y=732.84..875.48.
    counter.setBounds (16, 637, 595, 143);

    // Transport keys: exported state bitmaps aligned pixel-exactly with the
    // baked keys in the updated faceplate (measured offsets; PLAY/REC bitmaps
    // are 100 px wide because their left column is one pixel wider).
    TransportButton* buttons[6] = { &rewButton, &stopButton, &playButton,
                                    &pauseButton, &ffButton, &recButton };
    constexpr int buttonLeft[6] = { 10, 112, 215, 321, 425, 527 };
    constexpr int buttonWidth[6] = { 99, 99, 100, 99, 99, 100 };

    for (int i = 0; i < 6; ++i)
        buttons[i]->setBounds (buttonLeft[i], 792, buttonWidth[i], 70);
}

} // namespace seis
