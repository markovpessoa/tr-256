#include "MainComponent.h"

#include <cmath>

#include "UI/DeckPanel.h"
#include "UI/MasterStrip.h"
#include "UI/Theme.h"
#include "UI/Toolbar.h"
#include "UI/TrackStrip.h"
#include "UI/WaveformPanel.h"

namespace seis
{

// ===========================================================================
// Stage: fixed 1760 x 1056 logical canvas (toolbar + console panel +
// full-width waveform container below all other elements)
// ===========================================================================

class Stage final : public juce::Component
{
public:
    Stage (MainComponent& ownerIn, Parameters& params)
        : owner (ownerIn),
          toolbar(),
          master (params),
          deck (params),
          reverbPanel (params),
          waveform()
    {
        for (int i = 0; i < numTracks; ++i)
            strips[(size_t) i] = std::make_unique<TrackStrip> (i, params);

        addAndMakeVisible (toolbar);
        addAndMakeVisible (master);
        addAndMakeVisible (deck);
        addAndMakeVisible (reverbPanel);
        addAndMakeVisible (waveform);

        for (auto& strip : strips)
            addAndMakeVisible (*strip);

        toolbar.onChooseProject = [this] { owner.chooseProjectFolder(); };
        toolbar.onExport = [this] { owner.exportMix(); };
        toolbar.onAudioSettings = [this] { owner.openAudioSettings(); };
        toolbar.onMonitorToggled = [this] { owner.monitorToggled(); };
        toolbar.onMetronomeToggled = [this] { owner.metronomeToggled(); };
        toolbar.onBpmChanged = [this] (float bpm) { owner.metronomeBpmChanged (bpm); };
        toolbar.onMetronomeVolumeChanged = [this] (float volume) { owner.metronomeVolumeChanged (volume); };

        for (auto& strip : strips)
        {
            strip->onParameterChanged = [this] { owner.parametersChanged(); };
            strip->onNameChanged = [this] (int index, const juce::String& name) { owner.trackNameChanged (index, name); };
            strip->onEditFinished = [this] { owner.grabKeyboardFocus(); };
            strip->onContextMenu = [this] (int index) { owner.trackContextMenu (index); };
        }

        master.onParameterChanged = [this] { owner.parametersChanged(); };

        deck.onPress = [this] (TransportAction action) { owner.handleTransportPress (action); };
        deck.onRelease = [this] (TransportAction action) { owner.handleTransportRelease (action); };
        waveform.onSeekRequested = [this] (double normalised) { owner.seekToNormalised (normalised); };
        reverbPanel.onReverbChanged = [this] { owner.reverbChanged(); };
        deck.onStatusFlash = [this] (const juce::String& text, juce::Colour colour)
        {
            toolbar.setStatus (text, colour);
        };
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colours::windowBackground);

        const juce::Rectangle<float> unit (0.0f, 40.0f, (float) MainComponent::canvasWidth,
                                          (float) MainComponent::canvasHeight - 40.0f);
        g.setColour (theme::colours::bg);
        g.fillRoundedRectangle (unit, 14.0f);

        g.setColour (theme::colours::stroke2);
        g.drawRoundedRectangle (unit.reduced (0.5f), 14.0f, 1.0f);
    }

    void resized() override
    {
        toolbar.setBounds (0, 2, MainComponent::canvasWidth, 36);

        // Tighter frame: unit padding 15 (plus 1 px border) -> 15 px margins and
        // a 1728 x 870 row for the channels/master/deck. The waveform container
        // sits below that row, spanning the full inner width (1728 px).
        const int contentX = 15;
        const int contentY = 40 + 15;
        const int contentH = 870;
        const float contentW = (float) MainComponent::canvasWidth - 2.0f - 30.0f;
        constexpr int panelGap = 12;
        constexpr int waveformHeight = 104;

        // Slim channels (140 px) packed with tight 12 px gaps and the master
        // (172 px); the deck takes the remaining width (632 px) so the console
        // fills the unit edge to edge — the extra window width goes to the
        // tape/reels column.
        constexpr float channelWidth = 140.0f;
        constexpr float masterWidth = 172.0f;
        constexpr float gap = 12.0f;
        const float usedBeforeDeck = channelWidth * (float) numTracks
                                     + gap * (float) (numTracks - 1)
                                     + gap + masterWidth + gap;
        const float deckWidth = contentW - usedBeforeDeck; // 632 px

        float x = (float) contentX;

        for (int i = 0; i < numTracks; ++i)
        {
            strips[(size_t) i]->setBounds ((int) std::lround (x), contentY,
                                           (int) std::lround (channelWidth), contentH);
            x += channelWidth + gap;
        }

        const int masterX = (int) std::lround (x);
        constexpr int reverbHeight = 194;

        // Reverb return sits on top of the master strip, aligned with the top of
        // the channels; the master strip takes the remaining height below it.
        reverbPanel.setBounds (masterX, contentY, (int) std::lround (masterWidth), reverbHeight);
        master.setBounds (masterX, contentY + reverbHeight + panelGap, (int) std::lround (masterWidth),
                          contentH - reverbHeight - panelGap);
        x += masterWidth + gap;
        deck.setBounds ((int) std::lround (x), contentY, (int) std::lround (deckWidth), contentH);

        // Full-width waveform container below the whole console, aligned with
        // the outer edges of the channel/master/deck row.
        waveform.setBounds (contentX, contentY + contentH + panelGap,
                            (int) std::lround (contentW), waveformHeight);
    }

    MainComponent& owner;
    Toolbar toolbar;
    std::array<std::unique_ptr<TrackStrip>, numTracks> strips;
    MasterStrip master;
    DeckPanel deck;
    ReverbPanel reverbPanel;
    WaveformPanel waveform;
};

// ===========================================================================
// MainComponent
// ===========================================================================

MainComponent::MainComponent (Mode componentMode, const juce::File& startupProjectFolder)
    : mode (componentMode),
      engine (parameters)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    setLookAndFeel (&lookAndFeel);
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

    stage = std::make_unique<Stage> (*this, parameters);
    addAndMakeVisible (*stage);
    tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 700);

    if (mode == Mode::preview)
    {
        project = ProjectState::defaultForFolder (ProjectState::defaultProjectFolder());
        project.projectName = "My Project";

        MixSnapshot snap;
        for (int t = 0; t < numTracks; ++t)
        {
            snap.tracks[(size_t) t] = project.tracks[(size_t) t].settings;
            snap.tracks[(size_t) t].armed = false;
        }

        snap.master = project.master;
        snap.reverb = project.reverb;
        parameters.apply (snap);
        syncUiFromParameters();
        stage->toolbar.setProjectName (project.projectName);
        stage->toolbar.setStatus ("Ready", theme::colours::mute);
        stage->toolbar.setCommandEnabled (false, false);
        return;
    }

    if (startupProjectFolder != juce::File())
    {
        // Explicit --project-folder: open it for this session without
        // touching the remembered project (useful for tests and portable use).
        projectFolder = startupProjectFolder;
        rememberProjectFolder = false;
    }
    else
    {
        projectFolder = readRememberedProjectFolder();
    }

    engine.setProjectFolder (projectFolder);

    const juce::String openError = engine.open();
    lastKnownSampleRate = engine.getSampleRate();
    lastDeviceSummary = engine.getDeviceSummary();

    loadProject (projectFolder, true);

    if (openError.isNotEmpty())
        stage->toolbar.setStatus ("No audio device: " + openError, theme::colours::coral);
    else
        stage->toolbar.setStatus ("Ready - " + engine.getDeviceSummary(), theme::colours::mute);

    stage->toolbar.setMonitorOn (engine.outputMonitoringEnabled.load());

    lastFrameMs = juce::Time::getMillisecondCounterHiRes();
    lastDeviceCheckMs = lastFrameMs;
    startTimerHz (60);
}

MainComponent::~MainComponent()
{
    stopTimer();

    if (mode == Mode::live)
    {
        if (engine.isRecording())
            engine.stop();

        saveProjectNow();
        engine.waitForSaveToFinish (8000);
        juce::String ignored;
        std::vector<int> saved;
        engine.consumeSaveFinished (ignored, saved);
    }

    settingsWindow.reset();
    exporter.reset();
    fileChooser.reset();
    tooltipWindow.reset();
    engine.close();
    stage.reset();
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void MainComponent::preparePreviewSnapshot()
{
    stage->deck.setCounterSeconds (0.0);
    stage->waveform.setOverview ({}, 0.0, false);
    stage->deck.setVuPeaks (0.0f, 0.0f);
    stage->deck.advance (0.016, TransportState::stopped, 0.0);

    for (auto& strip : stage->strips)
        strip->setMeters (0.0f, 0.0f, 0.016f);

    stage->master.setMeters (0.0f, 0.0f, 0.0f, 0.016f);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (theme::colours::windowBackground);
}

void MainComponent::resized()
{
    if (stage == nullptr)
        return;

    const double scale = juce::jmin ((double) getWidth() / (double) canvasWidth,
                                     (double) getHeight() / (double) canvasHeight);
    const double ox = ((double) getWidth() - (double) canvasWidth * scale) * 0.5;
    const double oy = ((double) getHeight() - (double) canvasHeight * scale) * 0.5;

    stage->setBounds (0, 0, canvasWidth, canvasHeight);
    stage->setTransform (juce::AffineTransform::scale ((float) scale).translated ((float) ox, (float) oy));
}

// ---------------------------------------------------------------------------
// Keyboard
// ---------------------------------------------------------------------------

bool MainComponent::isEditingText() const
{
    return dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr;
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    if (mode != Mode::live || isEditingText())
        return false;

    const int code = key.getKeyCode();

    if (code == juce::KeyPress::spaceKey)
    {
        if (! spaceKeyHeld)
        {
            spaceKeyHeld = true;
            engine.playTransportSound (true);
            handleTogglePlay();
        }

        return true;
    }

    const auto character = key.getTextCharacter();

    if (character == 'r' || character == 'R')
    {
        if (! rKeyHeld)
        {
            rKeyHeld = true;
            engine.playTransportSound (true);
            handleToggleRecord();
        }

        return true;
    }

    if (code == juce::KeyPress::leftKey)
    {
        if (! rewKeyHeld)
        {
            rewKeyHeld = true;
            stage->deck.setHeld (TransportAction::rew, true);
            engine.playTransportSound (true);
            updateScrubDirection();
        }

        return true;
    }

    if (code == juce::KeyPress::rightKey)
    {
        if (! ffKeyHeld)
        {
            ffKeyHeld = true;
            stage->deck.setHeld (TransportAction::ff, true);
            engine.playTransportSound (true);
            updateScrubDirection();
        }

        return true;
    }

    return false;
}

bool MainComponent::keyStateChanged (bool)
{
    if (mode != Mode::live || isEditingText())
        return false;

    bool handled = false;

    if (spaceKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::spaceKey))
    {
        spaceKeyHeld = false;
        engine.playTransportSound (false);
        handled = true;
    }

    if (rKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown ('R'))
    {
        rKeyHeld = false;
        engine.playTransportSound (false);
        handled = true;
    }

    if (rewKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::leftKey))
    {
        rewKeyHeld = false;
        stage->deck.setHeld (TransportAction::rew, false);
        engine.playTransportSound (false);
        updateScrubDirection();
        handled = true;
    }

    if (ffKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::rightKey))
    {
        ffKeyHeld = false;
        stage->deck.setHeld (TransportAction::ff, false);
        engine.playTransportSound (false);
        updateScrubDirection();
        handled = true;
    }

    return handled;
}

void MainComponent::focusLost (FocusChangeType)
{
    releaseAllHeldInputs();
}

void MainComponent::releaseAllHeldInputs()
{
    if (spaceKeyHeld)
    {
        spaceKeyHeld = false;
        engine.playTransportSound (false);
    }

    if (rKeyHeld)
    {
        rKeyHeld = false;
        engine.playTransportSound (false);
    }

    if (rewKeyHeld)
    {
        rewKeyHeld = false;
        stage->deck.setHeld (TransportAction::rew, false);
    }

    if (ffKeyHeld)
    {
        ffKeyHeld = false;
        stage->deck.setHeld (TransportAction::ff, false);
    }

    rewMouseHeld = false;
    ffMouseHeld = false;
    updateScrubDirection();
}

// ---------------------------------------------------------------------------
// Transport
// ---------------------------------------------------------------------------

void MainComponent::updateScrubDirection()
{
    int direction = 0;

    if (rewMouseHeld || rewKeyHeld)
        --direction;

    if (ffMouseHeld || ffKeyHeld)
        ++direction;

    scrubDirection = direction;
}

void MainComponent::handleTransportPress (TransportAction action)
{
    if (mode != Mode::live)
        return;

    switch (action)
    {
        case TransportAction::rew:
            rewMouseHeld = true;
            updateScrubDirection();
            engine.playTransportSound (true);
            break;

        case TransportAction::ff:
            ffMouseHeld = true;
            updateScrubDirection();
            engine.playTransportSound (true);
            break;

        case TransportAction::stop:
            engine.playTransportSound (true);
            handleStop();
            break;

        case TransportAction::play:
            engine.playTransportSound (true);
            handleTogglePlay();
            break;

        case TransportAction::rec:
            engine.playTransportSound (true);
            handleToggleRecord();
            break;
    }
}

void MainComponent::handleTransportRelease (TransportAction action)
{
    if (mode != Mode::live)
        return;

    engine.playTransportSound (false);

    if (action == TransportAction::rew)
    {
        rewMouseHeld = false;
        updateScrubDirection();
    }
    else if (action == TransportAction::ff)
    {
        ffMouseHeld = false;
        updateScrubDirection();
    }
}

void MainComponent::syncArmButtons (TransportState state)
{
    const bool enabled = state != TransportState::recording;

    for (auto& strip : stage->strips)
        strip->setArmEnabled (enabled);
}

void MainComponent::handleTogglePlay()
{
    const auto state = engine.getTransportState();

    if (state == TransportState::recording)
    {
        // Like the single-track Tape Recorder: Space during a recording ends it.
        handleToggleRecord();
        return;
    }

    if (state == TransportState::playing)
    {
        engine.pause();
        stage->deck.flashStatus ("Paused", theme::colours::mute);
        return;
    }

    const auto error = engine.play();

    if (error.isNotEmpty())
        stage->deck.flashStatus (error, theme::colours::coral);
}

void MainComponent::handleToggleRecord()
{
    if (mode != Mode::live)
        return;

    const auto state = engine.getTransportState();

    if (state == TransportState::recording)
    {
        engine.stop();
        handleRecordingFinished();
        syncArmButtons (engine.getTransportState());
        stage->deck.setCounterSeconds (0.0);
        return;
    }

    if (exporting)
    {
        stage->deck.flashStatus ("Wait for the export to finish", theme::colours::coral);
        return;
    }

    const auto error = engine.toggleRecording();

    if (error.isNotEmpty())
    {
        stage->deck.flashStatus (error, theme::colours::coral);
        return;
    }

    stage->waveform.setRollingMode (true);
    rollingPeak = 0.0f;
    rollingAccumMs = 0.0;
    syncArmButtons (engine.getTransportState());
}

void MainComponent::handleStop()
{
    if (mode != Mode::live)
        return;

    const bool wasRecording = engine.isRecording();
    engine.stop();

    if (wasRecording)
        handleRecordingFinished();

    syncArmButtons (engine.getTransportState());
    stage->deck.setCounterSeconds (0.0);
}

void MainComponent::seekToNormalised (double normalised)
{
    if (mode != Mode::live || engine.getTransportState() == TransportState::recording)
        return;

    const double timeline = engine.getTimelineLengthSeconds();

    if (timeline <= 0.0)
        return;

    engine.seekTo (juce::jlimit (0.0, 1.0, normalised) * timeline);
}

void MainComponent::handleRecordingFinished()
{
    stage->waveform.setRollingMode (false);

    for (auto& strip : stage->strips)
        strip->setArmEnabled (true);

    updateProjectDurationsFromEngine();
    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    markProjectDirty();
}

// ---------------------------------------------------------------------------
// Parameters and names
// ---------------------------------------------------------------------------

void MainComponent::markProjectDirty()
{
    lastChangeMs = juce::Time::getMillisecondCounterHiRes();
    projectDirty = true;
}

void MainComponent::parametersChanged()
{
    markProjectDirty();
    peaksDirty = true;
}

void MainComponent::reverbChanged()
{
    markProjectDirty();
}

void MainComponent::trackNameChanged (int index, const juce::String& name)
{
    if (index >= 0 && index < numTracks)
    {
        project.tracks[(size_t) index].name = name;
        markProjectDirty();
    }
}

void MainComponent::monitorToggled()
{
    const bool enabled = ! engine.outputMonitoringEnabled.load (std::memory_order_relaxed);
    engine.outputMonitoringEnabled.store (enabled, std::memory_order_relaxed);
    stage->toolbar.setMonitorOn (enabled);
    stage->toolbar.setStatus (enabled ? "Input monitoring on"
                                      : "Input monitoring off (recording and playback continue)",
                              theme::colours::mute);
}

void MainComponent::metronomeToggled()
{
    const bool enabled = ! parameters.metronomeEnabled.load (std::memory_order_relaxed);
    parameters.metronomeEnabled.store (enabled, std::memory_order_relaxed);
    stage->toolbar.setMetronomeOn (enabled);
    stage->toolbar.setStatus (enabled ? "Metronome on (plays in PLAY/REC)"
                                      : "Metronome off",
                              theme::colours::mute);
    markProjectDirty();
}

void MainComponent::metronomeBpmChanged (float bpm)
{
    parameters.metronomeBpm.store (juce::jlimit (30.0f, 300.0f, bpm), std::memory_order_relaxed);
    markProjectDirty();
}

void MainComponent::metronomeVolumeChanged (float volume)
{
    volume = juce::jlimit (0.0f, 1.0f, volume);
    parameters.metronomeVolume.store (volume, std::memory_order_relaxed);
    stage->toolbar.setStatus ("Metronome volume: "
                                  + juce::String ((int) std::lround (volume * 100.0f)) + "%",
                              theme::colours::mute);
    markProjectDirty();
}

void MainComponent::syncUiFromParameters()
{
    for (int t = 0; t < numTracks; ++t)
    {
        stage->strips[(size_t) t]->setName (project.tracks[(size_t) t].name);
        stage->strips[(size_t) t]->syncFromParameters();
    }

    stage->master.syncFromParameters();
    stage->reverbPanel.syncFromParameters();
    stage->toolbar.setMonitorOn (engine.outputMonitoringEnabled.load (std::memory_order_relaxed));
    stage->toolbar.setMetronomeOn (parameters.metronomeEnabled.load (std::memory_order_relaxed));
    stage->toolbar.setBpm (parameters.metronomeBpm.load (std::memory_order_relaxed));
    stage->toolbar.setMetronomeVolume (parameters.metronomeVolume.load (std::memory_order_relaxed));
}

void MainComponent::updateProjectDurationsFromEngine()
{
    for (int t = 0; t < numTracks; ++t)
        project.tracks[(size_t) t].durationSeconds = engine.getTrackDurationSeconds (t);
}

// ---------------------------------------------------------------------------
// Project persistence
// ---------------------------------------------------------------------------

juce::File MainComponent::rememberedProjectFile() const
{
    return ProjectState::appDataFolder().getChildFile ("last-project.txt");
}

juce::File MainComponent::readRememberedProjectFolder() const
{
    const auto file = rememberedProjectFile();

    if (file.existsAsFile())
    {
        const auto path = file.loadFileAsString().trim();

        if (path.isNotEmpty())
        {
            juce::File folder (path);

            if (folder.isDirectory())
                return folder;
        }
    }

    return ProjectState::defaultProjectFolder();
}

void MainComponent::rememberProject (const juce::File& folder)
{
    const auto file = rememberedProjectFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (folder.getFullPathName());
}

void MainComponent::loadProject (const juce::File& requested, bool isInitial)
{
    if (mode != Mode::live)
        return;

    juce::File folder = requested.getFullPathName().isNotEmpty() ? requested
                                                                  : ProjectState::defaultProjectFolder();

    if (! folder.isDirectory())
        folder.createDirectory();

    // Stop the transport (finalizing any running take) and wait for pending saves.
    if (engine.getTransportState() != TransportState::stopped)
        engine.stop();

    engine.waitForSaveToFinish (8000);
    {
        juce::String ignored;
        std::vector<int> saved;
        engine.consumeSaveFinished (ignored, saved);
    }

    projectFolder = folder;
    projectFile = ProjectState::projectFileForFolder (folder);
    engine.setProjectFolder (folder);

    ProjectState loaded = ProjectState::defaultForFolder (folder);
    juce::String error;
    const bool existed = projectFile.existsAsFile();

    if (existed)
    {
        if (! loaded.loadFromFile (projectFile))
        {
            // A corrupted/truncated .rec is restored from the rolling copy
            // kept in Backups before falling back to a brand new project.
            const auto previous = ProjectState::previousProjectBackupFor (projectFile);
            ProjectState recovered = ProjectState::defaultForFolder (folder);

            if (previous.existsAsFile() && recovered.loadFromFile (previous))
            {
                loaded = recovered;
                projectFile.deleteFile();
                previous.copyFileTo (projectFile);
                error = "Main project invalid - restored from previous backup";
            }
            else
            {
                loaded = ProjectState::defaultForFolder (folder);
                error = "Invalid project - new project created";
            }
        }
    }

    project = loaded;

    if (project.projectName.isEmpty())
        project.projectName = folder.getFileName().isNotEmpty() ? folder.getFileName() : juce::String ("My Project");

    MixSnapshot snap;

    for (int t = 0; t < numTracks; ++t)
    {
        snap.tracks[(size_t) t] = project.tracks[(size_t) t].settings;
        snap.tracks[(size_t) t].armed = false;
    }

    snap.master = project.master;
    snap.reverb = project.reverb;
    snap.clampToRanges();
    parameters.apply (snap);
    parameters.metronomeEnabled.store (project.metronomeEnabled, std::memory_order_relaxed);
    parameters.metronomeBpm.store (juce::jlimit (30.0f, 300.0f, project.metronomeBpm), std::memory_order_relaxed);
    parameters.metronomeVolume.store (juce::jlimit (0.0f, 1.0f, project.metronomeVolume), std::memory_order_relaxed);

    for (int t = 0; t < numTracks; ++t)
        engine.clearTrack (t);

    juce::String importError;

    for (int t = 0; t < numTracks; ++t)
    {
        const auto wav = folder.getChildFile ("Pista " + juce::String (t + 1) + ".wav");

        if (wav.existsAsFile())
        {
            juce::String trackError;

            if (! engine.loadTrack (t, wav, trackError))
                importError = trackError;
        }
    }

    updateProjectDurationsFromEngine();

    for (int t = 0; t < numTracks; ++t)
    {
        project.tracks[(size_t) t].settings = parameters.tracks[(size_t) t].snapshot();
        project.tracks[(size_t) t].settings.armed = false;
    }

    syncUiFromParameters();
    stage->toolbar.setProjectName (project.projectName);
    stage->waveform.setRollingMode (false);
    stage->deck.setCounterSeconds (0.0);
    stage->waveform.setOverview ({}, 0.0, false);
    syncArmButtons (TransportState::stopped);
    stage->toolbar.setMonitorOn (engine.outputMonitoringEnabled.load());

    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    mixPeaks.clear();
    previousState = TransportState::stopped;
    projectDirty = false;
    rollingAccumMs = 0.0;
    rollingPeak = 0.0f;

    if (rememberProjectFolder)
        rememberProject (folder);

    if (error.isNotEmpty())
        stage->toolbar.setStatus (error, theme::colours::coral);
    else if (importError.isNotEmpty())
        stage->toolbar.setStatus (importError, theme::colours::coral);
    else if (! isInitial)
        stage->toolbar.setStatus ("Project loaded: " + project.projectName, theme::colours::mute);
}

void MainComponent::saveProjectNow()
{
    if (mode != Mode::live)
        return;

    project.sampleRate = engine.getSampleRate() > 1000.0 ? engine.getSampleRate() : 48000.0;
    project.bitDepth = 24;
    project.channels = 2;

    for (int t = 0; t < numTracks; ++t)
    {
        auto& track = project.tracks[(size_t) t];
        track.durationSeconds = engine.getTrackDurationSeconds (t);
        track.settings = parameters.tracks[(size_t) t].snapshot();
        track.settings.armed = false;
    }

    project.master.eqHigh        = parameters.masterEqHigh.load (std::memory_order_relaxed);
    project.master.eqMid         = parameters.masterEqMid.load (std::memory_order_relaxed);
    project.master.eqLow         = parameters.masterEqLow.load (std::memory_order_relaxed);
    project.master.compThreshold = parameters.masterCompThresh.load (std::memory_order_relaxed);
    project.master.compMakeup    = parameters.masterCompMakeup.load (std::memory_order_relaxed);
    project.master.saturation    = parameters.masterSaturation.load (std::memory_order_relaxed);
    project.master.fader         = parameters.masterFader.load (std::memory_order_relaxed);

    project.reverb.level    = parameters.reverbLevel.load (std::memory_order_relaxed);
    project.reverb.time     = parameters.reverbTime.load (std::memory_order_relaxed);
    project.reverb.preDelay = parameters.reverbPreDelay.load (std::memory_order_relaxed);
    project.reverb.tone     = parameters.reverbTone.load (std::memory_order_relaxed);

    project.metronomeEnabled = parameters.metronomeEnabled.load (std::memory_order_relaxed);
    project.metronomeBpm = juce::jlimit (30.0f, 300.0f, parameters.metronomeBpm.load (std::memory_order_relaxed));
    project.metronomeVolume = juce::jlimit (0.0f, 1.0f, parameters.metronomeVolume.load (std::memory_order_relaxed));

    if (project.projectName.isEmpty())
        project.projectName = projectFolder.getFileName().isNotEmpty() ? projectFolder.getFileName() : juce::String ("My Project");

    projectFile = ProjectState::projectFileForFolder (projectFolder);
    project.saveToFile (projectFile);
    projectDirty = false;
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

void MainComponent::chooseProjectFolder()
{
    if (mode != Mode::live)
        return;

    if (exporting)
    {
        stage->toolbar.setStatus ("Wait for the export to finish", theme::colours::coral);
        return;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->toolbar.setStatus ("Stop recording before switching projects", theme::colours::coral);
        return;
    }

    if (engine.isSavingTracks())
    {
        stage->toolbar.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return;
    }

    fileChooser = std::make_unique<juce::FileChooser> ("Choose project folder",
                                                       projectFolder, juce::String());

    const auto chooserFlags = juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectDirectories;

    juce::Component::SafePointer<MainComponent> safe (this);
    fileChooser->launchAsync (chooserFlags, [safe] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;

        const auto result = chooser.getResult();

        if (result == juce::File())
            return;

        safe->loadProject (result, false);
        safe->grabKeyboardFocus();
    });
}

void MainComponent::exportMix()
{
    if (mode != Mode::live || exporting)
        return;

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->toolbar.setStatus ("Stop recording before exporting", theme::colours::coral);
        return;
    }

    if (engine.isSavingTracks())
    {
        stage->toolbar.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return;
    }

    if (engine.getTimelineLengthSeconds() <= 0.0)
    {
        stage->toolbar.setStatus ("Nothing to export", theme::colours::coral);
        return;
    }

    const auto mixFolder = projectFolder.getChildFile ("Mix");
    mixFolder.createDirectory();

    const auto baseName = project.projectName + " (mix)";
    juce::File destination;

    for (int index = 1; index < 1000; ++index)
    {
        const auto suffix = index == 1 ? juce::String() : " " + juce::String (index);
        const auto candidate = mixFolder.getChildFile (baseName + suffix + ".wav");

        if (! candidate.existsAsFile())
        {
            destination = candidate;
            break;
        }
    }

    if (destination == juce::File())
        destination = mixFolder.getChildFile (baseName + " final.wav");

    if (exporter == nullptr)
        exporter = std::make_unique<MixdownExporter>();

    juce::Component::SafePointer<MainComponent> safe (this);

    exporter->onFinished = [safe] (MixdownExporter::Result result)
    {
        if (safe == nullptr)
            return;

        safe->exporting = false;
        safe->stage->toolbar.setExportState (false, 0.0f);
        safe->stage->toolbar.setCommandEnabled (true, true);

        if (result.success)
        {
            safe->stage->toolbar.setStatus ("Mix exported: Mix/" + result.outputFile.getFileName(),
                                            theme::colours::green);
            safe->stage->deck.flashStatus ("Exported", theme::colours::green);
        }
        else
        {
            safe->stage->toolbar.setStatus ("Export failed: " + result.message, theme::colours::coral);
        }
    };

    if (exporter->begin (engine, parameters.snapshot(), destination))
    {
        exporting = true;
        stage->toolbar.setExportState (true, 0.0f);
        stage->toolbar.setCommandEnabled (true, false);
        stage->toolbar.setStatus ("Exporting mix...", theme::colours::mute);
    }
    else
    {
        stage->toolbar.setStatus ("Could not start the export", theme::colours::coral);
    }
}

void MainComponent::openAudioSettings()
{
    if (mode != Mode::live)
        return;

    if (settingsWindow == nullptr)
    {
        settingsWindow = std::make_unique<AudioSettingsWindow> (engine.getDeviceManager(), lookAndFeel,
                                                                [this] { onAudioSettingsClosed(); });
    }

    settingsWindow->setVisible (true);
    settingsWindow->toFront (true);
}

void MainComponent::onAudioSettingsClosed()
{
    const auto summary = engine.getDeviceSummary();
    lastDeviceSummary = summary;

    if (engine.getSampleRate() != lastKnownSampleRate)
    {
        lastKnownSampleRate = engine.getSampleRate();
        peaksDirty = true;
        rawPeaksDirty = true;
        overviewTimeline = -1.0;
    }

    if (engine.isAudioOnline())
        stage->toolbar.setStatus ("Audio: " + summary, theme::colours::mute);
    else
        stage->toolbar.setStatus ("No audio device", theme::colours::coral);

    grabKeyboardFocus();
}

void MainComponent::trackContextMenu (int index)
{
    if (mode != Mode::live || index < 0 || index >= numTracks)
        return;

    juce::PopupMenu menu;
    menu.addItem (1, "Import WAV into this track...");
    menu.addItem (2, "Clear track", engine.getTrackDurationSeconds (index) > 0.0);

    juce::Component::SafePointer<MainComponent> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (stage->strips[(size_t) index].get()),
                        [safe, index] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            if (result == 1)
                                safe->importWavIntoTrack (index);
                            else if (result == 2)
                                safe->clearTrackRequested (index);
                        });
}

void MainComponent::importWavIntoTrack (int track)
{
    if (exporting || engine.getTransportState() == TransportState::recording || engine.isSavingTracks())
    {
        stage->toolbar.setStatus ("Stop the transport before importing", theme::colours::coral);
        return;
    }

    fileChooser = std::make_unique<juce::FileChooser> ("Import WAV into Track " + juce::String (track + 1),
                                                       projectFolder, "*.wav");
    const auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    juce::Component::SafePointer<MainComponent> safe (this);

    fileChooser->launchAsync (chooserFlags, [safe, track] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;

        const auto file = chooser.getResult();

        if (file == juce::File() || ! file.existsAsFile())
            return;

        juce::String error;

        if (! safe->engine.loadTrack (track, file, error))
        {
            safe->stage->toolbar.setStatus (error.isNotEmpty() ? error : "Failed to import the WAV",
                                            theme::colours::coral);
            return;
        }

        safe->updateProjectDurationsFromEngine();
        safe->peaksDirty = true;
        safe->rawPeaksDirty = true;
        safe->overviewTimeline = -1.0;
        safe->lastOverviewMs = 0.0;
        safe->markProjectDirty();
        safe->stage->toolbar.setStatus ("WAV imported into Track " + juce::String (track + 1),
                                        theme::colours::mute);
        safe->grabKeyboardFocus();
    });
}

void MainComponent::clearTrackRequested (int track)
{
    if (exporting || engine.getTransportState() == TransportState::recording || engine.isSavingTracks())
    {
        stage->toolbar.setStatus ("Stop the transport before clearing", theme::colours::coral);
        return;
    }

    if (engine.getTrackDurationSeconds (track) <= 0.0)
        return;

    const auto name = project.tracks[(size_t) track].name;
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle ("Clear track")
                       .withMessage ("Clear the audio of Track " + juce::String (track + 1)
                                     + " (" + name + ")? The file Pista " + juce::String (track + 1)
                                     + ".wav will be moved to the project's Backups folder, "
                                       "where it can be restored manually.")
                       .withButton ("Clear", 1)
                       .withButton ("Cancel", 0)
                       .withAssociatedComponent (this);

    juce::Component::SafePointer<MainComponent> safe (this);

    juce::AlertWindow::showAsync (options, [safe, track] (int result)
    {
        if (safe == nullptr || result != 1)
            return;

        // Move the raw WAV to Backups first; only clear the track in memory if
        // the file was safely stored away.
        const auto wav = safe->engine.wavFileForTrack (track);
        juce::String movedName;

        if (wav.existsAsFile())
        {
            const auto backup = ProjectState::moveToBackups (wav, safe->projectFolder, "limpa");

            if (backup == juce::File())
            {
                safe->stage->toolbar.setStatus ("Could not move the WAV to Backups - track kept",
                                                theme::colours::coral);
                return;
            }

            movedName = backup.getFileName();
        }

        safe->engine.clearTrack (track);
        safe->updateProjectDurationsFromEngine();
        safe->peaksDirty = true;
        safe->rawPeaksDirty = true;
        safe->overviewTimeline = -1.0;
        safe->lastOverviewMs = 0.0;
        safe->markProjectDirty();
        safe->saveProjectNow();
        safe->stage->toolbar.setStatus ("Track " + juce::String (track + 1) + " cleared - WAV saved in Backups/"
                                            + movedName,
                                        theme::colours::mute);
        safe->grabKeyboardFocus();
    });
}

void MainComponent::handleSaveFinishedIfAny()
{
    juce::String message;
    std::vector<int> savedTracks;

    if (! engine.consumeSaveFinished (message, savedTracks))
        return;

    updateProjectDurationsFromEngine();
    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;

    if (message.isNotEmpty())
    {
        stage->toolbar.setStatus (message, theme::colours::coral);
        stage->deck.flashStatus ("Save error", theme::colours::coral);
        return;
    }

    markProjectDirty();
    saveProjectNow();

    if (savedTracks.size() == 1)
        stage->toolbar.setStatus ("Track " + juce::String (savedTracks[0] + 1) + " saved", theme::colours::mute);
    else if (! savedTracks.empty())
        stage->toolbar.setStatus (juce::String ((int) savedTracks.size()) + " tracks saved", theme::colours::mute);
}

void MainComponent::refreshOverview (bool force)
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();

    if (! force && (! peaksDirty || nowMs - lastOverviewMs < 60.0))
        return;

    lastOverviewMs = nowMs;
    const double timeline = engine.getTimelineLengthSeconds();

    if (timeline <= 0.0)
    {
        mixPeaks.clear();

        for (auto& raw : trackRawPeaks)
            raw.clear();

        overviewTimeline = 0.0;
        peaksDirty = false;
        rawPeaksDirty = false;
        stage->waveform.setOverview (mixPeaks, 0.0, false);
        return;
    }

    // Re-scan the audio only when the track content or timeline changed (load,
    // recording finished, import, clear, sample-rate change). Knob/fader moves
    // only recombine the cached peaks below: no locks are taken, so playback
    // never drops a block while controls are being tweaked.
    if (rawPeaksDirty)
    {
        for (int t = 0; t < numTracks; ++t)
            engine.computeTrackPeaks (t, overviewBins, timeline, trackRawPeaks[(size_t) t]);

        rawPeaksDirty = false;
    }

    const auto snapshot = parameters.snapshot();
    bool anySolo = false;

    for (int t = 0; t < numTracks; ++t)
        anySolo = anySolo || snapshot.tracks[(size_t) t].solo;

    mixPeaks.assign ((size_t) overviewBins, 0.0f);

    for (int t = 0; t < numTracks; ++t)
    {
        const auto& s = snapshot.tracks[(size_t) t];

        if (s.mute || (anySolo && ! s.solo))
            continue;

        const auto& raw = trackRawPeaks[(size_t) t];

        if ((int) raw.size() != overviewBins)
            continue;

        const float gain = faderGainForValue (s.fader);

        for (int bin = 0; bin < overviewBins; ++bin)
            mixPeaks[(size_t) bin] += raw[(size_t) bin] * gain;
    }

    for (auto& value : mixPeaks)
        value = juce::jlimit (0.0f, 1.0f, value);

    overviewTimeline = timeline;
    peaksDirty = false;
    stage->waveform.setOverview (mixPeaks, engine.getPlayheadSeconds() / timeline, true);
}

// ---------------------------------------------------------------------------
// Timer (60 Hz)
// ---------------------------------------------------------------------------

void MainComponent::timerCallback()
{
    if (mode != Mode::live)
        return;

    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    double dt = lastFrameMs > 0.0 ? (nowMs - lastFrameMs) / 1000.0 : 1.0 / 60.0;
    lastFrameMs = nowMs;
    dt = juce::jlimit (0.0, 0.1, dt);

    handleSaveFinishedIfAny();

    if (engine.consumeRecordingInterrupted())
    {
        engine.finalizeInterruptedRecording();
        handleRecordingFinished();
        stage->deck.flashStatus ("Recording interrupted", theme::colours::coral);
        stage->toolbar.setStatus ("Audio device disconnected during recording", theme::colours::coral);
    }

    if (engine.consumeRecordingOverflow())
        stage->toolbar.setStatus ("Recording buffer full - final section lost", theme::colours::coral);

    engine.consumeAutoStopped();

    const auto state = engine.getTransportState();

    if (state != previousState)
    {
        if (previousState == TransportState::recording && state != TransportState::recording)
            handleRecordingFinished();

        syncArmButtons (state);

        if (state == TransportState::recording)
        {
            stage->waveform.setRollingMode (true);
            rollingPeak = 0.0f;
            rollingAccumMs = 0.0;
            stage->toolbar.setStatus ("Recording", theme::colours::coral);
        }
        else if (state == TransportState::playing)
        {
            stage->toolbar.setStatus ("Playing", theme::colours::green);
        }
        else if (state == TransportState::paused)
        {
            stage->toolbar.setStatus ("Paused", theme::colours::mute);
        }
        else if (previousState != TransportState::stopped)
        {
            stage->toolbar.setStatus ("Stopped", theme::colours::mute);
        }

        previousState = state;
    }

    if (state == TransportState::recording)
    {
        engine.ensureRecordingHeadroom();

        const float peak = juce::jmax (engine.getMasterPeakLeft(), engine.getMasterPeakRight());
        rollingPeak = juce::jmax (rollingPeak, peak);
        rollingAccumMs += dt * 1000.0;

        if (rollingAccumMs >= 80.0)
        {
            stage->waveform.pushRollingPeak (juce::jlimit (0.03f, 1.0f, rollingPeak * 2.2f));
            rollingPeak = 0.0f;
            rollingAccumMs = 0.0;
        }
    }

    updateScrubDirection();

    if (scrubDirection != 0 && state != TransportState::recording)
    {
        const double timeline = engine.getTimelineLengthSeconds();
        const double position = engine.getPlayheadSeconds();
        const double target = juce::jlimit (0.0, timeline, position + (double) scrubDirection * 10.0 * dt);

        if (std::abs (target - position) > 1.0e-9)
            engine.seekTo (target);
    }

    const double playhead = engine.getPlayheadSeconds();
    stage->deck.setCounterSeconds (playhead);

    // Metronome beat dots: beat k falls at k * (60 / bpm) seconds on the
    // timeline; beat 1 of each 4/4 bar is the accented one.
    {
        const bool metronomeActive = parameters.metronomeEnabled.load (std::memory_order_relaxed)
                                     && (state == TransportState::playing || state == TransportState::recording);
        int beatIndex = 0;
        float beatBrightness = 0.0f;

        if (metronomeActive)
        {
            const float bpm = juce::jlimit (30.0f, 300.0f, parameters.metronomeBpm.load (std::memory_order_relaxed));
            const double beats = playhead / (60.0 / (double) bpm);

            if (beats >= 0.0)
            {
                const auto whole = (long long) std::floor (beats);
                beatIndex = (int) (whole % 4);

                if (beatIndex < 0)
                    beatIndex += 4;

                const double phase = beats - (double) whole;
                beatBrightness = (float) juce::jlimit (0.0, 1.0, 1.0 - phase / 0.35);
            }
        }

        stage->toolbar.setBeatIndicator (metronomeActive, beatIndex, beatBrightness);
    }

    if (state != TransportState::recording)
    {
        const double timeline = engine.getTimelineLengthSeconds();

        if (std::abs (timeline - overviewTimeline) > 1.0e-6)
        {
            peaksDirty = true;
            rawPeaksDirty = true;
        }

        if (peaksDirty && nowMs - lastOverviewMs >= 60.0)
            refreshOverview (false);

        if (timeline > 0.0 && (int) mixPeaks.size() == overviewBins)
            stage->waveform.setOverview (mixPeaks, playhead / timeline, true);
        else
            stage->waveform.setOverview ({}, 0.0, false);
    }

    // ---- Meters -------------------------------------------------------------
    for (int t = 0; t < numTracks; ++t)
        stage->strips[(size_t) t]->setMeters (engine.getTrackPeak (t),
                                              engine.getTrackReductionDb (t),
                                              (float) dt);

    const float masterL = engine.getMasterPeakLeft();
    const float masterR = engine.getMasterPeakRight();
    stage->master.setMeters (masterL, masterR, engine.getMasterReductionDb(), (float) dt);
    stage->deck.setVuPeaks (masterL, masterR);
    stage->deck.advance (dt, state, state == TransportState::recording ? 0.0 : (double) scrubDirection);

    // ---- Export progress ------------------------------------------------------
    if (exporting && exporter != nullptr)
        stage->toolbar.setExportState (true, exporter->getProgress());

    // ---- Device summary (periodic) ----------------------------------------------
    if (nowMs - lastDeviceCheckMs > 500.0)
    {
        lastDeviceCheckMs = nowMs;
        const auto summary = engine.getDeviceSummary();

        if (summary != lastDeviceSummary)
        {
            lastDeviceSummary = summary;

            if (engine.getSampleRate() != lastKnownSampleRate)
            {
                lastKnownSampleRate = engine.getSampleRate();
                peaksDirty = true;
                rawPeaksDirty = true;
                overviewTimeline = -1.0;
            }
        }
    }

    // ---- Autosave (debounced) ------------------------------------------------------
    if (projectDirty && nowMs - lastChangeMs > 800.0)
        saveProjectNow();
}

} // namespace seis
