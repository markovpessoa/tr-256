#pragma once

#include <functional>

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace seis
{

/**
    Non-modal audio settings window: driver, device, channels, sample rate and
    buffer size through JUCE's AudioDeviceSelectorComponent, dressed in the
    Seis palette.
*/
class AudioSettingsWindow final : public juce::DocumentWindow
{
public:
    AudioSettingsWindow (juce::AudioDeviceManager& deviceManager,
                         juce::LookAndFeel& lookAndFeel,
                         std::function<void()> onClosed);

    ~AudioSettingsWindow() override;

    void closeButtonPressed() override;

private:
    class Content;

    std::function<void()> onClosedCallback;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSettingsWindow)
};

} // namespace seis
