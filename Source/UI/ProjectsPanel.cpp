#include "ProjectsPanel.h"

#include "Skin3D.h"

namespace seis
{

namespace
{
    constexpr int sidePadding = 32;
    constexpr int rowHeight = 44;
    constexpr float rowDeleteWidth = 30.0f;
    constexpr float rowRenameWidth = 30.0f;
    constexpr float rowButtonGap = 6.0f;
    constexpr float rowDeleteMargin = 8.0f;

    juce::String projectNameFor (const juce::File& folder)
    {
        const auto name = folder.getFileName();
        return name.isNotEmpty() ? name : folder.getFullPathName();
    }

    void paintEditIcon (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
    {
        const float s = juce::jmin (box.getWidth(), box.getHeight()) / 16.0f;
        const float ox = box.getX() + (box.getWidth() - 16.0f * s) * 0.5f;
        const float oy = box.getY() + (box.getHeight() - 16.0f * s) * 0.5f;
        const auto point = [&] (float x, float y)
        {
            return juce::Point<float> (ox + x * s, oy + y * s);
        };

        juce::Path body;
        body.startNewSubPath (point (2.5f, 13.5f));
        body.lineTo (point (3.8f, 9.6f));
        body.lineTo (point (10.3f, 3.1f));
        body.lineTo (point (12.9f, 5.7f));
        body.lineTo (point (6.4f, 12.2f));
        body.closeSubPath();

        juce::Path cap;
        cap.startNewSubPath (point (9.0f, 4.4f));
        cap.lineTo (point (11.6f, 7.0f));

        g.setColour (colour);
        g.strokePath (body, juce::PathStrokeType (1.35f * s,
                                                  juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
        g.strokePath (cap, juce::PathStrokeType (1.2f * s,
                                                 juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    void paintTrashIcon (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
    {
        const float s = juce::jmin (box.getWidth(), box.getHeight()) / 16.0f;
        const float ox = box.getX() + (box.getWidth() - 16.0f * s) * 0.5f;
        const float oy = box.getY() + (box.getHeight() - 16.0f * s) * 0.5f;
        const auto point = [&] (float x, float y)
        {
            return juce::Point<float> (ox + x * s, oy + y * s);
        };
        const auto stroke = [&] (const juce::Path& path, float thickness)
        {
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (thickness * s,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        };

        juce::Path handle;
        handle.startNewSubPath (point (6.2f, 3.4f));
        handle.lineTo (point (6.8f, 2.6f));
        handle.lineTo (point (9.2f, 2.6f));
        handle.lineTo (point (9.8f, 3.4f));
        stroke (handle, 1.3f);

        juce::Path lid;
        lid.startNewSubPath (point (2.8f, 4.6f));
        lid.lineTo (point (13.2f, 4.6f));
        stroke (lid, 1.4f);

        juce::Path body;
        body.startNewSubPath (point (4.0f, 4.6f));
        body.lineTo (point (4.8f, 13.2f));
        body.lineTo (point (11.2f, 13.2f));
        body.lineTo (point (12.0f, 4.6f));
        stroke (body, 1.35f);

        juce::Path ribs;
        ribs.startNewSubPath (point (6.4f, 6.8f));
        ribs.lineTo (point (6.8f, 11.2f));
        ribs.startNewSubPath (point (9.6f, 6.8f));
        ribs.lineTo (point (9.2f, 11.2f));
        stroke (ribs, 1.15f);
    }
}

ProjectsPanel::ProjectsPanel()
    : statusText ("Select a project or create a new one."),
      closeButton ("X", theme::light::cream),
      chooseFolderButton ("CHANGE FOLDER", theme::light::cream),
      refreshButton ("REFRESH", theme::light::cream),
      newProjectButton ("NEW PROJECT", theme::colours::green),
      saveTemplateButton ("SAVE", theme::colours::green),
      deleteTemplateButton ("DELETE", theme::colours::coral)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);

    addAndMakeVisible (projectList);
    projectList.setModel (this);
    projectList.setRowHeight (rowHeight);
    projectList.setMultipleSelectionEnabled (false);
    projectList.setOutlineThickness (1);
    projectList.setColour (juce::ListBox::backgroundColourId,
                           juce::Colours::black.withAlpha (0.30f));
    projectList.setColour (juce::ListBox::outlineColourId,
                           theme::light::cream.withAlpha (0.18f));
    projectList.setColour (juce::ListBox::textColourId, theme::light::cream);
    projectList.setColour (juce::ScrollBar::thumbColourId,
                           theme::light::cream.withAlpha (0.42f));
    projectList.setColour (juce::ScrollBar::trackColourId,
                           juce::Colours::transparentBlack);

    addAndMakeVisible (newNameEditor);
    newNameEditor.setMultiLine (false);
    newNameEditor.setReturnKeyStartsNewLine (false);
    newNameEditor.setInputRestrictions (48);
    newNameEditor.setFont (theme::font (theme::Weight::medium, 13.0f, 0.02f));
    newNameEditor.setTextToShowWhenEmpty ("New Project", theme::light::cream.withAlpha (0.42f));
    newNameEditor.setColour (juce::TextEditor::backgroundColourId,
                             juce::Colours::black.withAlpha (0.38f));
    newNameEditor.setColour (juce::TextEditor::textColourId, theme::light::cream);
    newNameEditor.setColour (juce::TextEditor::outlineColourId,
                             theme::light::cream.withAlpha (0.22f));
    newNameEditor.setColour (juce::TextEditor::focusedOutlineColourId,
                             theme::light::cream.withAlpha (0.68f));
    newNameEditor.setColour (juce::TextEditor::highlightColourId,
                             theme::light::cream.withAlpha (0.24f));
    newNameEditor.setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    newNameEditor.setColour (juce::CaretComponent::caretColourId, theme::light::cream);
    newNameEditor.onReturnKey = [this] { triggerNewProject(); };

    addAndMakeVisible (closeButton);
    closeButton.setWarmNeutralStyle (true);
    closeButton.setTooltip ("Close projects panel");

    addAndMakeVisible (chooseFolderButton);
    chooseFolderButton.setWarmNeutralStyle (true);
    chooseFolderButton.setTooltip ("Choose the folder that holds your projects (each project is a subfolder)");
    chooseFolderButton.setActive (true);

    addAndMakeVisible (refreshButton);
    refreshButton.setWarmNeutralStyle (true);
    refreshButton.setTooltip ("Rescan the library folder for projects");

    addAndMakeVisible (templateCombo);
    templateCombo.setTooltip ("Template used by NEW PROJECT (Empty Project = default 12-channel setup)");
    templateCombo.onChange = [this] { updateTemplateSelection(); };

    addAndMakeVisible (templateNameEditor);
    templateNameEditor.setMultiLine (false);
    templateNameEditor.setReturnKeyStartsNewLine (false);
    templateNameEditor.setInputRestrictions (40);
    templateNameEditor.setFont (theme::font (theme::Weight::medium, 13.0f, 0.02f));
    templateNameEditor.setTextToShowWhenEmpty ("Template name", theme::light::cream.withAlpha (0.42f));
    templateNameEditor.setColour (juce::TextEditor::backgroundColourId,
                                  juce::Colours::black.withAlpha (0.38f));
    templateNameEditor.setColour (juce::TextEditor::textColourId, theme::light::cream);
    templateNameEditor.setColour (juce::TextEditor::outlineColourId,
                                  theme::light::cream.withAlpha (0.22f));
    templateNameEditor.setColour (juce::TextEditor::focusedOutlineColourId,
                                  theme::light::cream.withAlpha (0.68f));
    templateNameEditor.setColour (juce::TextEditor::highlightColourId,
                                  theme::light::cream.withAlpha (0.24f));
    templateNameEditor.setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    templateNameEditor.setColour (juce::CaretComponent::caretColourId, theme::light::cream);
    templateNameEditor.onReturnKey = [this] { triggerSaveTemplate(); };

    addAndMakeVisible (newProjectButton);
    newProjectButton.setWarmNeutralStyle (true);
    newProjectButton.setTooltip ("Create a new project folder in the library and open it (uses the selected template)");
    newProjectButton.setActive (true);

    addAndMakeVisible (saveTemplateButton);
    saveTemplateButton.setWarmNeutralStyle (true);
    saveTemplateButton.setTooltip ("Save the current project channel/master setup as a template (no audio)");
    saveTemplateButton.setActive (true);

    addAndMakeVisible (deleteTemplateButton);
    deleteTemplateButton.setWarmNeutralStyle (true);
    deleteTemplateButton.setTooltip ("Move the selected template to Backups");
    deleteTemplateButton.setMarkerEnabled (false);
    setTemplates ({}, {});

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

    saveTemplateButton.onClick = [this] { triggerSaveTemplate(); };

    deleteTemplateButton.onClick = [this]
    {
        if (selectedTemplate != juce::File() && onDeleteTemplate != nullptr)
            onDeleteTemplate (selectedTemplate);
    };
}

ProjectsPanel::~ProjectsPanel()
{
    projectList.setModel (nullptr);
}

void ProjectsPanel::refreshThemeColours()
{
    const auto cream = theme::light::cream;
    projectList.setColour (juce::ListBox::backgroundColourId,
                           juce::Colours::black.withAlpha (0.30f));
    projectList.setColour (juce::ListBox::outlineColourId, cream.withAlpha (0.18f));
    projectList.setColour (juce::ListBox::textColourId, cream);
    projectList.setColour (juce::ScrollBar::thumbColourId, cream.withAlpha (0.42f));
    projectList.setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);

    newNameEditor.setTextToShowWhenEmpty ("New Project", cream.withAlpha (0.42f));
    newNameEditor.setColour (juce::TextEditor::backgroundColourId,
                             juce::Colours::black.withAlpha (0.38f));
    newNameEditor.setColour (juce::TextEditor::textColourId, cream);
    newNameEditor.setColour (juce::TextEditor::outlineColourId, cream.withAlpha (0.22f));
    newNameEditor.setColour (juce::TextEditor::focusedOutlineColourId, cream.withAlpha (0.68f));
    newNameEditor.setColour (juce::TextEditor::highlightColourId, cream.withAlpha (0.24f));
    newNameEditor.setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    newNameEditor.setColour (juce::CaretComponent::caretColourId, cream);

    templateCombo.setColour (juce::ComboBox::backgroundColourId, juce::Colours::black.withAlpha (0.38f));
    templateCombo.setColour (juce::ComboBox::textColourId, cream);
    templateCombo.setColour (juce::ComboBox::outlineColourId, cream.withAlpha (0.22f));
    templateCombo.setColour (juce::ComboBox::focusedOutlineColourId, cream.withAlpha (0.68f));
    templateCombo.setColour (juce::ComboBox::arrowColourId, cream.withAlpha (0.70f));
    templateNameEditor.setTextToShowWhenEmpty ("Template name", cream.withAlpha (0.42f));
    templateNameEditor.setColour (juce::TextEditor::backgroundColourId,
                                  juce::Colours::black.withAlpha (0.38f));
    templateNameEditor.setColour (juce::TextEditor::textColourId, cream);
    templateNameEditor.setColour (juce::TextEditor::outlineColourId, cream.withAlpha (0.22f));
    templateNameEditor.setColour (juce::TextEditor::focusedOutlineColourId, cream.withAlpha (0.68f));
    templateNameEditor.setColour (juce::TextEditor::highlightColourId, cream.withAlpha (0.24f));
    templateNameEditor.setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    templateNameEditor.setColour (juce::CaretComponent::caretColourId, cream);

    closeButton.setAccentColour (cream);
    chooseFolderButton.setAccentColour (cream);
    refreshButton.setAccentColour (cream);
    newProjectButton.setAccentColour (theme::colours::green);
    saveTemplateButton.setAccentColour (theme::colours::green);
    deleteTemplateButton.setAccentColour (theme::colours::coral);
    repaint();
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

void ProjectsPanel::setTemplates (const std::vector<juce::File>& templateFiles,
                                  const juce::File& selectTemplate)
{
    templates = templateFiles;
    const auto desired = selectTemplate != juce::File() ? selectTemplate : selectedTemplate;

    int selectedId = 1;
    templateCombo.clear (juce::dontSendNotification);
    templateCombo.addItem ("Empty Project", 1);

    for (int i = 0; i < (int) templates.size(); ++i)
    {
        templateCombo.addItem (templates[(size_t) i].getFileNameWithoutExtension(), i + 2);

        if (desired != juce::File() && templates[(size_t) i] == desired)
            selectedId = i + 2;
    }

    templateCombo.setSelectedId (selectedId, juce::dontSendNotification);
    updateTemplateSelection();
}

void ProjectsPanel::updateTemplateSelection()
{
    const int id = templateCombo.getSelectedId();
    selectedTemplate = id >= 2 && id - 2 < (int) templates.size()
                           ? templates[(size_t) (id - 2)]
                           : juce::File();
    const bool hasSavedTemplate = selectedTemplate != juce::File();
    deleteTemplateButton.setMarkerEnabled (hasSavedTemplate);
    deleteTemplateButton.setActive (hasSavedTemplate);
    repaint();
}

void ProjectsPanel::resetTemplateEditor()
{
    templateNameEditor.clear();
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

    if (onNewProject (name, selectedTemplate))
        resetNewProjectEditor();
}

void ProjectsPanel::triggerSaveTemplate()
{
    if (onSaveTemplate == nullptr)
        return;

    const auto name = templateNameEditor.getText().trim();

    if (onSaveTemplate (name))
        resetTemplateEditor();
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
    const auto cream = theme::light::cream;

    g.setColour (juce::Colours::black.withAlpha (0.28f));
    g.fillRect (bounds);

    if (rowIsSelected)
    {
        g.setColour (cream.withAlpha (0.09f));
        g.fillRect (bounds);
    }

    if (isCurrent)
    {
        g.setColour (theme::colours::green.withAlpha (0.16f));
        g.fillRect (bounds);
        g.setColour (theme::colours::green);
        g.fillRect (0, 0, 3, height);
    }

    const auto accent = isCurrent ? theme::colours::green : cream.withAlpha (0.62f);
    theme::drawDot (g, { 18.0f, (float) height * 0.5f }, 7.0f, accent.withAlpha (isCurrent ? 1.0f : 0.78f));

    const float deleteLeft = (float) width - rowDeleteMargin - rowDeleteWidth;
    const auto deleteArea = juce::Rectangle<float> (deleteLeft,
                                                    ((float) height - 24.0f) * 0.5f,
                                                    rowDeleteWidth, 24.0f);
    g.setColour (theme::colours::coral.withAlpha (0.13f));
    g.fillRoundedRectangle (deleteArea, 4.0f);
    g.setColour (theme::colours::coral.withAlpha (0.45f));
    g.drawRoundedRectangle (deleteArea, 4.0f, 1.0f);
    paintTrashIcon (g, deleteArea.withSizeKeepingCentre (14.0f, 14.0f),
                    theme::colours::coral.withAlpha (0.95f));

    const float renameLeft = deleteLeft - rowButtonGap - rowRenameWidth;
    const auto renameArea = juce::Rectangle<float> (renameLeft,
                                                    ((float) height - 24.0f) * 0.5f,
                                                    rowRenameWidth, 24.0f);
    g.setColour (cream.withAlpha (0.10f));
    g.fillRoundedRectangle (renameArea, 4.0f);
    g.setColour (cream.withAlpha (0.38f));
    g.drawRoundedRectangle (renameArea, 4.0f, 1.0f);
    paintEditIcon (g, renameArea.withSizeKeepingCentre (14.0f, 14.0f),
                   cream.withAlpha (0.90f));

    const float tagWidth = isCurrent ? 46.0f : 0.0f;
    const float nameRight = renameLeft - 6.0f - tagWidth;
    const auto nameArea = juce::Rectangle<float> (32.0f, 0.0f,
                                                  juce::jmax (20.0f, nameRight - 32.0f),
                                                  (float) height);

    g.setFont (theme::font (theme::Weight::semibold, 13.5f, 0.04f));
    g.setColour (isCurrent ? theme::colours::green : cream);
    g.drawFittedText (projectNameFor (folder), nameArea.toNearestInt(),
                      juce::Justification::centredLeft, 1, 0.88f);

    if (isCurrent)
    {
        theme::drawText (g, "OPEN",
                         { renameLeft - 6.0f - 46.0f, 0.0f, 46.0f, (float) height },
                         juce::Justification::centredRight,
                         theme::font (theme::Weight::semibold, 9.5f, 0.12f),
                         theme::colours::green);
    }

    g.setColour (cream.withAlpha (0.13f));
    g.fillRect (10, height - 1, width - 20, 1);
}

void ProjectsPanel::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (row < 0 || row >= (int) projects.size())
        return;

    const int rowWidth = projectList.getRowPosition (row, true).getWidth();
    const float deleteLeft = (float) rowWidth - rowDeleteMargin - rowDeleteWidth;
    const float renameLeft = deleteLeft - rowButtonGap - rowRenameWidth;

    if ((float) e.x >= deleteLeft)
    {
        if (onDeleteProject != nullptr)
            onDeleteProject (projects[(size_t) row]);

        return;
    }

    if ((float) e.x >= renameLeft)
    {
        if ((float) e.x <= renameLeft + rowRenameWidth)
        {
            if (onRenameProject != nullptr)
                onRenameProject (projects[(size_t) row]);
        }

        return;
    }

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

    closeButton.setBounds (w - 34 - 30, 24, 30, 28);

    currentNameArea = { sidePadding, 112, contentW, 24 };
    libraryPathArea = { sidePadding, 170, contentW, 34 };

    const int refreshW = 88;
    const int gap = 6;
    const int buttonsY = 232;
    chooseFolderButton.setBounds (sidePadding, buttonsY, contentW - refreshW - gap, 30);
    refreshButton.setBounds (sidePadding + contentW - refreshW, buttonsY, refreshW, 30);

    const int templatesDividerY = h - 300;
    const int rowButtonW = 105;
    const int rowGap = 6;
    const int fieldW = contentW - rowGap - rowButtonW;

    templateCombo.setBounds (sidePadding, h - 264, fieldW, 28);
    deleteTemplateButton.setBounds (sidePadding + fieldW + rowGap, h - 264, rowButtonW, 28);
    templateNameEditor.setBounds (sidePadding, h - 228, fieldW, 28);
    saveTemplateButton.setBounds (sidePadding + fieldW + rowGap, h - 228, rowButtonW, 28);

    projectsListArea = { sidePadding, 314, contentW,
                         juce::jmax (40, templatesDividerY - 12 - 314) };
    projectList.setBounds (projectsListArea);

    newNameEditor.setBounds (sidePadding, h - 124, contentW, 32);
    newProjectButton.setBounds (sidePadding, h - 84, contentW, 32);
    statusArea = { sidePadding, h - 42, contentW, 16 };
}

void ProjectsPanel::paint (juce::Graphics& g)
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

    const int w = getWidth();
    const int contentW = w - 2 * sidePadding;
    const float x = (float) sidePadding;
    const float contentRW = (float) contentW;
    const auto cream = theme::light::cream;
    const float headerLeft = 34.0f;

    theme::drawText (g, "PROJECTS",
                     { headerLeft, 24.0f, contentRW - 46.0f, 28.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 18.0f, 0.08f),
                     cream);

    theme::drawText (g, "PROJECT LIBRARY",
                     { headerLeft, 53.0f, contentRW - 46.0f, 16.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::medium, 10.5f, 0.14f),
                     cream.withAlpha (0.58f));

    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (headerLeft, 78.0f, (float) w - 68.0f, 1.0f);

    const auto labelFont = theme::font (theme::Weight::medium, 10.0f, 0.12f);
    const auto mutedCream = cream.withAlpha (0.58f);

    theme::drawText (g, "CURRENT PROJECT",
                     { x, 94.0f, contentRW, 15.0f },
                     juce::Justification::centredLeft, labelFont, mutedCream);

    const auto currentName = currentFolder == juce::File()
                                 ? juce::String ("None")
                                 : projectNameFor (currentFolder).toUpperCase();
    g.setFont (theme::font (theme::Weight::semibold, 14.5f, 0.05f));
    g.setColour (theme::colours::green);
    g.drawFittedText (currentName, currentNameArea, juce::Justification::centredLeft, 1, 0.85f);

    theme::drawText (g, "LIBRARY FOLDER",
                     { x, 152.0f, contentRW, 15.0f },
                     juce::Justification::centredLeft, labelFont, mutedCream);

    const bool hasFolder = libraryFolder.isDirectory();
    const auto pathText = hasFolder ? libraryFolder.getFullPathName() : juce::String ("No folder selected");
    g.setFont (theme::font (theme::Weight::medium, 11.0f, 0.02f));
    g.setColour (hasFolder ? cream : theme::colours::coral);
    g.drawFittedText (pathText, libraryPathArea, juce::Justification::centredLeft, 2, 0.78f);

    theme::drawText (g, "Each project is a subfolder in this folder.",
                     { x, 210.0f, contentRW, 15.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::regular, 9.3f, 0.02f),
                     cream.withAlpha (0.55f));

    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (x, 280.0f, contentRW, 1.0f);

    theme::drawText (g, "PROJECTS",
                     { x, 290.0f, contentRW - 110.0f, 16.0f },
                     juce::Justification::centredLeft, labelFont, mutedCream);

    const auto countText = juce::String ((int) projects.size())
                           + (projects.size() == 1 ? " PROJECT" : " PROJECTS");
    theme::drawText (g, countText,
                     { x + contentRW - 120.0f, 290.0f, 120.0f, 16.0f },
                     juce::Justification::centredRight, labelFont, mutedCream);

    const float templatesDividerY = (float) (getHeight() - 300);
    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (x, templatesDividerY, contentRW, 1.0f);

    theme::drawText (g, "TEMPLATES",
                     { x, templatesDividerY + 12.0f, contentRW - 120.0f, 16.0f },
                     juce::Justification::centredLeft, labelFont, mutedCream);
    const auto templateCountText = juce::String ((int) templates.size())
                                   + (templates.size() == 1 ? " TEMPLATE" : " TEMPLATES");
    theme::drawText (g, templateCountText,
                     { x + contentRW - 130.0f, templatesDividerY + 12.0f, 130.0f, 16.0f },
                     juce::Justification::centredRight, labelFont, mutedCream);

    theme::drawText (g, "New projects use the selected template (channel setup, no audio).",
                     { x, (float) getHeight() - 194.0f, contentRW, 14.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::regular, 9.3f, 0.02f),
                     cream.withAlpha (0.50f));

    const float bottomDividerY = (float) (getHeight() - 166);
    g.setColour (cream.withAlpha (0.14f));
    g.fillRect (x, bottomDividerY, contentRW, 1.0f);

    theme::drawText (g, "NEW PROJECT",
                     { x, (float) (getHeight() - 154), contentRW, 16.0f },
                     juce::Justification::centredLeft, labelFont, mutedCream);

    g.setFont (theme::font (theme::Weight::medium, 10.5f, 0.03f));
    g.setColour (statusColour == theme::colours::mute ? cream.withAlpha (0.68f) : statusColour);
    g.drawFittedText (statusText, statusArea, juce::Justification::centredLeft, 1, 0.85f);
}

void ProjectsPanel::paintOverChildren (juce::Graphics& g)
{
    if (! projects.empty())
        return;

    auto area = projectsListArea.reduced (14, 10).toFloat();
    const bool hasFolder = libraryFolder.isDirectory();
    const auto cream = theme::light::cream;

    theme::drawText (g, hasFolder ? "No projects in this folder yet."
                                  : "Choose a library folder first.",
                     { area.getX(), area.getCentreY() - 18.0f, area.getWidth(), 18.0f },
                     juce::Justification::centred,
                     theme::font (theme::Weight::medium, 12.0f, 0.04f),
                     cream.withAlpha (0.58f));

    if (hasFolder)
    {
        theme::drawText (g, "Type a name below and click NEW PROJECT.",
                         { area.getX(), area.getCentreY() + 4.0f, area.getWidth(), 18.0f },
                         juce::Justification::centred,
                         theme::font (theme::Weight::regular, 10.5f, 0.02f),
                         cream.withAlpha (0.45f));
    }
}

} // namespace seis
