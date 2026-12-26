#pragma once

#include <functional>

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace seis
{

class AudioEngine;

/**
    Non-modal settings window: driver, device, channels, sample rate and
    buffer size through JUCE's AudioDeviceSelectorComponent, plus a MIDI input
    selector for the built-in virtual instruments, dressed in the Seis palette.
    (The interface skin is fixed to Analog_01 while Light is being redone.)
*/
class AudioSettingsWindow final : public juce::DocumentWindow
{
public:
    AudioSettingsWindow (AudioEngine& engine,
                         juce::LookAndFeel& lookAndFeel,
                         std::function<void()> onClosed);

    ~AudioSettingsWindow() override;

    void closeButtonPressed() override;

    /** Re-enumerates MIDI ports and refreshes the selector/status. */
    void refreshMidiInputs();

private:
    class Content;

    std::function<void()> onClosedCallback;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSettingsWindow)
};

} // namespace seis
