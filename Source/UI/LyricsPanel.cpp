#include "LyricsPanel.h"

namespace seis
{

namespace
{
    constexpr int sidePadding = 20;
    constexpr int headerHeight = 64;
    constexpr int footerHeight = 28;
    constexpr int labelHeight = 16;
    constexpr int editorGap = 8;

    void styleEditor (juce::TextEditor& editor, const juce::String& placeholder)
    {
        editor.setMultiLine (true, true);
        editor.setReturnKeyStartsNewLine (true);
        editor.setScrollbarsShown (true);
        editor.setPopupMenuEnabled (true);
        editor.setLineSpacing (1.25f);
        editor.setFont (theme::font (theme::Weight::regular, 12.0f, 0.01f));
        editor.setTextToShowWhenEmpty (placeholder, theme::colours::mute.withAlpha (0.72f));
        editor.setColour (juce::TextEditor::backgroundColourId, theme::colours::windowBackground);
        editor.setColour (juce::TextEditor::textColourId, theme::colours::text);
        editor.setColour (juce::TextEditor::outlineColourId, theme::colours::stroke2);
        editor.setColour (juce::TextEditor::focusedOutlineColourId, theme::colours::blue.withAlpha (0.85f));
        editor.setColour (juce::TextEditor::highlightColourId, theme::colours::blue.withAlpha (0.35f));
        editor.setColour (juce::TextEditor::highlightedTextColourId, theme::colours::text);
    }
}

LyricsPanel::LyricsPanel()
    : closeButton ("X", theme::colours::blue)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);

    styleEditor (lyricsEditor, "Write the song lyrics here...");
    styleEditor (notesEditor, "Song notes, arrangement ideas, credits...");

    addAndMakeVisible (lyricsEditor);
    addAndMakeVisible (notesEditor);
    addAndMakeVisible (closeButton);

    closeButton.setTooltip ("Close lyrics and notes panel");

    auto changed = [this]
    {
        repaint();
        if (onTextChanged != nullptr)
            onTextChanged();
    };

    lyricsEditor.onTextChange = changed;
    notesEditor.onTextChange = changed;

    closeButton.onClick = [this]
    {
        if (onCloseRequested != nullptr)
            onCloseRequested();
    };
}

void LyricsPanel::setContent (const juce::String& lyrics, const juce::String& notes)
{
    lyricsEditor.setText (lyrics, false);
    notesEditor.setText (notes, false);
    repaint();
}

juce::String LyricsPanel::getLyrics() const
{
    return lyricsEditor.getText();
}

juce::String LyricsPanel::getNotes() const
{
    return notesEditor.getText();
}

void LyricsPanel::focusLyricsEditor()
{
    lyricsEditor.grabKeyboardFocus();
}

void LyricsPanel::resized()
{
    const int w = getWidth();
    const int h = getHeight();
    const int contentW = w - 2 * sidePadding;

    closeButton.setBounds (w - sidePadding - 28, 14, 28, 24);

    const int sectionsTop = headerHeight + 10;
    const int availableH = h - sectionsTop - footerHeight;
    const int sectionH = juce::jmax (60, (availableH - 12) / 2);
    const int editorH = juce::jmax (40, sectionH - labelHeight - editorGap);

    const int lyricsTop = sectionsTop;
    lyricsLabelArea = { sidePadding, lyricsTop, contentW, labelHeight };
    lyricsEditor.setBounds (sidePadding, lyricsTop + labelHeight + editorGap,
                            contentW, editorH);

    const int notesTop = lyricsTop + sectionH + 12;
    notesLabelArea = { sidePadding, notesTop, contentW, labelHeight };
    notesEditor.setBounds (sidePadding, notesTop + labelHeight + editorGap,
                           contentW, juce::jmax (40, h - footerHeight - (notesTop + labelHeight + editorGap)));
}

void LyricsPanel::paint (juce::Graphics& g)
{
    const auto local = getLocalBounds().toFloat();
    const auto panel = local.reduced (4.0f);

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (panel.translated (3.0f, 4.0f), 12.0f);

    g.setColour (theme::colours::bg.withAlpha (0.985f));
    g.fillRoundedRectangle (panel, 12.0f);
    theme::drawPanel (g, panel, 12.0f, 1.4f, theme::colours::blue.withAlpha (0.55f));

    const int w = getWidth();
    const int contentW = w - 2 * sidePadding;
    const float x = (float) sidePadding;
    const float contentRW = (float) contentW;

    theme::drawText (g, "LYRICS & NOTES",
                     { x, 14.0f, contentRW - 38.0f, 24.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 15.0f, 0.08f),
                     theme::colours::text);

    theme::drawText (g, "SONGWRITING PANEL",
                     { x, 38.0f, contentRW, 12.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 8.5f, 0.14f),
                     theme::colours::mute);

    g.setColour (theme::colours::stroke2);
    g.fillRect (x, 58.0f, contentRW, 1.0f);

    const auto labelFont = theme::font (theme::Weight::medium, 8.5f, 0.12f);
    const auto countFont = theme::font (theme::Weight::regular, 8.5f, 0.04f);

    auto drawLabel = [&] (const juce::Rectangle<int>& area, const juce::String& title,
                          const juce::String& text)
    {
        theme::drawText (g, title, area.toFloat(),
                         juce::Justification::centredLeft, labelFont,
                         theme::colours::mute);

        const auto count = juce::String (text.length()) + " chars";
        theme::drawText (g, count, area.toFloat(),
                         juce::Justification::centredRight, countFont,
                         theme::colours::mute.withAlpha (0.75f));
    };

    drawLabel (lyricsLabelArea, "LYRICS", lyricsEditor.getText());
    drawLabel (notesLabelArea, "NOTES", notesEditor.getText());

    theme::drawText (g, "Saved automatically with the project.",
                     { x, (float) (getHeight() - footerHeight + 6), contentRW, 14.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::regular, 8.5f, 0.03f),
                     theme::colours::mute.withAlpha (0.80f));
}

} // namespace seis
