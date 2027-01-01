#include "ProjectState.h"

#include <algorithm>
#include <cmath>

#include "../AppInfo.h"

namespace tr256
{

namespace
{
    double readNumber (const juce::DynamicObject& object, const char* name, double fallback)
    {
        const auto value = object.getProperty (name);

        if (value.isDouble() || value.isInt() || value.isInt64())
            return (double) value;

        return fallback;
    }

    float readFloat (const juce::DynamicObject& object, const char* name, float fallback)
    {
        return (float) readNumber (object, name, fallback);
    }

    bool readBool (const juce::DynamicObject& object, const char* name, bool fallback)
    {
        const auto value = object.getProperty (name);

        if (value.isBool())
            return (bool) value;

        if (value.isInt() || value.isInt64() || value.isDouble())
            return ((double) value) != 0.0;

        return fallback;
    }

    juce::String readString (const juce::DynamicObject& object, const char* name,
                             const juce::String& fallback = {})
    {
        const auto value = object.getProperty (name);
        return value.isString() ? value.toString() : fallback;
    }

    juce::var trackSettingsToVar (const TrackSettings& s)
    {
        juce::var result (new juce::DynamicObject());
        auto* o = result.getDynamicObject();
        o->setProperty ("inputGain", s.inputGain);
        o->setProperty ("highPass", s.highPass);
        o->setProperty ("eqHigh", s.eqHigh);
        o->setProperty ("eqMid", s.eqMid);
        o->setProperty ("eqLow", s.eqLow);
        o->setProperty ("compAmount", s.compAmount);
        o->setProperty ("reverbSend", s.reverbSend);
        o->setProperty ("pan", s.pan);
        o->setProperty ("fader", s.fader);
        o->setProperty ("eqEnabled", s.eqEnabled);
        o->setProperty ("mute", s.mute);
        o->setProperty ("solo", s.solo);
        o->setProperty ("inputSource", s.inputSource);
        o->setProperty ("channelColour", s.channelColour);
        o->setProperty ("ampGain", s.ampGain);
        o->setProperty ("ampBass", s.ampBass);
        o->setProperty ("ampMid", s.ampMid);
        o->setProperty ("ampTreble", s.ampTreble);
        o->setProperty ("ampPresence", s.ampPresence);
        o->setProperty ("ampMaster", s.ampMaster);
        o->setProperty ("ampCab", s.ampCab);
        o->setProperty ("ampInsert", s.ampInsert);
        o->setProperty ("ampBypass", s.ampBypass);
        o->setProperty ("ampModel", s.ampModel);
        o->setProperty ("ampInput", s.ampInput);
        o->setProperty ("ampChorusOn", s.ampChorusOn);
        o->setProperty ("ampChorus", s.ampChorus);
        o->setProperty ("ampChorusRate", s.ampChorusRate);
        o->setProperty ("ampChorusDepth", s.ampChorusDepth);
        o->setProperty ("ampDelayOn", s.ampDelayOn);
        o->setProperty ("ampDelay", s.ampDelay);
        o->setProperty ("ampDelayTime", s.ampDelayTime);
        o->setProperty ("ampDelaySync", s.ampDelaySync);
        o->setProperty ("ampDelayDivision", s.ampDelayDivision);
        o->setProperty ("ampDelayFeedback", s.ampDelayFeedback);
        o->setProperty ("ampDelayTone", s.ampDelayTone);
        return result;
    }

    TrackSettings readTrackSettings (const juce::DynamicObject& o, TrackSettings s)
    {
        s.inputGain   = readFloat (o, "inputGain", s.inputGain);
        s.highPass    = readFloat (o, "highPass", s.highPass);
        s.eqHigh      = readFloat (o, "eqHigh", s.eqHigh);
        s.eqMid       = readFloat (o, "eqMid", s.eqMid);
        s.eqLow       = readFloat (o, "eqLow", s.eqLow);
        s.compAmount  = readFloat (o, "compAmount", s.compAmount);
        s.reverbSend  = readFloat (o, "reverbSend", s.reverbSend);
        s.pan         = readFloat (o, "pan", s.pan);
        s.fader       = readFloat (o, "fader", s.fader);
        s.eqEnabled   = readBool (o, "eqEnabled", s.eqEnabled);
        s.mute        = readBool (o, "mute", s.mute);
        s.solo        = readBool (o, "solo", s.solo);
        const int storedSource = (int) readNumber (o, "inputSource", s.inputSource);
        s.inputSource = storedSource;
        s.channelColour = (int) readNumber (o, "channelColour", s.channelColour);
        const bool hadAmpModel = o.hasProperty ("ampModel");
        s.ampModel    = (int) readNumber (o, "ampModel", s.ampModel);
        s.ampInput    = (int) readNumber (o, "ampInput", s.ampInput);
        const bool hadAmpInsert = o.hasProperty ("ampInsert");
        s.ampInsert   = readBool (o, "ampInsert", s.ampInsert);

        // Legacy AMP sources: schema 4 used 11..14 (model in the source ID);
        // schema 5..7 used source 11 = AMP with ampModel + ampInput. Migrate
        // them to the per-channel insert on the selected hardware input.
        if (storedSource >= legacyAmpSource
            && storedSource < legacyAmpSource + numAmpModels)
        {
            if (! hadAmpModel)
                s.ampModel = storedSource - legacyAmpSource;

            if (! hadAmpInsert)
                s.ampInsert = true;

            s.inputSource = std::clamp (s.ampInput, 0, 1);
        }

        s.ampGain     = readFloat (o, "ampGain", s.ampGain);
        s.ampBass     = readFloat (o, "ampBass", s.ampBass);
        s.ampMid      = readFloat (o, "ampMid", s.ampMid);
        s.ampTreble   = readFloat (o, "ampTreble", s.ampTreble);
        s.ampPresence = readFloat (o, "ampPresence", s.ampPresence);
        s.ampMaster   = readFloat (o, "ampMaster", s.ampMaster);
        s.ampCab      = readBool (o, "ampCab", s.ampCab);
        s.ampBypass   = readBool (o, "ampBypass", s.ampBypass);
        s.ampChorusOn      = readBool (o, "ampChorusOn", s.ampChorusOn);
        s.ampChorus        = readFloat (o, "ampChorus", s.ampChorus);
        s.ampChorusRate    = readFloat (o, "ampChorusRate", s.ampChorusRate);
        s.ampChorusDepth   = readFloat (o, "ampChorusDepth", s.ampChorusDepth);
        s.ampDelayOn       = readBool (o, "ampDelayOn", s.ampDelayOn);
        s.ampDelay         = readFloat (o, "ampDelay", s.ampDelay);
        s.ampDelayTime     = readFloat (o, "ampDelayTime", s.ampDelayTime);
        s.ampDelaySync     = readBool (o, "ampDelaySync", s.ampDelaySync);
        s.ampDelayDivision = (int) readNumber (o, "ampDelayDivision", s.ampDelayDivision);
        s.ampDelayFeedback = readFloat (o, "ampDelayFeedback", s.ampDelayFeedback);
        s.ampDelayTone     = readFloat (o, "ampDelayTone", s.ampDelayTone);
        s.armed = false;
        s.clampToRanges();
        return s;
    }
}

juce::String ProjectState::defaultTrackName (int index)
{
    static const char* names[numTracks] = {
        "Ch 1", "Ch 2", "Ch 3", "Ch 4", "Ch 5", "Ch 6",
        "Ch 7", "Ch 8", "Ch 9", "Ch 10", "Ch 11", "Ch 12"
    };
    return juce::String::fromUTF8 (index >= 0 && index < numTracks ? names[index] : "Ch 1");
}

juce::String ProjectState::defaultAudioFileName (int index)
{
    return "Pista " + juce::String (juce::jlimit (0, numTracks - 1, index) + 1) + ".wav";
}

juce::File ProjectState::appDataFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("TR-256");
}

juce::File ProjectState::defaultProjectFolder()
{
    const auto base = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                          .getChildFile ("TR-256");

    // Keep using an existing legacy default folder if present (so an existing
    // project/library is never hidden); otherwise create the English default.
    const auto legacy = base.getChildFile ("Meu Projeto");

    if (legacy.isDirectory())
        return legacy;

    return base.getChildFile ("My Project");
}

juce::File ProjectState::projectFileForFolder (const juce::File& folder)
{
    auto name = folder.getFileName().trim();

    if (name.isEmpty())
        name = "Project";

    return folder.getChildFile (name + ".rec");
}

ProjectState ProjectState::defaultForFolder (const juce::File& folder)
{
    ProjectState state;
    state.projectName = folder.getFileName().isNotEmpty() ? folder.getFileName() : juce::String ("My Project");
    state.sampleRate = 48000.0;
    state.bitDepth = 24;
    state.channels = 2;

    const auto now = juce::Time::getCurrentTime().toISO8601 (true);
    state.createdAt = now;
    state.modifiedAt = now;

    for (int t = 0; t < numTracks; ++t)
    {
        state.tracks[(size_t) t].name = defaultTrackName (t);
        state.tracks[(size_t) t].audioFile = defaultAudioFileName (t);
        state.tracks[(size_t) t].settings = TrackSettings {};
        state.tracks[(size_t) t].settings.channelColour = t;

        // Alternate the input source a little so stereo interfaces can record
        // two mono sources at once right away (1, 2, 1, 2, 1, 2).
        state.tracks[(size_t) t].settings.inputSource = t % 2;
    }

    state.master = MasterSettings {};
    state.reverb = ReverbSettings {};
    return state;
}

juce::String ProjectState::toJson() const
{
    juce::var root (new juce::DynamicObject());
    auto* o = root.getDynamicObject();

    o->setProperty ("format", "TR256Project");
    o->setProperty ("schemaVersion", currentSchemaVersion);
    o->setProperty ("appVersion", app::version);
    o->setProperty ("model", app::model);
    o->setProperty ("nonDestructive", true);
    o->setProperty ("masterFaderCentered", true);
    o->setProperty ("name", projectName);
    o->setProperty ("sampleRate", sampleRate);
    o->setProperty ("bitDepth", bitDepth);
    o->setProperty ("channels", channels);
    o->setProperty ("createdAt", createdAt);
    o->setProperty ("modifiedAt", modifiedAt);
    o->setProperty ("trimStart", trimStartSeconds);
    o->setProperty ("trimEnd", trimEndSeconds);
    o->setProperty ("gridEnabled", gridEnabled);
    {
        juce::Array<juce::var> selectedArray;

        for (int t = 0; t < numTracks; ++t)
            if (selectedTracks[(size_t) t])
                selectedArray.add (t + 1);

        o->setProperty ("selectedChannels", selectedArray);
    }

    o->setProperty ("lyrics", songLyrics);
    o->setProperty ("notes", songNotes);

    juce::var masterVar (new juce::DynamicObject());
    auto* m = masterVar.getDynamicObject();
    m->setProperty ("eqHigh", master.eqHigh);
    m->setProperty ("eqMid", master.eqMid);
    m->setProperty ("eqLow", master.eqLow);
    m->setProperty ("compThreshold", master.compThreshold);
    m->setProperty ("compMakeup", master.compMakeup);
    m->setProperty ("saturation", master.saturation);
    m->setProperty ("fader", master.fader);
    o->setProperty ("master", masterVar);

    juce::var reverbVar (new juce::DynamicObject());
    auto* r = reverbVar.getDynamicObject();
    r->setProperty ("level", reverb.level);
    r->setProperty ("time", reverb.time);
    r->setProperty ("preDelay", reverb.preDelay);
    r->setProperty ("tone", reverb.tone);
    o->setProperty ("reverb", reverbVar);

    juce::var metronomeVar (new juce::DynamicObject());
    auto* mt = metronomeVar.getDynamicObject();
    mt->setProperty ("enabled", metronomeEnabled);
    mt->setProperty ("bpm", metronomeBpm);
    mt->setProperty ("volume", metronomeVolume);
    o->setProperty ("metronome", metronomeVar);

    juce::Array<juce::var> trackArray;

    for (int t = 0; t < numTracks; ++t)
    {
        const auto& track = tracks[(size_t) t];
        juce::var trackVar (new juce::DynamicObject());
        auto* to = trackVar.getDynamicObject();
        to->setProperty ("index", t + 1);
        to->setProperty ("name", track.name);
        to->setProperty ("file", track.audioFile.isNotEmpty() ? track.audioFile
                                                              : defaultAudioFileName (t));
        to->setProperty ("sampleRate", sampleRate);
        to->setProperty ("bitDepth", bitDepth);
        to->setProperty ("channels", 2);
        to->setProperty ("durationSeconds", track.durationSeconds);
        to->setProperty ("parameters", trackSettingsToVar (track.settings));

        juce::Array<juce::var> clipsArray;

        for (const auto& clip : track.clips)
        {
            juce::var clipVar (new juce::DynamicObject());
            auto* co = clipVar.getDynamicObject();
            co->setProperty ("start", clip.startSeconds);
            co->setProperty ("end", clip.endSeconds);
            co->setProperty ("fullStart", clip.fullStartSeconds);
            co->setProperty ("fullEnd", clip.fullEndSeconds);
            co->setProperty ("sourceStart", clip.sourceStartSeconds);
            co->setProperty ("layer", clip.layer);
            co->setProperty ("gainDb", clip.gainDb);
            clipsArray.add (clipVar);
        }

        to->setProperty ("clips", clipsArray);

        juce::Array<juce::var> layersArray;

        for (const auto& layer : track.layers)
        {
            juce::var layerVar (new juce::DynamicObject());
            auto* lo = layerVar.getDynamicObject();
            lo->setProperty ("index", layer.index);
            lo->setProperty ("file", layer.file);
            lo->setProperty ("offsetSeconds", layer.offsetSeconds);
            layersArray.add (layerVar);
        }

        to->setProperty ("layers", layersArray);
        trackArray.add (trackVar);
    }

    o->setProperty ("tracks", trackArray);
    return juce::JSON::toString (root, false);
}

bool ProjectState::fromJson (const juce::String& json)
{
    const auto parsed = juce::JSON::parse (json);

    if (! parsed.isObject())
        return false;

    auto* o = parsed.getDynamicObject();

    if (o == nullptr || readString (*o, "format") != "TR256Project")
        return false;

    const auto version = (int) readNumber (*o, "schemaVersion", 0);

    if (version <= 0 || version > currentSchemaVersion)
        return false;

    projectName = readString (*o, "name", "Project");
    sampleRate = readNumber (*o, "sampleRate", 48000.0);
    bitDepth = (int) readNumber (*o, "bitDepth", 24);
    channels = (int) readNumber (*o, "channels", 2);
    createdAt = readString (*o, "createdAt");
    modifiedAt = readString (*o, "modifiedAt");
    trimStartSeconds = juce::jmax (0.0, readNumber (*o, "trimStart", 0.0));
    trimEndSeconds = juce::jmax (0.0, readNumber (*o, "trimEnd", 0.0));
    gridEnabled = readBool (*o, "gridEnabled", false);
    selectedTracks.fill (false);

    if (const auto* selectedArray = o->getProperty ("selectedChannels").getArray())
    {
        for (const auto& value : *selectedArray)
        {
            if (! value.isInt() && ! value.isInt64() && ! value.isDouble())
                continue;

            const auto channel = (int) std::lround ((double) value);

            if (channel >= 1 && channel <= numTracks)
                selectedTracks[(size_t) (channel - 1)] = true;
        }
    }

    songLyrics = readString (*o, "lyrics");
    songNotes = readString (*o, "notes");

    // Defaults first (keeps anything absent from older files sane).
    for (int t = 0; t < numTracks; ++t)
    {
        tracks[(size_t) t] = TrackState {};
        tracks[(size_t) t].name = defaultTrackName (t);
        tracks[(size_t) t].audioFile = defaultAudioFileName (t);
        tracks[(size_t) t].settings.channelColour = t;
        tracks[(size_t) t].settings.inputSource = t % 2;
    }

    master = MasterSettings {};
    reverb = ReverbSettings {};
    metronomeEnabled = false;
    metronomeBpm = 120.0f;
    metronomeVolume = 0.8f;

    if (auto* mt = o->getProperty ("metronome").getDynamicObject())
    {
        metronomeEnabled = readBool (*mt, "enabled", metronomeEnabled);
        metronomeBpm = juce::jlimit (30.0f, 300.0f, readFloat (*mt, "bpm", metronomeBpm));
        metronomeVolume = juce::jlimit (0.0f, 1.0f, readFloat (*mt, "volume", metronomeVolume));
    }

    const bool masterFaderCentered = readBool (*o, "masterFaderCentered", false);

    // The old GAIN OUT taper had 0 dB at 0.7071 and defaulted to 0.72. Files
    // written before the centred taper are converted to the equivalent new
    // knob position so their saved output gain is preserved.
    constexpr float legacyDefaultMasterFader = 0.72f;

    if (auto* m = o->getProperty ("master").getDynamicObject())
    {
        master.eqHigh        = readFloat (*m, "eqHigh", master.eqHigh);
        master.eqMid         = readFloat (*m, "eqMid", master.eqMid);
        master.eqLow         = readFloat (*m, "eqLow", master.eqLow);
        master.compThreshold = readFloat (*m, "compThreshold", master.compThreshold);
        master.compMakeup    = readFloat (*m, "compMakeup", master.compMakeup);
        master.saturation    = readFloat (*m, "saturation", master.saturation);
        master.fader         = readFloat (*m, "fader",
                                          masterFaderCentered ? master.fader
                                                              : legacyDefaultMasterFader);
    }
    else if (! masterFaderCentered)
    {
        master.fader = legacyDefaultMasterFader;
    }

    if (! masterFaderCentered)
        master.fader = masterFaderValueForGain (legacyMasterFaderGainForValue (master.fader));

    master.clampToRanges();

    if (auto* r = o->getProperty ("reverb").getDynamicObject())
    {
        reverb.level    = readFloat (*r, "level", reverb.level);
        reverb.time     = readFloat (*r, "time", reverb.time);
        reverb.preDelay = readFloat (*r, "preDelay", reverb.preDelay);
        reverb.tone     = readFloat (*r, "tone", reverb.tone);
        reverb.clampToRanges();
    }

    if (const auto* array = o->getProperty ("tracks").getArray())
    {
        for (int i = 0; i < (int) array->size() && i < numTracks; ++i)
        {
            if (const auto* item = (*array)[i].getDynamicObject())
            {
                auto& track = tracks[(size_t) i];
                track.name = readString (*item, "name", defaultTrackName (i));

                const auto storedFile = juce::File (readString (*item, "file", {})).getFileName();
                track.audioFile = storedFile.isNotEmpty() ? storedFile : defaultAudioFileName (i);

                track.durationSeconds = juce::jmax (0.0, readNumber (*item, "durationSeconds", 0.0));

                if (auto* p = item->getProperty ("parameters").getDynamicObject())
                    track.settings = readTrackSettings (*p, track.settings);

                track.clips.clear();
                track.layers.clear();
                track.hasClipsData = item->hasProperty ("clips");

                if (const auto* layersArray = item->getProperty ("layers").getArray())
                {
                    for (const auto& layerValue : *layersArray)
                    {
                        if (const auto* lo = layerValue.getDynamicObject())
                        {
                            TrackLayerInfo layer;
                            layer.index = (int) readNumber (*lo, "index", 0);

                            if (layer.index <= 0)
                                continue;

                            layer.file = readString (*lo, "file", {});
                            layer.offsetSeconds = juce::jmax (0.0, readNumber (*lo, "offsetSeconds", 0.0));

                            if (layer.file.isEmpty())
                                layer.file = "Pista " + juce::String (i + 1)
                                             + " camada " + juce::String (layer.index) + ".wav";

                            track.layers.push_back (layer);
                        }
                    }
                }

                std::sort (track.layers.begin(), track.layers.end(),
                           [] (const TrackLayerInfo& a, const TrackLayerInfo& b)
                           {
                               return a.index < b.index;
                           });

                track.layers.erase (
                    std::unique (track.layers.begin(), track.layers.end(),
                                 [] (const TrackLayerInfo& a, const TrackLayerInfo& b)
                                 {
                                     return a.index == b.index;
                                 }),
                    track.layers.end());

                if (const auto* clipsArray = item->getProperty ("clips").getArray())
                {
                    for (const auto& clipValue : *clipsArray)
                    {
                        if (const auto* co = clipValue.getDynamicObject())
                        {
                            double start = juce::jmax (0.0, readNumber (*co, "start", 0.0));
                            double end = readNumber (*co, "end", start);
                            double fullStart = readNumber (*co, "fullStart", start);
                            double fullEnd = readNumber (*co, "fullEnd", end);
                            fullStart = juce::jmin (fullStart, start);
                            fullEnd = juce::jmax (fullEnd, end);
                            const double sourceStart = juce::jmax (
                                0.0, readNumber (*co, "sourceStart", start));
                            const int layerIndex = juce::jmax (0, (int) readNumber (*co, "layer", 0.0));

                            if (end > start + 1.0e-5)
                            {
                                TrackClip clip;
                                clip.startSeconds = start;
                                clip.endSeconds = end;
                                clip.fullStartSeconds = juce::jmax (0.0, fullStart);
                                clip.fullEndSeconds = fullEnd;
                                clip.sourceStartSeconds = sourceStart;
                                clip.layer = layerIndex;
                                clip.gainDb = clampClipGainDb (readFloat (*co, "gainDb", 0.0f));
                                track.clips.push_back (clip);
                            }
                        }
                    }
                }

                // Clips reference extra layers; synthesize any missing layer
                // metadata so the audio file can still be loaded/created.
                for (const auto& clip : track.clips)
                {
                    if (clip.layer <= 0)
                        continue;

                    const bool exists = std::any_of (track.layers.begin(), track.layers.end(),
                                                     [&clip] (const TrackLayerInfo& l)
                                                     {
                                                         return l.index == clip.layer;
                                                     });

                    if (! exists)
                    {
                        TrackLayerInfo layer;
                        layer.index = clip.layer;
                        layer.file = "Pista " + juce::String (i + 1)
                                     + " camada " + juce::String (clip.layer) + ".wav";
                        layer.offsetSeconds = juce::jmax (0.0, clip.fullStartSeconds);
                        track.layers.push_back (layer);
                    }
                }

                std::sort (track.layers.begin(), track.layers.end(),
                           [] (const TrackLayerInfo& a, const TrackLayerInfo& b)
                           {
                               return a.index < b.index;
                           });

                std::sort (track.clips.begin(), track.clips.end(),
                           [] (const TrackClip& a, const TrackClip& b)
                           {
                               if (a.layer != b.layer)
                                   return a.layer < b.layer;

                               return a.startSeconds < b.startSeconds;
                           });

                // Keep clips non-overlapping inside each layer (layers may
                // overlap each other; the highest layer wins on playback).
                std::vector<TrackClip> clean;
                int currentLayer = -1;
                double lastEnd = 0.0;

                for (auto clip : track.clips)
                {
                    if (clip.layer != currentLayer)
                    {
                        currentLayer = clip.layer;
                        lastEnd = 0.0;
                    }

                    const double clampedStart = juce::jmax (clip.startSeconds, lastEnd);

                    if (clampedStart > clip.startSeconds)
                        clip.sourceStartSeconds = juce::jmax (
                            0.0, clip.sourceStartSeconds + (clampedStart - clip.startSeconds));

                    clip.startSeconds = clampedStart;
                    clip.fullStartSeconds = juce::jmin (clip.fullStartSeconds, clip.startSeconds);
                    clip.fullEndSeconds = juce::jmax (clip.fullEndSeconds, clip.endSeconds);

                    if (clip.endSeconds > clip.startSeconds + 1.0e-5)
                    {
                        lastEnd = clip.endSeconds;
                        clean.push_back (clip);
                    }
                }

                track.clips = std::move (clean);
            }
        }
    }

    return true;
}

juce::File ProjectState::backupsFolderFor (const juce::File& projectFolder)
{
    return projectFolder.getChildFile ("Backups");
}

juce::File ProjectState::previousProjectBackupFor (const juce::File& projectFile)
{
    return backupsFolderFor (projectFile.getParentDirectory())
        .getChildFile (projectFile.getFileNameWithoutExtension() + " (anterior)" + projectFile.getFileExtension());
}

namespace
{
    juce::String backupTimestamp()
    {
        return juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S");
    }

    juce::File uniqueBackupTarget (const juce::File& backupsFolder, const juce::File& source,
                                   const juce::String& tag)
    {
        backupsFolder.createDirectory();

        juce::String base = source.getFileNameWithoutExtension();

        if (tag.isNotEmpty())
            base += " " + tag;

        base += " " + backupTimestamp();
        const auto extension = source.getFileExtension();

        for (int index = 1; index < 1000; ++index)
        {
            const auto suffix = index == 1 ? juce::String() : " (" + juce::String (index) + ")";
            const auto candidate = backupsFolder.getChildFile (base + suffix + extension);

            if (! candidate.existsAsFile())
                return candidate;
        }

        return backupsFolder.getChildFile (base + " final" + extension);
    }
}

juce::File ProjectState::copyToBackups (const juce::File& source, const juce::File& projectFolder,
                                        const juce::String& tag)
{
    if (projectFolder == juce::File() || ! source.existsAsFile() || source.getSize() <= 0)
        return {};

    const auto target = uniqueBackupTarget (backupsFolderFor (projectFolder), source, tag);

    if (! source.copyFileTo (target))
        return {};

    return target;
}

juce::File ProjectState::moveToBackups (const juce::File& source, const juce::File& projectFolder,
                                        const juce::String& tag)
{
    if (projectFolder == juce::File() || ! source.existsAsFile())
        return {};

    const auto target = uniqueBackupTarget (backupsFolderFor (projectFolder), source, tag);

    if (! source.moveFileTo (target))
        return {};

    return target;
}

bool ProjectState::saveToFile (const juce::File& file) const
{
    file.getParentDirectory().createDirectory();

    auto copy = *this;
    copy.modifiedAt = juce::Time::getCurrentTime().toISO8601 (true);

    // Keep a rolling copy of the previous project file in Backups so a
    // corrupted or empty .rec can always be restored.
    if (file.existsAsFile() && file.getSize() > 0)
    {
        const auto previous = previousProjectBackupFor (file);
        previous.getParentDirectory().createDirectory();
        previous.deleteFile();
        file.copyFileTo (previous); // best effort
    }

    return file.replaceWithText (copy.toJson());
}

bool ProjectState::loadFromFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    return fromJson (file.loadFileAsString());
}

ProjectState ProjectState::asTemplate (const juce::String& templateName) const
{
    ProjectState t = *this;
    const auto now = juce::Time::getCurrentTime().toISO8601 (true);
    t.projectName = templateName;
    t.createdAt = now;
    t.modifiedAt = now;
    t.trimStartSeconds = 0.0;
    t.trimEndSeconds = 0.0;
    t.gridEnabled = false;
    t.selectedTracks.fill (false);
    t.songLyrics.clear();
    t.songNotes.clear();
    t.metronomeBpm = juce::jlimit (30.0f, 300.0f, t.metronomeBpm);
    t.metronomeVolume = juce::jlimit (0.0f, 1.0f, metronomeVolume);
    t.master.clampToRanges();
    t.reverb.clampToRanges();

    for (int i = 0; i < numTracks; ++i)
    {
        auto& track = t.tracks[(size_t) i];
        track.audioFile = defaultAudioFileName (i);
        track.durationSeconds = 0.0;
        track.clips.clear();
        track.layers.clear();
        track.hasClipsData = true;
        track.settings.armed = false;
        track.settings.clampToRanges();
    }

    return t;
}

} // namespace tr256
