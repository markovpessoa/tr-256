#pragma once

#include <functional>

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Skin3D.h"

namespace seis
{

class AudioEngine;

/**
    Non-modal settings window: interface skin selector (Light / Analog_01),
    driver, device, channels, sample rate and buffer size through JUCE's
    AudioDeviceSelectorComponent, plus a MIDI input selector for the built-in
    virtual instruments, dressed in the Seis palette.
*/
class AudioSettingsWindow final : public juce::DocumentWindow
{
public:
    AudioSettingsWindow (AudioEngine& engine,
                         juce::LookAndFeel& lookAndFeel,
                         std::function<void()> onClosed,
                         std::function<skin3d::Skin()> currentSkin = {},
                         std::function<void (skin3d::Skin)> onSkinSelected = {});

    ~AudioSettingsWindow() override;

    void closeButtonPressed() override;

    /** Re-enumerates MIDI ports and refreshes the selector/status. */
    void refreshMidiInputs();

    /** Updates the skin buttons to reflect the active skin. */
    void refreshSkinSelection();

private:
    class Content;

    std::function<void()> onClosedCallback;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSettingsWindow)
};

} // namespace seis
