#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"
#include "Widgets.h"

namespace tr256
{

/** Right-side panel attached next to the 1820x1080 console, using the skin's
    embedded Painel-lateral.png artwork (441x1080) as its background. A single
    multiline editor holds both lyrics and notes; the text is stored in the
    project .rec and autosaved with the rest of the project. */
class LyricsPanel final : public juce::Component
{
public:
    static constexpr int preferredWidth = 441;
    static constexpr int preferredHeight = 1080;

    LyricsPanel();

    void setContent (const juce::String& text);
    juce::String getContent() const;
    void refreshThemeColours();

    void focusEditor();

    std::function<void()> onCloseRequested;
    std::function<void()> onTextChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::TextEditor editor;
    MarkerButton closeButton;

    juce::Rectangle<int> editorArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LyricsPanel)
};

} // namespace tr256
