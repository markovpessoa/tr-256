#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace seis::skin3d
{

/** Logical canvas now matches the cropped Blender faceplate (1765 x 1033)
    below the 40 px command toolbar. */
constexpr float canvasWidth = 1765.0f;
constexpr float canvasHeight = 1073.0f;
constexpr float toolbarHeight = 40.0f;

/** Projection of the 3D faceplate plane from the Blender scene (frame 0,
    camera lens 300 mm, 1831 x 1080 render) and crop offset of the exported
    faceplate image (x = 33, y = 10, size 1765 x 1033). */
constexpr float pxPerUnit = 339.42f;
constexpr float renderCenterX = 915.5f;
constexpr float renderCenterY = 540.0f;
constexpr float cropX = 33.0f;
constexpr float cropY = 10.0f;

/** World X/Z on the faceplate plane -> logical canvas coordinates. */
inline juce::Point<float> fromWorld (float worldX, float worldZ) noexcept
{
    return { renderCenterX + worldX * pxPerUnit - cropX,
             renderCenterY - worldZ * pxPerUnit - cropY + toolbarHeight };
}

/** Fixed layout regions in canvas coordinates (derived from the 3D scene). */
inline juce::Rectangle<int> stripBounds (int trackIndex) noexcept
{
    const float leftWorld = -2.48f + (float) trackIndex * 0.435f;
    const float rightWorld = leftWorld + 0.435f;

    const float x0 = renderCenterX + leftWorld * pxPerUnit - cropX;
    const float x1 = renderCenterX + rightWorld * pxPerUnit - cropX;

    return { juce::roundToInt (x0), 96, juce::roundToInt (x1) - juce::roundToInt (x0), 867 };
}

inline juce::Rectangle<int> reverbBounds() noexcept   { return { 926, 96, 171, 211 }; }
inline juce::Rectangle<int> masterBounds() noexcept   { return { 926, 307, 171, 656 }; }
inline juce::Rectangle<int> deckBounds() noexcept     { return { 1097, 96, 627, 867 }; }
inline juce::Rectangle<int> waveformBounds() noexcept { return { 57, 978, 1660, 80 }; }

/** Deck canvas origin (top-left) used by the deck children. */
constexpr int deckCanvasX = 1097;
constexpr int deckCanvasY = 96;

/** Reel centres and radii in logical canvas coordinates. */
constexpr float reelLeftCanvasX = 1263.5f;
constexpr float reelLeftCanvasY = 251.5f;
constexpr float reelRightCanvasX = 1552.2f;
constexpr float reelRightCanvasY = 249.7f;
constexpr float reelRadius = 130.3f;
constexpr float tapeWindowCanvasX = 1111.0f;
constexpr float tapeWindowCanvasY = 114.0f;
constexpr float tapeWindowWidth = 600.0f;
constexpr float tapeWindowHeight = 360.0f;

/** Exact centres of the baked fader tracks in logical canvas coordinates. */
constexpr float channelFaderCanvasX[6] = { 113.5f, 260.5f, 408.5f, 556.5f, 703.5f, 851.5f };
constexpr float channelFaderTopCanvasY = 724.0f;
constexpr float channelFaderBottomCanvasY = 919.0f;
constexpr float masterFaderCanvasX = 1007.5f;
constexpr float masterFaderTopCanvasY = 727.0f;
constexpr float masterFaderBottomCanvasY = 924.0f;

// Embedded artwork (assets/ui3d).
const juce::Image& faceplate();
const juce::Image& faderCap();

enum class ButtonIcon { rew, stop, play, pause, ffw, rec };
const juce::Image& buttonImage (ButtonIcon icon, bool pressed, bool active);

} // namespace seis::skin3d
