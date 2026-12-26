#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace seis::skin3d
{

/** Faceplate skins. Analog_01 is the only active skin while the Light theme
    is temporarily retired (the Light enum/assets/code stay dormant for its
    future rebuild; setActiveSkin always resolves to Analog_01). */
enum class Skin { light, analog01 };

Skin activeSkin() noexcept;
void setActiveSkin (Skin skin) noexcept;
const char* skinDisplayName (Skin skin) noexcept;
inline bool isDark() noexcept { return activeSkin() != Skin::light; }

/** Colour used for a track's clip lanes (Solo) and its number badge. */
juce::Colour clipColourForTrack (int track);

/** Twelve predefined channel colours (badge + Solo clip lanes), indexed 0..11.
    The first six match the historical per-channel default palette. */
juce::Colour channelColourForIndex (int colourIndex);
const char* channelColourNameForIndex (int colourIndex);

/** Exported knob rotation sequences (100 logical frames per series, frame 1 =
    value 0 and frame 100 = value 1). Analog_01 has dedicated sequences for
    every channel, reverb and master control (19 series). */
enum class KnobSeries
{
    input, hpf, high, mid, low, comp, reverb, pan, other,
    reverbLevel, reverbTime, reverbPreDelay, reverbTone,
    masterHigh, masterMid, masterLow, masterComp, masterSat,
    masterGainOut, masterMonitorOut
};
juce::Image knobFrame (KnobSeries series, float normalizedValue);

/** Bounds of an Analog_01 knob sprite in canvas coordinates, centered on the
    knob hitbox read from the external areas_clique.svg (channel is 0..5 for
    track knobs; ignored for reverb/master controls). Empty when the SVG or
    the external knob artwork is unavailable, so callers can fall back to the
    legacy Bounds mapping. */
juce::Rectangle<int> analog01KnobSpriteBounds (KnobSeries series, int channel);

/** Skin preference file (app data folder / Seis / skin.txt). While Light is
    retired, readPersistedSkin always returns Analog_01 and persistSkin writes
    "Analog_01". */
juce::File skinPreferenceFile();
Skin readPersistedSkin();
void persistSkin (Skin skin);

/** Optional external override folders next to the executable (or cwd):
    skins/light and skins/Analog_01 (legacy skins/teste also accepted).
    Missing files fall back to the embedded artwork. reloadExternalAssets()
    invalidates all image caches so edited PNGs can be picked up without
    restarting. */
void reloadExternalAssets() noexcept;
bool hasExternalSkinFolder (Skin skin);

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

/** Analog_01 channel knobs (from the old export_ui-teste export): paired
    layout with the INPUT/HPF row moved ~6 px up; measured from the export
    SVG. */
inline constexpr KnobCenter channelKnobCentersAnalog01[6][8] = {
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

    if (skin == Skin::analog01)
        return channelKnobCentersAnalog01[c][s];

    return channelKnobCentersLight[c][s];
}

/** Legacy/fallback knob hit box: 70x70 for the old Analog_01 export,
    62x62 for Light. New Analog_01 sprites use the SVG-centered bounds
    returned by analog01KnobSpriteBounds(). */
inline float knobOverlayBox (Skin skin) noexcept
{
    return skin == Skin::analog01 ? 70.0f : 62.0f;
}

/** Top-left placement (canvas coordinates) taken from the Analog_01 export
    coordenadas_imagens.txt Bounds for each unique knob. Channel bounds
    correspond to channel 4 and are shifted by the channel offsets below. */
inline KnobCenter analog01KnobBoundsTopLeft (KnobSeries series) noexcept
{
    static constexpr KnobCenter bounds[20] = {
        { 510.0f, 116.0f },  // input
        { 574.0f, 116.0f },  // HPF
        { 509.0f, 226.0f },  // eq high
        { 569.0f, 303.0f },  // eq mid
        { 508.0f, 385.0f },  // eq low
        { 568.0f, 478.0f },  // comp
        { 509.0f, 584.0f },  // ch reverb
        { 569.0f, 584.0f },  // pan
        { 510.0f, 116.0f },  // unused
        { 973.0f, 91.0f },   // reverb level
        { 1053.0f, 91.0f },  // reverb time
        { 973.0f, 175.0f },  // reverb pre-delay
        { 1053.0f, 175.0f }, // reverb tone
        { 1055.0f, 519.0f }, // master high (new master SVG centre 1089.58,554.31)
        { 1055.0f, 380.0f }, // master mid (absent from the new master layout)
        { 961.0f, 519.0f },  // master low (new master SVG centre 995.76,554.31)
        { 1006.0f, 416.0f }, // master comp (new master SVG centre 1041.44,450.53)
        { 1007.0f, 613.0f }, // master sat (new master SVG centre 1041.76,648.29)
        { 1007.0f, 700.0f }, // master gain out (new master SVG centre 1041.76,735.36)
        { 1007.0f, 817.0f }  // master monitor out (new master SVG centre 1041.76,851.81)
    };

    return bounds[(size_t) juce::jlimit (0, 19, (int) series)];
}

inline KnobCenter analog01ChannelKnobTopLeft (int channel, int slot) noexcept
{
    static constexpr float channelOffsets[6] = {
        -454.75f, -303.09f, -151.46f, 0.0f, 151.64f, 303.21f
    };

    const int c = juce::jlimit (0, 5, channel);
    const int s = juce::jlimit (0, 7, slot);
    const auto base = analog01KnobBoundsTopLeft ((KnobSeries) s);
    return { base.x + channelOffsets[c], base.y };
}

inline constexpr KnobCenter reverbLevelCenter { 1005.30f, 126.16f };
inline constexpr KnobCenter reverbTimeCenter { 1084.42f, 126.16f };
inline constexpr KnobCenter reverbPreDelayCenter { 1005.30f, 208.27f };
inline constexpr KnobCenter reverbToneCenter { 1084.42f, 208.27f };

inline constexpr KnobCenter analog01ReverbLevelCenter { 1005.30f, 121.94f };
inline constexpr KnobCenter analog01ReverbTimeCenter { 1085.91f, 121.94f };
inline constexpr KnobCenter analog01ReverbPreDelayCenter { 1005.30f, 205.28f };
inline constexpr KnobCenter analog01ReverbToneCenter { 1085.91f, 205.28f };

inline KnobCenter reverbLevelCenterFor (Skin skin) noexcept
{
    return skin == Skin::analog01 ? analog01ReverbLevelCenter : reverbLevelCenter;
}

inline KnobCenter reverbTimeCenterFor (Skin skin) noexcept
{
    return skin == Skin::analog01 ? analog01ReverbTimeCenter : reverbTimeCenter;
}

inline KnobCenter reverbPreDelayCenterFor (Skin skin) noexcept
{
    return skin == Skin::analog01 ? analog01ReverbPreDelayCenter : reverbPreDelayCenter;
}

inline KnobCenter reverbToneCenterFor (Skin skin) noexcept
{
    return skin == Skin::analog01 ? analog01ReverbToneCenter : reverbToneCenter;
}

inline constexpr KnobCenter masterHighCenter { 1008.70f, 352.62f };
inline constexpr KnobCenter masterMidCenter { 1084.14f, 409.38f };
inline constexpr KnobCenter masterLowCenter { 1008.65f, 478.97f };
inline constexpr KnobCenter masterCompCenter { 1084.12f, 547.61f };
inline constexpr KnobCenter masterSatCenter { 1008.70f, 620.91f };
inline constexpr KnobCenter masterGainOutCenter { 1041.76f, 735.36f };
inline constexpr KnobCenter masterMonitorOutCenter { 1041.76f, 851.81f };

/** VU needle pivots (export_ui/areas_clique.svg VU-center-L/R) and needle
    radius to the printed scale arc. */
struct VuCenter
{
    float x;
    float y;
};

inline constexpr VuCenter vuLeftCenter { 1292.07f, 648.34f };
inline constexpr VuCenter vuRightCenter { 1612.11f, 648.34f };
constexpr float vuNeedleLength = 140.0f;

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
inline constexpr float channelFaderCanvasXAnalog01[6] = { 121.53f, 273.12f, 424.70f, 576.28f, 727.87f, 879.44f };
constexpr float channelFaderTopCanvasY = 698.44f;
constexpr float channelFaderBottomCanvasY = 915.91f;
constexpr float masterFaderCanvasX = 1044.0f;
constexpr float masterFaderCanvasXAnalog01 = 1044.77f;
constexpr float masterFaderTopCanvasY = 698.44f;
constexpr float masterFaderBottomCanvasY = 915.91f;

inline float channelFaderCenterX (Skin skin, int channel) noexcept
{
    const int c = juce::jlimit (0, 5, channel);
    return skin == Skin::analog01 ? channelFaderCanvasXAnalog01[c] : channelFaderCanvasX[c];
}

inline float masterFaderCenterX (Skin skin) noexcept
{
    return skin == Skin::analog01 ? masterFaderCanvasXAnalog01 : masterFaderCanvasX;
}

/** Fader travel read from the external areas_clique.svg (`fader-path-ch1..6`
    and `fader-path-master`). The fader cap centre follows [topY, bottomY]
    along centerX (topY = value 1, bottomY = value 0 in logical canvas
    coordinates). */
struct FaderTrackLayout
{
    float centerX;
    float topY;
    float bottomY;
};

/** Reads the external areas_clique.svg fader path for the selected skin.
    Returns false when the SVG or the path is unavailable so callers keep the
    legacy measured fader bounds. */
bool svgFaderTrack (Skin skin, bool master, int channel, FaderTrackLayout& out);

/** Raw SVG path geometry in logical canvas coordinates (e.g. Meter-Master or
    Limiter Gain reduction). Returns false when the id is absent. */
bool svgPathBounds (Skin skin, const juce::String& id, juce::Rectangle<float>& out);

/** True when an external areas_clique.svg was parsed for the selected skin
    (so missing hitboxes mean "no control in this skin layout" instead of
    falling back to the legacy embedded coordinates). */
bool hasSvgMapping (Skin skin);

/** SSL-style Bus Comp meter geometry from the external areas_clique.svg:
    `bus-comp-screen` is the clip rectangle and `bus-comp-center` the needle
    pivot (in logical canvas coordinates). */
struct BusCompMeterLayout
{
    juce::Rectangle<float> screen;
    juce::Point<float> pivot;
};

bool svgBusCompMeter (Skin skin, BusCompMeterLayout& out);

/** VU screen clipping boxes (`UV-L`/`UV-R`) and needle pivots
    (`VU-center-L/R`) from the external areas_clique.svg. The screen boxes
    include only the visible meter face so the needle's lower part (pivot
    below the screen) is clipped like the Bus Comp meter. */
struct VuMeterLayout
{
    juce::Rectangle<float> leftScreen;
    juce::Rectangle<float> rightScreen;
    juce::Point<float> leftPivot;
    juce::Point<float> rightPivot;
};

bool svgVuMeters (Skin skin, VuMeterLayout& out);

/** Bus Comp meter scale: printed ticks 0 / 4 / 8 / 12 / 16 / 20 dB.
    Angles measured clockwise from vertical against the printed tick marks and
    pivot (`bus-comp-center`) of the Analog_01 background; the printed scale
    is slightly non-linear, so the needle interpolates piecewise between ticks. */
inline constexpr float busCompMeterFullScaleDb = 20.0f;

struct BusCompScalePoint
{
    float db;
    float angleDeg;
};

inline constexpr BusCompScalePoint busCompScale[] = {
    { 0.0f, -46.50f },
    { 4.0f, -28.90f },
    { 8.0f, -10.95f },
    { 12.0f, 7.00f },
    { 16.0f, 25.45f },
    { 20.0f, 45.00f }
};

inline float busCompNeedleAngleDeg (float reductionDb) noexcept
{
    reductionDb = juce::jmax (0.0f, reductionDb);
    constexpr int n = (int) (sizeof (busCompScale) / sizeof (busCompScale[0]));

    if (reductionDb >= busCompScale[n - 1].db)
        return busCompScale[n - 1].angleDeg;

    for (int i = 0; i + 1 < n; ++i)
    {
        const auto& a = busCompScale[i];
        const auto& b = busCompScale[i + 1];

        if (reductionDb <= b.db)
        {
            const float t = b.db > a.db ? (reductionDb - a.db) / (b.db - a.db) : 0.0f;
            return a.angleDeg + t * (b.angleDeg - a.angleDeg);
        }
    }

    return busCompScale[n - 1].angleDeg;
}

/** LED meter slots baked into each faceplate (export_ui-def vs Analog_01).
    Light slots are 18.34 px wide at the original centers; Analog_01 slots
    are ~15.9 px wide at slightly shifted centers, and the master slot is
    23.95 px (Light) or 29.60 px (Analog_01). */
inline constexpr float channelMeterCanvasXLight[6] = { 79.96f, 231.88f, 383.18f, 534.78f, 686.45f, 838.29f };
inline constexpr float channelMeterCanvasXAnalog01[6] = { 83.28f, 234.90f, 386.57f, 538.14f, 689.75f, 841.35f };
constexpr float masterMeterCanvasXLight = 998.995f;
constexpr float masterMeterCanvasXAnalog01 = 999.00f;
constexpr float meterSlotTopCanvasY = 698.90f;
constexpr float meterSlotBottomCanvasY = 915.35f;
constexpr float meterSlotWidthLight = 18.34f;
constexpr float meterSlotWidthAnalog01 = 15.90f;
constexpr float masterMeterSlotWidthLight = 23.95f;
constexpr float masterMeterSlotWidthAnalog01 = 29.60f;

inline bool usesWideMeterLayout (Skin skin) noexcept
{
    return skin == Skin::analog01;
}

inline float channelMeterCenterX (Skin skin, int channel) noexcept
{
    const int c = juce::jlimit (0, 5, channel);
    return usesWideMeterLayout (skin) ? channelMeterCanvasXAnalog01[c] : channelMeterCanvasXLight[c];
}

inline float channelMeterSlotWidth (Skin skin) noexcept
{
    return usesWideMeterLayout (skin) ? meterSlotWidthAnalog01 : meterSlotWidthLight;
}

inline float masterMeterCenterX (Skin skin) noexcept
{
    return usesWideMeterLayout (skin) ? masterMeterCanvasXAnalog01 : masterMeterCanvasXLight;
}

inline float masterMeterSlotWidth (Skin skin) noexcept
{
    return usesWideMeterLayout (skin) ? masterMeterSlotWidthAnalog01 : masterMeterSlotWidthLight;
}

/** Rec / Mute / Solo recess centres (top, middle, bottom) measured from the
    light faceplate; Analog_01 uses its own vector fallback positions and
    external sprite origins below. */
inline constexpr float channelButtonCanvasX[6] = { 157.0f, 308.7f, 460.1f, 612.4f, 763.0f, 915.2f };
inline constexpr float channelButtonCanvasY[3] = { 712.0f, 741.0f, 770.0f };
inline constexpr float channelButtonCanvasXAnalog01[6] = { 168.5f, 319.5f, 471.5f, 623.5f, 774.5f, 926.5f };
inline constexpr float channelButtonCanvasYAnalog01[3] = { 720.5f, 755.0f, 790.0f };

inline float channelButtonCenterX (Skin skin, int channel) noexcept
{
    const int c = juce::jlimit (0, 5, channel);
    return skin == Skin::analog01 ? channelButtonCanvasXAnalog01[c] : channelButtonCanvasX[c];
}

inline float channelButtonCenterY (Skin skin, int row) noexcept
{
    const int r = juce::jlimit (0, 2, row);
    return skin == Skin::analog01 ? channelButtonCanvasYAnalog01[r] : channelButtonCanvasY[r];
}

/** Transport button placement from export_ui/coordenadas_imagens.txt (canvas
    px). STOP is exported 103 px wide while the text file lists 102 px, so the
    actual bitmap width is used to keep the keys pixel-aligned. */
inline constexpr int transportButtonCanvasX[6] = { 1137, 1242, 1348, 1457, 1564, 1672 };
constexpr int transportButtonCanvasY = 861;
inline constexpr int transportButtonWidth[6] = { 102, 103, 102, 102, 102, 102 };
constexpr int transportButtonHeight = 76;

/** Analog_01 compressor LED meter sequences (assets/ui3d-Analog_01/comp-meter,
    30 frames of 17x74, LED column only). The frame for a given gain reduction
    is calibrated to the printed faceplate scale 3/6/10/14/20 dB (1..5 LEDs).
    Per-channel X positions and Y=485 keep the 5 LEDs pixel-aligned with the
    baked dark LED sockets of the current background. */
inline constexpr float channelCompMeterCanvasX[6] = { 76.0f, 227.0f, 379.0f, 531.0f, 682.0f, 834.0f };
constexpr float compMeterCanvasY = 485.0f;
constexpr float compMeterWidth = 17.0f;
constexpr float compMeterHeight = 74.0f;

// Embedded artwork (assets/ui3d).
const juce::Image& faceplate();
const juce::Image& lyricsPanelImage();
const juce::Image& faderCap();

/** Fader cap bitmap geometry for the active skin. Light cap: 63 x 89 px,
    visible body centred 32.5 px from the left edge. Analog_01 cap: 69 x 100
    px, visible body centred 34.8 px from the left edge. */
struct FaderCapLayout
{
    float width;
    float height;
    float bodyCenterFromLeft;
};

FaderCapLayout faderCapLayout (Skin skin) noexcept;

enum class ButtonIcon { rew, stop, play, pause, ffw, rec };
const juce::Image& buttonImage (ButtonIcon icon, bool pressed, bool active);

/** Analog_01 Rec / Mute / Solo channel button sprites from the updated
    export (skins/<skin>/ch-{rec,mute,solo}-button/*.png, embedded fallback)
    plus the optional Eq IN button; legacy {rec,mute,solo}-button folders
    are still accepted as external fallback. Null image means no artwork. */
enum class ChannelButton { rec, mute, solo, eqIn };
const juce::Image& channelButtonImage (ChannelButton button, bool pressed, bool active);

/** Canvas placement of a channel button sprite; empty when the skin has
    no artwork for that button. Current Analog_01 sprites are aligned to
    the updated background (X=152..910, rows Y=704/738/773); legacy
    external old-style skins keep the previous remapped origins. */
juce::Rectangle<float> channelButtonSpriteBounds (Skin skin, ChannelButton button, int channel);

/** Canvas placement of the optional external Eq IN button for a channel
    (Analog_01): uses the Eq-in-button Bounds from coordenadas_imagens.txt
    for channel 1 and repeats it across the six strips. Empty when the skin
    has no Eq-in-button artwork. */
juce::Rectangle<int> eqInButtonSpriteBounds (Skin skin, int channel);

// Exported tape animation frames (assets/ui3d/tape/Tape_XXXX.png).
int availableTapeFrameCount();
int tapeLoopFrameCount();
juce::Image tapeFrame (int frameNumber);

/** Analog_01 channel compressor meter frame for the printed 0..20 dB
    calibration (anchors 3/6/10/14/20 dB -> 1..5 LEDs; frames 1..30). */
juce::Image compMeterFrame (float reductionDb);

} // namespace seis::skin3d
