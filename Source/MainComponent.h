#pragma once

#include <array>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/AudioEngine.h"
#include "Audio/Exporter.h"
#include "Audio/Parameters.h"
#include "Audio/ProjectState.h"
#include "UI/DeckPanel.h"
#include "UI/LookAndFeel.h"
#include "UI/ReverbPanel.h"
#include "UI/Skin3D.h"

namespace tr256
{

class Stage;

/**
    Root component: owns the parameters, the audio engine, the project and
    the 1820x1080 logical canvas (the full Blender 3D background image, with
    the command toolbar overlaid on its baked header bar), scaled uniformly to
    the window with a locked aspect ratio.
*/
class MainComponent final : public juce::Component,
                            private juce::Timer
{
public:
    enum class Mode { live, preview };

    /** Fixed logical canvas: the full Blender 3D background image
        (1820 x 1080, no crop), including the header bar and waveform display.
        Either right-side drawer (projects or lyrics/notes) is attached to its
        right edge (441 px), so the logical canvas grows to 2261 x 1080 while
        one is open. */
    static constexpr int canvasWidth = 1820;
    static constexpr int canvasHeight = 1080;
    static constexpr int sidePanelWidth = 441;

    explicit MainComponent (Mode mode = Mode::live,
                            const juce::File& startupProjectFolder = juce::File());
    ~MainComponent() override;

    /** Puts the panel in its resting pose for --render-preview. */
    void preparePreviewSnapshot();

    double getPreferredAspectRatio() const noexcept
    {
        const int logicalWidth = canvasWidth + (isSidePanelOpen() ? sidePanelWidth : 0);
        return (double) logicalWidth / (double) canvasHeight;
    }

    bool isLyricsPanelOpen() const noexcept { return lyricsPanelOpen; }
    bool isAmpPanelOpen() const noexcept { return ampPanelOpen; }
    bool isExportPanelOpen() const noexcept { return exportPanelOpen; }
    bool isSidePanelOpen() const noexcept
    {
        return lyricsPanelOpen || projectsPanelOpen || ampPanelOpen
               || settingsPanelOpen || exportPanelOpen;
    }

    std::function<void()> onContentAspectChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusLost (FocusChangeType) override;

private:
    friend class Stage;

    void timerCallback() override;
    void runUiFrame (double nowMs);
    void onDisplayVBlank (double timestampSec);

    // ---- Transport callbacks (from the deck / toolbar) ---------------------
    void handleTransportPress (TransportAction action);
    void handleTransportRelease (TransportAction action);
    void handleTogglePlay();
    void handleToggleRecord();
    void finishRecordingFromTransport (bool pausePlayback);
    void handleStop();
    void seekToNormalised (double normalised);
    void updateScrubDirection();
    void releaseAllHeldInputs();
    bool isEditingText() const;
    void handleRecordingFinished();
    void syncArmButtons (TransportState state);
    void setTrimInAtPlayhead();
    void setTrimOutAtPlayhead();
    void togglePunchIn();
    void togglePunchOut();
    void clearPunchMarkers();
    void applyTrimRangeToEngine();
    void syncWaveformMarkers();
    void syncClipOverlay (TransportState state);
    void handleClipTrimmed (int trackIndex, int clipIndex, double newStart, double newEnd);
    void handleClipMoved (int trackIndex, int clipIndex, double newStartSeconds);
    void handleClipGainChanging (int trackIndex, int clipIndex, float gainDb);
    void handleClipGainChanged (int trackIndex, int clipIndex, float gainDb);
    void handleClipSliced (int trackIndex, int clipIndex, double cutSeconds);
    void handleClipDuplicated (int trackIndex, int clipIndex, double gridSeconds);
    void handleClipDeleted (int trackIndex, int clipIndex);
    void updateMarkerUi();
    double effectiveTrimStart (double timeline) const noexcept;
    double effectiveTrimEnd (double timeline) const noexcept;

    // ---- Parameter callbacks ------------------------------------------------
    void parametersChanged();
    void parametersToggled();
    void reverbChanged();
    void gridChanged (bool enabled);
    MixSnapshot captureMixSnapshot() const;
    void storeActiveMixSnapshot();
    void resetMixSnapshots();
    void applyMixSnapshot (const MixSnapshot& snapshot);
    void selectMixSlot (int slot);
    void toggleMixBypass();
    void trackNameChanged (int index, const juce::String& name);
    void trackContextMenu (int index);
    void monitorToggled();
    void metronomeToggled();
    void metronomeBpmChanged (float bpm);
    void metronomeVolumeChanged (float volume);
    void monitorOutChanged();
    void adjustMonitorOut (float deltaKnob);

    // ---- Project ------------------------------------------------------------
    juce::File rememberedProjectFile() const;
    juce::File readRememberedProjectFolder() const;
    void rememberProject (const juce::File& folder);
    juce::File rememberedLibraryFile() const;
    juce::File readRememberedLibraryFolder() const;
    void rememberLibraryFolder (const juce::File& folder);
    juce::File waveformTrimOnlyPreferenceFile() const;
    bool readWaveformTrimOnlyPreference() const;
    void persistWaveformTrimOnlyPreference (bool on);
    juce::File waveformVerticalZoomPreferenceFile() const;
    float readWaveformVerticalZoomPreference() const;
    void persistWaveformVerticalZoomPreference (float value);
    juce::File monitorOutPreferenceFile() const;
    float readMonitorOutPreference() const;
    void persistMonitorOutPreference (float value);
    static bool isTR256ProjectFolder (const juce::File& folder);
    std::vector<juce::File> scanLibraryProjects() const;
    void loadProject (const juce::File& folder, bool isInitial);
    void saveProjectNow();
    void syncUiFromParameters();
    void updateProjectDurationsFromEngine();
    void markProjectDirty();

    // ---- Undo / Redo (project edits, clips, parameters, lyrics) -------------
    struct HistoryLayerAudio
    {
        int track { -1 };
        int layer { 0 }; // 0 = base audio, > 0 = additional (punch/overdub) layer
        bool present { true };
        juce::int64 offsetSamples { 0 };
        juce::String fileName;
        std::shared_ptr<TrackAudio> audio;
        /** WAV file name inside <project>/History/audio for persisted snapshots. */
        juce::String storedAudioFile;
        /** Project WAV file name referenced directly (recorded layers are not
            duplicated into History/audio until an undo/redo needs them). */
        juce::String projectAudioFile;
    };

    struct HistoryEntry
    {
        ProjectState state;
        std::vector<HistoryLayerAudio> audio;
    };

    struct PendingRecording
    {
        bool active { false };
        HistoryEntry preEntry;
    };

    ProjectState captureHistoryState();
    void resetHistory();
    void loadHistoryFromProjectStore();
    void recordHistoryStep (const juce::String& tag, bool coalesce = false);
    void applyHistoryState (const HistoryEntry& entry);
    bool undo();
    bool redo();
    void updateUndoRedoButtons();

    // ---- Undo / Redo persistence (<project>/History) -------------------------
    juce::File historyStoreFolder() const;
    juce::File historyAudioFolder() const;
    juce::File historyStoreFile() const;
    juce::File historyAudioFile (const juce::String& storedFile) const;
    bool materializeHistoryAudio (HistoryEntry& entry, juce::String& error) const;
    bool preserveHistoryProjectAudio (HistoryEntry& entry, juce::String& error);
    bool writePersistedHistory (juce::String& error);
    void flushPersistedHistory();
    void clearPersistedHistory();

    // ---- Projects side panel ------------------------------------------------
    void toggleProjectsPanel();
    void setProjectsPanelOpen (bool shouldOpen);
    void toggleLyricsPanel();
    void setLyricsPanelOpen (bool shouldOpen);
    void toggleAmpPanel();
    void setAmpPanelOpen (bool shouldOpen, int track = -1);
    void selectAmpTrack (int index);
    void moveChannel (int slot, int direction);
    void toggleSettingsPanel();
    void setSettingsPanelOpen (bool shouldOpen);
    void toggleExportPanel();
    void setExportPanelOpen (bool shouldOpen);
    void handleLyricsChanged();
    juce::File templatesFolder() const;
    std::vector<juce::File> scanTemplates() const;
    void refreshProjectsPanel (const juce::File& selectedTemplate = juce::File());
    void chooseLibraryFolder();
    bool createNewProject (const juce::String& requestedName,
                           const juce::File& templateFile = juce::File());
    bool saveCurrentAsTemplate (const juce::String& requestedName);
    void deleteTemplateRequested (const juce::File& templateFile);
    void openProjectFromLibrary (const juce::File& folder);
    void renameProjectRequested (const juce::File& folder);
    bool renameProjectTo (const juce::File& folder, const juce::String& requestedName);
    void deleteProjectRequested (const juce::File& folder);

    // ---- Commands -----------------------------------------------------------
    void reloadSkinAssets();
    void requestExport (bool stems, const juce::File& destinationFolder);
    void handleExportFinished (bool stems, bool success, const juce::String& message,
                               const juce::File& outputFile, const juce::File& folder);
    void onSettingsPanelClosed();
    void importWavIntoTrack (int track);
    void clearTrackRequested (int track);
    void handleSaveFinishedIfAny();
    void refreshOverview (bool force);

    Mode mode;

    Parameters parameters;
    AudioEngine engine;
    TR256LookAndFeel lookAndFeel;
    std::unique_ptr<Stage> stage;
    std::unique_ptr<juce::MouseListener> mainAreaFocusMouseListener;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    ProjectState project;
    juce::File projectFolder;
    juce::File projectFile;
    juce::File libraryRootFolder;
    bool rememberProjectFolder { true };

    // ---- Timing / UI state --------------------------------------------------
    static constexpr int overviewBins = 1024;

    double lastFrameMs { 0.0 };
    double lastVBlankTickMs { -1.0 };
    std::unique_ptr<juce::VBlankAttachment> vBlankAttachment;
    double lastOverviewMs { 0.0 };
    double lastChangeMs { 0.0 };
    double lastDeviceCheckMs { 0.0 };
    bool peaksDirty { true };
    /** Cached pre-fader peak bins of each track; re-scanned only when track
        audio/timeline changes, never on knob/fader moves (lock-free). */
    bool rawPeaksDirty { true };
    std::array<std::vector<float>, numTracks> trackRawPeaks;
    bool projectDirty { false };
    bool waveformTrimOnlyPreference { false };
    float waveformVerticalZoomPreference { 0.5f };
    std::array<MixSnapshot, 2> mixSnapshots;
    int activeMixSlot { 0 };
    bool lyricsPanelOpen { false };
    bool projectsPanelOpen { false };
    bool ampPanelOpen { false };
    int ampPanelTrack { 0 };
    bool settingsPanelOpen { false };
    bool exportPanelOpen { false };
    static constexpr size_t maxHistoryEntries = 50;
    std::vector<HistoryEntry> undoHistory;
    std::vector<HistoryEntry> redoHistory;
    HistoryEntry historyCurrentState;
    bool historyStoreDirty { false };
    PendingRecording pendingRecording;
    juce::String lastHistoryTag;
    double lastHistoryTimeMs { -1.0e9 };
    bool restoringHistory { false };
    double liveAccumMs { 0.0 };
    float livePeak { 0.0f };
    bool waveformLiveCaptureActive { false };
    double overviewTimeline { -1.0 };
    std::vector<float> mixPeaks;
    TransportState previousState { TransportState::stopped };
    bool hasPunchInMarker { false };
    bool punchInArmed { false };
    double punchInSeconds { 0.0 };
    bool hasPunchOutMarker { false };
    bool punchOutArmed { false };
    double punchOutSeconds { 0.0 };
    bool punchPreRollActiveUi { false };
    bool recordingTakeHandled { false };
    double lastKnownSampleRate { 48000.0 };
    juce::String lastDeviceSummary;

    // ---- Held keys / buttons -------------------------------------------------
    bool rewMouseHeld { false };
    bool ffMouseHeld { false };
    bool rewKeyHeld { false };
    bool ffKeyHeld { false };
    bool spaceKeyHeld { false };
    bool rKeyHeld { false };
    bool cKeyHeld { false };
    bool mKeyHeld { false };
    bool upKeyHeld { false };
    bool downKeyHeld { false };
    bool inKeyHeld { false };
    bool outKeyHeld { false };
    bool punchInKeyHeld { false };
    bool punchOutKeyHeld { false };
    bool trimOnlyKeyHeld { false };
    bool gridKeyHeld { false };
    std::array<bool, tracksPerBank> numberKeyHeld {};
    bool waveformScrubHeld { false };
    int scrubDirection { 0 };
    int lastRawScrubDirection { 0 };
    bool scrubBoundaryReached { false };

    // ---- Export / dialogs ------------------------------------------------------
    std::unique_ptr<MixdownExporter> exporter;
    std::unique_ptr<StemExporter> stemExporter;
    bool exporting { false };
    bool exportingStems { false };
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

} // namespace tr256
