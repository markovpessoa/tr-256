#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace seis::skin3d
{

/** Selectable faceplate skins. The default light skin uses assets/ui3d
    (export_ui-def); the SSL skin uses assets/ui3d-ssl (export_ui-ssl); the
    Test skin uses assets/ui3d-teste (export_ui-teste) as a trial integration. */
enum class Skin { light, ssl, test };

Skin activeSkin() noexcept;
void setActiveSkin (Skin skin) noexcept;
const char* skinDisplayName (Skin skin) noexcept;
inline bool isDark() noexcept { return activeSkin() != Skin::light; }

/** Exported knob rotation sequences (100 frames per series, frame 1 = value 0
    and frame 100 = value 1). SSL shares 9 series across channels/reverb/master;
    the Test export has dedicated sequences for every channel, reverb and
    master control (17 series). */
enum class KnobSeries
{
    input, hpf, high, mid, low, comp, reverb, pan, other,
    reverbLevel, reverbTime, reverbPreDelay, reverbTone,
    masterHigh, masterMid, masterLow, masterComp, masterSat
};
juce::Image knobFrame (KnobSeries series, float normalizedValue);

/** Persisted skin preference (app data folder / Seis / skin.txt). */
juce::File skinPreferenceFile();
Skin readPersistedSkin();
void persistSkin (Skin skin);

/** Logical canvas matches the full exported background image (1820 x 1080):
    the window aspect is locked to the image so it fills the window without
    cropping or distortion. */
constexpr float canvasWidth = 1820.0f;
constexpr float canvasHeight = 1080.0f;

/** Logical canvas position of a channel strip column (from the updated
    background panel dividers / track-name boxes). */
inline juce::Rectangle<int> stripBounds (int trackIndex) noexcept
{
    static constexpr int channelCenters[6] = { 121, 273, 424, 576, 728, 879 };
    const int center = channelCenters[juce::jlimit (0, 5, trackIndex)];
    return { center - 76, 55, 152, 887 };
}

/** Track-name recesses from the updated export_ui/areas_clique.svg
    (`track-name-1..6`, matching the light recessed windows of the latest
    background_completo.png). */
inline juce::Rectangle<float> trackNameBounds (int trackIndex) noexcept
{
    static constexpr float lefts[6]  = { 53.62f, 204.96f, 356.78f, 508.12f, 659.93f, 811.51f };
    static constexpr float widths[6] = { 135.39f, 135.40f, 135.39f, 135.39f, 135.40f, 135.40f };
    const int i = juce::jlimit (0, 5, trackIndex);
    return { lefts[i], 68.25f, widths[i], 29.82f };
}

/** Canvas coordinates of the rendered control centres (export mapping). */
struct KnobCenter
{
    float x;
    float y;
};

/** Light skin channel knobs in zig-zag order: INPUT, HPF, HIGH, MID, LOW,
    COMP, REVERB, PAN, from export_ui-def/areas_clique.svg. */
inline constexpr KnobCenter channelKnobCentersLight[6][8] = {
    {
        { 89.84f, 156.75f }, { 149.57f, 223.00f },
        { 89.50f, 289.21f }, { 148.89f, 354.75f },
        { 88.82f, 420.62f }, { 148.89f, 486.50f },
        { 89.16f, 552.72f }, { 148.89f, 617.90f },
    },
    {
        { 241.51f, 156.75f }, { 301.24f, 223.00f },
        { 241.17f, 289.21f }, { 300.56f, 354.75f },
        { 240.48f, 420.62f }, { 300.56f, 486.50f },
        { 240.82f, 552.72f }, { 300.56f, 617.90f },
    },
    {
        { 393.14f, 156.75f }, { 452.87f, 223.00f },
        { 392.80f, 289.21f }, { 452.19f, 354.75f },
        { 392.11f, 420.62f }, { 452.19f, 486.50f },
        { 392.46f, 552.72f }, { 452.19f, 617.90f },
    },
    {
        { 544.60f, 156.75f }, { 604.33f, 223.00f },
        { 544.26f, 289.21f }, { 603.65f, 354.75f },
        { 543.58f, 420.62f }, { 603.65f, 486.50f },
        { 543.92f, 552.72f }, { 603.65f, 617.90f },
    },
    {
        { 696.24f, 156.75f }, { 755.97f, 223.00f },
        { 695.89f, 289.21f }, { 755.28f, 354.75f },
        { 695.21f, 420.62f }, { 755.28f, 486.50f },
        { 695.55f, 552.72f }, { 755.28f, 617.90f },
    },
    {
        { 847.81f, 156.75f }, { 907.54f, 223.00f },
        { 847.46f, 289.21f }, { 906.85f, 354.75f },
        { 846.78f, 420.62f }, { 906.85f, 486.50f },
        { 847.12f, 552.72f }, { 906.85f, 617.90f }
    }
};

/** SSL skin channel knobs, in order INPUT, HPF, HIGH, MID, LOW, COMP,
    REVERB, PAN, from export_ui-ssl/areas_clique.svg: paired knobs in the
    upper and lower rows (INPUT/HPF shared row, REVERB/PAN shared row) with
    HIGH/LOW on the left and MID/COMP on the right in between. */
inline constexpr KnobCenter channelKnobCentersSsl[6][8] = {
    {
        { 89.84f, 156.75f }, { 153.85f, 156.77f },
        { 89.21f, 261.52f }, { 148.99f, 338.82f },
        { 88.47f, 420.62f }, { 148.77f, 513.97f },
        { 88.46f, 618.35f }, { 149.45f, 618.60f },
    },
    {
        { 241.51f, 156.75f }, { 305.54f, 156.95f },
        { 240.88f, 261.74f }, { 300.72f, 338.85f },
        { 240.48f, 420.62f }, { 300.85f, 514.09f },
        { 240.15f, 618.65f }, { 301.12f, 618.60f },
    },
    {
        { 393.14f, 156.75f }, { 457.17f, 156.95f },
        { 392.51f, 261.74f }, { 452.35f, 338.85f },
        { 392.11f, 420.62f }, { 452.48f, 514.09f },
        { 391.78f, 618.65f }, { 452.75f, 618.60f },
    },
    {
        { 544.60f, 156.75f }, { 608.63f, 156.95f },
        { 543.98f, 261.74f }, { 603.81f, 338.85f },
        { 543.58f, 420.62f }, { 603.94f, 514.09f },
        { 543.24f, 618.65f }, { 604.21f, 618.60f },
    },
    {
        { 696.24f, 156.75f }, { 760.27f, 156.95f },
        { 695.61f, 261.74f }, { 755.45f, 338.85f },
        { 695.21f, 420.62f }, { 755.58f, 514.09f },
        { 694.88f, 618.65f }, { 755.85f, 618.60f },
    },
    {
        { 847.81f, 156.75f }, { 911.84f, 156.95f },
        { 847.18f, 261.74f }, { 907.01f, 338.85f },
        { 846.78f, 420.62f }, { 907.15f, 514.09f },
        { 846.44f, 618.65f }, { 907.42f, 618.60f },
    }
};

/** Test skin (export_ui-teste) channel knobs: same paired layout as SSL with
    the INPUT/HPF row moved ~6 px up; measured from export_ui-teste SVG. */
inline constexpr KnobCenter channelKnobCentersTest[6][8] = {
    {
        { 89.84f, 150.57f }, { 153.85f, 150.59f },
        { 89.21f, 261.52f }, { 148.99f, 338.82f },
        { 88.47f, 420.62f }, { 148.77f, 513.97f },
        { 88.46f, 618.35f }, { 149.45f, 618.60f },
    },
    {
        { 241.51f, 150.57f }, { 305.54f, 150.77f },
        { 240.88f, 261.74f }, { 300.72f, 338.85f },
        { 240.48f, 420.62f }, { 300.85f, 514.09f },
        { 240.15f, 618.65f }, { 301.12f, 618.60f },
    },
    {
        { 393.14f, 150.57f }, { 457.17f, 150.77f },
        { 392.51f, 261.74f }, { 452.35f, 338.85f },
        { 392.11f, 420.62f }, { 452.48f, 514.09f },
        { 391.78f, 618.65f }, { 452.75f, 618.60f },
    },
    {
        { 544.60f, 150.57f }, { 608.63f, 150.77f },
        { 543.98f, 261.74f }, { 603.81f, 338.85f },
        { 543.58f, 420.62f }, { 603.94f, 514.09f },
        { 543.24f, 618.65f }, { 604.21f, 618.60f },
    },
    {
        { 696.24f, 150.57f }, { 760.27f, 150.77f },
        { 695.61f, 261.74f }, { 755.45f, 338.85f },
        { 695.21f, 420.62f }, { 755.58f, 514.09f },
        { 694.88f, 618.65f }, { 755.85f, 618.60f },
    },
    {
        { 847.81f, 150.57f }, { 911.84f, 150.77f },
        { 847.18f, 261.74f }, { 907.01f, 338.85f },
        { 846.78f, 420.62f }, { 907.15f, 514.09f },
        { 846.44f, 618.65f }, { 907.42f, 618.60f },
    }
};

inline KnobCenter channelKnobCenter (Skin skin, int channel, int slot) noexcept
{
    const int c = juce::jlimit (0, 5, channel);
    const int s = juce::jlimit (0, 7, slot);

    if (skin == Skin::test)
        return channelKnobCentersTest[c][s];

    return skin == Skin::ssl ? channelKnobCentersSsl[c][s]
                             : channelKnobCentersLight[c][s];
}

/** Test export knob sprite box: the 69/70 px PNGs include asymmetric
    transparent margins, so the live box is slightly larger and the sprites are
    placed by their measured visual centre. */
inline float knobOverlayBox (Skin skin) noexcept
{
    return skin == Skin::test ? 78.0f : 62.0f;
}

/** Visual centre (pivot/ring centre) of each Test knob frame inside its
    69/70 px PNG; the files are not centred in their image rectangles. */
inline KnobCenter testKnobFrameVisualCenter (KnobSeries series) noexcept
{
    static constexpr KnobCenter centers[18] = {
        { 37.00f, 37.50f },  // input
        { 37.00f, 37.50f },  // HPF
        { 36.00f, 39.70f },  // eq high
        { 37.00f, 40.50f },  // eq mid
        { 36.70f, 39.00f },  // eq low
        { 38.50f, 40.00f },  // comp
        { 37.70f, 40.00f },  // ch reverb
        { 38.00f, 41.70f },  // pan
        { 35.00f, 35.00f },  // unused
        { 35.00f, 33.50f },  // reverb level
        { 35.50f, 33.50f },  // reverb time
        { 35.00f, 34.00f },  // reverb pre-delay
        { 35.50f, 34.00f },  // reverb tone
        { 31.00f, 36.70f },  // master high
        { 32.50f, 37.80f },  // master mid
        { 32.00f, 37.00f },  // master low
        { 32.70f, 38.50f },  // master comp
        { 32.30f, 36.50f },  // master sat
    };

    return centers[(size_t) juce::jlimit (0, 17, (int) series)];
}

inline constexpr KnobCenter reverbLevelCenter { 1005.30f, 126.16f };
inline constexpr KnobCenter reverbTimeCenter { 1084.42f, 126.16f };
inline constexpr KnobCenter reverbPreDelayCenter { 1005.30f, 208.27f };
inline constexpr KnobCenter reverbToneCenter { 1084.42f, 208.27f };

inline constexpr KnobCenter testReverbLevelCenter { 1005.30f, 121.94f };
inline constexpr KnobCenter testReverbTimeCenter { 1085.91f, 121.94f };
inline constexpr KnobCenter testReverbPreDelayCenter { 1005.30f, 205.28f };
inline constexpr KnobCenter testReverbToneCenter { 1085.91f, 205.28f };

inline KnobCenter reverbLevelCenterFor (Skin skin) noexcept
{
    return skin == Skin::test ? testReverbLevelCenter : reverbLevelCenter;
}

inline KnobCenter reverbTimeCenterFor (Skin skin) noexcept
{
    return skin == Skin::test ? testReverbTimeCenter : reverbTimeCenter;
}

inline KnobCenter reverbPreDelayCenterFor (Skin skin) noexcept
{
    return skin == Skin::test ? testReverbPreDelayCenter : reverbPreDelayCenter;
}

inline KnobCenter reverbToneCenterFor (Skin skin) noexcept
{
    return skin == Skin::test ? testReverbToneCenter : reverbToneCenter;
}

inline constexpr KnobCenter masterHighCenter { 1008.70f, 352.62f };
inline constexpr KnobCenter masterMidCenter { 1084.14f, 409.38f };
inline constexpr KnobCenter masterLowCenter { 1008.65f, 478.97f };
inline constexpr KnobCenter masterCompCenter { 1084.12f, 547.61f };
inline constexpr KnobCenter masterSatCenter { 1008.70f, 620.91f };

/** VU needle pivots (export_ui/areas_clique.svg VU-center-L/R) and needle
    radius to the printed scale arc. */
struct VuCenter
{
    float x;
    float y;
};

inline constexpr VuCenter vuLeftCenter { 1292.07f, 648.34f };
inline constexpr VuCenter vuRightCenter { 1612.11f, 648.34f };
constexpr float vuNeedleLength = 134.0f;

inline juce::Rectangle<int> reverbBounds() noexcept   { return { 956, 55, 172, 214 }; }
inline juce::Rectangle<int> masterBounds() noexcept   { return { 956, 269, 172, 673 }; }
inline juce::Rectangle<int> deckBounds() noexcept     { return { 1100, 55, 690, 887 }; }
inline juce::Rectangle<int> waveformBounds() noexcept { return { 59, 957, 1702, 86 }; }

/** Baked title/header bar to the right of "Multitrack Tape Recorder"
    (export_ui/areas_clique.svg id="top-bar"), where the command toolbar is
    overlaid. */
inline juce::Rectangle<int> topBarBounds() noexcept   { return { 276, 11, 1490, 35 }; }

/** Deck canvas origin (top-left) used by the deck children. */
constexpr int deckCanvasX = 1100;
constexpr int deckCanvasY = 55;

/** Baked tape window / exported Tape_XXXX.png frame bounds in canvas px. */
constexpr float tapeWindowCanvasX = 1139.0f;
constexpr float tapeWindowCanvasY = 61.0f;
constexpr float tapeWindowWidth = 628.0f;
constexpr float tapeWindowHeight = 391.0f;

/** Exact centres of the baked fader tracks in logical canvas coordinates
    (measured from the grooves in export_ui/background_completo.png; the SVG
    fader-area boxes are centered on the same columns). */
inline constexpr float channelFaderCanvasX[6] = { 120.8f, 272.3f, 424.0f, 575.6f, 727.1f, 878.8f };
constexpr float channelFaderTopCanvasY = 698.44f;
constexpr float channelFaderBottomCanvasY = 915.91f;
constexpr float masterFaderCanvasX = 1044.0f;
constexpr float masterFaderTopCanvasY = 698.44f;
constexpr float masterFaderBottomCanvasY = 915.91f;

/** LED meter slots baked into each faceplate (export_ui-def vs
    export_ui-ssl Meter-chN / Meter-Master). Light slots are 18.34 px wide
    at the original centers; SSL slots were re-exported ~15.9 px wide at
    slightly shifted centers, and the master slot is 23.95 px (Light) or
    29.60 px (SSL). */
inline constexpr float channelMeterCanvasXLight[6] = { 79.96f, 231.88f, 383.18f, 534.78f, 686.45f, 838.29f };
inline constexpr float channelMeterCanvasXSsl[6]   = { 83.28f, 234.90f, 386.57f, 538.14f, 689.75f, 841.35f };
constexpr float masterMeterCanvasXLight = 998.995f;
constexpr float masterMeterCanvasXSsl = 999.00f;
constexpr float meterSlotTopCanvasY = 698.90f;
constexpr float meterSlotBottomCanvasY = 915.35f;
constexpr float meterSlotWidthLight = 18.34f;
constexpr float meterSlotWidthSsl = 15.90f;
constexpr float masterMeterSlotWidthLight = 23.95f;
constexpr float masterMeterSlotWidthSsl = 29.60f;

inline float channelMeterCenterX (Skin skin, int channel) noexcept
{
    const int c = juce::jlimit (0, 5, channel);
    return skin == Skin::ssl ? channelMeterCanvasXSsl[c] : channelMeterCanvasXLight[c];
}

inline float channelMeterSlotWidth (Skin skin) noexcept
{
    return skin == Skin::ssl ? meterSlotWidthSsl : meterSlotWidthLight;
}

inline float masterMeterCenterX (Skin skin) noexcept
{
    return skin == Skin::ssl ? masterMeterCanvasXSsl : masterMeterCanvasXLight;
}

inline float masterMeterSlotWidth (Skin skin) noexcept
{
    return skin == Skin::ssl ? masterMeterSlotWidthSsl : masterMeterSlotWidthLight;
}

/** Rec / Mute / Solo recess centres (top, middle, bottom) measured from the
    light faceplate: the SVG only maps the bottom recess (Rec-mute-solo-chN),
    and the three baked recesses are evenly stacked 29 px apart. */
inline constexpr float channelButtonCanvasX[6] = { 157.0f, 308.7f, 460.1f, 612.4f, 763.0f, 915.2f };
inline constexpr float channelButtonCanvasY[3] = { 712.0f, 741.0f, 770.0f };

/** Transport button placement from export_ui/coordenadas_imagens.txt (canvas
    px). STOP is exported 103 px wide while the text file lists 102 px, so the
    actual bitmap width is used to keep the keys pixel-aligned. */
inline constexpr int transportButtonCanvasX[6] = { 1137, 1242, 1348, 1457, 1564, 1672 };
constexpr int transportButtonCanvasY = 861;
inline constexpr int transportButtonWidth[6] = { 102, 103, 102, 102, 102, 102 };
constexpr int transportButtonHeight = 76;

/** SSL compressor LED meter sequences (assets/ui3d-ssl/comp-meter,
    30 frames of 34x94; frame 1 = dark, frame 30 = full reduction). The
    export_ui-ssl mapping lists the ch1 rectangle (68,475); per-channel
    X positions below keep the 5 LEDs aligned with the baked dark LEDs of
    the background (measured at X=67 + channel offset). */
inline constexpr float channelCompMeterCanvasX[6] = { 67.0f, 219.0f, 370.0f, 522.0f, 673.0f, 825.0f };
constexpr float compMeterCanvasY = 475.0f;
constexpr float compMeterWidth = 34.0f;
constexpr float compMeterHeight = 94.0f;

// Embedded artwork (assets/ui3d).
const juce::Image& faceplate();
const juce::Image& lyricsPanelImage();
const juce::Image& faderCap();

/** Fader cap bitmap geometry for the active skin. Light cap: 63 x 89 px,
    visible body centred 32.5 px from the left edge. SSL cap: 56 x 80 px,
    visible body centred 28 px from the left edge. */
struct FaderCapLayout
{
    float width;
    float height;
    float bodyCenterFromLeft;
};

inline FaderCapLayout faderCapLayout (Skin skin) noexcept
{
    switch (skin)
    {
        case Skin::ssl:  return FaderCapLayout { 56.0f, 80.0f, 28.5f };
        case Skin::test: return FaderCapLayout { 69.0f, 100.0f, 34.8f };
        case Skin::light:
        default:         return FaderCapLayout { 63.0f, 89.0f, 32.5f };
    }
}

enum class ButtonIcon { rew, stop, play, pause, ffw, rec };
const juce::Image& buttonImage (ButtonIcon icon, bool pressed, bool active);

// Exported tape animation frames (assets/ui3d/tape/Tape_XXXX.png).
int availableTapeFrameCount();
int tapeLoopFrameCount();
juce::Image tapeFrame (int frameNumber);

/** SSL channel compressor meter frame for reductionDb (0..6 dB saturates
    frame 30), keyed to a transparent LED sprite over the background. */
juce::Image compMeterFrame (float reductionDb);

} // namespace seis::skin3d
