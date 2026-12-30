#include "DeckPanel.h"

#include <cmath>

#include <juce_audio_basics/juce_audio_basics.h>

#include "Skin3D.h"

namespace tr256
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

void ReelPanel::advance (double dtSeconds, TransportState state, double scrubDirection,
                         bool scrubHeld)
{
    const int loopFrames = skin3d::tapeLoopFrameCount();

    if (loopFrames <= 0)
        return;

    double target = 0.0;

    if (state == TransportState::recording)
        target = 200.0; // transport running: reels always roll forward
    else if (scrubHeld)
        target = scrubDirection != 0.0 ? 720.0 * scrubDirection : 0.0;
    else if (state == TransportState::playing)
        target = 200.0; // 1.8 s per turn

    const double dt = juce::jlimit (0.0, 0.1, dtSeconds);
    const double response = 1.0 - std::exp (-dt / 0.16);
    velocity += (target - velocity) * response;

    if (std::abs (target) < 0.001 && std::abs (velocity) < 0.4)
        velocity = 0.0;

    const int available = skin3d::availableTapeFrameCount();
    const double framesPerTurn = available >= 138 ? (double) available : 138.0;
    const double wrapped = std::fmod (framePosition
                                          + velocity * dt * framesPerTurn / 360.0
                                          + (double) loopFrames * 1000.0,
                                      (double) loopFrames);
    framePosition = wrapped < 0.0 ? wrapped + (double) loopFrames : wrapped;

    const int frameIndex = juce::jlimit (0, loopFrames - 1, (int) std::floor (framePosition));

    if (frameIndex != displayedFrame)
    {
        displayedFrame = frameIndex;
        repaint();
    }
}

void ReelPanel::paint (juce::Graphics& g)
{
    const auto image = skin3d::tapeFrame (displayedFrame + 1);

    if (image.isNull())
        return;

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageAt (image, 0, 0, false);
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
    // only the live needle pivoting at the VU-center-L/R mapping point, with
    // the radius reaching the printed scale arc.
    const bool hasPivot = pivotLocal.x >= 0.0f && pivotLocal.y >= 0.0f;
    const float pivotX = hasPivot ? pivotLocal.x : bounds.getCentreX();
    const float pivotY = hasPivot ? pivotLocal.y : bounds.getY() + bounds.getHeight() * 0.945f;
    const float length = skin3d::vuNeedleLength;
    const float angle = juce::degreesToRadians (-42.0f + juce::jlimit (0.0f, 1.0f, level) * 84.0f);

    const juce::Point<float> tip (pivotX + std::sin (angle) * length,
                                  pivotY - std::cos (angle) * length);

    juce::Path needle;
    needle.startNewSubPath (pivotX, pivotY);
    needle.lineTo (tip);

    // Plain white needle without outline/shadow (both skins).
    g.setColour (juce::Colours::white);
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
    const juce::Colour orange = skin3d::isDark() ? theme::dark::counterRed
                                                : theme::colours::orange;

    // DSEG7 Classic Bold 7-segment font sized to fit the baked black window and
    // centred using the glyph bounds; soft orange glow like an LCD panel.
    const juce::String referenceText ("88:88:88");
    const auto referenceFont = theme::displayFont (100.0f);
    const auto referenceBounds = juce::GlyphArrangement::getStringBounds (referenceFont, referenceText);
    const float referenceW = juce::jmax (1.0f, referenceBounds.getWidth());
    const float referenceH = juce::jmax (1.0f, referenceBounds.getHeight());
    const float fontHeight = 100.0f * juce::jmin ((bounds.getWidth() * 0.70f) / referenceW,
                                                 (bounds.getHeight() * 0.58f) / referenceH);

    // GlyphArrangement's layout box includes the font's side bearings and
    // ascent/descent, which sit a few pixels off-centre from the visible
    // segments. Measure that optical offset on the reference digits so the
    // lit counter and ghost stay aligned to the centre of the black window.
    const auto displayFont = theme::displayFont (fontHeight);
    juce::GlyphArrangement referenceArrangement;
    referenceArrangement.addLineOfText (displayFont, "00:00:00", 0.0f, 0.0f);
    const auto referenceLayout = referenceArrangement.getBoundingBox (0, -1, true);
    juce::Path referencePath;
    referenceArrangement.createPath (referencePath);
    const auto referenceInk = referencePath.getBounds();
    const float opticalDx = referenceLayout.getCentreX() - referenceInk.getCentreX();
    const float opticalDy = referenceLayout.getCentreY() - referenceInk.getCentreY();

    // Subtle dim "00:00:00" ghost segments behind the live reading, like the
    // unlit segments of a 7-segment display.
    {
        juce::GlyphArrangement ghostArrangement;
        ghostArrangement.addLineOfText (displayFont, "00:00:00", 0.0f, 0.0f);
        const auto ghostLayout = ghostArrangement.getBoundingBox (0, -1, true);
        ghostArrangement.moveRangeOfGlyphs (0, -1,
                                            bounds.getCentreX() - ghostLayout.getCentreX() + opticalDx,
                                            bounds.getCentreY() - ghostLayout.getCentreY() + opticalDy);
        g.setColour (orange.withMultipliedBrightness (0.40f).withAlpha (0.72f));
        ghostArrangement.draw (g);
    }

    juce::GlyphArrangement arrangement;
    arrangement.addLineOfText (displayFont, counterText, 0.0f, 0.0f);
    const auto layout = arrangement.getBoundingBox (0, -1, true);
    arrangement.moveRangeOfGlyphs (0, -1,
                                   bounds.getCentreX() - layout.getCentreX() + opticalDx,
                                   bounds.getCentreY() - layout.getCentreY() + opticalDy);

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

void DeckPanel::advance (double dtSeconds, TransportState state, double scrubDirection,
                         bool scrubHeld)
{
    if (state != currentState)
    {
        currentState = state;
        playButton.setActive (state == TransportState::playing || state == TransportState::recording);
        pauseButton.setActive (state == TransportState::paused);
        recButton.setActive (state == TransportState::recording);
    }

    reels.advance (dtSeconds, state, scrubDirection, scrubHeld);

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
    // (tape frames, VUs, display and transport keys), in local deck coordinates
    // (DeckPanel canvas origin = 1100, 55), from the new export mapping
    // (export_ui/ui_layout.svg and image_placements.txt).
    reels.setBounds ((int) std::lround (skin3d::tapeWindowCanvasX) - skin3d::deckCanvasX,
                     (int) std::lround (skin3d::tapeWindowCanvasY) - skin3d::deckCanvasY,
                     (int) std::lround (skin3d::tapeWindowWidth),
                     (int) std::lround (skin3d::tapeWindowHeight));

    // VU glass screens and pivots from ui_layout.svg (`UV-L`/`UV-R` limit
    // the needle clipping area; `VU-center-L/R` are the pivots). The Light
    // external SVG has the full original windows, while Analog_01 now limits
    // each box to the visible face so the needle stem below the screen is
    // clipped like the Bus Comp meter. Fall back to the Light export bounds.
    const auto skin = skin3d::activeSkin();
    skin3d::VuMeterLayout vuLayout;

    if (skin3d::svgVuMeters (skin, vuLayout))
    {
        auto placeVu = [this] (VuPanel& vu, const juce::Rectangle<float>& screen,
                               const juce::Point<float>& pivotCanvas)
        {
            const int left = (int) std::lround (screen.getX());
            const int top = (int) std::lround (screen.getY());
            const int right = (int) std::lround (screen.getRight());
            const int bottom = (int) std::lround (screen.getBottom());
            vu.setBounds (left - skin3d::deckCanvasX, top - skin3d::deckCanvasY,
                          juce::jmax (1, right - left), juce::jmax (1, bottom - top));
            vu.setPivot ({ pivotCanvas.x - (float) left,
                           pivotCanvas.y - (float) top });
        };

        placeVu (vuLeft, vuLayout.leftScreen, vuLayout.leftPivot);
        placeVu (vuRight, vuLayout.rightScreen, vuLayout.rightPivot);
    }
    else
    {
        // VU glass panels: canvas x=1144.81..1440.09 (left) and 1464.50..1759.78
        // (right), canvas y=472.83..676.32.
        vuLeft.setBounds (45, 418, 295, 203);
        vuRight.setBounds (365, 418, 295, 203);

        vuLeft.setPivot ({ skin3d::vuLeftCenter.x - (float) (skin3d::deckCanvasX + vuLeft.getX()),
                           skin3d::vuLeftCenter.y - (float) (skin3d::deckCanvasY + vuLeft.getY()) });
        vuRight.setPivot ({ skin3d::vuRightCenter.x - (float) (skin3d::deckCanvasX + vuRight.getX()),
                            skin3d::vuRightCenter.y - (float) (skin3d::deckCanvasY + vuRight.getY()) });
    }

    // Counter display: the baked black window in the Analog_01 faceplate spans
    // canvas x≈1142..1762, y≈703..852; this overlay keeps the previous 612x147
    // logical size but is centred on that visible window.
    counter.setBounds (46, 649, 612, 147);

    // Transport keys: exported state bitmaps aligned pixel-exactly with the
    // baked keys in the light faceplate (export_ui/image_placements.txt,
    // deck-local origin 1100,55). STOP's exported bitmap is 103 px wide even
    // though the mapping text lists 102 px; the bitmap width wins.
    TransportButton* buttons[6] = { &rewButton, &stopButton, &playButton,
                                    &pauseButton, &ffButton, &recButton };

    for (int i = 0; i < 6; ++i)
        buttons[i]->setBounds (skin3d::transportButtonCanvasX[i] - skin3d::deckCanvasX,
                               skin3d::transportButtonCanvasY - skin3d::deckCanvasY,
                               skin3d::transportButtonWidth[i],
                               skin3d::transportButtonHeight);
}

} // namespace tr256
