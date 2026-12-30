#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace tr256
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
    inline juce::Colour windowBackground { 0xff0e1016 };
    inline juce::Colour bg             { 0xff171a24 };
    inline juce::Colour stroke         { 0xff444a63 };
    inline juce::Colour stroke2        { 0xff2c3146 };
    inline juce::Colour text           { 0xffe6e9f4 };
    inline juce::Colour mute           { 0xff8b92ad };
    inline juce::Colour dim            { 0xff2a2e42 };
    inline juce::Colour coral          { 0xfff0455e };
    inline juce::Colour blue           { 0xff5b8cff };
    inline juce::Colour green          { 0xff2fe3a2 };
    inline juce::Colour orange         { 0xfff0884a };
    inline juce::Colour tick           { 0xff4a506b };
    inline juce::Colour vuTicks        { 0xff6a7190 };
}

/** Palette for the light brushed-metal redesign (export_ui light faceplate):
    graphite ink for text/lines over the grey panel, and dark tones over the
    orange waveform display. */
namespace light
{
    inline juce::Colour panel           { 0xffc0bfbd };
    inline juce::Colour knobMetalLight  { 0xffe9e8e5 };
    inline juce::Colour knobMetalDark   { 0xff9c9b98 };
    inline juce::Colour controlFill     { 0xffd4d3d1 };
    inline juce::Colour ink             { 0xff1e2023 };
    inline juce::Colour muted           { 0xff4b4e53 };
    inline juce::Colour line            { 0xff74767a };
    inline juce::Colour orangeDisplay   { 0xffbf6734 };
    inline juce::Colour waveformInk     { 0xff1b110c };
    inline juce::Colour waveformTrim    { 0xff2b0b08 };
    inline juce::Colour waveformPunch   { 0xff0c1b2e };
    inline juce::Colour cream           { 0xfff2e8dc };
}

/** Accent colours for the Analog_01 dark skin: retro green displays and red
    LEDs. */
namespace dark
{
    inline juce::Colour displayGreen        { 0xff5ef07f };
    inline juce::Colour displayGreenBright  { 0xffa8ffbc };
    inline juce::Colour waveformInk         { 0xffc4a484 };
    inline juce::Colour counterRed          { 0xffff3b30 };
    inline juce::Colour meterGreen          { 0xff36df63 };
    inline juce::Colour meterYellow         { 0xffffd23f };
    inline juce::Colour meterRed            { 0xffff4436 };
}

/** Resets every palette colour above to its compiled default. */
void resetSkinColors();

/** Resets to defaults and loads optional `colors.json` overrides from a skin
    folder. Missing file, invalid JSON or invalid colour strings keep the
    defaults for those entries. Returns true when at least one colour was
    applied. */
bool loadSkinColorsFile (const juce::File& colorsFile);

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
} // namespace tr256
