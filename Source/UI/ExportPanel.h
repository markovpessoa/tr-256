#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"
#include "Widgets.h"

namespace tr256
{

/**
    Right-side EXPORT drawer (441 x 1080, same slot/artwork as PROJECT,
    LYRICS, AMP and SETTINGS). Lets the user choose between:

      MIX   - processed stereo mixdown through the full console (existing
              MixdownExporter, respects IN/OUT trim).
      STEMS - twelve unprocessed dry track WAVs (no EQ/comp/amp/FX/fader/pan/
              reverb/master), all padded/trimmed to the exact same full
              timeline length (StemExporter).

    Each mode has a default destination folder inside the project folder
    (/mix or /stem) and a CHOOSE FOLDER button to override it (USE DEFAULT
    restores the project folder). The EXPORT button starts the selected
    export; progress and the final status are shown in the panel and mirrored
    in the toolbar while exporting.
*/
class ExportPanel final : public juce::Component
{
public:
    static constexpr int preferredWidth = 441;
    static constexpr int preferredHeight = 1080;

    ExportPanel();
    ~ExportPanel() override;

    void refreshThemeColours();

    /** Updates the current project folder; switching projects resets custom
        destinations so /mix and /stem defaults are preconfigured again. */
    void setProjectFolder (const juce::File& folder);

    void setBusy (bool shouldBeBusy);
    bool isBusy() const noexcept { return busy; }
    void setProgress (float newProgress);
    void setStatus (const juce::String& text, juce::Colour colour);

    bool isStemsMode() const noexcept { return mode == Mode::stems; }
    juce::File getDestinationFolder() const;
    juce::File getDefaultFolderForMode() const;

    std::function<void()> onCloseRequested;
    std::function<void (bool stems, const juce::File& destinationFolder)> onExportRequested;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum class Mode { mix, stems };

    void setMode (Mode newMode);
    void updateControls();
    void chooseFolder();
    void useDefaultFolder();
    juce::Colour modeAccent (Mode m) const noexcept;
    bool hasCustomFolder() const noexcept;

    Mode mode { Mode::mix };
    juce::File projectFolder;
    juce::File customMixFolder;
    juce::File customStemFolder;
    bool busy { false };
    float progress { 0.0f };
    juce::String statusText { "Choose a format and press EXPORT." };
    juce::Colour statusColour { theme::colours::mute };

    MarkerButton closeButton;
    MarkerButton mixButton;
    MarkerButton stemsButton;
    MarkerButton chooseFolderButton;
    MarkerButton defaultFolderButton;
    MarkerButton exportButton;
    std::unique_ptr<juce::FileChooser> folderChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExportPanel)
};

} // namespace tr256
