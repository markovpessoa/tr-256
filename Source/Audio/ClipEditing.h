#pragma once

#include <vector>

#include "Clip.h"

namespace tr256::clipedit
{

inline constexpr double minClipSeconds = 0.02;
inline constexpr double epsilon = 1.0e-5;

/** Bar length for the 4/4 bar-only grid at the metronome BPM (clamped 30..300). */
double barGridSecondsForBpm (float bpm) noexcept;

/** Nearest bar line (absolute grid) for the given grid length; 0 grid = no-op. */
double snapToGrid (double seconds, double gridSeconds) noexcept;

/** Source-layer time heard at a timeline position inside the clip. */
double sourceTimeAt (const TrackClip& clip, double timelineSeconds) noexcept;

/** Stops a clip edge from crossing a neighbour clip of the same layer while
    keeping the clip inside its full (untrimmed) range. */
void clampTrimRange (const std::vector<TrackClip>& clips, int clipIndex,
                     double& newStartSeconds, double& newEndSeconds) noexcept;

/** Moves the clip to newStart (same length, same source audio content),
    clamped to >= 0 and to the free gap between same-layer neighbours. */
bool moveClip (std::vector<TrackClip>& clips, int clipIndex, double newStartSeconds);

/** Trims the clip within its full range and same-layer neighbours. Keeps the
    timeline-to-source mapping (sourceStart shifts when the left edge moves). */
bool trimClip (std::vector<TrackClip>& clips, int clipIndex,
               double newStartSeconds, double newEndSeconds);

/** Splits the clip at cutSeconds. Returns true when the cut is valid and the
    clip was replaced by two adjacent clips ([start,cut] + [cut,end]) with the
    right piece's sourceStart advanced to the cut source time. */
bool sliceClip (std::vector<TrackClip>& clips, int clipIndex, double cutSeconds);

/** Duplicates the clip in the same layer on the next free slot at/after its
    end. With gridSeconds > 0 the copy starts on the first free grid line at or
    after the original end (snap relative to the bar grid). The copy shares the
    original source region. Returns the new clip index or -1. */
int duplicateClip (std::vector<TrackClip>& clips, int clipIndex, double gridSeconds);

/** Splits every clip that straddles seconds into two adjacent clips on the
    same layer, preserving source mapping, full range, layer and gainDb. */
void splitClipsAtTime (std::vector<TrackClip>& clips, double seconds);

/** Sorts clips by layer then start time (same order used by projects). */
void sortClips (std::vector<TrackClip>& clips);

} // namespace tr256::clipedit
