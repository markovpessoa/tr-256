#include "Skin3D.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <TR256Data.h>
#include <TR256DataAnalog01.h>

#include "../Audio/ProjectState.h"
#include "Theme.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

namespace tr256::skin3d
{

namespace
{
    // The Light theme is temporarily retired; only Analog_01 is active.
    Skin currentSkin = Skin::analog01;
    int assetGeneration = 0;

    int skinIndex (Skin skin) noexcept
    {
        return skin == Skin::analog01 ? 1 : 0;
    }

    juce::Image decodePng (const void* data, size_t size)
    {
        juce::MemoryInputStream stream (data, size, false);
        juce::PNGImageFormat png;
        return png.decodeImage (stream);
    }

    juce::Image decodeImageFile (const juce::File& file)
    {
        if (! file.existsAsFile())
            return {};

        juce::MemoryBlock block;

        if (! file.loadFileAsData (block))
            return {};

        return decodePng (block.getData(), block.getSize());
    }

    /** Optional external override folders next to the executable (or cwd):
        skins/light and skins/Analog_01 (legacy skins/teste also accepted).
        Missing files fall back to the embedded artwork. */
    juce::File externalSkinDirectory (Skin skin)
    {
        const auto exeSkins = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                                  .getParentDirectory()
                                  .getChildFile ("skins");
        const auto cwdSkins = juce::File::getCurrentWorkingDirectory().getChildFile ("skins");
        const char* const candidates[] = {
            skin == Skin::analog01 ? "Analog_01" : "light",
            skin == Skin::analog01 ? "teste" : nullptr,
            skin == Skin::analog01 ? "test" : nullptr
        };

        for (const auto* name : candidates)
        {
            if (name == nullptr)
                continue;

            auto candidate = exeSkins.getChildFile (name);

            if (candidate.isDirectory())
                return candidate;

            candidate = cwdSkins.getChildFile (name);

            if (candidate.isDirectory())
                return candidate;
        }

        return {};
    }

    juce::File externalSkinColorsFile (Skin skin)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        for (const auto* name : { "colors.json", "cores.json" })
        {
            const auto file = dir.getChildFile (name);

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::File externalFaceplateFile (Skin skin)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        for (const auto* name : { "background.png", "background_completo.png", "faceplate.png", "Untitled.png" })
        {
            const auto file = dir.getChildFile (name);

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::File externalUiLayoutFile (Skin skin)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        for (const auto* name : { "ui_layout.svg", "areas_clique.svg" })
        {
            const auto file = dir.getChildFile (name);

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::File externalImagePlacementsFile (Skin skin)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        for (const auto* name : { "image_placements.txt", "coordenadas_imagens.txt" })
        {
            const auto file = dir.getChildFile (name);

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::File externalFaderFile (Skin skin)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        for (const auto* relative : { "knob-fader.png", "fader.png", "Fader/Fader_0162.png" })
        {
            const auto file = dir.getChildFile (relative);

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::File externalLyricsPanelFile (Skin skin)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        for (const auto* name : { "side-panel.png", "Side-Panel.png", "Painel-lateral.png", "lyrics_panel.png" })
        {
            const auto file = dir.getChildFile (name);

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::File externalButtonFile (Skin skin, int iconIndex, int stateIndex)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        static const char* const iconNames[] = { "REW", "STOP", "PLAY", "PAUSE", "FFW", "REC" };
        static const char* const stateNames[] = { "inactive", "pressed", "active" };
        static const char* const lowerNames[] = { "rew", "stop", "play", "pause", "ffw", "rec" };
        const int icon = juce::jlimit (0, 5, iconIndex);
        const int state = juce::jlimit (0, 2, stateIndex);
        const auto upperName = juce::String (iconNames[icon]);
        const auto stateName = juce::String (stateNames[state]);
        auto file = dir.getChildFile (upperName)
                       .getChildFile (upperName + "_" + stateName + ".png");

        if (file.existsAsFile())
            return file;

        file = dir.getChildFile (juce::String (lowerNames[icon]) + "_" + stateName + ".png");
        return file.existsAsFile() ? file : juce::File();
    }

    juce::File externalChannelButtonFile (Skin skin, int buttonIndex, int stateIndex)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        static const char* const folderCandidates[][2] = {
            { "ch-rec-button", "rec-button" },
            { "ch-mute-button", "mute-button" },
            { "ch-solo-button", "solo-button" },
            { "Eq-in-button", nullptr }
        };
        static const char* const stateNames[] = { "inactive", "pressed", "active" };
        const int button = juce::jlimit (0, 3, buttonIndex);
        const int state = juce::jlimit (0, 2, stateIndex);
        const auto stateName = juce::String (stateNames[state]);

        for (const char* folderName : folderCandidates[button])
        {
            if (folderName == nullptr)
                continue;

            const auto folder = juce::String (folderName);
            auto file = dir.getChildFile (folder)
                           .getChildFile (folder + "_" + stateName + ".png");

            if (file.existsAsFile())
                return file;

            file = dir.getChildFile (folder + "_" + stateName + ".png");

            if (file.existsAsFile())
                return file;
        }

        return {};
    }

    juce::Rectangle<int> externalEqInButtonBounds()
    {
        static juce::Rectangle<int> bounds { 88, 324, 32, 45 };
        static int loadedGeneration = -1;

        if (loadedGeneration != assetGeneration)
        {
            loadedGeneration = assetGeneration;
            bounds = { 88, 324, 32, 45 };

            const auto file = externalImagePlacementsFile (Skin::analog01);

            if (file.existsAsFile())
            {
                bool inEqIn = false;
                const auto lines = juce::StringArray::fromLines (file.loadFileAsString());

                for (auto line : lines)
                {
                    line = line.trim();

                    if (line.startsWithIgnoreCase ("Element:") || line.startsWithIgnoreCase ("Elemento:"))
                    {
                        const int colon = line.indexOfChar (':');
                        inEqIn = colon >= 0
                                 && line.substring (colon + 1).trim().equalsIgnoreCase ("Eq-in-button");
                    }
                    else if (inEqIn && line.startsWithIgnoreCase ("Bounds:"))
                    {
                        auto readInt = [&line] (const juce::String& key, int fallback)
                        {
                            const int index = line.indexOfIgnoreCase (key);

                            if (index < 0)
                                return fallback;

                            return line.substring (index + key.length())
                                       .trimStart()
                                       .getIntValue();
                        };

                        auto readDimension = [&line, &readInt] (const char* primaryKey,
                                                                const char* legacyKey,
                                                                int fallback)
                        {
                            const juce::String primary (primaryKey);
                            const juce::String legacy (legacyKey);
                            return readInt (line.indexOfIgnoreCase (primary) >= 0 ? primary : legacy,
                                            fallback);
                        };

                        const int x = readInt ("X=", 88);
                        const int y = readInt ("Y=", 324);
                        const int w = readDimension ("Width=", "Largura=", 32);
                        const int h = readDimension ("Height=", "Altura=", 45);

                        if (w > 0 && h > 0)
                            bounds = { x, y, w, h };

                        inEqIn = false;
                    }
                }
            }
        }

        return bounds;
    }

    juce::File externalTapeFile (Skin skin, int number)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        const auto name = juce::String::formatted ("Tape_%04d.png", number);
        auto file = dir.getChildFile ("Tape").getChildFile (name);

        if (file.existsAsFile())
            return file;

        file = dir.getChildFile ("tape").getChildFile (name);
        return file.existsAsFile() ? file : juce::File();
    }

    juce::File externalCompMeterFile (Skin skin, int frameNumber)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File())
            return {};

        const auto name = "comp-meter_" + juce::String (frameNumber).paddedLeft ('0', 4) + ".png";
        const auto file = dir.getChildFile ("comp-meter").getChildFile (name);
        return file.existsAsFile() ? file : juce::File();
    }

    juce::File findKnobFileIn (const juce::File& root, const juce::String& folderName,
                               const juce::String& fileStem, int frameNumber)
    {
        const auto fileName = fileStem + "_" + juce::String (frameNumber).paddedLeft ('0', 4) + ".png";
        auto file = root.getChildFile (folderName).getChildFile (fileName);

        if (file.existsAsFile())
            return file;

        file = root.getChildFile ("knobs").getChildFile (folderName).getChildFile (fileName);
        return file.existsAsFile() ? file : juce::File();
    }

    // Analog_01 dedicated per-control knob sequences in export order
    // (CMake assigns one 100-frame RCDATA block per entry).
    const char* const knobSeriesNamesAnalog01[19] = {
        "knob-input", "knob-HPF", "knob-eq-hi", "knob-eq-mid", "knob-eq-low",
        "knob-comp", "knob-ch-reverb", "knob-ch-pan",
        "knob-reverb-level", "knob-reverb-time", "knob-reverb-pre-delay",
        "knob-reverb-tone", "knob-master-eq-hi", "knob-master-eq-mid",
        "knob-master-eq-low", "knob-master-comp", "knob-master-sat",
        "knob-master-gain-out", "knob-master-monitor-out"
    };

    int analog01KnobSeriesIndex (KnobSeries series) noexcept
    {
        switch (series)
        {
            case KnobSeries::input:        return 0;
            case KnobSeries::hpf:          return 1;
            case KnobSeries::high:         return 2;
            case KnobSeries::mid:          return 3;
            case KnobSeries::low:          return 4;
            case KnobSeries::comp:         return 5;
            case KnobSeries::reverb:       return 6;
            case KnobSeries::pan:          return 7;
            case KnobSeries::other:        return 0;
            case KnobSeries::reverbLevel:  return 8;
            case KnobSeries::reverbTime:   return 9;
            case KnobSeries::reverbPreDelay: return 10;
            case KnobSeries::reverbTone:   return 11;
            case KnobSeries::masterHigh:   return 12;
            case KnobSeries::masterMid:    return 13;
            case KnobSeries::masterLow:    return 14;
            case KnobSeries::masterComp:   return 15;
            case KnobSeries::masterSat:    return 16;
            case KnobSeries::masterGainOut:    return 17;
            case KnobSeries::masterMonitorOut: return 18;
        }

        return 0;
    }

    // -----------------------------------------------------------------------
    // Analog_01 knob colors: the export keeps 100-frame rotation sequences in
    // color folders (Knob-preto/branco/vermelho/verde/azul/amarelo). The text
    // file "Cores dos knobs.txt" tells which color each control uses; "cinza"
    // is the dark-gray Knob-preto folder (the only remaining color folder).
    // -----------------------------------------------------------------------
    const char* defaultKnobFolderForSeries (KnobSeries series) noexcept
    {
        switch (series)
        {
            case KnobSeries::hpf:    return "Knob-branco";
            case KnobSeries::high:   return "Knob-vermelho";
            case KnobSeries::mid:    return "Knob-verde";
            case KnobSeries::low:    return "Knob-azul";
            case KnobSeries::reverb: return "Knob-amarelo";
            case KnobSeries::pan:    return "Knob-azul";
            case KnobSeries::masterComp:   return "Knob-azul";
            case KnobSeries::masterSat:    return "Knob-vermelho";
            case KnobSeries::masterGainOut:    return "Knob-azul";
            case KnobSeries::masterMonitorOut: return "Knob-azul-grande";
            case KnobSeries::masterHigh:
            case KnobSeries::masterMid:
            case KnobSeries::masterLow:
            case KnobSeries::input:
            case KnobSeries::comp:
            case KnobSeries::other:
            case KnobSeries::reverbLevel:
            case KnobSeries::reverbTime:
            case KnobSeries::reverbPreDelay:
            case KnobSeries::reverbTone:
            default:                 return "Knob-preto";
        }
    }

    juce::String knobFolderForColorText (const juce::File& dir, const juce::String& colorText)
    {
        const auto color = colorText.toLowerCase().trim();
        juce::String folder;

        if (color == "cinza")
            folder = dir.getChildFile ("Knob-cinza").isDirectory() ? "Knob-cinza" : "Knob-preto";
        else if (color == "preto")
            folder = "Knob-preto";
        else if (color == "branco")
            folder = "Knob-branco";
        else if (color == "vermelho")
            folder = "Knob-vermelho";
        else if (color == "verde")
            folder = "Knob-verde";
        else if (color == "azul")
            folder = "Knob-azul";
        else if (color == "amarelo")
            folder = "Knob-amarelo";
        else if (color == "azulgrande" || color == "azul grande" || color == "azul-grande")
            folder = "Knob-azul-grande";
        else
            folder = "Knob-" + colorText.trim();

        return folder.isNotEmpty() && dir.getChildFile (folder).isDirectory()
                   ? folder
                   : juce::String();
    }

    const juce::String& knobFolderForSeries (KnobSeries series)
    {
        static std::array<juce::String, 20> folders;
        static int loadedGeneration = -1;

        if (loadedGeneration != assetGeneration)
        {
            loadedGeneration = assetGeneration;

            for (int i = 0; i < 20; ++i)
                folders[(size_t) i] = defaultKnobFolderForSeries ((KnobSeries) i);

            const auto dir = externalSkinDirectory (Skin::analog01);

            if (dir != juce::File())
            {
                const auto file = dir.getChildFile ("Cores dos knobs.txt");

                if (file.existsAsFile())
                {
                    const auto lines = juce::StringArray::fromLines (file.loadFileAsString());

                    for (auto line : lines)
                    {
                        line = line.trim();

                        if (line.isEmpty() || line.startsWith ("#"))
                            continue;

                        const int dash = line.indexOfChar ('-');

                        if (dash <= 0)
                            continue;

                        auto key = line.substring (0, dash).toLowerCase().trim();
                        key = key.removeCharacters (" ");

                        const auto folder = knobFolderForColorText (
                            dir, line.substring (dash + 1));

                        if (folder.isEmpty())
                            continue;

                        if (key == "input")
                            folders[(size_t) KnobSeries::input] = folder;
                        else if (key == "hpf")
                            folders[(size_t) KnobSeries::hpf] = folder;
                        else if (key == "eqhigh" || key == "eqhi")
                            folders[(size_t) KnobSeries::high] = folder;
                        else if (key == "eqmid")
                            folders[(size_t) KnobSeries::mid] = folder;
                        else if (key == "eqlow")
                            folders[(size_t) KnobSeries::low] = folder;
                        else if (key == "comp")
                            folders[(size_t) KnobSeries::comp] = folder;
                        else if (key == "mastercomp" || key == "compmaster")
                            folders[(size_t) KnobSeries::masterComp] = folder;
                        else if (key == "mastersat" || key == "satmaster" || key == "sat")
                            folders[(size_t) KnobSeries::masterSat] = folder;
                        else if (key == "mastergainout" || key == "gainout")
                            folders[(size_t) KnobSeries::masterGainOut] = folder;
                        else if (key == "mastermonitorout" || key == "monitorout")
                            folders[(size_t) KnobSeries::masterMonitorOut] = folder;
                        else if (key == "reverb")
                            folders[(size_t) KnobSeries::reverb] = folder;
                        else if (key == "pan")
                            folders[(size_t) KnobSeries::pan] = folder;
                        else if (key == "demaisknobs" || key == "demais")
                        {
                            for (auto s : { KnobSeries::other, KnobSeries::reverbLevel,
                                            KnobSeries::reverbTime, KnobSeries::reverbPreDelay,
                                            KnobSeries::reverbTone, KnobSeries::masterHigh,
                                            KnobSeries::masterMid, KnobSeries::masterLow })
                                folders[(size_t) s] = folder;
                        }
                    }
                }
            }
        }

        return folders[(size_t) juce::jlimit (0, 19, (int) series)];
    }

    /** The new big blue knob export (Knob-azul-grande) has its first two files
        fully transparent; frames 0003..0101 hold the 99 valid angles. Map the
        100 logical rotation frames linearly onto that non-blank range. */
    int externalKnobSourceFrame (KnobSeries series, const juce::String& folder, int logicalFrame) noexcept
    {
        if (series == KnobSeries::masterMonitorOut && folder == "Knob-azul-grande")
            return 3 + (int) std::lround ((double) (logicalFrame - 1) * 98.0 / 99.0);

        return logicalFrame;
    }

    juce::File externalAnalogColorKnobFile (Skin skin, KnobSeries series, int frameNumber)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File() || skin != Skin::analog01)
            return {};

        const auto folder = knobFolderForSeries (series);

        if (folder.isEmpty())
            return {};

        const int sourceFrame = externalKnobSourceFrame (series, folder, frameNumber);
        const auto name = folder + "_" + juce::String (sourceFrame).paddedLeft ('0', 4) + ".png";
        const auto file = dir.getChildFile (folder).getChildFile (name);
        return file.existsAsFile() ? file : juce::File();
    }

    // -----------------------------------------------------------------------
    // ui_layout.svg parser: knob sprites are centered on the hitbox centers
    // declared in the SVG and fader travel follows the `fader-path-*` boxes
    // instead of using the old image_placements Bounds.
    // -----------------------------------------------------------------------
    struct SvgPathBounds
    {
        float minX, minY, maxX, maxY;
    };

    using SvgPathMap = std::unordered_map<std::string, SvgPathBounds>;

    void collectSvgPaths (const juce::XmlElement& element, SvgPathMap& paths)
    {
        for (auto* child = element.getFirstChildElement(); child != nullptr;
             child = child->getNextElement())
        {
            const auto tag = child->getTagName();
            const auto id = child->getStringAttribute ("id");
            const auto d = child->getStringAttribute ("d");

            if (id.isNotEmpty() && d.isNotEmpty()
                && (tag.equalsIgnoreCase ("path") || tag.endsWithIgnoreCase (":path")))
            {
                std::vector<float> numbers;
                const auto text = d.toStdString();
                const char* p = text.c_str();

                while (*p != '\0')
                {
                    if ((*p >= '0' && *p <= '9') || *p == '-' || *p == '+' || *p == '.')
                    {
                        char* end = nullptr;
                        const double value = std::strtod (p, &end);

                        if (end == p)
                        {
                            ++p;
                            continue;
                        }

                        numbers.push_back ((float) value);
                        p = end;
                    }
                    else
                    {
                        ++p;
                    }
                }

                if (numbers.size() >= 2)
                {
                    float minX = numbers[0], maxX = numbers[0];
                    float minY = numbers[1], maxY = numbers[1];

                    for (size_t i = 2; i + 1 < numbers.size(); i += 2)
                    {
                        minX = juce::jmin (minX, numbers[i]);
                        maxX = juce::jmax (maxX, numbers[i]);
                        minY = juce::jmin (minY, numbers[i + 1]);
                        maxY = juce::jmax (maxY, numbers[i + 1]);
                    }

                    paths[id.toStdString()] = { minX, minY, maxX, maxY };
                }
            }

            collectSvgPaths (*child, paths);
        }
    }

    const SvgPathMap& svgPaths (Skin skin)
    {
        static std::array<SvgPathMap, 2> maps;
        static int loadedGeneration = -1;

        if (loadedGeneration != assetGeneration)
        {
            for (auto& map : maps)
                map.clear();

            loadedGeneration = assetGeneration;

            for (int i = 0; i < 2; ++i)
            {
                const auto targetSkin = i == 0 ? Skin::light : Skin::analog01;
                const auto file = externalUiLayoutFile (targetSkin);

                if (file.existsAsFile())
                    if (auto xml = juce::parseXML (file))
                        collectSvgPaths (*xml, maps[(size_t) i]);

                // Embedded Analog_01 fallback mapping (assets/ui3d-Analog_01/
                // areas_clique.svg) keeps the bundled skin aligned with the
                // updated master layout even without an external skins folder.
                if (maps[(size_t) i].empty() && targetSkin == Skin::analog01)
                {
                    const auto text = juce::String::fromUTF8 (assets_analog01::areas_clique_svg,
                                                              assets_analog01::areas_clique_svgSize);

                    if (text.isNotEmpty())
                        if (auto xml = juce::parseXML (text))
                            collectSvgPaths (*xml, maps[(size_t) i]);
                }
            }
        }

        return maps[(size_t) skinIndex (skin)];
    }

    bool svgKnobCenterFor (const SvgPathMap& paths, KnobSeries series,
                           int channel, KnobCenter& out)
    {
        auto tryId = [&paths, &out] (const juce::String& id)
        {
            const auto it = paths.find (id.toStdString());

            if (it == paths.end())
                return false;

            const auto& box = it->second;
            out = { (box.minX + box.maxX) * 0.5f,
                    (box.minY + box.maxY) * 0.5f };
            return true;
        };

        const int ch = channel + 1;

        switch (series)
        {
            case KnobSeries::input:
                return channel >= 0
                       && (tryId ("knob-input-ch" + juce::String (ch))
                           || tryId ("knobs-input-ch" + juce::String (ch)));
            case KnobSeries::hpf:
                return channel >= 0
                       && (tryId ("knobs-hpf-ch" + juce::String (ch))
                           || tryId ("knob-hpf-ch" + juce::String (ch)));
            case KnobSeries::high:
                return channel >= 0
                       && (tryId ("knobs-eq-hi-ch" + juce::String (ch))
                           || tryId ("knob-eq-hi-ch" + juce::String (ch)));
            case KnobSeries::mid:
                return channel >= 0
                       && (tryId ("knobs-eq-mid-ch" + juce::String (ch))
                           || tryId ("knob-eq-mid-ch" + juce::String (ch)));
            case KnobSeries::low:
                return channel >= 0
                       && (tryId ("knobs-eq-low-ch" + juce::String (ch))
                           || tryId ("knob-eq-low-ch" + juce::String (ch)));
            case KnobSeries::comp:
                return channel >= 0
                       && (tryId ("knobs-eq-comp-ch" + juce::String (ch))
                           || tryId ("knob-eq-comp-ch" + juce::String (ch))
                           || tryId ("knobs-comp-ch" + juce::String (ch))
                           || tryId ("knob-comp-ch" + juce::String (ch)));
            case KnobSeries::reverb:
                return channel >= 0
                       && (tryId ("knobs-reverb-ch" + juce::String (ch))
                           || tryId ("knob-reverb-ch" + juce::String (ch)));
            case KnobSeries::pan:
                return channel >= 0
                       && (tryId ("knobs-pan-ch" + juce::String (ch))
                           || tryId ("knob-pan-ch" + juce::String (ch)));
            case KnobSeries::reverbLevel:
                return tryId ("knob-reverb-level");
            case KnobSeries::reverbTime:
                return tryId ("knob-reverb-time");
            case KnobSeries::reverbPreDelay:
                return tryId ("knob-reverb-predelay")
                       || tryId ("knob-reverb-pre-delay");
            case KnobSeries::reverbTone:
                return tryId ("knob-reverb-tone");
            case KnobSeries::masterHigh:
                return tryId ("knob-eq-hi-master") || tryId ("knob-high-master");
            case KnobSeries::masterMid:
                return tryId ("knob-eq-mid-master") || tryId ("knob-mid-master");
            case KnobSeries::masterLow:
                return tryId ("knob-eq-low-master") || tryId ("knob-low-master");
            case KnobSeries::masterComp:
                return tryId ("knob-comp-master");
            case KnobSeries::masterSat:
                return tryId ("knob-sat-master");
            case KnobSeries::masterGainOut:
                return tryId ("knob-gain-out") || tryId ("knob-master-gain-out");
            case KnobSeries::masterMonitorOut:
                return tryId ("knob-monitor-out") || tryId ("knob-master-monitor-out");
            case KnobSeries::other:
            default:
                return false;
        }
    }

    bool svgFaderTrackFor (const SvgPathMap& paths, bool master, int channel,
                           FaderTrackLayout& out)
    {
        const auto id = master ? juce::String ("fader-path-master")
                               : "fader-path-ch" + juce::String (juce::jlimit (0, 5, channel) + 1);
        const auto it = paths.find (id.toStdString());

        if (it == paths.end() || it->second.maxY <= it->second.minY)
            return false;

        const auto& box = it->second;
        out.centerX = (box.minX + box.maxX) * 0.5f;
        out.topY = box.minY;
        out.bottomY = box.maxY;
        return true;
    }

    // Legacy names kept for the embedded fallback (old 17-series export).
    juce::File externalKnobFile (Skin skin, KnobSeries series, int frameNumber)
    {
        const auto dir = externalSkinDirectory (skin);

        if (dir == juce::File() || skin != Skin::analog01)
            return {};

        const auto index = analog01KnobSeriesIndex (series);
        const auto folder = juce::String (knobSeriesNamesAnalog01[index]);
        auto file = findKnobFileIn (dir, folder, folder, frameNumber);

        if (file != juce::File())
            return file;

        // Legacy inner file names kept by the Analog_01 export for two master
        // series (folders were renamed to master-comp / master-eq-mid).
        if (series == KnobSeries::masterComp)
            return findKnobFileIn (dir, "knob-master-comp", "knob-master-com", frameNumber)
                       .existsAsFile()
                       ? findKnobFileIn (dir, "knob-master-comp", "knob-master-com", frameNumber)
                       : findKnobFileIn (dir, "knob-master-com", "knob-master-com", frameNumber);

        if (series == KnobSeries::masterMid)
        {
            auto legacy = findKnobFileIn (dir, "knob-master-eq-mid", "knob-rmaster-eq-mid", frameNumber);

            if (legacy == juce::File())
                legacy = findKnobFileIn (dir, "knob-rmaster-eq-mid", "knob-rmaster-eq-mid", frameNumber);

            return legacy;
        }

        return {};
    }

    constexpr int tapeFrameResourceBaseLight = 1000;
    constexpr int tapeFrameResourceBaseAnalog01 = 7000;
    constexpr int tapeMaxFrames = 139;
    constexpr int knobResourceBaseAnalog01 = 5000;
    constexpr int knobFramesPerSeries = 100;
    constexpr int compMeterResourceBaseAnalog01 = 6900;
    constexpr int compMeterFrames = 30;

    /** Calibrated Analog_01 channel compressor scale: five printed LEDs
        (bottom to top) at 3 / 6 / 10 / 14 / 20 dB. These 30-frame export
        anchors show exactly 0, 1, 2, 3, 4 and 5 LEDs clearly lit. */
    struct CompMeterAnchor
    {
        float db;
        int frame;
    };

    constexpr CompMeterAnchor compMeterScale[] = {
        { 0.0f, 1 },
        { 3.0f, 7 },
        { 6.0f, 10 },
        { 10.0f, 14 },
        { 14.0f, 19 },
        { 20.0f, 30 }
    };

    juce::File knobFrameFile (KnobSeries series, int frameNumber)
    {
        const auto name = juce::String (knobSeriesNamesAnalog01[analog01KnobSeriesIndex (series)]);
        const auto relative = juce::File ("assets")
                                  .getChildFile ("ui3d-Analog_01")
                                  .getChildFile ("knobs")
                                  .getChildFile (name)
                                  .getChildFile (name + "_"
                                                 + juce::String (frameNumber).paddedLeft ('0', 4)
                                                 + ".png");
        const auto cwdFile = juce::File::getCurrentWorkingDirectory().getChildFile (relative.getFullPathName());
        if (cwdFile.existsAsFile())
            return cwdFile;

        const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        return exeDir.getChildFile (relative.getFullPathName());
    }

    juce::Image decodeKnobFrame (KnobSeries series, int frameNumber)
    {
        if (activeSkin() != Skin::analog01)
            return {};

        if (auto external = externalAnalogColorKnobFile (activeSkin(), series, frameNumber);
            external != juce::File())
        {
            if (auto image = decodeImageFile (external); ! image.isNull())
                return image;
        }

        const auto legacyExternal = externalKnobFile (activeSkin(), series, frameNumber);

        if (legacyExternal != juce::File())
        {
            if (auto image = decodeImageFile (legacyExternal); ! image.isNull())
                return image;
        }

       #if JUCE_WINDOWS
        const auto id = knobResourceBaseAnalog01
                        + analog01KnobSeriesIndex (series) * knobFramesPerSeries
                        + (frameNumber - 1);
        const auto module = ::GetModuleHandle (nullptr);
        const auto res = ::FindResource (module, MAKEINTRESOURCE (id), RT_RCDATA);

        if (res != nullptr)
        {
            const auto handle = ::LoadResource (module, res);
            const auto bytes = handle != nullptr ? ::LockResource (handle) : nullptr;
            const auto size = ::SizeofResource (module, res);

            if (bytes != nullptr && size > 0)
                return decodePng (bytes, (size_t) size);
        }
       #endif

        const auto file = knobFrameFile (series, frameNumber);

        if (file.existsAsFile())
        {
            juce::MemoryBlock block;

            if (file.loadFileAsData (block))
                return decodePng (block.getData(), block.getSize());
        }

        return {};
    }

    const char* skinFolderName (Skin skin) noexcept
    {
        return skin == Skin::analog01 ? "ui3d-Analog_01" : "ui3d";
    }

    juce::File tapeFrameFile (Skin skin, int number)
    {
        const auto name = juce::String::formatted ("Tape_%04d.png", number);
        const auto relative = juce::File ("assets").getChildFile (skinFolderName (skin))
                                                     .getChildFile ("tape")
                                                     .getChildFile (name);
        const auto cwdFile = juce::File::getCurrentWorkingDirectory().getChildFile (relative.getFullPathName());
        if (cwdFile.existsAsFile())
            return cwdFile;

        const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        return exeDir.getChildFile (relative.getFullPathName());
    }

    int tapeMaxFramesForSkin (Skin skin) noexcept
    {
        juce::ignoreUnused (skin);
        return tapeMaxFrames;
    }

    int tapeResourceBaseForSkin (Skin skin) noexcept
    {
        return skin == Skin::analog01 ? tapeFrameResourceBaseAnalog01
                                      : tapeFrameResourceBaseLight;
    }

    bool hasTapeFrameResource (Skin skin, int number)
    {
       #if JUCE_WINDOWS
        if (number >= 1 && number <= tapeMaxFramesForSkin (skin))
            return ::FindResource (::GetModuleHandle (nullptr),
                                   MAKEINTRESOURCE (tapeResourceBaseForSkin (skin) + number),
                                   RT_RCDATA) != nullptr;
       #endif
        return tapeFrameFile (skin, number).existsAsFile();
    }

    juce::Image decodeTapeFrame (Skin skin, int number)
    {
        if (auto external = externalTapeFile (skin, number); external != juce::File())
        {
            if (auto image = decodeImageFile (external); ! image.isNull())
                return image;
        }

       #if JUCE_WINDOWS
        const auto id = tapeResourceBaseForSkin (skin) + number;
        const auto module = ::GetModuleHandle (nullptr);
        const auto res = ::FindResource (module, MAKEINTRESOURCE (id), RT_RCDATA);

        if (res != nullptr)
        {
            const auto handle = ::LoadResource (module, res);
            const auto bytes = handle != nullptr ? ::LockResource (handle) : nullptr;
            const auto size = ::SizeofResource (module, res);

            if (bytes != nullptr && size > 0)
                return decodePng (bytes, (size_t) size);
        }
       #endif

        const auto file = tapeFrameFile (skin, number);

        if (file.existsAsFile())
        {
            juce::MemoryBlock block;

            if (file.loadFileAsData (block))
                return decodePng (block.getData(), block.getSize());
        }

        return {};
    }

    juce::File compMeterFrameFile (int frameNumber)
    {
        const auto name = "comp-meter_" + juce::String (frameNumber).paddedLeft ('0', 4) + ".png";
        const auto relative = juce::File ("assets")
                                  .getChildFile (skinFolderName (activeSkin()))
                                  .getChildFile ("comp-meter")
                                  .getChildFile (name);
        const auto cwdFile = juce::File::getCurrentWorkingDirectory().getChildFile (relative.getFullPathName());
        if (cwdFile.existsAsFile())
            return cwdFile;

        const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        return exeDir.getChildFile (relative.getFullPathName());
    }

    juce::Image keyCompMeterFrame (const juce::Image& source)
    {
        const int w = source.getWidth();
        const int h = source.getHeight();
        juce::Image out (juce::Image::ARGB, w, h, true);

        if (source.isNull() || w <= 0 || h <= 0)
            return out;

        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                const auto c = source.getPixelAt (x, y);
                const int chroma = (int) c.getGreen() - juce::jmax ((int) c.getRed(), (int) c.getBlue());

                if (chroma >= 2)
                    out.setPixelAt (x, y, c.withAlpha ((juce::uint8) 255));
                else
                    out.setPixelAt (x, y, juce::Colours::transparentBlack);
            }
        }

        return out;
    }

    juce::Image decodeCompMeterFrame (int frameNumber)
    {
        if (activeSkin() != Skin::analog01)
            return {};

        if (auto external = externalCompMeterFile (activeSkin(), frameNumber);
            external != juce::File())
        {
            if (auto image = decodeImageFile (external); ! image.isNull())
                return image;
        }

       #if JUCE_WINDOWS
        const auto id = compMeterResourceBaseAnalog01 + (frameNumber - 1);
        const auto module = ::GetModuleHandle (nullptr);
        const auto res = ::FindResource (module, MAKEINTRESOURCE (id), RT_RCDATA);

        if (res != nullptr)
        {
            const auto handle = ::LoadResource (module, res);
            const auto bytes = handle != nullptr ? ::LockResource (handle) : nullptr;
            const auto size = ::SizeofResource (module, res);

            if (bytes != nullptr && size > 0)
                return decodePng (bytes, (size_t) size);
        }
       #endif

        const auto file = compMeterFrameFile (frameNumber);

        if (file.existsAsFile())
        {
            juce::MemoryBlock block;

            if (file.loadFileAsData (block))
                return decodePng (block.getData(), block.getSize());
        }

        return {};
    }

    int countTapeFramesForSkin (Skin skin)
    {
        int available = 0;

        for (int i = 1; i <= tapeMaxFramesForSkin (skin); ++i)
        {
            if (! hasTapeFrameResource (skin, i))
                break;

            available = i;
        }

        return available;
    }
}

Skin activeSkin() noexcept
{
    return currentSkin;
}

void setActiveSkin (Skin skin) noexcept
{
    // Light theme retired (to be rebuilt later): Analog_01 is always active.
    juce::ignoreUnused (skin);
    currentSkin = Skin::analog01;
    theme::loadSkinColorsFile (externalSkinColorsFile (currentSkin));
}

const char* skinDisplayName (Skin skin) noexcept
{
    return skin == Skin::analog01 ? "Analog_01" : "Light";
}

juce::Colour channelColourForIndex (int colourIndex)
{
    const auto i = juce::jlimit (0, numChannelColours - 1, colourIndex);

    switch (i)
    {
        case 0:  return theme::dark::displayGreen;                                    // Green
        case 1:  return theme::colours::blue;                                         // Blue
        case 2:  return theme::colours::green;                                        // Aqua
        case 3:  return theme::colours::coral;                                        // Coral
        case 4:  return theme::dark::displayGreenBright;                              // Mint
        case 5:  return theme::colours::blue.interpolatedWith (juce::Colours::white, 0.30f); // Sky
        case 6:  return theme::colours::orange;                                       // Orange
        case 7:  return theme::dark::meterYellow;                                     // Yellow
        case 8:  return juce::Colour (0xffb07cff);                                    // Violet
        case 9:  return juce::Colour (0xffff6bcb);                                    // Pink
        case 10: return juce::Colour (0xff45d7f0);                                    // Cyan
        default: return theme::light::cream;                                          // Cream
    }
}

const char* channelColourNameForIndex (int colourIndex)
{
    static const char* names[numChannelColours] = {
        "Green", "Blue", "Aqua", "Coral", "Mint", "Sky",
        "Orange", "Yellow", "Violet", "Pink", "Cyan", "Cream"
    };

    const auto i = juce::jlimit (0, numChannelColours - 1, colourIndex);
    return names[i];
}

juce::Colour clipColourForTrack (int track)
{
    return channelColourForIndex (track);
}

juce::File skinPreferenceFile()
{
    return ProjectState::appDataFolder().getChildFile ("skin.txt");
}

Skin readPersistedSkin()
{
    // Light theme retired: old skin.txt values (including "light") are ignored
    // and Analog_01 is the only active skin until Light is rebuilt.
    return Skin::analog01;
}

void persistSkin (Skin skin)
{
    juce::ignoreUnused (skin);
    const auto file = skinPreferenceFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText ("Analog_01");
}

void reloadExternalAssets() noexcept
{
    ++assetGeneration;
    theme::loadSkinColorsFile (externalSkinColorsFile (currentSkin));
}

bool hasExternalSkinFolder (Skin skin)
{
    return externalSkinDirectory (skin) != juce::File();
}

bool svgFaderTrack (Skin skin, bool master, int channel, FaderTrackLayout& out)
{
    return svgFaderTrackFor (svgPaths (skin), master, channel, out);
}

bool hasSvgMapping (Skin skin)
{
    return ! svgPaths (skin).empty();
}

bool svgPathBounds (Skin skin, const juce::String& id, juce::Rectangle<float>& out)
{
    const auto& paths = svgPaths (skin);
    auto it = paths.find (id.toStdString());

    if (it == paths.end())
    {
        // Some exports leave stray whitespace around ids (e.g. " output meter").
        const auto wanted = id.trim();

        for (auto candidate = paths.begin(); candidate != paths.end(); ++candidate)
        {
            if (juce::String (candidate->first).trim().equalsIgnoreCase (wanted))
            {
                it = candidate;
                break;
            }
        }
    }

    if (it == paths.end())
        return false;

    const auto& box = it->second;

    if (box.maxX <= box.minX || box.maxY <= box.minY)
        return false;

    out = { box.minX, box.minY, box.maxX - box.minX, box.maxY - box.minY };
    return true;
}

bool svgBusCompMeter (Skin skin, BusCompMeterLayout& out)
{
    const auto& paths = svgPaths (skin);
    const auto screenIt = paths.find ("bus-comp-screen");
    const auto pivotIt = paths.find ("bus-comp-center");

    if (screenIt == paths.end() || pivotIt == paths.end())
        return false;

    const auto& s = screenIt->second;
    const auto& p = pivotIt->second;

    if (s.maxX <= s.minX || s.maxY <= s.minY)
        return false;

    out.screen = { s.minX, s.minY, s.maxX - s.minX, s.maxY - s.minY };
    out.pivot = { (p.minX + p.maxX) * 0.5f, (p.minY + p.maxY) * 0.5f };
    return true;
}

bool svgVuMeters (Skin skin, VuMeterLayout& out)
{
    const auto& paths = svgPaths (skin);
    const auto leftScreenIt = paths.find ("UV-L");
    const auto rightScreenIt = paths.find ("UV-R");
    const auto leftPivotIt = paths.find ("VU-center-L");
    const auto rightPivotIt = paths.find ("VU-center-R");

    if (leftScreenIt == paths.end() || rightScreenIt == paths.end()
        || leftPivotIt == paths.end() || rightPivotIt == paths.end())
        return false;

    const auto& ls = leftScreenIt->second;
    const auto& rs = rightScreenIt->second;

    if (ls.maxX <= ls.minX || ls.maxY <= ls.minY
        || rs.maxX <= rs.minX || rs.maxY <= rs.minY)
        return false;

    const auto& lp = leftPivotIt->second;
    const auto& rp = rightPivotIt->second;

    out.leftScreen = { ls.minX, ls.minY, ls.maxX - ls.minX, ls.maxY - ls.minY };
    out.rightScreen = { rs.minX, rs.minY, rs.maxX - rs.minX, rs.maxY - rs.minY };
    out.leftPivot = { (lp.minX + lp.maxX) * 0.5f, (lp.minY + lp.maxY) * 0.5f };
    out.rightPivot = { (rp.minX + rp.maxX) * 0.5f, (rp.minY + rp.maxY) * 0.5f };
    return true;
}

const juce::Image& faceplate()
{
    static std::array<juce::Image, 2> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const auto skin = activeSkin();
    auto& image = images[(size_t) skinIndex (skin)];

    if (image.isNull())
    {
        if (auto external = externalFaceplateFile (skin); external != juce::File())
            image = decodeImageFile (external);

        if (image.isNull())
        {
            if (skin == Skin::analog01)
                image = decodePng (assets_analog01::faceplate_png, (size_t) assets_analog01::faceplate_pngSize);
            else
                image = decodePng (assets::faceplate_png, (size_t) assets::faceplate_pngSize);
        }
    }

    return image;
}

const juce::Image& lyricsPanelImage()
{
    static std::array<juce::Image, 2> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const auto skin = activeSkin();
    auto& image = images[(size_t) skinIndex (skin)];

    if (image.isNull())
    {
        if (auto external = externalLyricsPanelFile (skin); external != juce::File())
            image = decodeImageFile (external);

        if (image.isNull())
        {
            if (skin == Skin::analog01)
                image = decodePng (assets_analog01::lyrics_panel_png, (size_t) assets_analog01::lyrics_panel_pngSize);
            else
                image = decodePng (assets::lyrics_panel_png, (size_t) assets::lyrics_panel_pngSize);
        }
    }

    return image;
}

const juce::Image& faderCap()
{
    static std::array<juce::Image, 2> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const auto skin = activeSkin();
    auto& image = images[(size_t) skinIndex (skin)];

    if (image.isNull())
    {
        if (auto external = externalFaderFile (skin); external != juce::File())
            image = decodeImageFile (external);

        if (image.isNull())
        {
            if (skin == Skin::analog01)
                image = decodePng (assets_analog01::fader_png, (size_t) assets_analog01::fader_pngSize);
            else
                image = decodePng (assets::fader_png, (size_t) assets::fader_pngSize);
        }
    }

    return image;
}

FaderCapLayout faderCapLayout (Skin skin) noexcept
{
    if (skin == Skin::analog01)
    {
        // Prefer the actual loaded cap proportions: the updated external
        // export uses Fader/Fader_0162.png (56x80, body centred at x=28.5),
        // while the legacy embedded artwork uses the 69x100 cap (34.8).
        const auto& image = faderCap();

        if (! image.isNull())
        {
            if (image.getWidth() == 56 && image.getHeight() == 80)
                return FaderCapLayout { 56.0f, 80.0f, 28.5f };

            if (image.getWidth() == 69 && image.getHeight() == 100)
                return FaderCapLayout { 69.0f, 100.0f, 34.8f };
        }

        return FaderCapLayout { 56.0f, 80.0f, 28.5f };
    }

    return FaderCapLayout { 63.0f, 89.0f, 32.5f };
}

const juce::Image& buttonImage (ButtonIcon icon, bool pressed, bool active)
{
    static const std::array<const void*, 18> dataLight {
        assets::rew_inactive_png, assets::rew_pressed_png, assets::rew_active_png,
        assets::stop_inactive_png, assets::stop_pressed_png, assets::stop_active_png,
        assets::play_inactive_png, assets::play_pressed_png, assets::play_active_png,
        assets::pause_inactive_png, assets::pause_pressed_png, assets::pause_active_png,
        assets::ffw_inactive_png, assets::ffw_pressed_png, assets::ffw_active_png,
        assets::rec_inactive_png, assets::rec_pressed_png, assets::rec_active_png
    };
    static const std::array<size_t, 18> sizesLight {
        (size_t) assets::rew_inactive_pngSize, (size_t) assets::rew_pressed_pngSize, (size_t) assets::rew_active_pngSize,
        (size_t) assets::stop_inactive_pngSize, (size_t) assets::stop_pressed_pngSize, (size_t) assets::stop_active_pngSize,
        (size_t) assets::play_inactive_pngSize, (size_t) assets::play_pressed_pngSize, (size_t) assets::play_active_pngSize,
        (size_t) assets::pause_inactive_pngSize, (size_t) assets::pause_pressed_pngSize, (size_t) assets::pause_active_pngSize,
        (size_t) assets::ffw_inactive_pngSize, (size_t) assets::ffw_pressed_pngSize, (size_t) assets::ffw_active_pngSize,
        (size_t) assets::rec_inactive_pngSize, (size_t) assets::rec_pressed_pngSize, (size_t) assets::rec_active_pngSize
    };
    static const std::array<const void*, 18> dataAnalog {
        assets_analog01::rew_inactive_png, assets_analog01::rew_pressed_png, assets_analog01::rew_active_png,
        assets_analog01::stop_inactive_png, assets_analog01::stop_pressed_png, assets_analog01::stop_active_png,
        assets_analog01::play_inactive_png, assets_analog01::play_pressed_png, assets_analog01::play_active_png,
        assets_analog01::pause_inactive_png, assets_analog01::pause_pressed_png, assets_analog01::pause_active_png,
        assets_analog01::ffw_inactive_png, assets_analog01::ffw_pressed_png, assets_analog01::ffw_active_png,
        assets_analog01::rec_inactive_png, assets_analog01::rec_pressed_png, assets_analog01::rec_active_png
    };
    static const std::array<size_t, 18> sizesAnalog {
        (size_t) assets_analog01::rew_inactive_pngSize, (size_t) assets_analog01::rew_pressed_pngSize, (size_t) assets_analog01::rew_active_pngSize,
        (size_t) assets_analog01::stop_inactive_pngSize, (size_t) assets_analog01::stop_pressed_pngSize, (size_t) assets_analog01::stop_active_pngSize,
        (size_t) assets_analog01::play_inactive_pngSize, (size_t) assets_analog01::play_pressed_pngSize, (size_t) assets_analog01::play_active_pngSize,
        (size_t) assets_analog01::pause_inactive_pngSize, (size_t) assets_analog01::pause_pressed_pngSize, (size_t) assets_analog01::pause_active_pngSize,
        (size_t) assets_analog01::ffw_inactive_pngSize, (size_t) assets_analog01::ffw_pressed_pngSize, (size_t) assets_analog01::ffw_active_pngSize,
        (size_t) assets_analog01::rec_inactive_pngSize, (size_t) assets_analog01::rec_pressed_pngSize, (size_t) assets_analog01::rec_active_pngSize
    };

    static std::array<juce::Image, 36> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const auto skin = activeSkin();
    const auto& data = skin == Skin::analog01 ? dataAnalog : dataLight;
    const auto& sizes = skin == Skin::analog01 ? sizesAnalog : sizesLight;
    const auto iconIndex = (size_t) icon;
    const auto stateIndex = active ? 2u : (pressed ? 1u : 0u);
    const auto localIndex = iconIndex * 3u + stateIndex;
    const auto skinOffset = skin == Skin::analog01 ? 18u : 0u;
    const auto index = skinOffset + localIndex;

    if (images[index].isNull())
    {
        if (auto external = externalButtonFile (skin, (int) iconIndex, (int) stateIndex);
            external != juce::File())
            images[index] = decodeImageFile (external);

        if (images[index].isNull())
            images[index] = decodePng (data[localIndex], sizes[localIndex]);
    }

    return images[index];
}

const juce::Image& embeddedChannelButtonImage (ChannelButton button, int stateIndex)
{
    static std::array<juce::Image, 9> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const int b = juce::jlimit (0, 2, (int) button);
    const int s = juce::jlimit (0, 2, stateIndex);
    const int index = b * 3 + s;

    if (images[(size_t) index].isNull())
    {
        static const void* const data[9] = {
            assets_analog01::chrecbutton_inactive_png,
            assets_analog01::chrecbutton_pressed_png,
            assets_analog01::chrecbutton_active_png,
            assets_analog01::chmutebutton_inactive_png,
            assets_analog01::chmutebutton_pressed_png,
            assets_analog01::chmutebutton_active_png,
            assets_analog01::chsolobutton_inactive_png,
            assets_analog01::chsolobutton_pressed_png,
            assets_analog01::chsolobutton_active_png
        };
        static const size_t sizes[9] = {
            (size_t) assets_analog01::chrecbutton_inactive_pngSize,
            (size_t) assets_analog01::chrecbutton_pressed_pngSize,
            (size_t) assets_analog01::chrecbutton_active_pngSize,
            (size_t) assets_analog01::chmutebutton_inactive_pngSize,
            (size_t) assets_analog01::chmutebutton_pressed_pngSize,
            (size_t) assets_analog01::chmutebutton_active_pngSize,
            (size_t) assets_analog01::chsolobutton_inactive_pngSize,
            (size_t) assets_analog01::chsolobutton_pressed_pngSize,
            (size_t) assets_analog01::chsolobutton_active_pngSize
        };

        images[(size_t) index] = decodePng (data[index], sizes[index]);
    }

    return images[(size_t) index];
}

bool hasExternalChannelButtonSprite (Skin skin, bool newStyle)
{
    const auto dir = externalSkinDirectory (skin);

    if (dir == juce::File())
        return false;

    static const char* const newFolders[] = { "ch-rec-button", "ch-mute-button",
                                               "ch-solo-button" };
    static const char* const oldFolders[] = { "rec-button", "mute-button", "solo-button" };
    static const char* const stateNames[] = { "inactive", "pressed", "active" };

    for (int button = 0; button < 3; ++button)
    {
        const auto folder = juce::String (newStyle ? newFolders[button] : oldFolders[button]);

        for (const char* stateName : stateNames)
        {
            auto file = dir.getChildFile (folder)
                           .getChildFile (folder + "_" + stateName + ".png");

            if (file.existsAsFile())
                return true;

            file = dir.getChildFile (folder + "_" + stateName + ".png");

            if (file.existsAsFile())
                return true;
        }
    }

    return false;
}

const juce::Image& channelButtonImage (ChannelButton button, bool pressed, bool active)
{
    static std::array<juce::Image, 12> images;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        images.fill ({});
        loadedGeneration = assetGeneration;
    }

    const int buttonIndex = juce::jlimit (0, 3, (int) button);
    const int stateIndex = active ? 2 : (pressed ? 1 : 0);
    const int index = buttonIndex * 3 + stateIndex;

    if (images[(size_t) index].isNull())
    {
        const auto skin = activeSkin();

        if (auto external = externalChannelButtonFile (skin, buttonIndex, stateIndex);
            external != juce::File())
            images[(size_t) index] = decodeImageFile (external);

        if (images[(size_t) index].isNull() && skin == Skin::analog01 && buttonIndex <= 2)
            images[(size_t) index] = embeddedChannelButtonImage (button, stateIndex);
    }

    return images[(size_t) index];
}

juce::Rectangle<float> channelButtonSpriteBounds (Skin skin, ChannelButton button,
                                                  int channel)
{
    const int buttonIndex = juce::jlimit (0, 2, (int) button);

    if ((int) button > 2)
        return {};

    int width = 0;
    int height = 0;

    if (skin == activeSkin())
    {
        const auto& image = channelButtonImage (button, false, false);

        if (! image.isNull())
        {
            width = image.getWidth();
            height = image.getHeight();
        }
    }

    for (int state = 0; state < 3 && width <= 0; ++state)
    {
        juce::Image image;

        if (auto external = externalChannelButtonFile (skin, buttonIndex, state);
            external != juce::File())
            image = decodeImageFile (external);

        if (image.isNull() && skin == Skin::analog01 && buttonIndex <= 2)
            image = embeddedChannelButtonImage (button, state);

        if (! image.isNull())
        {
            width = image.getWidth();
            height = image.getHeight();
        }
    }

    if (width <= 0 || height <= 0)
        return {};

    const int c = juce::jlimit (0, 5, channel);

    if (skin == Skin::analog01)
    {
        const bool legacyExternalLayout = ! hasExternalChannelButtonSprite (skin, true)
                                          && hasExternalChannelButtonSprite (skin, false);

        if (legacyExternalLayout)
        {
            // Legacy external Analog_01 skins (old round sprites + old
            // background): origins measured against the baked buttons.
            static constexpr float xOrigins[6] = { 155.0f, 307.0f, 458.0f, 610.0f, 761.0f, 913.0f };
            static constexpr float yOrigins[3] = { 712.0f, 741.0f, 770.0f };
            return { xOrigins[c], yOrigins[buttonIndex], (float) width, (float) height };
        }

        // Current Analog_01 square buttons: 33x33 (Rec) and 33x34
        // (Mute/Solo) sprites aligned to the baked buttons in the updated
        // background_completo.png (channel origins X=152..910, Y=704/738/773).
        static constexpr float xOrigins[6] = { 152.0f, 303.0f, 455.0f, 607.0f, 758.0f, 910.0f };
        static constexpr float yOrigins[3] = { 704.0f, 738.0f, 773.0f };
        return { xOrigins[c], yOrigins[buttonIndex], (float) width, (float) height };
    }

    return { channelButtonCenterX (skin, c) - (float) width * 0.5f,
             channelButtonCenterY (skin, buttonIndex) - (float) height * 0.5f,
             (float) width, (float) height };
}

juce::Rectangle<int> eqInButtonSpriteBounds (Skin skin, int channel)
{
    if (skin != Skin::analog01)
        return {};

    const auto dir = externalSkinDirectory (skin);

    if (dir == juce::File())
        return {};

    bool hasSprite = false;

    for (int state = 0; state < 3; ++state)
        if (externalChannelButtonFile (skin, 3, state) != juce::File())
        {
            hasSprite = true;
            break;
        }

    if (! hasSprite)
        return {};

    int width = 0;
    int height = 0;

    if (skin == activeSkin())
    {
        const auto& image = channelButtonImage (ChannelButton::eqIn, false, false);

        if (! image.isNull())
        {
            width = image.getWidth();
            height = image.getHeight();
        }
    }

    for (int state = 0; state < 3 && width <= 0; ++state)
    {
        if (auto external = externalChannelButtonFile (skin, 3, state);
            external != juce::File())
        {
            if (auto image = decodeImageFile (external); ! image.isNull())
            {
                width = image.getWidth();
                height = image.getHeight();
            }
        }
    }

    if (width <= 0 || height <= 0)
        return {};

    const auto base = externalEqInButtonBounds();
    const int c = juce::jlimit (0, 5, channel);
    const float offset = channelFaderCenterX (Skin::analog01, c)
                         - channelFaderCenterX (Skin::analog01, 0);

    return { (int) std::lround ((float) base.getX() + offset),
             base.getY(), width, height };
}

int availableTapeFrameCount()
{
    static std::array<int, 2> counts { -1, -1 };
    const auto skin = activeSkin();
    const int index = skinIndex (skin);

    if (counts[(size_t) index] < 0)
        counts[(size_t) index] = countTapeFramesForSkin (skin);

    return counts[(size_t) index];
}

int tapeLoopFrameCount()
{
    static std::array<int, 2> loops { -1, -1 };
    const auto skin = activeSkin();
    const int index = skinIndex (skin);

    if (loops[(size_t) index] < 0)
    {
        const int available = availableTapeFrameCount();

        if (available <= 0)
            loops[(size_t) index] = 0;
        else if (available >= 138)
            loops[(size_t) index] = available;
        else
        {
            // The reel has three identical slots, so 46 exported frames are one
            // seamless visual period (120 degrees). With a partial set use the
            // largest multiple of 46 available for a clean loop.
            const int period = 46;
            const int usable = (available / period) * period;
            loops[(size_t) index] = usable > 0 ? usable : available;
        }
    }

    return loops[(size_t) index];
}

namespace
{
    struct TapeFrameCache
    {
        juce::CriticalSection lock;
        std::unordered_map<int, juce::Image> frames;
        int generation { -1 };
        bool preloadStarted { false };

        static int keyFor (Skin skin, int frameNumber)
        {
            return (skin == Skin::analog01 ? 100000 : 0) + frameNumber;
        }
    };

    std::shared_ptr<TapeFrameCache> tapeFrameCache()
    {
        static auto cache = std::make_shared<TapeFrameCache>();
        return cache;
    }

    void startTapeFramePreload (const std::shared_ptr<TapeFrameCache>& cache,
                                Skin skin, int generation, int frameCount)
    {
        {
            const juce::ScopedLock sl (cache->lock);

            if (cache->generation != generation || cache->preloadStarted)
                return;

            cache->preloadStarted = true;
        }

        juce::Thread::launch (juce::Thread::Priority::low,
                              [cache, skin, generation, frameCount]
        {
            for (int n = 1; n <= frameCount; ++n)
            {
                const int key = TapeFrameCache::keyFor (skin, n);

                {
                    const juce::ScopedLock sl (cache->lock);

                    if (cache->generation != generation)
                        return;

                    if (cache->frames.find (key) != cache->frames.end())
                        continue;
                }

                auto image = decodeTapeFrame (skin, n);

                if (image.isNull())
                    continue;

                const juce::ScopedLock sl (cache->lock);

                if (cache->generation != generation)
                    return;

                cache->frames.emplace (key, std::move (image));
            }
        });
    }
}

juce::Image tapeFrame (int frameNumber)
{
    const int available = availableTapeFrameCount();

    if (frameNumber < 1 || frameNumber > available)
        return {};

    const auto skin = activeSkin();
    const int generation = assetGeneration;
    const int key = TapeFrameCache::keyFor (skin, frameNumber);
    auto cache = tapeFrameCache();

    {
        const juce::ScopedLock sl (cache->lock);

        if (cache->generation != generation)
        {
            cache->frames.clear();
            cache->generation = generation;
            cache->preloadStarted = false;
        }

        if (const auto it = cache->frames.find (key); it != cache->frames.end())
            return it->second;
    }

    // Fill the cache in the background so the first playback loop doesn't
    // decode PNGs on the UI thread. If the user starts playing immediately,
    // the requested frame is still decoded synchronously as a fallback.
    startTapeFramePreload (cache, skin, generation, available);

    auto image = decodeTapeFrame (skin, frameNumber);

    if (image.isNull())
        return {};

    const juce::ScopedLock sl (cache->lock);

    if (cache->generation != generation)
        return image;

    return cache->frames.emplace (key, std::move (image)).first->second;
}

juce::Image knobFrame (KnobSeries series, float normalizedValue)
{
    const auto skin = activeSkin();

    if (skin == Skin::light)
        return {};

    const int frameNumber = 1 + juce::jlimit (0, knobFramesPerSeries - 1,
                                              (int) std::lround (juce::jlimit (0.0f, 1.0f, normalizedValue)
                                                                 * (float) (knobFramesPerSeries - 1)));
    const int seriesIndex = analog01KnobSeriesIndex (series);
    const int cacheKey = seriesIndex * knobFramesPerSeries + (frameNumber - 1);
    static std::unordered_map<int, juce::Image> cache;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        cache.clear();
        loadedGeneration = assetGeneration;
    }

    if (const auto it = cache.find (cacheKey); it != cache.end())
        return it->second;

    auto image = decodeKnobFrame (series, frameNumber);

    if (image.isNull())
        return {};

    cache.emplace (cacheKey, image);
    return image;
}

juce::Rectangle<int> analog01KnobSpriteBounds (KnobSeries series, int channel)
{
    if (activeSkin() != Skin::analog01)
        return {};

    KnobCenter center;

    if (! svgKnobCenterFor (svgPaths (Skin::analog01), series, channel, center))
        return {};

    const auto& frame = knobFrame (series, 0.0f);

    if (frame.isNull())
        return {};

    const int width = frame.getWidth();
    const int height = frame.getHeight();

    // The exported knob bodies are not pixel-centered in their transparent
    // sprites: the 75x74 color frames have their pivot at (37.5, 36) and the
    // new 125x125 Knob-azul-grande frames at (63, 61). Centering that pivot
    // on the SVG hitbox centre keeps the rendered knob concentric with the
    // baked tick ring of the new background.
    float pivotX = (float) width * 0.5f;
    float pivotY = (float) height * 0.5f;

    if (width == 125 && height == 125)
    {
        pivotX = 63.0f;
        pivotY = 61.0f;
    }
    else if (width == 75 && height == 74)
    {
        pivotX = 37.5f;
        pivotY = 36.0f;
    }

    return { (int) std::lround (center.x - pivotX),
             (int) std::lround (center.y - pivotY),
             width, height };
}

juce::Image compMeterFrame (float reductionDb)
{
    if (! isDark())
        return {};

    const float db = juce::jmax (0.0f, reductionDb);
    constexpr int anchorCount = (int) (sizeof (compMeterScale) / sizeof (compMeterScale[0]));
    float framePosition = (float) compMeterScale[anchorCount - 1].frame;

    if (db < compMeterScale[anchorCount - 1].db)
    {
        for (int i = 0; i + 1 < anchorCount; ++i)
        {
            const auto& a = compMeterScale[i];
            const auto& b = compMeterScale[i + 1];

            if (db <= b.db)
            {
                const float t = b.db > a.db ? (db - a.db) / (b.db - a.db) : 0.0f;
                framePosition = (float) a.frame + t * (float) (b.frame - a.frame);
                break;
            }
        }
    }

    const int frameNumber = juce::jlimit (1, compMeterFrames,
                                          (int) std::lround (framePosition));
    const int cacheKey = frameNumber;
    static std::unordered_map<int, juce::Image> cache;
    static int loadedGeneration = -1;

    if (loadedGeneration != assetGeneration)
    {
        cache.clear();
        loadedGeneration = assetGeneration;
    }

    if (const auto it = cache.find (cacheKey); it != cache.end())
        return it->second;

    const auto source = decodeCompMeterFrame (frameNumber);

    if (source.isNull())
        return {};

    auto sprite = keyCompMeterFrame (source);

    if (sprite.isNull())
        return {};

    cache.emplace (cacheKey, sprite);
    return sprite;
}

} // namespace tr256::skin3d
