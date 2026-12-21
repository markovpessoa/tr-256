#include "ProjectsPanel.h"

namespace seis
{

namespace
{
    constexpr int sidePadding = 20;
    constexpr int rowHeight = 38;

    juce::String projectNameFor (const juce::File& folder)
    {
        const auto name = folder.getFileName();
        return name.isNotEmpty() ? name : folder.getFullPathName();
    }
}

ProjectsPanel::ProjectsPanel()
    : statusText ("Select a project or create a new one."),
      closeButton ("X", theme::colours::blue),
      chooseFolderButton ("CHANGE FOLDER", theme::colours::blue),
      refreshButton ("REFRESH", theme::colours::mute),
      newProjectButton ("NEW PROJECT", theme::colours::orange)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);

    addAndMakeVisible (projectList);
    projectList.setModel (this);
    projectList.setRowHeight (rowHeight);
    projectList.setMultipleSelectionEnabled (false);
    projectList.setOutlineThickness (1);
    projectList.setColour (juce::ListBox::backgroundColourId, theme::colours::windowBackground);
    projectList.setColour (juce::ListBox::outlineColourId, theme::colours::stroke2);
    projectList.setColour (juce::ListBox::textColourId, theme::colours::text);

    addAndMakeVisible (newNameEditor);
    newNameEditor.setMultiLine (false);
    newNameEditor.setReturnKeyStartsNewLine (false);
    newNameEditor.setInputRestrictions (48);
    newNameEditor.setFont (theme::font (theme::Weight::medium, 11.0f, 0.02f));
    newNameEditor.setTextToShowWhenEmpty ("New Project", theme::colours::mute);
    newNameEditor.setColour (juce::TextEditor::backgroundColourId, theme::colours::windowBackground);
    newNameEditor.setColour (juce::TextEditor::textColourId, theme::colours::text);
    newNameEditor.setColour (juce::TextEditor::outlineColourId, theme::colours::stroke);
    newNameEditor.setColour (juce::TextEditor::focusedOutlineColourId, theme::colours::blue);
    newNameEditor.setColour (juce::TextEditor::highlightColourId, theme::colours::blue.withAlpha (0.35f));
    newNameEditor.setColour (juce::TextEditor::highlightedTextColourId, theme::colours::text);
    newNameEditor.onReturnKey = [this] { triggerNewProject(); };

    addAndMakeVisible (closeButton);
    closeButton.setTooltip ("Close projects panel");

    addAndMakeVisible (chooseFolderButton);
    chooseFolderButton.setTooltip ("Choose the folder that holds your projects (each project is a subfolder)");

    addAndMakeVisible (refreshButton);
    refreshButton.setTooltip ("Rescan the library folder for projects");

    addAndMakeVisible (newProjectButton);
    newProjectButton.setTooltip ("Create a new project folder in the library and open it");

    closeButton.onClick = [this]
    {
        if (onCloseRequested != nullptr)
            onCloseRequested();
    };

    chooseFolderButton.onClick = [this]
    {
        if (onChooseLibrary != nullptr)
            onChooseLibrary();
    };

    refreshButton.onClick = [this]
    {
        if (onRefreshRequested != nullptr)
            onRefreshRequested();
    };

    newProjectButton.onClick = [this] { triggerNewProject(); };
}

ProjectsPanel::~ProjectsPanel()
{
    projectList.setModel (nullptr);
}

void ProjectsPanel::setLibraryFolder (const juce::File& folder)
{
    if (libraryFolder != folder)
    {
        libraryFolder = folder;
        repaint();
    }
}

void ProjectsPanel::setProjects (const std::vector<juce::File>& folders,
                                 const juce::File& currentProjectFolder)
{
    projects = folders;
    currentFolder = currentProjectFolder;

    int currentRow = -1;

    for (int i = 0; i < (int) projects.size(); ++i)
        if (projects[(size_t) i] == currentFolder)
            currentRow = i;

    projectList.updateContent();

    if (currentRow >= 0)
        projectList.selectRow (currentRow, true, true);
    else
        projectList.deselectAllRows();

    projectList.repaint();
    repaint();
}

void ProjectsPanel::setStatus (const juce::String& text, juce::Colour colour)
{
    if (statusText != text || statusColour != colour)
    {
        statusText = text;
        statusColour = colour;
        repaint();
    }
}

void ProjectsPanel::resetNewProjectEditor()
{
    newNameEditor.clear();
}

void ProjectsPanel::focusNewProjectEditor()
{
    newNameEditor.grabKeyboardFocus();
    newNameEditor.selectAll();
}

void ProjectsPanel::triggerNewProject()
{
    if (onNewProject == nullptr)
        return;

    const auto name = newNameEditor.getText().trim();

    if (onNewProject (name))
        resetNewProjectEditor();
}

int ProjectsPanel::getNumRows()
{
    return (int) projects.size();
}

void ProjectsPanel::paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height,
                                      bool rowIsSelected)
{
    if (rowNumber < 0 || rowNumber >= (int) projects.size() || width <= 0 || height <= 0)
        return;

    const auto& folder = projects[(size_t) rowNumber];
    const bool isCurrent = folder == currentFolder;
    const auto bounds = juce::Rectangle<int> (0, 0, width, height);

    g.setColour (theme::colours::windowBackground);
    g.fillRect (bounds);

    if (rowIsSelected)
    {
        g.setColour (theme::colours::blue.withAlpha (0.10f));
        g.fillRect (bounds);
    }

    if (isCurrent)
    {
        g.setColour (theme::colours::orange.withAlpha (0.12f));
        g.fillRect (bounds);
        g.setColour (theme::colours::orange);
        g.fillRect (0, 0, 3, height);
    }

    const auto accent = isCurrent ? theme::colours::orange : theme::colours::blue;

    theme::drawDot (g, { 18.0f, (float) height * 0.5f }, 6.0f, accent.withAlpha (isCurrent ? 1.0f : 0.70f));

    const float tagWidth = isCurrent ? 46.0f : 0.0f;
    const auto nameArea = juce::Rectangle<float> (32.0f, 0.0f,
                                                  (float) width - 42.0f - tagWidth,
                                                  (float) height);

    g.setFont (theme::font (theme::Weight::semibold, 11.5f, 0.04f));
    g.setColour (isCurrent ? theme::colours::orange : theme::colours::text);
    g.drawFittedText (projectNameFor (folder), nameArea.toNearestInt(),
                      juce::Justification::centredLeft, 1, 1.0f);

    if (isCurrent)
    {
        theme::drawText (g, "OPEN",
                         { (float) width - 56.0f, 0.0f, 44.0f, (float) height },
                         juce::Justification::centredRight,
                         theme::font (theme::Weight::medium, 8.0f, 0.12f),
                         theme::colours::orange);
    }

    g.setColour (theme::colours::stroke2.withAlpha (0.85f));
    g.fillRect (10, height - 1, width - 20, 1);
}

void ProjectsPanel::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= (int) projects.size())
        return;

    openProjectRow (projects[(size_t) row]);
}

void ProjectsPanel::openProjectRow (juce::File folder)
{
    if (onOpenProject != nullptr)
        onOpenProject (folder);
}

void ProjectsPanel::resized()
{
    const int w = getWidth();
    const int h = getHeight();
    const int contentW = w - 2 * sidePadding;

    closeButton.setBounds (w - sidePadding - 28, 14, 28, 24);

    currentNameArea = { sidePadding, 79, contentW, 22 };
    libraryPathArea = { sidePadding, 121, contentW, 30 };

    const int refreshW = 84;
    const int gap = 6;
    const int buttonsY = 168;
    chooseFolderButton.setBounds (sidePadding, buttonsY, contentW - refreshW - gap, 26);
    refreshButton.setBounds (sidePadding + contentW - refreshW, buttonsY, refreshW, 26);

    projectsListArea = { sidePadding, 234, contentW, juce::jmax (40, (h - 146) - 234) };
    projectList.setBounds (projectsListArea);

    const auto newButtonY = h - 68;
    const auto editorY = newButtonY - 8 - 30;
    newNameEditor.setBounds (sidePadding, editorY, contentW, 30);
    newProjectButton.setBounds (sidePadding, newButtonY, contentW, 30);

    statusArea = { sidePadding, h - 30, contentW, 14 };
}

void ProjectsPanel::paint (juce::Graphics& g)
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

    theme::drawText (g, "PROJECTS",
                     { x, 14.0f, contentRW - 38.0f, 24.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 15.0f, 0.08f),
                     theme::colours::text);

    theme::drawText (g, "PROJECT LIBRARY",
                     { x, 38.0f, contentRW, 12.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 8.5f, 0.14f),
                     theme::colours::mute);

    g.setColour (theme::colours::stroke2);
    g.fillRect (x, 58.0f, contentRW, 1.0f);

    const auto labelFont = theme::font (theme::Weight::medium, 8.5f, 0.12f);

    theme::drawText (g, "CURRENT PROJECT",
                     { x, 66.0f, contentRW, 12.0f },
                     juce::Justification::centredLeft, labelFont, theme::colours::mute);

    const auto currentName = currentFolder == juce::File()
                                 ? juce::String ("None")
                                 : projectNameFor (currentFolder).toUpperCase();
    g.setFont (theme::font (theme::Weight::semibold, 12.0f, 0.05f));
    g.setColour (theme::colours::orange);
    g.drawFittedText (currentName, currentNameArea, juce::Justification::centredLeft, 1, 0.85f);

    theme::drawText (g, "LIBRARY FOLDER",
                     { x, 108.0f, contentRW, 12.0f },
                     juce::Justification::centredLeft, labelFont, theme::colours::mute);

    const bool hasFolder = libraryFolder.isDirectory();
    const auto pathText = hasFolder ? libraryFolder.getFullPathName() : juce::String ("No folder selected");
    g.setFont (theme::font (theme::Weight::medium, 9.5f, 0.02f));
    g.setColour (hasFolder ? theme::colours::text : theme::colours::coral);
    g.drawFittedText (pathText, libraryPathArea, juce::Justification::centredLeft, 2, 0.75f);

    theme::drawText (g, "Each project is a subfolder in this folder.",
                     { x, 151.0f, contentRW, 12.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::regular, 8.5f, 0.02f),
                     theme::colours::mute.withAlpha (0.80f));

    g.setColour (theme::colours::stroke2);
    g.fillRect (x, 204.0f, contentRW, 1.0f);

    theme::drawText (g, "PROJECTS",
                     { x, 212.0f, contentRW - 90.0f, 14.0f },
                     juce::Justification::centredLeft, labelFont, theme::colours::mute);

    const auto countText = juce::String ((int) projects.size())
                           + (projects.size() == 1 ? " PROJECT" : " PROJECTS");
    theme::drawText (g, countText,
                     { x + contentRW - 110.0f, 212.0f, 110.0f, 14.0f },
                     juce::Justification::centredRight, labelFont, theme::colours::mute);

    const float bottomDividerY = (float) (getHeight() - 136);
    g.setColour (theme::colours::stroke2);
    g.fillRect (x, bottomDividerY, contentRW, 1.0f);

    theme::drawText (g, "NEW PROJECT",
                     { x, (float) (getHeight() - 126), contentRW, 14.0f },
                     juce::Justification::centredLeft, labelFont, theme::colours::mute);

    g.setFont (theme::font (theme::Weight::medium, 9.0f, 0.03f));
    g.setColour (statusColour);
    g.drawFittedText (statusText, statusArea, juce::Justification::centredLeft, 1, 0.85f);
}

void ProjectsPanel::paintOverChildren (juce::Graphics& g)
{
    if (! projects.empty())
        return;

    auto area = projectsListArea.reduced (14, 10).toFloat();
    const bool hasFolder = libraryFolder.isDirectory();

    theme::drawText (g, hasFolder ? "No projects in this folder yet."
                                  : "Choose a library folder first.",
                     { area.getX(), area.getCentreY() - 18.0f, area.getWidth(), 16.0f },
                     juce::Justification::centred,
                     theme::font (theme::Weight::medium, 10.0f, 0.04f),
                     theme::colours::mute);

    if (hasFolder)
    {
        theme::drawText (g, "Type a name below and click NEW PROJECT.",
                         { area.getX(), area.getCentreY() + 2.0f, area.getWidth(), 16.0f },
                         juce::Justification::centred,
                         theme::font (theme::Weight::regular, 9.0f, 0.02f),
                         theme::colours::mute.withAlpha (0.80f));
    }
}

} // namespace seis
