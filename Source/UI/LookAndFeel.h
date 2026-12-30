#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace tr256
{

/** LookAndFeel for the standard JUCE widgets (audio settings window, editors,
    popup menus) using the same dark palette as the TR-256 panel. */
class TR256LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    TR256LookAndFeel();
    ~TR256LookAndFeel() override = default;

    /** Re-applies the theme palette to the standard JUCE widget colours. */
    void refreshThemeColours();

    // Compact dark popup menus shared by the track source dropdown, the track
    // context menu, combo boxes and the audio settings window.
    juce::Font getPopupMenuFont() override;
    int getPopupMenuBorderSize() override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;

    // Same dark card/stroke for the channel colour palette call-out.
    void drawCallOutBoxBackground (juce::CallOutBox&,
                                   juce::Graphics&,
                                   const juce::Path&,
                                   juce::Image&) override;

    void drawPopupMenuItem (juce::Graphics&,
                            const juce::Rectangle<int>& area,
                            bool isSeparator,
                            bool isActive,
                            bool isHighlighted,
                            bool isTicked,
                            bool hasSubMenu,
                            const juce::String& text,
                            const juce::String& shortcutKeyText,
                            const juce::Drawable* icon,
                            const juce::Colour* textColour) override;

    void drawPopupMenuSectionHeader (juce::Graphics&,
                                     const juce::Rectangle<int>& area,
                                     const juce::String& sectionName) override;

    void getIdealPopupMenuItemSize (const juce::String& text,
                                    bool isSeparator,
                                    int standardMenuItemHeight,
                                    int& idealWidth,
                                    int& idealHeight) override;

    void getIdealPopupMenuSectionHeaderSizeWithOptions (const juce::String& text,
                                                        int standardMenuItemHeight,
                                                        int& idealWidth,
                                                        int& idealHeight,
                                                        const juce::PopupMenu::Options& options) override;
};

} // namespace tr256
