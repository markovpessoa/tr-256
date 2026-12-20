#include "ProjectState.h"

#include "../AppInfo.h"

namespace seis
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
        o->setProperty ("mute", s.mute);
        o->setProperty ("solo", s.solo);
        o->setProperty ("inputSource", s.inputSource);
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
        s.mute        = readBool (o, "mute", s.mute);
        s.solo        = readBool (o, "solo", s.solo);
        s.inputSource = (int) readNumber (o, "inputSource", s.inputSource);
        s.armed = false;
        s.clampToRanges();
        return s;
    }
}

juce::String ProjectState::defaultTrackName (int index)
{
    static const char* names[numTracks] = { "Guitar", "Vocals", "Bass", "Drums", "Keys", "Extra" };
    return juce::String::fromUTF8 (index >= 0 && index < numTracks ? names[index] : "Extra");
}

juce::File ProjectState::appDataFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Seis");
}

juce::File ProjectState::defaultProjectFolder()
{
    const auto base = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                          .getChildFile ("Seis");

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
        state.tracks[(size_t) t].settings = TrackSettings {};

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

    o->setProperty ("format", "SeisProject");
    o->setProperty ("schemaVersion", currentSchemaVersion);
    o->setProperty ("appVersion", app::version);
    o->setProperty ("model", app::model);
    o->setProperty ("nonDestructive", true);
    o->setProperty ("name", projectName);
    o->setProperty ("sampleRate", sampleRate);
    o->setProperty ("bitDepth", bitDepth);
    o->setProperty ("channels", channels);
    o->setProperty ("createdAt", createdAt);
    o->setProperty ("modifiedAt", modifiedAt);
    o->setProperty ("trimStart", trimStartSeconds);
    o->setProperty ("trimEnd", trimEndSeconds);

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
        to->setProperty ("file", "Pista " + juce::String (t + 1) + ".wav");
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
            clipsArray.add (clipVar);
        }

        to->setProperty ("clips", clipsArray);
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

    if (o == nullptr || readString (*o, "format") != "SeisProject")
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

    // Defaults first (keeps anything absent from older files sane).
    for (int t = 0; t < numTracks; ++t)
    {
        tracks[(size_t) t] = TrackState {};
        tracks[(size_t) t].name = defaultTrackName (t);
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

    if (auto* m = o->getProperty ("master").getDynamicObject())
    {
        master.eqHigh        = readFloat (*m, "eqHigh", master.eqHigh);
        master.eqMid         = readFloat (*m, "eqMid", master.eqMid);
        master.eqLow         = readFloat (*m, "eqLow", master.eqLow);
        master.compThreshold = readFloat (*m, "compThreshold", master.compThreshold);
        master.compMakeup    = readFloat (*m, "compMakeup", master.compMakeup);
        master.saturation    = readFloat (*m, "saturation", master.saturation);
        master.fader         = readFloat (*m, "fader", master.fader);
        master.clampToRanges();
    }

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
                track.durationSeconds = juce::jmax (0.0, readNumber (*item, "durationSeconds", 0.0));

                if (auto* p = item->getProperty ("parameters").getDynamicObject())
                    track.settings = readTrackSettings (*p, track.settings);

                track.clips.clear();
                track.hasClipsData = item->hasProperty ("clips");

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

                            if (end > start + 1.0e-5)
                            {
                                TrackClip clip;
                                clip.startSeconds = start;
                                clip.endSeconds = end;
                                clip.fullStartSeconds = juce::jmax (0.0, fullStart);
                                clip.fullEndSeconds = fullEnd;
                                track.clips.push_back (clip);
                            }
                        }
                    }
                }

                std::sort (track.clips.begin(), track.clips.end(),
                           [] (const TrackClip& a, const TrackClip& b)
                           {
                               return a.startSeconds < b.startSeconds;
                           });

                // Keep the clip list non-overlapping.
                double lastEnd = 0.0;
                std::vector<TrackClip> clean;

                for (auto clip : track.clips)
                {
                    clip.startSeconds = juce::jmax (clip.startSeconds, lastEnd);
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

} // namespace seis
