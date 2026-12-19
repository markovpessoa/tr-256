#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace seis
{

/** LookAndFeel for the standard JUCE widgets (audio settings window, editors,
    popup menus) using the same dark palette as the Seis panel. */
class SeisLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    SeisLookAndFeel();
    ~SeisLookAndFeel() override = default;
};

} // namespace seis
