#include "Theme.h"

#include <SeisData.h>

namespace seis::theme
{

namespace
{
    juce::Typeface::Ptr typefaceFor (Weight weight)
    {
        static const juce::Typeface::Ptr regular = juce::Typeface::createSystemTypefaceFor (
            seis::assets::RubikRegular_ttf, (size_t) seis::assets::RubikRegular_ttfSize);
        static const juce::Typeface::Ptr medium = juce::Typeface::createSystemTypefaceFor (
            seis::assets::RubikMedium_ttf, (size_t) seis::assets::RubikMedium_ttfSize);
        static const juce::Typeface::Ptr semibold = juce::Typeface::createSystemTypefaceFor (
            seis::assets::RubikSemiBold_ttf, (size_t) seis::assets::RubikSemiBold_ttfSize);

        switch (weight)
        {
            case Weight::medium:   return medium;
            case Weight::semibold: return semibold;
            case Weight::regular:
            default:               return regular;
        }
    }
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
        seis::assets::DigitalDisplay_ttf, (size_t) seis::assets::DigitalDisplay_ttfSize);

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

} // namespace seis::theme
