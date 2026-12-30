#pragma once

#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"
#include "Widgets.h"

namespace tr256
{

/**
    Right-side project-library panel attached next to the 1820x1080 console
    (same 441x1080 slot and skin artwork as the lyrics drawer): shows the
    chosen library folder, lets the user change it, lists the TR-256 projects
    inside it (click to open / switch) and creates a new project folder with
    the NEW PROJECT button. Toggled from the PROJECT toolbar button; mutually
    exclusive with the lyrics panel.
*/
class ProjectsPanel final : public juce::Component,
                            private juce::ListBoxModel
{
public:
    static constexpr int preferredWidth = 441;
    static constexpr int preferredHeight = 1080;

    ProjectsPanel();
    ~ProjectsPanel() override;

    void setLibraryFolder (const juce::File& folder);
    void setProjects (const std::vector<juce::File>& folders, const juce::File& currentProjectFolder);
    void setTemplates (const std::vector<juce::File>& templateFiles,
                       const juce::File& selectTemplate = juce::File());
    juce::File getSelectedTemplateFile() const { return selectedTemplate; }
    void setStatus (const juce::String& text, juce::Colour colour = theme::colours::mute);
    void refreshThemeColours();

    juce::File getLibraryFolder() const { return libraryFolder; }
    void resetNewProjectEditor();
    void focusNewProjectEditor();
    void resetTemplateEditor();

    std::function<void()> onCloseRequested;
    std::function<void()> onChooseLibrary;
    std::function<void()> onRefreshRequested;
    std::function<bool (const juce::String&, const juce::File&)> onNewProject;
    std::function<bool (const juce::String&)> onSaveTemplate;
    std::function<void (const juce::File&)> onDeleteTemplate;
    std::function<void (const juce::File&)> onOpenProject;
    std::function<void (const juce::File&)> onRenameProject;
    std::function<void (const juce::File&)> onDeleteProject;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    // juce::ListBoxModel
    int getNumRows() override;
    void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height,
                           bool rowIsSelected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;

    void triggerNewProject();
    void triggerSaveTemplate();
    void updateTemplateSelection();
    void openProjectRow (juce::File folder);

    juce::File libraryFolder;
    juce::File currentFolder;
    std::vector<juce::File> projects;
    std::vector<juce::File> templates;
    juce::File selectedTemplate;

    juce::String statusText;
    juce::Colour statusColour { theme::colours::mute };

    juce::ListBox projectList;
    juce::ComboBox templateCombo;
    juce::TextEditor newNameEditor;
    juce::TextEditor templateNameEditor;
    MarkerButton closeButton;
    MarkerButton chooseFolderButton;
    MarkerButton refreshButton;
    MarkerButton newProjectButton;
    MarkerButton saveTemplateButton;
    MarkerButton deleteTemplateButton;

    juce::Rectangle<int> currentNameArea;
    juce::Rectangle<int> libraryPathArea;
    juce::Rectangle<int> projectsListArea;
    juce::Rectangle<int> statusArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProjectsPanel)
};

} // namespace tr256
