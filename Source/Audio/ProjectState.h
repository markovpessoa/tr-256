#pragma once

#include <array>
#include <vector>

#include <juce_core/juce_core.h>

#include "Clip.h"
#include "MixSettings.h"

namespace tr256
{

/** Per-track data stored in the project file. */
struct TrackState
{
    juce::String name;
    /** Base WAV file name inside the project folder ("Pista N.wav" by default).
        It is a channel identity: swapping channel positions carries this name
        (and the layer file names) with the channel, so audio files never need
        to be renamed on disk. */
    juce::String audioFile;
    double durationSeconds { 0.0 };
    TrackSettings settings;
    std::vector<TrackClip> clips;
    /** Extra punch audio layers (layer index >= 1). Layer 0 is the base track
        WAV "Pista N.wav". */
    std::vector<TrackLayerInfo> layers;
    /** True when the .rec already contained a "clips" array (even if empty);
        legacy projects without it get a full-length base clip on load. */
    bool hasClipsData { false };
};

/**
    Non-destructive project state stored as "<pasta>.rec" (JSON) inside the
    project folder, next to the raw track WAVs ("Pista 1.wav".."Pista 12.wav").
*/
struct ProjectState
{
    // Schema 3 added clips/layers; schema 4 added the optional per-channel amp
    // parameters; schema 5 makes source 11 = AMP (insert: raw capture, amp on
    // monitor/playback/export) with the model in ampModel and optional
    // post-amp chorus/delay settings (ampChorus/ampDelay are the mixes;
    // On/Rate/Depth/Time/Feedback/Tone default to the original fixed values).
    // Schema 6 added channels 7..12 (12-channel machine, shown in two banks of
    // six strips). Schema 7 adds per-channel delay metronome sync
    // (ampDelaySync / ampDelayDivision, both optional with defaults off/1/8).
    // Schema 8 removes AMP from the source dropdown: ampInsert enables the
    // amp chain on any source (legacy inputSource 11..14 migrates to
    // ampInsert=true and inputSource=ampInput). Schema 9 adds per-clip gain
    // ("gainDb" on clips, optional, default 0 dB = unity). Schema 10 adds the
    // project-level grid state ("gridEnabled", optional, default false).
    // Schema 11 adds the persisted channel selection / link state
    // ("selectedChannels", optional, default none).
    // Master GAIN OUT now has 0 dB at 0.5 (centre) and writes the optional
    // "masterFaderCentered" marker; older files are migrated on load so their
    // saved gain is preserved. Older schemas and legacy amp sources 12..14 load
    // with compatible defaults and channels 7..12 defaulted.
    static constexpr int currentSchemaVersion = 11;

    juce::String projectName;
    double sampleRate { 48000.0 };
    int bitDepth { 24 };
    int channels { 2 };
    std::array<TrackState, numTracks> tracks;
    MasterSettings master;
    ReverbSettings reverb;
    bool metronomeEnabled { false };
    float metronomeBpm { 120.0f };
    float metronomeVolume { 0.8f };
    /** Waveform GRID button/snap state persisted per project (schema 10). */
    bool gridEnabled { false };
    /** Shift+click selected channels (0-based track indices, schema 11).
        Selected channels are linked for faders, knobs, REC, MUTE and SOLO;
        persisted in the project so the selection/link survives reopening. */
    std::array<bool, numTracks> selectedTracks {};
    /** IN/OUT trim range in seconds (0 = timeline start/end). Playback and
        export stay inside it; the raw track WAVs are never trimmed. */
    double trimStartSeconds { 0.0 };
    double trimEndSeconds { 0.0 };
    /** Free-form songwriting text edited in the right-side Lyrics & Notes
        drawer; optional fields in the .rec file (default empty). */
    juce::String songLyrics;
    juce::String songNotes;
    juce::String createdAt;
    juce::String modifiedAt;

    static ProjectState defaultForFolder (const juce::File& folder);
    static juce::File projectFileForFolder (const juce::File& folder);
    static juce::File defaultProjectFolder();
    static juce::File appDataFolder();
    static juce::String defaultTrackName (int index);
    static juce::String defaultAudioFileName (int index);

    juce::String toJson() const;
    bool fromJson (const juce::String& json);
    bool saveToFile (const juce::File& file) const;
    bool loadFromFile (const juce::File& file);

    /** Returns a copy stripped for project templates: only the channel setup
        (names, sources, HACK/inserts, EQ/fader/pan/mute/solo, master, reverb,
        metronome and trim/lyrics cleared) is kept; audio files, clips, layers,
        durations and armed states are reset. */
    ProjectState asTemplate (const juce::String& templateName) const;

    /** "<projectFolder>/Backups" — safety copies live here. */
    static juce::File backupsFolderFor (const juce::File& projectFolder);

    /** Copies source into "<projectFolder>/Backups/<name> [tag] <timestamp>.<ext>"
        and returns the new file (invalid File on failure). */
    static juce::File copyToBackups (const juce::File& source, const juce::File& projectFolder,
                                     const juce::String& tag = {});

    /** Moves source into the Backups folder (same naming) and returns the new
        file (invalid File on failure; the source is left untouched). */
    static juce::File moveToBackups (const juce::File& source, const juce::File& projectFolder,
                                     const juce::String& tag = {});

    /** Rolling copy of the previous .rec kept in Backups. */
    static juce::File previousProjectBackupFor (const juce::File& projectFile);
};

} // namespace tr256
