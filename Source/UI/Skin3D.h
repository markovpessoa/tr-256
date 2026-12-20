#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace seis::skin3d
{

/** Logical canvas matches the cropped Blender faceplate (1765 x 1053).
    The command toolbar is overlaid on the baked header bar (top-bar) of the
    render instead of using a separate strip above the image. */
constexpr float canvasWidth = 1765.0f;
constexpr float canvasHeight = 1053.0f;

/** Projection of the 3D faceplate plane from the Blender scene (frame 0,
    camera lens 300 mm, 1831 x 1080 render) and crop offset of the exported
    faceplate image (x = 33, y = 10, size 1765 x 1053). Canvas y = render y - 10. */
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

    return { juce::roundToInt (x0), 56, juce::roundToInt (x1) - juce::roundToInt (x0), 867 };
}

/** Canvas coordinates of the rendered control centres (export mapping). */
struct KnobCenter
{
    float x;
    float y;
};

/** Channel knobs in zigue-zague order: INPUT, HPF, HIGH, MID, LOW, COMP,
    REVERB, PAN, converted from export_ui/areas_clique.svg (full render px
    minus cropX/cropY). */
inline constexpr KnobCenter channelKnobCenters[6][8] = {
    {
        { 84.89f, 157.29f }, { 142.98f, 221.71f },
        { 84.56f, 286.11f }, { 142.32f, 349.84f },
        { 83.89f, 413.91f }, { 142.32f, 477.97f },
        { 84.23f, 542.37f }, { 142.32f, 605.76f },
    },
    {
        { 232.39f, 157.29f }, { 290.47f, 221.71f },
        { 232.05f, 286.11f }, { 289.81f, 349.84f },
        { 231.39f, 413.91f }, { 289.81f, 477.97f },
        { 231.72f, 542.37f }, { 289.81f, 605.76f },
    },
    {
        { 379.85f, 157.29f }, { 437.94f, 221.71f },
        { 379.52f, 286.11f }, { 437.27f, 349.84f },
        { 378.85f, 413.91f }, { 437.27f, 477.97f },
        { 379.19f, 542.37f }, { 437.27f, 605.76f },
    },
    {
        { 527.15f, 157.29f }, { 585.24f, 221.71f },
        { 526.81f, 286.11f }, { 584.57f, 349.84f },
        { 526.15f, 413.91f }, { 584.57f, 477.97f },
        { 526.48f, 542.37f }, { 584.57f, 605.76f },
    },
    {
        { 674.62f, 157.29f }, { 732.70f, 221.71f },
        { 674.28f, 286.11f }, { 732.04f, 349.84f },
        { 673.62f, 413.91f }, { 732.04f, 477.97f },
        { 673.95f, 542.37f }, { 732.04f, 605.76f },
    },
    {
        { 822.02f, 157.29f }, { 880.11f, 221.71f },
        { 821.68f, 286.11f }, { 879.44f, 349.84f },
        { 821.02f, 413.91f }, { 879.44f, 477.97f },
        { 821.35f, 542.37f }, { 879.44f, 605.76f }
    }
};

inline constexpr KnobCenter reverbLevelCenter { 975.19f, 127.54f };
inline constexpr KnobCenter reverbTimeCenter { 1052.13f, 127.54f };
inline constexpr KnobCenter reverbPreDelayCenter { 975.19f, 207.39f };
inline constexpr KnobCenter reverbToneCenter { 1052.13f, 207.39f };

inline constexpr KnobCenter masterHighCenter { 978.48f, 347.78f };
inline constexpr KnobCenter masterMidCenter { 1051.85f, 402.97f };
inline constexpr KnobCenter masterLowCenter { 978.44f, 470.65f };
inline constexpr KnobCenter masterCompCenter { 1051.84f, 537.41f };
inline constexpr KnobCenter masterSatCenter { 978.49f, 608.69f };

inline juce::Rectangle<int> reverbBounds() noexcept   { return { 926, 56, 171, 211 }; }
inline juce::Rectangle<int> masterBounds() noexcept   { return { 926, 267, 171, 656 }; }
inline juce::Rectangle<int> deckBounds() noexcept     { return { 1097, 56, 627, 867 }; }
inline juce::Rectangle<int> waveformBounds() noexcept { return { 56, 938, 1652, 79 }; }

/** Baked title/header bar to the right of "Multitrack Tape Recorder"
    (export_ui/areas_clique.svg id="top-bar"), where the command toolbar is
    overlaid: full render x=298.96..1747.68, y=25.87..59.75. */
inline juce::Rectangle<int> topBarBounds() noexcept   { return { 266, 16, 1449, 34 }; }

/** Deck canvas origin (top-left) used by the deck children. */
constexpr int deckCanvasX = 1097;
constexpr int deckCanvasY = 56;

/** Reel centres/radii and baked tape window in logical canvas coordinates. */
constexpr float reelLeftCanvasX = 1263.35f;
constexpr float reelLeftCanvasY = 209.95f;
constexpr float reelRightCanvasX = 1551.9f;
constexpr float reelRightCanvasY = 208.6f;
constexpr float reelRadius = 130.3f;
constexpr float tapeWindowCanvasX = 1110.0f;
constexpr float tapeWindowCanvasY = 70.0f;
constexpr float tapeWindowWidth = 600.0f;
constexpr float tapeWindowHeight = 367.0f;

/** Exact centres of the baked fader tracks in logical canvas coordinates
    (new export_ui/areas_clique.svg mapping, matching the dark grooves of the
    updated background render). */
constexpr float channelFaderCanvasX[6] = { 115.32f, 262.83f, 410.35f, 558.38f, 704.86f, 852.37f };
constexpr float channelFaderTopCanvasY = 684.0f;
constexpr float channelFaderBottomCanvasY = 879.0f;
constexpr float masterFaderCanvasX = 1011.08f;
constexpr float masterFaderTopCanvasY = 687.0f;
constexpr float masterFaderBottomCanvasY = 884.0f;

// Embedded artwork (assets/ui3d).
const juce::Image& faceplate();
const juce::Image& faderCap();

enum class ButtonIcon { rew, stop, play, pause, ffw, rec };
const juce::Image& buttonImage (ButtonIcon icon, bool pressed, bool active);

} // namespace seis::skin3d
