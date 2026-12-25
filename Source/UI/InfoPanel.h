#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Widgets.h"

namespace seis
{

/**
    Rear-panel "back of the device" view opened from the toolbar INFO button.
    Draws the active skin's backplate illustration (embedded per skin, with
    optional external backplate.png override) and overlays the quick operating
    guide / effect parameter reference on the central service label.
*/
class InfoPanel final : public juce::Component
{
public:
    InfoPanel();

    void refreshThemeColours();

    std::function<void()> onCloseRequested;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    MarkerButton closeButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InfoPanel)
};

} // namespace seis
