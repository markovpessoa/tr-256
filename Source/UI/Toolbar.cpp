#include "Toolbar.h"

#include <cmath>

#include "Skin3D.h"

namespace seis
{

// ---------------------------------------------------------------------------
// ToolbarButton
// ---------------------------------------------------------------------------

ToolbarButton::ToolbarButton (const juce::String& textIn, juce::Colour accentColour)
    : text (textIn.toUpperCase()), accent (accentColour)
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

int ToolbarButton::getPreferredWidth() const
{
    const auto f = theme::font (theme::Weight::medium, 10.5f, 0.07f);
    return (int) std::ceil (theme::textWidth (f, text)) + 26;
}

void ToolbarButton::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.75f);
    const float alpha = isEnabled() ? 1.0f : 0.38f;
    const bool dark = skin3d::isDark();
    const auto accentLight = theme::accentOnLight (accent);

    juce::Colour border = dark ? (toggled ? accent : theme::colours::stroke)
                               : (toggled ? accentLight : theme::light::line);
    juce::Colour textColour = dark ? (toggled ? accent : theme::colours::mute)
                                   : (toggled ? accentLight : theme::light::muted);

    if (isEnabled() && hover)
    {
        border = dark ? (toggled ? accent : theme::colours::mute)
                      : (toggled ? accentLight : theme::light::ink);
        textColour = dark ? (toggled ? accent : theme::colours::text)
                          : (toggled ? accentLight : theme::light::ink);
    }

    if (toggled)
    {
        g.setColour ((dark ? accent : accentLight).withAlpha (0.14f));
        g.fillRoundedRectangle (area, 8.0f);
    }
    else if (pressed && isEnabled())
    {
        g.setColour ((dark ? juce::Colours::white : juce::Colours::black).withAlpha (dark ? 0.05f : 0.07f));
        g.fillRoundedRectangle (area, 8.0f);
    }

    g.setColour (border.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (area, 8.0f, 1.2f);

    theme::drawText (g, text, { 0.0f, 0.0f, (float) getWidth(), (float) getHeight() },
                     juce::Justification::centred,
                     theme::font (theme::Weight::medium, 10.5f, 0.07f),
                     textColour.withMultipliedAlpha (alpha));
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
    namespace c = theme::colours;
    const bool dark = skin3d::isDark();

    const juce::Rectangle<float> minusArea (bounds.getX() + 1.0f, bounds.getY(), 26.0f, bounds.getHeight());
    const juce::Rectangle<float> plusArea (bounds.getRight() - 27.0f, bounds.getY(), 26.0f, bounds.getHeight());
    const juce::Rectangle<float> valueArea (minusArea.getRight(), bounds.getY(),
                                            plusArea.getX() - minusArea.getRight(), bounds.getHeight());

    // Pill body: dark inset on the Analog_01 skin, recessed light metal on Light.
    g.setColour (dark ? c::bg : theme::light::controlFill);
    g.fillRoundedRectangle (area, 8.0f);

    if (minusDown || (hoverZone == Zone::minus && ! draggingValue))
    {
        g.setColour ((dark ? juce::Colours::white : juce::Colours::black)
                         .withAlpha (dark ? (minusDown ? 0.10f : 0.06f) : (minusDown ? 0.13f : 0.06f)));
        g.fillRoundedRectangle (minusArea.reduced (1.0f, 1.0f), 7.0f);
    }

    if (plusDown || (hoverZone == Zone::plus && ! draggingValue))
    {
        g.setColour ((dark ? juce::Colours::white : juce::Colours::black)
                         .withAlpha (dark ? (plusDown ? 0.10f : 0.06f) : (plusDown ? 0.13f : 0.06f)));
        g.fillRoundedRectangle (plusArea.reduced (1.0f, 1.0f), 7.0f);
    }

    const bool activeHover = hoverZone != Zone::none || draggingValue;
    g.setColour (draggingValue ? (dark ? c::blue : theme::accentOnLight (c::blue))
                               : (dark ? (activeHover ? c::mute : c::stroke)
                                       : (activeHover ? theme::light::ink : theme::light::line)));
    g.drawRoundedRectangle (area, 8.0f, 1.2f);

    // − and + glyphs.
    const float cy = bounds.getCentreY();
    const float minusCx = minusArea.getCentreX();
    const float plusCx = plusArea.getCentreX();

    g.setColour ((minusDown || hoverZone == Zone::minus)
                     ? (dark ? c::text : theme::light::ink)
                     : (dark ? c::mute : theme::light::muted));
    g.fillRect (minusCx - 4.0f, cy - 0.9f, 8.0f, 1.8f);

    g.setColour ((plusDown || hoverZone == Zone::plus)
                     ? (dark ? c::text : theme::light::ink)
                     : (dark ? c::mute : theme::light::muted));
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
                     dark ? c::text : theme::light::ink);
    theme::drawText (g, unit, { startX + numberW + gap, 0.0f, unitW + 2.0f, bounds.getHeight() },
                     juce::Justification::centredLeft, unitFont,
                     dark ? c::mute : theme::light::muted);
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
    : monitorButton ("Monitor", theme::colours::blue),
      projectButton ("Project", theme::colours::blue),
      lyricsButton ("Lyrics", theme::colours::orange),
      exportButton ("Export", theme::colours::blue),
      audioButton ("Audio", theme::colours::blue),
      skinButton ("Skin: Light", theme::colours::orange),
      undoButton ("Undo", theme::colours::blue),
      redoButton ("Redo", theme::colours::blue),
      metronomeButton ("Metronome", theme::colours::green),
      metronomeVolumeKnob (juce::String(), theme::colours::green, 0.8f, false, false, 26.0f)
{
    for (auto* b : { &monitorButton, &projectButton, &lyricsButton, &exportButton,
                     &audioButton, &skinButton, &undoButton, &redoButton, &metronomeButton })
        addAndMakeVisible (*b);

    skinButton.setTooltip ("Switch interface skin (Light / Analog_01)");
    lyricsButton.setTooltip ("Open the lyrics and notes side panel");
    undoButton.setTooltip ("Undo last edit (Ctrl+Z)");
    redoButton.setTooltip ("Redo undone edit (Ctrl+Shift+Z / Ctrl+Y)");
    undoButton.setEnabled (false);
    redoButton.setEnabled (false);

    addAndMakeVisible (bpmControl);
    addAndMakeVisible (metronomeVolumeKnob);
    metronomeVolumeKnob.setLightSurface (true);
    metronomeVolumeKnob.setTooltip ("Metronome volume (0 to 100%): drag up/down, "
                                    "mouse wheel or double-click = 80%");
    metronomeVolumeKnob.onValueChange = [this] (float v)
    {
        if (onMetronomeVolumeChanged != nullptr)
            onMetronomeVolumeChanged (v);
    };

    monitorButton.setToggled (true);

    monitorButton.onClick = [this]
    {
        if (onMonitorToggled != nullptr)
            onMonitorToggled();
    };

    projectButton.onClick = [this] { if (onChooseProject != nullptr) onChooseProject(); };
    lyricsButton.onClick = [this] { if (onLyricsToggled != nullptr) onLyricsToggled(); };
    exportButton.onClick = [this] { if (onExport != nullptr) onExport(); };
    audioButton.onClick = [this] { if (onAudioSettings != nullptr) onAudioSettings(); };
    skinButton.onClick = [this] { if (onSkinToggled != nullptr) onSkinToggled(); };
    undoButton.onClick = [this] { if (onUndo != nullptr) onUndo(); };
    redoButton.onClick = [this] { if (onRedo != nullptr) onRedo(); };
    metronomeButton.onClick = [this] { if (onMetronomeToggled != nullptr) onMetronomeToggled(); };
    bpmControl.onBpmChanged = [this] (float bpm) { if (onBpmChanged != nullptr) onBpmChanged (bpm); };
}

void Toolbar::setSkinName (const juce::String& name)
{
    skinButton.setText ("Skin: " + name);
    resized();
    repaint();
}

void Toolbar::setLyricsPanelOpen (bool open)
{
    lyricsButton.setToggled (open);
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
    // Keep the dark-panel colour; paint() maps it on the light toolbar.
    statusText = text;
    statusColour = colour;
    repaint();
}

void Toolbar::setMonitorOn (bool on)
{
    monitorButton.setToggled (on);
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

    if (active)
        exportButton.setText ("Exporting " + juce::String ((int) std::lround (exportProgress * 100.0f)) + "%");
    else
        exportButton.setText ("Export");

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
    const int h = 26;
    const int y = (getHeight() - h) / 2;
    int x = getWidth() - sideMargin;

    // Right group: AUDIO, EXPORT, PROJECT, LYRICS, MONITOR, SKIN, REDO, UNDO
    // (right to left).
    ToolbarButton* order[8] = { &audioButton, &exportButton, &projectButton,
                                &lyricsButton, &monitorButton, &skinButton,
                                &redoButton, &undoButton };

    for (auto* b : order)
    {
        const int w = b->getPreferredWidth();
        x -= w;
        b->setBounds (x, y, w, h);
        x -= 8;
    }

    // Metronome cluster: METRONOME [volume knob] [beat dots] [− 120 BPM +].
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
}

void Toolbar::paint (juce::Graphics& g)
{
    const float H = (float) getHeight();
    namespace c = theme::colours;
    const bool dark = skin3d::isDark();
    float x = 15.0f; // aligns with the unit content left edge

    // Project label + name.
    const auto labelFont = theme::font (theme::Weight::medium, 9.0f, 0.12f);
    const auto nameFont = theme::font (theme::Weight::semibold, 11.0f, 0.08f);
    const juce::String label = "PROJECT";
    const float labelW = theme::textWidth (labelFont, label);

    theme::drawText (g, label, { x, 0.0f, labelW + 4.0f, H },
                     juce::Justification::centredLeft, labelFont,
                     dark ? c::mute : theme::light::muted);
    x += labelW + 10.0f;

    const juce::String nameUpper = projectName.toUpperCase();
    const float nameW = theme::textWidth (nameFont, nameUpper);
    theme::drawText (g, nameUpper, { x, 0.0f, nameW + 4.0f, H },
                     juce::Justification::centredLeft, nameFont,
                     dark ? c::text : theme::light::ink);
    x += nameW + 18.0f;

    // Status message (between the project block and the controls).
    int controlsLeft = getWidth();

    for (auto* comp : { (juce::Component*) &monitorButton, (juce::Component*) &projectButton,
                        (juce::Component*) &lyricsButton,
                        (juce::Component*) &exportButton, (juce::Component*) &audioButton,
                        (juce::Component*) &skinButton, (juce::Component*) &undoButton,
                        (juce::Component*) &redoButton, (juce::Component*) &metronomeButton,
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

        g.setFont (theme::font (theme::Weight::medium, 10.0f, 0.05f));
        g.setColour (shownColour);
        g.drawText (statusText, juce::Rectangle<float> (x, 0.0f, statusW, H),
                    juce::Justification::centredLeft, true);
    }

    // Metronome beat dots (4/4: beat 1 in coral, beats 2-4 in green).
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
                const juce::Colour lit = dark ? (i == 0 ? c::coral : c::green)
                                              : theme::accentOnLight (i == 0 ? c::coral : c::green);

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

} // namespace seis
