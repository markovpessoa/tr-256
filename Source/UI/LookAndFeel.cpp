#include "LookAndFeel.h"

#include <cmath>

#include "Theme.h"

namespace tr256
{

namespace
{
    constexpr int menuBorderSize = 5;
    constexpr int menuItemHeight = 21;
    constexpr int menuSeparatorHeight = 7;
    constexpr int menuSectionHeaderHeight = 17;
    constexpr int menuTextLeft = 17;   // selection-dot gutter + gap
    constexpr int menuTextRight = 8;

    juce::Font menuHintFont()
    {
        return theme::font (theme::Weight::regular, 9.0f, 0.02f);
    }

    juce::Font menuSectionFont()
    {
        return theme::font (theme::Weight::semibold, 8.5f, 0.12f);
    }
}

TR256LookAndFeel::TR256LookAndFeel()
{
    refreshThemeColours();
}

void TR256LookAndFeel::refreshThemeColours()
{
    namespace c = theme::colours;

    setColour (juce::PopupMenu::backgroundColourId, c::bg);
    setColour (juce::PopupMenu::textColourId, c::text);
    setColour (juce::PopupMenu::headerTextColourId, c::mute);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, c::stroke);
    setColour (juce::PopupMenu::highlightedTextColourId, c::text);

    setColour (juce::ComboBox::backgroundColourId, c::bg);
    setColour (juce::ComboBox::textColourId, c::text);
    setColour (juce::ComboBox::outlineColourId, c::stroke);
    setColour (juce::ComboBox::arrowColourId, c::mute);
    setColour (juce::ComboBox::focusedOutlineColourId, c::blue);

    setColour (juce::TextButton::buttonColourId, c::bg);
    setColour (juce::TextButton::buttonOnColourId, c::stroke);
    setColour (juce::TextButton::textColourOffId, c::text);
    setColour (juce::TextButton::textColourOnId, c::text);

    setColour (juce::ToggleButton::textColourId, c::text);
    setColour (juce::ToggleButton::tickColourId, c::green);
    setColour (juce::ToggleButton::tickDisabledColourId, c::stroke);

    setColour (juce::Label::textColourId, c::text);
    setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);

    setColour (juce::TextEditor::backgroundColourId, c::stroke2);
    setColour (juce::TextEditor::textColourId, c::text);
    setColour (juce::TextEditor::outlineColourId, c::stroke);
    setColour (juce::TextEditor::focusedOutlineColourId, c::blue);
    setColour (juce::TextEditor::highlightColourId, c::blue.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, c::text);

    setColour (juce::ListBox::backgroundColourId, c::bg);
    setColour (juce::ListBox::textColourId, c::text);
    setColour (juce::ListBox::outlineColourId, c::stroke);

    setColour (juce::ScrollBar::thumbColourId, c::stroke);
    setColour (juce::ScrollBar::trackColourId, c::bg);

    setColour (juce::GroupComponent::outlineColourId, c::stroke);
    setColour (juce::GroupComponent::textColourId, c::mute);

    setColour (juce::AlertWindow::backgroundColourId, c::bg);
    setColour (juce::AlertWindow::textColourId, c::text);
    setColour (juce::AlertWindow::outlineColourId, c::stroke);

    setColour (juce::Slider::trackColourId, c::blue);
    setColour (juce::Slider::backgroundColourId, c::stroke2);
    setColour (juce::Slider::thumbColourId, c::text);
    setColour (juce::Slider::rotarySliderFillColourId, c::blue);
    setColour (juce::Slider::rotarySliderOutlineColourId, c::stroke);
}

juce::Font TR256LookAndFeel::getPopupMenuFont()
{
    return theme::font (theme::Weight::medium, 11.0f, 0.03f);
}

int TR256LookAndFeel::getPopupMenuBorderSize()
{
    return menuBorderSize;
}

void TR256LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    // The popup window is opaque on Windows, so the rounded card sits on the
    // window background colour (the unpainted corners blend into the app).
    g.fillAll (theme::colours::windowBackground);

    const juce::Rectangle<float> area (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f);
    g.setColour (theme::colours::bg);
    g.fillRoundedRectangle (area, 6.0f);
    g.setColour (theme::colours::stroke);
    g.drawRoundedRectangle (area, 6.0f, 1.0f);
}

void TR256LookAndFeel::drawCallOutBoxBackground (juce::CallOutBox& box,
                                                juce::Graphics& g,
                                                const juce::Path& path,
                                                juce::Image& cachedImage)
{
    if (cachedImage.isNull())
    {
        cachedImage = juce::Image (juce::Image::ARGB, box.getWidth(), box.getHeight(), true);

        juce::Graphics shadowGraphics (cachedImage);
        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 10, { 0, 3 })
            .drawForPath (shadowGraphics, path);
    }

    g.setColour (juce::Colours::black);
    g.drawImageAt (cachedImage, 0, 0);
    g.setColour (theme::colours::bg);
    g.fillPath (path);
    g.setColour (theme::colours::stroke);
    g.strokePath (path, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
}

void TR256LookAndFeel::drawPopupMenuItem (juce::Graphics& g,
                                         const juce::Rectangle<int>& area,
                                         bool isSeparator,
                                         bool isActive,
                                         bool isHighlighted,
                                         bool isTicked,
                                         bool hasSubMenu,
                                         const juce::String& text,
                                         const juce::String& shortcutKeyText,
                                         const juce::Drawable* icon,
                                         const juce::Colour* textColour)
{
    juce::ignoreUnused (hasSubMenu, icon);

    if (isSeparator)
    {
        g.setColour (theme::colours::stroke.withAlpha (0.6f));
        g.fillRect ((float) area.getX() + 9.0f, (float) area.getCentreY(),
                    (float) area.getWidth() - 18.0f, 1.0f);
        return;
    }

    const bool highlighted = isHighlighted && isActive;

    if (highlighted)
    {
        g.setColour (theme::colours::blue.withAlpha (0.18f));
        g.fillRoundedRectangle (area.toFloat().reduced (1.0f, 0.5f), 4.5f);
    }

    const float fade = isActive ? 1.0f : 0.45f;
    const auto baseText = textColour != nullptr ? *textColour
                                                : findColour (juce::PopupMenu::textColourId);

    if (isTicked)
        theme::drawDot (g, { (float) area.getX() + 10.0f, (float) area.getCentreY() }, 4.5f,
                        theme::colours::blue.withAlpha (fade));

    auto textArea = area.withTrimmedLeft (menuTextLeft).withTrimmedRight (menuTextRight);

    if (shortcutKeyText.isNotEmpty())
    {
        const auto hintFont = menuHintFont();
        const int hintWidth = (int) std::ceil (theme::textWidth (hintFont, shortcutKeyText));
        auto hintArea = textArea.removeFromRight (hintWidth + 2);

        theme::drawText (g, shortcutKeyText, hintArea.toFloat(), juce::Justification::centredRight,
                         hintFont, theme::colours::mute.withAlpha ((highlighted ? 1.0f : 0.8f) * fade));
    }

    theme::drawText (g, text, textArea.toFloat(), juce::Justification::centredLeft,
                     getPopupMenuFont(), baseText.withMultipliedAlpha (fade));
}

void TR256LookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g,
                                                  const juce::Rectangle<int>& area,
                                                  const juce::String& sectionName)
{
    const auto dot = sectionName.containsIgnoreCase ("instrument") ? theme::colours::orange
                     : (sectionName.containsIgnoreCase ("drum") ? theme::colours::coral
                                                                : theme::colours::blue);

    theme::drawDot (g, { (float) area.getX() + 10.0f, (float) area.getCentreY() }, 4.0f,
                    dot.withAlpha (0.9f));
    theme::drawText (g, sectionName.toUpperCase(),
                     area.withTrimmedLeft (menuTextLeft).toFloat(),
                     juce::Justification::centredLeft, menuSectionFont(), theme::colours::mute);
}

void TR256LookAndFeel::getIdealPopupMenuItemSize (const juce::String& text,
                                                 bool isSeparator,
                                                 int standardMenuItemHeight,
                                                 int& idealWidth,
                                                 int& idealHeight)
{
    if (isSeparator)
    {
        idealWidth = 40;
        idealHeight = menuSeparatorHeight;
        return;
    }

    idealHeight = standardMenuItemHeight > 0 ? juce::jmax (18, standardMenuItemHeight)
                                             : menuItemHeight;
    idealWidth = (int) std::ceil (theme::textWidth (getPopupMenuFont(), text))
                 + menuTextLeft + menuTextRight + 4;
}

void TR256LookAndFeel::getIdealPopupMenuSectionHeaderSizeWithOptions (const juce::String& text,
                                                                     int standardMenuItemHeight,
                                                                     int& idealWidth,
                                                                     int& idealHeight,
                                                                     const juce::PopupMenu::Options&)
{
    juce::ignoreUnused (standardMenuItemHeight);

    idealHeight = menuSectionHeaderHeight;
    idealWidth = (int) std::ceil (theme::textWidth (menuSectionFont(), text.toUpperCase()))
                 + menuTextLeft + 10;
}

} // namespace tr256
