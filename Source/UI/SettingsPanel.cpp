#include "SettingsPanel.h"

#include "../AppInfo.h"
#include "../Audio/AudioEngine.h"
#include "Skin3D.h"

namespace tr256
{

namespace
{
    constexpr int sidePadding = 28;
    constexpr int selectorHeight = 380;
    constexpr int midiTop = 500;

    // The JUCE selector right-aligns its labels against the combo column; a
    // slightly smaller Rubik label font keeps a comfortable left margin on
    // the 441 px drawer without narrowing the combo boxes.
    void applyCompactSelectorFonts (juce::Component& component)
    {
        for (int i = 0; i < component.getNumChildComponents(); ++i)
        {
            auto* child = component.getChildComponent (i);

            if (auto* label = dynamic_cast<juce::Label*> (child))
                label->setFont (theme::font (theme::Weight::regular, 12.6f, 0.005f));

            applyCompactSelectorFonts (*child);
        }
    }
}

SettingsPanel::SettingsPanel (AudioEngine& engineToUse)
    : engine (engineToUse),
      selector (engineToUse.getDeviceManager(), 0, 2, 1, 2, false, false, false, false),
      midiRefreshButton ("REFRESH", theme::light::cream),
      closeButton ("X", theme::light::cream)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);

    addAndMakeVisible (selector);
    applyCompactSelectorFonts (selector);

    midiCombo.setTooltip ("MIDI input used by the built-in virtual instruments (PIANO, S.PIANO, S.BASS)");
    midiCombo.onChange = [this]
    {
        const int index = midiCombo.getSelectedId() - 1;

        if (index >= 0 && index < (int) midiIdentifiers.size())
        {
            engine.setMidiInputDevice (midiIdentifiers[(size_t) index]);
            updateMidiStatus (true);
        }
    };
    addAndMakeVisible (midiCombo);

    midiRefreshButton.setWarmNeutralStyle (true);
    midiRefreshButton.setTooltip ("Rescan MIDI input ports and reopen the selected one");
    midiRefreshButton.onClick = [this] { refreshMidiInputs(); };
    addAndMakeVisible (midiRefreshButton);

    closeButton.setWarmNeutralStyle (true);
    closeButton.setTooltip ("Close settings panel");
    closeButton.onClick = [this]
    {
        if (onCloseRequested != nullptr)
            onCloseRequested();
    };
    addAndMakeVisible (closeButton);

    refreshMidiList();
    updateMidiStatus (true);
    lastMessageCount = engine.getMidiMessageCount();
    lastDeviceSignature = currentDeviceSignature();
    refreshThemeColours();
    startTimerHz (20);
}

SettingsPanel::~SettingsPanel()
{
    stopTimer();
}

void SettingsPanel::refreshThemeColours()
{
    applyCompactSelectorFonts (selector);
    const auto cream = theme::light::cream;
    closeButton.setAccentColour (cream);
    closeButton.setWarmNeutralStyle (true);
    midiRefreshButton.setAccentColour (cream);
    midiRefreshButton.setWarmNeutralStyle (true);
    repaint();
}

void SettingsPanel::refreshMidiInputs()
{
    applyCompactSelectorFonts (selector);
    engine.refreshMidiInput();
    refreshMidiList();
    updateMidiStatus (true);
    lastDeviceSignature = currentDeviceSignature();
}

void SettingsPanel::refreshMidiList()
{
    const auto devices = AudioEngine::getAvailableMidiInputs();
    const auto currentId = engine.getCurrentMidiInputIdentifier();

    midiIdentifiers.clear();
    midiIdentifiers.emplace_back();

    midiCombo.clear (juce::dontSendNotification);
    midiCombo.addItem ("Off", 1);

    int selectedId = 1;

    for (int i = 0; i < devices.size(); ++i)
    {
        const auto& info = devices.getReference (i);
        midiCombo.addItem (info.name, i + 2);
        midiIdentifiers.push_back (info.identifier);

        if (info.identifier == currentId)
            selectedId = i + 2;
    }

    midiCombo.setSelectedId (selectedId, juce::dontSendNotification);
}

void SettingsPanel::updateMidiStatus (bool force)
{
    const auto status = engine.getMidiInputStatus();

    if (force || status != midiStatus)
    {
        midiStatus = status;
        repaint();
    }
}

juce::String SettingsPanel::currentDeviceSignature() const
{
    juce::String signature;

    for (const auto& info : AudioEngine::getAvailableMidiInputs())
        signature << info.identifier << "|" << info.name << ";";

    return signature;
}

void SettingsPanel::timerCallback()
{
    if (! isShowing())
        return;

    const double now = juce::Time::getMillisecondCounterHiRes();
    const auto count = engine.getMidiMessageCount();

    if (count != lastMessageCount)
    {
        lastMessageCount = count;
        activityUntilMs = now + 350.0;
    }

    const bool active = now < activityUntilMs;

    if (active != activityShown)
    {
        activityShown = active;
        repaint();
    }

    updateMidiStatus();

    // Enumerate MIDI ports about once a second (hot-plug refresh).
    if (now - lastDeviceSignatureMs >= 1000.0)
    {
        lastDeviceSignatureMs = now;
        // The JUCE selector can rebuild its labels when the device type
        // changes; keep the compact label font applied.
        applyCompactSelectorFonts (selector);
        const auto signature = currentDeviceSignature();

        if (signature != lastDeviceSignature)
        {
            lastDeviceSignature = signature;
            engine.refreshMidiInput();
            refreshMidiList();
            updateMidiStatus (true);
        }
    }
}

void SettingsPanel::resized()
{
    closeButton.setBounds (preferredWidth - 34 - 30, 24, 30, 28);
    selector.setBounds (18, 112, preferredWidth - 36, selectorHeight);

    const int contentLeft = 34;
    const int contentWidth = preferredWidth - 2 * contentLeft;
    const int refreshWidth = 100;
    const int gap = 8;

    midiCombo.setBounds (contentLeft, midiTop + 56,
                         contentWidth - refreshWidth - gap, 28);
    midiRefreshButton.setBounds (contentLeft + contentWidth - refreshWidth,
                                 midiTop + 56, refreshWidth, 28);
    applyCompactSelectorFonts (selector);
}

void SettingsPanel::paint (juce::Graphics& g)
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
    const float left = 34.0f;
    const float right = (float) getWidth() - 34.0f;
    const float contentWidth = right - left;

    theme::drawText (g, "SETTINGS",
                     { left, 24.0f, contentWidth - 46.0f, 28.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 18.0f, 0.08f),
                     cream);

    theme::drawText (g, "AUDIO DEVICE & MIDI INPUT",
                     { left, 53.0f, contentWidth - 46.0f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 10.5f, 0.14f),
                     cream.withAlpha (0.58f));

    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (left, 78.0f, contentWidth, 1.0f);

    theme::drawText (g, "AUDIO DEVICE",
                     { left, 90.0f, contentWidth, 14.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 9.5f, 0.12f),
                     cream.withAlpha (0.52f));

    // Divider below the JUCE device selector.
    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (left, 486.0f, contentWidth, 1.0f);

    theme::drawText (g, "MIDI INPUT",
                     { left, (float) midiTop, contentWidth, 14.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 9.5f, 0.12f),
                     cream.withAlpha (0.52f));

    g.setFont (theme::font (theme::Weight::regular, 12.5f, 0.01f));
    g.setColour (cream.withAlpha (0.64f));
    g.drawFittedText ("USB controller - Note On/Off + sustain (CC64) for the virtual instruments",
                      juce::Rectangle<int> ((int) left, midiTop + 16, (int) contentWidth, 36),
                      juce::Justification::topLeft, 2, 0.90f);

    const bool open = engine.getCurrentMidiInputIdentifier().isNotEmpty();
    const auto dotColour = activityShown ? theme::colours::green
                                         : (open ? theme::colours::blue : theme::colours::stroke);
    theme::drawDot (g, { left + 4.0f, (float) (midiTop + 116) }, 7.0f, dotColour);

    theme::drawText (g, midiStatus,
                     { left + 16.0f, (float) (midiTop + 107), contentWidth - 16.0f, 20.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 11.5f, 0.03f),
                     open ? cream : cream.withAlpha (0.58f));

    // Info card.
    const juce::Rectangle<float> info (left, 666.0f, contentWidth, 190.0f);
    g.setColour (juce::Colours::black.withAlpha (0.26f));
    g.fillRoundedRectangle (info, 8.0f);
    g.setColour (cream.withAlpha (0.12f));
    g.drawRoundedRectangle (info, 8.0f, 1.0f);

    theme::drawText (g, "APPLIED IMMEDIATELY",
                     { info.getX() + 14.0f, info.getY() + 12.0f, info.getWidth() - 28.0f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 9.5f, 0.12f),
                     cream.withAlpha (0.72f));

    g.setFont (theme::font (theme::Weight::regular, 12.5f, 0.01f));
    g.setColour (cream.withAlpha (0.76f));
    g.drawFittedText ("Driver, audio device, channels, sample rate, buffer and MIDI input are saved automatically in %APPDATA%\\TR-256\\audio-device.xml.",
                      juce::Rectangle<int> ((int) info.getX() + 14, (int) info.getY() + 34,
                                            (int) info.getWidth() - 28, 68),
                      juce::Justification::topLeft, 4, 0.90f);

    theme::drawText (g, "BUILT-IN VIRTUAL INSTRUMENTS",
                     { info.getX() + 14.0f, info.getY() + 112.0f, info.getWidth() - 28.0f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 9.5f, 0.12f),
                     cream.withAlpha (0.72f));

    g.drawFittedText ("PIANO, S.PIANO, S.BASS, KICK, SNARE, HI-HAT, TOMS and CYMBAL receive MIDI from the input selected above.",
                      juce::Rectangle<int> ((int) info.getX() + 14, (int) info.getY() + 134,
                                            (int) info.getWidth() - 28, 46),
                      juce::Justification::topLeft, 3, 0.90f);

    theme::drawText (g, "TR-256 v" + juce::String (app::version) + " - settings panel",
                     { left, (float) (getHeight() - 42), contentWidth, 20.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::regular, 11.5f, 0.02f),
                     cream.withAlpha (0.55f));
}

} // namespace tr256
