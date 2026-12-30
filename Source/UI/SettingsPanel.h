#pragma once

#include <functional>
#include <vector>

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"
#include "Widgets.h"

namespace tr256
{

class AudioEngine;

/**
    Right-side SETTINGS drawer (441 x 1080, same slot and Painel-lateral.png
    artwork as PROJECT / LYRICS / AMP): JUCE AudioDeviceSelectorComponent for
    driver, device, channels, sample rate and buffer, plus the MIDI input
    selector/status/REFRESH used by the built-in virtual instruments.
    Toggled from the SETTINGS toolbar button; closes via the X button.
*/
class SettingsPanel final : public juce::Component,
                            private juce::Timer
{
public:
    static constexpr int preferredWidth = 441;
    static constexpr int preferredHeight = 1080;

    explicit SettingsPanel (AudioEngine& engineToUse);
    ~SettingsPanel() override;

    /** Re-enumerates MIDI ports and refreshes the selector/status. */
    void refreshMidiInputs();
    void refreshThemeColours();

    std::function<void()> onCloseRequested;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshMidiList();
    void updateMidiStatus (bool force = false);
    juce::String currentDeviceSignature() const;

    AudioEngine& engine;
    juce::AudioDeviceSelectorComponent selector;
    juce::ComboBox midiCombo;
    MarkerButton midiRefreshButton;
    MarkerButton closeButton;

    std::vector<juce::String> midiIdentifiers;
    juce::String midiStatus;
    juce::String lastDeviceSignature;
    juce::uint32 lastMessageCount { 0 };
    double activityUntilMs { 0.0 };
    double lastDeviceSignatureMs { 0.0 };
    bool activityShown { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsPanel)
};

} // namespace tr256
