#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_devices/juce_audio_devices.h>

#include "AmpPostFx.h"
#include "AmpSim.h"
#include "Clip.h"
#include "Metronome.h"
#include "MixProcessor.h"
#include "Parameters.h"
#include "SampledInstrument.h"
#include "StreamingRecorder.h"
#include "TrackAudio.h"
#include "Transport.h"
#include "VirtualPiano.h"

namespace tr256
{

/**
    Owns the audio device and the real-time 12-track signal path.

    Tracks are layered: layer 0 is the base audio ("Pista N.wav"); every take
    on a track that already has audio/clips (normal overdub or punch) is
    captured non-destructively into its own new layer (its own WAV file) and
    gets a clip. Only a truly empty track records into base layer 0. At any
    moment the highest layer whose clip covers the time is the one
    heard/exported; clearing, trimming or deleting a top clip reveals the lower
    layer underneath.

    Signal flow in the audio callback:
      USB MIDI      -> MidiMessageCollector -> VirtualPiano (synth PIANO) and
                       SampledInstrument (S.PIANO / S.BASS / drum kits KICK,
                       SNARE, HI-HAT, TOMS, CYMBAL) -> buffers
      armed tracks  -> live input (input 1, input 2, 1+2, synth PIANO,
                       sampled S.PIANO / S.BASS or one of the GM drum
                       instruments) -> raw capture into
                       the target layer RAM buffer (new top layer for every
                       take on non-empty tracks; base layer 0 only when empty) -> strip
      other tracks  -> effective (top layer per clip) audio at the playhead
      all strips    -> master bus (+ reverb return) -> MixProcessor -> output

    Recorded audio is kept in chunked RAM buffers while the transport runs and
    written to 24-bit stereo WAV files on a background thread when recording
    stops. The GUI never touches the device: it writes the lock-free
    Parameters, requests transport changes and polls telemetry.
*/
class AudioEngine final : private juce::AudioIODeviceCallback,
                          private juce::ChangeListener,
                          private juce::MidiInputCallback
{
public:
    explicit AudioEngine (Parameters& parametersToUse);
    ~AudioEngine() override;

    /** Opens the audio device (saved setup, ASIO preferred). Empty = success. */
    juce::String open();
    void close();

    bool isAudioOnline() const noexcept { return online.load (std::memory_order_relaxed); }
    juce::AudioDeviceManager& getDeviceManager() noexcept { return deviceManager; }
    void saveDeviceState() const;
    juce::String getDeviceSummary() const;

    double getSampleRate() const noexcept { return sampleRate.load (std::memory_order_relaxed); }
    int getBlockSize() const noexcept { return blockSize.load (std::memory_order_relaxed); }
    int getInputChannelCount() const noexcept { return inputChannels.load (std::memory_order_relaxed); }

    // ---- Transport (message thread) ----------------------------------------
    TransportState getTransportState() const noexcept
    {
        return transportState.load (std::memory_order_acquire);
    }

    double getPlayheadSeconds() const noexcept
    {
        return playheadSeconds.load (std::memory_order_relaxed);
    }

    void seekTo (double seconds);

    /** While held (REW/FFW scrub during PLAY), fades the playback output and
        the metronome smoothly to silence and back in on release, so hard
        playhead jumps never produce clicks or chopped audio. */
    void setScrubMuted (bool muted) noexcept
    {
        scrubMuteRequested.store (muted, std::memory_order_relaxed);
    }

    /** Audible playback/export range (IN..OUT). end <= 0 means the timeline
        end; start is clamped to the timeline and end to [start, timeline].
        The raw track buffers are never modified. */
    void setPlaybackRange (double startSeconds, double endSeconds) noexcept;
    double getEffectiveRangeStart (double timelineSeconds) const noexcept;
    double getEffectiveRangeEnd (double timelineSeconds) const noexcept;

    /** Returns an error/status message, or an empty string on success. */
    juce::String play();
    juce::String pause();
    juce::String stop();               // finalizes a recording and rewinds to 0
    juce::String toggleRecording();    // arm + REC starts, REC again stops into PLAY
    /** Ends the current recording and keeps the transport in PLAY from the
        current playhead (REC punch-out): finalizes/saves the captured take
        without rewinding or stopping playback. */
    juce::String finishRecordingKeepPlaying();
    /** Punches in with the armed tracks: rolls the transport from the current
        playhead, playing existing tracks, and starts capturing the raw input
        only when reaching punchPointSeconds (sample-accurate). If already
        at/after the punch point, capture starts immediately. Punch takes are
        non-destructive and layered: each armed track gets a new top layer
        captured into its own buffer; existing lower layers stay intact. The
        top layer is what plays/exports in the captured interval, and if its
        clip is trimmed or deleted the lower layer is heard again. Normal REC
        (without punch) is also non-destructive on tracks that already have
        audio/clips: it creates a new top layer instead of overwriting the
        base; only a truly empty track records into base layer 0. When
        punchOutSeconds > 0, capture stops sample-accurately there, the
        transport switches back to PLAY and the armed tracks are finalized. */
    juce::String beginPunchRecording (double punchPointSeconds, double punchOutSeconds = -1.0);
    bool isPunchPreRollActive() const noexcept
    {
        return punchPreRollActive.load (std::memory_order_relaxed);
    }
    bool isPunchCaptureStarted() const noexcept
    {
        return punchCaptureStarted.load (std::memory_order_relaxed);
    }
    /** True once after the audio callback reached a punch-out point. */
    bool consumePunchOutReached() noexcept
    {
        return punchOutReached.exchange (false, std::memory_order_acq_rel);
    }
    /** Called on the message thread after consumePunchOutReached() to save the
        armed tracks while playback continues from the punch-out point. */
    void finalizePunchOutRecording();
    juce::String finishRecording();    // stops a recording, keeps playhead? (rewinds like stop)

    /** True once when playback reached the end of the timeline by itself. */
    bool consumeAutoStopped() noexcept { return autoStopped.exchange (false, std::memory_order_acq_rel); }

    /** True when the device stopped while recording; the UI should call
        finalizeInterruptedRecording() from the message thread. */
    bool consumeRecordingInterrupted() noexcept
    {
        return recordingInterrupted.exchange (false, std::memory_order_acq_rel);
    }

    void finalizeInterruptedRecording();
    bool consumeRecordingOverflow() noexcept
    {
        return recordingOverflow.exchange (false, std::memory_order_acq_rel);
    }

    /** Empty projects (no audio/clips yet, including projects just created
        from a template) still expose this timeline length so the user can
        start playback to test the metronome and see the grid. */
    static constexpr double emptyProjectTimelineSeconds = 8.0;
    double getTimelineLengthSeconds() const noexcept;
    bool isRecording() const noexcept { return getTransportState() == TransportState::recording; }
    bool isPlaying() const noexcept { return getTransportState() == TransportState::playing; }
    double getRecordingStartSeconds() const noexcept { return recordingStartSeconds; }

    // ---- Overdub clips ------------------------------------------------------
    /** Actual captured interval of the last/current recording take (for
        creating a clip on each armed track). */
    double getRecordingCaptureStartSeconds() const noexcept
    {
        return recordingCaptureStartSeconds.load (std::memory_order_relaxed);
    }
    double getRecordingCaptureEndSeconds() const noexcept
    {
        return recordingCaptureEndSeconds.load (std::memory_order_relaxed);
    }
    bool wasRecordingCaptureStarted() const noexcept
    {
        return recordingCaptureStarted.load (std::memory_order_relaxed);
    }
    bool wasTrackArmedInLastRecording (int track) const noexcept;
    /** Layer index targeted by the last/current take for a track: 0 = base
        buffer (first take on a truly empty track), >0 = new top layer created
        for a non-destructive overdub or punch take. */
    int getRecordingLayerIndex (int track) const noexcept
    {
        return track >= 0 && track < numTracks
                   ? recordingTargetLayer[(size_t) track].load (std::memory_order_relaxed)
                   : 0;
    }
    /** Updates the non-destructive clip regions of a track. Clips reference
        layers; within a layer they are non-overlapping, across layers the
        highest layer covering a sample wins. The raw buffers keep hidden
        audio so clips can be expanded back later. */
    void setTrackClips (int track, const std::vector<TrackClip>& clips);
    /** Zeroes a track region (utility on the message thread). */
    void silenceTrackRange (int track, double startSeconds, double endSeconds) noexcept;
    /** Saves an edited track asynchronously (previous WAV goes to Backups). */
    void saveEditedTrack (int track);
    /** Writes a track's base layer (already loaded in memory) to its project
        WAV, backing up any existing file. Used by WAV import before saving .rec. */
    bool saveTrackToProjectFile (int track, juce::String& error) const;
    /** Saves several edited base tracks asynchronously in one save job. An
        empty base buffer backs up and removes its WAV (used by undo). */
    void saveEditedTracks (const std::vector<int>& trackList);

    /** One file-level audio change queued by undo/redo for a track layer.
        layer 0 is the base track; layer > 0 is an additional (punch/overdub)
        layer. For remove, the layer's WAV is copied to Backups and removed
        from the project. */
    struct EditedLayerSave
    {
        int track { -1 };
        int layer { 0 };
        juce::String fileName;
        bool remove { false };
    };

    /** Persists base/additional-layer snapshots asynchronously after undo/redo. */
    void saveEditedLayers (const std::vector<EditedLayerSave>& layers);

    /** History support: deep-copy audio for layer 0 (base) or an extra layer. */
    std::unique_ptr<TrackAudio> cloneTrackAudio (int track, int layer) const;
    /** History support: replace layer 0 (base) or additional layer (>0) audio.
        For layer > 0, audio == nullptr removes that layer; otherwise the
        layer is restored with the supplied offset/file name. */
    void replaceTrackAudio (int track, int layer, std::unique_ptr<TrackAudio> audio,
                            juce::int64 offsetSamples = 0,
                            const juce::String& fileName = {});
    /** History support: true when the current layer already has exactly this
        content/offset/file name (avoids rewriting untouched WAVs on undo). */
    bool trackLayerMatches (int track, int layer, const TrackAudio& audio,
                            juce::int64 offsetSamples = 0,
                            const juce::String& fileName = {}) const;

    /** Message shown after a failed finalize of a streamed recording take. */
    juce::String consumeRecordingFinalizeError() noexcept
    {
        auto message = recordingFinalizeError;
        recordingFinalizeError.clear();
        return message;
    }

    // ---- Project folder and tracks -----------------------------------------
    void setProjectFolder (const juce::File& folder) { projectFolder = folder; }
    juce::File getProjectFolder() const { return projectFolder; }
    /** Base WAV file name of the channel currently occupying a slot. */
    void setTrackBaseFileName (int track, const juce::String& fileName);
    juce::String getTrackBaseFileName (int track) const;
    /** Swaps every per-channel element (raw audio, extra layers, clips and
        base file identity) between two mixer positions; files on disk are
        not renamed because the base file name travels with the channel. */
    void swapTrackSlots (int a, int b);
    /** Reorders the engine slots so their base file identities match the
        desired list (used by undo/redo of channel moves). Returns false and
        leaves the engine untouched when the lists are not a permutation. */
    bool reorderTracksByBaseFiles (const std::array<juce::String, numTracks>& desiredBaseFiles);

    juce::File wavFileForTrack (int track) const;
    juce::File wavFileForLayer (int track, int layer) const;
    /** Metadata for the extra (punch/overdub) layers of a track (indices >= 1). */
    std::vector<TrackLayerInfo> getTrackLayers (int track) const;

    TrackAudio& getTrack (int track) noexcept { return tracks[(size_t) track]; }
    const TrackAudio& getTrack (int track) const noexcept { return tracks[(size_t) track]; }
    double getTrackDurationSeconds (int track) const noexcept;
    double getTrackLayerDurationSeconds (int track, int layer) const noexcept;
    void clearTrack (int track);
    bool loadTrack (int track, const juce::File& wavFile, juce::String& error);
    /** Loads an extra-layer WAV (resampled to the device rate) or creates an
        empty placeholder layer at offsetSeconds when the file does not exist
        yet (e.g. a silent take with no WAV written). */
    bool loadTrackLayer (int track, int layerIndex, const juce::File& wavFile,
                         double offsetSeconds, juce::String& error);
    void readTrackBlock (int track, juce::int64 startSample, float* dstL, float* dstR, int numSamples);
    /** Reads the same sample range of all tracks under a single lock (export). */
    void readTracksBlock (juce::int64 startSample, float* const* dstL, float* const* dstR, int numSamples);
    /** Peak magnitude bins (0..1, pre-fader) of one track across the timeline.
        Lock-free and allocation-free: meant for the message thread when the
        track is not being recorded, so refreshing the waveform overview can
        never make the audio callback drop a block. */
    void computeTrackPeaks (int track, int numBins, double timelineSeconds,
                            std::vector<float>& outPeaks) const;

    // ---- Background WAV save -------------------------------------------------
    bool isSavingTracks() const noexcept { return savingActive.load (std::memory_order_acquire); }
    bool consumeSaveFinished (juce::String& message, std::vector<int>& savedTracks);
    /** Waits for async edited-track saves (milliseconds < 0 waits forever).
        Pass -1 on shutdown so a long save is never abandoned halfway. */
    bool waitForSaveToFinish (int milliseconds = -1);

    // ---- Telemetry (lock-free, read by the UI timer) -------------------------
    float getTrackPeak (int track) const noexcept { return mixProcessor.getTrackPeak (track); }
    float getTrackReductionDb (int track) const noexcept { return mixProcessor.getTrackReductionDb (track); }
    float getMasterReductionDb() const noexcept { return mixProcessor.getMasterReductionDb(); }
    float getLimiterReductionDb() const noexcept { return mixProcessor.getLimiterReductionDb(); }
    float getMasterPeakLeft() const noexcept { return masterPeakLeft.load (std::memory_order_relaxed); }
    float getMasterPeakRight() const noexcept { return masterPeakRight.load (std::memory_order_relaxed); }
    float getInputPeak() const noexcept { return inputPeak.load (std::memory_order_relaxed); }

    /** Copies the latest raw hardware input samples for the amp-panel tuner
        (inputIndex 0 = IN1, 1 = IN2). Message thread only; returns the number
        of samples copied and the capture sequence for staleness checks. */
    int copyLatestTunerInput (int inputIndex, float* destination, int maxSamples,
                              juce::int64& sequence) const noexcept;

    /** Gates live-input monitoring only (playback, recording and export are
        not affected). */
    std::atomic<bool> outputMonitoringEnabled { true };

    /** Short mechanical click mixed after the limiter (not recorded/exported). */
    void playTransportSound (bool press) noexcept;

    /** Enables the looping REW/FFW roll sound while a scrub button/key is held. */
    void setRollSoundActive (bool active) noexcept
    {
        rollSoundActive.store (active, std::memory_order_relaxed);
    }

    // ---- MIDI input (USB controller -> built-in virtual piano) ---------------
    /** MIDI input ports currently visible to Windows (enumerated on demand). */
    static juce::Array<juce::MidiDeviceInfo> getAvailableMidiInputs();
    /** Identifier of the currently open MIDI input, or empty when off/none. */
    juce::String getCurrentMidiInputIdentifier() const { return midiInputIdentifier; }
    /** Human-readable MIDI status for the settings window. */
    juce::String getMidiInputStatus() const { return midiStatusText; }
    /** Selects a MIDI input by identifier (empty = Off). The choice is saved in
        the audio device state file. Returns true when opened/off. */
    bool setMidiInputDevice (const juce::String& identifier);
    /** Re-enumerates MIDI devices and reopens the selected input if needed. */
    void refreshMidiInput();
    /** Number of MIDI messages received so far (for the activity indicator). */
    juce::uint32 getMidiMessageCount() const noexcept
    {
        return midiMessagesReceived.load (std::memory_order_relaxed);
    }

private:
    // ---- AudioIODeviceCallback ----------------------------------------------
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                           int numInputChannels,
                                           float* const* outputChannelData,
                                           int numOutputChannels,
                                           int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;
    void changeListenerCallback (juce::ChangeBroadcaster* source) override;
    void handleIncomingMidiMessage (juce::MidiInput* source,
                                    const juce::MidiMessage& message) override;

    struct ExtraLayer
    {
        int index { 0 };
        std::unique_ptr<TrackAudio> audio;
        juce::int64 offsetSamples { 0 };
        juce::String fileName;

        ExtraLayer() = default;
        ExtraLayer (ExtraLayer&&) noexcept = default;
        ExtraLayer& operator= (ExtraLayer&&) noexcept = default;
        ExtraLayer (const ExtraLayer&) = delete;
        ExtraLayer& operator= (const ExtraLayer&) = delete;
    };

    struct SaveTarget
    {
        int track { 0 };
        int layer { 0 };
        juce::File destination;
        bool remove { false };        // back up and remove the file
        bool removeIfEmpty { false }; // remove when the layer has no audio
    };

    struct RecordingPlan
    {
        std::vector<StreamingRecorder::Target> targets;
        std::array<int, numTracks> targetLayers {};
        std::array<juce::int64, numTracks> layerOffsets {};
        std::array<juce::String, numTracks> layerFileNames;
    };

    void prepare (double newSampleRate, int newBlockSize);
    void loadMidiChoiceFromStateFile();
    void openSavedMidiInput();
    bool openMidiDevice (const juce::MidiDeviceInfo& info);
    void closeMidiInput();

    /** Builds the per-armed-track targets (destination file, layer, leading
        silence) without touching shared state. */
    bool buildRecordingPlan (double captureStartSeconds,
                             bool forceNewLayers, RecordingPlan& plan,
                             std::unique_ptr<StreamingRecorder>& newRecorder,
                             juce::String& error);

    void startRecordingLocked (double fromSeconds, RecordingPlan& plan,
                               std::unique_ptr<StreamingRecorder> newRecorder);
    /** Drops any layers created by the current (empty/aborted) take. */
    void discardNewRecordingLayers();
    /** Publishes the streamed WAV files, installs mapped audio and cleans up. */
    void finalizeStreamingTake (bool capturedAnything);

    TrackAudio* getLayerAudioPtr (int track, int layer) noexcept;
    const TrackAudio* getLayerAudioPtr (int track, int layer) const noexcept;
    juce::int64 getLayerOffsetSamples (int track, int layer) const noexcept;
    int getMaxLayerIndex (int track) const noexcept;
    int getNextLayerIndex (int track) const noexcept;
    void resolveTrackBlock (int track, juce::int64 startSample, float* dstL, float* dstR,
                            int numSamples, double sr) noexcept;

    double takePendingSeek() noexcept;

    juce::File getDeviceStateFile() const;

    struct TransportSound
    {
        juce::AudioBuffer<float> samples;
        double sampleRate { 44100.0 };
        std::atomic<juce::uint32> trigger { 0 };
        juce::uint32 seenTrigger { 0 };
        double position { 0.0 };
        bool playing { false };
    };

    struct LoopingSound
    {
        juce::AudioBuffer<float> samples;
        double sampleRate { 44100.0 };
        double position { 0.0 };
        float gain { 0.0f };
        bool wasActive { false };
    };

    void loadTransportSounds();
    void mixTransportSounds (float* left, float* right, int numSamples, double deviceSampleRate) noexcept;

    class SaveThread;
    juce::String baseFileNameForSlot (int track) const;
    void swapTrackSlotsLocked (int a, int b);
    void beginSaveTracks (const std::vector<int>& list);
    void beginSaveTargets (const std::vector<SaveTarget>& targets);
    bool saveTrackLayerToFile (int track, int layer, const juce::File& destination,
                               juce::String& error) const;
    bool removeTrackLayerFile (const juce::File& destination, juce::String& error) const;
    void joinFinishedSaveThread();

    Parameters& parameters;
    juce::AudioDeviceManager deviceManager;
    MixProcessor mixProcessor;
    std::array<TrackAudio, numTracks> tracks;
    std::array<std::vector<ExtraLayer>, numTracks> extraLayers;
    std::array<std::vector<TrackClip>, numTracks> trackClips;
    // Channel identity for base WAV files ("Pista N.wav"); travels with the
    // channel when positions are swapped, while files stay on disk.
    std::array<juce::String, numTracks> baseFileNames;

    // Protects structural changes of the track buffers against the callback.
    // The callback uses a try-lock and simply outputs silence when the message
    // thread holds it (only during load/clear/resample/headroom growth).
    mutable juce::SpinLock structuralLock;

    juce::AudioBuffer<float> sourceBuffer;     // numTracks*2 x maxBlock (work)
    juce::AudioBuffer<float> outBuffer;        // 2 x maxBlock (work)
    juce::AudioBuffer<float> metronomeBuffer;  // 2 x maxBlock (work)
    juce::AudioBuffer<float> synthBuffer;      // 2 x maxBlock (synth piano, source 3)
    juce::AudioBuffer<float> sampledPianoBuffer; // 2 x maxBlock (sampled piano, source 4)
    juce::AudioBuffer<float> sampledBassBuffer;  // 2 x maxBlock (sampled bass, source 5)
    juce::AudioBuffer<float> kickBuffer;       // 2 x maxBlock (GM drums: kick, source 6)
    juce::AudioBuffer<float> snareBuffer;      // 2 x maxBlock (GM drums: snare, source 7)
    juce::AudioBuffer<float> hiHatBuffer;      // 2 x maxBlock (GM drums: hi-hat, source 8)
    juce::AudioBuffer<float> tomsBuffer;       // 2 x maxBlock (GM drums: toms, source 9)
    juce::AudioBuffer<float> cymbalBuffer;     // 2 x maxBlock (GM drums: cymbals, source 10)
    juce::AudioBuffer<float> layerScratch;     // 2 x maxBlock (layer resolution read)
    juce::AudioBuffer<float> ampMonoBuffer;    // 1 x maxBlock (amp insert mono sum)

    TransportSound pressSound;
    TransportSound releaseSound;
    LoopingSound rollSound;
    std::atomic<bool> rollSoundActive { false };
    Metronome metronome;

    // USB MIDI -> built-in virtual instruments (PIANO / S.PIANO / S.BASS).
    juce::MidiMessageCollector midiCollector;
    std::unique_ptr<juce::MidiInput> midiInput;
    juce::MidiBuffer midiMessageBuffer;
    VirtualPiano virtualPiano;
    SampledInstrument sampledPiano;
    SampledInstrument sampledBass;
    SampledInstrument drumKick;
    SampledInstrument drumSnare;
    SampledInstrument drumHiHat;
    SampledInstrument drumToms;
    SampledInstrument drumCymbal;
    // Per-track amp insert state (TrackSettings::ampInsert; model in ampModel).
    std::array<AmpSim, numTracks> ampSims;
    std::array<AmpPostFx, numTracks> ampPostFx; // chorus + delay after the amp (insert)
    bool sampledInstrumentsLoaded { false };
    juce::String midiInputIdentifier;
    juce::String midiInputName;
    juce::String midiStatusText;
    // Saved choice (audio-device.xml): Off only when the user explicitly chose
    // Off; otherwise the saved identifier/name is reopened when present, or the
    // first available input is opened on a fresh setup.
    bool midiSelectOff { false };
    juce::String midiSavedIdentifier;
    juce::String midiSavedName;
    std::atomic<juce::uint32> midiMessagesReceived { 0 };

    std::atomic<TransportState> transportState { TransportState::stopped };
    std::atomic<double> playheadSeconds { 0.0 };
    std::atomic<double> seekTarget { 0.0 };
    std::atomic<bool> seekPending { false };
    std::atomic<bool> fadeRequested { false };
    std::atomic<bool> scrubMuteRequested { false };
    float scrubFadeGain { 1.0f };
    int fadeRemaining { 0 };
    int fadeTotal { 1 };
    std::atomic<bool> autoStopped { false };
    std::atomic<bool> recordingInterrupted { false };
    std::atomic<bool> recordingOverflow { false };

    std::atomic<bool> online { false };
    std::atomic<double> sampleRate { 48000.0 };
    std::atomic<int> blockSize { 0 };
    std::atomic<int> inputChannels { 0 };

    std::array<std::atomic<bool>, numTracks> recordingArmed {};
    std::array<std::atomic<int>, numTracks> recordingTargetLayer {};
    double recordingStartSeconds { 0.0 };

    // IN/OUT playback range (message thread writes, callback reads).
    std::atomic<double> playbackRangeStart { 0.0 };
    std::atomic<double> playbackRangeEnd { 0.0 };

    // Punch-in/out state shared with the audio callback. Every armed track
    // records either into base layer 0 (only when empty) or into a new top
    // layer (overdub/punch), tracked per track by recordingTargetLayer.
    std::atomic<bool> punchPreRollActive { false };
    std::atomic<bool> punchCaptureStarted { false };
    std::atomic<bool> punchOutReached { false };
    std::atomic<juce::int64> punchPointSample { 0 };
    std::atomic<juce::int64> punchOutPointSample { -1 };
    std::atomic<double> recordingCaptureStartSeconds { 0.0 };
    std::atomic<double> recordingCaptureEndSeconds { 0.0 };
    std::atomic<bool> recordingCaptureStarted { false };

    std::atomic<float> masterPeakLeft { 0.0f };
    std::atomic<float> masterPeakRight { 0.0f };
    std::atomic<float> inputPeak { 0.0f };

    // Raw input tap for the amp-panel tuner (SPSC ring guarded by a spin lock:
    // the audio callback uses try-lock and skips a block if the UI is copying).
    static constexpr int tunerRingSize = 65536;
    std::array<std::array<float, (size_t) tunerRingSize>, 2> tunerInput {};
    mutable juce::SpinLock tunerLock;
    int tunerWriteIndex { 0 };
    juce::int64 tunerSamplesWritten { 0 };
    juce::SmoothedValue<float> monitorOutGain;

    bool suppressDeviceSave { false };
    juce::File projectFolder;

    std::unique_ptr<StreamingRecorder> recorder;
    juce::String recordingFinalizeError;

    std::unique_ptr<SaveThread> saveThread;
    std::atomic<bool> savingActive { false };
    std::atomic<bool> saveDone { false };
    std::atomic<bool> saveOk { true };
    juce::String saveErrorMessage;
    std::vector<int> saveTrackList;
    juce::File saveFolder;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};

} // namespace tr256
