#pragma once

namespace seis
{

/** One clip/overdub region on a track timeline, in seconds. Clips on a track
    are kept sorted and non-overlapping. */
struct TrackClip
{
    double startSeconds { 0.0 };
    double endSeconds { 0.0 };
};

} // namespace seis
