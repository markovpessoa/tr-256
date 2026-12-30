#pragma once

#include <juce_core/juce_core.h>

#ifndef TR256_VERSION
 #define TR256_VERSION "0.1.0"
#endif

namespace tr256::app
{
inline const juce::String name    { "TR-256" };
inline const juce::String company { "Markov Audio" };
inline const juce::String model   { "TR-256" };
inline const juce::String version { TR256_VERSION };
}
