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

/** Right-side minimalist amp-head editor attached beside the 1820x1080
    console, using the skin's Painel-lateral.png artwork (441x1080) as its
    background. The channel source dropdown has a single AMP insert option;
    this panel chooses the amp type (CLEAN/CRUNCH/LEAD/BASS), six knobs
    (GAIN, BASS, MID, TREBLE, PRESENCE, MASTER) and compact input / cabinet /
    bypass switches. All values are per-channel parameters stored in the .rec
    and included in undo/redo. */
class AmpPanel final : public juce::Component
{
public:
    static constexpr int preferredWidth = 441;
    static constexpr int preferredHeight = 1080;

    explicit AmpPanel (Parameters& parameters);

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

    MarkerButton in1Button;
    MarkerButton in2Button;
    MarkerButton cabButton;
    MarkerButton bypassButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmpPanel)
};

} // namespace seis
