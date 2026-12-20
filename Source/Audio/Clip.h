#pragma once

namespace seis
{

/** One clip/overdub region on a track timeline, in seconds. Clips on a track
    are kept sorted and non-overlapping. The audible region is
    [startSeconds, endSeconds); fullStartSeconds/fullEndSeconds remember the
    untrimmed extent so dragging a side back out restores the hidden audio. */
struct TrackClip
{
    double startSeconds { 0.0 };
    double endSeconds { 0.0 };
    double fullStartSeconds { 0.0 };
    double fullEndSeconds { 0.0 };

    TrackClip() = default;

    TrackClip (double start, double end)
        : startSeconds (start),
          endSeconds (end),
          fullStartSeconds (start),
          fullEndSeconds (end)
    {
    }
};

} // namespace seis
