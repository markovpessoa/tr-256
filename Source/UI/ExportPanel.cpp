#include "ExportPanel.h"

#include <cmath>

#include "Skin3D.h"

namespace tr256
{

namespace
{
    constexpr int sidePadding = 34;

    const char* mixDescription()
    {
        return "Processed stereo mixdown through the full console (EQ, dynamics, "
               "amp/post-amp FX, reverb and master), limited by IN/OUT when set. "
               "One 24-bit stereo WAV named \"Project (mix).wav\"; existing mixes "
               "are kept and a number is added.";
    }

    const char* stemsDescription()
    {
        return "12 raw dry track WAVs with NO processing (no EQ, dynamics, amp/FX, "
               "fader, pan, reverb or master). 24-bit stereo, all with the same "
               "length: the full project timeline padded with silence. One file per "
               "channel named \"Pista N - Track.wav\"; existing stems are replaced.";
    }
}

ExportPanel::ExportPanel()
    : closeButton ("X", theme::light::cream),
      mixButton ("MIX", theme::colours::green),
      stemsButton ("STEMS", theme::colours::orange),
      chooseFolderButton ("CHOOSE FOLDER", theme::light::cream),
      defaultFolderButton ("USE DEFAULT", theme::light::cream),
      exportButton ("EXPORT MIX", theme::colours::green)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);

    for (auto* button : { &closeButton, &mixButton, &stemsButton,
                          &chooseFolderButton, &defaultFolderButton, &exportButton })
    {
        button->setWarmNeutralStyle (true);
        addAndMakeVisible (*button);
    }

    closeButton.setTooltip ("Close export panel");
    closeButton.onClick = [this]
    {
        if (onCloseRequested != nullptr)
            onCloseRequested();
    };

    mixButton.setTooltip ("Export a processed stereo mixdown of the project");
    mixButton.onClick = [this] { setMode (Mode::mix); };

    stemsButton.setTooltip ("Export 12 unprocessed dry track stems with the same length");
    stemsButton.onClick = [this] { setMode (Mode::stems); };

    chooseFolderButton.setTooltip ("Choose a custom export folder for the selected format");
    chooseFolderButton.onClick = [this] { chooseFolder(); };

    defaultFolderButton.setTooltip ("Use the default project folder (mix or stem)");
    defaultFolderButton.onClick = [this] { useDefaultFolder(); };

    exportButton.setTooltip ("Export the selected format to the destination folder");
    exportButton.onClick = [this]
    {
        if (busy)
            return;

        if (onExportRequested != nullptr)
            onExportRequested (mode == Mode::stems, getDestinationFolder());
    };

    refreshThemeColours();
    updateControls();
}

ExportPanel::~ExportPanel() = default;

void ExportPanel::refreshThemeColours()
{
    const auto cream = theme::light::cream;

    closeButton.setAccentColour (cream);
    chooseFolderButton.setAccentColour (cream);
    defaultFolderButton.setAccentColour (cream);
    mixButton.setAccentColour (modeAccent (Mode::mix));
    stemsButton.setAccentColour (modeAccent (Mode::stems));
    exportButton.setAccentColour (modeAccent (mode));
    updateControls();
    repaint();
}

void ExportPanel::setProjectFolder (const juce::File& folder)
{
    if (folder != projectFolder)
    {
        projectFolder = folder;
        customMixFolder = juce::File();
        customStemFolder = juce::File();
        statusText = "Choose a format and press EXPORT.";
        statusColour = theme::colours::mute;
    }

    updateControls();
    repaint();
}

void ExportPanel::setBusy (bool shouldBeBusy)
{
    if (busy != shouldBeBusy)
    {
        busy = shouldBeBusy;

        if (! busy)
            progress = 0.0f;
    }

    updateControls();
    repaint();
}

void ExportPanel::setProgress (float newProgress)
{
    newProgress = juce::jlimit (0.0f, 1.0f, newProgress);

    if (std::abs (newProgress - progress) > 1.0e-4f)
    {
        progress = newProgress;

        if (busy)
            exportButton.setLabel ("EXPORTING " + juce::String ((int) std::lround (progress * 100.0f)) + "%");

        repaint();
    }
}

void ExportPanel::setStatus (const juce::String& text, juce::Colour colour)
{
    statusText = text;
    statusColour = colour;
    repaint();
}

juce::File ExportPanel::getDefaultFolderForMode() const
{
    if (projectFolder == juce::File())
        return juce::File();

    return projectFolder.getChildFile (mode == Mode::stems ? "stem" : "mix");
}

juce::File ExportPanel::getDestinationFolder() const
{
    if (mode == Mode::mix && customMixFolder != juce::File())
        return customMixFolder;

    if (mode == Mode::stems && customStemFolder != juce::File())
        return customStemFolder;

    return getDefaultFolderForMode();
}

juce::Colour ExportPanel::modeAccent (Mode m) const noexcept
{
    return m == Mode::stems ? theme::colours::orange : theme::colours::green;
}

bool ExportPanel::hasCustomFolder() const noexcept
{
    return (mode == Mode::mix && customMixFolder != juce::File())
           || (mode == Mode::stems && customStemFolder != juce::File());
}

void ExportPanel::setMode (Mode newMode)
{
    if (busy || mode == newMode)
        return;

    mode = newMode;
    statusText = juce::String ("Ready to export ") + (mode == Mode::stems ? "STEMS." : "MIX.");
    statusColour = theme::colours::mute;
    updateControls();
    repaint();
}

void ExportPanel::updateControls()
{
    mixButton.setActive (mode == Mode::mix);
    stemsButton.setActive (mode == Mode::stems);
    mixButton.setMarkerEnabled (! busy);
    stemsButton.setMarkerEnabled (! busy);
    chooseFolderButton.setMarkerEnabled (! busy);
    defaultFolderButton.setMarkerEnabled (! busy && hasCustomFolder());
    exportButton.setMarkerEnabled (! busy);
    exportButton.setActive (true);
    exportButton.setAccentColour (modeAccent (mode));

    if (busy)
        exportButton.setLabel ("EXPORTING " + juce::String ((int) std::lround (progress * 100.0f)) + "%");
    else
        exportButton.setLabel (mode == Mode::stems ? "EXPORT STEMS" : "EXPORT MIX");
}

void ExportPanel::chooseFolder()
{
    if (busy)
        return;

    auto initial = getDestinationFolder();

    if (! initial.isDirectory())
        initial = projectFolder.isDirectory() ? projectFolder : juce::File();

    folderChooser = std::make_unique<juce::FileChooser> ("Choose export folder", initial);
    const auto chooserFlags = juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectDirectories;
    juce::Component::SafePointer<ExportPanel> safe (this);

    folderChooser->launchAsync (chooserFlags, [safe] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;

        const auto folder = chooser.getResult();

        if (folder == juce::File() || folder.getFullPathName().isEmpty())
            return;

        if (safe->mode == Mode::mix)
            safe->customMixFolder = folder;
        else
            safe->customStemFolder = folder;

        safe->updateControls();
        safe->repaint();
    });
}

void ExportPanel::useDefaultFolder()
{
    if (busy)
        return;

    if (mode == Mode::mix)
        customMixFolder = juce::File();
    else
        customStemFolder = juce::File();

    updateControls();
    repaint();
}

void ExportPanel::resized()
{
    closeButton.setBounds (preferredWidth - 34 - 30, 24, 30, 28);

    const int left = sidePadding;
    const int contentWidth = preferredWidth - sidePadding * 2;
    const int gap = 15;
    const int modeW = (contentWidth - gap) / 2;

    mixButton.setBounds (left, 118, modeW, 32);
    stemsButton.setBounds (left + modeW + gap, 118, contentWidth - modeW - gap, 32);

    const int actionW = 255;
    chooseFolderButton.setBounds (left, 510, actionW, 32);
    defaultFolderButton.setBounds (left + actionW + 10, 510, contentWidth - actionW - 10, 32);

    exportButton.setBounds (left, 578, contentWidth, 42);
}

void ExportPanel::paint (juce::Graphics& g)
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
    const float left = (float) sidePadding;
    const float right = (float) getWidth() - (float) sidePadding;
    const float contentWidth = right - left;

    theme::drawText (g, "EXPORT",
                     { left, 24.0f, contentWidth - 46.0f, 28.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 18.0f, 0.08f),
                     cream);

    theme::drawText (g, "MIXDOWN & RAW STEMS",
                     { left, 53.0f, contentWidth - 46.0f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 10.5f, 0.14f),
                     cream.withAlpha (0.58f));

    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (left, 78.0f, contentWidth, 1.0f);

    theme::drawText (g, "EXPORT TYPE",
                     { left, 96.0f, contentWidth, 14.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 9.5f, 0.12f),
                     cream.withAlpha (0.52f));

    // Format description card.
    const juce::Rectangle<float> info (left, 166.0f, contentWidth, 176.0f);
    g.setColour (juce::Colours::black.withAlpha (0.26f));
    g.fillRoundedRectangle (info, 8.0f);
    g.setColour (cream.withAlpha (0.12f));
    g.drawRoundedRectangle (info, 8.0f, 1.0f);

    const bool stems = mode == Mode::stems;
    theme::drawText (g, stems ? "STEMS - 12 RAW TRACKS" : "MIX - PROCESSED STEREO MIXDOWN",
                     { info.getX() + 14.0f, info.getY() + 12.0f, info.getWidth() - 28.0f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 9.5f, 0.12f),
                     modeAccent (mode).withAlpha (0.92f));

    g.setFont (theme::font (theme::Weight::regular, 12.5f, 0.01f));
    g.setColour (cream.withAlpha (0.80f));
    g.drawFittedText (stems ? stemsDescription() : mixDescription(),
                      juce::Rectangle<int> ((int) info.getX() + 14, (int) info.getY() + 34,
                                            (int) info.getWidth() - 28, 130),
                      juce::Justification::topLeft, 7, 0.90f);

    theme::drawText (g, "DESTINATION FOLDER",
                     { left, 362.0f, contentWidth, 14.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 9.5f, 0.12f),
                     cream.withAlpha (0.52f));

    // Destination card: tag (default/custom) + full folder path.
    const juce::Rectangle<float> dest (left, 386.0f, contentWidth, 110.0f);
    g.setColour (juce::Colours::black.withAlpha (0.26f));
    g.fillRoundedRectangle (dest, 8.0f);
    g.setColour (cream.withAlpha (hasCustomFolder() ? 0.20f : 0.12f));
    g.drawRoundedRectangle (dest, 8.0f, 1.0f);

    theme::drawText (g, hasCustomFolder() ? "CUSTOM FOLDER" : "DEFAULT PROJECT FOLDER",
                     { dest.getX() + 14.0f, dest.getY() + 12.0f, dest.getWidth() - 28.0f, 14.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 9.0f, 0.12f),
                     hasCustomFolder() ? modeAccent (mode).withAlpha (0.92f)
                                       : cream.withAlpha (0.52f));

    const auto path = getDestinationFolder() == juce::File()
                          ? juce::String ("(no project folder)")
                          : getDestinationFolder().getFullPathName();
    g.setFont (theme::font (theme::Weight::regular, 12.0f, 0.01f));
    g.setColour (cream.withAlpha (0.88f));
    g.drawFittedText (path,
                      dest.withTrimmedTop (34.0f).withTrimmedLeft (14.0f)
                          .withTrimmedRight (14.0f).withTrimmedBottom (10.0f).toNearestInt(),
                      juce::Justification::topLeft, 4, 0.90f);

    // Progress bar and status under the export button.
    const juce::Rectangle<float> progressTrack (left, 634.0f, contentWidth, 4.0f);
    g.setColour (cream.withAlpha (0.12f));
    g.fillRoundedRectangle (progressTrack, 2.0f);

    if (busy || progress > 0.0f)
    {
        const float fillWidth = contentWidth * juce::jlimit (0.0f, 1.0f, progress);
        g.setColour (modeAccent (mode));
        g.fillRoundedRectangle (progressTrack.withWidth (juce::jmax (2.0f, fillWidth)), 2.0f);
    }

    g.setFont (theme::font (theme::Weight::medium, 12.0f, 0.02f));
    g.setColour (statusColour);
    g.drawFittedText (statusText,
                      juce::Rectangle<int> ((int) left, 646, (int) contentWidth, 38),
                      juce::Justification::centredLeft, 2, 0.90f);

    g.setFont (theme::font (theme::Weight::regular, 12.0f, 0.02f));
    g.setColour (cream.withAlpha (0.56f));
    g.drawFittedText ("Export panel - default folders are mix and stem inside the project.",
                      juce::Rectangle<int> ((int) left, getHeight() - 54, (int) contentWidth, 38),
                      juce::Justification::centredLeft, 2, 0.90f);
}

} // namespace tr256
