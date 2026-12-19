#include "AudioSettingsWindow.h"

#include "../AppInfo.h"
#include "Theme.h"

namespace seis
{

class AudioSettingsWindow::Content final : public juce::Component
{
public:
    Content (juce::AudioDeviceManager& deviceManager,
             juce::LookAndFeel& lookAndFeel,
             std::function<void()> closeCallback)
        : selector (deviceManager, 0, 2, 1, 2, false, false, false, false),
          onClose (std::move (closeCallback))
    {
        setLookAndFeel (&lookAndFeel);

        addAndMakeVisible (selector);

        closeButton.setButtonText ("FECHAR");
        closeButton.onClick = [this] { if (onClose != nullptr) onClose(); };
        addAndMakeVisible (closeButton);
    }

    ~Content() override
    {
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colours::bg);

        const auto bounds = getLocalBounds().toFloat();
        theme::drawPanel (g, bounds, 10.0f, 1.5f);

        theme::drawText (g, utf8 ("CONFIGURA\u00c7\u00d5ES DE \u00c1UDIO"),
                         { 20.0f, 14.0f, (float) getWidth() - 150.0f, 22.0f },
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::semibold, 15.0f, 0.08f),
                         theme::colours::text);

        theme::drawText (g, "v" + app::version,
                         { (float) getWidth() - 120.0f, 14.0f, 100.0f, 22.0f },
                         juce::Justification::centredRight,
                         theme::font (theme::Weight::medium, 9.0f, 0.08f),
                         theme::colours::mute);

        theme::drawText (g, utf8 ("DRIVER   -   DISPOSITIVO   -   SAMPLE RATE   -   BUFFER"),
                         { 20.0f, 38.0f, (float) getWidth() - 40.0f, 14.0f },
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::medium, 8.5f, 0.12f),
                         theme::colours::mute);

        g.setColour (theme::colours::stroke2);
        g.fillRect (20.0f, 58.0f, (float) getWidth() - 40.0f, 1.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (20, 14);
        area.removeFromTop (52);

        auto footer = area.removeFromBottom (38);
        closeButton.setBounds (footer.removeFromRight (100).withSizeKeepingCentre (100, 28));
        area.removeFromBottom (8);

        selector.setBounds (area);
    }

private:
    juce::AudioDeviceSelectorComponent selector;
    juce::TextButton closeButton;
    std::function<void()> onClose;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Content)
};

AudioSettingsWindow::AudioSettingsWindow (juce::AudioDeviceManager& deviceManager,
                                          juce::LookAndFeel& lookAndFeel,
                                          std::function<void()> onClosed)
    : juce::DocumentWindow (utf8 ("Audio - ") + app::name,
                            theme::colours::windowBackground,
                            juce::DocumentWindow::allButtons),
      onClosedCallback (std::move (onClosed))
{
    setUsingNativeTitleBar (true);
    setContentOwned (new Content (deviceManager, lookAndFeel, [this] { closeButtonPressed(); }), true);
    setResizable (true, false);
    setResizeLimits (560, 520, 960, 900);
    centreWithSize (640, 620);
    setVisible (true);
}

AudioSettingsWindow::~AudioSettingsWindow()
{
    clearContentComponent();
}

void AudioSettingsWindow::closeButtonPressed()
{
    setVisible (false);

    if (onClosedCallback != nullptr)
        onClosedCallback();
}

} // namespace seis
