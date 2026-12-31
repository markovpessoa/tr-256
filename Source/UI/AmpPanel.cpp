#include "AmpPanel.h"

#include <cmath>

#include "Audio/AmpPostFx.h"
#include "Audio/AmpSim.h"
#include "Audio/AudioEngine.h"
#include "Audio/Tuner.h"
#include "Skin3D.h"

namespace tr256
{

namespace
{
    constexpr int sidePadding = 28;
    constexpr float closeMinX = (float) (AmpPanel::preferredWidth - 34 - 30);
    // Vertical offset of the amp head illustration from its original
    // y=310 layout (the Hack insert button sits above the amp type selector and
    // the tuner moved down).
    constexpr float ampHeadShift = 80.0f;
    constexpr float ampHeadTop = 310.0f;
    constexpr float ampHeadHeight = 204.0f;
    constexpr float ampGrilleTop = 408.0f;
    constexpr float ampGrilleHeight = 92.0f;

    // Post-amp FX section sits immediately below the amp cabinet (no header
    // text): two compact minimal, colour-coded racks.
    constexpr float postFxRackTop = 604.0f;
    constexpr float postFxRackHeight = 140.0f;
    constexpr float postFxRackGap = 12.0f;
    constexpr int postFxKnobCellWidth = 68;
    constexpr int postFxKnobHeight = 58;
    constexpr int postFxKnobOffsetY = 50;

    juce::Colour ampAccentColour()
    {
        return skin3d::isDark() ? theme::dark::displayGreen : theme::colours::orange;
    }

    juce::Colour chorusRackColour()
    {
        return theme::colours::blue;
    }

    juce::Colour delayRackColour()
    {
        return juce::Colour (0xffc39bff); // lilac
    }
}

/** Chromatic tuner card shown above the amp head: analyses the raw live input
    selected for the channel (IN1/IN2) and shows the detected note, cents offset
    and a moving needle around the centre mark. */
class AmpTunerDisplay final : public juce::Component,
                              private juce::Timer
{
public:
    AmpTunerDisplay (Parameters& parameters, AudioEngine& engineToUse)
        : params (parameters),
          engine (engineToUse),
          inputBuffer ((size_t) inputSamples)
    {
        setInterceptsMouseClicks (false, false);
        startTimerHz (25);
    }

    ~AmpTunerDisplay() override
    {
        stopTimer();
    }

    void setTrackIndex (int index)
    {
        if (trackIndex != index)
        {
            trackIndex = index;
            resetReading();
        }
    }

    void refreshThemeColours()
    {
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto cream = theme::light::cream;
        const auto accent = ampAccentColour();
        const auto bounds = getLocalBounds().toFloat();

        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.fillRoundedRectangle (bounds, 8.0f);
        g.setColour (cream.withAlpha (0.15f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

        theme::drawText (g, "TUNER",
                         { 14.0f, 8.0f, 150.0f, 16.0f },
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::semibold, 10.5f, 0.12f),
                         cream.withAlpha (0.72f));

        const int inputIndex = params.tracks[(size_t) trackIndex].ampInput.load (std::memory_order_relaxed) == 1 ? 1 : 0;
        const auto inputText = inputIndex == 1 ? "IN 2" : "IN 1";
        theme::drawText (g, inputText,
                         { bounds.getRight() - 90.0f, 8.0f, 76.0f, 16.0f },
                         juce::Justification::centredRight,
                         theme::font (theme::Weight::medium, 9.5f, 0.10f),
                         cream.withAlpha (0.55f));

        g.setColour (cream.withAlpha (0.10f));
        g.fillRect (14.0f, 27.0f, bounds.getWidth() - 28.0f, 1.0f);

        const double now = juce::Time::getMillisecondCounterHiRes();
        const bool active = heldMidiNote >= 0 && now <= holdUntilMs;
        const bool inTune = active && std::abs (heldCents) <= 5.0f;
        const auto noteColour = active ? (inTune ? accent : cream) : cream.withAlpha (0.45f);
        const auto noteText = active ? TunerAnalyzer::noteName (heldMidiNote) : juce::String ("--");
        const float centreX = bounds.getWidth() * 0.5f;

        // Symmetric layout: the note and its status are centred in the card
        // and the cents meter spans equal margins underneath.
        theme::drawText (g, noteText,
                         { 0.0f, 28.0f, bounds.getWidth(), 38.0f },
                         juce::Justification::centred,
                         theme::font (theme::Weight::semibold, 30.0f, 0.06f),
                         noteColour);

        juce::String statusText;

        if (active)
        {
            if (inTune)
            {
                statusText = "IN TUNE";
            }
            else
            {
                const int cents = (int) std::lround (heldCents);
                statusText = (cents > 0 ? "+" : "") + juce::String (cents) + " CENTS";
            }
        }
        else
        {
            statusText = now < listeningUntilMs ? "LISTENING" : "NO SIGNAL";
        }

        theme::drawText (g, statusText,
                         { 0.0f, 66.0f, bounds.getWidth(), 15.0f },
                         juce::Justification::centred,
                         theme::font (theme::Weight::medium, 9.5f, 0.10f),
                         active ? (inTune ? accent : cream.withAlpha (0.90f))
                                : cream.withAlpha (0.50f));

        // Tuning meter: -50..+50 cents with the in-tune window around centre.
        const float meterMargin = 24.0f;
        const float meterX = meterMargin;
        const float meterRight = bounds.getWidth() - meterMargin;
        const float meterWidth = meterRight - meterX;
        const float meterCentre = centreX;
        const float barY = 95.0f;

        auto centsToX = [meterCentre, meterWidth] (float cents)
        {
            return meterCentre + (juce::jlimit (-50.0f, 50.0f, cents) / 50.0f) * (meterWidth * 0.5f);
        };

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle ({ meterX, barY - 2.0f, meterWidth, 4.0f }, 2.0f);
        g.setColour (cream.withAlpha (0.12f));
        g.drawRoundedRectangle ({ meterX, barY - 2.0f, meterWidth, 4.0f }, 2.0f, 1.0f);

        const float zoneHalfWidth = meterWidth * 0.5f * (5.0f / 50.0f);
        g.setColour (accent.withAlpha (0.20f));
        g.fillRoundedRectangle ({ meterCentre - zoneHalfWidth, barY - 4.5f,
                                  zoneHalfWidth * 2.0f, 9.0f }, 3.0f);
        g.setColour (accent.withAlpha (0.55f));
        g.drawRoundedRectangle ({ meterCentre - zoneHalfWidth, barY - 4.5f,
                                  zoneHalfWidth * 2.0f, 9.0f }, 3.0f, 1.0f);

        static constexpr float marks[] = { -50.0f, -25.0f, 0.0f, 25.0f, 50.0f };

        for (float mark : marks)
        {
            const float x = centsToX (mark);
            const bool isCentre = std::abs (mark) < 0.01f;
            g.setColour (cream.withAlpha (isCentre ? 0.58f : 0.30f));
            g.fillRect (x - 0.5f, barY - (isCentre ? 10.0f : 8.0f), 1.0f,
                        isCentre ? 6.0f : 4.0f);

            const auto label = mark > 0.0f ? "+" + juce::String ((int) mark)
                                           : (mark < 0.0f ? "-" + juce::String ((int) -mark)
                                                          : juce::String ("0"));
            theme::drawText (g, label,
                             { x - 21.0f, 107.0f, 42.0f, 15.0f },
                             juce::Justification::centred,
                             theme::font (theme::Weight::medium, 8.5f, 0.02f),
                             cream.withAlpha (isCentre ? 0.58f : 0.34f));
        }

        const float needleX = centsToX (active ? animatedCents : 0.0f);
        const auto needleColour = active ? (inTune ? accent : cream)
                                         : cream.withAlpha (0.20f);
        g.setColour (needleColour.withAlpha (active ? 1.0f : 0.55f));
        g.fillRoundedRectangle (needleX - 1.1f, 82.0f, 2.2f, 25.0f, 1.1f);
    }

private:
    static constexpr int inputSamples = 16384;

    void resetReading()
    {
        heldMidiNote = -1;
        heldCents = 0.0f;
        animatedCents = 0.0f;
        holdUntilMs = 0.0;
        listeningUntilMs = 0.0;
        lastSequence = -1;
        lastInputIndex = -1;
        wasActive = false;
        repaint();
    }

    void timerCallback() override
    {
        if (! isShowing())
            return;

        const int inputIndex = params.tracks[(size_t) trackIndex].ampInput.load (std::memory_order_relaxed) == 1 ? 1 : 0;

        if (inputIndex != lastInputIndex)
        {
            lastInputIndex = inputIndex;
            lastSequence = -1;
            heldMidiNote = -1;
            heldCents = 0.0f;
            animatedCents = 0.0f;
            holdUntilMs = 0.0;
            listeningUntilMs = 0.0;
        }

        juce::int64 sequence = 0;
        const int copied = engine.copyLatestTunerInput (inputIndex, inputBuffer.data(),
                                                        inputSamples, sequence);
        const double now = juce::Time::getMillisecondCounterHiRes();

        if (copied > 0 && sequence != lastSequence)
        {
            lastSequence = sequence;
            const auto reading = TunerAnalyzer::analyse (inputBuffer.data(), copied,
                                                         engine.getSampleRate());

            if (reading.hasPitch)
            {
                heldMidiNote = reading.midiNote;
                heldCents = reading.cents;
                holdUntilMs = now + 750.0;
                listeningUntilMs = 0.0;
            }
            else if (reading.hasSignal)
            {
                listeningUntilMs = now + 300.0;
            }
        }

        if (heldMidiNote >= 0 && now > holdUntilMs)
        {
            heldMidiNote = -1;
            heldCents = 0.0f;
        }

        const bool active = heldMidiNote >= 0;
        const float targetCents = active ? juce::jlimit (-50.0f, 50.0f, heldCents) : 0.0f;
        const float newAnimated = animatedCents + (targetCents - animatedCents) * 0.35f;
        const bool needleMoved = std::abs (newAnimated - animatedCents) > 0.02f;
        animatedCents = newAnimated;

        if (active || wasActive || needleMoved || (now < listeningUntilMs))
            repaint();

        wasActive = active;
    }

    Parameters& params;
    AudioEngine& engine;
    std::vector<float> inputBuffer;
    int trackIndex { 0 };
    int heldMidiNote { -1 };
    float heldCents { 0.0f };
    float animatedCents { 0.0f };
    double holdUntilMs { 0.0 };
    double listeningUntilMs { 0.0 };
    juce::int64 lastSequence { -1 };
    int lastInputIndex { -1 };
    bool wasActive { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmpTunerDisplay)
};

AmpPanel::AmpPanel (Parameters& parameters, AudioEngine& engine)
    : params (parameters),
      tunerDisplay (std::make_unique<AmpTunerDisplay> (parameters, engine)),
      closeButton ("X", theme::light::cream),
      gainKnob ("Gain", theme::light::cream, 0.45f, false, true, 42.0f),
      bassKnob ("Bass", theme::light::cream, 0.5f, false, true, 42.0f),
      midKnob ("Mid", theme::light::cream, 0.5f, false, true, 42.0f),
      trebleKnob ("Treble", theme::light::cream, 0.5f, false, true, 42.0f),
      presenceKnob ("Presence", theme::light::cream, 0.5f, false, true, 42.0f),
      masterKnob ("Master", theme::light::cream, 0.6f, false, true, 42.0f),
      chorusRateKnob ("Rate", theme::light::cream, 0.07142857f, false, true, 42.0f),
      chorusDepthKnob ("Depth", theme::light::cream, 0.75f, false, true, 42.0f),
      chorusMixKnob ("Mix", theme::light::cream, 0.30f, false, true, 42.0f),
      delayTimeKnob ("Time", theme::light::cream, 0.23809524f, false, true, 42.0f),
      delayFeedbackKnob ("Fdbk", theme::light::cream, 0.40f, false, true, 42.0f),
      delayToneKnob ("Tone", theme::light::cream, 0.54406804f, false, true, 42.0f),
      delayMixKnob ("Mix", theme::light::cream, 0.20f, false, true, 42.0f),
      chorusOnButton ("ON", chorusRackColour()),
      delayOnButton ("ON", delayRackColour()),
      delaySyncButton ("SYNC", delayRackColour()),
      ampInsertButton ("HACK OFF", ampAccentColour()),
      bypassButton ("BYPASS", theme::colours::coral)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);

    addAndMakeVisible (*tunerDisplay);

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

    for (auto* knob : { &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &masterKnob,
                        &chorusRateKnob, &chorusDepthKnob, &chorusMixKnob,
                        &delayTimeKnob, &delayFeedbackKnob, &delayToneKnob, &delayMixKnob })
        addAndMakeVisible (*knob);

    gainKnob.setTooltip ("Amp input drive / gain (double-click resets)");
    bassKnob.setTooltip ("Low shelf, +/-12 dB at 120 Hz (double-click resets)");
    midKnob.setTooltip ("Midrange peak, +/-12 dB (double-click resets)");
    trebleKnob.setTooltip ("High shelf, +/-12 dB at 3.2 kHz (double-click resets)");
    presenceKnob.setTooltip ("Presence shelf, +/-9 dB at 4.5 kHz (double-click resets)");
    masterKnob.setTooltip ("Amp output level (double-click resets)");

    chorusRateKnob.setTooltip ("Post-amp chorus LFO rate: 0.1-5 Hz (double-click resets to ~0.45 Hz)");
    chorusDepthKnob.setTooltip ("Post-amp chorus modulation depth: 0-6 ms (double-click resets to 4.5 ms)");
    chorusMixKnob.setTooltip ("Post-amp chorus blend: 0 = dry, 100% = full chorus (double-click resets to 30%)");
    delayTimeKnob.setTooltip ("Post-amp delay time: 60-900 ms, right channel +60 ms when free; with SYNC on, TIME selects the note division locked to the metronome BPM (double-click resets)");
    delayFeedbackKnob.setTooltip ("Post-amp delay feedback: 0-90% repeats (double-click resets to 36%)");
    delayToneKnob.setTooltip ("Post-amp delay tone: 0.8-8 kHz low-pass in the feedback path (double-click resets to ~2.8 kHz)");
    delayMixKnob.setTooltip ("Post-amp delay blend: 0 = dry, 100% = full delay (double-click resets to 20%)");

    static constexpr float ampDriveBaseDb[4] = { -10.0f, -4.0f, 2.0f, -10.0f };
    static constexpr float ampDriveRangeDb[4] = { 30.0f, 38.0f, 42.0f, 30.0f };

    gainKnob.setValueFormatter ([this] (float v)
    {
        const int model = juce::jlimit (0, numAmpModels - 1,
                                        params.tracks[(size_t) trackIndex].ampModel.load (std::memory_order_relaxed));
        return valueFormat::signedDb (ampDriveBaseDb[model] + v * ampDriveRangeDb[model]);
    });
    bassKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::signedDb ((v - 0.5f) * 24.0f);
    });
    midKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::signedDb ((v - 0.5f) * 24.0f);
    });
    trebleKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::signedDb ((v - 0.5f) * 24.0f);
    });
    presenceKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::signedDb ((v - 0.5f) * 18.0f);
    });
    masterKnob.setValueFormatter ([] (float v) { return valueFormat::percent (v); });
    chorusRateKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::hz (AmpPostFx::chorusRateMinHz
                                + v * (AmpPostFx::chorusRateMaxHz - AmpPostFx::chorusRateMinHz));
    });
    chorusDepthKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::ms (v * AmpPostFx::chorusDepthMaxMs, 1);
    });
    chorusMixKnob.setValueFormatter ([] (float v) { return valueFormat::percent (v); });
    delayTimeKnob.setValueFormatter ([this] (float v)
    {
        const auto& track = params.tracks[(size_t) trackIndex];

        if (track.ampDelaySync.load (std::memory_order_relaxed))
        {
            const int division = delaySyncDivisionIndexForNormalised (v);
            const float ms = delaySyncTimeMsFor (
                division, params.metronomeBpm.load (std::memory_order_relaxed));
            return juce::String (delaySyncDivisionName (division))
                   + " (" + juce::String (juce::roundToInt (ms)) + " ms)";
        }

        return valueFormat::ms (AmpPostFx::delayMinMs
                                    + v * (AmpPostFx::delayMaxMs - AmpPostFx::delayMinMs),
                                0);
    });
    delayFeedbackKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::percent (v * AmpPostFx::delayFeedbackMax);
    });
    delayToneKnob.setValueFormatter ([] (float v)
    {
        return valueFormat::hz (AmpPostFx::delayToneMinHz
                                * std::pow (AmpPostFx::delayToneMaxHz / AmpPostFx::delayToneMinHz, v));
    });
    delayMixKnob.setValueFormatter ([] (float v) { return valueFormat::percent (v); });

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
    chorusRateKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampChorusRate.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    chorusDepthKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampChorusDepth.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    chorusMixKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampChorus.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    delayTimeKnob.onValueChange = [this] (float v)
    {
        auto& paramsForTrack = params.tracks[(size_t) trackIndex];

        if (paramsForTrack.ampDelaySync.load (std::memory_order_relaxed))
        {
            const int division = delaySyncDivisionIndexForNormalised (v);
            paramsForTrack.ampDelayDivision.store (division, std::memory_order_relaxed);
            const float snapped = delaySyncNormalisedForDivision (division);

            if (std::abs (snapped - v) > 1.0e-4f)
                delayTimeKnob.setValue (snapped);
        }
        else
        {
            paramsForTrack.ampDelayTime.store (v, std::memory_order_relaxed);
        }

        repaint();
        notifyChanged();
    };
    delayFeedbackKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampDelayFeedback.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    delayToneKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampDelayTone.store (v, std::memory_order_relaxed);
        notifyChanged();
    };
    delayMixKnob.onValueChange = [this] (float v)
    {
        params.tracks[(size_t) trackIndex].ampDelay.store (v, std::memory_order_relaxed);
        notifyChanged();
    };

    for (auto* button : { &ampInsertButton, &bypassButton, &chorusOnButton,
                          &delayOnButton, &delaySyncButton })
    {
        button->setWarmNeutralStyle (true);
        addAndMakeVisible (*button);
    }

    chorusOnButton.setTooltip ("Enable / disable the post-amp chorus rack");
    delayOnButton.setTooltip ("Enable / disable the post-amp delay rack");
    delaySyncButton.setTooltip ("Sync delay time to the metronome BPM (TIME knob selects the note division)");

    chorusOnButton.onClick = [this]
    {
        auto& on = params.tracks[(size_t) trackIndex].ampChorusOn;
        on.store (! on.load (std::memory_order_relaxed), std::memory_order_relaxed);
        syncFromParameters();
        notifyChanged();
    };
    delayOnButton.onClick = [this]
    {
        auto& on = params.tracks[(size_t) trackIndex].ampDelayOn;
        on.store (! on.load (std::memory_order_relaxed), std::memory_order_relaxed);
        syncFromParameters();
        notifyChanged();
    };
    delaySyncButton.onClick = [this]
    {
        auto& sync = params.tracks[(size_t) trackIndex].ampDelaySync;
        sync.store (! sync.load (std::memory_order_relaxed), std::memory_order_relaxed);
        syncFromParameters();
        notifyChanged();
    };

    ampInsertButton.setTooltip ("Enable/disable the Hack amp insert (amp + cabinet + post-amp FX) on this channel (works with any source, including samples)");
    bypassButton.setTooltip ("Bypass the amp and cabinet only (post-amp chorus/delay keep processing)");

    ampInsertButton.onClick = [this]
    {
        auto& insert = params.tracks[(size_t) trackIndex].ampInsert;
        insert.store (! insert.load (std::memory_order_relaxed), std::memory_order_relaxed);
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

AmpPanel::~AmpPanel() = default;

void AmpPanel::refreshThemeColours()
{
    const auto cream = theme::light::cream;
    const auto accent = ampAccentColour();

    if (tunerDisplay != nullptr)
        tunerDisplay->refreshThemeColours();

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

    // The amp knobs use neutral cream pointers; the post-amp FX racks use
    // their own colours (CHORUS blue, DELAY lilac).
    gainKnob.setAccentColour (cream);
    bassKnob.setAccentColour (cream);
    midKnob.setAccentColour (cream);
    trebleKnob.setAccentColour (cream);
    presenceKnob.setAccentColour (cream);
    masterKnob.setAccentColour (cream);
    chorusRateKnob.setAccentColour (chorusRackColour());
    chorusDepthKnob.setAccentColour (chorusRackColour());
    chorusMixKnob.setAccentColour (chorusRackColour());
    delayTimeKnob.setAccentColour (delayRackColour());
    delayFeedbackKnob.setAccentColour (delayRackColour());
    delayToneKnob.setAccentColour (delayRackColour());
    delayMixKnob.setAccentColour (delayRackColour());

    ampInsertButton.setAccentColour (accent);
    bypassButton.setAccentColour (theme::colours::coral);
    chorusOnButton.setAccentColour (chorusRackColour());
    delayOnButton.setAccentColour (delayRackColour());
    delaySyncButton.setAccentColour (delayRackColour());

    repaint();
}

void AmpPanel::setTrack (int index)
{
    trackIndex = juce::jlimit (0, numTracks - 1, index);

    if (tunerDisplay != nullptr)
        tunerDisplay->setTrackIndex (trackIndex);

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
    chorusRateKnob.setValue (s.ampChorusRate);
    chorusDepthKnob.setValue (s.ampChorusDepth);
    chorusMixKnob.setValue (s.ampChorus);
    delayTimeKnob.setDefaultValue (s.ampDelaySync
                                       ? delaySyncNormalisedForDivision (defaultAmpDelayDivision)
                                       : 0.23809524f);
    delayTimeKnob.setValue (s.ampDelaySync
                                ? delaySyncNormalisedForDivision (s.ampDelayDivision)
                                : s.ampDelayTime);
    delayFeedbackKnob.setValue (s.ampDelayFeedback);
    delayToneKnob.setValue (s.ampDelayTone);
    delayMixKnob.setValue (s.ampDelay);

    chorusOnButton.setActive (s.ampChorusOn);
    chorusOnButton.setLabel (s.ampChorusOn ? "ON" : "OFF");
    delayOnButton.setActive (s.ampDelayOn);
    delayOnButton.setLabel (s.ampDelayOn ? "ON" : "OFF");
    delaySyncButton.setActive (s.ampDelaySync);
    delaySyncButton.setLabel ("SYNC");

    for (int i = 0; i < numTracks; ++i)
        channelButtons[(size_t) i]->setActive (i == trackIndex);

    for (int model = 0; model < numAmpModels; ++model)
        modelButtons[(size_t) model]->setActive (model == s.ampModel);

    ampInsertButton.setActive (s.ampInsert);
    ampInsertButton.setLabel (s.ampInsert ? "HACK ON" : "HACK OFF");
    bypassButton.setActive (s.ampBypass);

    // Controls stay enabled even when no amp is selected on this channel so
    // the per-channel amp settings can be prepared in advance.
    updating = false;
    repaint();
}

void AmpPanel::resized()
{
    closeButton.setBounds ((int) closeMinX, 24, 30, 28);

    // Chromatic tuner card (same left=34 / width=373 as the amp head, racks
    // and other controls; taller for the symmetric centred-note layout).
    tunerDisplay->setBounds (34, 258, 373, 128);

    // 12 channel tabs in two rows of 6 (CH 1..6 on the first row, CH 7..12 on
    // the second), 60 px wide with a 5 px gap across the 385 px content width;
    // height 24 keeps MarkerButton's compact typography so all labels fit.
    const float channelY = 84.0f;
    const float channelW = 60.0f;
    const float channelGap = 5.0f;
    const float channelRowHeight = 24.0f;
    const float channelRowGap = 3.0f;
    const float channelStart = (float) sidePadding;
    constexpr int tabsPerRow = 6;

    for (int i = 0; i < numTracks; ++i)
    {
        const int row = i / tabsPerRow;
        const int col = i % tabsPerRow;
        channelButtons[(size_t) i]->setBounds (
            juce::roundToInt (channelStart + (float) col * (channelW + channelGap)),
            juce::roundToInt (channelY + (float) row * (channelRowHeight + channelRowGap)),
            (int) channelW, (int) channelRowHeight);
    }

    // Input selector removed (the channel dropdown already owns the source):
    // the HACK OFF/ON insert activation button spans the full content width.
    ampInsertButton.setBounds (34, 148, 373, 30);
    bypassButton.setBounds (300, (int) (ampGrilleTop + ampGrilleHeight + ampHeadShift) - 34,
                            76, 22);

    // Amp type selector row (CLEAN / CRUNCH / LEAD / BASS). The model lives
    // here; the amp insert itself is toggled by the AMP ON/OFF button above.
    const float modelStartX = 34.0f;
    const float modelW = 88.0f;
    const float modelGap = 7.0f;
    for (int model = 0; model < numAmpModels; ++model)
        modelButtons[(size_t) model]->setBounds (
            juce::roundToInt (modelStartX + (float) model * (modelW + modelGap)),
            222, (int) modelW, 28);

    // Six knobs on the amp head control panel, centred horizontally inside the
    // same 373 px width as the post-amp racks.
    const float knobW = 58.0f;
    const float knobH = 58.0f;
    const float knobStartX = 34.0f + (373.0f - 6.0f * knobW) * 0.5f;
    const float knobY = 329.0f + ampHeadShift;
    Knob* knobs[] = { &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &masterKnob };

    for (int i = 0; i < 6; ++i)
        knobs[i]->setBounds (juce::roundToInt (knobStartX + (float) i * knobW), (int) knobY,
                             (int) knobW, (int) knobH);

    // Two minimal post-amp FX racks directly below the amp cabinet:
    // CHORUS (blue) and DELAY (lilac), no unused vertical gap after the amp.
    const int cellW = postFxKnobCellWidth;
    const int knobHpx = postFxKnobHeight;
    const int chorusRackTop = (int) postFxRackTop;
    const int delayRackTop = (int) (postFxRackTop + postFxRackHeight + postFxRackGap);
    const int chorusKnobY = chorusRackTop + postFxKnobOffsetY;
    const int chorusStartX = 34 + (373 - 3 * cellW) / 2;
    Knob* chorusKnobs[] = { &chorusRateKnob, &chorusDepthKnob, &chorusMixKnob };

    for (int i = 0; i < 3; ++i)
        chorusKnobs[i]->setBounds (chorusStartX + i * cellW, chorusKnobY, cellW, knobHpx);

    const int delayKnobY = delayRackTop + postFxKnobOffsetY;
    const int delayStartX = 34 + (373 - 4 * cellW) / 2;
    Knob* delayKnobs[] = { &delayTimeKnob, &delayFeedbackKnob, &delayToneKnob, &delayMixKnob };

    for (int i = 0; i < 4; ++i)
        delayKnobs[i]->setBounds (delayStartX + i * cellW, delayKnobY, cellW, knobHpx);

    const int delayButtonOnX = 407 - 14 - 58;
    chorusOnButton.setBounds (delayButtonOnX, chorusRackTop + 9, 58, 22);
    delayOnButton.setBounds (delayButtonOnX, delayRackTop + 9, 58, 22);
    delaySyncButton.setBounds (delayButtonOnX - 6 - 58, delayRackTop + 9, 58, 22);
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

    theme::drawText (g, "HACK",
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
    const bool ampInserted = s.ampInsert;
    const auto modelName = juce::String (AmpSim::modelName (s.ampModel));

    // Divider below the Hack insert button, before the amp type selector.
    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (left, 190.0f, contentWidth, 1.0f);

    theme::drawText (g, "CHANNEL " + juce::String (trackIndex + 1),
                     { left, 200.0f, contentWidth * 0.5f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 10.5f, 0.12f),
                     cream.withAlpha (0.58f));

    const auto ampStatusText = ! ampInserted
                                   ? juce::String ("HACK OFF")
                                   : (s.ampBypass ? juce::String ("HACK: BYPASS")
                                                  : "HACK: " + modelName);
    theme::drawText (g, ampStatusText,
                     { left + contentWidth * 0.5f, 200.0f, contentWidth * 0.5f, 16.0f },
                     juce::Justification::centredRight,
                     theme::font (theme::Weight::semibold, 10.5f, 0.10f),
                     ! ampInserted ? cream.withAlpha (0.58f)
                                   : (s.ampBypass ? theme::colours::coral : accent));

    // ---- Amp head illustration (vector, no top handle) ---------------------
    {
    juce::Graphics::ScopedSaveState headState (g);
    g.addTransform (juce::AffineTransform::translation (0.0f, ampHeadShift));

    // Matches the 373 px width and x=34 of the CHORUS/DELAY racks; no shadow
    // under the cabinet (compact head with the model name kept only in the
    // selector row above the tuner and in the channel status line).
    const juce::Rectangle<float> head (34.0f, ampHeadTop, 373.0f, ampHeadHeight);
    const auto gold = juce::Colour (0xffc9a86a);
    const auto tolex = juce::Colour (0xff171514);
    const auto grilleDark = juce::Colour (0xff211c17);

    // Cabinet shell.
    g.setColour (tolex);
    g.fillRoundedRectangle (head, 12.0f);
    g.setColour (gold.withAlpha (0.32f));
    g.drawRoundedRectangle (head.reduced (0.5f), 12.0f, 1.2f);

    // Stitched piping around the front.
    g.setColour (gold.withAlpha (0.20f));
    g.drawRoundedRectangle (head.reduced (7.0f), 8.0f, 1.0f);

    // Control panel face (dark brushed metal behind the six knobs), compact
    // below the captions so the controls sit visually centred.
    const juce::Rectangle<float> controlFace (46.0f, 320.0f, 349.0f, 78.0f);
    juce::ColourGradient faceGrad (juce::Colour (0xff302c28), controlFace.getX(), controlFace.getY(),
                                   juce::Colour (0xff1c1a18), controlFace.getX(), controlFace.getBottom(), false);
    g.setGradientFill (faceGrad);
    g.fillRoundedRectangle (controlFace, 6.0f);
    g.setColour (gold.withAlpha (0.40f));
    g.drawRoundedRectangle (controlFace, 6.0f, 1.0f);
    g.setColour (gold.withAlpha (0.28f));
    g.fillRect (controlFace.getX() + 10.0f, 325.0f, controlFace.getWidth() - 20.0f, 1.0f);
    g.fillRect (controlFace.getX() + 10.0f, controlFace.getBottom() - 6.0f,
                controlFace.getWidth() - 20.0f, 1.0f);

    // Speaker grille cloth with woven cross-hatch (shorter cabinet).
    const juce::Rectangle<float> grille (52.0f, ampGrilleTop, 337.0f, ampGrilleHeight);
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

    // Logo badge on the grille (no model name drawn inside the amp head).
    const juce::Rectangle<float> badge (grille.getCentreX() - 58.0f, grille.getY() + 10.0f, 116.0f, 32.0f);
    g.setColour (juce::Colour (0xff141210).withAlpha (0.86f));
    g.fillRoundedRectangle (badge, 5.0f);
    g.setColour (gold.withAlpha (0.70f));
    g.drawRoundedRectangle (badge, 5.0f, 1.2f);
    theme::drawText (g, "TR-256",
                     { badge.getX(), badge.getY() - 1.0f, badge.getWidth(), badge.getHeight() },
                     juce::Justification::centred,
                     theme::font (theme::Weight::semibold, 18.0f, 0.22f),
                     cream);
    } // headState

    // ---- Two minimal colour-coded post-amp racks (no section title) --------
    auto drawRack = [&] (float y, const juce::String& title, bool on,
                         juce::Colour accentColour)
    {
        const juce::Rectangle<float> rack (left, y, contentWidth, postFxRackHeight);
        const float accentAlpha = on ? 1.0f : 0.38f;

        // Minimal tinted card with a thin accent outline (blue / lilac).
        g.setColour (juce::Colours::black.withAlpha (on ? 0.20f : 0.13f));
        g.fillRoundedRectangle (rack, 10.0f);
        g.setColour (accentColour.withAlpha (on ? 0.10f : 0.035f));
        g.fillRoundedRectangle (rack, 10.0f);
        g.setColour (accentColour.withAlpha (on ? 0.52f : 0.18f));
        g.drawRoundedRectangle (rack.reduced (0.5f), 10.0f, 1.0f);

        // Small accent dot + coloured title, with no verbose footer text.
        g.setColour (accentColour.withAlpha (on ? 0.95f : 0.40f));
        g.fillEllipse (rack.getX() + 15.0f, rack.getY() + 13.0f, 6.0f, 6.0f);

        theme::drawText (g, title,
                         { rack.getX() + 27.0f, rack.getY() + 9.0f, 180.0f, 16.0f },
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::semibold, 10.5f, 0.14f),
                         accentColour.withAlpha (accentAlpha));

        g.setColour (accentColour.withAlpha (on ? 0.22f : 0.09f));
        g.fillRect (rack.getX() + 16.0f, rack.getY() + 38.0f,
                    rack.getWidth() - 32.0f, 1.0f);
    };

    drawRack (postFxRackTop, "CHORUS", s.ampChorusOn, chorusRackColour());
    const float delayRackY = postFxRackTop + postFxRackHeight + postFxRackGap;
    drawRack (delayRackY, "DELAY", s.ampDelayOn, delayRackColour());

    if (s.ampDelaySync)
    {
        const float bpm = juce::jlimit (30.0f, 300.0f,
            params.metronomeBpm.load (std::memory_order_relaxed));
        const float syncMs = delaySyncTimeMsFor (s.ampDelayDivision, bpm);
        const auto syncText = juce::String ("SYNC ")
                              + delaySyncDivisionName (s.ampDelayDivision)
                              + "  -  "
                              + juce::String (juce::roundToInt (syncMs)) + " MS";
        theme::drawText (g, syncText,
                         { left + 16.0f, delayRackY + postFxRackHeight - 24.0f,
                           contentWidth - 32.0f, 14.0f },
                         juce::Justification::centred,
                         theme::font (theme::Weight::medium, 9.0f, 0.10f),
                         delayRackColour().withAlpha (s.ampDelayOn ? 0.82f : 0.42f));
    }

    g.setFont (theme::font (theme::Weight::regular, 12.0f, 0.02f));
    g.setColour (cream.withAlpha (0.56f));
    g.drawFittedText ("Amp panel - values are saved with the project and included in undo/redo.",
                      juce::Rectangle<int> ((int) left, getHeight() - 54, (int) contentWidth, 38),
                      juce::Justification::centredLeft, 2, 0.90f);
}

} // namespace tr256
