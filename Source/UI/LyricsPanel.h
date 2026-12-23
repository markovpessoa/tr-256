#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"
#include "Widgets.h"

namespace seis
{

/** Right-side drawer for song lyrics and project notes. The two multiline
    editors are stored in the project .rec (schema 3 optional fields) and
    autosaved together with the rest of the project. */
class LyricsPanel final : public juce::Component
{
public:
    static constexpr int preferredWidth = 430;
    static constexpr int preferredHeight = 887;

    LyricsPanel();

    void setContent (const juce::String& lyrics, const juce::String& notes);
    juce::String getLyrics() const;
    juce::String getNotes() const;

    void focusLyricsEditor();

    std::function<void()> onCloseRequested;
    std::function<void()> onTextChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::TextEditor lyricsEditor;
    juce::TextEditor notesEditor;
    MarkerButton closeButton;

    juce::Rectangle<int> lyricsLabelArea;
    juce::Rectangle<int> notesLabelArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LyricsPanel)
};

} // namespace seis
