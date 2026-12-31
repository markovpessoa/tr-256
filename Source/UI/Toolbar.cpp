#include "Toolbar.h"

#include <cmath>

#include "Skin3D.h"

namespace tr256
{

namespace
{
    // Top bar palette: every toolbar button/pill is filled light gray with
    // dark-gray text; active/hover borders use only neutral gray tones (no
    // accent colours). Text painted directly on the dark Analog_01 bar is a
    // very light gray for contrast.
    namespace toolbarStyle
    {
        const juce::Colour buttonFill        { 0xffdedede };
        const juce::Colour buttonFillActive  { 0xffededed };
        const juce::Colour buttonFillHover   { 0xfff4f4f4 };
        const juce::Colour buttonFillDown    { 0xffc6c6c6 };
        const juce::Colour buttonBorder      { 0xff8c8c8c };
        const juce::Colour buttonBorderHover { 0xff5c5c5c };
        const juce::Colour buttonBorderActive{ 0xff3f3f3f };
        const juce::Colour buttonText        { 0xff333333 };
        const juce::Colour buttonTextHover   { 0xff1f1f1f };
        const juce::Colour toggledAccent     { 0xff4f789b }; // low-saturation steel blue
        const juce::Colour toggledAccentHover{ 0xff5b84a6 };
        const juce::Colour toggledAccentDown { 0xff436987 };
        const juce::Colour toggledAccentIcon { 0xfff1f5f8 };
        const juce::Colour barTextLight      { 0xffededed };
        const juce::Colour controlAccent     { 0xffa8a8a8 };

        constexpr int iconButtonWidth = 32;
    }

    // Eight-toothed cog with a hollow centre, drawn inside an 18x18 logical box.
    void paintGearIcon (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
    {
        constexpr int teeth = 8;
        const auto centre = box.getCentre();
        const float outer = juce::jmin (box.getWidth(), box.getHeight()) * 0.47f;
        const float root = outer * 0.76f;
        const float hole = outer * 0.36f;
        const float step = juce::MathConstants<float>::twoPi / (float) teeth;
        const float baseHalf = step * 0.24f;
        const float tipHalf = step * 0.135f;
        const float startAngle = -juce::MathConstants<float>::halfPi;

        auto pointAt = [centre] (float angle, float radius)
        {
            return juce::Point<float> (centre.x + std::cos (angle) * radius,
                                       centre.y + std::sin (angle) * radius);
        };

        juce::Path path;
        path.startNewSubPath (pointAt (startAngle - baseHalf, root));

        for (int i = 0; i < teeth; ++i)
        {
            const float a = startAngle + (float) i * step;

            path.lineTo (pointAt (a - tipHalf, outer));
            path.lineTo (pointAt (a, outer));
            path.lineTo (pointAt (a + tipHalf, outer));
            path.lineTo (pointAt (a + baseHalf, root));

            if (i + 1 < teeth)
            {
                path.lineTo (pointAt (a + step * 0.5f, root));
                path.lineTo (pointAt (a + step - baseHalf, root));
            }
        }

        path.closeSubPath();
        path.addEllipse (juce::Rectangle<float> (hole * 2.0f, hole * 2.0f).withCentre (centre));
        path.setUsingNonZeroWinding (false);

        g.setColour (colour);
        g.fillPath (path);
    }

    // Curved arrow (oval arc opening downward) with the head at the top,
    // pointing left for undo and right for redo (mirrored pair, 18x18 box).
    void paintCurvedArrowIcon (juce::Graphics& g, juce::Rectangle<float> box,
                               juce::Colour colour, bool pointLeft)
    {
        const float scale = juce::jmin (box.getWidth(), box.getHeight()) / 18.0f;
        const auto origin = box.getTopLeft();
        // juce::Path angles start at 12 o'clock and grow clockwise:
        // undo runs from the lower right up to 0 (top), head pointing left;
        // redo is the mirror, from the lower left up to 360 (top).
        const float centreX = origin.x + (pointLeft ? 7.5f : 10.5f) * scale;
        const float centreY = origin.y + 11.25f * scale;
        const float radius = 5.6f * scale;
        const float startAngle = juce::degreesToRadians (pointLeft ? 120.0f : 240.0f);
        const float endAngle = juce::degreesToRadians (pointLeft ? 0.0f : 360.0f);

        juce::Path arc;
        arc.addCentredArc (centreX, centreY, radius, radius, 0.0f,
                           startAngle, endAngle, true);

        g.setColour (colour);
        g.strokePath (arc, juce::PathStrokeType (2.05f * scale,
                                                 juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

        const float headTopY = centreY - radius;
        const float headBaseX = centreX + (pointLeft ? 0.15f : -0.15f) * scale;
        const float headTipX = centreX + (pointLeft ? -3.6f : 3.6f) * scale;
        const float halfHeight = 2.7f * scale;

        juce::Path head;
        head.addTriangle (headTipX, headTopY,
                          headBaseX, headTopY - halfHeight,
                          headBaseX, headTopY + halfHeight);
        g.fillPath (head);
    }

    // Symbolic 18x18 glyphs for the icon-only command buttons.
    void paintMetronomeIcon (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
    {
        const float s = juce::jmin (box.getWidth(), box.getHeight()) / 18.0f;
        const auto px = [&] (float v) { return box.getX() + v * s; };
        const auto py = [&] (float v) { return box.getY() + v * s; };

        auto stroke = [&] (const juce::Path& path, float thickness)
        {
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (thickness * s,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        };

        juce::Path body;
        body.startNewSubPath (px (6.0f), py (2.2f));
        body.lineTo (px (12.0f), py (2.2f));
        body.lineTo (px (15.0f), py (15.8f));
        body.lineTo (px (3.0f), py (15.8f));
        body.closeSubPath();
        stroke (body, 1.6f);

        juce::Path arm;
        arm.startNewSubPath (px (9.0f), py (14.2f));
        arm.lineTo (px (12.1f), py (5.0f));
        stroke (arm, 1.5f);

        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (3.0f * s, 3.0f * s)
                           .withCentre ({ px (11.7f), py (6.6f) }));
    }

    void paintMonitorIcon (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
    {
        const float s = juce::jmin (box.getWidth(), box.getHeight()) / 18.0f;
        const auto px = [&] (float v) { return box.getX() + v * s; };
        const auto py = [&] (float v) { return box.getY() + v * s; };

        juce::Path band;
        band.startNewSubPath (px (2.9f), py (10.4f));
        band.cubicTo (px (2.9f), py (3.0f), px (15.1f), py (3.0f), px (15.1f), py (10.4f));
        g.setColour (colour);
        g.strokePath (band, juce::PathStrokeType (1.8f * s,
                                                  juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));

        g.fillRoundedRectangle (px (1.9f), py (9.5f), 3.3f * s, 5.6f * s, 1.2f * s);
        g.fillRoundedRectangle (px (12.8f), py (9.5f), 3.3f * s, 5.6f * s, 1.2f * s);
    }

    void paintHackIcon (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
    {
        const float s = juce::jmin (box.getWidth(), box.getHeight()) / 18.0f;
        const auto px = [&] (float v) { return box.getX() + v * s; };
        const auto py = [&] (float v) { return box.getY() + v * s; };

        juce::Path bolt;
        bolt.startNewSubPath (px (10.8f), py (1.6f));
        bolt.lineTo (px (3.6f), py (10.2f));
        bolt.lineTo (px (8.2f), py (10.2f));
        bolt.lineTo (px (6.9f), py (16.5f));
        bolt.lineTo (px (14.3f), py (7.6f));
        bolt.lineTo (px (9.6f), py (7.6f));
        bolt.closeSubPath();

        g.setColour (colour);
        g.fillPath (bolt);
    }

    void paintLyricsIcon (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
    {
        const float s = juce::jmin (box.getWidth(), box.getHeight()) / 18.0f;
        const auto px = [&] (float v) { return box.getX() + v * s; };
        const auto py = [&] (float v) { return box.getY() + v * s; };

        auto stroke = [&] (const juce::Path& path, float thickness)
        {
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (thickness * s,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        };

        juce::Path page;
        page.addRoundedRectangle (px (4.2f), py (2.2f), 9.6f * s, 13.6f * s, 1.8f * s);
        stroke (page, 1.6f);

        juce::Path lines;
        lines.startNewSubPath (px (6.6f), py (6.2f));
        lines.lineTo (px (11.4f), py (6.2f));
        lines.startNewSubPath (px (6.6f), py (9.0f));
        lines.lineTo (px (10.0f), py (9.0f));
        lines.startNewSubPath (px (6.6f), py (11.8f));
        lines.lineTo (px (11.4f), py (11.8f));
        stroke (lines, 1.5f);
    }

    void paintProjectIcon (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
    {
        const float s = juce::jmin (box.getWidth(), box.getHeight()) / 18.0f;
        const auto px = [&] (float v) { return box.getX() + v * s; };
        const auto py = [&] (float v) { return box.getY() + v * s; };

        juce::Path folder;
        folder.startNewSubPath (px (2.3f), py (5.1f));
        folder.lineTo (px (6.9f), py (5.1f));
        folder.lineTo (px (8.5f), py (6.9f));
        folder.lineTo (px (15.7f), py (6.9f));
        folder.lineTo (px (15.7f), py (14.9f));
        folder.lineTo (px (2.3f), py (14.9f));
        folder.closeSubPath();

        g.setColour (colour);
        g.strokePath (folder, juce::PathStrokeType (1.7f * s,
                                                    juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));
    }

    void paintExportIcon (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
    {
        const float s = juce::jmin (box.getWidth(), box.getHeight()) / 18.0f;
        const auto px = [&] (float v) { return box.getX() + v * s; };
        const auto py = [&] (float v) { return box.getY() + v * s; };

        auto stroke = [&] (const juce::Path& path, float thickness)
        {
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (thickness * s,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        };

        juce::Path tray;
        tray.startNewSubPath (px (2.8f), py (10.4f));
        tray.lineTo (px (2.8f), py (15.0f));
        tray.lineTo (px (15.2f), py (15.0f));
        tray.lineTo (px (15.2f), py (10.4f));
        stroke (tray, 1.7f);

        juce::Path arrow;
        arrow.startNewSubPath (px (9.0f), py (11.6f));
        arrow.lineTo (px (9.0f), py (2.9f));
        arrow.startNewSubPath (px (5.9f), py (6.0f));
        arrow.lineTo (px (9.0f), py (2.9f));
        arrow.lineTo (px (12.1f), py (6.0f));
        stroke (arrow, 1.8f);
    }
}

// ---------------------------------------------------------------------------
// ToolbarButton
// ---------------------------------------------------------------------------

ToolbarButton::ToolbarButton (const juce::String& textIn, Icon iconToUse)
    : text (textIn.toUpperCase()),
      icon (iconToUse)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ToolbarButton::setText (const juce::String& newText)
{
    const auto upper = newText.toUpperCase();

    if (upper != text)
    {
        text = upper;
        setSize (getPreferredWidth(), getHeight());
        repaint();
    }
}

void ToolbarButton::setToggled (bool on)
{
    if (toggled != on)
    {
        toggled = on;
        repaint();
    }
}

void ToolbarButton::setProgress (bool active, float progress)
{
    progress = juce::jlimit (0.0f, 1.0f, progress);

    if (progressActive != active || std::abs (progressValue - progress) > 0.001f)
    {
        progressActive = active;
        progressValue = progress;
        repaint();
    }
}

int ToolbarButton::getPreferredWidth() const
{
    if (icon != Icon::none)
        return toolbarStyle::iconButtonWidth;

    const auto f = theme::font (theme::Weight::medium, 10.5f, 0.07f);
    return (int) std::ceil (theme::textWidth (f, text)) + 26;
}

void ToolbarButton::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.75f);
    const bool hovered = hover && isEnabled();
    const bool down = pressed && isEnabled();
    const bool accentActive = toggled && ! toggledAccent.isTransparent();

    // Toggled command buttons use the low-saturation blue fill accent; hover
    // and pressed states use matching lighter/darker blue fills.
    const auto fill = accentActive ? (down ? toolbarStyle::toggledAccentDown
                                              : (hovered ? toolbarStyle::toggledAccentHover
                                                         : toolbarStyle::toggledAccent))
                                   : (down ? toolbarStyle::buttonFillDown
                                           : (hovered ? toolbarStyle::buttonFillHover
                                                      : (toggled ? toolbarStyle::buttonFillActive
                                                                 : toolbarStyle::buttonFill)));
    const auto border = accentActive ? toolbarStyle::buttonBorderActive
                                     : (toggled ? toolbarStyle::buttonBorderActive
                                                : (hovered ? toolbarStyle::buttonBorderHover
                                                           : toolbarStyle::buttonBorder));
    const auto textColour = accentActive ? toolbarStyle::toggledAccentIcon
                                         : ((hovered || down) ? toolbarStyle::buttonTextHover
                                                              : toolbarStyle::buttonText);
    const float fillAlpha = isEnabled() ? 1.0f : 0.42f;
    const float textAlpha = isEnabled() ? 1.0f : 0.62f;

    g.setColour (fill.withMultipliedAlpha (fillAlpha));
    g.fillRoundedRectangle (area, 8.0f);

    g.setColour (border.withMultipliedAlpha (fillAlpha));
    g.drawRoundedRectangle (area, 8.0f, toggled ? 1.8f : 1.2f);

    if (icon != Icon::none)
    {
        constexpr float iconSize = 18.0f;
        const juce::Rectangle<float> iconArea ((getWidth() - iconSize) * 0.5f,
                                               (getHeight() - iconSize) * 0.5f,
                                               iconSize, iconSize);
        const auto iconColour = textColour.withMultipliedAlpha (textAlpha);

        if (icon == Icon::gear)
            paintGearIcon (g, iconArea, iconColour);
        else if (icon == Icon::undo || icon == Icon::redo)
            paintCurvedArrowIcon (g, iconArea, iconColour, icon == Icon::undo);
        else if (icon == Icon::metronome)
            paintMetronomeIcon (g, iconArea, iconColour);
        else if (icon == Icon::monitor)
            paintMonitorIcon (g, iconArea, iconColour);
        else if (icon == Icon::hack)
            paintHackIcon (g, iconArea, iconColour);
        else if (icon == Icon::lyrics)
            paintLyricsIcon (g, iconArea, iconColour);
        else if (icon == Icon::project)
            paintProjectIcon (g, iconArea, iconColour);
        else if (icon == Icon::exportMix)
            paintExportIcon (g, iconArea, iconColour);

        if (progressActive)
        {
            const float barW = (float) getWidth() - 16.0f;
            const float barX = 8.0f;
            const float barY = (float) getHeight() - 3.6f;
            const float barH = 1.6f;

            g.setColour (iconColour.withAlpha (0.22f));
            g.fillRoundedRectangle (barX, barY, barW, barH, 0.8f);
            g.setColour (iconColour);
            g.fillRoundedRectangle (barX, barY, barW * progressValue, barH, 0.8f);
        }

        return;
    }

    theme::drawText (g, text, { 0.0f, 0.0f, (float) getWidth(), (float) getHeight() },
                     juce::Justification::centred,
                     theme::font (theme::Weight::medium, 10.5f, 0.07f),
                     textColour.withMultipliedAlpha (textAlpha));
}

void ToolbarButton::mouseDown (const juce::MouseEvent&)
{
    if (! isEnabled())
        return;

    pressed = true;
    repaint();
}

void ToolbarButton::mouseUp (const juce::MouseEvent& e)
{
    if (! isEnabled())
        return;

    const bool wasPressed = pressed;
    pressed = false;
    repaint();

    if (wasPressed && getLocalBounds().toFloat().contains (e.position) && onClick != nullptr)
        onClick();
}

// ---------------------------------------------------------------------------
// BpmControl
// ---------------------------------------------------------------------------

namespace
{
    constexpr float bpmMinimum = 30.0f;
    constexpr float bpmMaximum = 300.0f;
}

BpmControl::BpmControl()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("Metronome tempo: drag up/down, use the wheel "
                "or the -/+ buttons; double-click = 120 BPM");
}

void BpmControl::setBpm (float newBpm)
{
    newBpm = juce::jlimit (bpmMinimum, bpmMaximum, std::round (newBpm));

    if (std::abs (newBpm - bpm) > 0.001f)
    {
        bpm = newBpm;
        repaint();
    }
}

void BpmControl::setBpmInternal (float newBpm, bool notify)
{
    newBpm = juce::jlimit (bpmMinimum, bpmMaximum, std::round (newBpm));

    if (std::abs (newBpm - bpm) <= 0.001f)
        return;

    bpm = newBpm;
    repaint();

    if (notify && onBpmChanged != nullptr)
        onBpmChanged (bpm);
}

void BpmControl::adjust (float delta, bool notify)
{
    setBpmInternal (bpm + delta, notify);
}

BpmControl::Zone BpmControl::zoneAt (juce::Point<float> position) const noexcept
{
    const auto bounds = getLocalBounds().toFloat();
    const juce::Rectangle<float> minusArea (bounds.getX() + 1.0f, bounds.getY(), 26.0f, bounds.getHeight());
    const juce::Rectangle<float> plusArea (bounds.getRight() - 27.0f, bounds.getY(), 26.0f, bounds.getHeight());

    if (minusArea.contains (position))
        return Zone::minus;

    if (plusArea.contains (position))
        return Zone::plus;

    if (bounds.reduced (27.0f, 0.0f).contains (position))
        return Zone::value;

    return Zone::none;
}

void BpmControl::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto area = bounds.reduced (0.75f);
    const bool dark = skin3d::isDark();

    const juce::Rectangle<float> minusArea (bounds.getX() + 1.0f, bounds.getY(), 26.0f, bounds.getHeight());
    const juce::Rectangle<float> plusArea (bounds.getRight() - 27.0f, bounds.getY(), 26.0f, bounds.getHeight());
    const juce::Rectangle<float> valueArea (minusArea.getRight(), bounds.getY(),
                                            plusArea.getX() - minusArea.getRight(), bounds.getHeight());

    // Light-gray pill with dark-gray glyphs/text, matching the toolbar buttons.
    g.setColour (toolbarStyle::buttonFill);
    g.fillRoundedRectangle (area, 8.0f);

    if (minusDown || (hoverZone == Zone::minus && ! draggingValue))
    {
        g.setColour (juce::Colours::black.withAlpha (minusDown ? 0.14f : 0.08f));
        g.fillRoundedRectangle (minusArea.reduced (1.0f, 1.0f), 7.0f);
    }

    if (plusDown || (hoverZone == Zone::plus && ! draggingValue))
    {
        g.setColour (juce::Colours::black.withAlpha (plusDown ? 0.14f : 0.08f));
        g.fillRoundedRectangle (plusArea.reduced (1.0f, 1.0f), 7.0f);
    }

    const bool activeHover = hoverZone != Zone::none || draggingValue;
    g.setColour (draggingValue ? toolbarStyle::buttonBorderActive
                               : (activeHover ? toolbarStyle::buttonBorderHover
                                              : toolbarStyle::buttonBorder));
    g.drawRoundedRectangle (area, 8.0f, 1.2f);

    // − and + glyphs.
    const float cy = bounds.getCentreY();
    const float minusCx = minusArea.getCentreX();
    const float plusCx = plusArea.getCentreX();

    g.setColour ((minusDown || hoverZone == Zone::minus)
                     ? toolbarStyle::buttonTextHover
                     : toolbarStyle::buttonText);
    g.fillRect (minusCx - 4.0f, cy - 0.9f, 8.0f, 1.8f);

    g.setColour ((plusDown || hoverZone == Zone::plus)
                     ? toolbarStyle::buttonTextHover
                     : toolbarStyle::buttonText);
    g.fillRect (plusCx - 4.0f, cy - 0.9f, 8.0f, 1.8f);
    g.fillRect (plusCx - 0.9f, cy - 4.0f, 1.8f, 8.0f);

    // "120 BPM" centred in the middle segment.
    const auto numberFont = theme::font (theme::Weight::semibold, 11.5f, 0.03f);
    const auto unitFont = theme::font (theme::Weight::medium, 8.5f, 0.09f);
    const juce::String number = juce::String ((int) std::lround (bpm));
    const juce::String unit = "BPM";
    const float numberW = theme::textWidth (numberFont, number);
    const float unitW = theme::textWidth (unitFont, unit);
    const float gap = 4.0f;
    const float startX = valueArea.getCentreX() - (numberW + gap + unitW) * 0.5f;

    theme::drawText (g, number, { startX, 0.0f, numberW + 2.0f, bounds.getHeight() },
                     juce::Justification::centredLeft, numberFont,
                     toolbarStyle::buttonText);
    theme::drawText (g, unit, { startX + numberW + gap, 0.0f, unitW + 2.0f, bounds.getHeight() },
                     juce::Justification::centredLeft, unitFont,
                     toolbarStyle::buttonText.withAlpha (0.72f));
    juce::ignoreUnused (dark);
}

void BpmControl::mouseDown (const juce::MouseEvent& e)
{
    const auto zone = zoneAt (e.position);

    if (zone == Zone::minus)
    {
        minusDown = true;
        adjust (-1.0f, true);
    }
    else if (zone == Zone::plus)
    {
        plusDown = true;
        adjust (1.0f, true);
    }
    else if (zone == Zone::value)
    {
        draggingValue = true;
        dragStartY = e.position.y;
        dragStartBpm = bpm;
    }

    repaint();
}

void BpmControl::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingValue)
        return;

    const float pixelsPerBpm = e.mods.isShiftDown() ? 12.0f : 2.4f;
    setBpmInternal (dragStartBpm + (dragStartY - e.position.y) / pixelsPerBpm, true);
}

void BpmControl::mouseUp (const juce::MouseEvent&)
{
    draggingValue = false;
    minusDown = false;
    plusDown = false;
    repaint();
}

void BpmControl::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (zoneAt (e.position) == Zone::value)
        setBpmInternal (120.0f, true);
}

void BpmControl::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const float delta = std::abs (wheel.deltaY) > 0.0f ? wheel.deltaY : wheel.deltaX;

    if (std::abs (delta) <= 0.0f)
        return;

    const float step = e.mods.isShiftDown() ? 1.0f : 2.0f;
    adjust (delta > 0.0f ? step : -step, true);
}

void BpmControl::mouseMove (const juce::MouseEvent& e)
{
    const auto zone = zoneAt (e.position);

    if (zone != hoverZone)
    {
        hoverZone = zone;
        repaint();
    }
}

void BpmControl::mouseExit (const juce::MouseEvent&)
{
    if (hoverZone != Zone::none)
    {
        hoverZone = Zone::none;
        repaint();
    }
}

// ---------------------------------------------------------------------------
// Toolbar
// ---------------------------------------------------------------------------

Toolbar::Toolbar()
    : monitorButton ("Monitor", ToolbarButton::Icon::monitor),
      ampButton ("Hack", ToolbarButton::Icon::hack),
      projectButton ("Project", ToolbarButton::Icon::project),
      lyricsButton ("Lyrics", ToolbarButton::Icon::lyrics),
      exportButton ("Export", ToolbarButton::Icon::exportMix),
      settingsButton ("Settings", ToolbarButton::Icon::gear),
      undoButton ("Undo", ToolbarButton::Icon::undo),
      redoButton ("Redo", ToolbarButton::Icon::redo),
      mixABButton ("Mix A"),
      mixBypassButton ("Byp"),
      metronomeButton ("Metronome", ToolbarButton::Icon::metronome),
      metronomeVolumeKnob (juce::String(), toolbarStyle::controlAccent, 0.8f, false, false, 26.0f)
{
    for (auto* b : { &monitorButton, &ampButton, &projectButton, &lyricsButton, &exportButton,
                     &settingsButton, &undoButton, &redoButton, &mixABButton,
                     &mixBypassButton, &metronomeButton })
        addAndMakeVisible (*b);

    monitorButton.setTooltip ("Toggle input monitoring for armed tracks");
    mixABButton.setTooltip ("Mix A active - click to switch to Mix B (edits update the active slot; A/B are session snapshots)");
    mixBypassButton.setTooltip ("Bypass all mix processing (EQ, compressor, amp/FX, reverb and master chain); faders, pans, mutes/solos and clip gain stay active");
    ampButton.setTooltip ("Open the Hack panel for the selected channel");
    projectButton.setTooltip ("Open the project library panel");
    settingsButton.setTooltip ("Open the audio device and MIDI settings panel");
    lyricsButton.setTooltip ("Open the lyrics and notes side panel");
    exportButton.setTooltip ("Open the export panel (Mix / Stems)");
    metronomeButton.setTooltip ("Toggle the metronome on/off (C)");
    undoButton.setTooltip ("Undo last edit (Ctrl+Z)");
    redoButton.setTooltip ("Redo undone edit (Ctrl+Shift+Z / Ctrl+Y)");
    undoButton.setEnabled (false);
    redoButton.setEnabled (false);

    addAndMakeVisible (bpmControl);
    addAndMakeVisible (metronomeVolumeKnob);
    metronomeVolumeKnob.setLightSurface (true);
    metronomeVolumeKnob.setTooltip ("Metronome volume (0 to 100%): drag up/down, "
                                    "mouse wheel or double-click = 80%");
    metronomeVolumeKnob.setValueTipName ("Metronome volume");
    metronomeVolumeKnob.setValueFormatter ([] (float v) { return valueFormat::percent (v); });
    metronomeVolumeKnob.onValueChange = [this] (float v)
    {
        if (onMetronomeVolumeChanged != nullptr)
            onMetronomeVolumeChanged (v);
    };

    for (auto* b : { &monitorButton, &metronomeButton, &projectButton, &lyricsButton,
                     &ampButton, &exportButton, &settingsButton,
                     &mixABButton, &mixBypassButton })
        b->setToggledAccentColour (toolbarStyle::toggledAccent);

    monitorButton.setToggled (true);
    mixABButton.setToggled (true);

    monitorButton.onClick = [this]
    {
        if (onMonitorToggled != nullptr)
            onMonitorToggled();
    };

    projectButton.onClick = [this] { if (onChooseProject != nullptr) onChooseProject(); };
    lyricsButton.onClick = [this] { if (onLyricsToggled != nullptr) onLyricsToggled(); };
    ampButton.onClick = [this] { if (onAmpToggled != nullptr) onAmpToggled(); };
    exportButton.onClick = [this] { if (onExport != nullptr) onExport(); };
    settingsButton.onClick = [this] { if (onSettings != nullptr) onSettings(); };
    undoButton.onClick = [this] { if (onUndo != nullptr) onUndo(); };
    redoButton.onClick = [this] { if (onRedo != nullptr) onRedo(); };
    mixABButton.onClick = [this] { if (onMixABToggled != nullptr) onMixABToggled(); };
    mixBypassButton.onClick = [this] { if (onMixBypassToggled != nullptr) onMixBypassToggled(); };
    metronomeButton.onClick = [this] { if (onMetronomeToggled != nullptr) onMetronomeToggled(); };
    bpmControl.onBpmChanged = [this] (float bpm) { if (onBpmChanged != nullptr) onBpmChanged (bpm); };
}

void Toolbar::setLyricsPanelOpen (bool open)
{
    lyricsButton.setToggled (open);
}

void Toolbar::setSettingsPanelOpen (bool open)
{
    settingsButton.setToggled (open);
}

void Toolbar::setExportPanelOpen (bool open)
{
    exportButton.setToggled (open);
}

void Toolbar::setAmpPanelOpen (bool open)
{
    ampButton.setToggled (open);
}

void Toolbar::setUndoRedoEnabled (bool canUndo, bool canRedo)
{
    if (undoButton.isEnabled() != canUndo)
    {
        undoButton.setEnabled (canUndo);
        undoButton.repaint();
    }

    if (redoButton.isEnabled() != canRedo)
    {
        redoButton.setEnabled (canRedo);
        redoButton.repaint();
    }
}

void Toolbar::setProjectName (const juce::String& name)
{
    projectName = name.toUpperCase();
    repaint();
}

void Toolbar::setProjectPanelOpen (bool open)
{
    projectButton.setToggled (open);
}

void Toolbar::setStatus (const juce::String& text, juce::Colour colour)
{
    // Keep the dark-panel colour; paint() maps it for each toolbar surface.
    statusText = text;
    statusColour = colour;
    repaint();
}

void Toolbar::setMonitorOn (bool on)
{
    monitorButton.setToggled (on);
}

void Toolbar::setMixSlot (int slot)
{
    const int clamped = juce::jlimit (0, 1, slot);
    const bool isA = clamped == 0;
    mixABButton.setText (isA ? "Mix A" : "Mix B");
    mixABButton.setToggled (true);
    mixABButton.setTooltip (isA
                                ? "Mix A active - click to switch to Mix B (edits update the active slot; A/B are session snapshots)"
                                : "Mix B active - click to switch to Mix A (edits update the active slot; A/B are session snapshots)");

    if (getWidth() > 0)
        resized();

    repaint();
}

void Toolbar::setMixBypass (bool bypass)
{
    mixBypassButton.setToggled (bypass);
}

void Toolbar::setMetronomeOn (bool on)
{
    metronomeButton.setToggled (on);
}

void Toolbar::setBpm (float bpm)
{
    bpmControl.setBpm (bpm);
}

void Toolbar::setMetronomeVolume (float volume)
{
    metronomeVolumeKnob.setValue (juce::jlimit (0.0f, 1.0f, volume));
}

void Toolbar::setBeatIndicator (bool active, int beatIndexIn, float brightness)
{
    beatIndexIn = juce::jlimit (0, 3, beatIndexIn);
    brightness = juce::jlimit (0.0f, 1.0f, brightness);

    const bool changed = active != beatActive
                         || (active && (beatIndexIn != beatIndex
                                        || std::abs (brightness - beatBrightness) > 0.02f));

    if (! changed)
        return;

    beatActive = active;
    beatIndex = beatIndexIn;
    beatBrightness = active ? brightness : 0.0f;
    repaint (beatDotsArea);
}

void Toolbar::setExportState (bool active, float progress)
{
    exporting = active;
    exportProgress = juce::jlimit (0.0f, 1.0f, progress);
    exportButton.setProgress (active, exportProgress);

    if (active)
    {
        const auto message = "Exporting " + juce::String ((int) std::lround (exportProgress * 100.0f)) + "%";
        exportButton.setText (message);
        exportButton.setTooltip (message);
    }
    else
    {
        exportButton.setText ("Export");
        exportButton.setTooltip ("Open the export panel (Mix / Stems)");
    }

    resized();
    repaint();
}

void Toolbar::setCommandEnabled (bool projectEnabled, bool exportEnabled)
{
    projectButton.setEnabled (projectEnabled);
    exportButton.setEnabled (exportEnabled && ! exporting);
    projectButton.repaint();
    exportButton.repaint();
}

void Toolbar::resized()
{
    constexpr int sideMargin = 15; // aligns with the unit content edges (x = 15 .. 1585)
    constexpr int buttonGap = 8;
    const int h = 26;
    const int y = (getHeight() - h) / 2;
    int x = getWidth() - sideMargin;

    auto placeRightToLeft = [&] (ToolbarButton& button)
    {
        const int w = button.getPreferredWidth();
        x -= w;
        button.setBounds (x, y, w, h);
        x -= buttonGap;
    };

    // Panel group: SETTINGS, EXPORT, PROJECT, LYRICS, HACK (right to left).
    for (auto* b : { &settingsButton, &exportButton, &projectButton, &lyricsButton, &ampButton })
        placeRightToLeft (*b);

    // Subtle vertical separator before the panel icons, between HACK and REDO.
    panelSeparatorX = x;
    x -= buttonGap;

    // Undo/redo pair (right to left).
    placeRightToLeft (redoButton);
    placeRightToLeft (undoButton);

    // Metronome cluster: [MONITOR] [METRONOME] [volume knob] [beat dots] [- 120 BPM +].
    x -= 6;
    const int bpmW = (int) BpmControl::preferredWidth;
    x -= bpmW;
    bpmControl.setBounds (x, y, bpmW, h);
    x -= 8;

    const int dotsW = 4 * 6 + 3 * 5; // 39
    x -= dotsW;
    beatDotsArea = { x, y, dotsW, h };
    x -= 6;

    const int knobBox = 30;
    x -= knobBox;
    metronomeVolumeKnob.setBounds (x, (getHeight() - knobBox) / 2, knobBox, knobBox);
    x -= 4;

    const int metroW = metronomeButton.getPreferredWidth();
    x -= metroW;
    metronomeButton.setBounds (x, y, metroW, h);
    x -= 6;

    // Input monitoring toggle sits beside the metronome icon.
    const int monitorW = monitorButton.getPreferredWidth();
    x -= monitorW;
    monitorButton.setBounds (x, y, monitorW, h);

    // Mix A / Mix B / global Bypass group to the left of the monitor toggle.
    x -= 12;
    const int mixGap = 4;
    auto placeMixButton = [&] (ToolbarButton& button)
    {
        const int w = button.getPreferredWidth();
        x -= w;
        button.setBounds (x, y, w, h);
        x -= mixGap;
    };

    placeMixButton (mixBypassButton);
    placeMixButton (mixABButton);
}

void Toolbar::paint (juce::Graphics& g)
{
    const float H = (float) getHeight();
    namespace c = theme::colours;
    const bool dark = skin3d::isDark();
    float x = 15.0f; // aligns with the unit content left edge

    // Discreet vertical separator before the side-panel command icons.
    if (panelSeparatorX > 0)
    {
        g.setColour ((dark ? toolbarStyle::barTextLight : theme::light::ink).withAlpha (0.22f));
        g.fillRect ((float) panelSeparatorX, 7.0f, 1.0f, H - 14.0f);
    }

    // Project label + name.
    const auto labelFont = theme::font (theme::Weight::medium, 9.0f, 0.12f);
    const auto nameFont = theme::font (theme::Weight::semibold, 11.0f, 0.08f);
    const juce::String label = "PROJECT";
    const float labelW = theme::textWidth (labelFont, label);

    theme::drawText (g, label, { x, 0.0f, labelW + 4.0f, H },
                     juce::Justification::centredLeft, labelFont,
                     dark ? toolbarStyle::barTextLight : theme::light::muted);
    x += labelW + 10.0f;

    const juce::String nameUpper = projectName.toUpperCase();
    const float nameW = theme::textWidth (nameFont, nameUpper);
    theme::drawText (g, nameUpper, { x, 0.0f, nameW + 4.0f, H },
                     juce::Justification::centredLeft, nameFont,
                     dark ? toolbarStyle::barTextLight : theme::light::ink);
    x += nameW + 18.0f;

    // Status message (between the project block and the controls).
    int controlsLeft = getWidth();

    for (auto* comp : { (juce::Component*) &monitorButton, (juce::Component*) &ampButton,
                        (juce::Component*) &projectButton,
                        (juce::Component*) &lyricsButton,
                        (juce::Component*) &exportButton, (juce::Component*) &settingsButton,
                        (juce::Component*) &undoButton, (juce::Component*) &redoButton,
                        (juce::Component*) &mixABButton,
                        (juce::Component*) &mixBypassButton,
                        (juce::Component*) &metronomeButton,
                        (juce::Component*) &bpmControl, (juce::Component*) &metronomeVolumeKnob })
        if (comp->isVisible())
            controlsLeft = juce::jmin (controlsLeft, comp->getX());

    if (beatDotsArea.getWidth() > 0)
        controlsLeft = juce::jmin (controlsLeft, beatDotsArea.getX());

    const float statusW = (float) controlsLeft - 12.0f - x;

    if (statusText.isNotEmpty() && statusW > 30.0f)
    {
        auto shownColour = statusColour;

        if (! dark)
        {
            if (shownColour == c::mute)
                shownColour = theme::light::muted;
            else if (shownColour == c::text)
                shownColour = theme::light::ink;
            else
                shownColour = theme::accentOnLight (shownColour);
        }
        else if (shownColour == c::mute || shownColour == c::text)
        {
            shownColour = toolbarStyle::barTextLight;
        }

        g.setFont (theme::font (theme::Weight::medium, 10.0f, 0.05f));
        g.setColour (shownColour);
        g.drawText (statusText, juce::Rectangle<float> (x, 0.0f, statusW, H),
                    juce::Justification::centredLeft, true);
    }

    // Metronome beat dots (4/4, neutral gray tones: beat 1 brighter).
    if (beatDotsArea.getWidth() > 0)
    {
        const float cy = (float) beatDotsArea.getCentreY();
        const float x0 = (float) beatDotsArea.getX() + 3.0f;

        for (int i = 0; i < 4; ++i)
        {
            const juce::Point<float> centre (x0 + (float) i * 11.0f, cy);
            g.setColour (dark ? c::dim : theme::light::line.withAlpha (0.65f));
            g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (centre));

            if (beatActive && i == beatIndex && beatBrightness > 0.01f)
            {
                const juce::Colour lit = dark ? (i == 0 ? juce::Colour (0xfff2f2f2)
                                                         : juce::Colour (0xffc8c8c8))
                                              : (i == 0 ? juce::Colour (0xff2f2f2f)
                                                         : juce::Colour (0xff6e6e6e));

                if (beatBrightness > 0.35f)
                {
                    g.setColour (lit.withAlpha (0.22f * beatBrightness));
                    g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (centre));
                }

                g.setColour (lit.withAlpha (0.35f + 0.65f * beatBrightness));
                g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (centre));
            }
        }
    }
}

} // namespace tr256
