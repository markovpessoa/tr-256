#pragma once

#include <juce_core/juce_core.h>

#ifndef SEIS_VERSION
 #define SEIS_VERSION "0.1.0"
#endif

namespace seis::app
{
inline const juce::String name    { "Seis" };
inline const juce::String company { "Markov Audio" };
inline const juce::String model   { "Seis-6" };
inline const juce::String version { SEIS_VERSION };
}
