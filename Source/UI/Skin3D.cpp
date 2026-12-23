#include "Skin3D.h"

#include <array>
#include <cmath>
#include <deque>
#include <unordered_map>

#include <SeisData.h>
#include <SeisDataSsl.h>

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

    juce::Image decodePng (const void* data, size_t size)
    {
        juce::MemoryInputStream stream (data, size, false);
        juce::PNGImageFormat png;
        return png.decodeImage (stream);
    }

    constexpr int tapeFrameResourceBaseLight = 1000;
    constexpr int tapeFrameResourceBaseSsl = 2000;
    constexpr int tapeMaxFramesLight = 139;
    constexpr int tapeMaxFramesSsl = 139;
    constexpr int knobResourceBase = 3000;
    constexpr int knobFramesPerSeries = 100;
    constexpr int compMeterResourceBase = 4000;
    constexpr int compMeterFrames = 30;
    constexpr float compMeterFullScaleDb = 6.0f;

    const char* const knobSeriesNames[] = {
        "Knob-input", "Knob-HPF", "Knob-HIGH", "Knob-MID", "Knob-LOW",
        "Knob-COMP", "Knob-REVERB", "Knob-PAN", "Knob-Outros"
    };

    int knobSeriesIndex (KnobSeries series) noexcept
    {
        return juce::jlimit (0, 8, (int) series);
    }

    juce::File knobFrameFile (KnobSeries series, int frameNumber)
    {
        const auto name = juce::String (knobSeriesNames[knobSeriesIndex (series)]);
        const auto relative = juce::File ("assets")
                                  .getChildFile ("ui3d-ssl")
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
       #if JUCE_WINDOWS
        const auto id = knobResourceBase + knobSeriesIndex (series) * knobFramesPerSeries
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

    juce::File tapeFrameFile (Skin skin, int number)
    {
        const auto name = juce::String::formatted ("Tape_%04d.png", number);
        const auto relative = juce::File ("assets").getChildFile (skin == Skin::ssl ? "ui3d-ssl" : "ui3d")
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
        return skin == Skin::ssl ? tapeMaxFramesSsl : tapeMaxFramesLight;
    }

    int tapeResourceBaseForSkin (Skin skin) noexcept
    {
        return skin == Skin::ssl ? tapeFrameResourceBaseSsl : tapeFrameResourceBaseLight;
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
                                  .getChildFile ("ui3d-ssl")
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
       #if JUCE_WINDOWS
        const auto id = compMeterResourceBase + (frameNumber - 1);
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
    return skin == Skin::ssl ? "SSL" : "Light";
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

        if (text.equalsIgnoreCase ("ssl"))
            return Skin::ssl;

        if (text.equalsIgnoreCase ("light"))
            return Skin::light;
    }

    return Skin::light;
}

void persistSkin (Skin skin)
{
    const auto file = skinPreferenceFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (skin == Skin::ssl ? "ssl" : "light");
}

const juce::Image& faceplate()
{
    if (activeSkin() == Skin::ssl)
    {
        static juce::Image image;
        if (image.isNull())
            image = decodePng (assets_ssl::faceplate_png, (size_t) assets_ssl::faceplate_pngSize);
        return image;
    }

    static juce::Image image = decodePng (assets::faceplate_png, (size_t) assets::faceplate_pngSize);
    return image;
}

const juce::Image& lyricsPanelImage()
{
    if (activeSkin() == Skin::ssl)
    {
        static juce::Image image;
        if (image.isNull())
            image = decodePng (assets_ssl::lyrics_panel_png, (size_t) assets_ssl::lyrics_panel_pngSize);
        return image;
    }

    static juce::Image image = decodePng (assets::lyrics_panel_png, (size_t) assets::lyrics_panel_pngSize);
    return image;
}

const juce::Image& faderCap()
{
    if (activeSkin() == Skin::ssl)
    {
        static juce::Image image;
        if (image.isNull())
            image = decodePng (assets_ssl::fader_png, (size_t) assets_ssl::fader_pngSize);
        return image;
    }

    static juce::Image image = decodePng (assets::fader_png, (size_t) assets::fader_pngSize);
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

    const bool ssl = activeSkin() == Skin::ssl;
    const auto& data = ssl ? dataSsl : dataLight;
    const auto& sizes = ssl ? sizesSsl : sizesLight;
    static std::array<juce::Image, 36> images;
    const auto iconIndex = (size_t) icon;
    const auto stateIndex = active ? 2u : (pressed ? 1u : 0u);
    const auto localIndex = iconIndex * 3u + stateIndex;
    const auto index = (ssl ? 18u : 0u) + localIndex;

    if (images[index].isNull())
        images[index] = decodePng (data[localIndex], sizes[localIndex]);

    return images[index];
}

int availableTapeFrameCount()
{
    static std::array<int, 2> counts { -1, -1 };
    const int skinIndex = activeSkin() == Skin::ssl ? 1 : 0;

    if (counts[(size_t) skinIndex] < 0)
        counts[(size_t) skinIndex] = countTapeFramesForSkin (activeSkin());

    return counts[(size_t) skinIndex];
}

int tapeLoopFrameCount()
{
    static std::array<int, 2> loops { -1, -1 };
    const int skinIndex = activeSkin() == Skin::ssl ? 1 : 0;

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
    constexpr size_t maxCachedFrames = 24;
    const int cacheKey = (activeSkin() == Skin::ssl ? 100000 : 0) + frameNumber;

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
    if (activeSkin() != Skin::ssl)
        return {};

    const int frameNumber = 1 + juce::jlimit (0, knobFramesPerSeries - 1,
                                              (int) std::lround (juce::jlimit (0.0f, 1.0f, normalizedValue)
                                                                 * (float) (knobFramesPerSeries - 1)));
    const int cacheKey = knobSeriesIndex (series) * knobFramesPerSeries + (frameNumber - 1);
    static std::unordered_map<int, juce::Image> cache;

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
    if (activeSkin() != Skin::ssl)
        return {};

    const float norm = juce::jlimit (0.0f, 1.0f, reductionDb / compMeterFullScaleDb);
    const int frameNumber = 1 + juce::jlimit (0, compMeterFrames - 1,
                                              (int) std::lround (norm * (float) (compMeterFrames - 1)));
    static std::unordered_map<int, juce::Image> cache;

    if (const auto it = cache.find (frameNumber); it != cache.end())
        return it->second;

    const auto source = decodeCompMeterFrame (frameNumber);

    if (source.isNull())
        return {};

    auto sprite = keyCompMeterFrame (source);

    if (sprite.isNull())
        return {};

    cache.emplace (frameNumber, sprite);
    return sprite;
}

} // namespace seis::skin3d
