#include "Widgets.h"

#include <cmath>
#include <utility>

#include "Skin3D.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include "../Audio/MixSettings.h"

namespace tr256
{

float meterNormFromPeak (float linearPeak) noexcept
{
    if (linearPeak <= 0.0f)
        return 0.0f;

    const float db = juce::Decibels::gainToDecibels (linearPeak, -100.0f);
    return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 51.0f);
}

namespace valueFormat
{
    juce::String signedDb (float db)
    {
        if (! std::isfinite (db) || db <= -99.0f)
            return "-inf dB";

        auto text = juce::String (db, 1);

        if (db > 0.05f)
            text = "+" + text;

        return text + " dB";
    }

    juce::String gainDb (float linearGain)
    {
        if (linearGain <= 1.0e-6f)
            return "-inf dB";

        return signedDb (juce::Decibels::gainToDecibels (linearGain));
    }

    juce::String hz (float frequencyHz)
    {
        frequencyHz = juce::jmax (0.0f, frequencyHz);

        if (frequencyHz < 10.0f)
            return juce::String (frequencyHz, 2) + " Hz";

        if (frequencyHz < 1000.0f)
            return juce::String (juce::roundToInt (frequencyHz)) + " Hz";

        return juce::String (frequencyHz / 1000.0f, 1) + " kHz";
    }

    juce::String ms (float milliseconds, int decimals)
    {
        return juce::String (juce::jmax (0.0f, milliseconds), decimals) + " ms";
    }

    juce::String percent (float normalisedValue)
    {
        return juce::String (juce::roundToInt (juce::jlimit (0.0f, 1.0f, normalisedValue) * 100.0f))
               + "%";
    }

    juce::String pan (float normalisedValue)
    {
        const float position = (juce::jlimit (0.0f, 1.0f, normalisedValue) - 0.5f) * 200.0f;

        if (std::abs (position) < 0.5f)
            return "C";

        return juce::String (position < 0.0f ? "L " : "R ")
               + juce::String (juce::roundToInt (std::abs (position))) + "%";
    }
}

namespace
{
    std::function<void (const juce::String&, juce::Point<int>)> knobTipShow;
    std::function<void()> knobTipHide;
    juce::uint64 knobTipSerial = 0;
    juce::uint64 activeKnobTipToken = 0;
}

// ---------------------------------------------------------------------------
// Knob
// ---------------------------------------------------------------------------

Knob::Knob (const juce::String& captionText, juce::Colour accentColour,
            float initialValue, bool bigKnob, bool showCaptionIn, float customDiameter)
    : caption (captionText.toUpperCase()),
      accent (accentColour),
      value (clamp01 (initialValue)),
      defaultValue (clamp01 (initialValue)),
      diameter (customDiameter > 0.0f ? customDiameter : (bigKnob ? 46.0f : 38.0f)),
      showCaption (showCaptionIn),
      labelFont (theme::font (theme::Weight::medium, 10.5f, 0.07f))
{
    preferredWidth = showCaption ? juce::jmax (diameter, theme::textWidth (labelFont, caption) + 6.0f)
                                 : diameter;
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setOpaque (false);
}

void Knob::setValueTipCallbacks (std::function<void (const juce::String&, juce::Point<int>)> show,
                                 std::function<void()> hide)
{
    knobTipShow = std::move (show);
    knobTipHide = std::move (hide);

    if (knobTipShow == nullptr)
        activeKnobTipToken = 0;
}

void Knob::showValueTip()
{
    if (knobTipShow == nullptr)
        return;

    const auto valueText = valueFormatter != nullptr ? valueFormatter (value)
                                                     : valueFormat::percent (value);
    const auto label = valueTipName.isNotEmpty() ? valueTipName : caption;
    const auto tip = label.isNotEmpty() ? label + ": " + valueText : valueText;

    valueTipToken = ++knobTipSerial;
    activeKnobTipToken = valueTipToken;

    const auto screenPos = juce::Desktop::getInstance()
                               .getMainMouseSource()
                               .getScreenPosition()
                               .roundToInt();
    knobTipShow (tip, screenPos);
}

void Knob::hideValueTip()
{
    if (valueTipToken == 0)
        return;

    if (activeKnobTipToken == valueTipToken)
    {
        if (knobTipHide != nullptr)
            knobTipHide();

        activeKnobTipToken = 0;
    }

    valueTipToken = 0;
}

void Knob::scheduleValueTipHide()
{
    if (valueTipToken == 0)
        return;

    const auto token = valueTipToken;
    juce::Timer::callAfterDelay (900, [token]
    {
        if (activeKnobTipToken == token)
        {
            if (knobTipHide != nullptr)
                knobTipHide();

            activeKnobTipToken = 0;
        }
    });
}

void Knob::setValue (float newValue, bool notify)
{
    newValue = clamp01 (newValue);

    if (std::abs (newValue - value) < 1.0e-5f)
        return;

    value = newValue;
    repaint();

    if (notify && onValueChange != nullptr)
        onValueChange (value);
}

void Knob::paint (juce::Graphics& g)
{
    if (skin3D && useKnobSeries && skin3d::isDark())
    {
        // Analog_01 exported knob frames already contain the lit 3D knob and
        // pointer (frame 1 = value 0, frame 100 = value 1). Draw only the frame.
        const auto frame = skin3d::knobFrame (knobSeries, value);

        if (! frame.isNull())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImageAt (frame, 0, 0, false);
            return;
        }
    }

    if (skin3D && skinOwnHead)
    {
        // Small virtual 3D knob for controls that are not present on the
        // Blender faceplate, rendered as brushed light metal to match the
        // light panel skin.
        const auto b = getLocalBounds().toFloat();
        const float d = juce::jmin (b.getWidth(), b.getHeight() - 13.0f);
        const float cx = b.getCentreX();
        const float cy = b.getY() + d * 0.5f;

        juce::Path ticks;
        for (int i = 0; i < 11; ++i)
        {
            const float a = (float) (-135 + i * 27) * juce::MathConstants<float>::pi / 180.0f;
            ticks.startNewSubPath (cx + std::sin (a) * d * 0.44f, cy - std::cos (a) * d * 0.44f);
            ticks.lineTo (cx + std::sin (a) * d * 0.50f, cy - std::cos (a) * d * 0.50f);
        }
        g.setColour (theme::light::line.withAlpha (0.85f));
        g.strokePath (ticks, juce::PathStrokeType (1.2f));

        const juce::Rectangle<float> body (d * 0.70f, d * 0.70f);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillEllipse (body.withCentre ({ cx + 0.8f, cy + 1.6f }));
        juce::ColourGradient grad (theme::light::knobMetalLight, cx - d * 0.22f, cy - d * 0.28f,
                                    theme::light::knobMetalDark, cx + d * 0.28f, cy + d * 0.32f, true);
        g.setGradientFill (grad);
        g.fillEllipse (body.withCentre ({ cx, cy }));
        g.setColour (juce::Colour (0xff55575a));
        g.drawEllipse (body.withCentre ({ cx, cy }), 1.2f);

        const float pa = (-135.0f + value * 270.0f) * juce::MathConstants<float>::pi / 180.0f;
        juce::Path pointer;
        pointer.startNewSubPath (cx + std::sin (pa) * d * 0.15f, cy - std::cos (pa) * d * 0.15f);
        pointer.lineTo (cx + std::sin (pa) * d * 0.29f, cy - std::cos (pa) * d * 0.29f);
        g.setColour (theme::light::ink);
        g.strokePath (pointer, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));

        theme::drawText (g, caption,
                         { 0.0f, b.getY() + d + 1.0f, b.getWidth(), 12.0f },
                         juce::Justification::centred,
                         theme::font (theme::Weight::medium, 8.5f, 0.06f),
                         theme::light::muted);
        return;
    }

    if (skin3D)
    {
        // The 3D knob is baked into the Blender faceplate; draw only a short
        // pointer following the value. Light: graphite stroke with a soft dark
        // shadow. Analog_01: a single flat light stroke with square ends, running all
        // the way from the centre to the rim and with no outline/shadow/glow.
        const auto b = getLocalBounds().toFloat();
        const float cx = b.getCentreX();
        const float cy = b.getCentreY();
        const float d = juce::jmin (b.getWidth(), b.getHeight());
        const float pa = (-135.0f + value * 270.0f) * juce::MathConstants<float>::pi / 180.0f;
        const bool dark = skin3d::isDark();
        const float rInner = dark ? 0.0f : d * 0.20f;
        const float rOuter = d * 0.32f;

        juce::Path pointer;
        pointer.startNewSubPath (cx + std::sin (pa) * rInner, cy - std::cos (pa) * rInner);
        pointer.lineTo (cx + std::sin (pa) * rOuter, cy - std::cos (pa) * rOuter);

        if (dark)
        {
            g.setColour (darkKnobMarker ? juce::Colour (0xff3a3d42)
                                        : juce::Colour (0xffd7dae2));
            g.strokePath (pointer, juce::PathStrokeType (2.8f,
                                                         juce::PathStrokeType::mitered,
                                                         juce::PathStrokeType::butt));
        }
        else
        {
            g.setColour (juce::Colours::black.withAlpha (0.28f));
            g.strokePath (pointer, juce::PathStrokeType (4.6f,
                                                         juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
            g.setColour (theme::light::ink);
            g.strokePath (pointer, juce::PathStrokeType (2.8f,
                                                         juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
        }
        return;
    }

    if (lightSurface && ! skin3d::isDark())
    {
        // Compact vector knob for the light metal toolbar (metronome volume).
        const float d = diameter;
        const float ox = (getWidth() - d) * 0.5f;
        const float oy = showCaption ? 0.0f : (getHeight() - d) * 0.5f;

        {
            juce::Graphics::ScopedSaveState state (g);
            g.addTransform (juce::AffineTransform::scale (d / 40.0f).translated (ox, oy));

            juce::Path ticks;
            for (int i = 0; i < 11; ++i)
            {
                const float angle = (float) (-135 + i * 27) * juce::MathConstants<float>::pi / 180.0f;
                ticks.startNewSubPath (20.0f + std::sin (angle) * 15.5f,
                                       20.0f - std::cos (angle) * 15.5f);
                ticks.lineTo (20.0f + std::sin (angle) * 18.0f,
                              20.0f - std::cos (angle) * 18.0f);
            }
            g.setColour (theme::light::line.withAlpha (0.85f));
            g.strokePath (ticks, juce::PathStrokeType (1.3f));

            const juce::Rectangle<float> body (7.5f, 7.5f, 25.0f, 25.0f);
            g.setColour (juce::Colours::black.withAlpha (0.16f));
            g.fillEllipse (body.translated (0.3f, 0.8f));
            juce::ColourGradient grad (theme::light::knobMetalLight, 13.0f, 12.0f,
                                        theme::light::knobMetalDark, 27.5f, 28.5f, true);
            g.setGradientFill (grad);
            g.fillEllipse (body);
            g.setColour (juce::Colour (0xff55575a));
            g.drawEllipse (body, 1.2f);

            const float pa = (-135.0f + value * 270.0f) * juce::MathConstants<float>::pi / 180.0f;
            juce::Path pointer;
            pointer.startNewSubPath (20.0f, 20.0f);
            pointer.lineTo (20.0f + std::sin (pa) * 10.0f, 20.0f - std::cos (pa) * 10.0f);
            g.setColour (theme::accentOnLight (accent));
            g.strokePath (pointer, juce::PathStrokeType (2.2f,
                                                         juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
        }

        if (showCaption)
            theme::drawText (g, caption,
                             { 0.0f, d + 2.0f, (float) getWidth(), 13.0f },
                             juce::Justification::centred, labelFont, theme::light::muted);
        return;
    }

    const float d = diameter;
    const float ox = (getWidth() - d) * 0.5f;
    const float oy = showCaption ? 0.0f : (getHeight() - d) * 0.5f;

    {
        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::scale (d / 40.0f).translated (ox, oy));

        // Tick ring (11 marks from -135 deg to +135 deg).
        juce::Path ticks;

        for (int i = 0; i < 11; ++i)
        {
            const float angle = (float) (-135 + i * 27) * juce::MathConstants<float>::pi / 180.0f;
            const float sn = std::sin (angle);
            const float cs = std::cos (angle);
            ticks.startNewSubPath (20.0f + sn * 15.5f, 20.0f - cs * 15.5f);
            ticks.lineTo (20.0f + sn * 18.0f, 20.0f - cs * 18.0f);
        }

        g.setColour (theme::colours::tick);
        g.strokePath (ticks, juce::PathStrokeType (1.4f));

        // Inner ring.
        g.setColour (theme::colours::text);
        g.drawEllipse (11.0f, 11.0f, 18.0f, 18.0f, 1.6f);

        // Pointer.
        const float pa = (-135.0f + value * 270.0f) * juce::MathConstants<float>::pi / 180.0f;
        const float px = 20.0f + std::sin (pa) * 9.0f;
        const float py = 20.0f - std::cos (pa) * 9.0f;

        juce::Path pointer;
        pointer.startNewSubPath (20.0f, 20.0f);
        pointer.lineTo (px, py);

        g.setColour (accent);
        g.strokePath (pointer, skin3d::isDark()
                                   ? juce::PathStrokeType (2.0f,
                                                           juce::PathStrokeType::mitered,
                                                           juce::PathStrokeType::butt)
                                   : juce::PathStrokeType (2.0f,
                                                           juce::PathStrokeType::curved,
                                                           juce::PathStrokeType::rounded));
    }

    // Caption below the knob.
    if (showCaption)
        theme::drawText (g, caption,
                         { 0.0f, d + 2.0f, (float) getWidth(), 13.0f },
                         juce::Justification::centred, labelFont, theme::colours::mute);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    dragStartY = e.position.y;
    dragStartValue = value;
    showValueTip();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    const float range = e.mods.isShiftDown() ? 700.0f : 140.0f;
    const float delta = (dragStartY - e.position.y) / range;
    setValue (dragStartValue + delta, true);
    showValueTip();
}

void Knob::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    hideValueTip();
}

void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    setValue (defaultValue, true);
    showValueTip();
    scheduleValueTipHide();
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const float step = e.mods.isShiftDown() ? 0.01f : 0.04f;
    const float delta = std::abs (wheel.deltaY) > 0.0f ? wheel.deltaY : wheel.deltaX;
    setValue (value + delta * step, true);
    showValueTip();
    scheduleValueTipHide();
}

// ---------------------------------------------------------------------------
// Fader
// ---------------------------------------------------------------------------

Fader::Fader (juce::Colour accentColour, float initialValue)
    : accent (accentColour),
      value (clamp01 (initialValue)),
      defaultValue (clamp01 (initialValue))
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void Fader::setValue (float newValue, bool notify)
{
    newValue = clamp01 (newValue);

    if (std::abs (newValue - value) < 1.0e-5f)
        return;

    value = newValue;
    repaint();

    if (notify && onValueChange != nullptr)
        onValueChange (value);
}

void Fader::setSkinCenterTravel (float topCenterY, float bottomCenterY)
{
    centerTravelTop = topCenterY;
    centerTravelBottom = bottomCenterY;
    customCenterTravel = centerTravelBottom > centerTravelTop;
    repaint();
}

void Fader::clearSkinCenterTravel() noexcept
{
    if (! customCenterTravel)
        return;

    customCenterTravel = false;
    repaint();
}

void Fader::paint (juce::Graphics& g)
{
    const float w = (float) getWidth();
    const float h = (float) getHeight();

    if (skin3D)
    {
        const auto& cap = skin3d::faderCap();

        if (cap.isNull())
            return;

        const float capW = (float) cap.getWidth();   // 63 (Light) / 56 (Analog_01 external)
        const float capH = (float) cap.getHeight();  // 89 (Light) / 80 (Analog_01 external)
        float cy = 0.0f;

        if (customCenterTravel)
        {
            // The SVG `fader-path-*` box limits the cap centre, not the cap
            // edges: value 1 sits at the top limit and value 0 at the bottom.
            cy = centerTravelBottom - value * (centerTravelBottom - centerTravelTop);
        }
        else
        {
            const float topInset = skin3d::isDark() ? 5.5f : 0.0f;
            const float travel = juce::jmax (1.0f, h - capH - topInset);
            cy = capH * 0.5f + topInset + (1.0f - value) * travel;
        }

        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageAt (cap,
                       juce::roundToInt ((w - capW) * 0.5f),
                       juce::roundToInt (cy - capH * 0.5f));
        return;
    }

    if (h <= thumbHeight || w < thumbWidth)
        return;

    // Tick rulers: 9 px wide columns of 2 px stripes every 15 px.
    g.setColour (theme::colours::tick);

    for (float y = 0.0f; y < h; y += 15.0f)
    {
        g.fillRect (0.0f, y, 9.0f, 2.0f);
        g.fillRect (w - 9.0f, y, 9.0f, 2.0f);
    }

    // Track.
    g.setColour (theme::colours::stroke2);
    g.fillRect (w * 0.5f - 1.0f, 0.0f, 2.0f, h);

    // Thumb: taller-than-wide cap (22 x 34 px) like an analogue console fader
    // cap, with three short grip lines inside.
    const float travel = h - thumbHeight;
    const float cy = thumbHeight * 0.5f + (1.0f - value) * travel;
    const juce::Rectangle<float> thumb ((w - thumbWidth) * 0.5f, cy - thumbHeight * 0.5f,
                                        thumbWidth, thumbHeight);

    g.setColour (theme::colours::bg);
    g.fillRoundedRectangle (thumb.reduced (1.0f), 6.0f);
    g.setColour (accent);
    g.drawRoundedRectangle (thumb.reduced (1.0f), 6.0f, 2.0f);

    const float lineWidth = 12.0f;
    const float lineThickness = 1.6f;
    const float lineSpacing = 4.6f;

    g.setColour (accent.withAlpha (0.85f));

    for (int i = -1; i <= 1; ++i)
    {
        const float lineCentreY = cy + (float) i * lineSpacing;
        g.fillRoundedRectangle (w * 0.5f - lineWidth * 0.5f, lineCentreY - lineThickness * 0.5f,
                                lineWidth, lineThickness, 0.8f);
    }
}

float Fader::travelRangePixels() const noexcept
{
    if (customCenterTravel)
        return juce::jmax (1.0f, centerTravelBottom - centerTravelTop);

    const float effectiveThumb = skin3D ? (float) juce::jmax (1, skin3d::faderCap().getHeight())
                                        : thumbHeight;
    const float topInset = skin3D && skin3d::isDark() ? 5.5f : 0.0f;
    return juce::jmax (1.0f, (float) getHeight() - effectiveThumb - topInset);
}

void Fader::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    dragStartY = e.position.y;
    dragStartValue = value;
}

void Fader::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    const float delta = (dragStartY - e.position.y) / travelRangePixels();
    setValue (dragStartValue + delta, true);
}

void Fader::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
}

void Fader::mouseDoubleClick (const juce::MouseEvent&)
{
    setValue (defaultValue, true);
}

void Fader::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const float delta = std::abs (wheel.deltaY) > 0.0f ? wheel.deltaY : wheel.deltaX;
    setValue (value + delta * 0.03f, true);
}

// ---------------------------------------------------------------------------
// LedMeter
// ---------------------------------------------------------------------------

LedMeter::LedMeter (bool wideSegments, int numSegments)
    : wide (wideSegments), segments (juce::jmax (2, numSegments))
{
    setInterceptsMouseClicks (false, false);
}

void LedMeter::reset()
{
    lit = 0.0f;
    repaint();
}

void LedMeter::setLevelNorm (float level, float dt)
{
    level = juce::jlimit (0.0f, 1.0f, level);
    const float target = level * (float) segments;

    if (target >= lit)
        lit = target;
    else
        lit = juce::jmax (target, lit - dt * (float) segments / 0.45f);

    repaint();
}

void LedMeter::paint (juce::Graphics& g)
{
    const float w = (float) getWidth();
    const float h = (float) getHeight();

    if (w <= 1.0f || h <= 1.0f)
        return;

    const float gap = 2.0f;
    const float segH = (h - gap * (float) (segments - 1)) / (float) segments;
    const int count = juce::jlimit (0, segments, (int) std::lround (lit));

    // Analog_01 dark skin: classic LED meter, green at the bottom, yellow in the
    // upper-middle, red at the top. Light skin keeps its orange scale.
    const bool retro = skin3d::isDark();
    const int yellowStart = (int) std::lround ((float) segments * 0.65f);
    const int redStart = (int) std::lround ((float) segments * 0.84f);

    const auto segmentLitColour = [retro, yellowStart, redStart] (int index) -> juce::Colour
    {
        if (! retro)
            return theme::colours::orange;

        if (index >= redStart)
            return theme::dark::meterRed;
        if (index >= yellowStart)
            return theme::dark::meterYellow;
        return theme::dark::meterGreen;
    };

    for (int i = 0; i < segments; ++i)
    {
        const float y = h - (float) (i + 1) * segH - (float) i * gap;
        const bool on = i < count;
        const juce::Colour base = segmentLitColour (i);
        juce::Colour colour;

        if (on)
        {
            if (retro)
                colour = base;
            else
                colour = i >= segments - 2
                             ? theme::colours::orange.interpolatedWith (juce::Colours::white, 0.32f)
                             : base;
        }
        else
        {
            colour = lightSlot ? juce::Colour (0xff92908c).withAlpha (0.35f)
                               : (retro ? base.withMultipliedBrightness (0.20f)
                                        : theme::colours::orange.withMultipliedBrightness (0.22f));
        }

        g.setColour (colour);
        g.fillRoundedRectangle (0.0f, y, w, segH, juce::jmin (2.0f, segH * 0.5f));
    }
}

// ---------------------------------------------------------------------------
// OutputMeter
// ---------------------------------------------------------------------------

void OutputMeter::setLevels (float peakLeftLinear, float peakRightLinear, float dt)
{
    auto advance = [] (float peakLinear, float& lit, float delta)
    {
        const float target = meterNormFromPeak (peakLinear) * (float) segments;
        const float decay = juce::jmax (0.0f, delta) * (float) segments / 0.45f;

        if (target >= lit)
            lit = target;
        else
            lit = juce::jmax (target, lit - decay);
    };

    const float previousLeft = litLeft;
    const float previousRight = litRight;
    advance (peakLeftLinear, litLeft, dt);
    advance (peakRightLinear, litRight, dt);

    if (std::abs (litLeft - previousLeft) > 0.01f
        || std::abs (litRight - previousRight) > 0.01f)
        repaint();
}

void OutputMeter::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    if (bounds.getWidth() < 8.0f || bounds.getHeight() < 12.0f)
        return;

    const auto inner = bounds.reduced (2.0f, 1.5f);
    const float gapX = 1.5f;
    const float colW = (inner.getWidth() - gapX) * 0.5f;
    const float gapY = 1.0f;
    const float segH = (inner.getHeight() - gapY * (float) (segments - 1)) / (float) segments;

    if (colW <= 0.5f || segH <= 0.0f)
        return;

    constexpr int yellowStart = 8;
    constexpr int redStart = 10;
    const int counts[2] = {
        juce::jlimit (0, segments, (int) std::lround (litLeft)),
        juce::jlimit (0, segments, (int) std::lround (litRight))
    };

    for (int channel = 0; channel < 2; ++channel)
    {
        const float x = inner.getX() + (float) channel * (colW + gapX);

        for (int i = 0; i < segments; ++i)
        {
            const float y = inner.getBottom() - (float) (i + 1) * segH - (float) i * gapY;
            const juce::Colour base = i >= redStart ? theme::dark::meterRed
                                    : i >= yellowStart ? theme::dark::meterYellow
                                                       : theme::dark::meterGreen;
            const bool on = i < counts[channel];
            const auto colour = on ? base : base.withMultipliedBrightness (0.20f).withAlpha (0.90f);

            g.setColour (colour);
            g.fillRoundedRectangle (x, y, colW, segH,
                                    juce::jmin (1.0f, segH * 0.4f));
        }
    }
}

// ---------------------------------------------------------------------------
// LimiterGrMeter
// ---------------------------------------------------------------------------

void LimiterGrMeter::setReductionDb (float newReductionDb, float dt)
{
    newReductionDb = juce::jmax (0.0f, newReductionDb);
    const float target = juce::jlimit (0.0f, 1.0f, newReductionDb / fullScaleDb)
                             * (float) segments;
    const float previousLit = lit;

    if (target >= lit)
        lit = target;
    else
        lit = juce::jmax (target, lit - juce::jmax (0.0f, dt) * (float) segments / 0.30f);

    if (std::abs (newReductionDb - reductionDb) > 0.004f
        || std::abs (lit - previousLit) > 0.01f)
    {
        reductionDb = newReductionDb;
        repaint();
    }
}

void LimiterGrMeter::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    if (bounds.getWidth() < 6.0f || bounds.getHeight() < 12.0f)
        return;

    // The dark recess is baked into the faceplate; draw the LED ladder inset
    // so the bezel stays visible around it.
    const auto inner = bounds.reduced (2.0f, 1.5f);
    const float gap = 1.2f;
    const float segH = (inner.getHeight() - gap * (float) (segments - 1)) / (float) segments;

    if (segH <= 0.0f)
        return;

    const int count = juce::jlimit (0, segments, (int) std::lround (lit));

    for (int i = 0; i < segments; ++i)
    {
        // GR bar measures from top to bottom: the top segment lights first.
        const float y = inner.getY() + (float) i * (segH + gap);
        const auto base = theme::dark::meterRed;
        const bool on = i < count;
        const auto colour = on ? base : base.withMultipliedBrightness (0.22f).withAlpha (0.90f);

        g.setColour (colour);
        g.fillRoundedRectangle (inner.getX(), y, inner.getWidth(), segH,
                                juce::jmin (1.0f, segH * 0.4f));
    }
}

// ---------------------------------------------------------------------------
// GrLeds
// ---------------------------------------------------------------------------

void GrLeds::setReductionDb (float reductionDbIn)
{
    reductionDbIn = juce::jmax (0.0f, reductionDbIn);
    int count = 0;

    if (reductionDbIn >= 0.5f) count = 1;
    if (reductionDbIn >= 1.5f) count = 2;
    if (reductionDbIn >= 3.0f) count = 3;
    if (reductionDbIn >= 6.0f) count = 4;

    if (count != litCount || std::abs (reductionDbIn - reductionDb) > 0.01f)
    {
        reductionDb = reductionDbIn;
        litCount = count;
        repaint();
    }
}

void GrLeds::paint (juce::Graphics& g)
{
    if (compMeterFrames && skin3d::isDark())
    {
        const auto frame = skin3d::compMeterFrame (reductionDb);

        if (! frame.isNull())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImageAt (frame,
                           (getWidth() - frame.getWidth()) / 2,
                           (getHeight() - frame.getHeight()) / 2,
                           false);
            return;
        }
    }

    const float diameter = 6.0f;
    const float gap = 5.0f;
    const float total = 4.0f * diameter + 3.0f * gap;
    const float x0 = ((float) getWidth() - total) * 0.5f;
    const float cy = (float) getHeight() * 0.5f;

    for (int i = 0; i < 4; ++i)
    {
        const juce::Point<float> centre (x0 + diameter * 0.5f + (float) i * (diameter + gap), cy);
        const bool on = i < litCount;

        if (on)
        {
            const auto lit = skin3d::isDark() ? theme::colours::coral
                                              : theme::accentOnLight (theme::colours::coral);
            g.setColour (lit.withAlpha (0.20f));
            g.fillEllipse (juce::Rectangle<float> (diameter + 6.0f, diameter + 6.0f).withCentre (centre));
            g.setColour (lit);
            g.fillEllipse (juce::Rectangle<float> (diameter, diameter).withCentre (centre));
        }
        else
        {
            g.setColour (skin3d::isDark() ? theme::colours::dim
                                          : theme::light::line.withAlpha (0.72f));
            g.fillEllipse (juce::Rectangle<float> (diameter, diameter).withCentre (centre));
        }
    }
}

// ---------------------------------------------------------------------------
// BusCompMeter
// ---------------------------------------------------------------------------

void BusCompMeter::setGeometry (juce::Point<float> pivotLocal, float length)
{
    pivot = pivotLocal;
    needleLength = juce::jmax (0.0f, length);
    repaint();
}

void BusCompMeter::setReductionDb (float newReductionDb)
{
    newReductionDb = juce::jmax (0.0f, newReductionDb);

    if (std::abs (newReductionDb - reductionDb) > 0.005f)
    {
        reductionDb = newReductionDb;
        repaint();
    }
}

void BusCompMeter::paint (juce::Graphics& g)
{
    if (needleLength <= 0.0f)
        return;

    const float angleDeg = skin3d::busCompNeedleAngleDeg (reductionDb);
    const float angle = juce::degreesToRadians (angleDeg);
    const juce::Point<float> tip (pivot.x + std::sin (angle) * needleLength,
                                  pivot.y - std::cos (angle) * needleLength);

    juce::Path needle;
    needle.startNewSubPath (pivot);
    needle.lineTo (tip);

    // Plain white needle without outline/shadow.
    g.setColour (juce::Colours::white);
    g.strokePath (needle, juce::PathStrokeType (1.9f,
                                                juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
}

// ---------------------------------------------------------------------------
// MiniToggleButton
// ---------------------------------------------------------------------------

MiniToggleButton::MiniToggleButton (MiniButtonIcon iconToDraw, juce::Colour accentColour)
    : icon (iconToDraw), accent (accentColour)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void MiniToggleButton::setToggled (bool on)
{
    if (toggled != on)
    {
        toggled = on;
        repaint();
    }
}

void MiniToggleButton::paint (juce::Graphics& g)
{
    const auto buttonKind = icon == MiniButtonIcon::recordDot ? skin3d::ChannelButton::rec
                           : icon == MiniButtonIcon::letterM   ? skin3d::ChannelButton::mute
                                                               : skin3d::ChannelButton::solo;
    const auto& sprite = skin3d::channelButtonImage (buttonKind, pressed, toggled);

    if (! sprite.isNull())
    {
        g.setOpacity (isEnabled() ? 1.0f : 0.4f);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (sprite, getLocalBounds().toFloat(),
                     juce::RectanglePlacement::stretchToFit, false);
        return;
    }

    const auto area = getLocalBounds().toFloat().reduced (0.75f);
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    const bool dark = skin3d::isDark();
    const auto base = dark ? accent : theme::accentOnLight (accent);

    juce::Colour border = dark ? accent.withAlpha (toggled ? 1.0f : (hover ? 0.85f : 0.5f))
                               : base.withAlpha (toggled ? 1.0f : (hover ? 0.90f : 0.62f));
    juce::Colour fill = toggled ? base.withAlpha (dark ? 0.16f : 0.24f)
                                : juce::Colours::transparentBlack;

    if (pressed && isEnabled())
        fill = fill.overlaidWith ((dark ? juce::Colours::white : juce::Colours::black)
                                      .withAlpha (dark ? 0.05f : 0.10f));

    if (! fill.isTransparent())
    {
        g.setColour (fill.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (area, 6.0f);
    }

    g.setColour (border.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (area, 6.0f, 1.5f);

    const juce::Colour glyph = (dark ? accent
                                     : (toggled ? base : base.withAlpha (hover ? 1.0f : 0.88f)))
                                   .withMultipliedAlpha (alpha);
    const auto centre = area.getCentre();

    if (icon == MiniButtonIcon::recordDot)
    {
        const juce::Rectangle<float> dot = juce::Rectangle<float> (7.0f, 7.0f).withCentre (centre);
        g.setColour (glyph);

        if (toggled)
            g.fillEllipse (dot);
        else
            g.drawEllipse (dot.reduced (0.75f), 1.5f);
    }
    else
    {
        const juce::String letter = icon == MiniButtonIcon::letterM ? "M" : "S";
        theme::drawText (g, letter, { area.getX(), area.getY(), area.getWidth(), area.getHeight() },
                         juce::Justification::centred,
                         theme::font (theme::Weight::semibold, 11.0f, 0.0f),
                         glyph);
    }
}

void MiniToggleButton::mouseDown (const juce::MouseEvent&)
{
    if (! isEnabled())
        return;

    pressed = true;
    repaint();
}

void MiniToggleButton::mouseUp (const juce::MouseEvent& e)
{
    if (! isEnabled())
        return;

    const bool wasPressed = pressed;
    pressed = false;
    repaint();

    if (wasPressed && juce::Rectangle<float> ((float) getWidth(), (float) getHeight()).contains (e.position))
    {
        toggled = ! toggled;

        if (onClick != nullptr)
            onClick();

        repaint();
    }
}

// ---------------------------------------------------------------------------
// EqInButton
// ---------------------------------------------------------------------------

EqInButton::EqInButton()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("EQ IN (3-band equalizer)");
}

void EqInButton::setToggled (bool on)
{
    if (toggled != on)
    {
        toggled = on;
        repaint();
    }
}

void EqInButton::paint (juce::Graphics& g)
{
    const auto& sprite = skin3d::channelButtonImage (skin3d::ChannelButton::eqIn,
                                                     pressed, toggled);

    if (sprite.isNull())
        return;

    g.setOpacity (isEnabled() ? 1.0f : 0.4f);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (sprite, getLocalBounds().toFloat(),
                 juce::RectanglePlacement::stretchToFit, false);
}

void EqInButton::mouseDown (const juce::MouseEvent&)
{
    if (! isEnabled())
        return;

    pressed = true;
    repaint();
}

void EqInButton::mouseUp (const juce::MouseEvent& e)
{
    if (! isEnabled())
        return;

    const bool wasPressed = pressed;
    pressed = false;
    repaint();

    if (wasPressed && juce::Rectangle<float> ((float) getWidth(), (float) getHeight()).contains (e.position))
    {
        toggled = ! toggled;

        if (onClick != nullptr)
            onClick();

        repaint();
    }
}

// ---------------------------------------------------------------------------
// InlineName
// ---------------------------------------------------------------------------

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

void MarkerButton::setLabel (const juce::String& newLabel)
{
    const auto upper = newLabel.toUpperCase();

    if (label != upper)
    {
        label = upper;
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
    const float h = (float) getHeight();
    const bool compact = h < 26.0f;
    const float radius = compact ? 4.5f : 6.0f;
    const auto area = getLocalBounds().toFloat().reduced (0.75f);
    const float alpha = enabled ? 1.0f : 0.38f;

    if (onOrangeSurface && ! skin3d::isDark())
    {
        // Marker strip over the orange display: dark pill with cream text so
        // GRID/SNAP/IN/OUT/PUNCH stay readable and match the light hardware.
        const auto dark = theme::light::ink;
        const auto cream = theme::light::cream;

        juce::Colour fill = dark.withAlpha (pressed && enabled ? 0.95f : (hover ? 0.90f : 0.78f));
        juce::Colour border = cream.withAlpha (hover ? 0.60f : 0.34f);
        juce::Colour textColour = cream.withAlpha (hover ? 1.0f : 0.92f);

        if (active)
        {
            fill = dark.interpolatedWith (accent, 0.22f).withAlpha (0.96f);
            border = accent;
            textColour = accent;
        }

        g.setColour (fill.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (area, radius);
        g.setColour (border.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (area, radius, 1.1f);

        theme::drawText (g, label, { 0.0f, 0.0f, (float) getWidth(), h },
                         juce::Justification::centred,
                         theme::font (theme::Weight::semibold, compact ? 8.5f : 10.5f, 0.07f),
                         textColour.withMultipliedAlpha (alpha));
        return;
    }

    const auto cream = theme::light::cream;

    juce::Colour border = active ? accent
                                 : (warmNeutral ? cream.withAlpha (0.30f)
                                                : theme::colours::stroke);
    juce::Colour textColour = active ? accent
                                     : (warmNeutral ? cream.withAlpha (0.72f)
                                                    : theme::colours::mute);

    if (enabled && hover)
    {
        border = active ? accent : (warmNeutral ? cream.withAlpha (0.68f)
                                                : theme::colours::mute);
        textColour = active ? accent : (warmNeutral ? cream : theme::colours::text);
    }

    if (active)
    {
        g.setColour (accent.withAlpha (0.14f));
        g.fillRoundedRectangle (area, radius);
    }
    else if (pressed && enabled)
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (area, radius);
    }

    g.setColour (border.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (area, radius, 1.2f);

    theme::drawText (g, label, { 0.0f, 0.0f, (float) getWidth(), h },
                     juce::Justification::centred,
                     theme::font (theme::Weight::medium, compact ? 8.5f : 10.5f, 0.07f),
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
// ChannelBankButton
// ---------------------------------------------------------------------------

ChannelBankButton::ChannelBankButton (int moveDirection)
    : direction (moveDirection < 0 ? -1 : 1)
{
    setTooltip (direction < 0 ? "Show channels 1-6" : "Show channels 7-12");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ChannelBankButton::setCanSwitch (bool shouldAllow)
{
    if (canSwitch != shouldAllow)
    {
        canSwitch = shouldAllow;
        pressed = false;
        setMouseCursor (canSwitch ? juce::MouseCursor::PointingHandCursor
                                  : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ChannelBankButton::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f);
    const auto cream = theme::light::cream;
    const bool hot = canSwitch && hover;

    g.setColour (juce::Colours::black.withAlpha (canSwitch ? (pressed && hot ? 0.46f : 0.30f)
                                                           : 0.16f));
    g.fillRoundedRectangle (area, 5.0f);

    g.setColour (cream.withAlpha (canSwitch ? (hot ? 0.82f : 0.44f) : 0.16f));
    g.drawRoundedRectangle (area, 5.0f, 1.0f);

    const float cx = area.getCentreX();
    const float cy = area.getCentreY();
    // Wide chevron: the bank arrows are visibly wider than the 22 px
    // channel-position arrows under the channel name.
    const float halfWidth = juce::jmin (6.4f, area.getWidth() * 0.24f);
    const float halfHeight = juce::jmin (4.9f, area.getHeight() * 0.32f);
    juce::Path arrow;

    if (direction < 0)
    {
        arrow.startNewSubPath (cx + halfWidth, cy - halfHeight);
        arrow.lineTo (cx - halfWidth, cy);
        arrow.lineTo (cx + halfWidth, cy + halfHeight);
    }
    else
    {
        arrow.startNewSubPath (cx - halfWidth, cy - halfHeight);
        arrow.lineTo (cx + halfWidth, cy);
        arrow.lineTo (cx - halfWidth, cy + halfHeight);
    }

    arrow.closeSubPath();
    g.setColour (cream.withAlpha (canSwitch ? (hot ? 0.98f : 0.84f) : 0.26f));
    g.fillPath (arrow);
}

void ChannelBankButton::mouseDown (const juce::MouseEvent&)
{
    if (! canSwitch)
        return;

    pressed = true;
    repaint();
}

void ChannelBankButton::mouseUp (const juce::MouseEvent& e)
{
    if (! canSwitch)
        return;

    const bool wasPressed = pressed;
    pressed = false;
    repaint();

    if (wasPressed && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
        onClick();
}

// ---------------------------------------------------------------------------
// InlineName
// ---------------------------------------------------------------------------

InlineName::InlineName()
{
    setEditable (false, true, false);
    setJustificationType (juce::Justification::centredLeft);
    setFont (theme::font (theme::Weight::semibold, 13.0f, 0.07f));
    setColour (Label::textColourId, theme::colours::text);
    setColour (Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour (Label::outlineColourId, juce::Colours::transparentBlack);
    setColour (Label::textWhenEditingColourId, theme::colours::text);
    setColour (Label::backgroundWhenEditingColourId, theme::colours::stroke2);
    setColour (Label::outlineWhenEditingColourId, theme::colours::blue);
    setMinimumHorizontalScale (0.82f);
    setBorderSize (juce::BorderSize<int> (0));
    setTooltip ("Double-click to rename");
}

void InlineName::setNameText (const juce::String& name)
{
    storedText = name;
    setText (name, juce::dontSendNotification);
}

void InlineName::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onContextMenu != nullptr)
            onContextMenu();

        return;
    }

    if (e.mods.isShiftDown() && e.mods.isLeftButtonDown())
    {
        shiftClickActive = true;

        if (onShiftClick != nullptr)
            onShiftClick();

        return;
    }

    shiftClickActive = false;
    juce::Label::mouseDown (e);
}

void InlineName::mouseUp (const juce::MouseEvent& e)
{
    if (shiftClickActive)
    {
        shiftClickActive = false;
        return;
    }

    juce::Label::mouseUp (e);
}

void InlineName::textWasEdited()
{
    auto raw = getText().trim();
    raw = raw.substring (0, 18).trim();
    auto upper = raw.toUpperCase();

    if (upper.isEmpty())
    {
        setText (storedText, juce::dontSendNotification);
        return;
    }

    if (upper == storedText)
        return;

    storedText = upper;
    setText (upper, juce::dontSendNotification);

    if (onNameCommitted != nullptr)
        onNameCommitted (upper);
}

void InlineName::editorAboutToBeHidden (juce::TextEditor*)
{
    if (onEditFinished != nullptr)
        onEditFinished();
}

// ---------------------------------------------------------------------------
// InputBadge
// ---------------------------------------------------------------------------

namespace
{
    juce::String inputBadgeTooltip (int source)
    {
        switch (source)
        {
            case 0:  return "Record source: IN1 - hardware input 1 (click to choose)";
            case 1:  return "Record source: IN2 - hardware input 2 (click to choose)";
            case 2:  return "Record source: IN1+2 - stereo hardware inputs 1+2 (click to choose)";
            case 3:  return "Record source: PIANO - synthesized piano, MIDI notes 0-127 (click to choose)";
            case 4:  return "Record source: S.PIANO - sampled Salamander grand piano, MIDI notes 0-127 (click to choose)";
            case 5:  return "Record source: S.BASS - sampled electro bass, MIDI notes 28-39 with transposed fallback (click to choose)";
            case 6:  return "Record source: KICK - GM drum notes 35 (kick left) and 36 (kick right) (click to choose)";
            case 7:  return "Record source: SNARE - GM drum notes 37 (snare rest), 38 and 40 (snare) (click to choose)";
            case 8:  return "Record source: HI-HAT - GM drum notes 42 (closed), 44 (pedal) and 46 (open; closed/pedal choke) (click to choose)";
            case 9:  return "Record source: TOMS - GM drum notes 41/43 (floor), 45, 47, 48/50 (high) (click to choose)";
            case 10: return "Record source: CYMBAL - GM drum notes 49, 51, 52, 53, 55, 57 and 59 (click to choose)";
            default: return "Record source (click to choose)";
        }
    }

    const char* inputBadgeHint (int source)
    {
        switch (source)
        {
            case 3:  return "synth";
            case 4:  return "sampled";
            case 5:  return "sampled";
            case 6:  return "35/36";
            case 7:  return "37/38/40";
            case 8:  return "42/44/46";
            case 9:  return "41-50";
            case 10: return "49-59";
            default: return "";
        }
    }
}

InputBadge::InputBadge()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip (inputBadgeTooltip (0));
}

const juce::String& InputBadge::sourceLabel (int source)
{
    static const juce::String labels[numSources] = { "IN1", "IN2", "IN1+2", "PIANO",
                                                     "S.PIANO", "S.BASS", "KICK", "SNARE",
                                                     "HI-HAT", "TOMS", "CYMBAL" };
    static const juce::String empty;

    return source >= 0 && source < numSources ? labels[source] : empty;
}

float InputBadge::preferredWidth()
{
    const auto f = theme::font (theme::Weight::medium, 9.0f, 0.04f);
    float maxW = 0.0f;

    for (int i = 0; i < numSources; ++i)
        maxW = juce::jmax (maxW, theme::textWidth (f, sourceLabel (i)));

    // Label + 2 px gap + 4 px chevron + 3 px padding on each side.
    static const float w = std::ceil (maxW + 12.0f);
    return w;
}

void InputBadge::setSource (int newSource)
{
    newSource = juce::jlimit (0, numSources - 1, newSource);

    if (source != newSource)
    {
        source = newSource;
        setTooltip (inputBadgeTooltip (source));
        repaint();
    }
}

void InputBadge::setSelectionEnabled (bool shouldEnable)
{
    if (selectionEnabled == shouldEnable)
        return;

    selectionEnabled = shouldEnable;
    pressed = false;
    hover = false;
    setMouseCursor (selectionEnabled ? juce::MouseCursor::PointingHandCursor
                                     : juce::MouseCursor::NormalCursor);
    repaint();
}

void InputBadge::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f);
    const auto blue = skin3d::isDark() ? theme::dark::displayGreen
                                       : theme::accentOnLight (theme::colours::blue);
    const bool active = menuOpen || pressed;

    if (selectionEnabled && (active || hover))
    {
        g.setColour (blue.withAlpha (active ? 0.20f : 0.12f));
        g.fillRoundedRectangle (area, 5.0f);
    }

    g.setColour (blue.withAlpha (selectionEnabled ? (active ? 0.90f : (hover ? 0.75f : 0.55f))
                                                  : 0.25f));
    g.drawRoundedRectangle (area, 5.0f, 1.0f);

    const auto f = theme::font (theme::Weight::medium, 9.0f, 0.04f);
    const auto textColour = blue.withAlpha (selectionEnabled ? 1.0f : 0.45f);
    const auto& label = sourceLabel (source);
    const float textW = theme::textWidth (f, label);
    constexpr float chevronW = 4.0f;
    constexpr float chevronGap = 2.0f;
    const float groupX = ((float) getWidth() - (textW + chevronGap + chevronW)) * 0.5f;

    theme::drawText (g, label, { groupX, 0.0f, textW + 1.0f, (float) getHeight() },
                     juce::Justification::centredLeft, f, textColour);

    // Small chevron: points down when closed and flips up while the menu is open.
    const float cx = groupX + textW + chevronGap + chevronW * 0.5f;
    const float cy = (float) getHeight() * 0.5f + 0.5f;
    const float dir = menuOpen ? -1.0f : 1.0f;

    juce::Path chevron;
    chevron.startNewSubPath (cx - 2.0f, cy - 1.0f * dir);
    chevron.lineTo (cx, cy + 1.0f * dir);
    chevron.lineTo (cx + 2.0f, cy - 1.0f * dir);

    g.setColour (textColour.withAlpha (selectionEnabled ? 0.90f : 0.45f));
    g.strokePath (chevron, juce::PathStrokeType (1.15f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
}

void InputBadge::showSourceMenu()
{
    menuOpen = true;
    repaint();

    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());

    auto addSource = [&menu, this] (int index)
    {
        juce::PopupMenu::Item item (sourceLabel (index));
        item.itemID = index + 1;
        item.isTicked = source == index;
        item.shortcutKeyDescription = inputBadgeHint (index);
        menu.addItem (std::move (item));
    };

    menu.addSectionHeader ("INPUTS");
    addSource (0);
    addSource (1);
    addSource (2);
    menu.addSeparator();
    menu.addSectionHeader ("INSTRUMENTS");
    addSource (3);
    addSource (4);
    addSource (5);
    menu.addSeparator();
    menu.addSectionHeader ("DRUMS");
    addSource (6);
    addSource (7);
    addSource (8);
    addSource (9);
    addSource (10);

    juce::Component::SafePointer<InputBadge> safe (this);
    const auto options = juce::PopupMenu::Options()
                             .withTargetComponent (this)
                             .withPreferredPopupDirection (juce::PopupMenu::Options::PopupDirection::downwards)
                             .withStandardItemHeight (21);

    menu.showMenuAsync (options, [safe] (int result)
    {
        if (safe == nullptr)
            return;

        safe->menuOpen = false;
        safe->repaint();

        if (result <= 0 || result > numSources)
            return;

        const int chosen = result - 1;

        if (chosen == safe->source)
            return;

        safe->setSource (chosen);

        if (safe->onSourceSelected != nullptr)
            safe->onSourceSelected (chosen);
    });
}

void InputBadge::mouseDown (const juce::MouseEvent& e)
{
    if (menuOpen)
        return;

    if (e.mods.isShiftDown() && e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu())
    {
        if (onShiftClick != nullptr)
            onShiftClick();

        return;
    }

    if (! selectionEnabled)
        return;

    pressed = true;
    repaint();
}

void InputBadge::mouseUp (const juce::MouseEvent& e)
{
    if (! selectionEnabled)
        return;

    const bool wasPressed = pressed;
    pressed = false;
    repaint();

    if (wasPressed && ! menuOpen
        && juce::Rectangle<float> ((float) getWidth(), (float) getHeight()).contains (e.position))
    {
        showSourceMenu();
    }
}

} // namespace tr256
