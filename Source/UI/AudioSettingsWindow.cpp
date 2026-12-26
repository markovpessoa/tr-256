#include "AudioSettingsWindow.h"

#include <vector>

#include "../AppInfo.h"
#include "../Audio/AudioEngine.h"
#include "Theme.h"

namespace seis
{

namespace
{
    constexpr int midiSectionHeight = 76;
}

class AudioSettingsWindow::Content final : public juce::Component,
                                          private juce::Timer
{
public:
    Content (AudioEngine& engineToUse,
             juce::LookAndFeel& lookAndFeel,
             std::function<void()> closeCallback)
        : engine (engineToUse),
          selector (engineToUse.getDeviceManager(), 0, 2, 1, 2, false, false, false, false),
          onClose (std::move (closeCallback))
    {
        setLookAndFeel (&lookAndFeel);

        addAndMakeVisible (selector);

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

        midiRefreshButton.setButtonText ("REFRESH");
        midiRefreshButton.onClick = [this] { refreshMidiInputs(); };
        addAndMakeVisible (midiRefreshButton);

        closeButton.setButtonText ("CLOSE");
        closeButton.onClick = [this] { if (onClose != nullptr) onClose(); };
        addAndMakeVisible (closeButton);

        refreshMidiList();
        updateMidiStatus (true);
        lastMessageCount = engine.getMidiMessageCount();
        lastDeviceSignature = currentDeviceSignature();
        startTimerHz (20);
    }

    ~Content() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void refreshMidiInputs()
    {
        engine.refreshMidiInput();
        refreshMidiList();
        updateMidiStatus (true);
        lastDeviceSignature = currentDeviceSignature();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colours::bg);

        const auto bounds = getLocalBounds().toFloat();
        theme::drawPanel (g, bounds, 10.0f, 1.5f);

        theme::drawText (g, "SETTINGS",
                         { 20.0f, 14.0f, (float) getWidth() - 150.0f, 22.0f },
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::semibold, 15.0f, 0.08f),
                         theme::colours::text);

        theme::drawText (g, "v" + app::version,
                         { (float) getWidth() - 120.0f, 14.0f, 100.0f, 22.0f },
                         juce::Justification::centredRight,
                         theme::font (theme::Weight::medium, 9.0f, 0.08f),
                         theme::colours::mute);

        theme::drawText (g, "DRIVER   -   DEVICE   -   SAMPLE RATE   -   BUFFER",
                         { 20.0f, 38.0f, (float) getWidth() - 40.0f, 14.0f },
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::medium, 8.5f, 0.12f),
                         theme::colours::mute);

        g.setColour (theme::colours::stroke2);
        g.fillRect (20.0f, 58.0f, (float) getWidth() - 40.0f, 1.0f);

        // MIDI input section (built-in virtual instruments).
        const auto midi = getMidiArea();

        theme::drawText (g, "MIDI INPUT   -   USB CONTROLLER   -   NOTE ON/OFF + SUSTAIN (CC64)",
                         midi.withHeight (14).toFloat(),
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::medium, 8.5f, 0.12f),
                         theme::colours::mute);

        const bool open = engine.getCurrentMidiInputIdentifier().isNotEmpty();
        const auto dotColour = activityShown ? theme::colours::green
                                              : (open ? theme::colours::blue : theme::colours::stroke);
        theme::drawDot (g,
                        { (float) midi.getX() + 4.0f,
                          (float) (midi.getY() + 18 + 28 + 4 + 8) },
                        7.0f, dotColour);

        theme::drawText (g, midiStatus,
                         { (float) midi.getX() + 16.0f,
                           (float) (midi.getY() + 18 + 28 + 4),
                           (float) midi.getWidth() - 16.0f, 16.0f },
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::medium, 9.5f, 0.04f),
                         open ? theme::colours::text : theme::colours::mute);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (20, 14);
        area.removeFromTop (52);

        auto footer = area.removeFromBottom (38);
        closeButton.setBounds (footer.removeFromRight (100).withSizeKeepingCentre (100, 28));
        area.removeFromBottom (8);

        auto midi = area.removeFromBottom (midiSectionHeight);
        area.removeFromBottom (10);
        selector.setBounds (area);

        auto comboRow = midi.withY (midi.getY() + 18).withHeight (28);
        auto refreshArea = comboRow.removeFromRight (104);
        midiRefreshButton.setBounds (refreshArea.withSizeKeepingCentre (104, 28));
        midiCombo.setBounds (comboRow.withTrimmedRight (10));
    }

private:
    juce::Rectangle<int> getMidiArea() const
    {
        auto area = getLocalBounds().reduced (20, 14);
        area.removeFromTop (52);
        area.removeFromBottom (38);
        area.removeFromBottom (8);
        return area.removeFromBottom (midiSectionHeight);
    }

    void refreshMidiList()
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

    void updateMidiStatus (bool force = false)
    {
        auto status = engine.getMidiInputStatus();

        if (force || status != midiStatus)
        {
            midiStatus = status;
            repaint();
        }
    }

    juce::String currentDeviceSignature() const
    {
        juce::String signature;

        for (const auto& info : AudioEngine::getAvailableMidiInputs())
            signature << info.identifier << "|" << info.name << ";";

        return signature;
    }

    void timerCallback() override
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

        // Only enumerate MIDI ports about once a second (hot-plug refresh).
        if (now - lastDeviceSignatureMs >= 1000.0)
        {
            lastDeviceSignatureMs = now;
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

    AudioEngine& engine;
    juce::AudioDeviceSelectorComponent selector;
    juce::ComboBox midiCombo;
    juce::TextButton midiRefreshButton;
    juce::TextButton closeButton;
    std::vector<juce::String> midiIdentifiers;
    juce::String midiStatus;
    juce::String lastDeviceSignature;
    juce::uint32 lastMessageCount { 0 };
    double activityUntilMs { 0.0 };
    double lastDeviceSignatureMs { 0.0 };
    bool activityShown { false };
    std::function<void()> onClose;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Content)
};

AudioSettingsWindow::AudioSettingsWindow (AudioEngine& engine,
                                          juce::LookAndFeel& lookAndFeel,
                                          std::function<void()> onClosed)
    : juce::DocumentWindow (utf8 ("Settings - ") + app::name,
                            theme::colours::windowBackground,
                            juce::DocumentWindow::allButtons),
      onClosedCallback (std::move (onClosed))
{
    setUsingNativeTitleBar (true);
    setContentOwned (new Content (engine, lookAndFeel,
                                  [this] { closeButtonPressed(); }), true);
    setResizable (true, false);
    setResizeLimits (560, 660, 960, 960);
    centreWithSize (640, 760);
    setVisible (true);
}

AudioSettingsWindow::~AudioSettingsWindow()
{
    clearContentComponent();
}

void AudioSettingsWindow::refreshMidiInputs()
{
    if (auto* content = dynamic_cast<Content*> (getContentComponent()))
        content->refreshMidiInputs();
}

void AudioSettingsWindow::closeButtonPressed()
{
    setVisible (false);

    if (onClosedCallback != nullptr)
        onClosedCallback();
}

} // namespace seis
