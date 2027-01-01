#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include <TR256Data.h>

#include "AppInfo.h"
#include "Audio/AmpPostFx.h"
#include "Audio/AmpSim.h"
#include "Audio/ClipEditing.h"
#include "Audio/Metronome.h"
#include "Audio/ProjectState.h"
#include "Audio/SampledInstrument.h"
#include "Audio/StreamingRecorder.h"
#include "Audio/TrackAudio.h"
#include "Audio/Tuner.h"
#include "Audio/VirtualPiano.h"
#include "MainComponent.h"
#include "UI/Skin3D.h"
#include "UI/Theme.h"

namespace
{

bool applySkinArgument (const juce::StringArray& arguments)
{
    bool applied = false;

    for (int i = 0; i < arguments.size(); ++i)
    {
        juce::String value;

        if (arguments[i] == "--skin" && i + 1 < arguments.size())
            value = arguments[i + 1];
        else if (arguments[i].startsWith ("--skin="))
            value = arguments[i].fromFirstOccurrenceOf ("=", false, false);

        if (value.isNotEmpty())
        {
            // Light theme retired: --skin (including --skin light) is kept as
            // an accepted alias and always selects Analog_01.
            tr256::skin3d::setActiveSkin (tr256::skin3d::Skin::analog01);
            applied = true;
        }
    }

    return applied;
}

juce::Image loadAppIcon()
{
    juce::MemoryInputStream stream (tr256::assets::tr256icon_png,
                                    (size_t) tr256::assets::tr256icon_pngSize, false);
    juce::PNGImageFormat png;
    return png.decodeImage (stream);
}

/** Offline check of the chromatic tuner pitch detector using synthetic tones
    at different sample rates, dynamics, harmonics and detuning. */
juce::String runTunerSelfTest()
{
    juce::String report;
    report << "TR-256 tuner self-test\n";
    bool allOk = true;

    auto check = [&] (const juce::String& label, bool ok, const juce::String& detail)
    {
        allOk = allOk && ok;
        report << "  " << label << ": " << detail << " -> " << (ok ? "OK" : "FAIL") << "\n";
    };

    constexpr int bufferSize = 16384;

    auto makeTone = [] (double sampleRate, double frequency, double detuneCents,
                        float amplitude, bool harmonics)
    {
        std::vector<float> samples ((size_t) bufferSize, 0.0f);
        const double f = frequency * std::pow (2.0, detuneCents / 1200.0);
        const double w = juce::MathConstants<double>::twoPi * f;
        const int fadeSamples = (int) std::lround (0.01 * sampleRate);

        for (int i = 0; i < bufferSize; ++i)
        {
            const double env = fadeSamples > 0 && i < fadeSamples
                                   ? (double) i / (double) fadeSamples
                                   : 1.0;
            double v = std::sin (w * (double) i / sampleRate);

            if (harmonics)
            {
                v += 0.45 * std::sin (2.0 * w * (double) i / sampleRate);
                v += 0.20 * std::sin (3.0 * w * (double) i / sampleRate);
            }

            samples[(size_t) i] = (float) (v * env * (double) amplitude);
        }

        return samples;
    };

    auto analyse = [] (const std::vector<float>& samples, double sampleRate)
    {
        return tr256::TunerAnalyzer::analyse (samples.data(), (int) samples.size(), sampleRate);
    };

    {
        std::vector<float> silence ((size_t) bufferSize, 0.0f);
        const auto r = analyse (silence, 48000.0);
        check ("silence has no signal/pitch",
               ! r.hasSignal && ! r.hasPitch && r.midiNote < 0,
               "hasSignal=" + juce::String (r.hasSignal ? 1 : 0)
                   + " rms=" + juce::String (r.rms, 6));
    }

    {
        const auto samples = makeTone (48000.0, 440.0, 0.0, 0.30f, false);
        const auto r = analyse (samples, 48000.0);
        check ("A4 440 Hz at 48 kHz",
               r.hasSignal && r.hasPitch && r.midiNote == 69
                   && tr256::TunerAnalyzer::noteName (r.midiNote) == "A4"
                   && std::abs (r.cents) < 1.5f && std::abs (r.frequencyHz - 440.0f) < 0.6f,
               "note=" + tr256::TunerAnalyzer::noteName (r.midiNote)
                   + " freq=" + juce::String (r.frequencyHz, 3)
                   + " cents=" + juce::String (r.cents, 2)
                   + " conf=" + juce::String (r.confidence, 2));
    }

    {
        const auto samples = makeTone (44100.0, 82.4069, 0.0, 0.30f, false);
        const auto r = analyse (samples, 44100.0);
        check ("E2 82.41 Hz at 44.1 kHz",
               r.hasSignal && r.hasPitch && r.midiNote == 40
                   && tr256::TunerAnalyzer::noteName (r.midiNote) == "E2"
                   && std::abs (r.cents) < 2.0f && std::abs (r.frequencyHz - 82.4069f) < 0.25f,
               "note=" + tr256::TunerAnalyzer::noteName (r.midiNote)
                   + " freq=" + juce::String (r.frequencyHz, 3)
                   + " cents=" + juce::String (r.cents, 2));
    }

    {
        const auto samples = makeTone (48000.0, 82.4069, 17.0, 0.25f, true);
        const auto r = analyse (samples, 48000.0);
        check ("E2 +17 cents with harmonics at 48 kHz",
               r.hasSignal && r.hasPitch && r.midiNote == 40
                   && std::abs (r.cents - 17.0f) < 3.0f,
               "note=" + tr256::TunerAnalyzer::noteName (r.midiNote)
                   + " freq=" + juce::String (r.frequencyHz, 3)
                   + " cents=" + juce::String (r.cents, 2));
    }

    {
        const auto samples = makeTone (48000.0, 246.9417, 0.0, 0.20f, true);
        const auto r = analyse (samples, 48000.0);
        check ("B3 246.94 Hz with harmonics at 48 kHz",
               r.hasSignal && r.hasPitch && r.midiNote == 59
                   && tr256::TunerAnalyzer::noteName (r.midiNote) == "B3"
                   && std::abs (r.cents) < 2.5f,
               "note=" + tr256::TunerAnalyzer::noteName (r.midiNote)
                   + " freq=" + juce::String (r.frequencyHz, 3)
                   + " cents=" + juce::String (r.cents, 2));
    }

    {
        const auto samples = makeTone (48000.0, 110.0, 0.0, 0.25f, true);
        const auto r = analyse (samples, 48000.0);
        check ("A2 110 Hz with harmonics at 48 kHz",
               r.hasSignal && r.hasPitch && r.midiNote == 45
                   && tr256::TunerAnalyzer::noteName (r.midiNote) == "A2"
                   && std::abs (r.cents) < 2.0f,
               "note=" + tr256::TunerAnalyzer::noteName (r.midiNote)
                   + " freq=" + juce::String (r.frequencyHz, 3)
                   + " cents=" + juce::String (r.cents, 2));
    }

    {
        const auto samples = makeTone (48000.0, 440.0, 0.0, 0.0005f, false);
        const auto r = analyse (samples, 48000.0);
        check ("very quiet input is treated as silence",
               ! r.hasSignal && ! r.hasPitch,
               "rms=" + juce::String (r.rms, 6));
    }

    check ("scientific note names",
           tr256::TunerAnalyzer::noteName (60) == "C4"
               && tr256::TunerAnalyzer::noteName (61) == "C#4"
               && tr256::TunerAnalyzer::noteName (69) == "A4"
               && tr256::TunerAnalyzer::noteName (70) == "A#4"
               && tr256::TunerAnalyzer::noteName (-1) == "--",
           "60=C4 61=C#4 69=A4 70=A#4 invalid=--");

    report << "\nOVERALL: " << (allOk ? "OK" : "FAIL") << "\n";
    return report;
}

/** Offline check of the metronome scheduler/synth (no audio device needed).
    Writes the onsets found and compares them with the beat grid. */
juce::String runMetronomeSelfTest()
{
    struct Scenario
    {
        const char* label;
        float bpm;
        bool enabled;
        bool transportRunning;
        double startSeconds;
        double seconds;
        float volume;
        int expectedOnsets;
    };

    const double sr = 48000.0;
    const Scenario scenarios[] = {
        { "120 BPM enabled PLAY, volume 100%", 120.0f, true,  true,  0.0,  2.05, 1.0f,  5 },
        { "120 BPM enabled PLAY, volume 50%",  120.0f, true,  true,  0.0,  1.05, 0.5f,  3 },
        { "120 BPM enabled PLAY, volume 0%",   120.0f, true,  true,  0.0,  1.0,  0.0f,  0 },
        { "120 BPM enabled stopped",           120.0f, true,  false, 0.0,  1.0,  1.0f,  0 },
        { "120 BPM disabled PLAY",             120.0f, false, true,  0.0,  1.0,  1.0f,  0 },
        { "60 BPM enabled PLAY from 0.75 s",    60.0f, true,  true,  0.75, 2.0,  1.0f,  2 },
        { "180 BPM enabled PLAY",              180.0f, true,  true,  0.0,  2.0,  1.0f,  6 },
        { "300 BPM enabled PLAY",              300.0f, true,  true,  0.0,  1.0,  1.0f,  5 },
    };

    juce::String report;
    report << "TR-256 metronome self-test (sr=" << sr << ")\n";

    for (const auto& sc : scenarios)
    {
        const auto totalFrames = (int) std::llround (sc.seconds * sr);
        const auto startSample = (juce::int64) std::llround (sc.startSeconds * sr);
        std::vector<float> left ((size_t) totalFrames, 0.0f);
        std::vector<float> right ((size_t) totalFrames, 0.0f);

        tr256::Metronome metro;
        metro.prepare (sr);
        constexpr int block = 512;

        for (int pos = 0; pos < totalFrames; pos += block)
        {
            const int n = std::min (block, totalFrames - pos);
            metro.process (left.data() + pos, right.data() + pos, n, startSample + pos,
                           sc.transportRunning, sc.enabled, sc.bpm, sc.volume);
        }

        std::vector<int> onsets;
        std::vector<float> peaks;
        bool armed = true;
        int quietRun = 0;
        const int quietNeeded = (int) (0.05 * sr);

        for (int i = 0; i < totalFrames; ++i)
        {
            const float a = std::max (std::abs (left[(size_t) i]), std::abs (right[(size_t) i]));

            if (armed && a > 0.01f)
            {
                onsets.push_back (i);
                float pk = 0.0f;
                const int end = std::min (totalFrames, i + (int) (0.08 * sr));

                for (int j = i; j < end; ++j)
                    pk = std::max (pk, std::abs (left[(size_t) j]));

                peaks.push_back (pk);
                armed = false;
                quietRun = 0;
            }
            else if (! armed)
            {
                if (a > 0.0005f)
                    quietRun = 0;
                else
                    ++quietRun;

                if (quietRun >= quietNeeded)
                    armed = true;
            }
        }

        const double beatSamples = 60.0 / (double) sc.bpm * sr;
        double worstAlignmentSamples = 0.0;

        for (size_t k = 0; k < onsets.size(); ++k)
        {
            const double absolute = (double) (startSample + onsets[k]);
            const double nearestBeat = std::round (absolute / beatSamples) * beatSamples;
            worstAlignmentSamples = std::max (worstAlignmentSamples, std::abs (absolute - nearestBeat));
        }

        report << "\n[" << sc.label << "]\n";
        report << "  expected onsets: " << sc.expectedOnsets << "  found: " << onsets.size()
               << "  -> " << ((int) onsets.size() == sc.expectedOnsets ? "OK" : "FAIL") << "\n";

        for (size_t k = 0; k < onsets.size(); ++k)
        {
            const double t = (double) (startSample + onsets[k]) / sr;
            const long long beatNumber = (long long) std::llround ((double) (startSample + onsets[k]) / beatSamples);
            report << "  onset " << (k + 1) << ": t=" << juce::String (t, 4) << " s (beat "
                   << juce::String (beatNumber).paddedLeft (' ', 3) << ((beatNumber % 4 == 0) ? ", accent" : ", normal")
                   << "), peak=" << juce::String (peaks[k], 4) << "\n";
        }

        report << "  worst distance from the beat grid: " << juce::String (worstAlignmentSamples, 3)
               << " samples\n";
    }

    return report;
}

/** Offline check of the built-in virtual piano (no audio device needed):
    note on/off, decay/release, velocity, sustain pedal (CC64), chord polyphony,
    voice stealing and all-notes-off. Writes the measured peaks and OK/FAIL. */
juce::String runPianoSelfTest()
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Event
    {
        double time;
        juce::MidiMessage message;
    };

    using EventList = std::vector<Event>;

    auto render = [&] (double seconds, EventList events,
                       std::vector<float>& left, std::vector<float>& right)
    {
        std::stable_sort (events.begin(), events.end(),
                          [] (const Event& a, const Event& b) { return a.time < b.time; });

        const int total = (int) std::llround (seconds * sr);
        left.assign ((size_t) total, 0.0f);
        right.assign ((size_t) total, 0.0f);

        tr256::VirtualPiano piano;
        piano.prepare (sr);
        juce::AudioBuffer<float> buffer (2, block);

        size_t next = 0;

        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min (block, total - pos);
            juce::MidiBuffer midi;

            while (next < events.size())
            {
                const int eventPos = (int) std::llround (events[next].time * sr);

                if (eventPos >= pos + n)
                    break;

                midi.addEvent (events[next].message, juce::jlimit (0, n - 1, eventPos - pos));
                ++next;
            }

            piano.renderNextBlock (buffer, midi, n);

            for (int i = 0; i < n; ++i)
            {
                left[(size_t) (pos + i)] = buffer.getSample (0, i);
                right[(size_t) (pos + i)] = buffer.getSample (1, i);
            }
        }
    };

    auto peakRange = [] (const std::vector<float>& x, double fromSeconds, double toSeconds)
    {
        const int from = juce::jlimit (0, (int) x.size(), (int) std::llround (fromSeconds * sr));
        const int to = juce::jlimit (0, (int) x.size(), (int) std::llround (toSeconds * sr));
        float peak = 0.0f;

        for (int i = from; i < to; ++i)
            peak = std::max (peak, std::abs (x[(size_t) i]));

        return peak;
    };

    auto allFinite = [] (const std::vector<float>& x)
    {
        for (float v : x)
            if (! std::isfinite (v))
                return false;

        return true;
    };

    auto channelDiff = [] (const std::vector<float>& a, const std::vector<float>& b)
    {
        float diff = 0.0f;

        for (size_t i = 0; i < std::min (a.size(), b.size()); ++i)
            diff = std::max (diff, std::abs (a[i] - b[i]));

        return diff;
    };

    juce::String report;
    report << "TR-256 virtual piano self-test (sr=" << sr << ", block=" << block << ")\n";

    bool allOk = true;

    auto check = [&] (const juce::String& label, bool ok, const juce::String& detail)
    {
        allOk = allOk && ok;
        report << "  " << label << ": " << detail << " -> " << (ok ? "OK" : "FAIL") << "\n";
    };

    // 1) Basic note, attack, release and stereo center.
    {
        std::vector<float> l, r;
        render (1.5, { { 0.05, juce::MidiMessage::noteOn (1, 60, 0.8f) },
                       { 0.55, juce::MidiMessage::noteOff (1, 60) } }, l, r);
        const float before = peakRange (l, 0.0, 0.04);
        const float attack = peakRange (l, 0.05, 0.20);
        const float tail = peakRange (l, 0.85, 1.5);
        const float diff = channelDiff (l, r);

        report << "\n[Note On/Off C4 vel 0.8]\n";
        check ("silence before note", before < 1.0e-6f, "peak=" + juce::String (before, 6));
        check ("note sounds", attack > 0.03f, "peak=" + juce::String (attack, 4));
        check ("release tail ends", tail < 0.001f, "peak after 0.85 s=" + juce::String (tail, 6));
        check ("finite + centered stereo", allFinite (l) && allFinite (r) && diff == 0.0f,
               "L/R max diff=" + juce::String (diff, 7));
    }

    // 2) Sustain pedal (CC64) holds the note after Note Off; pedal up releases it.
    {
        std::vector<float> l, r;
        render (1.7, { { 0.01, juce::MidiMessage::controllerEvent (1, 64, 127) },
                       { 0.02, juce::MidiMessage::noteOn (1, 60, 0.8f) },
                       { 0.25, juce::MidiMessage::noteOff (1, 60) },
                       { 0.95, juce::MidiMessage::controllerEvent (1, 64, 0) } }, l, r);
        const float held = peakRange (l, 0.60, 0.80);
        const float released = peakRange (l, 1.40, 1.7);

        report << "\n[Sustain pedal CC64]\n";
        check ("held after Note Off while pedal down", held > 0.02f,
               "peak 0.60..0.80 s=" + juce::String (held, 4));
        check ("released after pedal up", released < 0.001f,
               "peak 1.40..1.70 s=" + juce::String (released, 6));
    }

    // 3) Velocity response.
    {
        std::vector<float> softL, softR, hardL, hardR;
        render (0.8, { { 0.05, juce::MidiMessage::noteOn (1, 60, 0.25f) } }, softL, softR);
        render (0.8, { { 0.05, juce::MidiMessage::noteOn (1, 60, 0.95f) } }, hardL, hardR);
        const float soft = peakRange (softL, 0.05, 0.8);
        const float hard = peakRange (hardL, 0.05, 0.8);

        report << "\n[Velocity response]\n";
        check ("harder note is louder", hard > soft * 2.0f,
               "vel 0.25 peak=" + juce::String (soft, 4)
                   + ", vel 0.95 peak=" + juce::String (hard, 4));
    }

    // 4) Chord polyphony.
    {
        EventList events;
        const int notes[] = { 48, 52, 55, 60, 64, 67 };

        for (int note : notes)
            events.push_back ({ 0.05, juce::MidiMessage::noteOn (1, note, 0.8f) });

        for (int note : notes)
            events.push_back ({ 0.60, juce::MidiMessage::noteOff (1, note) });

        std::vector<float> l, r, singleL, singleR;
        render (1.5, events, l, r);
        render (1.5, { { 0.05, juce::MidiMessage::noteOn (1, 60, 0.8f) },
                       { 0.60, juce::MidiMessage::noteOff (1, 60) } }, singleL, singleR);
        const float chord = peakRange (l, 0.05, 0.60);
        const float single = peakRange (singleL, 0.05, 0.60);
        const float tail = peakRange (l, 0.95, 1.5);

        report << "\n[Chord polyphony (6 notes)]\n";
        check ("chord sums voices", chord > single * 1.5f,
               "chord peak=" + juce::String (chord, 4)
                   + " vs single=" + juce::String (single, 4));
        check ("voices release + finite", tail < 0.001f && allFinite (l) && allFinite (r),
               "tail peak=" + juce::String (tail, 6));
    }

    // 5) Voice stealing (more notes than the 20 voices) and All Notes Off (CC123).
    {
        EventList events;

        for (int i = 0; i < 26; ++i)
            events.push_back ({ 0.01 + 0.015 * (double) i,
                                juce::MidiMessage::noteOn (1, 36 + i, 0.7f) });

        events.push_back ({ 0.70, juce::MidiMessage::allNotesOff (1) });

        std::vector<float> l, r;
        render (1.2, events, l, r);
        const float peak = peakRange (l, 0.0, 0.70);
        const float tail = peakRange (l, 1.05, 1.2);

        report << "\n[Voice stealing + All Notes Off]\n";
        check ("26 simultaneous notes stay finite", allFinite (l) && allFinite (r) && peak > 0.05f,
               "peak=" + juce::String (peak, 4));
        check ("All Notes Off ends sound", tail < 0.001f, "tail peak=" + juce::String (tail, 6));
    }

    report << "\nOVERALL: " << (allOk ? "OK" : "FAIL") << "\n";
    return report;
}

/** Offline check of the embedded sampled instruments (CC-BY 3.0 Salamander
    Grand Piano and CC0 Finger Bass packs): pack decoding, note range/zones,
    velocity scaling, sustain pedal, release tail and bass fallback
    transposition. */
juce::String runSampledSelfTest()
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Event
    {
        double time;
        juce::MidiMessage message;
    };

    using EventList = std::vector<Event>;

    tr256::SampledInstrument piano (24, 0.46f, 0.60f, 0.20f, 0.0015f, false);
    tr256::SampledInstrument bass (12, 0.45f, 1.10f, 0.25f, 0.0020f, true);
    const bool pianoLoaded = piano.loadFromPackedMemory (tr256::assets::piano_pack,
                                                          (size_t) tr256::assets::piano_packSize);
    const bool bassLoaded = bass.loadFromPackedMemory (tr256::assets::bass_pack,
                                                        (size_t) tr256::assets::bass_packSize);

    auto render = [&] (tr256::SampledInstrument& instrument, double seconds, EventList events,
                       std::vector<float>& left, std::vector<float>& right)
    {
        std::stable_sort (events.begin(), events.end(),
                          [] (const Event& a, const Event& b) { return a.time < b.time; });

        const int total = (int) std::llround (seconds * sr);
        left.assign ((size_t) total, 0.0f);
        right.assign ((size_t) total, 0.0f);

        instrument.prepare (sr);
        juce::AudioBuffer<float> buffer (2, block);
        size_t next = 0;

        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min (block, total - pos);
            juce::MidiBuffer midi;

            while (next < events.size())
            {
                const int eventPos = (int) std::llround (events[next].time * sr);

                if (eventPos >= pos + n)
                    break;

                midi.addEvent (events[next].message, juce::jlimit (0, n - 1, eventPos - pos));
                ++next;
            }

            instrument.renderNextBlock (buffer, midi, n);

            for (int i = 0; i < n; ++i)
            {
                left[(size_t) (pos + i)] = buffer.getSample (0, i);
                right[(size_t) (pos + i)] = buffer.getSample (1, i);
            }
        }
    };

    auto peakRange = [] (const std::vector<float>& x, double fromSeconds, double toSeconds)
    {
        const int from = juce::jlimit (0, (int) x.size(), (int) std::llround (fromSeconds * sr));
        const int to = juce::jlimit (0, (int) x.size(), (int) std::llround (toSeconds * sr));
        float peak = 0.0f;

        for (int i = from; i < to; ++i)
            peak = std::max (peak, std::abs (x[(size_t) i]));

        return peak;
    };

    auto allFinite = [] (const std::vector<float>& x)
    {
        for (float v : x)
            if (! std::isfinite (v))
                return false;

        return true;
    };

    juce::String report;
    report << "TR-256 sampled instruments self-test (sr=" << sr << ", block=" << block << ")\n";

    bool allOk = true;

    auto check = [&] (const juce::String& label, bool ok, const juce::String& detail)
    {
        allOk = allOk && ok;
        report << "  " << label << ": " << detail << " -> " << (ok ? "OK" : "FAIL") << "\n";
    };

    report << "\n[Embedded packs]\n";
    check ("salamander piano pack decoded", pianoLoaded && piano.getNumSamplesLoaded() == 180,
           "loaded=" + juce::String (pianoLoaded ? "yes" : "no")
               + ", samples=" + juce::String (piano.getNumSamplesLoaded())
               + ", zones=" + juce::String (piano.getNumZones()));
    check ("finger bass pack decoded", bassLoaded && bass.getNumSamplesLoaded() == 12,
           "loaded=" + juce::String (bassLoaded ? "yes" : "no")
               + ", samples=" + juce::String (bass.getNumSamplesLoaded())
               + ", zones=" + juce::String (bass.getNumZones()));

    // Piano note on/off.
    {
        std::vector<float> l, r;
        render (piano, 1.5, { { 0.05, juce::MidiMessage::noteOn (1, 60, 0.8f) },
                             { 0.60, juce::MidiMessage::noteOff (1, 60) } }, l, r);
        const float before = peakRange (l, 0.0, 0.04);
        const float attack = peakRange (l, 0.05, 0.20);
        const float tail = peakRange (l, 1.05, 1.5);
        float diff = 0.0f;

        for (size_t i = 0; i < l.size(); ++i)
            diff = std::max (diff, std::abs (l[i] - r[i]));

        report << "\n[Sampled piano C4 vel 0.8]\n";
        check ("silence before note", before < 1.0e-6f, "peak=" + juce::String (before, 6));
        check ("note sounds", attack > 0.03f, "peak=" + juce::String (attack, 4));
        check ("release tail ends", tail < 0.001f, "peak after 1.05 s=" + juce::String (tail, 6));
        check ("finite + centered stereo", allFinite (l) && allFinite (r) && diff == 0.0f,
               "L/R max diff=" + juce::String (diff, 7));
    }

    // Velocity scaling across the two recorded layers.
    {
        std::vector<float> softL, softR, hardL, hardR;
        render (piano, 0.8, { { 0.05, juce::MidiMessage::noteOn (1, 60, 0.25f) } }, softL, softR);
        render (piano, 0.8, { { 0.05, juce::MidiMessage::noteOn (1, 60, 0.95f) } }, hardL, hardR);
        const float soft = peakRange (softL, 0.05, 0.8);
        const float hard = peakRange (hardL, 0.05, 0.8);

        report << "\n[Sampled piano velocity layers]\n";
        check ("harder note is louder", hard > soft * 2.0f,
               "vel 0.25 peak=" + juce::String (soft, 4)
                   + ", vel 0.95 peak=" + juce::String (hard, 4));
    }

    // Sustain pedal CC64 on sampled piano.
    {
        std::vector<float> l, r;
        render (piano, 1.6, { { 0.01, juce::MidiMessage::controllerEvent (1, 64, 127) },
                             { 0.02, juce::MidiMessage::noteOn (1, 60, 0.8f) },
                             { 0.25, juce::MidiMessage::noteOff (1, 60) },
                             { 0.95, juce::MidiMessage::controllerEvent (1, 64, 0) } }, l, r);
        const float held = peakRange (l, 0.55, 0.85);
        const float released = peakRange (l, 1.35, 1.6);

        report << "\n[Sampled piano sustain CC64]\n";
        check ("held after Note Off while pedal down", held > 0.01f,
               "peak 0.55..0.85 s=" + juce::String (held, 4));
        check ("released after pedal up", released < 0.001f,
               "peak 1.35..1.60 s=" + juce::String (released, 6));
    }

    // Bass E1 and fallback transposition for middle-key controllers.
    {
        std::vector<float> l, r, highL, highR;
        render (bass, 1.5, { { 0.05, juce::MidiMessage::noteOn (1, 28, 0.8f) },
                            { 0.60, juce::MidiMessage::noteOff (1, 28) } }, l, r);
        render (bass, 1.0, { { 0.05, juce::MidiMessage::noteOn (1, 60, 0.8f) },
                            { 0.60, juce::MidiMessage::noteOff (1, 60) } }, highL, highR);
        const float attack = peakRange (l, 0.05, 0.30);
        const float tail = peakRange (l, 1.30, 1.5);
        const float transposed = peakRange (highL, 0.05, 0.30);

        report << "\n[Sampled bass]\n";
        check ("E1 (MIDI 28) sounds", attack > 0.05f, "peak=" + juce::String (attack, 4));
        check ("release tail ends", tail < 0.001f, "peak 1.30..1.50 s=" + juce::String (tail, 6));
        check ("outside-range note falls back transposed", transposed > 0.03f,
               "C4 peak=" + juce::String (transposed, 4));
    }

    report << "\nOVERALL: " << (allOk ? "OK" : "FAIL") << "\n";
    return report;
}

/** Offline check of the embedded GM drum kits (Drums folder samples):
    pack decoding, GM note routing per instrument, one-shot tails, velocity
    layers, round-robin variation, hi-hat choke and full-kit simultaneous play. */
juce::String runDrumsSelfTest()
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Event
    {
        double time;
        juce::MidiMessage message;
    };

    using EventList = std::vector<Event>;

    tr256::SampledInstrument kick (10, 1.0f, 0.25f, 0.05f, 0.0004f, false, tr256::SampledInstrument::Mode::drums);
    tr256::SampledInstrument snare (10, 1.0f, 0.25f, 0.05f, 0.0004f, false, tr256::SampledInstrument::Mode::drums);
    tr256::SampledInstrument hiHat (12, 1.0f, 0.25f, 0.05f, 0.0004f, false, tr256::SampledInstrument::Mode::hiHat);
    tr256::SampledInstrument toms (10, 1.0f, 0.25f, 0.05f, 0.0004f, false, tr256::SampledInstrument::Mode::drums);
    tr256::SampledInstrument cymbal (16, 1.0f, 0.25f, 0.05f, 0.0004f, false, tr256::SampledInstrument::Mode::drums);

    struct Kit
    {
        const char* name;
        tr256::SampledInstrument* instrument;
        const void* pack;
        size_t packSize;
        int expectedSamples;
        int expectedZones;
        std::vector<int> notes;
    };

    std::vector<Kit> kits = {
        { "KICK",   &kick,   tr256::assets::kick_pack,    (size_t) tr256::assets::kick_packSize,    5,  10,  { 35, 36 } },
        { "SNARE",  &snare,  tr256::assets::snare_pack,   (size_t) tr256::assets::snare_packSize,   14, 14,  { 37, 38, 40 } },
        { "HI-HAT", &hiHat,  tr256::assets::hihat_pack,   (size_t) tr256::assets::hihat_packSize,   8,  8,   { 42, 44, 46 } },
        { "TOMS",   &toms,   tr256::assets::toms_pack,    (size_t) tr256::assets::toms_packSize,    9,  18,  { 41, 43, 45, 47, 48, 50 } },
        { "CYMBAL", &cymbal, tr256::assets::cymbals_pack, (size_t) tr256::assets::cymbals_packSize, 10, 14,  { 49, 51, 52, 53, 55, 57, 59 } },
    };

    std::vector<bool> loaded;

    for (auto& kit : kits)
        loaded.push_back (kit.instrument->loadFromPackedMemory (kit.pack, kit.packSize));

    auto render = [&] (tr256::SampledInstrument& instrument, double seconds, EventList events,
                       std::vector<float>& left, std::vector<float>& right)
    {
        std::stable_sort (events.begin(), events.end(),
                          [] (const Event& a, const Event& b) { return a.time < b.time; });

        const int total = (int) std::llround (seconds * sr);
        left.assign ((size_t) total, 0.0f);
        right.assign ((size_t) total, 0.0f);

        instrument.prepare (sr);
        juce::AudioBuffer<float> buffer (2, block);
        size_t next = 0;

        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min (block, total - pos);
            juce::MidiBuffer midi;

            while (next < events.size())
            {
                const int eventPos = (int) std::llround (events[next].time * sr);

                if (eventPos >= pos + n)
                    break;

                midi.addEvent (events[next].message, juce::jlimit (0, n - 1, eventPos - pos));
                ++next;
            }

            instrument.renderNextBlock (buffer, midi, n);

            for (int i = 0; i < n; ++i)
            {
                left[(size_t) (pos + i)] = buffer.getSample (0, i);
                right[(size_t) (pos + i)] = buffer.getSample (1, i);
            }
        }
    };

    auto peakRange = [] (const std::vector<float>& x, double fromSeconds, double toSeconds)
    {
        const int from = juce::jlimit (0, (int) x.size(), (int) std::llround (fromSeconds * sr));
        const int to = juce::jlimit (0, (int) x.size(), (int) std::llround (toSeconds * sr));
        float peak = 0.0f;

        for (int i = from; i < to; ++i)
            peak = std::max (peak, std::abs (x[(size_t) i]));

        return peak;
    };

    auto allFinite = [] (const std::vector<float>& x)
    {
        for (float v : x)
            if (! std::isfinite (v))
                return false;

        return true;
    };

    juce::String report;
    report << "TR-256 GM drum instruments self-test (sr=" << sr << ", block=" << block << ")\n";

    bool allOk = true;

    auto check = [&] (const juce::String& label, bool ok, const juce::String& detail)
    {
        allOk = allOk && ok;
        report << "  " << label << ": " << detail << " -> " << (ok ? "OK" : "FAIL") << "\n";
    };

    report << "\n[Embedded drum packs]\n";

    for (size_t k = 0; k < kits.size(); ++k)
    {
        const auto& kit = kits[k];
        check (kit.name + juce::String (" pack decoded"),
               loaded[k] && kit.instrument->getNumSamplesLoaded() == kit.expectedSamples
                   && kit.instrument->getNumZones() == kit.expectedZones,
               "loaded=" + juce::String (loaded[k] ? "yes" : "no")
                   + ", samples=" + juce::String (kit.instrument->getNumSamplesLoaded())
                   + "/" + juce::String (kit.expectedSamples)
                   + ", zones=" + juce::String (kit.instrument->getNumZones())
                   + "/" + juce::String (kit.expectedZones));
    }

    // GM note routing: every mapped note sounds, every other note in the drum
    // range (35..59) is silent on that instrument.
    report << "\n[GM note routing per instrument, channel 10, notes 35..59]\n";
    {
        for (auto& kit : kits)
        {
            int mappedFailures = 0;
            int silentFailures = 0;
            float minMappedPeak = 1.0e9f;
            float maxUnmappedPeak = 0.0f;
            juce::String peakList;

            for (int note = 35; note <= 59; ++note)
            {
                std::vector<float> l, r;
                render (*kit.instrument, 0.30,
                        { { 0.02, juce::MidiMessage::noteOn (10, note, 0.80f) },
                          { 0.05, juce::MidiMessage::noteOff (10, note) } }, l, r);
                const float peak = peakRange (l, 0.02, 0.30);
                const bool expected = std::find (kit.notes.begin(), kit.notes.end(), note) != kit.notes.end();

                if (expected)
                {
                    minMappedPeak = std::min (minMappedPeak, peak);

                    if (peak <= 0.02f)
                        ++mappedFailures;

                    peakList << juce::String (note) << "=" << juce::String (peak, 2) << " ";
                }
                else
                {
                    maxUnmappedPeak = std::max (maxUnmappedPeak, peak);

                    if (peak > 1.0e-5f)
                        ++silentFailures;
                }
            }

            check (juce::String (kit.name) + " GM map",
                   mappedFailures == 0 && silentFailures == 0,
                   "mapped notes [" + peakList.trim() + "] minPeak=" + juce::String (minMappedPeak, 3)
                       + ", unmapped maxPeak=" + juce::String (maxUnmappedPeak, 6)
                       + ", failures mapped=" + juce::String (mappedFailures)
                       + " silent=" + juce::String (silentFailures));
        }

        // Notes outside the drum range stay silent, and channel 1 works too.
        std::vector<float> l, r;
        render (kick, 0.20, { { 0.02, juce::MidiMessage::noteOn (10, 60, 0.80f) } }, l, r);
        const float outside = peakRange (l, 0.02, 0.20);
        render (kick, 0.30, { { 0.02, juce::MidiMessage::noteOn (1, 36, 0.80f) },
                              { 0.05, juce::MidiMessage::noteOff (1, 36) } }, l, r);
        const float anyChannel = peakRange (l, 0.02, 0.30);

        check ("outside drum notes silent", outside < 1.0e-5f, "kick note 60 peak=" + juce::String (outside, 6));
        check ("drums accept any MIDI channel", anyChannel > 0.02f,
               "kick note 36 on channel 1 peak=" + juce::String (anyChannel, 3));
    }

    // One-shot voices: Note Off must not cut the sample short.
    report << "\n[One-shot Note Off behaviour]\n";
    {
        struct OneShotCase
        {
            const char* name;
            tr256::SampledInstrument* instrument;
            int note;
        };

        const OneShotCase cases[] = {
            { "kick 36", &kick, 36 },
            { "snare 38", &snare, 38 },
            { "hi-hat open 46", &hiHat, 46 },
            { "tom 41", &toms, 41 },
            { "crash 49", &cymbal, 49 },
        };

        for (const auto& c : cases)
        {
            std::vector<float> l, r;
            render (*c.instrument, 0.50,
                    { { 0.02, juce::MidiMessage::noteOn (10, c.note, 0.80f) },
                      { 0.04, juce::MidiMessage::noteOff (10, c.note) } }, l, r);
            const float afterNoteOff = peakRange (l, 0.10, 0.40);
            check (juce::String ("tail continues after Note Off (") + c.name + ")",
                   afterNoteOff > 0.01f, "peak 0.10..0.40 s=" + juce::String (afterNoteOff, 4));
        }
    }

    // Velocity layers / gain: harder hits are clearly louder.
    report << "\n[Velocity layers]\n";
    {
        std::vector<float> softL, softR, hardL, hardR;
        render (kick, 0.40, { { 0.02, juce::MidiMessage::noteOn (10, 36, 0.25f) } }, softL, softR);
        render (kick, 0.40, { { 0.02, juce::MidiMessage::noteOn (10, 36, 0.95f) } }, hardL, hardR);
        const float soft = peakRange (softL, 0.02, 0.40);
        const float hard = peakRange (hardL, 0.02, 0.40);
        check ("kick 36 harder is louder", hard > soft * 1.5f,
               "vel 0.25 peak=" + juce::String (soft, 4) + ", vel 0.95 peak=" + juce::String (hard, 4));

        render (snare, 0.40, { { 0.02, juce::MidiMessage::noteOn (10, 38, 0.25f) } }, softL, softR);
        render (snare, 0.40, { { 0.02, juce::MidiMessage::noteOn (10, 38, 0.95f) } }, hardL, hardR);
        const float sSoft = peakRange (softL, 0.02, 0.40);
        const float sHard = peakRange (hardL, 0.02, 0.40);
        check ("snare 38 harder is louder", sHard > sSoft * 1.5f,
               "vel 0.25 peak=" + juce::String (sSoft, 4) + ", vel 0.95 peak=" + juce::String (sHard, 4));
    }

    // Round-robin variation: repeated identical hits pick different samples.
    report << "\n[Round robin]\n";
    {
        std::vector<float> peaks;

        for (int i = 0; i < 8; ++i)
        {
            std::vector<float> l, r;
            render (kick, 0.20, { { 0.01, juce::MidiMessage::noteOn (10, 36, 0.80f) } }, l, r);
            peaks.push_back (peakRange (l, 0.01, 0.20));
        }

        int distinct = 0;

        for (size_t i = 0; i < peaks.size(); ++i)
        {
            bool seenBefore = false;

            for (size_t j = 0; j < i; ++j)
                if (std::abs (peaks[i] - peaks[j]) < 1.0e-4f)
                    seenBefore = true;

            if (! seenBefore)
                ++distinct;
        }

        check ("kick 36 varies across repeated hits", distinct >= 2,
               "distinct peaks=" + juce::String (distinct) + " of 8");
    }

    // Hi-hat choke: closed / pedal hi-hat stops a ringing open hi-hat voice.
    report << "\n[Hi-hat choke]\n";
    {
        auto advance = [&] (tr256::SampledInstrument& instrument, int numSamples,
                            const juce::MidiMessage* firstMessage)
        {
            juce::AudioBuffer<float> buffer (2, block);
            int done = 0;

            while (done < numSamples)
            {
                const int n = std::min (block, numSamples - done);
                juce::MidiBuffer midi;

                if (done == 0 && firstMessage != nullptr)
                    midi.addEvent (*firstMessage, 0);

                instrument.renderNextBlock (buffer, midi, n);
                done += n;
            }
        };

        const auto openNote = juce::MidiMessage::noteOn (10, 46, 0.80f);
        const auto closedNote = juce::MidiMessage::noteOn (10, 42, 0.80f);
        const auto pedalNote = juce::MidiMessage::noteOn (10, 44, 0.80f);

        hiHat.prepare (sr);
        advance (hiHat, 4800, &openNote);
        const int afterOpen = hiHat.getNumActiveVoices();
        advance (hiHat, 4800, &closedNote);
        const int afterClosed = hiHat.getNumActiveVoices();
        check ("closed hi-hat chokes open voice", afterOpen == 1 && afterClosed == 1,
               "active voices after open=" + juce::String (afterOpen)
                   + ", 0.10 s after closed=" + juce::String (afterClosed));

        hiHat.prepare (sr);
        advance (hiHat, 4800, &openNote);
        advance (hiHat, 4800, &pedalNote);
        const int afterPedal = hiHat.getNumActiveVoices();
        check ("pedal hi-hat chokes open voice", afterPedal == 1,
               "active voices 0.10 s after pedal=" + juce::String (afterPedal));

        // Two overlapping open hits are both choked by one closed hit.
        hiHat.prepare (sr);
        advance (hiHat, 2400, &openNote);
        advance (hiHat, 2400, &openNote);
        const int twoOpen = hiHat.getNumActiveVoices();
        advance (hiHat, 4800, &closedNote);
        const int afterTwoOpenClosed = hiHat.getNumActiveVoices();
        check ("closed hi-hat chokes both overlapping open voices", twoOpen == 2 && afterTwoOpenClosed == 1,
               "active voices after 2 open=" + juce::String (twoOpen)
                   + ", 0.10 s after closed=" + juce::String (afterTwoOpenClosed));
    }

    // Full kit: same MIDI stream into all five instruments at once.
    report << "\n[Full kit pattern on all five instruments]\n";
    {
        const EventList pattern = {
            { 0.05, juce::MidiMessage::noteOn (10, 36, 0.95f) },
            { 0.15, juce::MidiMessage::noteOn (10, 42, 0.70f) },
            { 0.25, juce::MidiMessage::noteOn (10, 38, 0.95f) },
            { 0.35, juce::MidiMessage::noteOn (10, 46, 0.80f) },
            { 0.45, juce::MidiMessage::noteOn (10, 41, 0.90f) },
            { 0.55, juce::MidiMessage::noteOn (10, 49, 0.90f) },
            { 0.65, juce::MidiMessage::noteOn (10, 36, 0.90f) },
            { 0.75, juce::MidiMessage::noteOn (10, 43, 0.90f) },
            { 0.85, juce::MidiMessage::noteOn (10, 51, 0.85f) },
            { 0.95, juce::MidiMessage::noteOn (10, 48, 0.90f) },
            { 1.05, juce::MidiMessage::noteOn (10, 59, 0.85f) },
            { 1.15, juce::MidiMessage::noteOn (10, 52, 0.85f) },
        };

        juce::String detail;

        for (auto& kit : kits)
        {
            std::vector<float> l, r;
            render (*kit.instrument, 1.50, pattern, l, r);
            const float peak = peakRange (l, 0.0, 1.50);
            float diff = 0.0f;

            for (size_t i = 0; i < l.size(); ++i)
                diff = std::max (diff, std::abs (l[i] - r[i]));

            check (juce::String (kit.name) + " plays in full-kit pattern",
                   peak > 0.05f && allFinite (l) && allFinite (r) && diff == 0.0f,
                   "peak=" + juce::String (peak, 3) + ", L/R max diff=" + juce::String (diff, 7));
            detail << kit.name << "=" << juce::String (peak, 2) << " ";
        }

        juce::ignoreUnused (detail);
    }

    report << "\nOVERALL: " << (allOk ? "OK" : "FAIL") << "\n";
    return report;
}

/** Offline check of the clip editing rules (slice, duplicate, move, trim,
    source-offset sound mapping, neighbour clamping and grid snap). */
juce::String runClipsSelfTest()
{
    using namespace tr256::clipedit;
    using tr256::TrackClip;

    juce::String report;
    report << "TR-256 clip editing self-test\n";

    bool allOk = true;

    auto check = [&] (const juce::String& label, bool ok, const juce::String& detail)
    {
        allOk = allOk && ok;
        report << "  " << label << ": " << detail << " -> " << (ok ? "OK" : "FAIL") << "\n";
    };

    auto near = [] (double a, double b, double eps = 1.0e-6) { return std::abs (a - b) <= eps; };

    report << "\n[Grid snap]\n";
    {
        const double bar = barGridSecondsForBpm (120.0f);
        check ("120 BPM bar = 2 s", near (bar, 2.0), "bar=" + juce::String (bar, 4));
        check ("snap 1.10 s -> 2 s", near (snapToGrid (1.10, bar), 2.0),
               "got=" + juce::String (snapToGrid (1.10, bar), 4));
        check ("snap 2.90 s -> 2 s", near (snapToGrid (2.90, bar), 2.0),
               "got=" + juce::String (snapToGrid (2.90, bar), 4));
        check ("snap 3.20 s -> 4 s", near (snapToGrid (3.20, bar), 4.0),
               "got=" + juce::String (snapToGrid (3.20, bar), 4));
        check ("snap disabled with 0 grid", near (snapToGrid (1.234, 0.0), 1.234), "unchanged");
    }

    report << "\n[Move keeps source audio and shifts full bounds]\n";
    {
        std::vector<TrackClip> clips = { TrackClip (1.0, 3.0, 0) };
        clips[0].fullStartSeconds = 0.5;
        clips[0].fullEndSeconds = 4.0;
        const bool moved = moveClip (clips, 0, 5.0);
        check ("move to 5 s", moved && near (clips[0].startSeconds, 5.0) && near (clips[0].endSeconds, 7.0),
               "start=" + juce::String (clips[0].startSeconds, 2) + " end=" + juce::String (clips[0].endSeconds, 2));
        check ("full bounds shift", near (clips[0].fullStartSeconds, 4.5) && near (clips[0].fullEndSeconds, 8.0),
               "full=" + juce::String (clips[0].fullStartSeconds, 2) + ".." + juce::String (clips[0].fullEndSeconds, 2));
        check ("same source content travels with clip",
               near (sourceTimeAt (clips[0], 5.0), 1.0) && near (sourceTimeAt (clips[0], 7.0), 3.0),
               "source at 5..7 = " + juce::String (sourceTimeAt (clips[0], 5.0), 2) + ".."
                   + juce::String (sourceTimeAt (clips[0], 7.0), 2));
        const bool movedToZero = moveClip (clips, 0, -10.0);
        const double zeroStart = clips[0].startSeconds;
        check ("move clamps to 0", movedToZero && near (zeroStart, 0.0),
               "start=" + juce::String (zeroStart, 2));
    }

    report << "\n[Trim keeps timeline-to-source mapping]\n";
    {
        std::vector<TrackClip> clips = { TrackClip (1.0, 5.0, 0) };
        clips[0].fullStartSeconds = 0.0;
        clips[0].fullEndSeconds = 6.0;
        const double sourceAtStartBefore = sourceTimeAt (clips[0], 1.0);
        const double sourceAtTwoBefore = sourceTimeAt (clips[0], 2.5);
        const bool leftTrimmed = trimClip (clips, 0, 2.5, 5.0);
        check ("left trim changes start/sourceStart",
               leftTrimmed && near (clips[0].startSeconds, 2.5) && near (clips[0].sourceStartSeconds, 2.5),
               "start=" + juce::String (clips[0].startSeconds, 2)
                   + " sourceStart=" + juce::String (clips[0].sourceStartSeconds, 2));
        check ("audio at trimmed-in point is unchanged",
               near (sourceAtTwoBefore, sourceTimeAt (clips[0], 2.5))
                   && near (sourceAtStartBefore, sourceTimeAt (clips[0], 1.0)),
               "source at 2.5=" + juce::String (sourceTimeAt (clips[0], 2.5), 2));
        const bool rightTrimmed = trimClip (clips, 0, 2.5, 4.0);
        check ("right trim shortens clip only",
               rightTrimmed && near (clips[0].sourceStartSeconds, 2.5)
                   && near (clips[0].endSeconds, 4.0),
               "end=" + juce::String (clips[0].endSeconds, 2)
                   + " sourceStart=" + juce::String (clips[0].sourceStartSeconds, 2));
        trimClip (clips, 0, -5.0, 99.0);
        check ("trim clamps to full bounds",
               near (clips[0].startSeconds, 0.0) && near (clips[0].endSeconds, 6.0)
                   && near (clips[0].sourceStartSeconds, 0.0),
               "start=" + juce::String (clips[0].startSeconds, 2) + " end=" + juce::String (clips[0].endSeconds, 2)
                   + " sourceStart=" + juce::String (clips[0].sourceStartSeconds, 2));
    }

    report << "\n[Slice at cut point]\n";
    {
        std::vector<TrackClip> clips = { TrackClip (0.0, 8.0, 0) };
        clips[0].fullStartSeconds = 0.0;
        clips[0].fullEndSeconds = 8.0;
        const bool sliced = sliceClip (clips, 0, 3.0);

        check ("slice 0..8 at 3 s -> 2 clips",
               sliced && clips.size() == 2
                   && near (clips[0].startSeconds, 0.0) && near (clips[0].endSeconds, 3.0)
                   && near (clips[1].startSeconds, 3.0) && near (clips[1].endSeconds, 8.0),
               "clips=" + juce::String ((int) clips.size()));
        check ("right piece sourceStart advances to cut",
               clips.size() == 2 && near (clips[0].sourceStartSeconds, 0.0)
                   && near (clips[1].sourceStartSeconds, 3.0),
               "leftSource=" + juce::String (clips.size() > 0 ? clips[0].sourceStartSeconds : -1.0, 2)
                   + " rightSource=" + juce::String (clips.size() > 1 ? clips[1].sourceStartSeconds : -1.0, 2));
        check ("full bounds kept on both pieces",
               clips.size() == 2 && near (clips[0].fullEndSeconds, 8.0)
                   && near (clips[1].fullStartSeconds, 0.0),
               "leftFullEnd=" + juce::String (clips.size() > 0 ? clips[0].fullEndSeconds : -1.0, 2));
        check ("slice at edge rejected", ! sliceClip (clips, 0, 0.001) && clips.size() == 2,
               "clips still " + juce::String ((int) clips.size()));

        std::vector<TrackClip> moved = { TrackClip (10.0, 14.0, 0) };
        moved[0].sourceStartSeconds = 0.0;   // duplicate of original 0..4 at 10..14
        const bool movedSliced = sliceClip (moved, 0, 12.0);
        check ("slice duplicated clip keeps source offset",
               movedSliced && moved.size() == 2
                   && near (sourceTimeAt (moved[0], 12.0), 2.0)
                   && near (sourceTimeAt (moved[1], 12.0), 2.0)
                   && near (sourceTimeAt (moved[1], 13.0), 3.0),
               "right sourceAt12=" + juce::String (moved.size() > 1 ? sourceTimeAt (moved[1], 12.0) : -1.0, 2));
    }

    report << "\n[Duplicate clip]\n";
    {
        std::vector<TrackClip> clips = { TrackClip (0.0, 3.0, 0) };
        clips[0].fullStartSeconds = 0.0;
        clips[0].fullEndSeconds = 3.0;
        const int first = duplicateClip (clips, 0, 2.0);

        check ("duplicate snaps copy start to next bar (4 s)",
               first >= 0 && clips.size() == 2 && clips[(size_t) (first < 0 ? 0 : first)].startSeconds == 4.0,
               "firstIndex=" + juce::String (first) + " clips=" + juce::String ((int) clips.size())
                   + " start=" + juce::String (clips.size() > 1 ? clips[1].startSeconds : -1.0, 2));
        check ("copy length and source mapping preserved",
               clips.size() == 2 && near (clips[1].endSeconds, 7.0)
                   && near (sourceTimeAt (clips[1], 4.0), 0.0)
                   && near (sourceTimeAt (clips[1], 6.5), 2.5),
               "copy 4..7 maps source 0..3");
        const int second = duplicateClip (clips, 0, 2.0);
        check ("repeated duplicate takes next free bar (8 s)",
               second >= 0 && clips.size() == 3 && near (clips[(size_t) second].startSeconds, 8.0),
               "secondStart=" + juce::String (second >= 0 ? clips[(size_t) second].startSeconds : -1.0, 2));

        std::vector<TrackClip> evens = { TrackClip (0.0, 2.0, 0) };
        evens[0].fullEndSeconds = 2.0;
        duplicateClip (evens, 0, 2.0);
        duplicateClip (evens, 0, 2.0);
        TrackClip blocker (6.0, 7.0, 0);
        evens.push_back (blocker);
        sortClips (evens);
        const int next = duplicateClip (evens, 0, 2.0);
        check ("occupied grid slot skipped",
               next >= 0 && near (evens[(size_t) next].startSeconds, 8.0),
               "start=" + juce::String (next >= 0 ? evens[(size_t) next].startSeconds : -1.0, 2));

        std::vector<TrackClip> freeRun = { TrackClip (0.0, 2.0, 0) };
        freeRun[0].fullEndSeconds = 2.0;
        const int adjacent = duplicateClip (freeRun, 0, 0.0);
        check ("without snap copy starts at clip end",
               adjacent >= 0 && near (freeRun[(size_t) adjacent].startSeconds, 2.0),
               "start=" + juce::String (adjacent >= 0 ? freeRun[(size_t) adjacent].startSeconds : -1.0, 2));

        std::vector<TrackClip> offGrid = { TrackClip (0.5, 3.5, 0) };
        offGrid[0].fullEndSeconds = 3.5;
        const int snapped = duplicateClip (offGrid, 0, 2.0);
        check ("off-grid clip copy snaps to bar line (4 s)",
               snapped >= 0 && near (offGrid[(size_t) snapped].startSeconds, 4.0),
               "start=" + juce::String (snapped >= 0 ? offGrid[(size_t) snapped].startSeconds : -1.0, 2));
    }

    report << "\n[Same-layer neighbour limits]\n";
    {
        std::vector<TrackClip> clips = { TrackClip (0.0, 2.0, 0), TrackClip (4.0, 6.0, 0) };
        clips[0].fullStartSeconds = 0.0;
        clips[0].fullEndSeconds = 6.0;
        clips[1].fullStartSeconds = 0.0;
        clips[1].fullEndSeconds = 6.0;
        const bool moved = moveClip (clips, 0, 3.5);
        const double clampedStart = clips[0].startSeconds;
        check ("move clamped before next clip", moved && near (clampedStart, 2.0),
               "start=" + juce::String (clampedStart, 2));
        clips[0] = TrackClip (0.0, 2.0, 0);
        clips[0].fullStartSeconds = 0.0;
        clips[0].fullEndSeconds = 6.0;
        clips[1] = TrackClip (4.0, 6.0, 0);
        clips[1].fullStartSeconds = 0.0;
        clips[1].fullEndSeconds = 6.0;
        const bool rightExpanded = trimClip (clips, 0, 0.0, 6.0);
        const double rightEnd = clips[0].endSeconds;
        check ("trim right clamped to next clip start (4 s)",
               rightExpanded && near (clips[0].startSeconds, 0.0) && near (rightEnd, 4.0),
               "end=" + juce::String (rightEnd, 2));
        clips[0] = TrackClip (0.0, 2.0, 0);
        clips[0].fullStartSeconds = 0.0;
        clips[0].fullEndSeconds = 6.0;
        clips[1] = TrackClip (4.0, 6.0, 0);
        clips[1].fullStartSeconds = 0.0;
        clips[1].fullEndSeconds = 6.0;
        const bool leftExpanded = trimClip (clips, 1, 0.0, 6.0);
        const double leftStart = clips[1].startSeconds;
        check ("trim left clamped to previous clip end (2 s)",
               leftExpanded && near (leftStart, 2.0) && near (clips[1].endSeconds, 6.0),
               "start=" + juce::String (leftStart, 2));
    }

    report << "\n[Channel colours]\n";
    {
        std::array<juce::Colour, (size_t) tr256::numChannelColours> palette;
        bool distinct = true;
        bool namesOk = true;

        for (int i = 0; i < tr256::numChannelColours; ++i)
        {
            palette[(size_t) i] = tr256::skin3d::channelColourForIndex (i);
            namesOk = namesOk && juce::String (tr256::skin3d::channelColourNameForIndex (i)).isNotEmpty();

            for (int j = 0; j < i; ++j)
                if (palette[(size_t) i] == palette[(size_t) j])
                    distinct = false;
        }

        check ("12 predefined channel colours are distinct and named",
               distinct && namesOk && (int) palette.size() == 12,
               "count=" + juce::String ((int) palette.size()));

        bool legacyDefaults = true;

        for (int t = 0; t < tr256::numTracks; ++t)
            legacyDefaults = legacyDefaults
                              && tr256::skin3d::clipColourForTrack (t)
                                     == tr256::skin3d::channelColourForIndex (t);

        check ("track 1..12 defaults map to palette 0..11",
               legacyDefaults
                   && tr256::skin3d::channelColourForIndex (-5) == palette[0]
                   && tr256::skin3d::channelColourForIndex (99) == palette[11],
               "clamped out-of-range indices");

        auto state = tr256::ProjectState::defaultForFolder (juce::File ("TR-256ColourTest"));
        bool defaultsOk = true;

        for (int t = 0; t < tr256::numTracks; ++t)
            defaultsOk = defaultsOk && state.tracks[(size_t) t].settings.channelColour == t;

        state.tracks[0].settings.channelColour = 11;
        state.tracks[4].settings.channelColour = 9;

        tr256::ProjectState loaded;
        const bool parsed = loaded.fromJson (state.toJson());
        const bool roundTrip = parsed
                               && loaded.tracks[0].settings.channelColour == 11
                               && loaded.tracks[4].settings.channelColour == 9
                               && loaded.tracks[2].settings.channelColour == 2;

        const juce::String legacyJson =
            R"({"format":"TR256Project","schemaVersion":4,"name":"Legacy","tracks":[{},{},{"name":"T3","parameters":{"inputSource":1}}]})";
        tr256::ProjectState legacy;
        bool legacyOk = legacy.fromJson (legacyJson);

        for (int t = 0; t < tr256::numTracks; ++t)
            legacyOk = legacyOk && legacy.tracks[(size_t) t].settings.channelColour == t;

        check ("channelColour defaults per track, round-trips and clamps",
               defaultsOk && roundTrip && legacyOk
                   && loaded.fromJson (state.toJson().replace ("\"channelColour\": 11",
                                                               "\"channelColour\": 99"))
                       && loaded.tracks[0].settings.channelColour == 11,
               "defaults=" + juce::String ((int) defaultsOk)
                   + ", roundTrip=" + juce::String ((int) roundTrip)
                   + ", legacy=" + juce::String ((int) legacyOk));
    }

    report << "\n[Channel order]\n";
    {
        auto state = tr256::ProjectState::defaultForFolder (juce::File ("TR-256MoveTest"));
        bool defaultsOk = true;

        for (int t = 0; t < tr256::numTracks; ++t)
            defaultsOk = defaultsOk
                         && state.tracks[(size_t) t].audioFile
                                == tr256::ProjectState::defaultAudioFileName (t);

        std::swap (state.tracks[0], state.tracks[1]);
        tr256::ProjectState loaded;
        const bool roundTrip = loaded.fromJson (state.toJson())
                               && loaded.tracks[0].audioFile == "Pista 2.wav"
                               && loaded.tracks[1].audioFile == "Pista 1.wav"
                               && loaded.tracks[0].name == "Ch 2"
                               && loaded.tracks[0].settings.channelColour == 1;

        check ("channel audio file identity moves with swapped positions",
               defaultsOk && roundTrip,
               "pos1=" + loaded.tracks[0].audioFile + ", pos2=" + loaded.tracks[1].audioFile);
    }

    report << "\n[12 channels]\n";
    {
        check ("machine has 12 tracks in two banks of 6",
               tr256::numTracks == 12 && tr256::tracksPerBank == 6
                   && tr256::numChannelBanks == 2,
               "numTracks=" + juce::String (tr256::numTracks)
                   + ", banks=" + juce::String (tr256::numChannelBanks));

        const auto state = tr256::ProjectState::defaultForFolder (juce::File ("TR-25612Test"));
        bool defaultsOk = true;

        for (int t = 0; t < tr256::numTracks; ++t)
            defaultsOk = defaultsOk
                         && state.tracks[(size_t) t].name
                                == (juce::String ("Ch ") + juce::String (t + 1))
                         && state.tracks[(size_t) t].audioFile
                                == ("Pista " + juce::String (t + 1) + ".wav")
                         && state.tracks[(size_t) t].settings.channelColour == t;

        check ("defaults Ch 1..Ch 12, Pista 1..12.wav and colours 0..11",
               defaultsOk,
               "track7=" + state.tracks[6].name + "/" + state.tracks[6].audioFile
                   + ", track12=" + state.tracks[11].name + "/" + state.tracks[11].audioFile);

        const juce::String legacySix =
            R"({"format":"TR256Project","schemaVersion":5,"name":"Legacy6","tracks":[{},{},{},{},{},{}]})";
        tr256::ProjectState legacy;
        const bool legacyOk = legacy.fromJson (legacySix)
                              && legacy.tracks[0].name == "Ch 1"
                              && legacy.tracks[5].audioFile == "Pista 6.wav"
                              && legacy.tracks[6].name == "Ch 7"
                              && legacy.tracks[6].audioFile == "Pista 7.wav"
                              && legacy.tracks[11].name == "Ch 12"
                              && legacy.tracks[11].audioFile == "Pista 12.wav"
                              && legacy.tracks[11].settings.channelColour == 11;

        check ("schema 5 six-track project loads with channels 7..12 defaults",
               legacyOk,
               "track7=" + legacy.tracks[6].name + "/" + legacy.tracks[6].audioFile
                   + ", track12=" + legacy.tracks[11].name + "/" + legacy.tracks[11].audioFile);
    }

    report << "\n[Delay sync settings]\n";
    {
        auto state = tr256::ProjectState::defaultForFolder (juce::File ("TR-256DelaySyncTest"));
        const bool defaultsOk = ! state.tracks[0].settings.ampDelaySync
                                && state.tracks[0].settings.ampDelayDivision
                                       == tr256::defaultAmpDelayDivision;
        state.tracks[0].settings.ampDelaySync = true;
        state.tracks[0].settings.ampDelayDivision = 6; // 1/4
        state.tracks[1].settings.ampDelayDivision = 99; // clamps to last

        tr256::ProjectState loaded;
        const bool parsed = loaded.fromJson (state.toJson());
        const bool roundTrip = parsed
                               && loaded.tracks[0].settings.ampDelaySync
                               && loaded.tracks[0].settings.ampDelayDivision == 6
                               && loaded.tracks[1].settings.ampDelayDivision
                                      == tr256::numDelaySyncDivisions - 1;

        const juce::String legacyJson =
            R"({"format":"TR256Project","schemaVersion":5,"name":"LegacyDelay","tracks":[{"parameters":{"ampDelayTime":0.5}}]})";
        tr256::ProjectState legacy;
        const bool legacyOk = legacy.fromJson (legacyJson)
                              && ! legacy.tracks[0].settings.ampDelaySync
                              && legacy.tracks[0].settings.ampDelayDivision
                                     == tr256::defaultAmpDelayDivision;

        const bool timesOk =
            std::abs (tr256::delaySyncTimeMsFor (3, 120.0f) - 250.0f) < 0.01f
            && std::abs (tr256::delaySyncTimeMsFor (6, 120.0f) - 500.0f) < 0.01f
            && std::abs (tr256::delaySyncTimeMsFor (3, 60.0f) - 500.0f) < 0.01f
            && std::abs (tr256::delaySyncTimeMsFor (5, 120.0f) - 375.0f) < 0.01f
            && tr256::delaySyncDivisionIndexForNormalised (1.0f)
                   == tr256::numDelaySyncDivisions - 1;

        check ("delay sync flag/division defaults, round-trips, clamps and BPM mapping",
               defaultsOk && roundTrip && legacyOk && timesOk,
               "defaults=" + juce::String ((int) defaultsOk)
                   + ", roundTrip=" + juce::String ((int) roundTrip)
                   + ", legacy=" + juce::String ((int) legacyOk)
                   + ", times=" + juce::String ((int) timesOk));
    }

    report << "\n[Amp insert]\n";
    {
        auto state = tr256::ProjectState::defaultForFolder (juce::File ("TR-256AmpInsertTest"));
        const bool defaultOff = ! state.tracks[0].settings.ampInsert;
        state.tracks[0].settings.ampInsert = true;
        state.tracks[0].settings.ampModel = 3;
        state.tracks[0].settings.inputSource = 4; // S.PIANO + amp insert

        tr256::ProjectState loaded;
        const bool roundTrip = loaded.fromJson (state.toJson())
                               && loaded.tracks[0].settings.ampInsert
                               && loaded.tracks[0].settings.ampModel == 3
                               && loaded.tracks[0].settings.inputSource == 4;

        const juce::String legacySchema7 =
            R"({"format":"TR256Project","schemaVersion":7,"name":"LegacyAmp7","tracks":[{"parameters":{"inputSource":11,"ampInput":1,"ampModel":2,"ampGain":0.6}}]})";
        tr256::ProjectState legacy7;
        const bool legacy7Ok = legacy7.fromJson (legacySchema7)
                               && legacy7.tracks[0].settings.ampInsert
                               && legacy7.tracks[0].settings.inputSource == 1
                               && legacy7.tracks[0].settings.ampModel == 2;

        const juce::String legacySchema4 =
            R"({"format":"TR256Project","schemaVersion":4,"name":"LegacyAmp4","tracks":[{"parameters":{"inputSource":13}}]})";
        tr256::ProjectState legacy4;
        const bool legacy4Ok = legacy4.fromJson (legacySchema4)
                               && legacy4.tracks[0].settings.ampInsert
                               && legacy4.tracks[0].settings.inputSource == 0
                               && legacy4.tracks[0].settings.ampModel == 2;

        check ("ampInsert defaults off, round-trips and migrates legacy AMP sources",
               defaultOff && roundTrip && legacy7Ok && legacy4Ok,
               "defaultOff=" + juce::String ((int) defaultOff)
                   + ", roundTrip=" + juce::String ((int) roundTrip)
                   + ", schema7=" + juce::String ((int) legacy7Ok)
                   + ", schema4=" + juce::String ((int) legacy4Ok));
    }

    report << "\n[Clip gain]\n";
    {
        tr256::TrackClip clip (0.0, 4.0, 0);
        const bool defaultUnity = std::abs (clip.gainDb) < 1.0e-6f;
        const bool helpersOk = std::abs (tr256::clampClipGainDb (99.0f) - tr256::clipGainMaxDb) < 1.0e-4f
                               && std::abs (tr256::clampClipGainDb (-99.0f) - tr256::clipGainMinDb) < 1.0e-4f
                               && std::abs (tr256::clipGainNormalised (0.0f) - 0.5f) < 1.0e-4f
                               && std::abs (tr256::clipGainLinearForDb (6.0206f) - 2.0f) < 0.001f
                               && tr256::clipGainDbText (6.0f) == "+6.0 dB"
                               && tr256::clipGainDbText (0.0f) == "0.0 dB";

        auto state = tr256::ProjectState::defaultForFolder (juce::File ("TR-256ClipGainTest"));
        state.tracks[0].clips.emplace_back (0.0, 4.0, 0);
        state.tracks[0].clips[0].gainDb = 6.0f;
        state.tracks[0].clips.emplace_back (4.0, 8.0, 0);
        state.tracks[0].clips[1].gainDb = -3.5f;

        tr256::ProjectState loaded;
        const bool roundTrip = loaded.fromJson (state.toJson())
                               && loaded.tracks[0].clips.size() == 2
                               && std::abs (loaded.tracks[0].clips[0].gainDb - 6.0f) < 1.0e-4f
                               && std::abs (loaded.tracks[0].clips[1].gainDb + 3.5f) < 1.0e-4f;

        const juce::String legacySchema8 =
            R"({"format":"TR256Project","schemaVersion":8,"name":"LegacyGain","tracks":[{"clips":[{"start":0,"end":2,"layer":0}]}]})";
        tr256::ProjectState legacy;
        const bool legacyOk = legacy.fromJson (legacySchema8)
                              && legacy.tracks[0].clips.size() == 1
                              && std::abs (legacy.tracks[0].clips[0].gainDb) < 1.0e-6f;

        const juce::String clampJson =
            R"({"format":"TR256Project","schemaVersion":9,"name":"GainClamp","tracks":[{"clips":[{"start":0,"end":2,"layer":0,"gainDb":99}]}]})";
        tr256::ProjectState clampedLoad;
        const bool clampOk = clampedLoad.fromJson (clampJson)
                             && clampedLoad.tracks[0].clips.size() == 1
                             && std::abs (clampedLoad.tracks[0].clips[0].gainDb - tr256::clipGainMaxDb)
                                    < 1.0e-4f;

        std::vector<tr256::TrackClip> edits { tr256::TrackClip (0.0, 4.0, 0) };
        edits[0].gainDb = -3.0f;
        const bool sliced = tr256::clipedit::sliceClip (edits, 0, 2.0)
                            && edits.size() == 2
                            && std::abs (edits[0].gainDb + 3.0f) < 1.0e-4f
                            && std::abs (edits[1].gainDb + 3.0f) < 1.0e-4f;
        const int dup = tr256::clipedit::duplicateClip (edits, 0, 0.0);
        const bool duplicated = dup >= 0 && dup < (int) edits.size()
                                && std::abs (edits[(size_t) dup].gainDb + 3.0f) < 1.0e-4f;

        check ("clip gain defaults 0 dB, clamps, round-trips and is kept by slice/duplicate",
               defaultUnity && helpersOk && roundTrip && legacyOk && clampOk && sliced && duplicated,
               "unity=" + juce::String ((int) defaultUnity)
                   + ", helpers=" + juce::String ((int) helpersOk)
                   + ", roundTrip=" + juce::String ((int) roundTrip)
                   + ", legacy8=" + juce::String ((int) legacyOk)
                   + ", clamp=" + juce::String ((int) clampOk)
                   + ", slice=" + juce::String ((int) sliced)
                   + ", duplicate=" + juce::String ((int) duplicated));
    }

    report << "\n[Clip replace split]\n";
    {
        std::vector<tr256::TrackClip> clips { tr256::TrackClip (0.0, 6.0, 0) };
        clips[0].gainDb = -2.5f;
        tr256::clipedit::splitClipsAtTime (clips, 2.0);
        tr256::clipedit::splitClipsAtTime (clips, 3.0);

        const bool threePieces = clips.size() == 3
                                 && std::abs (clips[0].startSeconds) < 1.0e-6
                                 && std::abs (clips[0].endSeconds - 2.0) < 1.0e-6
                                 && std::abs (clips[1].startSeconds - 2.0) < 1.0e-6
                                 && std::abs (clips[1].endSeconds - 3.0) < 1.0e-6
                                 && std::abs (clips[2].startSeconds - 3.0) < 1.0e-6
                                 && std::abs (clips[2].endSeconds - 6.0) < 1.0e-6;
        const bool preserved = threePieces
                               && std::abs (clips[0].sourceStartSeconds) < 1.0e-6
                               && std::abs (clips[1].sourceStartSeconds - 2.0) < 1.0e-6
                               && std::abs (clips[2].sourceStartSeconds - 3.0) < 1.0e-6
                               && std::abs (clips[0].gainDb + 2.5f) < 1.0e-6f
                               && std::abs (clips[1].gainDb + 2.5f) < 1.0e-6f
                               && std::abs (clips[2].gainDb + 2.5f) < 1.0e-6f
                               && clips[0].layer == 0 && clips[1].layer == 0 && clips[2].layer == 0
                               && std::abs (clips[2].fullEndSeconds - 6.0) < 1.0e-6;

        check ("splitClipsAtTime carves left/middle/right clips preserving source, full range and gain",
               threePieces && preserved,
               "three=" + juce::String ((int) threePieces)
                   + ", preserved=" + juce::String ((int) preserved)
                   + ", count=" + juce::String ((int) clips.size()));
    }

    report << "\n[Project templates]\n";
    {
        auto state = tr256::ProjectState::defaultForFolder (juce::File ("TR-256TemplateTest"));
        auto& track = state.tracks[0];
        track.name = "Lead Guitar";
        track.audioFile = "Pista 7.wav";
        track.durationSeconds = 3.5;
        track.settings.inputSource = 4;
        track.settings.ampInsert = true;
        track.settings.ampModel = 2;
        track.settings.ampBypass = true;
        track.settings.channelColour = 9;
        track.settings.fader = 0.42f;
        track.settings.armed = true;
        track.clips.emplace_back (0.0, 2.0);
        tr256::TrackLayerInfo layer;
        layer.index = 1;
        layer.file = "Pista 7 camada 1.wav";
        layer.offsetSeconds = 0.5;
        track.layers.push_back (layer);
        state.master.fader = 0.33f;
        state.reverb.time = 0.72f;
        state.metronomeEnabled = true;
        state.metronomeBpm = 144.0f;
        state.trimStartSeconds = 1.0;
        state.trimEndSeconds = 2.0;
        state.songLyrics = "lyrics";
        state.songNotes = "notes";

        const auto tpl = state.asTemplate ("Band Template");
        bool clean = tpl.projectName == "Band Template"
                     && tpl.trimStartSeconds == 0.0 && tpl.trimEndSeconds == 0.0
                     && tpl.songLyrics.isEmpty() && tpl.songNotes.isEmpty()
                     && tpl.metronomeEnabled && tpl.metronomeBpm == 144.0f
                     && std::abs (tpl.master.fader - 0.33f) < 1.0e-6f
                     && std::abs (tpl.reverb.time - 0.72f) < 1.0e-6f;

        for (int t = 0; t < tr256::numTracks; ++t)
        {
            const auto& tr = tpl.tracks[(size_t) t];
            clean = clean && tr.audioFile == tr256::ProjectState::defaultAudioFileName (t)
                    && tr.durationSeconds == 0.0 && tr.clips.empty() && tr.layers.empty()
                    && ! tr.settings.armed && tr.hasClipsData;
        }

        const auto& kept = tpl.tracks[0];
        const bool setupKept = kept.name == "Lead Guitar"
                               && kept.settings.inputSource == 4
                               && kept.settings.ampInsert
                               && kept.settings.ampModel == 2
                               && kept.settings.ampBypass
                               && kept.settings.channelColour == 9
                               && std::abs (kept.settings.fader - 0.42f) < 1.0e-6f;

        tr256::ProjectState loaded;
        const bool roundTrip = loaded.fromJson (tpl.toJson())
                               && loaded.projectName == "Band Template"
                               && loaded.tracks[0].name == "Lead Guitar"
                               && loaded.tracks[0].settings.ampInsert
                               && loaded.tracks[0].audioFile == "Pista 1.wav"
                               && loaded.tracks[0].clips.empty()
                               && loaded.tracks[0].layers.empty()
                               && loaded.trimStartSeconds == 0.0
                               && loaded.songLyrics.isEmpty();

        check ("asTemplate keeps channel/master setup and strips audio, clips, layers and markers",
               clean && setupKept && roundTrip,
               "clean=" + juce::String ((int) clean)
                   + ", setup=" + juce::String ((int) setupKept)
                   + ", roundTrip=" + juce::String ((int) roundTrip));
    }

    report << "\n[Grid persistence]\n";
    {
        auto state = tr256::ProjectState::defaultForFolder (juce::File ("TR-256GridTest"));
        const bool defaultOff = ! state.gridEnabled;
        state.gridEnabled = true;

        tr256::ProjectState loaded;
        const bool roundTrip = loaded.fromJson (state.toJson()) && loaded.gridEnabled;

        const juce::String legacyJson =
            R"({"format":"TR256Project","schemaVersion":9,"name":"LegacyGrid","tracks":[]})";
        tr256::ProjectState legacy;
        const bool legacyOff = legacy.fromJson (legacyJson) && ! legacy.gridEnabled;

        const auto tpl = state.asTemplate ("Grid Template");
        const bool templateOff = ! tpl.gridEnabled;

        check ("gridEnabled defaults off, round-trips in current schema and templates reset it",
               defaultOff && roundTrip && legacyOff && templateOff,
               "defaultOff=" + juce::String ((int) defaultOff)
                   + ", roundTrip=" + juce::String ((int) roundTrip)
                   + ", legacyOff=" + juce::String ((int) legacyOff)
                   + ", templateOff=" + juce::String ((int) templateOff));
    }

    report << "\n[Channel selection persistence]\n";
    {
        auto state = tr256::ProjectState::defaultForFolder (juce::File ("TR-256SelectionTest"));
        bool defaultNone = true;

        for (const bool selected : state.selectedTracks)
            defaultNone = defaultNone && ! selected;

        state.selectedTracks[0] = true;
        state.selectedTracks[2] = true;
        const auto json = state.toJson();

        tr256::ProjectState loaded;
        const bool roundTrip = loaded.fromJson (json)
                               && loaded.selectedTracks[0]
                               && ! loaded.selectedTracks[1]
                               && loaded.selectedTracks[2]
                               && json.contains ("\"selectedChannels\"");

        tr256::ProjectState legacy;
        const bool legacyNone = legacy.fromJson (
                                    R"({"format":"TR256Project","schemaVersion":10,"name":"LegacySel","tracks":[]})")
                                && ! legacy.selectedTracks[0]
                                && ! legacy.selectedTracks[2];

        tr256::ProjectState sanitized;
        const bool invalidIgnored = sanitized.fromJson (
                                        R"({"format":"TR256Project","schemaVersion":11,"name":"BadSel","selectedChannels":[1,1,0,13,4],"tracks":[]})")
                                    && sanitized.selectedTracks[0]
                                    && ! sanitized.selectedTracks[1]
                                    && sanitized.selectedTracks[3];

        const auto tpl = state.asTemplate ("Selection Template");
        bool templateCleared = true;

        for (const bool selected : tpl.selectedTracks)
            templateCleared = templateCleared && ! selected;

        check ("selectedChannels defaults empty, round-trips and templates/legacy files clear it",
               defaultNone && roundTrip && legacyNone && invalidIgnored && templateCleared,
               "defaultNone=" + juce::String ((int) defaultNone)
                   + ", roundTrip=" + juce::String ((int) roundTrip)
                   + ", legacyNone=" + juce::String ((int) legacyNone)
                   + ", invalidIgnored=" + juce::String ((int) invalidIgnored)
                   + ", templateCleared=" + juce::String ((int) templateCleared));
    }

    report << "\n[Gain Out centred taper]\n";
    {
        const bool zeroAtCentre = std::abs (tr256::masterFaderGainForValue (0.5f) - 1.0f) < 1.0e-6f
                                  && std::abs (tr256::masterFaderGainForValue (0.0f)) < 1.0e-6f
                                  && std::abs (tr256::masterFaderGainForValue (1.0f)
                                               - juce::Decibels::decibelsToGain (12.0f)) < 1.0e-4f;

        tr256::ProjectState legacy;
        const bool legacyLoaded = legacy.fromJson (
            R"({"format":"TR256Project","schemaVersion":10,"name":"LegacyFader","master":{"fader":0.72},"tracks":[]})");
        const float oldGain = tr256::legacyMasterFaderGainForValue (0.72f);
        const bool legacyPreserved = legacyLoaded
                                     && std::abs (tr256::masterFaderGainForValue (legacy.master.fader)
                                                  - oldGain) < 1.0e-5f;

        const auto fresh = tr256::ProjectState::defaultForFolder (juce::File ("TR-256GainOutTest"));
        const bool defaultCentre = std::abs (fresh.master.fader - 0.5f) < 1.0e-6f;

        check ("Gain Out is 0 dB at mid rotation and legacy gain is preserved",
               zeroAtCentre && legacyPreserved && defaultCentre,
               "zeroAtCentre=" + juce::String ((int) zeroAtCentre)
                   + ", legacyPreserved=" + juce::String ((int) legacyPreserved)
                   + ", defaultCentre=" + juce::String ((int) defaultCentre));
    }

    report << "\nOVERALL: " << (allOk ? "OK" : "FAIL") << "\n";
    return report;
}

/** Offline check of the per-channel amp simulator DSP (all four models,
    bypass, cabinet filter, drive/master response, DC blocking and finite
    output). No audio device needed. */
juce::String runAmpSelfTest()
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    juce::String report;
    report << "TR-256 amp simulator self-test (sr=" << sr << ")\n";

    bool allOk = true;

    auto check = [&] (const juce::String& label, bool ok, const juce::String& detail)
    {
        allOk = allOk && ok;
        report << "  " << label << ": " << detail << " -> " << (ok ? "OK" : "FAIL") << "\n";
    };

    auto render = [&] (int model, bool cab, bool bypass,
                       float gain, float bass, float mid, float treble,
                       float presence, float master,
                       double frequency, float inputAmplitude, double seconds,
                       std::vector<float>& outL, std::vector<float>& outR)
    {
        const int total = (int) std::llround (seconds * sr);
        std::vector<float> input ((size_t) total, 0.0f);

        for (int i = 0; i < total; ++i)
            input[(size_t) i] = inputAmplitude
                                * (float) std::sin (2.0 * juce::MathConstants<double>::pi
                                                    * frequency * (double) i / sr);

        outL.assign ((size_t) total, 0.0f);
        outR.assign ((size_t) total, 0.0f);

        tr256::AmpSim amp;
        amp.prepare (sr);

        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min (block, total - pos);
            amp.process (model, cab, bypass, gain, bass, mid, treble, presence, master,
                         input.data() + pos, outL.data() + pos, outR.data() + pos, n);
        }
    };

    auto rms = [] (const std::vector<float>& x, double fromSeconds = 0.1)
    {
        const int from = juce::jlimit (0, (int) x.size(), (int) std::llround (fromSeconds * sr));
        double sum = 0.0;
        int count = 0;

        for (int i = from; i < (int) x.size(); ++i)
        {
            sum += (double) x[(size_t) i] * (double) x[(size_t) i];
            ++count;
        }

        return count > 0 ? (float) std::sqrt (sum / (double) count) : 0.0f;
    };

    auto peakOf = [] (const std::vector<float>& x)
    {
        float peak = 0.0f;

        for (float v : x)
            peak = std::max (peak, std::abs (v));

        return peak;
    };

    auto allFinite = [] (const std::vector<float>& x)
    {
        for (float v : x)
            if (! std::isfinite (v))
                return false;

        return true;
    };

    auto maxDiff = [] (const std::vector<float>& a, const std::vector<float>& b)
    {
        float diff = 0.0f;

        for (size_t i = 0; i < std::min (a.size(), b.size()); ++i)
            diff = std::max (diff, std::abs (a[i] - b[i]));

        return diff;
    };

    auto meanAbs = [] (const std::vector<float>& x, double fromSeconds = 0.1)
    {
        const int from = juce::jlimit (0, (int) x.size(), (int) std::llround (fromSeconds * sr));
        double sum = 0.0;
        int count = 0;

        for (int i = from; i < (int) x.size(); ++i)
        {
            sum += (double) x[(size_t) i];
            ++count;
        }

        return count > 0 ? (float) std::abs (sum / (double) count) : 0.0f;
    };

    const tr256::TrackSettings defaults;

    report << "\n[Models at default controls, 220 Hz sine, amp 0.25]\n";

    for (int model = 0; model < tr256::numAmpModels; ++model)
    {
        std::vector<float> l, r;
        render (model, defaults.ampCab, false,
                defaults.ampGain, defaults.ampBass, defaults.ampMid, defaults.ampTreble,
                defaults.ampPresence, defaults.ampMaster,
                220.0, 0.25f, 0.6, l, r);

        const float rmsV = rms (l);
        const float peak = peakOf (l);
        const float dc = meanAbs (l);
        const float lrDiff = maxDiff (l, r);
        const bool ok = allFinite (l) && allFinite (r) && rmsV > 0.015f
                        && peak < 3.0f && dc < 0.005f && lrDiff < 1.0e-7f;

        check (juce::String (tr256::AmpSim::modelName (model)) + " default",
               ok,
               "rms=" + juce::String (rmsV, 4) + ", peak=" + juce::String (peak, 3)
                   + ", |DC|=" + juce::String (dc, 5)
                   + ", L/R diff=" + juce::String (lrDiff, 7));
    }

    report << "\n[Bypass]\n";
    {
        std::vector<float> l, r;
        render (1, true, true, 0.45f, 0.9f, 0.1f, 0.9f, 0.9f, 0.9f,
                220.0, 0.25f, 0.3, l, r);

        std::vector<float> input (l.size());

        for (size_t i = 0; i < input.size(); ++i)
            input[i] = 0.25f * (float) std::sin (2.0 * juce::MathConstants<double>::pi
                                                 * 220.0 * (double) i / sr);

        check ("bypass copies raw input exactly",
               maxDiff (l, input) < 1.0e-7f && maxDiff (r, input) < 1.0e-7f,
               "max diff=" + juce::String (maxDiff (l, input), 8));
    }

    report << "\n[Cabinet filter]\n";
    {
        std::vector<float> onL, onR, offL, offR;
        render (0, true, false, defaults.ampGain, defaults.ampBass, defaults.ampMid,
                defaults.ampTreble, defaults.ampPresence, defaults.ampMaster,
                8000.0, 0.20f, 0.6, onL, onR);
        render (0, false, false, defaults.ampGain, defaults.ampBass, defaults.ampMid,
                defaults.ampTreble, defaults.ampPresence, defaults.ampMaster,
                8000.0, 0.20f, 0.6, offL, offR);

        const float onRms = rms (onL);
        const float offRms = rms (offL);

        check ("cabinet strongly attenuates 8 kHz",
               allFinite (onL) && offRms > 0.001f && onRms < offRms * 0.30f,
               "cab on rms=" + juce::String (onRms, 5) + ", off rms=" + juce::String (offRms, 5));
    }

    report << "\n[Gain / master / tone response]\n";
    {
        std::vector<float> lowL, lowR, highL, highR;
        render (0, true, false, 0.20f, 0.5f, 0.5f, 0.5f, 0.5f, defaults.ampMaster,
                220.0, 0.08f, 0.6, lowL, lowR);
        render (0, true, false, 0.90f, 0.5f, 0.5f, 0.5f, 0.5f, defaults.ampMaster,
                220.0, 0.08f, 0.6, highL, highR);

        check ("more GAIN drives the signal harder",
               allFinite (highL) && rms (highL) > rms (lowL) * 1.8f && peakOf (highL) < 3.0f,
               "rms gain 0.20=" + juce::String (rms (lowL), 4)
                   + ", gain 0.90=" + juce::String (rms (highL), 4)
                   + ", peak=" + juce::String (peakOf (highL), 3));

        std::vector<float> lowML, lowMR, highML, highMR;
        render (2, true, false, defaults.ampGain, 0.5f, 0.5f, 0.5f, 0.5f, 0.20f,
                220.0, 0.25f, 0.6, lowML, lowMR);
        render (2, true, false, defaults.ampGain, 0.5f, 0.5f, 0.5f, 0.5f, 0.85f,
                220.0, 0.25f, 0.6, highML, highMR);

        check ("MASTER scales output level",
               allFinite (highML) && rms (highML) > rms (lowML) * 3.0f,
               "rms master 0.20=" + juce::String (rms (lowML), 4)
                   + ", master 0.85=" + juce::String (rms (highML), 4));

        std::vector<float> darkL, darkR, brightL, brightR;
        render (0, false, false, defaults.ampGain, 0.5f, 0.5f, 0.0f, 0.5f, defaults.ampMaster,
                4000.0, 0.10f, 0.6, darkL, darkR);
        render (0, false, false, defaults.ampGain, 0.5f, 0.5f, 1.0f, 0.5f, defaults.ampMaster,
                4000.0, 0.10f, 0.6, brightL, brightR);

        check ("TREBLE changes 4 kHz brightness",
               allFinite (brightL) && rms (brightL) > rms (darkL) * 2.0f,
               "rms treble 0=" + juce::String (rms (darkL), 4)
                   + ", treble 1=" + juce::String (rms (brightL), 4));

        std::vector<float> bassLowL, bassLowR, bassHighL, bassHighR;
        render (3, false, false, defaults.ampGain, 0.0f, 0.5f, 0.5f, 0.5f, defaults.ampMaster,
                100.0, 0.10f, 0.6, bassLowL, bassLowR);
        render (3, false, false, defaults.ampGain, 1.0f, 0.5f, 0.5f, 0.5f, defaults.ampMaster,
                100.0, 0.10f, 0.6, bassHighL, bassHighR);

        check ("BASS changes 100 Hz weight",
               allFinite (bassHighL) && rms (bassHighL) > rms (bassLowL) * 1.5f,
               "rms bass 0=" + juce::String (rms (bassLowL), 4)
                   + ", bass 1=" + juce::String (rms (bassHighL), 4));
    }

    report << "\n[Insert mono-sum helper]\n";
    {
        const int total = (int) std::llround (0.5 * sr);
        std::vector<float> inL ((size_t) total), inR ((size_t) total);
        std::vector<float> mono ((size_t) total), directL ((size_t) total), directR ((size_t) total);
        std::vector<float> outL ((size_t) total), outR ((size_t) total), scratch ((size_t) total);

        for (int i = 0; i < total; ++i)
        {
            inL[(size_t) i] = 0.20f * (float) std::sin (2.0 * juce::MathConstants<double>::pi
                                                        * 330.0 * (double) i / sr);
            inR[(size_t) i] = 0.08f * (float) std::sin (2.0 * juce::MathConstants<double>::pi
                                                        * 330.0 * (double) i / sr + 0.7);
            mono[(size_t) i] = 0.5f * (inL[(size_t) i] + inR[(size_t) i]);
        }

        tr256::AmpSim direct;
        direct.prepare (sr);
        tr256::AmpSim insert;
        insert.prepare (sr);

        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min (block, total - pos);
            direct.process (1, true, false, 0.55f, 0.5f, 0.5f, 0.5f, 0.5f, 0.6f,
                            mono.data() + pos, directL.data() + pos, directR.data() + pos, n);
            insert.processStereoSum (1, true, 0.55f, 0.5f, 0.5f, 0.5f, 0.5f, 0.6f,
                                     inL.data() + pos, inR.data() + pos,
                                     outL.data() + pos, outR.data() + pos,
                                     scratch.data(), n);
        }

        const float diffL = maxDiff (directL, outL);
        const float diffR = maxDiff (directR, outR);

        check ("insert stereo-sum matches direct mono amp",
               allFinite (outL) && allFinite (outR) && diffL < 1.0e-7f && diffR < 1.0e-7f,
               "max diff L=" + juce::String (diffL, 8) + ", R=" + juce::String (diffR, 8));
    }

    report << "\n[Post-amp chorus and delay racks]\n";
    {
        const int total = (int) std::llround (1.15 * sr);

        auto renderFx = [&] (tr256::AmpPostFx& fx, const tr256::AmpPostFxSettings& settings,
                             const std::vector<float>& inL, const std::vector<float>& inR,
                             std::vector<float>& outL, std::vector<float>& outR)
        {
            outL = inL;
            outR = inR;

            for (int pos = 0; pos < total; pos += block)
            {
                const int n = std::min (block, total - pos);
                fx.process (settings, outL.data() + pos, outR.data() + pos, n);
            }
        };

        const auto baseFx = tr256::ampPostFxSettingsFor (defaults);

        // AmpPostFx holds ~1 MB of fixed delay lines, so keep the DSP
        // instances on the heap in the self-test (the real app already does).
        auto makeFx = [&]
        {
            auto fx = std::make_unique<tr256::AmpPostFx>();
            fx->prepare (sr);
            return fx;
        };

        auto settingsFor = [&] (bool chorusOn, float chorusRate, float chorusDepth, float chorusMix,
                                bool delayOn, float delayTime, float delayFeedback, float delayTone,
                                float delayMix)
        {
            tr256::AmpPostFxSettings st = baseFx;
            st.chorusOn = chorusOn;
            st.chorusRate = chorusRate;
            st.chorusDepth = chorusDepth;
            st.chorusMix = chorusMix;
            st.delayOn = delayOn;
            st.delayTime = delayTime;
            st.delayFeedback = delayFeedback;
            st.delayTone = delayTone;
            st.delayMix = delayMix;
            return st;
        };

        std::vector<float> inL ((size_t) total), inR ((size_t) total);

        for (int i = 0; i < total; ++i)
        {
            const float v = 0.25f * (float) std::sin (2.0 * juce::MathConstants<double>::pi
                                                      * 220.0 * (double) i / sr);
            inL[(size_t) i] = v;
            inR[(size_t) i] = v;
        }

        {
            std::vector<float> zeroL, zeroR;
            auto fxStorage = makeFx();
            auto& fx = *fxStorage;
            renderFx (fx, settingsFor (true, 0.07f, 0.75f, 0.0f, true, 0.238f, 0.40f, 0.544f, 0.0f),
                      inL, inR, zeroL, zeroR);
            check ("zero mixes leave signal untouched",
                   maxDiff (zeroL, inL) < 1.0e-7f && maxDiff (zeroR, inR) < 1.0e-7f,
                   "max diff=" + juce::String (std::max (maxDiff (zeroL, inL), maxDiff (zeroR, inR)), 8));
        }

        {
            std::vector<float> offL, offR;
            auto fxStorage = makeFx();
            auto& fx = *fxStorage;
            renderFx (fx, settingsFor (false, 0.07f, 0.75f, 0.30f, false, 0.238f, 0.40f, 0.544f, 0.20f),
                      inL, inR, offL, offR);
            check ("rack ON/OFF toggles bypass their wet path",
                   maxDiff (offL, inL) < 1.0e-7f && maxDiff (offR, inR) < 1.0e-7f,
                   "max diff=" + juce::String (std::max (maxDiff (offL, inL), maxDiff (offR, inR)), 8));
        }

        {
            std::vector<float> wetL, wetR;
            auto fxStorage = makeFx();
            auto& fx = *fxStorage;
            renderFx (fx, settingsFor (true, 0.07f, 0.75f, 0.80f, false, 0.238f, 0.40f, 0.544f, 0.0f),
                      inL, inR, wetL, wetR);
            const float diff = maxDiff (wetL, inL);
            const float stereo = maxDiff (wetL, wetR);
            check ("chorus modulates and widens the signal",
                   allFinite (wetL) && allFinite (wetR) && diff > 0.01f && stereo > 0.005f,
                   "max diff vs dry=" + juce::String (diff, 4)
                       + ", L/R diff=" + juce::String (stereo, 5));
        }

        {
            std::vector<float> flatL, flatR, wideL, wideR, fastL, fastR;
            auto fxStorage = makeFx();
            auto& fx = *fxStorage;
            renderFx (fx, settingsFor (true, 0.07f, 0.0f, 0.80f, false, 0.238f, 0.40f, 0.544f, 0.0f),
                      inL, inR, flatL, flatR);
            fx.reset();
            fx.prepare (sr);
            renderFx (fx, settingsFor (true, 0.07f, 1.0f, 0.80f, false, 0.238f, 0.40f, 0.544f, 0.0f),
                      inL, inR, wideL, wideR);
            fx.reset();
            fx.prepare (sr);
            renderFx (fx, settingsFor (true, 1.0f, 0.75f, 0.80f, false, 0.238f, 0.40f, 0.544f, 0.0f),
                      inL, inR, fastL, fastR);
            check ("chorus DEPTH opens stereo (0 depth stays mono)",
                   maxDiff (flatL, flatR) < 1.0e-6f && maxDiff (wideL, wideR) > 0.005f
                       && maxDiff (wideL, flatL) > 0.005f,
                   "depth 0 L/R=" + juce::String (maxDiff (flatL, flatR), 7)
                       + ", depth 1 L/R=" + juce::String (maxDiff (wideL, wideR), 5));
            check ("chorus RATE changes the modulation speed",
                   allFinite (fastL) && maxDiff (fastL, wideL) > 0.01f,
                   "max diff slow/fast=" + juce::String (maxDiff (fastL, wideL), 5));
        }

        {
            std::vector<float> impL ((size_t) total, 0.0f), impR ((size_t) total, 0.0f);
            impL[0] = 0.5f;
            impR[0] = 0.5f;
            std::vector<float> echoL, echoR;
            auto fxStorage = makeFx();
            auto& fx = *fxStorage;
            renderFx (fx, settingsFor (false, 0.07f, 0.75f, 0.30f, true, 0.23809524f, 0.40f, 0.544f, 0.80f),
                      impL, impR, echoL, echoR);

            const int leftIndex = (int) std::llround (0.26 * sr);
            const int rightIndex = (int) std::llround (0.32 * sr);
            float leftPeak = 0.0f;
            float rightPeak = 0.0f;

            for (int d = -3; d <= 3; ++d)
            {
                if (leftIndex + d >= 0 && leftIndex + d < total)
                    leftPeak = std::max (leftPeak, std::abs (echoL[(size_t) (leftIndex + d)]));

                if (rightIndex + d >= 0 && rightIndex + d < total)
                    rightPeak = std::max (rightPeak, std::abs (echoR[(size_t) (rightIndex + d)]));
            }

            const float dryAtZero = std::abs (echoL[0] - 0.5f) + std::abs (echoR[0] - 0.5f);
            const float crossLeft = std::abs (echoL[(size_t) rightIndex]);
            const float crossRight = std::abs (echoR[(size_t) leftIndex]);
            check ("delay default echoes at 260 ms left / 320 ms right",
                   allFinite (echoL) && allFinite (echoR) && dryAtZero < 1.0e-4f
                       && leftPeak > 0.20f && rightPeak > 0.20f
                       && crossLeft < 0.01f && crossRight < 0.01f,
                   "dry diff=" + juce::String (dryAtZero, 6)
                       + ", L echo=" + juce::String (leftPeak, 3)
                       + ", R echo=" + juce::String (rightPeak, 3));

            fx.reset();
            std::vector<float> zero ((size_t) block, 0.0f), outL ((size_t) block), outR ((size_t) block);
            fx.process (settingsFor (true, 0.07f, 0.75f, 0.30f, true, 0.238f, 0.40f, 0.544f, 0.20f),
                        zero.data(), zero.data(), block);
            outL = zero;
            outR = zero;
            fx.process (settingsFor (true, 0.07f, 0.75f, 0.30f, true, 0.238f, 0.40f, 0.544f, 0.20f),
                        outL.data(), outR.data(), block);
            check ("reset drops chorus/delay tails",
                   maxDiff (outL, zero) < 1.0e-6f && maxDiff (outR, zero) < 1.0e-6f,
                   "max residual=" + juce::String (std::max (maxDiff (outL, zero), maxDiff (outR, zero)), 6));
        }

        {
            std::vector<float> impL ((size_t) total, 0.0f), impR ((size_t) total, 0.0f);
            impL[0] = 0.5f;
            impR[0] = 0.5f;

            auto peakNear = [&] (const std::vector<float>& x, double seconds, int radius)
            {
                const int index = (int) std::llround (seconds * sr);
                float peak = 0.0f;

                for (int d = -radius; d <= radius; ++d)
                {
                    const int at = index + d;

                    if (at >= 0 && at < (int) x.size())
                        peak = std::max (peak, std::abs (x[(size_t) at]));
                }

                return peak;
            };

            std::vector<float> shortL, shortR, longL, longR, fbNoneL, fbNoneR, fbHighL, fbHighR;
            auto fxStorage = makeFx();
            auto& fx = *fxStorage;
            renderFx (fx, settingsFor (false, 0.07f, 0.75f, 0.30f, true, 0.0f, 0.0f, 0.544f, 0.80f),
                      impL, impR, shortL, shortR);
            fx.reset();
            fx.prepare (sr);
            renderFx (fx, settingsFor (false, 0.07f, 0.75f, 0.30f, true, 1.0f, 0.0f, 0.544f, 0.80f),
                      impL, impR, longL, longR);
            fx.reset();
            fx.prepare (sr);
            renderFx (fx, settingsFor (false, 0.07f, 0.75f, 0.30f, true, 0.23809524f, 0.0f, 0.544f, 0.80f),
                      impL, impR, fbNoneL, fbNoneR);
            fx.reset();
            fx.prepare (sr);
            renderFx (fx, settingsFor (false, 0.07f, 0.75f, 0.30f, true, 0.23809524f, 1.0f, 0.544f, 0.80f),
                      impL, impR, fbHighL, fbHighR);

            const float shortPeakL = peakNear (shortL, 0.060, 4);
            const float shortPeakR = peakNear (shortR, 0.120, 4);
            const float longPeakL = peakNear (longL, 0.900, 4);
            const float longPeakR = peakNear (longR, 0.960, 4);
            check ("delay TIME spans 60 ms to 900 ms (right +60 ms)",
                   allFinite (longL) && shortPeakL > 0.20f && shortPeakR > 0.20f
                       && longPeakL > 0.20f && longPeakR > 0.20f
                       && peakNear (longL, 0.260, 4) < 0.01f,
                   "60 ms L/R=" + juce::String (shortPeakL, 3) + "/" + juce::String (shortPeakR, 3)
                       + ", 900 ms L/R=" + juce::String (longPeakL, 3) + "/" + juce::String (longPeakR, 3));

            const float secondNone = peakNear (fbNoneL, 0.520, 8);
            const float secondHigh = peakNear (fbHighL, 0.520, 8);
            check ("delay FDBK controls repeat feedback",
                   allFinite (fbHighL) && secondNone < 0.005f && secondHigh > 0.05f
                       && maxDiff (fbNoneL, fbHighL) > 0.05f,
                   "2nd echo fb 0=" + juce::String (secondNone, 4)
                       + ", fb max=" + juce::String (secondHigh, 3));
        }

        {
            // Metronome sync: 1/8 at 120 BPM = 250 ms on both L and R (the
            // free-mode +60 ms right offset is dropped while synced).
            std::vector<float> impL ((size_t) total, 0.0f), impR ((size_t) total, 0.0f);
            impL[0] = 0.5f;
            impR[0] = 0.5f;

            auto renderSync = [&] (int division, float bpm, float freeTimeNorm,
                                   std::vector<float>& outL, std::vector<float>& outR)
            {
                auto fxStorage = makeFx();
                auto& fx = *fxStorage;
                auto settings = settingsFor (false, 0.07f, 0.75f, 0.30f, true,
                                             freeTimeNorm, 0.0f, 0.544f, 0.80f);
                settings.delaySync = true;
                settings.delayDivision = division;
                settings.delayBpm = bpm;
                renderFx (fx, settings, impL, impR, outL, outR);
            };

            auto peakAt = [&] (const std::vector<float>& x, double seconds, int radius)
            {
                const int index = (int) std::llround (seconds * sr);
                float peak = 0.0f;

                for (int d = -radius; d <= radius; ++d)
                {
                    const int at = index + d;

                    if (at >= 0 && at < (int) x.size())
                        peak = std::max (peak, std::abs (x[(size_t) at]));
                }

                return peak;
            };

            std::vector<float> eighthL, eighthR, quarterL, quarterR, slowL, slowR;
            renderSync (3, 120.0f, 0.9f, eighthL, eighthR);
            renderSync (6, 120.0f, 0.9f, quarterL, quarterR);
            renderSync (3, 60.0f, 0.9f, slowL, slowR);

            const float eighthLPeak = peakAt (eighthL, 0.250, 4);
            const float eighthRPeak = peakAt (eighthR, 0.250, 4);
            const bool noFreeRight = peakAt (eighthR, 0.310, 4) < 0.005f
                                     && peakAt (eighthL, 0.250, 4) > 0.20f;
            const float quarterLPeak = peakAt (quarterL, 0.500, 4);
            const float quarterRPeak = peakAt (quarterR, 0.500, 4);
            const float slowLPeak = peakAt (slowL, 0.500, 4);
            const float slowRPeak = peakAt (slowR, 0.500, 4);

            check ("delay SYNC locks 1/8 to 250 ms L/R at 120 BPM",
                   allFinite (eighthL) && allFinite (eighthR)
                       && eighthLPeak > 0.20f && eighthRPeak > 0.20f && noFreeRight,
                   "250ms L/R=" + juce::String (eighthLPeak, 3) + "/" + juce::String (eighthRPeak, 3)
                       + ", 310ms R=" + juce::String (peakAt (eighthR, 0.310, 4), 4));

            check ("delay SYNC quarter at 120 BPM = 500 ms and 1/8 at 60 BPM = 500 ms",
                   quarterLPeak > 0.20f && quarterRPeak > 0.20f
                       && slowLPeak > 0.20f && slowRPeak > 0.20f,
                   "120 quarter L/R=" + juce::String (quarterLPeak, 3) + "/"
                       + juce::String (quarterRPeak, 3)
                       + ", 60 eighth L/R=" + juce::String (slowLPeak, 3) + "/"
                       + juce::String (slowRPeak, 3));

            check ("delay sync time helper maps divisions/BPM",
                   std::abs (tr256::delaySyncTimeMsFor (3, 120.0f) - 250.0f) < 0.01f
                       && std::abs (tr256::delaySyncTimeMsFor (6, 120.0f) - 500.0f) < 0.01f
                       && std::abs (tr256::delaySyncTimeMsFor (3, 60.0f) - 500.0f) < 0.01f,
                   "1/8@120=" + juce::String (tr256::delaySyncTimeMsFor (3, 120.0f), 2)
                       + ", 1/4@120=" + juce::String (tr256::delaySyncTimeMsFor (6, 120.0f), 2)
                       + ", 1/8@60=" + juce::String (tr256::delaySyncTimeMsFor (3, 60.0f), 2));
        }

        {
            // 6 kHz sine through delay only: feedback TONE low-pass 0.8 kHz
            // damps the repeats strongly compared to the 8 kHz setting.
            std::vector<float> hiL ((size_t) total), hiR ((size_t) total);

            for (int i = 0; i < total; ++i)
            {
                const float v = 0.15f * (float) std::sin (2.0 * juce::MathConstants<double>::pi
                                                          * 6000.0 * (double) i / sr);
                hiL[(size_t) i] = v;
                hiR[(size_t) i] = v;
            }

            std::vector<float> darkL, darkR, brightL, brightR;
            auto fxStorage = makeFx();
            auto& fx = *fxStorage;
            renderFx (fx, settingsFor (false, 0.07f, 0.75f, 0.30f, true, 0.1f, 0.80f, 0.0f, 0.80f),
                      hiL, hiR, darkL, darkR);
            fx.reset();
            fx.prepare (sr);
            renderFx (fx, settingsFor (false, 0.07f, 0.75f, 0.30f, true, 0.1f, 0.80f, 1.0f, 0.80f),
                      hiL, hiR, brightL, brightR);

            const float darkRms = rms (darkL, 0.6);
            const float brightRms = rms (brightL, 0.6);
            check ("delay TONE darkens / brightens the feedback repeats",
                   allFinite (brightL) && brightRms > darkRms * 1.05f
                       && maxDiff (brightL, darkL) > 0.02f,
                   "rms tone 0=" + juce::String (darkRms, 4)
                       + ", tone 1=" + juce::String (brightRms, 4));
        }

        {
            std::vector<float> bothL, bothR;
            auto fxStorage = makeFx();
            auto& fx = *fxStorage;
            renderFx (fx, baseFx, inL, inR, bothL, bothR);
            check ("default chorus+delay mixes are finite and stereo",
                   allFinite (bothL) && allFinite (bothR) && maxDiff (bothL, bothR) > 0.005f
                       && peakOf (bothL) < 2.0f,
                   "L/R diff=" + juce::String (maxDiff (bothL, bothR), 5)
                       + ", peak=" + juce::String (peakOf (bothL), 3));
        }
    }

    report << "\nOVERALL: " << (allOk ? "OK" : "FAIL") << "\n";
    return report;
}

/** Offline check of the disk-streaming recorder and memory-mapped playback:
    stream two tracks (one with leading silence), verify WAV content, mapped
    read-back, copy-on-write on edit, clone sharing and cancel cleanup. */
juce::String runRecordingSelfTest()
{
    juce::String report;
    bool allOk = true;

    auto check = [&] (const juce::String& name, bool ok, const juce::String& detail = {})
    {
        report << (ok ? "PASS  " : "FAIL  ") << name;

        if (detail.isNotEmpty())
            report << "  (" << detail << ")";

        report << "\n";
        allOk = allOk && ok;
    };

    const double sr = 48000.0;
    constexpr int totalFrames = 12000;
    constexpr int leadingFrames = 137;
    const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("tr256-recording-selftest-"
                                         + juce::String::toHexString (juce::Time::currentTimeMillis()));
    root.deleteRecursively();
    root.createDirectory();

    std::vector<float> left (totalFrames), right (totalFrames);

    for (int i = 0; i < totalFrames; ++i)
    {
        left[(size_t) i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 440.0 * i / sr);
        right[(size_t) i] = 0.25f * (float) std::cos (2.0 * 3.141592653589793 * 330.0 * i / sr);
    }

    const auto dest0 = root.getChildFile ("Pista 1.wav");
    const auto dest1 = root.getChildFile ("Pista 2 camada 2.wav");

    std::vector<tr256::StreamingRecorder::Target> targets;
    targets.push_back ({ 0, 0, dest0, leadingFrames });
    targets.push_back ({ 1, 2, dest1, 0 });

    std::vector<tr256::StreamingRecorder::Result> results;
    juce::String error;
    bool pushOk = true;

    {
        tr256::StreamingRecorder recorder (sr, targets);
        check ("start writer thread", recorder.start (error), error);

        for (int pos = 0; pos < totalFrames; pos += 257)
        {
            const int count = juce::jmin (257, totalFrames - pos);

            if (! recorder.pushBlock (0, left.data() + pos, right.data() + pos, count))
                pushOk = false;

            if (! recorder.pushBlock (1, left.data() + pos, right.data() + pos, count))
                pushOk = false;
        }

        const bool finishOk = recorder.finish (results, error);
        check ("push blocks without overflow", pushOk && ! recorder.hasOverflow());
        check ("finish drains and closes WAVs", finishOk && error.isEmpty(), error);
        check ("two results", (int) results.size() == 2);
    }

    if (results.size() == 2)
    {
        const auto& r0 = results[0];
        const auto& r1 = results[1];
        check ("captured frame counts", r0.capturedFrames == totalFrames && r1.capturedFrames == totalFrames,
               juce::String (r0.capturedFrames) + "/" + juce::String (r1.capturedFrames));
        check ("temporary WAVs exist", r0.tempFile.existsAsFile() && r1.tempFile.existsAsFile());

        const bool moved0 = r0.tempFile.moveFileTo (dest0);
        const bool moved1 = r1.tempFile.moveFileTo (dest1);
        check ("publish WAVs", moved0 && moved1);

        tr256::TrackAudio mapped0;
        tr256::TrackAudio mapped1;
        juce::String loadError;
        const bool loaded0 = mapped0.loadWav (dest0, sr, loadError);
        const bool loaded1 = mapped1.loadWav (dest1, sr, loadError);
        check ("load mapped base layer", loaded0 && mapped0.isFileBacked(),
               "error=" + loadError + " len=" + juce::String (mapped0.getLengthSamples()));
        check ("load mapped extra layer", loaded1 && mapped1.isFileBacked(),
               "error=" + loadError + " len=" + juce::String (mapped1.getLengthSamples()));
        check ("mapped lengths include leading silence",
               mapped0.getLengthSamples() == totalFrames + leadingFrames
                   && mapped1.getLengthSamples() == totalFrames);

        std::vector<float> outL (totalFrames), outR (totalFrames);
        mapped1.readBlock (0, outL.data(), outR.data(), totalFrames);
        float maxDiff = 0.0f;

        for (int i = 0; i < totalFrames; ++i)
        {
            maxDiff = juce::jmax (maxDiff, std::abs (outL[(size_t) i] - left[(size_t) i]));
            maxDiff = juce::jmax (maxDiff, std::abs (outR[(size_t) i] - right[(size_t) i]));
        }

        check ("mapped 24-bit read matches input", maxDiff < 2.0e-5f,
               "maxDiff=" + juce::String (maxDiff, 8));

        std::vector<float> preL (leadingFrames), preR (leadingFrames);
        mapped0.readBlock (0, preL.data(), preR.data(), leadingFrames);
        float preMax = 0.0f;

        for (int i = 0; i < leadingFrames; ++i)
            preMax = juce::jmax (preMax, std::abs (preL[(size_t) i]), std::abs (preR[(size_t) i]));

        check ("base leading silence is zero", preMax == 0.0f);
        mapped0.readBlock (leadingFrames, outL.data(), outR.data(), 1024);
        check ("base audio starts after leading silence",
               std::abs (outL[0] - left[0]) < 2.0e-5f);

        auto sharedClone = mapped1.clone();
        check ("clone of mapped audio shares file backing",
               sharedClone != nullptr && sharedClone->isFileBacked()
                   && sharedClone->getLengthSamples() == mapped1.getLengthSamples());

        auto edited = mapped1.clone();
        edited->clearRange (1000, 1200);

        std::vector<float> editedL (256), editedR (256);
        edited->readBlock (1000, editedL.data(), editedR.data(), 200);
        float editedMax = 0.0f;

        for (int i = 0; i < 200; ++i)
            editedMax = juce::jmax (editedMax, std::abs (editedL[(size_t) i]), std::abs (editedR[(size_t) i]));

        check ("edit materializes copy-on-write",
               ! edited->isFileBacked() && editedMax == 0.0f);

        mapped1.readBlock (1000, editedL.data(), editedR.data(), 200);
        float originalDiff = 0.0f;

        for (int i = 0; i < 200; ++i)
            originalDiff = juce::jmax (originalDiff, std::abs (editedL[(size_t) i] - left[1000 + i]));

        check ("editing clone leaves mapped original intact", originalDiff < 2.0e-5f);
    }

    const auto cancelDest = root.getChildFile ("cancel.wav");
    const auto cancelTemp = root.getChildFile ("cancel.wav.recording");
    {
        tr256::StreamingRecorder cancelled (sr, { { 0, 0, cancelDest, 0 } });
        juce::String cancelError;
        const bool started = cancelled.start (cancelError);
        cancelled.pushBlock (0, left.data(), right.data(), 512);
        cancelled.cancel();
        check ("cancel removes temporary WAV",
               started && !cancelDest.existsAsFile() && !cancelTemp.existsAsFile(),
               cancelError);
    }

    root.deleteRecursively();
    report << "\nOVERALL: " << (allOk ? "OK" : "FAIL") << "\n";
    return report;
}

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <dwmapi.h>

/** Paints the native Windows title bar dark gray for the dark Analog_01
    skin (using DWM caption/text/border colours on Windows 11 and the
    immersive dark-mode fallback on Windows 10), restoring the default bar
    for the Light skin. */
void applyNativeTitleBarTheme (juce::ComponentPeer* peer, bool dark)
{
    if (peer == nullptr)
        return;

    auto* hwnd = reinterpret_cast<HWND> (peer->getNativeHandle());

    if (hwnd == nullptr)
        return;

    constexpr DWORD useImmersiveDarkMode = 20;
    constexpr DWORD useImmersiveDarkModeLegacy = 19;
    constexpr DWORD borderColor = 34;
    constexpr DWORD captionColor = 35;
    constexpr DWORD textColor = 36;
    constexpr COLORREF colorDefault = 0xFFFFFFFFu;
    constexpr COLORREF colorDarkGray = 0x00303030u; // RGB(48, 48, 48)
    constexpr COLORREF colorWhite = 0x00FFFFFFu;

    const BOOL darkMode = dark ? TRUE : FALSE;

    if (FAILED (DwmSetWindowAttribute (hwnd, useImmersiveDarkMode, &darkMode, sizeof (darkMode))))
        DwmSetWindowAttribute (hwnd, useImmersiveDarkModeLegacy, &darkMode, sizeof (darkMode));

    const COLORREF caption = dark ? colorDarkGray : colorDefault;
    const COLORREF text = dark ? colorWhite : colorDefault;
    const COLORREF border = dark ? colorDarkGray : colorDefault;

    const HRESULT captionResult = DwmSetWindowAttribute (hwnd, captionColor, &caption, sizeof (caption));
    DwmSetWindowAttribute (hwnd, textColor, &text, sizeof (text));
    const HRESULT borderResult = DwmSetWindowAttribute (hwnd, borderColor, &border, sizeof (border));

    if (SUCCEEDED (captionResult) || SUCCEEDED (borderResult))
        SetWindowPos (hwnd, nullptr, 0, 0, 0, 0,
                      SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

/** Brings the freshly created main window to the foreground even when the
    process was started by a background shell/launcher: JUCE shows top-level
    windows with SW_SHOWNA and only calls BringWindowToTop, which honours the
    Windows foreground lock and can leave TR-256 behind the current window.
    Attaching to the foreground thread's input queue lets SetForegroundWindow
    and SetFocus activate the new window once on startup. */
void forceWindowToForeground (HWND hwnd)
{
    if (hwnd == nullptr)
        return;

    const HWND foreground = GetForegroundWindow();
    const DWORD foregroundThread = foreground != nullptr
                                       ? GetWindowThreadProcessId (foreground, nullptr)
                                       : 0;
    const DWORD currentThread = GetCurrentThreadId();
    const bool attach = foregroundThread != 0 && foregroundThread != currentThread;

    if (attach)
        AttachThreadInput (foregroundThread, currentThread, TRUE);

    if (IsIconic (hwnd))
        ShowWindow (hwnd, SW_RESTORE);
    else
        ShowWindow (hwnd, SW_SHOW);

    SetWindowPos (hwnd, HWND_TOP, 0, 0, 0, 0,
                  SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    BringWindowToTop (hwnd);
    SetForegroundWindow (hwnd);
    SetActiveWindow (hwnd);
    SetFocus (hwnd);

    if (attach)
        AttachThreadInput (foregroundThread, currentThread, FALSE);
}
#endif

class MainWindow final : public juce::DocumentWindow
{
public:
    explicit MainWindow (const juce::String& title,
                         const juce::File& startupProjectFolder = juce::File())
        : juce::DocumentWindow (title, tr256::theme::colours::windowBackground,
                                juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);

        auto* content = new tr256::MainComponent (tr256::MainComponent::Mode::live, startupProjectFolder);
        setContentOwned (content, true);
        content->onContentAspectChanged = [this] { updateWindowForContentAspect(); };

        if (const auto icon = loadAppIcon(); icon.isValid())
            setIcon (icon);

        setResizable (true, false);
        setResizeLimits (1024, 608, 3840, 2279);
        updateConstrainerAspect();

        int frameW = 0;
        int frameH = 0;

        if (auto* peer = getPeer())
        {
            if (const auto frame = peer->getFrameSizeIfPresent())
            {
                frameW = frame->getLeftAndRight();
                frameH = frame->getTopAndBottom();
            }
        }

        // Logical canvas: 1820 x 1080 (the full Blender 3D background image;
        // its baked header bar carries the command toolbar). Opens at scale 0.8
        // (1456 x 864 content).
        constexpr double canvasW = (double) tr256::MainComponent::canvasWidth;
        constexpr double canvasH = (double) tr256::MainComponent::canvasHeight;
        double scale = 0.8;

        if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto workArea = display->userBounds.toNearestInt();
            const double maxContentW = (double) workArea.getWidth() - 48.0 - (double) frameW;
            const double maxContentH = (double) workArea.getHeight() - 48.0 - (double) frameH;
            scale = juce::jmin (scale, maxContentW / canvasW, maxContentH / canvasH);
            scale = juce::jmax (scale, 0.4);

            const int contentW = (int) std::lround (canvasW * scale);
            const int contentH = (int) std::lround (canvasH * scale);
            setBounds (workArea.withSizeKeepingCentre (contentW + frameW, contentH + frameH));
        }
        else
        {
            centreWithSize ((int) std::lround (canvasW * scale) + frameW,
                            (int) std::lround (canvasH * scale) + frameH);
        }

        setVisible (true);
        updateTitleBarTheme();

        // Opening the app should bring it to the front instead of leaving it
        // behind the shell/editor window that launched it.
        toFront (true);

       #if JUCE_WINDOWS
        if (auto* peer = getPeer())
            forceWindowToForeground (reinterpret_cast<HWND> (peer->getNativeHandle()));
       #endif

        if (auto* rootContent = getContentComponent())
            rootContent->grabKeyboardFocus();
    }

    void resized() override
    {
        juce::DocumentWindow::resized();
        updateConstrainerAspect();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

    void activeWindowStatusChanged() override
    {
        juce::DocumentWindow::activeWindowStatusChanged();

        if (! isActiveWindow())
            return;

        auto* content = getContentComponent();

        if (content == nullptr)
            return;

        // Returning to the window via Alt+Tab, the taskbar or a native title
        // bar click must restore keyboard focus without an extra click inside
        // the console: unless a modal dialog is blocking this window, put the
        // focus back on the main component and dismiss any side-panel editor.
        juce::Component::SafePointer<juce::Component> safeContent (content);
        juce::MessageManager::callAsync ([safeContent]() mutable
        {
            if (safeContent == nullptr || ! safeContent->isShowing())
                return;

            if (safeContent->isCurrentlyBlockedByAnotherModalComponent())
                return;

            if (juce::Component::getCurrentlyFocusedComponent() == safeContent)
                return;

            safeContent->grabKeyboardFocus();
        });
    }

private:
    void updateTitleBarTheme()
    {
       #if JUCE_WINDOWS
        if (auto* peer = getPeer())
            applyNativeTitleBarTheme (peer, tr256::skin3d::isDark());
       #endif
    }

    void getFrameSize (int& frameW, int& frameH) const
    {
        frameW = 0;
        frameH = 0;

        if (auto* peer = getPeer())
        {
            if (const auto frame = peer->getFrameSizeIfPresent())
            {
                frameW = frame->getLeftAndRight();
                frameH = frame->getTopAndBottom();
            }
        }
    }

    void updateConstrainerAspect()
    {
        auto* content = dynamic_cast<tr256::MainComponent*> (getContentComponent());
        auto* boundsConstrainer = getConstrainer();

        if (content == nullptr || boundsConstrainer == nullptr)
            return;

        const double contentAspect = content->getPreferredAspectRatio();
        const double referenceContentHeight = content->getHeight() > 0 ? (double) content->getHeight() : 864.0;
        const double referenceContentWidth = referenceContentHeight * contentAspect;

        int frameWidth = 0;
        int frameHeight = 0;
        getFrameSize (frameWidth, frameHeight);

        boundsConstrainer->setFixedAspectRatio ((referenceContentWidth + (double) frameWidth)
                                                / (referenceContentHeight + (double) frameHeight));
    }

    /** Grows/shrinks the window horizontally when a side panel is toggled,
        keeping the same scale and re-centering the window on its display work
        area (instead of only extending to the right of the main console). */
    void updateWindowForContentAspect()
    {
        auto* content = dynamic_cast<tr256::MainComponent*> (getContentComponent());

        if (content == nullptr)
            return;

        int frameW = 0;
        int frameH = 0;
        getFrameSize (frameW, frameH);

        const double aspect = content->getPreferredAspectRatio();
        double contentH = content->getHeight() > 0 ? (double) content->getHeight() : 864.0;
        double contentW = contentH * aspect;

        auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getBounds());

        if (display == nullptr)
            display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();

        if (display != nullptr)
        {
            const auto workArea = display->userBounds.toNearestInt();
            const double maxContentW = juce::jmax (1.0, (double) workArea.getWidth() - 48.0 - (double) frameW);
            const double maxContentH = juce::jmax (1.0, (double) workArea.getHeight() - 48.0 - (double) frameH);
            const double fit = juce::jmin (1.0, maxContentW / contentW, maxContentH / contentH);
            contentW *= fit;
            contentH *= fit;
        }

        const int newClientW = (int) std::lround (contentW);
        const int newClientH = (int) std::lround (contentH);
        auto bounds = getBounds().withSize (newClientW, newClientH);

        if (display != nullptr)
        {
            const auto workArea = display->userBounds.toNearestInt();
            bounds.setCentre (workArea.getCentre());
            bounds.setX (juce::jlimit (workArea.getX(),
                                       juce::jmax (workArea.getX(), workArea.getRight() - bounds.getWidth()),
                                       bounds.getX()));
            bounds.setY (juce::jlimit (workArea.getY(),
                                       juce::jmax (workArea.getY(), workArea.getBottom() - bounds.getHeight()),
                                       bounds.getY()));
        }

        // Must update the constrainer before moving the native window: JUCE
        // applies the current fixed aspect ratio to WM_WINDOWPOSCHANGING.
        updateConstrainerAspect();
        setBounds (bounds);
        updateConstrainerAspect();
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class TR256Application final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return tr256::app::name; }
    const juce::String getApplicationVersion() override { return tr256::app::version; }
    // Single-instance by default; --allow-multiple lets automated tests and
    // offline selftests run beside a user instance without stealing its lock.
    bool moreThanOneInstanceAllowed() override
    {
        return getCommandLineParameterArray().contains ("--allow-multiple");
    }

    void initialise (const juce::String&) override
    {
        const auto arguments = getCommandLineParameterArray();
        const bool skinFromCommandLine = applySkinArgument (arguments);

        if (arguments.contains ("--metronome-selftest"))
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile ("metronome-selftest.txt");
            file.replaceWithText (runMetronomeSelfTest());
            quit();
            return;
        }

        if (arguments.contains ("--piano-selftest"))
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile ("piano-selftest.txt");
            file.replaceWithText (runPianoSelfTest());
            quit();
            return;
        }

        if (arguments.contains ("--sampled-selftest"))
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile ("sampled-selftest.txt");
            file.replaceWithText (runSampledSelfTest());
            quit();
            return;
        }

        if (arguments.contains ("--drums-selftest"))
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile ("drums-selftest.txt");
            file.replaceWithText (runDrumsSelfTest());
            quit();
            return;
        }

        if (arguments.contains ("--clips-selftest"))
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile ("clips-selftest.txt");
            file.replaceWithText (runClipsSelfTest());
            quit();
            return;
        }

        if (arguments.contains ("--amp-selftest"))
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile ("amp-selftest.txt");
            file.replaceWithText (runAmpSelfTest());
            quit();
            return;
        }

        if (arguments.contains ("--recording-selftest"))
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile ("recording-selftest.txt");
            file.replaceWithText (runRecordingSelfTest());
            quit();
            return;
        }

        if (arguments.contains ("--tuner-selftest"))
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile ("tuner-selftest.txt");
            file.replaceWithText (runTunerSelfTest());
            quit();
            return;
        }

        const int previewFlag = arguments.indexOf ("--render-preview");

        if (previewFlag >= 0)
        {
            renderPreview (arguments, previewFlag);
            quit();
            return;
        }

        // Optional: --project-folder <pasta> opens that project for this
        // session only (the remembered last project is left untouched).
        juce::File startupProjectFolder;
        const int folderFlag = arguments.indexOf ("--project-folder");

        if (folderFlag >= 0 && folderFlag + 1 < arguments.size()
            && ! arguments[folderFlag + 1].startsWith ("--"))
        {
            const auto folderArgument = arguments[folderFlag + 1];
            juce::File folder = juce::File::isAbsolutePath (folderArgument)
                                    ? juce::File (folderArgument)
                                    : juce::File::getCurrentWorkingDirectory().getChildFile (folderArgument);

            startupProjectFolder = folder.getFullPathName();
        }

        // Live startup: restore the last skin chosen in SETTINGS
        // unless an explicit --skin argument overrides it for this session.
        if (! skinFromCommandLine)
            tr256::skin3d::setActiveSkin (tr256::skin3d::readPersistedSkin());

        mainWindow = std::make_unique<MainWindow> ("TR-256 - 12-track tape recorder", startupProjectFolder);
    }

    void shutdown() override
    {
        mainWindow.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

    void anotherInstanceStarted (const juce::String&) override {}

private:
    static void renderPreview (const juce::StringArray& arguments, int flagIndex)
    {
        // Load the active skin's optional colors.json for the offline preview.
        tr256::skin3d::setActiveSkin (tr256::skin3d::activeSkin());

        auto destination = juce::File::getCurrentWorkingDirectory().getChildFile ("preview.png");

        if (flagIndex + 1 < arguments.size() && ! arguments[flagIndex + 1].startsWith ("--"))
            destination = juce::File::getCurrentWorkingDirectory()
                              .getChildFile (arguments[flagIndex + 1]);

        int width = tr256::MainComponent::canvasWidth;
        int height = tr256::MainComponent::canvasHeight;

        if (flagIndex + 3 < arguments.size())
        {
            const int requestedWidth = arguments[flagIndex + 2].getIntValue();
            const int requestedHeight = arguments[flagIndex + 3].getIntValue();

            if (requestedWidth >= 800 && requestedHeight >= 500)
            {
                width = requestedWidth;
                height = requestedHeight;
            }
        }

        tr256::MainComponent component (tr256::MainComponent::Mode::preview);
        component.setSize (width, height);
        component.preparePreviewSnapshot();

        const auto image = component.createComponentSnapshot (component.getLocalBounds(), true, 1.0f);

        destination.getParentDirectory().createDirectory();
        destination.deleteFile();

        if (auto stream = destination.createOutputStream())
        {
            juce::PNGImageFormat png;
            png.writeImageToStream (image, *stream);
            stream->flush();
        }
    }

    std::unique_ptr<MainWindow> mainWindow;
};

} // namespace

START_JUCE_APPLICATION (TR256Application)
