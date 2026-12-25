#include "InfoPanel.h"

#include <vector>

#include "Skin3D.h"
#include "Theme.h"

namespace seis
{

namespace
{
    struct Entry
    {
        bool isHeading { false };
        juce::String title;
        juce::String body;
    };

    struct Column
    {
        juce::String heading;
        std::vector<Entry> entries;
    };

    // Word-wrap one paragraph and advance y. Returns the next baseline top.
    void drawWrappedText (juce::Graphics& g,
                          const juce::String& text,
                          int x,
                          int& y,
                          int width,
                          int lineHeight,
                          const juce::Font& font,
                          juce::Colour colour,
                          int paragraphGap = 4)
    {
        auto lines = juce::StringArray::fromLines (text);
        bool firstParagraph = true;

        for (const auto& paragraph : lines)
        {
            if (paragraph.trim().isEmpty())
                continue;

            if (! firstParagraph)
                y += paragraphGap;

            firstParagraph = false;

            juce::StringArray words;
            words.addTokens (paragraph, " ", "");
            juce::String line;

            auto flushLine = [&]
            {
                if (line.isEmpty())
                    return;

                theme::drawText (g, line, { (float) x, (float) y, (float) width, (float) lineHeight },
                                 juce::Justification::centredLeft, font, colour);
                y += lineHeight;
                line.clear();
            };

            for (const auto& word : words)
            {
                const auto candidate = line.isEmpty() ? word : line + " " + word;

                if (! line.isEmpty() && theme::textWidth (font, candidate) > (float) width)
                {
                    flushLine();
                    line = word;
                }
                else
                {
                    line = candidate;
                }
            }

            flushLine();
        }
    }

    void drawEntry (juce::Graphics& g,
                    const Entry& entry,
                    int x,
                    int& y,
                    int width,
                    juce::Colour headingColour,
                    juce::Colour titleColour,
                    juce::Colour bodyColour)
    {
        if (entry.isHeading)
        {
            y += 10;
            theme::drawText (g, entry.title,
                             { (float) x, (float) y, (float) width, 19.0f },
                             juce::Justification::centredLeft,
                             theme::font (theme::Weight::semibold, 14.2f, 0.06f),
                             headingColour);
            y += 20;
            g.setColour (headingColour.withAlpha (0.45f));
            g.drawHorizontalLine (y, (float) x, (float) (x + width));
            y += 7;
            return;
        }

        theme::drawText (g, entry.title,
                         { (float) x, (float) y, (float) width, 17.0f },
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::semibold, 12.8f, 0.05f),
                         titleColour);
        y += 17;

        drawWrappedText (g, entry.body, x, y, width, 16,
                         theme::font (theme::Weight::regular, 12.7f, 0.005f),
                         bodyColour, 3);
        y += 6;
    }
}

InfoPanel::InfoPanel()
    : closeButton ("CLOSE", theme::colours::green)
{
    closeButton.setOnOrangeSurface (true);
    closeButton.setActive (true);
    closeButton.setTooltip ("Close the rear-panel guide (Esc)");
    closeButton.onClick = [this]
    {
        if (onCloseRequested != nullptr)
            onCloseRequested();
    };
    addAndMakeVisible (closeButton);
}

void InfoPanel::refreshThemeColours()
{
    closeButton.setAccentColour (theme::colours::green);
    repaint();
}

void InfoPanel::resized()
{
    closeButton.setBounds (1570, 231, 112, 27);
}

void InfoPanel::paint (juce::Graphics& g)
{
    const auto& backplate = skin3d::infoBackplate();

    if (! backplate.isNull())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (backplate, getLocalBounds().toFloat(),
                     juce::RectanglePlacement::stretchToFit, false);
    }
    else
    {
        g.fillAll (theme::colours::windowBackground);
    }

    const bool dark = skin3d::isDark();
    const int left = 112;
    const int right = 1708;
    const int titleY = 232;
    const int columnsTop = 282;
    const int columnWidth = 500;
    const int columnGap = 42;
    const int x0 = left;
    const int x1 = left + columnWidth + columnGap;
    const int x2 = x1 + columnWidth + columnGap;

    const juce::Colour titleColour = dark ? theme::dark::waveformInk : theme::light::ink;
    const juce::Colour headingColour = dark ? theme::dark::displayGreen
                                            : theme::accentOnLight (theme::colours::orange);
    const juce::Colour itemTitleColour = dark ? theme::dark::waveformInk
                                              : theme::accentOnLight (theme::colours::coral);
    const juce::Colour bodyColour = dark ? theme::light::cream.withAlpha (0.88f)
                                         : theme::light::ink.withAlpha (0.86f);
    const juce::Colour footerColour = dark ? theme::light::cream.withAlpha (0.58f)
                                           : theme::light::muted.withAlpha (0.86f);
    const juce::Colour dividerColour = dark ? theme::light::cream.withAlpha (0.18f)
                                            : theme::light::ink.withAlpha (0.18f);

    theme::drawText (g, "OPERATING GUIDE  &  EFFECT PARAMETER REFERENCE",
                     { (float) (left + 30), (float) titleY, 1320.0f, 30.0f },
                     juce::Justification::centredLeft,
                     theme::font (theme::Weight::semibold, 20.0f, 0.06f),
                     titleColour);

    g.setColour (headingColour.withAlpha (dark ? 0.55f : 0.70f));
    g.drawHorizontalLine (272, (float) left, (float) right);

    // Subtle column dividers.
    g.setColour (dividerColour);
    g.drawVerticalLine (x0 + columnWidth + columnGap / 2, (float) columnsTop, 838.0f);
    g.drawVerticalLine (x1 + columnWidth + columnGap / 2, (float) columnsTop, 838.0f);

    std::vector<Column> columns;

    {
        Column col;
        col.heading = "CHANNEL STRIP & EFFECTS";
        col.entries.push_back ({ false, "INPUT",
            "Input trim from 0 to +24 dB (0.5 = 0 dB), before the EQ and dynamics. "
            "The raw recorded WAV stays pre-gain, pre-EQ and pre-compression." });
        col.entries.push_back ({ false, "HI-PASS",
            "High-pass filter from 20 to 600 Hz (minimum = off). Removes rumble and low mud "
            "before the compressor." });
        col.entries.push_back ({ false, "HIGH / MID / LOW",
            "3-band EQ: high shelf 6 kHz, mid bell 1 kHz and low shelf 120 Hz, from -15 to +15 dB "
            "(0.5 = flat). EQ IN bypasses only HIGH/MID/LOW; HI-PASS stays active." });
        col.entries.push_back ({ false, "COMP",
            "Compressor amount: 0 = off, 1 = -40 dB threshold. Fixed 4:1 ratio, 5 ms attack, "
            "250 ms release and automatic makeup. LEDs / Bus Comp show gain reduction." });
        col.entries.push_back ({ false, "REVERB",
            "Post-fader send to the global Freeverb return. 0 = dry; raise to add room or space "
            "to the track without printing the effect to the raw WAV." });
        col.entries.push_back ({ false, "PAN / FADER",
            "Equal-power pan for mono (balance for stereo). Channel fader: 0.707 = unity, up to "
            "+6 dB. REC arms the channel, M silences it and S isolates it (clip lanes)." });
        columns.push_back (std::move (col));
    }

    {
        Column col;
        col.heading = "MASTER & REVERB";
        col.entries.push_back ({ false, "MASTER EQ",
            "HIGH / MID / LOW shape the whole mix from -15 to +15 dB (0.5 = flat). MID remains "
            "active in Light and is hidden by the Analog_01 master layout." });
        col.entries.push_back ({ false, "MASTER COMP",
            "Threshold / amount and make-up for the bus compressor. Watch the GR dots or the "
            "Bus Comp needle (0-20 dB reduction) to judge how hard the mix is being controlled." });
        col.entries.push_back ({ false, "SAT",
            "Saturation adds harmonic colour and density before the limiter. Small amounts glue "
            "the bus; high values add audible distortion." });
        col.entries.push_back ({ false, "GAIN OUT / FADER",
            "Master output gain: 0.707 = 0 dB and up to +12 dB at 1.0. It is the master fader on "
            "Light and the GAIN OUT knob on Analog_01." });
        col.entries.push_back ({ false, "LIMITER",
            "Fixed ceiling at -0.1 dBFS with instant attack and 80 ms release. The LIM / GR "
            "display shows 0-12 dB of limiter gain reduction." });
        col.entries.push_back ({ false, "MONITOR OUT",
            "Live output attenuator only: 0 = mute, maximum = unity / 0 dB. Applied after the "
            "limiter, metronome and click; never recorded or exported." });
        col.entries.push_back ({ true, "REVERB RETURN", "" });
        col.entries.push_back ({ false, "LEVEL / TIME",
            "LEVEL sets the wet return of the global reverb bus; TIME sets the decay / room size." });
        col.entries.push_back ({ false, "PRE-DELAY / TONE",
            "PRE-DELAY delays the wet signal by 0-80 ms to keep transients clear; TONE moves the "
            "damping from dark (0) to bright (1)." });
        columns.push_back (std::move (col));
    }

    {
        Column col;
        col.heading = "RECORDING & WAVEFORM";
        col.entries.push_back ({ false, "TRANSPORT",
            "Space = play/pause (ends REC); R = record; STOP rewinds. REW/FFW run at 10x while "
            "held and stop at timeline ends or IN/OUT limits when trim is marked. C toggles the "
            "4/4 metronome (30-300 BPM); its click is never recorded or exported." });
        col.entries.push_back ({ false, "NON-DESTRUCTIVE TAKES",
            "An empty track records its base layer L1 (Pista N.wav). REC / overdub on a track "
            "with content creates a new top layer (Pista N camada K.wav). Punch IN/OUT captures "
            "sample-accurately and applies a 10 ms crossfade at upper-layer edges; the highest "
            "layer covering a point is the only one heard and exported." });
        col.entries.push_back ({ false, "WAVEFORM & TRIM",
            "1024-bin overview plus a live overlay only in the captured range. Wheel zooms "
            "horizontally, middle-drag pans, double-click fits. GRID shows bar lines and enables "
            "snap. IN/OUT set trim / playback limits; [--] fits the view to IN..OUT. The knob "
            "beside GRID zooms vertically (0.25x-4x, visual only, Solo mode)." });
        col.entries.push_back ({ false, "CLIPS (SOLO)",
            "Press S on a track to show clip lanes per layer. Drag a clip body to move or its "
            "edges to trim, S slices at the playhead, Ctrl+D duplicates and Delete removes. "
            "Hold Alt while dragging to bypass grid snap." });
        col.entries.push_back ({ false, "FILES & SHORTCUTS",
            "Ctrl+Z / Ctrl+Y undo and redo; F5 reloads skin images, SVG, Cores dos knobs.txt and "
            "colors.json. Export writes Mix/<project> (mix).wav; projects keep layered WAVs, "
            ".rec and Backups/." });
        columns.push_back (std::move (col));
    }

    const int xPositions[3] = { x0, x1, x2 };
    const int columnHeights[3] = { 548, 548, 548 };

    for (size_t c = 0; c < columns.size() && c < 3; ++c)
    {
        g.saveState();
        g.reduceClipRegion (xPositions[c] - 2, columnsTop - 4,
                            columnWidth + 4, columnHeights[c] + 8);

        int y = columnsTop;
        const auto& column = columns[c];

        // Column heading.
        theme::drawText (g, column.heading,
                         { (float) xPositions[c], (float) y, (float) columnWidth, 21.0f },
                         juce::Justification::centredLeft,
                         theme::font (theme::Weight::semibold, 15.2f, 0.07f),
                         headingColour);
        y += 24;
        g.setColour (headingColour.withAlpha (0.40f));
        g.drawHorizontalLine (y, (float) xPositions[c], (float) (xPositions[c] + columnWidth));
        y += 8;

        for (const auto& entry : column.entries)
            drawEntry (g, entry, xPositions[c], y, columnWidth,
                       headingColour, itemTitleColour, bodyColour);

        g.restoreState();
    }

    theme::drawText (g, "SEIS S-6  |  Press Esc or CLOSE to return to the console",
                     { (float) left, 846.0f, (float) (right - left), 20.0f },
                     juce::Justification::centred,
                     theme::font (theme::Weight::medium, 10.8f, 0.06f),
                     footerColour);
}

} // namespace seis
