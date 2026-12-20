#include <algorithm>
#include <cmath>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include <SeisData.h>

#include "AppInfo.h"
#include "Audio/Metronome.h"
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
