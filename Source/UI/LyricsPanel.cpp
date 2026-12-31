#include "LyricsPanel.h"

#include "Skin3D.h"

namespace tr256
{

namespace
{
    constexpr int sideMargin = 28;
    constexpr int editorTop = 90;
    constexpr int footerHeight = 48;
    constexpr int innerInset = 6;

    void styleEditor (juce::TextEditor& text)
    {
        const auto cream = theme::light::cream;

        text.setMultiLine (true, true);
        text.setReturnKeyStartsNewLine (true);
        text.setScrollbarsShown (true);
        text.setPopupMenuEnabled (true);
        text.setLineSpacing (1.35f);
        text.setFont (theme::font (theme::Weight::regular, 16.0f, 0.01f));
        text.setIndents (innerInset, innerInset);
        text.setTextToShowWhenEmpty ("Write song lyrics and notes here...", cream.withAlpha (0.45f));
        text.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        text.setColour (juce::TextEditor::textColourId, cream);
        text.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        text.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        text.setColour (juce::TextEditor::highlightColourId, cream.withAlpha (0.24f));
        text.setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
        text.setColour (juce::CaretComponent::caretColourId, cream);
        text.setColour (juce::ScrollBar::thumbColourId, cream.withAlpha (0.42f));
        text.setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
    }
}

LyricsPanel::LyricsPanel()
    : closeButton ("X", theme::light::cream)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);

    styleEditor (editor);
    addAndMakeVisible (editor);
    addAndMakeVisible (closeButton);

    closeButton.setWarmNeutralStyle (true);
    closeButton.setTooltip ("Close lyrics and notes panel");

    editor.onTextChange = [this]
    {
        repaint();
        if (onTextChanged != nullptr)
            onTextChanged();
    };

    closeButton.onClick = [this]
    {
        if (onCloseRequested != nullptr)
            onCloseRequested();
    };
}

void LyricsPanel::refreshThemeColours()
{
    closeButton.setAccentColour (theme::light::cream);
    styleEditor (editor);
    repaint();
}

void LyricsPanel::setContent (const juce::String& text)
{
    editor.setText (text, false);
    repaint();
}

juce::String LyricsPanel::getContent() const
{
    return editor.getText();
}

void LyricsPanel::focusEditor()
{
    editor.grabKeyboardFocus();
}

void LyricsPanel::resized()
{
    closeButton.setBounds (preferredWidth - 34 - 30, 24, 30, 28);

    editorArea = { sideMargin, editorTop,
                   preferredWidth - 2 * sideMargin,
                   preferredHeight - editorTop - footerHeight };
    editor.setBounds (editorArea);
}

void LyricsPanel::paint (juce::Graphics& g)
{
    const auto& artwork = skin3d::lyricsPanelImage();

    if (! artwork.isNull())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageWithin (artwork, 0, 0, getWidth(), getHeight(),
                           juce::Justification::centred, false);
    }
    else
    {
        g.fillAll (juce::Colour (0xff101010));
    }

    const auto cream = theme::light::cream;
    const float left = 34.0f;
    const float right = (float) getWidth() - 34.0f;
    const float contentWidth = right - left;

    theme::drawText (g, "LYRICS & NOTES",
                     { left, 24.0f, contentWidth - 46.0f, 28.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 18.0f, 0.08f),
                     cream);

    theme::drawText (g, "WRITE LYRICS AND NOTES",
                     { left, 53.0f, contentWidth - 46.0f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 10.5f, 0.14f),
                     cream.withAlpha (0.58f));

    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (left, 78.0f, contentWidth, 1.0f);

    theme::drawText (g, "Saved automatically with the project.",
                     { left, (float) (getHeight() - 42), contentWidth - 112.0f, 20.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::regular, 12.0f, 0.03f),
                     cream.withAlpha (0.62f));

    const auto count = juce::String (editor.getText().length()) + " chars";
    theme::drawText (g, count,
                     { left, (float) (getHeight() - 42), contentWidth, 20.0f },
                     juce::Justification::centredRight,
                     theme::font (theme::Weight::regular, 12.0f, 0.04f),
                     cream.withAlpha (0.62f));
}

} // namespace tr256
