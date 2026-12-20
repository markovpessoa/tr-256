#include "Skin3D.h"

#include <array>
#include <deque>
#include <unordered_map>

#include <SeisData.h>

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
    juce::Image decodePng (const void* data, size_t size)
    {
        juce::MemoryInputStream stream (data, size, false);
        juce::PNGImageFormat png;
        return png.decodeImage (stream);
    }

    constexpr int tapeFrameResourceBase = 1000;
    constexpr int tapeMaxFrames = 139;

    juce::File tapeFrameFile (int number)
    {
        const auto name = juce::String::formatted ("Tape_%04d.png", number);
        const auto relative = juce::File ("assets").getChildFile ("ui3d")
                                                     .getChildFile ("tape")
                                                     .getChildFile (name);
        const auto cwdFile = juce::File::getCurrentWorkingDirectory().getChildFile (relative.getFullPathName());
        if (cwdFile.existsAsFile())
            return cwdFile;

        const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        return exeDir.getChildFile (relative.getFullPathName());
    }

    bool hasTapeFrameResource (int number)
    {
       #if JUCE_WINDOWS
        if (number >= 1 && number <= tapeMaxFrames)
            return ::FindResource (::GetModuleHandle (nullptr),
                                   MAKEINTRESOURCE (tapeFrameResourceBase + number),
                                   RT_RCDATA) != nullptr;
       #endif
        return tapeFrameFile (number).existsAsFile();
    }

    juce::Image decodeTapeFrame (int number)
    {
       #if JUCE_WINDOWS
        const auto id = tapeFrameResourceBase + number;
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

        const auto file = tapeFrameFile (number);

        if (file.existsAsFile())
        {
            juce::MemoryBlock block;

            if (file.loadFileAsData (block))
                return decodePng (block.getData(), block.getSize());
        }

        return {};
    }
}

const juce::Image& faceplate()
{
    static const juce::Image image = decodePng (assets::faceplate_png, (size_t) assets::faceplate_pngSize);
    return image;
}

const juce::Image& faderCap()
{
    static const juce::Image image = decodePng (assets::fader_png, (size_t) assets::fader_pngSize);
    return image;
}

const juce::Image& buttonImage (ButtonIcon icon, bool pressed, bool active)
{
    static const std::array<const void*, 18> data {
        assets::rew_inactive_png, assets::rew_pressed_png, assets::rew_active_png,
        assets::stop_inactive_png, assets::stop_pressed_png, assets::stop_active_png,
        assets::play_inactive_png, assets::play_pressed_png, assets::play_active_png,
        assets::pause_inactive_png, assets::pause_pressed_png, assets::pause_active_png,
        assets::ffw_inactive_png, assets::ffw_pressed_png, assets::ffw_active_png,
        assets::rec_inactive_png, assets::rec_pressed_png, assets::rec_active_png
    };
    static const std::array<size_t, 18> sizes {
        (size_t) assets::rew_inactive_pngSize, (size_t) assets::rew_pressed_pngSize, (size_t) assets::rew_active_pngSize,
        (size_t) assets::stop_inactive_pngSize, (size_t) assets::stop_pressed_pngSize, (size_t) assets::stop_active_pngSize,
        (size_t) assets::play_inactive_pngSize, (size_t) assets::play_pressed_pngSize, (size_t) assets::play_active_pngSize,
        (size_t) assets::pause_inactive_pngSize, (size_t) assets::pause_pressed_pngSize, (size_t) assets::pause_active_pngSize,
        (size_t) assets::ffw_inactive_pngSize, (size_t) assets::ffw_pressed_pngSize, (size_t) assets::ffw_active_pngSize,
        (size_t) assets::rec_inactive_pngSize, (size_t) assets::rec_pressed_pngSize, (size_t) assets::rec_active_pngSize
    };
    static std::array<juce::Image, 18> images;
    const auto iconIndex = (size_t) icon;
    const auto stateIndex = active ? 2u : (pressed ? 1u : 0u);
    const auto index = iconIndex * 3u + stateIndex;

    if (images[index].isNull())
        images[index] = decodePng (data[index], sizes[index]);

    return images[index];
}

int availableTapeFrameCount()
{
    static const int count = []
    {
        int available = 0;

        for (int i = 1; i <= tapeMaxFrames; ++i)
        {
            if (! hasTapeFrameResource (i))
                break;

            available = i;
        }

        return available;
    }();

    return count;
}

int tapeLoopFrameCount()
{
    static const int loop = []
    {
        const int available = availableTapeFrameCount();

        if (available <= 0)
            return 0;

        if (available >= 138)
            return available;

        // The reel has three identical slots, so 46 exported frames are one
        // seamless visual period (120 degrees). With a partial set use the
        // largest multiple of 46 available for a clean loop.
        const int period = 46;
        const int usable = (available / period) * period;
        return usable > 0 ? usable : available;
    }();

    return loop;
}

juce::Image tapeFrame (int frameNumber)
{
    if (frameNumber < 1 || frameNumber > availableTapeFrameCount())
        return {};

    static std::unordered_map<int, juce::Image> cache;
    static std::deque<int> cacheOrder;
    constexpr size_t maxCachedFrames = 24;

    if (const auto it = cache.find (frameNumber); it != cache.end())
        return it->second;

    auto image = decodeTapeFrame (frameNumber);

    if (image.isNull())
        return {};

    while (cacheOrder.size() >= maxCachedFrames)
    {
        const int old = cacheOrder.front();
        cacheOrder.pop_front();
        cache.erase (old);
    }

    cache.emplace (frameNumber, image);
    cacheOrder.push_back (frameNumber);
    return image;
}

} // namespace seis::skin3d
