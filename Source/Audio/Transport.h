#pragma once

#include <juce_core/juce_core.h>

namespace tr256
{

/** Transport modes of the 12-track tape machine. */
enum class TransportState
{
    stopped,
    playing,
    paused,
    recording
};

inline juce::String toString (TransportState state)
{
    switch (state)
    {
        case TransportState::stopped:   return "STOPPED";
        case TransportState::playing:   return "PLAYING";
        case TransportState::paused:    return "PAUSED";
        case TransportState::recording: return "RECORDING";
    }

    return "STOPPED";
}

} // namespace tr256
