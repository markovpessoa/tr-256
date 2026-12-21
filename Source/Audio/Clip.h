#pragma once

#include <juce_core/juce_core.h>

namespace seis
{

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

} // namespace seis
