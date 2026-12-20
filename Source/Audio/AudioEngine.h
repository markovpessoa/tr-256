#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_devices/juce_audio_devices.h>

#include "Clip.h"
#include "Metronome.h"
#include "MixProcessor.h"
#include "Parameters.h"
#include "TrackAudio.h"
#include "Transport.h"
#include "VirtualPiano.h"

namespace seis
{

/**
    Owns the audio device and the real-time 6-track signal path.

    Signal flow in the audio callback:
      USB MIDI      -> MidiMessageCollector -> VirtualPiano -> synthBuffer
      armed tracks  -> live input (input 1, input 2, 1+2 or the built-in
                       PIANO synth) -> raw capture into the track RAM buffer
                       (non-destructive) -> channel strip
      other tracks  -> RAM buffer at the playhead -> channel strip
      all strips    -> master bus (+ reverb return) -> MixProcessor -> output

    Recorded audio is kept in chunked RAM buffers while the transport runs and
    written to 24-bit stereo WAV files ("Pista N.wav") on a background thread
    when recording stops. The GUI never touches the device: it writes the
    lock-free Parameters, requests transport changes and polls telemetry.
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
    juce::String toggleRecording();    // arm + REC starts, REC again stops
    /** Punches in with the armed tracks: rolls the transport from the current
        playhead, playing existing tracks, and starts capturing the raw input
        only when reaching punchPointSeconds (sample-accurate). If already
        at/after the punch point, capture starts immediately. Punch takes are
        layered (non-destructive): the existing clip-gated audio underneath is
        kept and the live input is summed on top, so old + new play/export
        together. When punchOutSeconds > 0, capture stops sample-accurately
        there, the transport switches back to PLAY and the armed tracks are
        finalized. */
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
    /** Updates the non-destructive clip regions of a track: playback, export
        and peak scans only use audio inside the clips; the raw buffer keeps
        the hidden audio so clips can be expanded back later. */
    void setTrackClips (int track, const std::vector<TrackClip>& clips);
    /** Zeroes a track region (utility on the message thread). */
    void silenceTrackRange (int track, double startSeconds, double endSeconds) noexcept;
    /** Saves an edited track asynchronously (previous WAV goes to Backups). */
    void saveEditedTrack (int track);

    /** Called from the UI timer while recording to grow the RAM buffers ahead
        of the playhead on the message thread (never allocates in the callback). */
    void ensureRecordingHeadroom();

    // ---- Project folder and tracks -----------------------------------------
    void setProjectFolder (const juce::File& folder) { projectFolder = folder; }
    juce::File getProjectFolder() const { return projectFolder; }
    juce::File wavFileForTrack (int track) const;

    TrackAudio& getTrack (int track) noexcept { return tracks[(size_t) track]; }
    const TrackAudio& getTrack (int track) const noexcept { return tracks[(size_t) track]; }
    double getTrackDurationSeconds (int track) const noexcept;
    void clearTrack (int track);
    bool loadTrack (int track, const juce::File& wavFile, juce::String& error);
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
    bool waitForSaveToFinish (int milliseconds);

    // ---- Telemetry (lock-free, read by the UI timer) -------------------------
    float getTrackPeak (int track) const noexcept { return mixProcessor.getTrackPeak (track); }
    float getTrackReductionDb (int track) const noexcept { return mixProcessor.getTrackReductionDb (track); }
    float getMasterReductionDb() const noexcept { return mixProcessor.getMasterReductionDb(); }
    float getLimiterReductionDb() const noexcept { return mixProcessor.getLimiterReductionDb(); }
    float getMasterPeakLeft() const noexcept { return masterPeakLeft.load (std::memory_order_relaxed); }
    float getMasterPeakRight() const noexcept { return masterPeakRight.load (std::memory_order_relaxed); }
    float getInputPeak() const noexcept { return inputPeak.load (std::memory_order_relaxed); }

    /** Gates live-input monitoring only (playback, recording and export are
        not affected). */
    std::atomic<bool> outputMonitoringEnabled { true };

    /** Short mechanical click mixed after the limiter (not recorded/exported). */
    void playTransportSound (bool press) noexcept;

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

    void prepare (double newSampleRate, int newBlockSize);
    void loadMidiChoiceFromStateFile();
    void openSavedMidiInput();
    bool openMidiDevice (const juce::MidiDeviceInfo& info);
    void closeMidiInput();
    void startRecordingLocked (double fromSeconds,
                               std::array<std::vector<std::unique_ptr<float[]>>, numTracks>& preallocated);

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

    void loadTransportSounds();
    void mixTransportSounds (float* left, float* right, int numSamples, double deviceSampleRate) noexcept;
    void applyTrackClipGate (int track, juce::int64 startSample, float* dstL, float* dstR,
                             int numSamples, int skipStart, int skipEnd, double sr) const noexcept;

    class SaveThread;
    void beginSaveTracks (const std::vector<int>& list);
    void beginSaveOfArmedTracks();
    bool saveTrackToFile (int track, const juce::File& destination, juce::String& error) const;
    void joinFinishedSaveThread();

    Parameters& parameters;
    juce::AudioDeviceManager deviceManager;
    MixProcessor mixProcessor;
    std::array<TrackAudio, numTracks> tracks;
    std::array<std::vector<TrackClip>, numTracks> trackClips;

    // Protects structural changes of the track buffers against the callback.
    // The callback uses a try-lock and simply outputs silence when the message
    // thread holds it (only during load/clear/resample/headroom growth).
    mutable juce::SpinLock structuralLock;

    juce::AudioBuffer<float> sourceBuffer;     // numTracks*2 x maxBlock (work)
    juce::AudioBuffer<float> outBuffer;        // 2 x maxBlock (work)
    juce::AudioBuffer<float> metronomeBuffer;  // 2 x maxBlock (work)
    juce::AudioBuffer<float> synthBuffer;      // 2 x maxBlock (virtual piano)
    juce::AudioBuffer<float> inputScratch;     // 2 x maxBlock (layered punch input)

    TransportSound pressSound;
    TransportSound releaseSound;
    Metronome metronome;

    // USB MIDI -> built-in virtual piano (PIANO input source).
    juce::MidiMessageCollector midiCollector;
    std::unique_ptr<juce::MidiInput> midiInput;
    juce::MidiBuffer midiMessageBuffer;
    VirtualPiano virtualPiano;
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
    double recordingStartSeconds { 0.0 };

    // IN/OUT playback range (message thread writes, callback reads).
    std::atomic<double> playbackRangeStart { 0.0 };
    std::atomic<double> playbackRangeEnd { 0.0 };

    // Punch-in/out state shared with the audio callback.
    // recordingLayered: set for beginPunchRecording() takes; the captured
    // input is summed over the existing (clip-gated) track audio underneath
    // instead of overwriting it, so old + new play/export together.
    std::atomic<bool> recordingLayered { false };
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

    bool suppressDeviceSave { false };
    juce::File projectFolder;

    std::unique_ptr<SaveThread> saveThread;
    std::atomic<bool> savingActive { false };
    std::atomic<bool> saveDone { false };
    std::atomic<bool> saveOk { true };
    juce::String saveErrorMessage;
    std::vector<int> saveTrackList;
    juce::File saveFolder;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};

} // namespace seis
