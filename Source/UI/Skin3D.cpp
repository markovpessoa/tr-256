#include "Skin3D.h"

#include <array>

#include <SeisData.h>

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

} // namespace seis::skin3d
