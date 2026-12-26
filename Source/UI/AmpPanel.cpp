#include "AmpPanel.h"

#include <cmath>

#include "Audio/AmpSim.h"
#include "Skin3D.h"

namespace seis
{

namespace
{
    constexpr int sidePadding = 28;
    constexpr float closeMinX = (float) (AmpPanel::preferredWidth - 34 - 30);

    const char* ampDescriptionForModel (int model)
    {
        switch (model)
        {
            case 0: return "Low-gain, glassy cleans. Push GAIN for light tube breakup.";
            case 1: return "Classic crunch with a gently scooped midrange.";
            case 2: return "High-gain lead with tight saturation and fast attack.";
            case 3: return "Round bass head with a darker cabinet roll-off.";
            default: return "Choose an amp type above.";
        }
    }

    juce::Colour ampAccentColour()
    {
        return skin3d::isDark() ? theme::dark::displayGreen : theme::colours::orange;
    }
}

AmpPanel::AmpPanel (Parameters& parameters)
    : params (parameters),
      closeButton ("X", theme::light::cream),
      gainKnob ("Gain", theme::light::cream, 0.45f, false, true, 42.0f),
      bassKnob ("Bass", theme::light::cream, 0.5f, false, true, 42.0f),
      midKnob ("Mid", theme::light::cream, 0.5f, false, true, 42.0f),
      trebleKnob ("Treble", theme::light::cream, 0.5f, false, true, 42.0f),
      presenceKnob ("Presence", theme::light::cream, 0.5f, false, true, 42.0f),
      masterKnob ("Master", theme::light::cream, 0.6f, false, true, 42.0f),
      in1Button ("IN 1", theme::colours::green),
      in2Button ("IN 2", theme::colours::green),
      cabButton ("CAB", theme::colours::orange),
      bypassButton ("BYPASS", theme::colours::coral)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);

    addAndMakeVisible (closeButton);
    closeButton.setWarmNeutralStyle (true);
    closeButton.setTooltip ("Close amp simulator panel");
    closeButton.onClick = [this]
    {
        if (onCloseRequested != nullptr)
            onCloseRequested();
    };

    for (int i = 0; i < numTracks; ++i)
    {
        auto button = std::make_unique<MarkerButton> ("CH " + juce::String (i + 1),
                                                      ampAccentColour());
        button->setWarmNeutralStyle (true);
        button->setTooltip ("Edit the amp settings of channel " + juce::String (i + 1));
        button->onClick = [this, i]
        {
            if (onTrackSelected != nullptr)
                onTrackSelected (i);
        };
        addAndMakeVisible (*button);
        channelButtons[(size_t) i] = std::move (button);
    }

    for (int model = 0; model < numAmpModels; ++model)
    {
        auto button = std::make_unique<MarkerButton> (AmpSim::modelName (model),
                                                      ampAccentColour());
        button->setWarmNeutralStyle (true);
        button->setTooltip ("Amp type: " + juce::String (AmpSim::modelName (model))
                            + " (non-destructive insert; re-amps the channel)");
        button->onClick = [this, model]
        {
            params.tracks[(size_t) trackIndex].ampModel.store (model, std::memory_order_relaxed);
            syncFromParameters();
            notifyChanged();
        };
        addAndMakeVisible (*button);
        modelButtons[(size_t) model] = std::move (button);
    }

    for (auto* knob : { &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &masterKnob })
        addAndMakeVisible (*knob);

    gainKnob.setTooltip ("Amp input drive / gain (double-click resets)");
    bassKnob.setTooltip ("Low shelf, +/-12 dB at 120 Hz (double-click resets)");
    midKnob.setTooltip ("Midrange peak, +/-12 dB (double-click resets)");
    trebleKnob.setTooltip ("High shelf, +/-12 dB at 3.2 kHz (double-click resets)");
    presenceKnob.setTooltip ("Presence shelf, +/-9 dB at 4.5 kHz (double-click resets)");
    masterKnob.setTooltip ("Amp output level (double-click resets)");

    gainKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampGain.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    bassKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampBass.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    midKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampMid.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    trebleKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampTreble.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    presenceKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampPresence.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    masterKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampMaster.store (v, std::memory_order_relaxed);
        notifyChanged();
    };

    for (auto* button : { &in1Button, &in2Button, &cabButton, &bypassButton })
    {
        button->setWarmNeutralStyle (true);
        addAndMakeVisible (*button);
    }

    in1Button.setTooltip ("Record/monitor the raw hardware input IN1 through the amp");
    in2Button.setTooltip ("Record/monitor the raw hardware input IN2 through the amp");
    cabButton.setTooltip ("Cabinet speaker filter (HP + 4th-order low-pass) on/off");
    bypassButton.setTooltip ("Bypass the amp: raw input and raw track audio without processing");

    in1Button.onClick = [this]
    {
        params.tracks[(size_t) trackIndex].ampInput.store (0, std::memory_order_relaxed);
        syncFromParameters();
        notifyChanged();
    };
    in2Button.onClick = [this]
    {
        params.tracks[(size_t) trackIndex].ampInput.store (1, std::memory_order_relaxed);
        syncFromParameters();
        notifyChanged();
    };
    cabButton.onClick = [this]
    {
        auto& cab = params.tracks[(size_t) trackIndex].ampCab;
        cab.store (! cab.load (std::memory_order_relaxed), std::memory_order_relaxed);
        syncFromParameters();
        notifyChanged();
    };
    bypassButton.onClick = [this]
    {
        auto& bypass = params.tracks[(size_t) trackIndex].ampBypass;
        bypass.store (! bypass.load (std::memory_order_relaxed), std::memory_order_relaxed);
        syncFromParameters();
        notifyChanged();
    };

    refreshThemeColours();
    syncFromParameters();
}

void AmpPanel::refreshThemeColours()
{
    const auto cream = theme::light::cream;
    const auto accent = ampAccentColour();

    closeButton.setAccentColour (cream);
    closeButton.setWarmNeutralStyle (true);

    for (auto& button : channelButtons)
    {
        button->setAccentColour (accent);
        button->setWarmNeutralStyle (true);
    }

    for (auto& button : modelButtons)
    {
        button->setAccentColour (accent);
        button->setWarmNeutralStyle (true);
    }

    // The amp knobs use neutral cream pointers (no per-knob accent colours).
    gainKnob.setAccentColour (cream);
    bassKnob.setAccentColour (cream);
    midKnob.setAccentColour (cream);
    trebleKnob.setAccentColour (cream);
    presenceKnob.setAccentColour (cream);
    masterKnob.setAccentColour (cream);

    in1Button.setAccentColour (theme::colours::green);
    in2Button.setAccentColour (theme::colours::green);
    cabButton.setAccentColour (theme::colours::orange);
    bypassButton.setAccentColour (theme::colours::coral);

    repaint();
}

void AmpPanel::setTrack (int index)
{
    trackIndex = juce::jlimit (0, numTracks - 1, index);
    syncFromParameters();
}

void AmpPanel::notifyChanged()
{
    if (! updating && onParameterChanged != nullptr)
        onParameterChanged();
}

void AmpPanel::syncFromParameters()
{
    updating = true;

    const auto s = params.tracks[(size_t) trackIndex].snapshot();

    gainKnob.setValue (s.ampGain);
    bassKnob.setValue (s.ampBass);
    midKnob.setValue (s.ampMid);
    trebleKnob.setValue (s.ampTreble);
    presenceKnob.setValue (s.ampPresence);
    masterKnob.setValue (s.ampMaster);

    for (int i = 0; i < numTracks; ++i)
        channelButtons[(size_t) i]->setActive (i == trackIndex);

    for (int model = 0; model < numAmpModels; ++model)
        modelButtons[(size_t) model]->setActive (model == s.ampModel);

    in1Button.setActive (s.ampInput == 0);
    in2Button.setActive (s.ampInput == 1);
    cabButton.setActive (s.ampCab);
    bypassButton.setActive (s.ampBypass);

    // Controls stay enabled even when no amp is selected on this channel so
    // the per-channel amp settings can be prepared in advance.
    updating = false;
    repaint();
}

void AmpPanel::resized()
{
    closeButton.setBounds ((int) closeMinX, 24, 30, 28);

    const float channelY = 94.0f;
    const float channelW = 58.0f;
    const float channelGap = 6.0f;
    const float channelStart = (float) sidePadding;

    for (int i = 0; i < numTracks; ++i)
        channelButtons[(size_t) i]->setBounds (juce::roundToInt (channelStart + (float) i * (channelW + channelGap)),
                                               (int) channelY, (int) channelW, 30);

    // Amp type selector row (CLEAN / CRUNCH / LEAD / BASS). The source
    // dropdown has a single AMP option; the model lives here.
    const float modelW = 90.0f;
    const float modelGap = 8.0f;
    for (int model = 0; model < numAmpModels; ++model)
        modelButtons[(size_t) model]->setBounds (
            juce::roundToInt (channelStart + (float) model * (modelW + modelGap)),
            148, (int) modelW, 28);

    // Six knobs on the amp head control panel, centred horizontally.
    const float knobW = 60.0f;
    const float knobH = 58.0f;
    const float knobStartX = (441.0f - 6.0f * knobW) * 0.5f;
    const float knobY = 233.0f;
    Knob* knobs[] = { &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &masterKnob };

    for (int i = 0; i < 6; ++i)
        knobs[i]->setBounds (juce::roundToInt (knobStartX + (float) i * knobW), (int) knobY,
                             (int) knobW, (int) knobH);

    in1Button.setBounds (34, 548, 90, 30);
    in2Button.setBounds (130, 548, 90, 30);
    cabButton.setBounds (240, 548, 78, 30);
    bypassButton.setBounds (324, 548, 86, 30);
}

void AmpPanel::paint (juce::Graphics& g)
{
    const auto& artwork = skin3d::lyricsPanelImage();

    if (! artwork.isNull())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageWithin (artwork, 0, 0, getWidth(), getHeight(),
                           juce::Justification::centred, false);
    }
    else
    {
        g.fillAll (juce::Colour (0xff101010));
    }

    const auto cream = theme::light::cream;
    const auto accent = ampAccentColour();
    const float left = 34.0f;
    const float right = (float) getWidth() - 34.0f;
    const float contentWidth = right - left;

    theme::drawText (g, "AMP SIMULATOR",
                     { left, 24.0f, contentWidth - 46.0f, 28.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 18.0f, 0.08f),
                     cream);

    theme::drawText (g, "PER-CHANNEL GUITAR / BASS AMP",
                     { left, 53.0f, contentWidth - 46.0f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 10.5f, 0.14f),
                     cream.withAlpha (0.58f));

    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (left, 78.0f, contentWidth, 1.0f);

    const auto s = params.tracks[(size_t) trackIndex].snapshot();
    const bool ampSelected = isAmpSource (s.inputSource);
    const auto modelName = juce::String (AmpSim::modelName (s.ampModel));
    const auto modelColour = ampSelected ? accent : cream.withAlpha (0.62f);

    theme::drawText (g, "CHANNEL " + juce::String (trackIndex + 1),
                     { left, 130.0f, contentWidth * 0.5f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 10.5f, 0.12f),
                     cream.withAlpha (0.58f));

    theme::drawText (g, ampSelected ? "AMP: " + modelName : juce::String ("AMP OFF"),
                     { left + contentWidth * 0.5f, 130.0f, contentWidth * 0.5f, 16.0f },
                     juce::Justification::centredRight,
                     theme::font (theme::Weight::semibold, 10.5f, 0.10f),
                     ampSelected ? accent : cream.withAlpha (0.58f));

    // ---- Amp head illustration (vector) ------------------------------------
    const juce::Rectangle<float> head (24.0f, 214.0f, 393.0f, 282.0f);
    const auto gold = juce::Colour (0xffc9a86a);
    const auto tolex = juce::Colour (0xff171514);
    const auto grilleDark = juce::Colour (0xff211c17);

    // Handle.
    g.setColour (juce::Colours::black.withAlpha (0.40f));
    g.fillRoundedRectangle (143.0f, 199.0f, 155.0f, 18.0f, 9.0f);
    g.setColour (juce::Colour (0xff2b2521));
    g.fillRoundedRectangle (141.0f, 195.0f, 159.0f, 18.0f, 9.0f);
    g.setColour (gold.withAlpha (0.55f));
    g.drawRoundedRectangle (141.5f, 195.5f, 158.0f, 17.0f, 9.0f, 1.2f);

    // Cabinet shell with soft shadow.
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (head.translated (0.0f, 4.0f), 12.0f);
    g.setColour (tolex);
    g.fillRoundedRectangle (head, 12.0f);
    g.setColour (gold.withAlpha (0.32f));
    g.drawRoundedRectangle (head.reduced (0.5f), 12.0f, 1.2f);

    // Stitched piping around the front.
    g.setColour (gold.withAlpha (0.20f));
    g.drawRoundedRectangle (head.reduced (7.0f), 8.0f, 1.0f);

    // Control panel face (dark brushed metal behind the six knobs), compact
    // below the captions so the controls sit visually centred.
    const juce::Rectangle<float> controlFace (36.0f, 224.0f, 369.0f, 78.0f);
    juce::ColourGradient faceGrad (juce::Colour (0xff302c28), controlFace.getX(), controlFace.getY(),
                                   juce::Colour (0xff1c1a18), controlFace.getX(), controlFace.getBottom(), false);
    g.setGradientFill (faceGrad);
    g.fillRoundedRectangle (controlFace, 6.0f);
    g.setColour (gold.withAlpha (0.40f));
    g.drawRoundedRectangle (controlFace, 6.0f, 1.0f);
    g.setColour (gold.withAlpha (0.28f));
    g.fillRect (controlFace.getX() + 10.0f, 229.0f, controlFace.getWidth() - 20.0f, 1.0f);
    g.fillRect (controlFace.getX() + 10.0f, controlFace.getBottom() - 6.0f,
                controlFace.getWidth() - 20.0f, 1.0f);

    // Small indicator jewel above the control panel.
    g.setColour (ampSelected ? juce::Colour (0xffff4a3d) : juce::Colour (0xff5a2c28));
    g.fillEllipse (head.getRight() - 28.0f, head.getY() + 12.0f, 8.0f, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (ampSelected ? 0.45f : 0.12f));
    g.fillEllipse (head.getRight() - 26.0f, head.getY() + 14.0f, 2.5f, 2.5f);

    // Speaker grille cloth with woven cross-hatch (slightly shorter cabinet).
    const juce::Rectangle<float> grille (42.0f, 318.0f, 357.0f, 160.0f);
    g.setColour (grilleDark);
    g.fillRoundedRectangle (grille, 5.0f);

    {
        juce::Graphics::ScopedSaveState clipState (g);
        juce::Path clip;
        clip.addRoundedRectangle (grille, 5.0f);
        g.reduceClipRegion (clip);

        for (float x = grille.getX(); x <= grille.getRight(); x += 7.0f)
        {
            g.setColour (gold.withAlpha (0.07f));
            g.fillRect (x, grille.getY(), 1.0f, grille.getHeight());
        }

        for (float y = grille.getY(); y <= grille.getBottom(); y += 7.0f)
        {
            g.setColour (cream.withAlpha (0.05f));
            g.fillRect (grille.getX(), y, grille.getWidth(), 1.0f);
        }

        for (float x = grille.getX() - grille.getHeight(); x <= grille.getRight(); x += 11.0f)
        {
            g.setColour (gold.withAlpha (0.04f));
            g.drawLine (x, grille.getBottom(), x + grille.getHeight(), grille.getY(), 1.0f);
        }
    }

    g.setColour (gold.withAlpha (0.48f));
    g.drawRoundedRectangle (grille, 5.0f, 1.2f);

    // Logo badge on the grille.
    const juce::Rectangle<float> badge (grille.getCentreX() - 58.0f, grille.getY() + 28.0f, 116.0f, 34.0f);
    g.setColour (juce::Colour (0xff141210).withAlpha (0.86f));
    g.fillRoundedRectangle (badge, 5.0f);
    g.setColour (gold.withAlpha (0.70f));
    g.drawRoundedRectangle (badge, 5.0f, 1.2f);
    theme::drawText (g, "SEIS",
                     { badge.getX(), badge.getY() - 2.0f, badge.getWidth(), badge.getHeight() },
                     juce::Justification::centred,
                     theme::font (theme::Weight::semibold, 19.0f, 0.22f),
                     cream);

    theme::drawText (g, modelName,
                     { grille.getX(), grille.getBottom() - 34.0f, grille.getWidth(), 22.0f },
                     juce::Justification::centred,
                     theme::font (theme::Weight::medium, 10.5f, 0.22f),
                     gold.withAlpha (0.80f));

    // Divider between the amp head and the switches.
    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (left, 526.0f, contentWidth, 1.0f);

    theme::drawText (g, "INPUT",
                     { left, 510.0f, 120.0f, 14.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 9.5f, 0.12f),
                     cream.withAlpha (0.52f));

    theme::drawText (g, "CABINET / BYPASS",
                     { 240.0f, 510.0f, 170.0f, 14.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 9.5f, 0.12f),
                     cream.withAlpha (0.52f));

    // Model description card.
    const juce::Rectangle<float> info (left, 606.0f, contentWidth, 128.0f);
    g.setColour (juce::Colours::black.withAlpha (0.26f));
    g.fillRoundedRectangle (info, 8.0f);
    g.setColour (cream.withAlpha (0.12f));
    g.drawRoundedRectangle (info, 8.0f, 1.0f);

    theme::drawText (g, ampSelected ? "MODEL: " + modelName : "AMP OFF - " + modelName,
                     { info.getX() + 14.0f, info.getY() + 12.0f, info.getWidth() - 28.0f, 18.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 10.5f, 0.12f),
                     modelColour);

    g.setFont (theme::font (theme::Weight::regular, 11.5f, 0.01f));
    g.setColour (cream.withAlpha (0.78f));
    g.drawFittedText (ampDescriptionForModel (s.ampModel),
                      (info.withTrimmedTop (34.0f).withTrimmedLeft (14.0f)
                           .withTrimmedRight (14.0f).withTrimmedBottom (12.0f)).toNearestInt(),
                      juce::Justification::topLeft, 4, 0.92f);

    theme::drawText (g, "Raw input is recorded; AMP is applied on monitor, playback and export.",
                     { left, 750.0f, contentWidth, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::regular, 10.5f, 0.02f),
                     cream.withAlpha (0.55f));

    theme::drawText (g, "Select AMP in the source menu, then choose the type above.",
                     { left, 769.0f, contentWidth, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::regular, 10.5f, 0.02f),
                     cream.withAlpha (0.55f));

    theme::drawText (g, "Amp panel - values are saved with the project and included in undo/redo.",
                     { left, (float) (getHeight() - 40), contentWidth, 18.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::regular, 10.0f, 0.02f),
                     cream.withAlpha (0.50f));
}

} // namespace seis
