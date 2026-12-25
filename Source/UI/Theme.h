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

/** Palette for the light brushed-metal redesign (export_ui light faceplate):
    graphite ink for text/lines over the grey panel, and dark tones over the
    orange waveform display. */
namespace light
{
    inline const juce::Colour panel           { 0xffc0bfbd };
    inline const juce::Colour knobMetalLight  { 0xffe9e8e5 };
    inline const juce::Colour knobMetalDark   { 0xff9c9b98 };
    inline const juce::Colour controlFill     { 0xffd4d3d1 };
    inline const juce::Colour ink             { 0xff1e2023 };
    inline const juce::Colour muted           { 0xff4b4e53 };
    inline const juce::Colour line            { 0xff74767a };
    inline const juce::Colour orangeDisplay   { 0xffbf6734 };
    inline const juce::Colour waveformInk     { 0xff1b110c };
    inline const juce::Colour waveformTrim    { 0xff2b0b08 };
    inline const juce::Colour waveformPunch   { 0xff0c1b2e };
    inline const juce::Colour cream           { 0xfff2e8dc };
}

/** Accent colours for the Analog_01 dark skin: retro green displays and red
    LEDs. */
namespace dark
{
    inline const juce::Colour displayGreen        { 0xff5ef07f };
    inline const juce::Colour displayGreenBright  { 0xffa8ffbc };
    inline const juce::Colour waveformInk         { 0xffc4a484 };
    inline const juce::Colour counterRed          { 0xffff3b30 };
    inline const juce::Colour meterGreen          { 0xff36df63 };
    inline const juce::Colour meterYellow         { 0xffffd23f };
    inline const juce::Colour meterRed            { 0xffff4436 };
}

/** Maps the dark-panel accent colours to deeper equivalents that keep
    contrast on the light metal panel and the orange waveform strip. */
juce::Colour accentOnLight (juce::Colour accent);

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
