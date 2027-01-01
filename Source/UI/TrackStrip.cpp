#include "TrackStrip.h"

#include <array>
#include <cmath>
#include <functional>
#include <utility>

#include "Skin3D.h"

namespace tr256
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

    /** One predefined colour swatch inside the channel colour palette. */
    class ChannelColourSwatch final : public juce::Component,
                                      public juce::SettableTooltipClient
    {
    public:
        ChannelColourSwatch (int colourIndexToUse, bool isSelected)
            : colourIndex (colourIndexToUse), selected (isSelected)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip (juce::String (skin3d::channelColourNameForIndex (colourIndex)));
        }

        std::function<void()> onClick;

        void paint (juce::Graphics& g) override
        {
            const auto bounds = getLocalBounds().toFloat().reduced (1.5f);
            const auto colour = skin3d::channelColourForIndex (colourIndex);
            const auto cream = theme::light::cream;

            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (bounds.translated (0.0f, 1.0f), 6.0f);
            g.setColour (colour);
            g.fillRoundedRectangle (bounds, 6.0f);

            if (selected)
            {
                g.setColour (cream);
                g.drawRoundedRectangle (bounds.reduced (0.75f), 5.5f, 2.0f);

                juce::Path tick;
                tick.startNewSubPath (bounds.getX() + 5.5f, bounds.getCentreY());
                tick.lineTo (bounds.getX() + 9.0f, bounds.getBottom() - 6.0f);
                tick.lineTo (bounds.getRight() - 5.5f, bounds.getY() + 6.0f);
                g.setColour (colour.getPerceivedBrightness() > 0.34f
                                 ? juce::Colour (0xff15171b) : cream);
                g.strokePath (tick, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));
            }
            else if (hover)
            {
                g.setColour (cream.withAlpha (0.80f));
                g.drawRoundedRectangle (bounds.reduced (0.5f), 5.5f, 1.5f);
            }
            else
            {
                g.setColour (juce::Colours::black.withAlpha (0.30f));
                g.drawRoundedRectangle (bounds, 6.0f, 1.0f);
            }
        }

        void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition())
                && onClick != nullptr)
                onClick();
        }

    private:
        int colourIndex;
        bool selected;
        bool hover { false };
    };

    /** Six-column popup grid with the 12 predefined channel colours. */
    class ChannelColourPalette final : public juce::Component
    {
    public:
        ChannelColourPalette (int channelIndex, int currentColour,
                              std::function<void (int)> onPick,
                              std::function<void()> onDismissedCallback)
            : onDismissed (std::move (onDismissedCallback))
        {
            setOpaque (false);

            constexpr int columns = 6;
            constexpr int swatchSize = 28;
            constexpr int gap = 6;
            constexpr int padding = 12;
            constexpr int titleHeight = 16;
            constexpr int titleGap = 8;
            const int gridTop = padding + titleHeight + titleGap;
            const int width = padding * 2 + columns * swatchSize + (columns - 1) * gap;
            const int rows = (numChannelColours + columns - 1) / columns;
            const int height = gridTop + rows * swatchSize + (rows - 1) * gap + padding;

            setSize (width, height);
            titleArea = { (float) padding, (float) padding,
                          (float) (width - padding * 2), (float) titleHeight };
            title = "CHANNEL " + juce::String (channelIndex + 1) + " COLOUR";

            for (int i = 0; i < numChannelColours; ++i)
            {
                auto swatch = std::make_unique<ChannelColourSwatch> (i, i == currentColour);
                swatch->onClick = [this, i, onPick]
                {
                    if (onPick != nullptr)
                        onPick (i);

                    if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                        box->dismiss();
                };

                addAndMakeVisible (*swatch);
                const int col = i % columns;
                const int row = i / columns;
                swatch->setBounds (padding + col * (swatchSize + gap),
                                   gridTop + row * (swatchSize + gap),
                                   swatchSize, swatchSize);
                swatches[(size_t) i] = std::move (swatch);
            }
        }

        ~ChannelColourPalette() override
        {
            // The call-out owns this content component and deletes it once the
            // modal palette closes (pick, click outside or Esc). Restore the
            // main window keyboard focus so shortcuts keep working.
            if (onDismissed != nullptr)
                onDismissed();
        }

        void paint (juce::Graphics& g) override
        {
            theme::drawText (g, title, titleArea,
                             juce::Justification::centredLeft,
                             theme::font (theme::Weight::semibold, 9.5f, 0.12f),
                             theme::light::cream.withAlpha (0.74f));
        }

    private:
        std::array<std::unique_ptr<ChannelColourSwatch>,
                   (size_t) numChannelColours> swatches;
        juce::Rectangle<float> titleArea;
        juce::String title;
        std::function<void()> onDismissed;
    };
} // namespace

/** Small clickable coloured square with the channel number (the TrackStrip
    number badge). Clicking opens the 12-colour predefined palette. */
class ChannelColourBadge final : public juce::Component,
                                 public juce::SettableTooltipClient
{
public:
    explicit ChannelColourBadge (int channelIndex)
        : channel (channelIndex)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        updateTooltip();
    }

    void setColourIndex (int newIndex)
    {
        newIndex = juce::jlimit (0, numChannelColours - 1, newIndex);

        if (colourIndex != newIndex)
        {
            colourIndex = newIndex;
            updateTooltip();
            repaint();
        }
    }

    int getColourIndex() const noexcept { return colourIndex; }

    std::function<void (int)> onColourSelected;
    std::function<void()> onPaletteDismissed;
    std::function<void()> onShiftClick;

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        const auto colour = skin3d::channelColourForIndex (colourIndex);
        const auto cream = theme::light::cream;

        g.setColour (colour);
        g.fillRoundedRectangle (area, 4.5f);

        if (hover)
        {
            g.setColour (cream.withAlpha (0.85f));
            g.drawRoundedRectangle (area, 4.5f, 1.2f);
        }

        const auto numberColour = colour.getPerceivedBrightness() > 0.34f
                                      ? juce::Colour (0xff15171b)
                                      : cream;
        theme::drawText (g, juce::String (channel + 1), area,
                         juce::Justification::centred,
                         theme::font (theme::Weight::semibold, 10.8f, 0.0f),
                         numberColour);
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isShiftDown() && e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu())
        {
            shiftClick = true;

            if (onShiftClick != nullptr)
                onShiftClick();

            return;
        }

        shiftClick = false;
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (shiftClick)
        {
            shiftClick = false;
            return;
        }

        if (! e.mouseWasClicked() || e.mouseWasDraggedSinceMouseDown())
            return;

        if (getLocalBounds().contains (e.getPosition()))
            openPalette();
    }

private:
    void updateTooltip()
    {
        setTooltip ("Channel colour: "
                    + juce::String (skin3d::channelColourNameForIndex (colourIndex))
                    + " - click to choose from 12 colours");
    }

    void openPalette()
    {
        juce::Component::SafePointer<ChannelColourBadge> safe (this);
        auto palette = std::make_unique<ChannelColourPalette> (
            channel, colourIndex,
            [safe] (int newColour)
            {
                if (safe != nullptr && safe->onColourSelected != nullptr)
                    safe->onColourSelected (newColour);
            },
            [safe]
            {
                if (safe != nullptr && safe->onPaletteDismissed != nullptr)
                    safe->onPaletteDismissed();
            });

        juce::CallOutBox::launchAsynchronously (std::move (palette), *this, nullptr);
    }

    int channel;
    int colourIndex { 0 };
    bool hover { false };
    bool shiftClick { false };
};

/** Tiny left/right arrow button placed right below the channel name recess:
    moves that channel one position by swapping it with its neighbour. */
class ChannelMoveButton final : public juce::Component,
                                public juce::SettableTooltipClient
{
public:
    explicit ChannelMoveButton (int moveDirection)
        : direction (moveDirection < 0 ? -1 : 1)
    {
        setTooltip (direction < 0
                        ? "Move channel left (swap with the channel on the left)"
                        : "Move channel right (swap with the channel on the right)");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setCanMove (bool shouldAllow)
    {
        if (canMove != shouldAllow)
        {
            canMove = shouldAllow;
            pressed = false;
            setMouseCursor (canMove ? juce::MouseCursor::PointingHandCursor
                                    : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    std::function<void()> onClick;

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        const auto cream = theme::light::cream;
        const bool hot = canMove && hover;

        g.setColour (juce::Colours::black.withAlpha (canMove ? (pressed && hot ? 0.46f : 0.30f)
                                                             : 0.16f));
        g.fillRoundedRectangle (area, 4.0f);

        g.setColour (cream.withAlpha (canMove ? (hot ? 0.80f : 0.42f) : 0.16f));
        g.drawRoundedRectangle (area, 4.0f, 1.0f);

        const float cx = area.getCentreX();
        const float cy = area.getCentreY();
        const float s = 3.6f;
        juce::Path arrow;

        if (direction < 0)
        {
            arrow.startNewSubPath (cx + s * 0.65f, cy - s);
            arrow.lineTo (cx - s * 0.55f, cy);
            arrow.lineTo (cx + s * 0.65f, cy + s);
        }
        else
        {
            arrow.startNewSubPath (cx - s * 0.65f, cy - s);
            arrow.lineTo (cx + s * 0.55f, cy);
            arrow.lineTo (cx - s * 0.65f, cy + s);
        }

        arrow.closeSubPath();
        g.setColour (cream.withAlpha (canMove ? (hot ? 0.98f : 0.84f) : 0.26f));
        g.fillPath (arrow);
    }

    void mouseEnter (const juce::MouseEvent&) override
    {
        if (canMove)
        {
            hover = true;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hover = false;
        pressed = false;
        repaint();
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        if (! canMove)
            return;

        pressed = true;
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! canMove)
            return;

        const bool wasPressed = pressed;
        pressed = false;
        repaint();

        if (wasPressed && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
            onClick();
    }

private:
    int direction { 1 };
    bool canMove { true };
    bool hover { false };
    bool pressed { false };
};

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

    inputKnob.setValueFormatter ([] (float v) { return valueFormat::gainDb (inputGainForKnob (v)); });
    hpKnob.setValueFormatter ([] (float v)
    {
        return v <= 0.0005f ? juce::String ("Off")
                            : valueFormat::hz (highPassHzForKnob (v));
    });
    highKnob.setValueFormatter ([] (float v) { return valueFormat::signedDb (eqDbForKnob (v)); });
    midKnob.setValueFormatter ([] (float v) { return valueFormat::signedDb (eqDbForKnob (v)); });
    lowKnob.setValueFormatter ([] (float v) { return valueFormat::signedDb (eqDbForKnob (v)); });
    compKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::signedDb (compressorThresholdDbForKnob (v));
    });
    reverbKnob.setValueFormatter ([] (float v) { return valueFormat::percent (v); });
    panKnob.setValueFormatter ([] (float v) { return valueFormat::pan (v); });

    inputKnob.onValueChange = [this] (float v) { setControlFromUi (Control::inputGain, v); };
    hpKnob.onValueChange = [this] (float v) { setControlFromUi (Control::highPass, v); };
    highKnob.onValueChange = [this] (float v) { setControlFromUi (Control::eqHigh, v); };
    midKnob.onValueChange = [this] (float v) { setControlFromUi (Control::eqMid, v); };
    lowKnob.onValueChange = [this] (float v) { setControlFromUi (Control::eqLow, v); };
    compKnob.onValueChange = [this] (float v) { setControlFromUi (Control::compAmount, v); };
    reverbKnob.onValueChange = [this] (float v) { setControlFromUi (Control::reverbSend, v); };
    panKnob.onValueChange = [this] (float v) { setControlFromUi (Control::pan, v); };
    fader.onValueChange = [this] (float v) { setControlFromUi (Control::fader, v); };

    armButton.onClick = [this]
    {
        setToggleFromUi (ToggleControl::rec, armButton.isToggled());
    };

    muteButton.onClick = [this]
    {
        setToggleFromUi (ToggleControl::mute, muteButton.isToggled());
    };

    soloButton.onClick = [this]
    {
        setToggleFromUi (ToggleControl::solo, soloButton.isToggled());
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

    nameLabel.onShiftClick = [this]
    {
        if (onSelectionToggled != nullptr)
            onSelectionToggled (index);
    };

    inputBadge.onShiftClick = [this]
    {
        if (onSelectionToggled != nullptr)
            onSelectionToggled (index);
    };

    colourBadge = std::make_unique<ChannelColourBadge> (index);
    colourBadge->onShiftClick = [this]
    {
        if (onSelectionToggled != nullptr)
            onSelectionToggled (index);
    };
    colourBadge->onColourSelected = [this] (int colourIndex)
    {
        auto& colour = params.tracks[(size_t) index].channelColour;

        if (colour.load (std::memory_order_relaxed) == colourIndex)
            return;

        colour.store (colourIndex, std::memory_order_relaxed);
        colourBadge->setColourIndex (colourIndex);
        repaint();
        notifyChanged();
    };
    colourBadge->onPaletteDismissed = [this]
    {
        if (onEditFinished != nullptr)
            onEditFinished();
    };
    addAndMakeVisible (*colourBadge);

    moveLeftButton = std::make_unique<ChannelMoveButton> (-1);
    moveRightButton = std::make_unique<ChannelMoveButton> (1);
    moveLeftButton->setCanMove (index > 0);
    moveRightButton->setCanMove (index < numTracks - 1);
    moveLeftButton->onClick = [this]
    {
        if (onMoveRequested != nullptr)
            onMoveRequested (index, -1);
    };
    moveRightButton->onClick = [this]
    {
        if (onMoveRequested != nullptr)
            onMoveRequested (index, 1);
    };
    addAndMakeVisible (*moveLeftButton);
    addAndMakeVisible (*moveRightButton);

    juce::ignoreUnused (tp);
    applySkin();
    syncFromParameters();
}

TrackStrip::~TrackStrip() = default;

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

float TrackStrip::getControlValue (Control control) const noexcept
{
    const auto& track = params.tracks[(size_t) index];

    switch (control)
    {
        case Control::inputGain:  return track.inputGain.load (std::memory_order_relaxed);
        case Control::highPass:   return track.highPass.load (std::memory_order_relaxed);
        case Control::eqHigh:     return track.eqHigh.load (std::memory_order_relaxed);
        case Control::eqMid:      return track.eqMid.load (std::memory_order_relaxed);
        case Control::eqLow:      return track.eqLow.load (std::memory_order_relaxed);
        case Control::compAmount: return track.compAmount.load (std::memory_order_relaxed);
        case Control::reverbSend: return track.reverbSend.load (std::memory_order_relaxed);
        case Control::pan:        return track.pan.load (std::memory_order_relaxed);
        case Control::fader:      return track.fader.load (std::memory_order_relaxed);
    }

    return 0.0f;
}

void TrackStrip::setControlFromUi (Control control, float value)
{
    const float previous = getControlValue (control);
    const float clamped = juce::jlimit (0.0f, 1.0f, value);
    setControlValue (control, clamped);

    if (onControlChanged != nullptr)
        onControlChanged (index, control, clamped - previous);
    else
        notifyChanged();
}

void TrackStrip::applyLinkedControl (Control control, float value)
{
    setControlValue (control, juce::jlimit (0.0f, 1.0f, value));
}

void TrackStrip::setToggleFromUi (ToggleControl toggle, bool state)
{
    setToggleValue (toggle, state);

    if (onToggleLinkChanged != nullptr)
        onToggleLinkChanged (index, toggle, state);
    else
        notifyToggled();
}

void TrackStrip::applyLinkedToggle (ToggleControl toggle, bool state)
{
    setToggleValue (toggle, state);
}

void TrackStrip::setToggleValue (ToggleControl toggle, bool state)
{
    auto& track = params.tracks[(size_t) index];

    switch (toggle)
    {
        case ToggleControl::rec:
            track.setArmed (state);
            armButton.setToggled (state);
            break;

        case ToggleControl::mute:
            track.mute.store (state, std::memory_order_relaxed);
            muteButton.setToggled (state);
            break;

        case ToggleControl::solo:
            track.solo.store (state, std::memory_order_relaxed);
            soloButton.setToggled (state);
            break;
    }
}

void TrackStrip::setControlValue (Control control, float value)
{
    auto& track = params.tracks[(size_t) index];

    switch (control)
    {
        case Control::inputGain:
            track.inputGain.store (value, std::memory_order_relaxed);
            inputKnob.setValue (value);
            break;

        case Control::highPass:
            track.highPass.store (value, std::memory_order_relaxed);
            hpKnob.setValue (value);
            break;

        case Control::eqHigh:
            track.eqHigh.store (value, std::memory_order_relaxed);
            highKnob.setValue (value);
            break;

        case Control::eqMid:
            track.eqMid.store (value, std::memory_order_relaxed);
            midKnob.setValue (value);
            break;

        case Control::eqLow:
            track.eqLow.store (value, std::memory_order_relaxed);
            lowKnob.setValue (value);
            break;

        case Control::compAmount:
            track.compAmount.store (value, std::memory_order_relaxed);
            compKnob.setValue (value);
            break;

        case Control::reverbSend:
            track.reverbSend.store (value, std::memory_order_relaxed);
            reverbKnob.setValue (value);
            break;

        case Control::pan:
            track.pan.store (value, std::memory_order_relaxed);
            panKnob.setValue (value);
            break;

        case Control::fader:
            track.fader.store (value, std::memory_order_relaxed);
            fader.setValue (value);
            break;
    }
}

void TrackStrip::setSelected (bool shouldSelect)
{
    if (selected == shouldSelect)
        return;

    selected = shouldSelect;
    repaint();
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

    if (colourBadge != nullptr)
        colourBadge->setColourIndex (s.channelColour);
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

    const int channel = index % tracksPerBank;

    for (const auto& slot : knobSlots)
        placeKnob (*slot.first, skin3d::channelKnobCenter (skin, channel, slot.second),
                   channel, slot.second);

    // Fader / meter / arm-mute-solo area below the baked PAN label. The
    // exported cap bitmap is centred on the measured groove column of the
    // faceplate (fader hit area y=698.44..915.91). When ui_layout.svg
    // provides fader-path-chN, the cap centre follows the box's X centre and
    // its top/bottom Y limits.
    const auto capLayout = skin3d::faderCapLayout (skin);
    const float trackLocalX = skin3d::channelFaderCenterX (skin, channel)
                              - (float) getX();
    const float faderTop = skin3d::channelFaderTopCanvasY - (float) getY();
    const float faderH = skin3d::channelFaderBottomCanvasY - skin3d::channelFaderTopCanvasY;
    skin3d::FaderTrackLayout svgTrack;

    if (skin3d::svgFaderTrack (skin, false, channel, svgTrack))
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
    const float meterCenterX = skin3d::channelMeterCenterX (skin, channel)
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
        const float btnX = skin3d::channelButtonCenterX (skin, channel)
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
    // (export_ui/ui_layout.svg track-name-1..6, matching the background).
    // The left gutter holds the channel number; the badge keeps 7 px from the
    // recess's right edge.
    const auto nameBox = skin3d::trackNameBounds (channel);
    const float winX = (float) nameBox.getX() - (float) getX();
    const float winY = (float) nameBox.getY() - (float) getY();
    const float winW = (float) nameBox.getWidth();
    const float winH = (float) nameBox.getHeight();
    nameDisplayArea = { winX, winY, winW, winH };
    constexpr float numberBadgeSize = 18.0f;
    constexpr float numberBadgeInset = 5.0f;
    const float labelX = winX + numberBadgeInset + numberBadgeSize + 5.0f;
    const float badgeW = InputBadge::preferredWidth();
    const float badgeH = 18.0f;
    const float badgeX = winX + winW - 7.0f - badgeW;

    nameLabel.setBounds (toRect (labelX, winY, juce::jmax (20.0f, badgeX - 4.0f - labelX), winH));
    inputBadge.setBounds (toRect (badgeX, winY + (winH - badgeH) * 0.5f, badgeW, badgeH));

    // Channel move arrows right below the name/source display, centred on it
    // and sitting in the gap above the INPUT/HPF knobs.
    const float arrowW = 22.0f;
    const float arrowH = 13.0f;
    const float arrowGap = 48.0f;
    const float arrowY = winY + winH + 7.0f;
    const float arrowCentre = winX + winW * 0.5f;

    if (moveLeftButton != nullptr)
        moveLeftButton->setBounds (toRect (arrowCentre - arrowGap * 0.5f - arrowW,
                                           arrowY, arrowW, arrowH));

    if (moveRightButton != nullptr)
        moveRightButton->setBounds (toRect (arrowCentre + arrowGap * 0.5f,
                                            arrowY, arrowW, arrowH));

    const juce::Rectangle<float> badgeLocal (winX + numberBadgeInset,
                                             winY + (winH - numberBadgeSize) * 0.5f,
                                             numberBadgeSize, numberBadgeSize);
    badgeArea = badgeLocal;

    if (colourBadge != nullptr)
        colourBadge->setBounds (toRect (badgeLocal.getX(), badgeLocal.getY(),
                                        badgeLocal.getWidth(), badgeLocal.getHeight()));

    headLineY = 0.0f;
}

void TrackStrip::paint (juce::Graphics& g)
{
    // The channel number/colour badge is now a live child component
    // (ChannelColourBadge), so it can be clicked to open the 12-colour palette.
    // Selected channels get a yellow frame around the name display; Shift+click
    // on that display toggles selection and links their faders/knobs.
    if (! selected || nameDisplayArea.isEmpty())
        return;

    g.setColour (juce::Colour (0xffffd84a));
    g.drawRoundedRectangle (nameDisplayArea.reduced (0.5f), 6.0f, 1.75f);
}

void TrackStrip::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isShiftDown() && e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu()
        && nameDisplayArea.contains (e.position))
    {
        if (onSelectionToggled != nullptr)
            onSelectionToggled (index);
    }
}

} // namespace tr256
