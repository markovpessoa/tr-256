#include <algorithm>
#include <cmath>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include <SeisData.h>

#include "AppInfo.h"
#include "Audio/Metronome.h"
#include "Audio/SampledInstrument.h"
#include "Audio/VirtualPiano.h"
#include "MainComponent.h"
#include "UI/Theme.h"

namespace
{

juce::Image loadAppIcon()
{
    juce::MemoryInputStream stream (seis::assets::seisicon_png,
                                    (size_t) seis::assets::seisicon_pngSize, false);
    juce::PNGImageFormat png;
    return png.decodeImage (stream);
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
    report << "Seis metronome self-test (sr=" << sr << ")\n";

    for (const auto& sc : scenarios)
    {
        const auto totalFrames = (int) std::llround (sc.seconds * sr);
        const auto startSample = (juce::int64) std::llround (sc.startSeconds * sr);
        std::vector<float> left ((size_t) totalFrames, 0.0f);
        std::vector<float> right ((size_t) totalFrames, 0.0f);

        seis::Metronome metro;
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

        seis::VirtualPiano piano;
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
    report << "Seis virtual piano self-test (sr=" << sr << ", block=" << block << ")\n";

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

    seis::SampledInstrument piano (24, 0.46f, 0.60f, 0.20f, 0.0015f, false);
    seis::SampledInstrument bass (12, 0.45f, 1.10f, 0.25f, 0.0020f, true);
    const bool pianoLoaded = piano.loadFromPackedMemory (seis::assets::piano_pack,
                                                          (size_t) seis::assets::piano_packSize);
    const bool bassLoaded = bass.loadFromPackedMemory (seis::assets::bass_pack,
                                                        (size_t) seis::assets::bass_packSize);

    auto render = [&] (seis::SampledInstrument& instrument, double seconds, EventList events,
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
    report << "Seis sampled instruments self-test (sr=" << sr << ", block=" << block << ")\n";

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

class MainWindow final : public juce::DocumentWindow
{
public:
    explicit MainWindow (const juce::String& title,
                         const juce::File& startupProjectFolder = juce::File())
        : juce::DocumentWindow (title, seis::theme::colours::windowBackground,
                                juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);

        auto* content = new seis::MainComponent (seis::MainComponent::Mode::live, startupProjectFolder);
        setContentOwned (content, true);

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
        constexpr double canvasW = (double) seis::MainComponent::canvasWidth;
        constexpr double canvasH = (double) seis::MainComponent::canvasHeight;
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

private:
    void updateConstrainerAspect()
    {
        auto* content = dynamic_cast<seis::MainComponent*> (getContentComponent());
        auto* boundsConstrainer = getConstrainer();

        if (content == nullptr || boundsConstrainer == nullptr)
            return;

        const double contentAspect = content->getPreferredAspectRatio();
        const double referenceHeight = getHeight() > 0 ? (double) getHeight() : 864.0;
        const double referenceWidth = referenceHeight * contentAspect;

        double frameWidth = 0.0;
        double frameHeight = 0.0;

        if (auto* peer = getPeer())
        {
            if (const auto frame = peer->getFrameSizeIfPresent())
            {
                frameWidth = (double) frame->getLeftAndRight();
                frameHeight = (double) frame->getTopAndBottom();
            }
        }

        boundsConstrainer->setFixedAspectRatio ((referenceWidth + frameWidth)
                                                / (referenceHeight + frameHeight));
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class SeisApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return seis::app::name; }
    const juce::String getApplicationVersion() override { return seis::app::version; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise (const juce::String&) override
    {
        const auto arguments = getCommandLineParameterArray();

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

        mainWindow = std::make_unique<MainWindow> ("Seis - 6-track tape recorder", startupProjectFolder);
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
        auto destination = juce::File::getCurrentWorkingDirectory().getChildFile ("preview.png");

        if (flagIndex + 1 < arguments.size() && ! arguments[flagIndex + 1].startsWith ("--"))
            destination = juce::File::getCurrentWorkingDirectory()
                              .getChildFile (arguments[flagIndex + 1]);

        int width = seis::MainComponent::canvasWidth;
        int height = seis::MainComponent::canvasHeight;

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

        seis::MainComponent component (seis::MainComponent::Mode::preview);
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

START_JUCE_APPLICATION (SeisApplication)
