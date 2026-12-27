#pragma once

#include <array>
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/Parameters.h"
#include "Theme.h"
#include "Widgets.h"

namespace seis
{

class AudioEngine;
class AmpTunerDisplay;

/** Right-side minimalist "HACK" amp-head editor attached beside the 1820x1080
    console, using the skin's Painel-lateral.png artwork (441x1080) as its
    background. The amp is a per-channel insert (HACK ON/OFF button filling the
    right half beside the INPUT IN1/IN2 tuner selector) that works on any source, including sampled
    instruments; it chooses the amp type (CLEAN/CRUNCH/LEAD/BASS), six knobs
    (GAIN, BASS, MID, TREBLE, PRESENCE, MASTER), compact input / cabinet /
    bypass switches above the amp type row, and two colour-coded minimal
    post-amp FX racks (CHORUS blue: RATE/DEPTH/MIX; DELAY lilac:
    TIME/FDBK/TONE/MIX), each with its own ON/OFF toggle. A chromatic tuner above the amp head monitors the
    raw IN1/IN2 input selected for the channel. All values are per-channel
    parameters stored in the .rec and included in undo/redo. */
class AmpPanel final : public juce::Component
{
public:
    static constexpr int preferredWidth = 441;
    static constexpr int preferredHeight = 1080;

    AmpPanel (Parameters& parameters, AudioEngine& engine);
    ~AmpPanel() override;

    void refreshThemeColours();
    void setTrack (int index);
    int getTrack() const noexcept { return trackIndex; }
    void syncFromParameters();

    std::function<void()> onCloseRequested;
    std::function<void (int)> onTrackSelected;
    std::function<void()> onParameterChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void notifyChanged();

    Parameters& params;
    std::unique_ptr<AmpTunerDisplay> tunerDisplay;
    int trackIndex { 0 };
    bool updating { false };

    MarkerButton closeButton;
    std::array<std::unique_ptr<MarkerButton>, numTracks> channelButtons;
    std::array<std::unique_ptr<MarkerButton>, numAmpModels> modelButtons;

    Knob gainKnob;
    Knob bassKnob;
    Knob midKnob;
    Knob trebleKnob;
    Knob presenceKnob;
    Knob masterKnob;

    // Separate post-amp FX racks: chorus (rate/depth/mix) and delay
    // (time/feedback/tone/mix), each with its own enable toggle button.
    Knob chorusRateKnob;
    Knob chorusDepthKnob;
    Knob chorusMixKnob;
    Knob delayTimeKnob;
    Knob delayFeedbackKnob;
    Knob delayToneKnob;
    Knob delayMixKnob;
    MarkerButton chorusOnButton;
    MarkerButton delayOnButton;
    MarkerButton delaySyncButton;

    MarkerButton in1Button;
    MarkerButton in2Button;
    MarkerButton ampInsertButton;
    MarkerButton bypassButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmpPanel)
};

} // namespace seis
