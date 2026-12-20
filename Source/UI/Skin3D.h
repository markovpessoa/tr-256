#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace seis::skin3d
{

/** Logical canvas matches the cropped Blender faceplate (1765 x 1053)
    below the 40 px command toolbar. */
constexpr float canvasWidth = 1765.0f;
constexpr float canvasHeight = 1093.0f;
constexpr float toolbarHeight = 40.0f;

/** Projection of the 3D faceplate plane from the Blender scene (frame 0,
    camera lens 300 mm, 1831 x 1080 render) and crop offset of the exported
    faceplate image (x = 33, y = 10, size 1765 x 1053). */
constexpr float pxPerUnit = 339.42f;
constexpr float renderCenterX = 915.5f;
constexpr float renderCenterY = 540.0f;
constexpr float cropX = 33.0f;
constexpr float cropY = 10.0f;

/** Logical canvas position of a channel strip column. */
inline juce::Rectangle<int> stripBounds (int trackIndex) noexcept
{
    const float leftWorld = -2.48f + (float) trackIndex * 0.435f;
    const float rightWorld = leftWorld + 0.435f;

    const float x0 = renderCenterX + leftWorld * pxPerUnit - cropX;
    const float x1 = renderCenterX + rightWorld * pxPerUnit - cropX;

    return { juce::roundToInt (x0), 96, juce::roundToInt (x1) - juce::roundToInt (x0), 867 };
}

/** Canvas coordinates of the rendered control centres (new export mapping). */
struct KnobCenter
{
    float x;
    float y;
};

/** Channel knobs in zigue-zague order: INPUT, HPF, HIGH, MID, LOW, COMP,
    REVERB, PAN, converted from export_ui/areas_clique.svg (full render px
    minus cropX, plus toolbar/crop y offset). */
inline constexpr KnobCenter channelKnobCenters[6][8] = {
    {
        { 84.89f, 197.29f }, { 142.98f, 261.71f },
        { 84.56f, 326.11f }, { 142.32f, 389.84f },
        { 83.89f, 453.91f }, { 142.32f, 517.97f },
        { 84.23f, 582.37f }, { 142.32f, 645.76f },
    },
    {
        { 232.39f, 197.29f }, { 290.47f, 261.71f },
        { 232.05f, 326.11f }, { 289.81f, 389.84f },
        { 231.39f, 453.91f }, { 289.81f, 517.97f },
        { 231.72f, 582.37f }, { 289.81f, 645.76f },
    },
    {
        { 379.85f, 197.29f }, { 437.94f, 261.71f },
        { 379.52f, 326.11f }, { 437.27f, 389.84f },
        { 378.85f, 453.91f }, { 437.27f, 517.97f },
        { 379.19f, 582.37f }, { 437.27f, 645.76f },
    },
    {
        { 527.15f, 197.29f }, { 585.24f, 261.71f },
        { 526.81f, 326.11f }, { 584.57f, 389.84f },
        { 526.15f, 453.91f }, { 584.57f, 517.97f },
        { 526.48f, 582.37f }, { 584.57f, 645.76f },
    },
    {
        { 674.62f, 197.29f }, { 732.70f, 261.71f },
        { 674.28f, 326.11f }, { 732.04f, 389.84f },
        { 673.62f, 453.91f }, { 732.04f, 517.97f },
        { 673.95f, 582.37f }, { 732.04f, 645.76f },
    },
    {
        { 822.02f, 197.29f }, { 880.11f, 261.71f },
        { 821.68f, 326.11f }, { 879.44f, 389.84f },
        { 821.02f, 453.91f }, { 879.44f, 517.97f },
        { 821.35f, 582.37f }, { 879.44f, 645.76f }
    }
};

inline constexpr KnobCenter reverbLevelCenter { 975.19f, 167.54f };
inline constexpr KnobCenter reverbTimeCenter { 1052.13f, 167.54f };
inline constexpr KnobCenter reverbPreDelayCenter { 975.19f, 247.39f };
inline constexpr KnobCenter reverbToneCenter { 1052.13f, 247.39f };

inline constexpr KnobCenter masterHighCenter { 978.48f, 387.78f };
inline constexpr KnobCenter masterMidCenter { 1051.85f, 442.97f };
inline constexpr KnobCenter masterLowCenter { 978.44f, 510.65f };
inline constexpr KnobCenter masterCompCenter { 1051.84f, 577.41f };
inline constexpr KnobCenter masterSatCenter { 978.49f, 648.69f };

inline juce::Rectangle<int> reverbBounds() noexcept   { return { 926, 96, 171, 211 }; }
inline juce::Rectangle<int> masterBounds() noexcept   { return { 926, 307, 171, 656 }; }
inline juce::Rectangle<int> deckBounds() noexcept     { return { 1097, 96, 627, 867 }; }
inline juce::Rectangle<int> waveformBounds() noexcept { return { 56, 978, 1652, 79 }; }

/** Deck canvas origin (top-left) used by the deck children. */
constexpr int deckCanvasX = 1097;
constexpr int deckCanvasY = 96;

/** Reel centres/radii and baked tape window in logical canvas coordinates. */
constexpr float reelLeftCanvasX = 1263.35f;
constexpr float reelLeftCanvasY = 249.95f;
constexpr float reelRightCanvasX = 1551.9f;
constexpr float reelRightCanvasY = 248.6f;
constexpr float reelRadius = 130.3f;
constexpr float tapeWindowCanvasX = 1110.0f;
constexpr float tapeWindowCanvasY = 110.0f;
constexpr float tapeWindowWidth = 600.0f;
constexpr float tapeWindowHeight = 367.0f;

/** Exact centres of the baked fader track lines in logical canvas
    coordinates (measured from the updated background render). */
constexpr float channelFaderCanvasX[6] = { 114.1f, 261.5f, 409.0f, 556.4f, 703.8f, 851.3f };
constexpr float channelFaderTopCanvasY = 724.0f;
constexpr float channelFaderBottomCanvasY = 919.0f;
constexpr float masterFaderCanvasX = 1006.9f;
constexpr float masterFaderTopCanvasY = 727.0f;
constexpr float masterFaderBottomCanvasY = 924.0f;

// Embedded artwork (assets/ui3d).
const juce::Image& faceplate();
const juce::Image& faderCap();

enum class ButtonIcon { rew, stop, play, pause, ffw, rec };
const juce::Image& buttonImage (ButtonIcon icon, bool pressed, bool active);

} // namespace seis::skin3d
