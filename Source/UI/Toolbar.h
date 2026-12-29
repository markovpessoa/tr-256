#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"
#include "Widgets.h"

namespace seis
{

/** Small pill button used in the top toolbar. Text buttons show an uppercase
    label; icon buttons (command glyphs, gear, curved undo/redo arrows) are
    compact squares with their names in the tooltip. */
class ToolbarButton final : public juce::Component,
                            public juce::SettableTooltipClient
{
public:
    enum class Icon { none, gear, undo, redo, metronome, monitor, hack, lyrics, project, exportMix };

    explicit ToolbarButton (const juce::String& text, Icon iconToUse = Icon::none);

    void setText (const juce::String& newText);
    void setToggled (bool on);
    void setToggledAccentColour (juce::Colour colour) { toggledAccent = colour; }
    void setProgress (bool active, float progress);

    int getPreferredWidth() const;

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

private:
    juce::String text;
    Icon icon { Icon::none };
    bool toggled { false };
    bool pressed { false };
    bool hover { false };
    bool progressActive { false };
    float progressValue { 0.0f };
    juce::Colour toggledAccent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToolbarButton)
};

/**
    Compact "− 120 BPM +" pill for the metronome tempo (30..300 BPM, whole
    numbers):
      - click − / + to step 1 BPM;
      - drag the number up/down (2.4 px per BPM, Shift = fine 0.5);
      - mouse wheel over the pill steps 2 BPM (Shift = 1);
      - double-click the number resets to 120 BPM.
*/
class BpmControl final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    BpmControl();

    void setBpm (float newBpm);
    float getBpm() const noexcept { return bpm; }

    static constexpr float preferredWidth = 128.0f;

    std::function<void (float)> onBpmChanged;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    enum class Zone { none, minus, value, plus };

    Zone zoneAt (juce::Point<float>) const noexcept;
    void setBpmInternal (float newBpm, bool notify);
    void adjust (float delta, bool notify);

    float bpm { 120.0f };
    Zone hoverZone { Zone::none };
    bool draggingValue { false };
    bool minusDown { false };
    bool plusDown { false };
    float dragStartY { 0.0f };
    float dragStartBpm { 120.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BpmControl)
};

/**
    Command bar overlaid on the baked header bar (top-bar) of the 3D faceplate,
    to the right of the rendered "Multitrack Tape Recorder" title: project name,
    status messages, the metronome controls (toggle, beat dots, BPM) and the
    project / monitor / export / audio commands that are not part of the
    original HTML panel.
*/
class Toolbar final : public juce::Component
{
public:
    Toolbar();

    void setProjectName (const juce::String& name);
    void setProjectPanelOpen (bool open);
    void setStatus (const juce::String& text, juce::Colour colour = theme::colours::mute);
    void setMonitorOn (bool on);
    void setMixSlot (int slot);
    void setMixBypass (bool bypass);
    void setMetronomeOn (bool on);
    void setBpm (float bpm);
    void setMetronomeVolume (float volume);
    void setBeatIndicator (bool active, int beatIndex, float brightness);
    void setExportState (bool active, float progress);
    void setCommandEnabled (bool projectEnabled, bool exportEnabled);
    void setLyricsPanelOpen (bool open);
    void setSettingsPanelOpen (bool open);
    void setExportPanelOpen (bool open);
    void setAmpPanelOpen (bool open);
    void setUndoRedoEnabled (bool canUndo, bool canRedo);

    std::function<void()> onChooseProject;
    std::function<void()> onLyricsToggled;
    std::function<void()> onExport;
    std::function<void()> onAmpToggled;
    std::function<void()> onSettings;
    std::function<void()> onMonitorToggled;
    std::function<void(int)> onMixSlotSelected;
    std::function<void()> onMixBypassToggled;
    std::function<void()> onMetronomeToggled;
    std::function<void (float)> onBpmChanged;
    std::function<void (float)> onMetronomeVolumeChanged;
    std::function<void()> onUndo;
    std::function<void()> onRedo;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ToolbarButton monitorButton;
    ToolbarButton ampButton;
    ToolbarButton projectButton;
    ToolbarButton lyricsButton;
    ToolbarButton exportButton;
    ToolbarButton settingsButton;
    ToolbarButton undoButton;
    ToolbarButton redoButton;
    ToolbarButton mixAButton;
    ToolbarButton mixBButton;
    ToolbarButton mixBypassButton;

    ToolbarButton metronomeButton;
    BpmControl bpmControl;
    Knob metronomeVolumeKnob;
    juce::Rectangle<int> beatDotsArea;

    bool beatActive { false };
    int beatIndex { 0 };
    float beatBrightness { 0.0f };

    juce::String projectName { "My Project" };
    juce::String statusText;
    juce::Colour statusColour { theme::colours::mute };
    bool exporting { false };
    float exportProgress { 0.0f };
    int panelSeparatorX { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Toolbar)
};

} // namespace seis
