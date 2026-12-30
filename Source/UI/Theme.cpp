#include "Theme.h"

#include <TR256Data.h>

namespace tr256::theme
{

namespace
{
    juce::Typeface::Ptr typefaceFor (Weight weight)
    {
        static const juce::Typeface::Ptr regular = juce::Typeface::createSystemTypefaceFor (
            tr256::assets::RubikRegular_ttf, (size_t) tr256::assets::RubikRegular_ttfSize);
        static const juce::Typeface::Ptr medium = juce::Typeface::createSystemTypefaceFor (
            tr256::assets::RubikMedium_ttf, (size_t) tr256::assets::RubikMedium_ttfSize);
        static const juce::Typeface::Ptr semibold = juce::Typeface::createSystemTypefaceFor (
            tr256::assets::RubikSemiBold_ttf, (size_t) tr256::assets::RubikSemiBold_ttfSize);

        switch (weight)
        {
            case Weight::medium:   return medium;
            case Weight::semibold: return semibold;
            case Weight::regular:
            default:               return regular;
        }
    }

    bool parseColourText (juce::String text, juce::Colour& out)
    {
        text = text.trim();

        if (text.startsWithChar ('#'))
            text = text.substring (1);
        else if (text.startsWithIgnoreCase ("0x"))
            text = text.substring (2);

        if (text.length() != 3 && text.length() != 6 && text.length() != 8)
            return false;

        for (auto c : text)
        {
            const bool hex = (c >= '0' && c <= '9')
                             || (c >= 'a' && c <= 'f')
                             || (c >= 'A' && c <= 'F');

            if (! hex)
                return false;
        }

        if (text.length() == 3)
        {
            const auto r = text.substring (0, 1).getHexValue32() * 17;
            const auto g = text.substring (1, 2).getHexValue32() * 17;
            const auto b = text.substring (2, 3).getHexValue32() * 17;
            out = juce::Colour ((juce::uint8) r, (juce::uint8) g, (juce::uint8) b);
            return true;
        }

        const auto value = (juce::uint32) text.getHexValue32();

        if (text.length() == 6)
            out = juce::Colour (0xff000000u | value);
        else
            out = juce::Colour (value); // #AARRGGBB

        return true;
    }

    void applyColourKey (const juce::DynamicObject* obj, const char* key,
                         juce::Colour& target, bool& any)
    {
        if (obj == nullptr)
            return;

        const auto value = obj->getProperty (juce::Identifier (key));

        if (! value.isString())
            return;

        juce::Colour parsed;

        if (parseColourText (value.toString(), parsed))
        {
            target = parsed;
            any = true;
        }
    }

    /** Applies the descriptive key and, when absent/invalid, the legacy
        color-named alias. The descriptive key always wins when both exist. */
    void applyColourKey (const juce::DynamicObject* obj, const char* key,
                         const char* legacyKey, juce::Colour& target, bool& any)
    {
        if (obj == nullptr)
            return;

        if (legacyKey != nullptr)
            applyColourKey (obj, legacyKey, target, any);

        applyColourKey (obj, key, target, any);
    }

    const juce::DynamicObject* sectionObject (const juce::DynamicObject* root, const char* name)
    {
        if (root == nullptr)
            return nullptr;

        const auto value = root->getProperty (juce::Identifier (name));
        return value.getDynamicObject();
    }
}

void resetSkinColors()
{
    colours::windowBackground = juce::Colour (0xff0e1016);
    colours::bg               = juce::Colour (0xff171a24);
    colours::stroke           = juce::Colour (0xff444a63);
    colours::stroke2          = juce::Colour (0xff2c3146);
    colours::text             = juce::Colour (0xffe6e9f4);
    colours::mute             = juce::Colour (0xff8b92ad);
    colours::dim              = juce::Colour (0xff2a2e42);
    colours::coral            = juce::Colour (0xfff0455e);
    colours::blue             = juce::Colour (0xff5b8cff);
    colours::green            = juce::Colour (0xff2fe3a2);
    colours::orange           = juce::Colour (0xfff0884a);
    colours::tick             = juce::Colour (0xff4a506b);
    colours::vuTicks          = juce::Colour (0xff6a7190);

    light::panel              = juce::Colour (0xffc0bfbd);
    light::knobMetalLight     = juce::Colour (0xffe9e8e5);
    light::knobMetalDark      = juce::Colour (0xff9c9b98);
    light::controlFill        = juce::Colour (0xffd4d3d1);
    light::ink                = juce::Colour (0xff1e2023);
    light::muted              = juce::Colour (0xff4b4e53);
    light::line               = juce::Colour (0xff74767a);
    light::orangeDisplay      = juce::Colour (0xffbf6734);
    light::waveformInk        = juce::Colour (0xff1b110c);
    light::waveformTrim       = juce::Colour (0xff2b0b08);
    light::waveformPunch      = juce::Colour (0xff0c1b2e);
    light::cream              = juce::Colour (0xfff2e8dc);

    dark::displayGreen        = juce::Colour (0xff5ef07f);
    dark::displayGreenBright  = juce::Colour (0xffa8ffbc);
    dark::waveformInk         = juce::Colour (0xffc4a484);
    dark::counterRed          = juce::Colour (0xffff3b30);
    dark::meterGreen          = juce::Colour (0xff36df63);
    dark::meterYellow         = juce::Colour (0xffffd23f);
    dark::meterRed            = juce::Colour (0xffff4436);
}

bool loadSkinColorsFile (const juce::File& colorsFile)
{
    resetSkinColors();

    if (! colorsFile.existsAsFile())
        return false;

    const auto parsed = juce::JSON::parse (colorsFile.loadFileAsString());
    auto* root = parsed.getDynamicObject();

    if (root == nullptr)
        return false;

    bool any = false;

    if (auto* obj = sectionObject (root, "colours"))
    {
        applyColourKey (obj, "windowBackground", colours::windowBackground, any);
        applyColourKey (obj, "panelBackground", "bg", colours::bg, any);
        applyColourKey (obj, "border", "stroke", colours::stroke, any);
        applyColourKey (obj, "borderSubtle", "stroke2", colours::stroke2, any);
        applyColourKey (obj, "textPrimary", "text", colours::text, any);
        applyColourKey (obj, "textMuted", "mute", colours::mute, any);
        applyColourKey (obj, "surfaceInset", "dim", colours::dim, any);
        applyColourKey (obj, "accentPrimary", "coral", colours::coral, any);
        applyColourKey (obj, "accentSecondary", "blue", colours::blue, any);
        applyColourKey (obj, "accentPositive", "green", colours::green, any);
        applyColourKey (obj, "accentEffect", "orange", colours::orange, any);
        applyColourKey (obj, "timelineTick", "tick", colours::tick, any);
        applyColourKey (obj, "meterTick", "vuTicks", colours::vuTicks, any);
    }

    if (auto* obj = sectionObject (root, "light"))
    {
        applyColourKey (obj, "panelBackground", "panel", light::panel, any);
        applyColourKey (obj, "knobHighlight", "knobMetalLight", light::knobMetalLight, any);
        applyColourKey (obj, "knobShadow", "knobMetalDark", light::knobMetalDark, any);
        applyColourKey (obj, "controlBackground", "controlFill", light::controlFill, any);
        applyColourKey (obj, "textPrimary", "ink", light::ink, any);
        applyColourKey (obj, "textMuted", "muted", light::muted, any);
        applyColourKey (obj, "divider", "line", light::line, any);
        applyColourKey (obj, "displayText", "orangeDisplay", light::orangeDisplay, any);
        applyColourKey (obj, "waveformTrace", "waveformInk", light::waveformInk, any);
        applyColourKey (obj, "waveformTrim", light::waveformTrim, any);
        applyColourKey (obj, "waveformPunch", light::waveformPunch, any);
        applyColourKey (obj, "foreground", "cream", light::cream, any);
    }

    if (auto* obj = sectionObject (root, "dark"))
    {
        applyColourKey (obj, "displayText", "displayGreen", dark::displayGreen, any);
        applyColourKey (obj, "displayHighlight", "displayGreenBright", dark::displayGreenBright, any);
        applyColourKey (obj, "waveformTrace", "waveformInk", dark::waveformInk, any);
        applyColourKey (obj, "counterText", "counterRed", dark::counterRed, any);
        applyColourKey (obj, "meterLow", "meterGreen", dark::meterGreen, any);
        applyColourKey (obj, "meterMid", "meterYellow", dark::meterYellow, any);
        applyColourKey (obj, "meterHigh", "meterRed", dark::meterRed, any);
    }

    return any;
}

juce::Colour accentOnLight (juce::Colour accent)
{
    if (accent == colours::blue)   return juce::Colour (0xff1d4ed8);
    if (accent == colours::green)  return juce::Colour (0xff0f766e);
    if (accent == colours::orange) return juce::Colour (0xffb45309);
    if (accent == colours::coral)  return juce::Colour (0xffbe123c);
    return accent.darker (0.35f);
}

juce::Font font (Weight weight, float height, float tracking)
{
    return juce::Font (juce::FontOptions (typefaceFor (weight))
                           .withHeight (height)
                           .withKerningFactor (tracking));
}

juce::Font displayFont (float height)
{
    static const juce::Typeface::Ptr digital = juce::Typeface::createSystemTypefaceFor (
        tr256::assets::DSEG7ClassicBold_ttf, (size_t) tr256::assets::DSEG7ClassicBold_ttfSize);

    return juce::Font (juce::FontOptions (digital).withHeight (height));
}

float textWidth (const juce::Font& f, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidth (f, text);
}

void drawText (juce::Graphics& g,
               const juce::String& text,
               juce::Rectangle<float> area,
               juce::Justification justification,
               const juce::Font& f,
               juce::Colour colour)
{
    g.setFont (f);
    g.setColour (colour);
    g.drawText (text, area, justification, false);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> area, float radius,
                float thickness, juce::Colour colour)
{
    g.setColour (colour);
    g.drawRoundedRectangle (area.reduced (thickness * 0.5f), radius, thickness);
}

void drawDot (juce::Graphics& g, juce::Point<float> centre, float diameter, juce::Colour colour)
{
    g.setColour (colour);
    g.fillEllipse (juce::Rectangle<float> (diameter, diameter).withCentre (centre));
}

void drawSectionTitle (juce::Graphics& g, juce::Rectangle<float> area,
                       const juce::String& title, juce::Colour dotColour)
{
    const auto f = font (Weight::medium, 10.5f, 0.10f);
    drawDot (g, { area.getX() + 2.5f, area.getCentreY() }, 5.0f, dotColour);
    drawText (g, title.toUpperCase(), area.withTrimmedLeft (11.0f),
              juce::Justification::centredLeft, f, colours::mute);
}

} // namespace tr256::theme
