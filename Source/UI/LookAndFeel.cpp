#include "LookAndFeel.h"

#include "Theme.h"

namespace seis
{

SeisLookAndFeel::SeisLookAndFeel()
{
    namespace c = theme::colours;

    setColour (juce::PopupMenu::backgroundColourId, c::bg);
    setColour (juce::PopupMenu::textColourId, c::text);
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

} // namespace seis
