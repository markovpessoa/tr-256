#pragma once

#include <cmath>

#include <juce_core/juce_core.h>

namespace tr256
{

inline constexpr float clipGainMinDb = -24.0f;
inline constexpr float clipGainMaxDb = 24.0f;

inline float clampClipGainDb (float gainDb) noexcept
{
    return gainDb < clipGainMinDb ? clipGainMinDb
                                  : (gainDb > clipGainMaxDb ? clipGainMaxDb : gainDb);
}

/** Linear amplitude multiplier for a clip gain stored in dB. */
inline float clipGainLinearForDb (float gainDb) noexcept
{
    return std::pow (10.0f, clampClipGainDb (gainDb) / 20.0f);
}

/** 0..1 position of the clip gain line, with 0 dB at the centre. */
inline float clipGainNormalised (float gainDb) noexcept
{
    return (clampClipGainDb (gainDb) - clipGainMinDb) / (clipGainMaxDb - clipGainMinDb);
}

inline juce::String clipGainDbText (float gainDb)
{
    const float clamped = clampClipGainDb (gainDb);

    if (std::abs (clamped) < 0.05f)
        return "0.0 dB";

    return (clamped > 0.0f ? "+" : "") + juce::String (clamped, 1) + " dB";
}

/** One clip/take region on a track timeline, in seconds. Clips belong to a
    layer (0 = base audio, >= 1 = punch layers). Clips within the same layer
    are kept sorted and non-overlapping, while clips on different layers may
    overlap: the highest layer whose clip covers a moment is the one heard /
    exported there. The audible region is [startSeconds, endSeconds);
    fullStartSeconds/fullEndSeconds remember the untrimmed extent so dragging
    a side back out restores the hidden audio of that take. */
struct TrackClip
{
    double startSeconds { 0.0 };
    double endSeconds { 0.0 };
    double fullStartSeconds { 0.0 };
    double fullEndSeconds { 0.0 };
    /** Source-layer time played at startSeconds. Equal to startSeconds for
        ordinary timeline clips; duplicated/moved clips keep the original source
        start so the same audio content plays at the new timeline position. */
    double sourceStartSeconds { 0.0 };
    int layer { 0 };
    /** Non-destructive clip gain in dB, applied when the clip is played or
        exported (0 dB = unity, clamped to clipGainMinDb..clipGainMaxDb). */
    float gainDb { 0.0f };

    TrackClip() = default;

    TrackClip (double start, double end, int layerIndex = 0)
        : startSeconds (start),
          endSeconds (end),
          fullStartSeconds (start),
          fullEndSeconds (end),
          sourceStartSeconds (start),
          layer (layerIndex)
    {
    }
};

/** Metadata of one extra (punch) audio layer stored in the project file.
    Layer 0 is implicit: it is the base track WAV ("Pista N.wav") starting at
    timeline sample 0. Punch layers live in their own WAV file; offsetSeconds
    is the timeline position of the first sample in that file. */
struct TrackLayerInfo
{
    int index { 1 };
    juce::String file;
    double offsetSeconds { 0.0 };
};

} // namespace tr256
