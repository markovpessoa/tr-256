#include "ClipEditing.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tr256::clipedit
{

namespace
{
    bool clipLess (const TrackClip& a, const TrackClip& b)
    {
        if (a.layer != b.layer)
            return a.layer < b.layer;

        return a.startSeconds < b.startSeconds;
    }

    struct NeighbourBounds
    {
        double previousEnd { 0.0 };
        double nextStart { std::numeric_limits<double>::infinity() };
        bool hasNext { false };
    };

    NeighbourBounds neighbourBoundsFor (const std::vector<TrackClip>& clips, int clipIndex)
    {
        NeighbourBounds bounds;
        const auto& clip = clips[(size_t) clipIndex];

        for (int i = 0; i < (int) clips.size(); ++i)
        {
            if (i == clipIndex)
                continue;

            const auto& other = clips[(size_t) i];

            if (other.layer != clip.layer)
                continue;

            if (other.endSeconds <= clip.startSeconds + epsilon)
                bounds.previousEnd = std::max (bounds.previousEnd, other.endSeconds);
            else if (other.startSeconds >= clip.endSeconds - epsilon)
            {
                if (! bounds.hasNext || other.startSeconds < bounds.nextStart)
                {
                    bounds.nextStart = other.startSeconds;
                    bounds.hasNext = true;
                }
            }
        }

        return bounds;
    }

    bool sameClipPosition (const TrackClip& a, const TrackClip& b)
    {
        return a.layer == b.layer
               && std::abs (a.startSeconds - b.startSeconds) <= 1.0e-7
               && std::abs (a.endSeconds - b.endSeconds) <= 1.0e-7
               && std::abs (a.sourceStartSeconds - b.sourceStartSeconds) <= 1.0e-7;
    }
}

double barGridSecondsForBpm (float bpm) noexcept
{
    const double clamped = (double) std::clamp (bpm, 30.0f, 300.0f);
    return 4.0 * 60.0 / clamped;
}

double snapToGrid (double seconds, double gridSeconds) noexcept
{
    if (gridSeconds <= 1.0e-9 || ! std::isfinite (seconds))
        return seconds;

    return std::round (seconds / gridSeconds) * gridSeconds;
}

double sourceTimeAt (const TrackClip& clip, double timelineSeconds) noexcept
{
    return clip.sourceStartSeconds + (timelineSeconds - clip.startSeconds);
}

void clampTrimRange (const std::vector<TrackClip>& clips, int clipIndex,
                     double& newStartSeconds, double& newEndSeconds) noexcept
{
    if (clipIndex < 0 || clipIndex >= (int) clips.size())
        return;

    const auto& clip = clips[(size_t) clipIndex];
    const double oldStart = clip.startSeconds;
    const double oldEnd = clip.endSeconds;
    const double oldLength = oldEnd - oldStart;

    if (oldLength <= epsilon)
        return;

    const auto bounds = neighbourBoundsFor (clips, clipIndex);
    const double fullStart = std::max (0.0, clip.fullStartSeconds);
    const double fullEnd = std::max (fullStart, clip.fullEndSeconds);
    const double lower = std::max (fullStart, bounds.previousEnd);
    const double upper = bounds.hasNext ? std::min (fullEnd, bounds.nextStart) : fullEnd;

    if (upper - lower <= 1.0e-7)
        return;

    const double minLength = std::min (minClipSeconds, (upper - lower) * 0.5);
    newStartSeconds = std::clamp (newStartSeconds, lower, upper - minLength);
    newEndSeconds = std::clamp (newEndSeconds, lower + minLength, upper);

    if (newEndSeconds < newStartSeconds + minLength)
        newEndSeconds = std::min (upper, newStartSeconds + minLength);

    if (newStartSeconds > newEndSeconds - minLength)
        newStartSeconds = std::max (lower, newEndSeconds - minLength);
}

bool moveClip (std::vector<TrackClip>& clips, int clipIndex, double newStartSeconds)
{
    if (clipIndex < 0 || clipIndex >= (int) clips.size() || ! std::isfinite (newStartSeconds))
        return false;

    auto& clip = clips[(size_t) clipIndex];
    const double length = clip.endSeconds - clip.startSeconds;

    if (length <= epsilon)
        return false;

    const auto bounds = neighbourBoundsFor (clips, clipIndex);
    const double minStart = std::max (0.0, bounds.previousEnd);
    double maxStart = std::numeric_limits<double>::infinity();

    if (bounds.hasNext)
        maxStart = bounds.nextStart - length;

    if (maxStart < minStart)
        maxStart = minStart;

    newStartSeconds = std::clamp (newStartSeconds, minStart, maxStart);

    if (std::abs (newStartSeconds - clip.startSeconds) <= 1.0e-7)
        return false;

    const double shift = newStartSeconds - clip.startSeconds;
    clip.startSeconds = newStartSeconds;
    clip.endSeconds = newStartSeconds + length;
    clip.fullStartSeconds = std::max (0.0, clip.fullStartSeconds + shift);
    clip.fullEndSeconds = clip.fullEndSeconds + shift;
    clip.fullStartSeconds = std::min (clip.fullStartSeconds, clip.startSeconds);
    clip.fullEndSeconds = std::max (clip.fullEndSeconds, clip.endSeconds);
    // sourceStartSeconds stays put: the same source audio moves with the clip.
    return true;
}

bool trimClip (std::vector<TrackClip>& clips, int clipIndex,
               double newStartSeconds, double newEndSeconds)
{
    if (clipIndex < 0 || clipIndex >= (int) clips.size())
        return false;

    auto& clip = clips[(size_t) clipIndex];
    const double oldStart = clip.startSeconds;
    const double oldEnd = clip.endSeconds;

    if (oldEnd - oldStart <= epsilon)
        return false;

    clampTrimRange (clips, clipIndex, newStartSeconds, newEndSeconds);

    if (std::abs (newStartSeconds - oldStart) <= 1.0e-7
        && std::abs (newEndSeconds - oldEnd) <= 1.0e-7)
        return false;

    const double startDelta = newStartSeconds - oldStart;
    clip.startSeconds = newStartSeconds;
    clip.endSeconds = newEndSeconds;
    // Keep the same source audio at the same timeline positions: trimming the
    // left edge inward exposes the source from the cut point onward.
    clip.sourceStartSeconds = std::max (0.0, clip.sourceStartSeconds + startDelta);
    return true;
}

bool sliceClip (std::vector<TrackClip>& clips, int clipIndex, double cutSeconds)
{
    if (clipIndex < 0 || clipIndex >= (int) clips.size() || ! std::isfinite (cutSeconds))
        return false;

    const auto source = clips[(size_t) clipIndex];
    const double length = source.endSeconds - source.startSeconds;

    if (length <= epsilon)
        return false;

    const double minLength = std::min (minClipSeconds, length * 0.25);

    if (cutSeconds <= source.startSeconds + minLength
        || cutSeconds >= source.endSeconds - minLength)
        return false;

    TrackClip left = source;
    left.endSeconds = cutSeconds;

    TrackClip right = source;
    right.startSeconds = cutSeconds;
    right.sourceStartSeconds = source.sourceStartSeconds + (cutSeconds - source.startSeconds);

    clips[(size_t) clipIndex] = left;
    clips.insert (clips.begin() + clipIndex + 1, right);
    sortClips (clips);
    return true;
}

int duplicateClip (std::vector<TrackClip>& clips, int clipIndex, double gridSeconds)
{
    if (clipIndex < 0 || clipIndex >= (int) clips.size())
        return -1;

    const TrackClip source = clips[(size_t) clipIndex];
    const double length = source.endSeconds - source.startSeconds;

    if (length <= epsilon)
        return -1;

    const bool useGrid = gridSeconds > 1.0e-6 && std::isfinite (gridSeconds);
    double candidate = source.endSeconds;

    if (useGrid)
    {
        candidate = std::ceil ((source.endSeconds - 1.0e-9) / gridSeconds) * gridSeconds;

        if (candidate < source.endSeconds - 1.0e-9)
            candidate += gridSeconds;
    }

    candidate = std::max (0.0, candidate);

    // Find the next free slot on this layer (never overlaps another clip of the
    // same layer; touching boundaries are fine). Grid snap keeps the copy on a
    // bar boundary relative to the timeline.
    for (int guard = 0; guard < 10000; ++guard)
    {
        double blockerEnd = -1.0;
        const double candidateEnd = candidate + length;

        for (int i = 0; i < (int) clips.size(); ++i)
        {
            const auto& other = clips[(size_t) i];

            if (other.layer != source.layer)
                continue;

            if (candidate < other.endSeconds - epsilon
                && candidateEnd > other.startSeconds + epsilon)
            {
                blockerEnd = std::max (blockerEnd, other.endSeconds);
            }
        }

        if (blockerEnd < 0.0)
            break;

        if (useGrid)
            candidate = std::ceil ((blockerEnd - 1.0e-9) / gridSeconds) * gridSeconds;
        else
            candidate = blockerEnd;

        if (guard == 9999)
            return -1;
    }

    TrackClip copy = source;
    const double shift = candidate - source.startSeconds;
    copy.startSeconds = candidate;
    copy.endSeconds = candidate + length;
    copy.fullStartSeconds = source.fullStartSeconds + shift;
    copy.fullEndSeconds = source.fullEndSeconds + shift;
    copy.sourceStartSeconds = source.sourceStartSeconds;

    clips.push_back (copy);
    sortClips (clips);

    for (int i = 0; i < (int) clips.size(); ++i)
        if (sameClipPosition (clips[(size_t) i], copy))
            return i;

    return -1;
}

void splitClipsAtTime (std::vector<TrackClip>& clips, double seconds)
{
    if (! std::isfinite (seconds))
        return;

    std::vector<TrackClip> split;
    split.reserve (clips.size() * 2);
    bool changed = false;

    for (auto clip : clips)
    {
        if (seconds > clip.startSeconds + epsilon && seconds < clip.endSeconds - epsilon)
        {
            TrackClip right = clip;
            clip.endSeconds = seconds;
            right.startSeconds = seconds;
            right.sourceStartSeconds = clip.sourceStartSeconds + (seconds - clip.startSeconds);
            split.push_back (clip);
            split.push_back (right);
            changed = true;
        }
        else
        {
            split.push_back (clip);
        }
    }

    if (changed)
    {
        clips.swap (split);
        sortClips (clips);
    }
}

void sortClips (std::vector<TrackClip>& clips)
{
    std::sort (clips.begin(), clips.end(), clipLess);
}

} // namespace tr256::clipedit
