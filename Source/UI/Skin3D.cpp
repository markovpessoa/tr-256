#include "Skin3D.h"

#include <array>
#include <cmath>
#include <deque>
#include <unordered_map>

#include <SeisData.h>
#include <SeisDataSsl.h>
#include <SeisDataTeste.h>

#include "../Audio/ProjectState.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

namespace seis::skin3d
{

namespace
{
    Skin currentSkin = Skin::light;
    int assetGeneration = 0;

    int skinIndex (Skin skin) noexcept
    {
        switch (skin)
        {
            case Skin::ssl:  return 1;
            case Skin::test: return 2;
            case Skin::light:
            default:         return 0;
        }
    }

    juce::Image decodePng (const void* data, size_t size)
    {
        juce::MemoryInputStream stream (data, size, false);
        juce::PNGImageFormat png;
        return png.decodeImage (stream);
    }

    juce::Image decodeImageFile (const juce::File& file)
    {
        if (! file.existsAsFile())
            return {};

        juce::MemoryBlock block;

        if (! file.loadFileAsData (block))
            return {};

        return decodePng (block.getData(), block.getSize());
    }

    /** Optional external override folder next to the executable (or cwd):
        skins/light, skins/ssl, skins/teste. Missing files fall back to the
        embedded artwork. */
    juce::File externalSkinDirectory (Skin skin)
    {
        const char* folder = skin == Skin::ssl ? "ssl"
                                              : (skin == Skin::test ? "teste" : "light");
        const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                                .getParentDirectory();
        auto candidate = exeDir.getChildFile ("skins").getChildFile (folder);

        if (candidate.isDirectory())
            return candidate;

        candidate = juce::File::getCurrentWorkingDirectory()
                        .getChildFile ("skins")
                        .getChildFile (folder);

        if (candidate.isDirectory())
            return candidate;

        if (skin == Skin::test)
        {
            candidate = exeDir.getChildFile ("skins").getChildFile ("test");

            if (candidate.isDirectory())
                return candidate;

            candidate = juce::File::getCurrentWorkingDirectory()
                            .getChildFile ("skins")
                            .getChildFile ("test");

            if (candidate.isDirectory())
                return candidate;
        }

        return {};
    }

    juce::File externalFaceplateFile (Skin skin)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        for (const auto* name : { "background_completo.png", "faceplate.png", "Untitled.png" })
        {
            const auto file = dir.getChildFile (name);

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::File externalFaderFile (Skin skin)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        for (const auto* relative : { "knob-fader.png", "fader.png", "Fader/Fader_0162.png" })
        {
            const auto file = dir.getChildFile (relative);

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::File externalLyricsPanelFile (Skin skin)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        for (const auto* name : { "Painel-lateral.png", "lyrics_panel.png" })
        {
            const auto file = dir.getChildFile (name);

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::File externalButtonFile (Skin skin, int iconIndex, int stateIndex)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        static const char* const iconNames[] = { "REW", "STOP", "PLAY", "PAUSE", "FFW", "REC" };
        static const char* const stateNames[] = { "inactive", "pressed", "active" };
        static const char* const lowerNames[] = { "rew", "stop", "play", "pause", "ffw", "rec" };
        const int icon = juce::jlimit (0, 5, iconIndex);
        const int state = juce::jlimit (0, 2, stateIndex);
        const auto upperName = juce::String (iconNames[icon]);
        const auto stateName = juce::String (stateNames[state]);
        auto file = dir.getChildFile (upperName)
                       .getChildFile (upperName + "_" + stateName + ".png");

        if (file.existsAsFile())
            return file;

        file = dir.getChildFile (juce::String (lowerNames[icon]) + "_" + stateName + ".png");
        return file.existsAsFile() ? file : juce::File();
    }

    juce::File externalChannelButtonFile (Skin skin, int buttonIndex, int stateIndex)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        static const char* const folderNames[] = { "rec-button", "mute-button", "solo-button" };
        static const char* const stateNames[] = { "inactive", "pressed", "active" };
        const int button = juce::jlimit (0, 2, buttonIndex);
        const int state = juce::jlimit (0, 2, stateIndex);
        const auto folder = juce::String (folderNames[button]);
        const auto stateName = juce::String (stateNames[state]);
        auto file = dir.getChildFile (folder)
                       .getChildFile (folder + "_" + stateName + ".png");

        if (file.existsAsFile())
            return file;

        file = dir.getChildFile (folder + "_" + stateName + ".png");
        return file.existsAsFile() ? file : juce::File();
    }

    juce::File externalTapeFile (Skin skin, int number)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        const auto name = juce::String::formatted ("Tape_%04d.png", number);
        auto file = dir.getChildFile ("Tape").getChildFile (name);

        if (file.existsAsFile())
            return file;

        file = dir.getChildFile ("tape").getChildFile (name);
        return file.existsAsFile() ? file : juce::File();
    }

    juce::File externalCompMeterFile (Skin skin, int frameNumber)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        const auto name = "comp-meter_" + juce::String (frameNumber).paddedLeft ('0', 4) + ".png";
        const auto file = dir.getChildFile ("comp-meter").getChildFile (name);
        return file.existsAsFile() ? file : juce::File();
    }

    juce::File findKnobFileIn (const juce::File& root, const juce::String& folderName,
                               const juce::String& fileStem, int frameNumber)
    {
        const auto fileName = fileStem + "_" + juce::String (frameNumber).paddedLeft ('0', 4) + ".png";
        auto file = root.getChildFile (folderName).getChildFile (fileName);

        if (file.existsAsFile())
            return file;

        file = root.getChildFile ("knobs").getChildFile (folderName).getChildFile (fileName);
        return file.existsAsFile() ? file : juce::File();
    }

    const char* const knobSeriesNamesSsl[9] = {
        "Knob-input", "Knob-HPF", "Knob-HIGH", "Knob-MID", "Knob-LOW",
        "Knob-COMP", "Knob-REVERB", "Knob-PAN", "Knob-Outros"
    };

    // Test export dedicated per-control knob sequences in export order
    // (CMake assigns one 100-frame RCDATA block per entry).
    const char* const knobSeriesNamesTest[17] = {
        "knob-input", "knob-HPF", "knob-eq-hi", "knob-eq-mid", "knob-eq-low",
        "knob-comp", "knob-ch-reverb", "knob-ch-pan",
        "knob-reverb-level", "knob-reverb-time", "knob-reverb-pre-delay",
        "knob-reverb-tone", "knob-master-eq-hi", "knob-master-eq-mid",
        "knob-master-eq-low", "knob-master-comp", "knob-master-sat"
    };

    int sslKnobSeriesIndex (KnobSeries series) noexcept
    {
        const int value = (int) series;
        return value >= 0 && value <= 7 ? value : 8;
    }

    int testKnobSeriesIndex (KnobSeries series) noexcept
    {
        switch (series)
        {
            case KnobSeries::input:        return 0;
            case KnobSeries::hpf:          return 1;
            case KnobSeries::high:         return 2;
            case KnobSeries::mid:          return 3;
            case KnobSeries::low:          return 4;
            case KnobSeries::comp:         return 5;
            case KnobSeries::reverb:       return 6;
            case KnobSeries::pan:          return 7;
            case KnobSeries::other:        return 0;
            case KnobSeries::reverbLevel:  return 8;
            case KnobSeries::reverbTime:   return 9;
            case KnobSeries::reverbPreDelay: return 10;
            case KnobSeries::reverbTone:   return 11;
            case KnobSeries::masterHigh:   return 12;
            case KnobSeries::masterMid:    return 13;
            case KnobSeries::masterLow:    return 14;
            case KnobSeries::masterComp:   return 15;
            case KnobSeries::masterSat:    return 16;
        }

        return 0;
    }

    juce::File externalKnobFile (Skin skin, KnobSeries series, int frameNumber)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        if (skin == Skin::test)
        {
            const auto index = testKnobSeriesIndex (series);
            const auto folder = juce::String (knobSeriesNamesTest[index]);
            auto file = findKnobFileIn (dir, folder, folder, frameNumber);

            if (file != juce::File())
                return file;

            // Legacy inner file names kept by the Test export for two master
            // series (folders were renamed to master-comp / master-eq-mid).
            if (series == KnobSeries::masterComp)
                return findKnobFileIn (dir, "knob-master-comp", "knob-master-com", frameNumber)
                           .existsAsFile()
                           ? findKnobFileIn (dir, "knob-master-comp", "knob-master-com", frameNumber)
                           : findKnobFileIn (dir, "knob-master-com", "knob-master-com", frameNumber);

            if (series == KnobSeries::masterMid)
            {
                auto legacy = findKnobFileIn (dir, "knob-master-eq-mid", "knob-rmaster-eq-mid", frameNumber);
                if (legacy == juce::File())
                    legacy = findKnobFileIn (dir, "knob-rmaster-eq-mid", "knob-rmaster-eq-mid", frameNumber);
                return legacy;
            }

            return {};
        }

        if (skin == Skin::ssl)
        {
            const auto folder = juce::String (knobSeriesNamesSsl[sslKnobSeriesIndex (series)]);
            return findKnobFileIn (dir, folder, folder, frameNumber);
        }

        return {};
    }

    constexpr int tapeFrameResourceBaseLight = 1000;
    constexpr int tapeFrameResourceBaseSsl = 2000;
    constexpr int tapeFrameResourceBaseTest = 7000;
    constexpr int tapeMaxFramesLight = 139;
    constexpr int tapeMaxFramesSsl = 139;
    constexpr int tapeMaxFramesTest = 139;
    constexpr int knobResourceBaseSsl = 3000;
    constexpr int knobResourceBaseTest = 5000;
    constexpr int knobFramesPerSeries = 100;
    constexpr int compMeterResourceBaseSsl = 4000;
    constexpr int compMeterResourceBaseTest = 6700;
    constexpr int compMeterFrames = 30;
    constexpr float compMeterFullScaleDb = 6.0f;

    juce::File knobFrameFile (KnobSeries series, int frameNumber)
    {
        const bool testSkin = activeSkin() == Skin::test;
        const auto name = juce::String (testSkin
                                            ? knobSeriesNamesTest[testKnobSeriesIndex (series)]
                                            : knobSeriesNamesSsl[sslKnobSeriesIndex (series)]);
        const auto relative = juce::File ("assets")
                                  .getChildFile (testSkin ? "ui3d-teste" : "ui3d-ssl")
                                  .getChildFile ("knobs")
                                  .getChildFile (name)
                                  .getChildFile (name + "_"
                                                 + juce::String (frameNumber).paddedLeft ('0', 4)
                                                 + ".png");
        const auto cwdFile = juce::File::getCurrentWorkingDirectory().getChildFile (relative.getFullPathName());
        if (cwdFile.existsAsFile())
            return cwdFile;

        const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        return exeDir.getChildFile (relative.getFullPathName());
    }

    juce::Image decodeKnobFrame (KnobSeries series, int frameNumber)
    {
        const auto external = externalKnobFile (activeSkin(), series, frameNumber);

        if (external != juce::File())
        {
            if (auto image = decodeImageFile (external); ! image.isNull())
                return image;
        }

       #if JUCE_WINDOWS
        const bool testSkin = activeSkin() == Skin::test;
        const auto id = (testSkin ? knobResourceBaseTest : knobResourceBaseSsl)
                        + (testSkin ? testKnobSeriesIndex (series) : sslKnobSeriesIndex (series))
                              * knobFramesPerSeries
                        + (frameNumber - 1);
        const auto module = ::GetModuleHandle (nullptr);
        const auto res = ::FindResource (module, MAKEINTRESOURCE (id), RT_RCDATA);

        if (res != nullptr)
        {
            const auto handle = ::LoadResource (module, res);
            const auto bytes = handle != nullptr ? ::LockResource (handle) : nullptr;
            const auto size = ::SizeofResource (module, res);

            if (bytes != nullptr && size > 0)
                return decodePng (bytes, (size_t) size);
        }
       #endif

        const auto file = knobFrameFile (series, frameNumber);

        if (file.existsAsFile())
        {
            juce::MemoryBlock block;

            if (file.loadFileAsData (block))
                return decodePng (block.getData(), block.getSize());
        }

        return {};
    }

    const char* skinFolderName (Skin skin) noexcept
    {
        switch (skin)
        {
            case Skin::ssl:  return "ui3d-ssl";
            case Skin::test: return "ui3d-teste";
            case Skin::light:
            default:         return "ui3d";
        }
    }

    juce::File tapeFrameFile (Skin skin, int number)
    {
        const auto name = juce::String::formatted ("Tape_%04d.png", number);
        const auto relative = juce::File ("assets").getChildFile (skinFolderName (skin))
                                                     .getChildFile ("tape")
                                                     .getChildFile (name);
        const auto cwdFile = juce::File::getCurrentWorkingDirectory().getChildFile (relative.getFullPathName());
        if (cwdFile.existsAsFile())
            return cwdFile;

        const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        return exeDir.getChildFile (relative.getFullPathName());
    }

    int tapeMaxFramesForSkin (Skin skin) noexcept
    {
        return skin == Skin::light ? tapeMaxFramesLight
                                   : (skin == Skin::ssl ? tapeMaxFramesSsl : tapeMaxFramesTest);
    }

    int tapeResourceBaseForSkin (Skin skin) noexcept
    {
        switch (skin)
        {
            case Skin::ssl:  return tapeFrameResourceBaseSsl;
            case Skin::test: return tapeFrameResourceBaseTest;
            case Skin::light:
            default:         return tapeFrameResourceBaseLight;
        }
    }

    bool hasTapeFrameResource (Skin skin, int number)
    {
       #if JUCE_WINDOWS
        if (number >= 1 && number <= tapeMaxFramesForSkin (skin))
            return ::FindResource (::GetModuleHandle (nullptr),
                                   MAKEINTRESOURCE (tapeResourceBaseForSkin (skin) + number),
                                   RT_RCDATA) != nullptr;
       #endif
        return tapeFrameFile (skin, number).existsAsFile();
    }

    juce::Image decodeTapeFrame (Skin skin, int number)
    {
        if (auto external = externalTapeFile (skin, number); external != juce::File())
        {
            if (auto image = decodeImageFile (external); ! image.isNull())
                return image;
        }

       #if JUCE_WINDOWS
        const auto id = tapeResourceBaseForSkin (skin) + number;
        const auto module = ::GetModuleHandle (nullptr);
        const auto res = ::FindResource (module, MAKEINTRESOURCE (id), RT_RCDATA);

        if (res != nullptr)
        {
            const auto handle = ::LoadResource (module, res);
            const auto bytes = handle != nullptr ? ::LockResource (handle) : nullptr;
            const auto size = ::SizeofResource (module, res);

            if (bytes != nullptr && size > 0)
                return decodePng (bytes, (size_t) size);
        }
       #endif

        const auto file = tapeFrameFile (skin, number);

        if (file.existsAsFile())
        {
            juce::MemoryBlock block;

            if (file.loadFileAsData (block))
                return decodePng (block.getData(), block.getSize());
        }

        return {};
    }

    juce::File compMeterFrameFile (int frameNumber)
    {
        const auto name = "comp-meter_" + juce::String (frameNumber).paddedLeft ('0', 4) + ".png";
        const auto relative = juce::File ("assets")
                                  .getChildFile (skinFolderName (activeSkin()))
                                  .getChildFile ("comp-meter")
                                  .getChildFile (name);
        const auto cwdFile = juce::File::getCurrentWorkingDirectory().getChildFile (relative.getFullPathName());
        if (cwdFile.existsAsFile())
            return cwdFile;

        const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        return exeDir.getChildFile (relative.getFullPathName());
    }

    juce::Image keyCompMeterFrame (const juce::Image& source)
    {
        const int w = source.getWidth();
        const int h = source.getHeight();
        juce::Image out (juce::Image::ARGB, w, h, true);

        if (source.isNull() || w <= 0 || h <= 0)
            return out;

        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                const auto c = source.getPixelAt (x, y);
                const int chroma = (int) c.getGreen() - juce::jmax ((int) c.getRed(), (int) c.getBlue());

                if (chroma >= 2)
                    out.setPixelAt (x, y, c.withAlpha ((juce::uint8) 255));
                else
                    out.setPixelAt (x, y, juce::Colours::transparentBlack);
            }
        }

        return out;
    }

    juce::Image decodeCompMeterFrame (int frameNumber)
    {
        if (auto external = externalCompMeterFile (activeSkin(), frameNumber);
            external != juce::File())
        {
            if (auto image = decodeImageFile (external); ! image.isNull())
                return image;
        }

       #if JUCE_WINDOWS
        const auto id = (activeSkin() == Skin::test ? compMeterResourceBaseTest
                                                    : compMeterResourceBaseSsl)
                        + (frameNumber - 1);
        const auto module = ::GetModuleHandle (nullptr);
        const auto res = ::FindResource (module, MAKEINTRESOURCE (id), RT_RCDATA);

        if (res != nullptr)
        {
            const auto handle = ::LoadResource (module, res);
            const auto bytes = handle != nullptr ? ::LockResource (handle) : nullptr;
            const auto size = ::SizeofResource (module, res);

            if (bytes != nullptr && size > 0)
                return decodePng (bytes, (size_t) size);
        }
       #endif

        const auto file = compMeterFrameFile (frameNumber);

        if (file.existsAsFile())
        {
            juce::MemoryBlock block;

            if (file.loadFileAsData (block))
                return decodePng (block.getData(), block.getSize());
        }

        return {};
    }

    int countTapeFramesForSkin (Skin skin)
    {
        int available = 0;

        for (int i = 1; i <= tapeMaxFramesForSkin (skin); ++i)
        {
            if (! hasTapeFrameResource (skin, i))
                break;

            available = i;
        }

        return available;
    }
}

Skin activeSkin() noexcept
{
    return currentSkin;
}

void setActiveSkin (Skin skin) noexcept
{
    currentSkin = skin;
}

const char* skinDisplayName (Skin skin) noexcept
{
    switch (skin)
    {
        case Skin::ssl:  return "SSL";
        case Skin::test: return "Test";
        case Skin::light:
        default:         return "Light";
    }
}

juce::File skinPreferenceFile()
{
    return ProjectState::appDataFolder().getChildFile ("skin.txt");
}

Skin readPersistedSkin()
{
    const auto file = skinPreferenceFile();

    if (file.existsAsFile())
    {
        const auto text = file.loadFileAsString().trim();

        if (text.equalsIgnoreCase ("ssl") || text.equalsIgnoreCase ("dark"))
            return Skin::ssl;

        if (text.equalsIgnoreCase ("teste") || text.equalsIgnoreCase ("test"))
            return Skin::test;

        if (text.equalsIgnoreCase ("light"))
            return Skin::light;
    }

    return Skin::light;
}

void persistSkin (Skin skin)
{
    const auto file = skinPreferenceFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (skin == Skin::ssl ? "ssl"
                                           : (skin == Skin::test ? "teste" : "light"));
}

void reloadExternalAssets() noexcept
{
    ++assetGeneration;
}

bool hasExternalSkinFolder (Skin skin)
{
    return externalSkinDirectory (skin) != juce::File();
}

const juce::Image& faceplate()
{
    static std::array<juce::Image, 3> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const auto skin = activeSkin();
    auto& image = images[(size_t) skinIndex (skin)];

    if (image.isNull())
    {
        if (auto external = externalFaceplateFile (skin); external != juce::File())
            image = decodeImageFile (external);

        if (image.isNull())
        {
            if (skin == Skin::ssl)
                image = decodePng (assets_ssl::faceplate_png, (size_t) assets_ssl::faceplate_pngSize);
            else if (skin == Skin::test)
                image = decodePng (assets_teste::faceplate_png, (size_t) assets_teste::faceplate_pngSize);
            else
                image = decodePng (assets::faceplate_png, (size_t) assets::faceplate_pngSize);
        }
    }

    return image;
}

const juce::Image& lyricsPanelImage()
{
    static std::array<juce::Image, 3> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const auto skin = activeSkin();
    auto& image = images[(size_t) skinIndex (skin)];

    if (image.isNull())
    {
        if (auto external = externalLyricsPanelFile (skin); external != juce::File())
            image = decodeImageFile (external);

        if (image.isNull())
        {
            if (skin == Skin::ssl)
                image = decodePng (assets_ssl::lyrics_panel_png, (size_t) assets_ssl::lyrics_panel_pngSize);
            else if (skin == Skin::test)
                image = decodePng (assets_teste::lyrics_panel_png, (size_t) assets_teste::lyrics_panel_pngSize);
            else
                image = decodePng (assets::lyrics_panel_png, (size_t) assets::lyrics_panel_pngSize);
        }
    }

    return image;
}

const juce::Image& faderCap()
{
    static std::array<juce::Image, 3> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const auto skin = activeSkin();
    auto& image = images[(size_t) skinIndex (skin)];

    if (image.isNull())
    {
        if (auto external = externalFaderFile (skin); external != juce::File())
            image = decodeImageFile (external);

        if (image.isNull())
        {
            if (skin == Skin::ssl)
                image = decodePng (assets_ssl::fader_png, (size_t) assets_ssl::fader_pngSize);
            else if (skin == Skin::test)
                image = decodePng (assets_teste::fader_png, (size_t) assets_teste::fader_pngSize);
            else
                image = decodePng (assets::fader_png, (size_t) assets::fader_pngSize);
        }
    }

    return image;
}

const juce::Image& buttonImage (ButtonIcon icon, bool pressed, bool active)
{
    static const std::array<const void*, 18> dataLight {
        assets::rew_inactive_png, assets::rew_pressed_png, assets::rew_active_png,
        assets::stop_inactive_png, assets::stop_pressed_png, assets::stop_active_png,
        assets::play_inactive_png, assets::play_pressed_png, assets::play_active_png,
        assets::pause_inactive_png, assets::pause_pressed_png, assets::pause_active_png,
        assets::ffw_inactive_png, assets::ffw_pressed_png, assets::ffw_active_png,
        assets::rec_inactive_png, assets::rec_pressed_png, assets::rec_active_png
    };
    static const std::array<size_t, 18> sizesLight {
        (size_t) assets::rew_inactive_pngSize, (size_t) assets::rew_pressed_pngSize, (size_t) assets::rew_active_pngSize,
        (size_t) assets::stop_inactive_pngSize, (size_t) assets::stop_pressed_pngSize, (size_t) assets::stop_active_pngSize,
        (size_t) assets::play_inactive_pngSize, (size_t) assets::play_pressed_pngSize, (size_t) assets::play_active_pngSize,
        (size_t) assets::pause_inactive_pngSize, (size_t) assets::pause_pressed_pngSize, (size_t) assets::pause_active_pngSize,
        (size_t) assets::ffw_inactive_pngSize, (size_t) assets::ffw_pressed_pngSize, (size_t) assets::ffw_active_pngSize,
        (size_t) assets::rec_inactive_pngSize, (size_t) assets::rec_pressed_pngSize, (size_t) assets::rec_active_pngSize
    };
    static const std::array<const void*, 18> dataSsl {
        assets_ssl::rew_inactive_png, assets_ssl::rew_pressed_png, assets_ssl::rew_active_png,
        assets_ssl::stop_inactive_png, assets_ssl::stop_pressed_png, assets_ssl::stop_active_png,
        assets_ssl::play_inactive_png, assets_ssl::play_pressed_png, assets_ssl::play_active_png,
        assets_ssl::pause_inactive_png, assets_ssl::pause_pressed_png, assets_ssl::pause_active_png,
        assets_ssl::ffw_inactive_png, assets_ssl::ffw_pressed_png, assets_ssl::ffw_active_png,
        assets_ssl::rec_inactive_png, assets_ssl::rec_pressed_png, assets_ssl::rec_active_png
    };
    static const std::array<size_t, 18> sizesSsl {
        (size_t) assets_ssl::rew_inactive_pngSize, (size_t) assets_ssl::rew_pressed_pngSize, (size_t) assets_ssl::rew_active_pngSize,
        (size_t) assets_ssl::stop_inactive_pngSize, (size_t) assets_ssl::stop_pressed_pngSize, (size_t) assets_ssl::stop_active_pngSize,
        (size_t) assets_ssl::play_inactive_pngSize, (size_t) assets_ssl::play_pressed_pngSize, (size_t) assets_ssl::play_active_pngSize,
        (size_t) assets_ssl::pause_inactive_pngSize, (size_t) assets_ssl::pause_pressed_pngSize, (size_t) assets_ssl::pause_active_pngSize,
        (size_t) assets_ssl::ffw_inactive_pngSize, (size_t) assets_ssl::ffw_pressed_pngSize, (size_t) assets_ssl::ffw_active_pngSize,
        (size_t) assets_ssl::rec_inactive_pngSize, (size_t) assets_ssl::rec_pressed_pngSize, (size_t) assets_ssl::rec_active_pngSize
    };
    static const std::array<const void*, 18> dataTest {
        assets_teste::rew_inactive_png, assets_teste::rew_pressed_png, assets_teste::rew_active_png,
        assets_teste::stop_inactive_png, assets_teste::stop_pressed_png, assets_teste::stop_active_png,
        assets_teste::play_inactive_png, assets_teste::play_pressed_png, assets_teste::play_active_png,
        assets_teste::pause_inactive_png, assets_teste::pause_pressed_png, assets_teste::pause_active_png,
        assets_teste::ffw_inactive_png, assets_teste::ffw_pressed_png, assets_teste::ffw_active_png,
        assets_teste::rec_inactive_png, assets_teste::rec_pressed_png, assets_teste::rec_active_png
    };
    static const std::array<size_t, 18> sizesTest {
        (size_t) assets_teste::rew_inactive_pngSize, (size_t) assets_teste::rew_pressed_pngSize, (size_t) assets_teste::rew_active_pngSize,
        (size_t) assets_teste::stop_inactive_pngSize, (size_t) assets_teste::stop_pressed_pngSize, (size_t) assets_teste::stop_active_pngSize,
        (size_t) assets_teste::play_inactive_pngSize, (size_t) assets_teste::play_pressed_pngSize, (size_t) assets_teste::play_active_pngSize,
        (size_t) assets_teste::pause_inactive_pngSize, (size_t) assets_teste::pause_pressed_pngSize, (size_t) assets_teste::pause_active_pngSize,
        (size_t) assets_teste::ffw_inactive_pngSize, (size_t) assets_teste::ffw_pressed_pngSize, (size_t) assets_teste::ffw_active_pngSize,
        (size_t) assets_teste::rec_inactive_pngSize, (size_t) assets_teste::rec_pressed_pngSize, (size_t) assets_teste::rec_active_pngSize
    };

    static std::array<juce::Image, 54> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const auto skin = activeSkin();
    const auto& data = skin == Skin::ssl ? dataSsl : (skin == Skin::test ? dataTest : dataLight);
    const auto& sizes = skin == Skin::ssl ? sizesSsl : (skin == Skin::test ? sizesTest : sizesLight);
    const auto iconIndex = (size_t) icon;
    const auto stateIndex = active ? 2u : (pressed ? 1u : 0u);
    const auto localIndex = iconIndex * 3u + stateIndex;
    const auto skinOffset = skin == Skin::ssl ? 18u : (skin == Skin::test ? 36u : 0u);
    const auto index = skinOffset + localIndex;

    if (images[index].isNull())
    {
        if (auto external = externalButtonFile (skin, (int) iconIndex, (int) stateIndex);
            external != juce::File())
            images[index] = decodeImageFile (external);

        if (images[index].isNull())
            images[index] = decodePng (data[localIndex], sizes[localIndex]);
    }

    return images[index];
}

const juce::Image& channelButtonImage (ChannelButton button, bool pressed, bool active)
{
    static std::array<juce::Image, 9> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const int buttonIndex = juce::jlimit (0, 2, (int) button);
    const int stateIndex = active ? 2 : (pressed ? 1 : 0);
    const int index = buttonIndex * 3 + stateIndex;

    if (images[(size_t) index].isNull())
    {
        if (auto external = externalChannelButtonFile (activeSkin(), buttonIndex, stateIndex);
            external != juce::File())
            images[(size_t) index] = decodeImageFile (external);
    }

    return images[(size_t) index];
}

juce::Rectangle<float> channelButtonSpriteBounds (Skin skin, ChannelButton button,
                                                  int channel)
{
    const int buttonIndex = juce::jlimit (0, 2, (int) button);
    const auto dir = externalSkinDirectory (skin);

    if (dir == juce::File())
        return {};

    bool hasSprite = false;

    for (int state = 0; state < 3; ++state)
        if (externalChannelButtonFile (skin, buttonIndex, state) != juce::File())
        {
            hasSprite = true;
            break;
        }

    if (! hasSprite)
        return {};

    int width = 0;
    int height = 0;

    if (skin == activeSkin())
    {
        const auto& image = channelButtonImage (button, false, false);

        if (! image.isNull())
        {
            width = image.getWidth();
            height = image.getHeight();
        }
    }

    for (int state = 0; state < 3 && width <= 0; ++state)
    {
        if (auto external = externalChannelButtonFile (skin, buttonIndex, state);
            external != juce::File())
        {
            if (auto image = decodeImageFile (external); ! image.isNull())
            {
                width = image.getWidth();
                height = image.getHeight();
            }
        }
    }

    if (width <= 0 || height <= 0)
        return {};

    const int c = juce::jlimit (0, 5, channel);

    if (skin == Skin::test)
    {
        // Updated Test export: sprite origins measured against the baked
        // inactive buttons in background_completo.png (channel 4 origin
        // X=610 -> X=155 at channel 1, step ≈151.6 px).
        static constexpr float xOrigins[6] = { 155.0f, 307.0f, 458.0f, 610.0f, 761.0f, 913.0f };
        static constexpr float yOrigins[3] = { 712.0f, 741.0f, 770.0f };
        return { xOrigins[c], yOrigins[buttonIndex], (float) width, (float) height };
    }

    return { channelButtonCenterX (skin, c) - (float) width * 0.5f,
             channelButtonCenterY (skin, buttonIndex) - (float) height * 0.5f,
             (float) width, (float) height };
}

int availableTapeFrameCount()
{
    static std::array<int, 3> counts { -1, -1, -1 };
    const auto skin = activeSkin();
    const int skinIndex = skin == Skin::ssl ? 1 : (skin == Skin::test ? 2 : 0);

    if (counts[(size_t) skinIndex] < 0)
        counts[(size_t) skinIndex] = countTapeFramesForSkin (skin);

    return counts[(size_t) skinIndex];
}

int tapeLoopFrameCount()
{
    static std::array<int, 3> loops { -1, -1, -1 };
    const auto skin = activeSkin();
    const int skinIndex = skin == Skin::ssl ? 1 : (skin == Skin::test ? 2 : 0);

    if (loops[(size_t) skinIndex] < 0)
    {
        const int available = availableTapeFrameCount();

        if (available <= 0)
            loops[(size_t) skinIndex] = 0;
        else if (available >= 138)
            loops[(size_t) skinIndex] = available;
        else
        {
            // The reel has three identical slots, so 46 exported frames are one
            // seamless visual period (120 degrees). With a partial set use the
            // largest multiple of 46 available for a clean loop.
            const int period = 46;
            const int usable = (available / period) * period;
            loops[(size_t) skinIndex] = usable > 0 ? usable : available;
        }
    }

    return loops[(size_t) skinIndex];
}

juce::Image tapeFrame (int frameNumber)
{
    if (frameNumber < 1 || frameNumber > availableTapeFrameCount())
        return {};

    static std::unordered_map<int, juce::Image> cache;
    static std::deque<int> cacheOrder;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        cache.clear();
        cacheOrder.clear();
        loadedGeneration = assetGeneration;
    }

    constexpr size_t maxCachedFrames = 24;
    const int cacheKey = (activeSkin() == Skin::ssl ? 100000
                                                   : (activeSkin() == Skin::test ? 200000 : 0))
                         + frameNumber;

    if (const auto it = cache.find (cacheKey); it != cache.end())
        return it->second;

    auto image = decodeTapeFrame (activeSkin(), frameNumber);

    if (image.isNull())
        return {};

    while (cacheOrder.size() >= maxCachedFrames)
    {
        const int old = cacheOrder.front();
        cacheOrder.pop_front();
        cache.erase (old);
    }

    cache.emplace (cacheKey, image);
    cacheOrder.push_back (cacheKey);
    return image;
}

juce::Image knobFrame (KnobSeries series, float normalizedValue)
{
    const auto skin = activeSkin();

    if (skin == Skin::light)
        return {};

    const int frameNumber = 1 + juce::jlimit (0, knobFramesPerSeries - 1,
                                              (int) std::lround (juce::jlimit (0.0f, 1.0f, normalizedValue)
                                                                 * (float) (knobFramesPerSeries - 1)));
    const int seriesIndex = skin == Skin::test ? testKnobSeriesIndex (series)
                                               : sslKnobSeriesIndex (series);
    const int cacheKey = (skin == Skin::test ? 10000 : 0)
                         + seriesIndex * knobFramesPerSeries + (frameNumber - 1);
    static std::unordered_map<int, juce::Image> cache;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        cache.clear();
        loadedGeneration = assetGeneration;
    }

    if (const auto it = cache.find (cacheKey); it != cache.end())
        return it->second;

    auto image = decodeKnobFrame (series, frameNumber);

    if (image.isNull())
        return {};

    cache.emplace (cacheKey, image);
    return image;
}

juce::Image compMeterFrame (float reductionDb)
{
    if (! isDark())
        return {};

    const float norm = juce::jlimit (0.0f, 1.0f, reductionDb / compMeterFullScaleDb);
    const int frameNumber = 1 + juce::jlimit (0, compMeterFrames - 1,
                                              (int) std::lround (norm * (float) (compMeterFrames - 1)));
    const int cacheKey = (activeSkin() == Skin::test ? 10000 : 0) + frameNumber;
    static std::unordered_map<int, juce::Image> cache;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        cache.clear();
        loadedGeneration = assetGeneration;
    }

    if (const auto it = cache.find (cacheKey); it != cache.end())
        return it->second;

    const auto source = decodeCompMeterFrame (frameNumber);

    if (source.isNull())
        return {};

    auto sprite = keyCompMeterFrame (source);

    if (sprite.isNull())
        return {};

    cache.emplace (cacheKey, sprite);
    return sprite;
}

} // namespace seis::skin3d
