#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace seis
{

/** Converts a UTF-8 literal to juce::String (accented Portuguese labels). */
inline juce::String utf8 (const char* text)
{
    return juce::String::fromUTF8 (text);
}

namespace theme
{

/** Palette sampled from the HTML panel (gravador-6-pistas-v3.html). */
namespace colours
{
    inline const juce::Colour windowBackground { 0xff0e1016 };
    inline const juce::Colour bg             { 0xff171a24 };
    inline const juce::Colour stroke         { 0xff444a63 };
    inline const juce::Colour stroke2        { 0xff2c3146 };
    inline const juce::Colour text           { 0xffe6e9f4 };
    inline const juce::Colour mute           { 0xff8b92ad };
    inline const juce::Colour dim            { 0xff2a2e42 };
    inline const juce::Colour coral          { 0xfff0455e };
    inline const juce::Colour blue           { 0xff5b8cff };
    inline const juce::Colour green          { 0xff2fe3a2 };
    inline const juce::Colour orange         { 0xfff0884a };
    inline const juce::Colour tick           { 0xff4a506b };
    inline const juce::Colour vuTicks        { 0xff6a7190 };
}

enum class Weight { regular, medium, semibold };

/** Rubik (embedded TTF) with optional tracking (CSS letter-spacing / em). */
juce::Font font (Weight weight, float height, float tracking = 0.0f);

/** Digital Display (embedded 7-segment style TTF) used by the tape counter. */
juce::Font displayFont (float height);

float textWidth (const juce::Font& f, const juce::String& text);

void drawText (juce::Graphics& g,
               const juce::String& text,
               juce::Rectangle<float> area,
               juce::Justification justification,
               const juce::Font& f,
               juce::Colour colour);

/** Rounded outline used by every .panel in the design. */
void drawPanel (juce::Graphics& g, juce::Rectangle<float> area,
                float radius = 12.0f, float thickness = 1.5f,
                juce::Colour colour = colours::stroke);

void drawDot (juce::Graphics& g, juce::Point<float> centre, float diameter, juce::Colour colour);

/** Uppercase muted title with the small coloured dot (h3 in the design). */
void drawSectionTitle (juce::Graphics& g, juce::Rectangle<float> area,
                       const juce::String& title, juce::Colour dotColour);

} // namespace theme
} // namespace seis
