#include "MainComponent.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

#include "Audio/ClipEditing.h"
#include "UI/AmpPanel.h"
#include "UI/DeckPanel.h"
#include "UI/ExportPanel.h"
#include "UI/LyricsPanel.h"
#include "UI/MasterStrip.h"
#include "UI/ProjectsPanel.h"
#include "UI/SettingsPanel.h"
#include "UI/Skin3D.h"
#include "UI/Theme.h"
#include "UI/Toolbar.h"
#include "UI/TrackStrip.h"
#include "UI/WaveformPanel.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

namespace tr256
{

namespace
{
    juce::String formatMarkerTime (double seconds)
    {
        auto total = (long long) std::floor (juce::jmax (0.0, seconds) * 100.0 + 1.0e-6);
        const int cs = (int) (total % 100);
        total /= 100;
        const int s = (int) (total % 60);
        const int m = (int) juce::jlimit ((long long) 0, (long long) 99, total / 60);

        return juce::String (m).paddedLeft ('0', 2) + ":"
               + juce::String (s).paddedLeft ('0', 2) + ":"
               + juce::String (cs).paddedLeft ('0', 2);
    }

    bool clipLess (const TrackClip& a, const TrackClip& b)
    {
        if (a.layer != b.layer)
            return a.layer < b.layer;

        return a.startSeconds < b.startSeconds;
    }

    juce::String sanitizeProjectFolderName (const juce::String& requestedName,
                                            const juce::String& fallback)
    {
        juce::String clean = requestedName.trim();

        if (clean.isEmpty())
            clean = fallback;

        juce::String safeName;
        const juce::String forbidden ("<>:\"/\\|?*");

        for (auto ch : clean)
        {
            if (ch < 32 || forbidden.containsChar (ch))
            {
                if (safeName.isNotEmpty() && ! safeName.endsWithChar (' '))
                    safeName << ' ';
            }
            else
            {
                safeName << ch;
            }
        }

        safeName = safeName.trim();

        while (safeName.isNotEmpty() && (safeName.endsWithChar ('.') || safeName.endsWithChar (' ')))
            safeName = safeName.dropLastCharacters (1);

        if (safeName.isEmpty())
            safeName = fallback;

        if (safeName.length() > 60)
            safeName = safeName.substring (0, 60).trimEnd();

        return safeName;
    }

    // ---- Undo/redo persistence helpers -------------------------------------

    constexpr int historyStoreSchemaVersion = 1;

    double readJsonNumber (const juce::DynamicObject& object, const char* name, double fallback)
    {
        const auto value = object.getProperty (name);
        return (value.isDouble() || value.isInt() || value.isInt64()) ? (double) value : fallback;
    }

    juce::int64 readJsonInt64 (const juce::DynamicObject& object, const char* name,
                               juce::int64 fallback)
    {
        const auto value = object.getProperty (name);

        if (value.isInt64())
            return (juce::int64) value;

        if (value.isInt() || value.isDouble())
            return (juce::int64) (double) value;

        return fallback;
    }

    bool readJsonBool (const juce::DynamicObject& object, const char* name, bool fallback)
    {
        const auto value = object.getProperty (name);

        if (value.isBool())
            return (bool) value;

        if (value.isInt() || value.isInt64() || value.isDouble())
            return ((double) value) != 0.0;

        return fallback;
    }

    bool isSafeHistoryAudioFileName (const juce::String& name)
    {
        if (name.length() < 6 || name.length() > 96 || ! name.endsWithIgnoreCase (".wav"))
            return false;

        const auto stem = name.dropLastCharacters (4);

        for (auto ch : stem)
            if (! ((ch >= '0' && ch <= '9')
                   || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F')))
                return false;

        return stem.isNotEmpty();
    }

    bool isSafeProjectAudioFileName (const juce::String& name)
    {
        if (name.isEmpty() || name.length() > 260 || ! name.endsWithIgnoreCase (".wav"))
            return false;

        if (juce::File::isAbsolutePath (name) || name.containsChar (':'))
            return false;

        const juce::File file (name);
        return file.getFileName() == name && file.getFileName().isNotEmpty()
               && name != "." && name != "..";
    }

    // Content key of a TrackAudio snapshot (length, sample rate and all float
    // samples in both channels). Identical snapshots share one stored WAV.
    juce::String historyAudioHash (const TrackAudio& audio)
    {
        juce::uint64 h1 = 1469598103934665603ULL;
        juce::uint64 h2 = 0x9e3779b97f4a7c15ULL;

        auto mixBits = [&h1, &h2] (juce::uint32 bits)
        {
            h1 ^= (juce::uint64) bits;
            h1 *= 1099511628211ULL;
            h2 ^= (juce::uint64) bits + 0x9e3779b97f4a7c15ULL + (h2 << 6) + (h2 >> 2);
            h2 *= 0xbf58476d1ce4e5b9ULL;
        };

        const auto length = audio.getLengthSamples();
        mixBits ((juce::uint32) ((juce::uint64) length & 0xffffffffULL));
        mixBits ((juce::uint32) (((juce::uint64) length) >> 32));

        const double sampleRate = audio.getSampleRate();
        juce::uint64 rateBits = 0;
        std::memcpy (&rateBits, &sampleRate, sizeof (rateBits));
        mixBits ((juce::uint32) (rateBits & 0xffffffffULL));
        mixBits ((juce::uint32) (rateBits >> 32));

        constexpr int blockSize = 8192;
        juce::AudioBuffer<float> buffer (2, blockSize);

        for (juce::int64 position = 0; position < length; position += blockSize)
        {
            const int count = (int) juce::jmin ((juce::int64) blockSize, length - position);
            audio.readBlock (position, buffer.getWritePointer (0), buffer.getWritePointer (1), count);

            for (int ch = 0; ch < 2; ++ch)
            {
                const float* samples = buffer.getReadPointer (ch);

                for (int i = 0; i < count; ++i)
                {
                    juce::uint32 bits = 0;
                    std::memcpy (&bits, samples + i, sizeof (bits));
                    mixBits (bits);
                }
            }
        }

        auto hex = [] (juce::uint64 value)
        {
            return juce::String::toHexString ((juce::int64) value)
                       .paddedLeft ('0', 16).toLowerCase();
        };

        return hex (h1) + hex (h2);
    }

    bool writeHistoryAudioFile (const TrackAudio& audio, const juce::File& destination,
                                juce::String& error)
    {
        const auto length = audio.getLengthSamples();

        if (length <= 0)
        {
            error = "No audio samples to store";
            return false;
        }

        const double sampleRate = audio.getSampleRate() > 1000.0 ? audio.getSampleRate() : 48000.0;
        destination.getParentDirectory().createDirectory();

        auto temp = destination.getSiblingFile (destination.getFileName() + ".tmp");
        temp.deleteFile();

        std::unique_ptr<juce::FileOutputStream> fileStream (new juce::FileOutputStream (temp));

        if (! fileStream->openedOk())
        {
            error = "Could not create " + destination.getFileName();
            temp.deleteFile();
            return false;
        }

        std::unique_ptr<juce::OutputStream> stream (std::move (fileStream));
        juce::WavAudioFormat wav;
        const auto options = juce::AudioFormatWriterOptions{}
                                 .withSampleRate (sampleRate)
                                 .withNumChannels (2)
                                 .withBitsPerSample (24);
        auto writer = wav.createWriterFor (stream, options);

        if (writer == nullptr)
        {
            error = "Could not create WAV " + destination.getFileName();
            temp.deleteFile();
            return false;
        }

        constexpr int blockSize = 8192;
        juce::AudioBuffer<float> buffer (2, blockSize);
        bool ok = true;

        for (juce::int64 position = 0; position < length; position += blockSize)
        {
            const int count = (int) juce::jmin ((juce::int64) blockSize, length - position);
            audio.readBlock (position, buffer.getWritePointer (0), buffer.getWritePointer (1), count);

            if (! writer->writeFromAudioSampleBuffer (buffer, 0, count))
            {
                ok = false;
                error = "Failed to write " + destination.getFileName();
                break;
            }
        }

        if (ok)
            writer->flush();

        writer.reset();

        if (! ok)
        {
            temp.deleteFile();
            return false;
        }

        if (destination.existsAsFile())
            destination.deleteFile();

        if (! temp.moveFileTo (destination))
        {
            error = "Could not finalize " + destination.getFileName();
            temp.deleteFile();
            return false;
        }

        return true;
    }

    std::shared_ptr<TrackAudio> readHistoryAudioFile (const juce::File& file,
                                                      double targetSampleRate,
                                                      juce::String& error)
    {
        if (! file.existsAsFile() || file.getSize() <= 0)
        {
            error = "Missing " + file.getFileName();
            return nullptr;
        }

        auto audio = std::make_shared<TrackAudio>();

        if (! audio->loadWav (file, targetSampleRate, error))
            return nullptr;

        return audio;
    }
}

// ===========================================================================
// Stage: fixed 1820 x 1080 logical canvas (full background image +
// full-width waveform container below all other elements)
// ===========================================================================

class Stage final : public juce::Component
{
public:
    Stage (MainComponent& ownerIn, Parameters& params, AudioEngine& engine)
        : owner (ownerIn),
          toolbar(),
          master (params),
          deck (params),
          reverbPanel (params),
          waveform(),
          lyricsPanel(),
          ampPanel (params, engine),
          settingsPanel (engine),
          exportPanel(),
          bankPrevButton (-1),
          bankNextButton (1)
    {
        for (int i = 0; i < numTracks; ++i)
            strips[(size_t) i] = std::make_unique<TrackStrip> (i, params);

        addAndMakeVisible (toolbar);
        addAndMakeVisible (master);
        addAndMakeVisible (deck);
        addAndMakeVisible (reverbPanel);
        addAndMakeVisible (waveform);

        for (auto& strip : strips)
            addAndMakeVisible (*strip);

        // Top-level bank paging arrows at the base of the first and last
        // visible channel columns (switch channels 1-6 <-> 7-12).
        addAndMakeVisible (bankPrevButton);
        addAndMakeVisible (bankNextButton);
        bankPrevButton.onClick = [this] { switchChannelBank (-1); };
        bankNextButton.onClick = [this] { switchChannelBank (1); };
        setChannelBank (0);

        // Projects side drawer sits above the console when opened from the
        // PROJECT toolbar button.
        addAndMakeVisible (projectsPanel);
        projectsPanel.setVisible (false);
        projectsPanel.onCloseRequested = [this] { owner.setProjectsPanelOpen (false); };
        projectsPanel.onChooseLibrary = [this] { owner.chooseLibraryFolder(); };
        projectsPanel.onRefreshRequested = [this] { owner.refreshProjectsPanel(); };
        projectsPanel.onNewProject = [this] (const juce::String& name, const juce::File& templateFile)
        {
            return owner.createNewProject (name, templateFile);
        };
        projectsPanel.onSaveTemplate = [this] (const juce::String& name)
        {
            return owner.saveCurrentAsTemplate (name);
        };
        projectsPanel.onDeleteTemplate = [this] (const juce::File& file)
        {
            owner.deleteTemplateRequested (file);
        };
        projectsPanel.onOpenProject = [this] (const juce::File& folder)
        {
            owner.openProjectFromLibrary (folder);
        };
        projectsPanel.onRenameProject = [this] (const juce::File& folder)
        {
            owner.renameProjectRequested (folder);
        };
        projectsPanel.onDeleteProject = [this] (const juce::File& folder)
        {
            owner.deleteProjectRequested (folder);
        };

        addAndMakeVisible (lyricsPanel);
        lyricsPanel.setVisible (false);
        lyricsPanel.setBounds ((int) skin3d::canvasWidth, 0,
                               LyricsPanel::preferredWidth, LyricsPanel::preferredHeight);
        lyricsPanel.onCloseRequested = [this] { owner.setLyricsPanelOpen (false); };
        lyricsPanel.onTextChanged = [this] { owner.handleLyricsChanged(); };

        addAndMakeVisible (ampPanel);
        ampPanel.setVisible (false);
        ampPanel.onCloseRequested = [this] { owner.setAmpPanelOpen (false); };
        ampPanel.onTrackSelected = [this] (int index) { owner.selectAmpTrack (index); };
        ampPanel.onParameterChanged = [this] { owner.parametersChanged(); };

        addAndMakeVisible (settingsPanel);
        settingsPanel.setVisible (false);
        settingsPanel.onCloseRequested = [this] { owner.setSettingsPanelOpen (false); };

        addAndMakeVisible (exportPanel);
        exportPanel.setVisible (false);
        exportPanel.onCloseRequested = [this] { owner.setExportPanelOpen (false); };
        exportPanel.onExportRequested = [this] (bool stems, const juce::File& folder)
        {
            owner.requestExport (stems, folder);
        };

        toolbar.onChooseProject = [this] { owner.toggleProjectsPanel(); };
        toolbar.onLyricsToggled = [this] { owner.toggleLyricsPanel(); };
        toolbar.onExport = [this] { owner.toggleExportPanel(); };
        toolbar.onAmpToggled = [this] { owner.toggleAmpPanel(); };
        toolbar.onSettings = [this] { owner.toggleSettingsPanel(); };
        toolbar.onMonitorToggled = [this] { owner.monitorToggled(); };
        toolbar.onMixABToggled = [this] { owner.selectMixSlot (owner.activeMixSlot == 0 ? 1 : 0); };
        toolbar.onMixBypassToggled = [this] { owner.toggleMixBypass(); };
        toolbar.onMetronomeToggled = [this] { owner.metronomeToggled(); };
        toolbar.onBpmChanged = [this] (float bpm) { owner.metronomeBpmChanged (bpm); };
        toolbar.onMetronomeVolumeChanged = [this] (float volume) { owner.metronomeVolumeChanged (volume); };
        toolbar.onUndo = [this] { owner.undo(); };
        toolbar.onRedo = [this] { owner.redo(); };

        for (auto& strip : strips)
        {
            strip->onParameterChanged = [this] { owner.parametersChanged(); };
            strip->onToggleChanged = [this] { owner.parametersToggled(); };
            strip->onNameChanged = [this] (int index, const juce::String& name) { owner.trackNameChanged (index, name); };
            strip->onEditFinished = [this] { owner.grabKeyboardFocus(); };
            strip->onContextMenu = [this] (int index) { owner.trackContextMenu (index); };
            strip->onMoveRequested = [this] (int slot, int direction)
            {
                owner.moveChannel (slot, direction);
            };
            strip->onSelectionToggled = [this] (int index)
            {
                toggleTrackSelection (index);
            };
            strip->onControlChanged = [this] (int source, TrackStrip::Control control, float delta)
            {
                if (source >= 0 && source < numTracks && selectedTracks[(size_t) source])
                {
                    for (int t = 0; t < numTracks; ++t)
                    {
                        if (t == source || ! selectedTracks[(size_t) t]
                            || strips[(size_t) t] == nullptr)
                            continue;

                        const float current = strips[(size_t) t]->getControlValue (control);
                        strips[(size_t) t]->applyLinkedControl (control, current + delta);
                    }
                }

                owner.parametersChanged();
            };
            strip->onToggleLinkChanged = [this] (int source, TrackStrip::ToggleControl toggle, bool state)
            {
                if (source >= 0 && source < numTracks && selectedTracks[(size_t) source])
                {
                    for (int t = 0; t < numTracks; ++t)
                        if (t != source && selectedTracks[(size_t) t]
                            && strips[(size_t) t] != nullptr)
                            strips[(size_t) t]->applyLinkedToggle (toggle, state);
                }

                owner.parametersToggled();
            };
        }

        master.onParameterChanged = [this] { owner.parametersChanged(); };
        master.onMonitorOutChanged = [this] { owner.monitorOutChanged(); };

        deck.onPress = [this] (TransportAction action) { owner.handleTransportPress (action); };
        deck.onRelease = [this] (TransportAction action) { owner.handleTransportRelease (action); };
        waveform.onGridChanged = [this] (bool enabled)
        {
            owner.gridChanged (enabled);
        };
        waveform.onTrimOnlyChanged = [this] (bool on)
        {
            owner.persistWaveformTrimOnlyPreference (on);
            owner.applyTrimRangeToEngine();
        };
        waveform.onVerticalZoomChanged = [this] (float value)
        {
            owner.persistWaveformVerticalZoomPreference (value);
        };
        waveform.onMarkIn = [this] { owner.setTrimInAtPlayhead(); };
        waveform.onMarkOut = [this] { owner.setTrimOutAtPlayhead(); };
        waveform.onPunchToggle = [this] { owner.togglePunchIn(); };
        waveform.onPunchOutToggle = [this] { owner.togglePunchOut(); };
        waveform.onClipTrimmed = [this] (int trackIndex, int clipIndex, double newStart, double newEnd)
        {
            owner.handleClipTrimmed (trackIndex, clipIndex, newStart, newEnd);
        };
        waveform.onClipDeleteRequested = [this] (int trackIndex, int clipIndex)
        {
            owner.handleClipDeleted (trackIndex, clipIndex);
        };
        waveform.onClipMoved = [this] (int trackIndex, int clipIndex, double newStart)
        {
            owner.handleClipMoved (trackIndex, clipIndex, newStart);
        };
        waveform.onClipGainChanging = [this] (int trackIndex, int clipIndex, float gainDb)
        {
            owner.handleClipGainChanging (trackIndex, clipIndex, gainDb);
        };
        waveform.onClipGainChanged = [this] (int trackIndex, int clipIndex, float gainDb)
        {
            owner.handleClipGainChanged (trackIndex, clipIndex, gainDb);
        };
        waveform.onClipSliceRequested = [this] (int trackIndex, int clipIndex, double cutSeconds)
        {
            owner.handleClipSliced (trackIndex, clipIndex, cutSeconds);
        };
        waveform.onClipDuplicateRequested = [this] (int trackIndex, int clipIndex, double gridSeconds)
        {
            owner.handleClipDuplicated (trackIndex, clipIndex, gridSeconds);
        };
        waveform.onSeekRequested = [this] (double normalised) { owner.seekToNormalised (normalised); };
        waveform.onSeekScrubChanged = [this] (bool active)
        {
            owner.waveformScrubHeld = active;
            owner.updateScrubDirection();
        };
        reverbPanel.onReverbChanged = [this] { owner.reverbChanged(); };
        deck.onStatusFlash = [this] (const juce::String& text, juce::Colour colour)
        {
            toolbar.setStatus (text, colour);
        };

        applySkin (skin3d::activeSkin());
    }

    void applySkin (skin3d::Skin skin)
    {
        skin3d::setActiveSkin (skin);

        for (auto& strip : strips)
            strip->applySkin();

        master.refreshThemeColours();
        reverbPanel.refreshThemeColours();
        waveform.refreshThemeColours();
        projectsPanel.refreshThemeColours();
        lyricsPanel.refreshThemeColours();
        ampPanel.refreshThemeColours();
        settingsPanel.refreshThemeColours();
        exportPanel.refreshThemeColours();

        master.resized();
        master.repaint();
        deck.resized();
        deck.repaint();

        auto refreshTree = [] (auto&& self, juce::Component& c) -> void
        {
            c.repaint();

            for (int i = 0; i < c.getNumChildComponents(); ++i)
                self (self, *c.getChildComponent (i));
        };

        refreshTree (refreshTree, *this);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colours::windowBackground);

        // Full Blender 3D background image (1820 x 1080) fills the whole logical
        // canvas without cropping or distortion; the command toolbar is
        // overlaid on its baked header bar (top-bar).
        const auto& faceplate = skin3d::faceplate();

        if (! faceplate.isNull())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImageAt (faceplate, 0, 0, false);
        }
    }

    void resized() override
    {
        toolbar.setBounds (skin3d::topBarBounds());

        // 3D faceplate skin: the six visible strips map to the six baked
        // channel columns (bank 0 = channels 1-6, bank 1 = channels 7-12),
        // plus the reverb/master column and deck.
        for (int i = 0; i < numTracks; ++i)
            strips[(size_t) i]->setBounds (skin3d::stripBounds (i % tracksPerBank));

        // Bank arrows sit inside the bottom of the first/last channel strip
        // (above the panel edge and waveform display); wider than the 22 px
        // channel-position arrows under the name display.
        const int bankButtonW = 46;
        const int bankButtonH = 16;
        const int bankButtonY = skin3d::stripBounds (0).getBottom() - bankButtonH - 4;
        const int firstCentreX = skin3d::stripBounds (0).getCentreX();
        const int lastCentreX = skin3d::stripBounds (tracksPerBank - 1).getCentreX();
        bankPrevButton.setBounds (firstCentreX - bankButtonW / 2, bankButtonY,
                                  bankButtonW, bankButtonH);
        bankNextButton.setBounds (lastCentreX - bankButtonW / 2, bankButtonY,
                                  bankButtonW, bankButtonH);

        reverbPanel.setBounds (skin3d::reverbBounds());
        master.setBounds (skin3d::masterBounds());
        deck.setBounds (skin3d::deckBounds());
        waveform.setBounds (skin3d::waveformBounds());
        // The projects drawer and the lyrics/notes drawer share the same
        // physical slot beside the main console (right edge, full height).
        projectsPanel.setBounds ((int) skin3d::canvasWidth, 0,
                                 ProjectsPanel::preferredWidth, ProjectsPanel::preferredHeight);
        lyricsPanel.setBounds ((int) skin3d::canvasWidth, 0,
                               LyricsPanel::preferredWidth, LyricsPanel::preferredHeight);
        ampPanel.setBounds ((int) skin3d::canvasWidth, 0,
                            AmpPanel::preferredWidth, AmpPanel::preferredHeight);
        settingsPanel.setBounds ((int) skin3d::canvasWidth, 0,
                                 SettingsPanel::preferredWidth, SettingsPanel::preferredHeight);
        exportPanel.setBounds ((int) skin3d::canvasWidth, 0,
                               ExportPanel::preferredWidth, ExportPanel::preferredHeight);
    }

    int getChannelBank() const noexcept { return channelBank; }
    int getVisibleTrackStart() const noexcept { return channelBank * tracksPerBank; }

    bool isTrackSelected (int track) const noexcept
    {
        return track >= 0 && track < numTracks && selectedTracks[(size_t) track];
    }

    void toggleTrackSelection (int track)
    {
        if (track < 0 || track >= numTracks)
            return;

        selectedTracks[(size_t) track] = ! selectedTracks[(size_t) track];

        if (strips[(size_t) track] != nullptr)
            strips[(size_t) track]->setSelected (selectedTracks[(size_t) track]);

        int count = 0;
        int selectedIndex = -1;

        for (int t = 0; t < numTracks; ++t)
            if (selectedTracks[(size_t) t])
            {
                count++;
                selectedIndex = t;
            }

        if (count == 0)
            toolbar.setStatus ("No channels selected", theme::colours::mute);
        else if (count == 1)
            toolbar.setStatus ("Channel " + juce::String (selectedIndex + 1) + " selected",
                               theme::colours::mute);
        else
            toolbar.setStatus (juce::String (count) + " channels selected - controls linked",
                               theme::colours::mute);

        owner.markProjectDirty();
    }

    void clearTrackSelection()
    {
        selectedTracks.fill (false);

        for (auto& strip : strips)
            if (strip != nullptr)
                strip->setSelected (false);
    }

    std::array<bool, numTracks> getSelectedTracks() const noexcept { return selectedTracks; }

    void setTrackSelection (const std::array<bool, numTracks>& selection)
    {
        selectedTracks = selection;

        for (int t = 0; t < numTracks; ++t)
            if (strips[(size_t) t] != nullptr)
                strips[(size_t) t]->setSelected (selectedTracks[(size_t) t]);
    }

    void swapTrackSelection (int a, int b)
    {
        if (a < 0 || a >= numTracks || b < 0 || b >= numTracks || a == b)
            return;

        std::swap (selectedTracks[(size_t) a], selectedTracks[(size_t) b]);

        if (strips[(size_t) a] != nullptr)
            strips[(size_t) a]->setSelected (selectedTracks[(size_t) a]);

        if (strips[(size_t) b] != nullptr)
            strips[(size_t) b]->setSelected (selectedTracks[(size_t) b]);
    }

    void setChannelBank (int newBank)
    {
        channelBank = juce::jlimit (0, numChannelBanks - 1, newBank);
        const int firstVisible = channelBank * tracksPerBank;

        for (int i = 0; i < numTracks; ++i)
            strips[(size_t) i]->setVisible (i >= firstVisible
                                            && i < firstVisible + tracksPerBank);

        bankPrevButton.setCanSwitch (channelBank > 0);
        bankNextButton.setCanSwitch (channelBank < numChannelBanks - 1);
        bankPrevButton.setTooltip ("Show channels 1-6");
        bankNextButton.setTooltip ("Show channels 7-12");
        repaint();
    }

    void switchChannelBank (int delta)
    {
        const int target = channelBank + delta;

        if (target < 0 || target >= numChannelBanks)
            return;

        setChannelBank (target);
        toolbar.setStatus (channelBank == 0 ? "Channels 1-6" : "Channels 7-12",
                           theme::colours::mute);
    }

    MainComponent& owner;
    Toolbar toolbar;
    std::array<std::unique_ptr<TrackStrip>, numTracks> strips;
    MasterStrip master;
    DeckPanel deck;
    ReverbPanel reverbPanel;
    WaveformPanel waveform;
    ProjectsPanel projectsPanel;
    LyricsPanel lyricsPanel;
    AmpPanel ampPanel;
    SettingsPanel settingsPanel;
    ExportPanel exportPanel;
    ChannelBankButton bankPrevButton;
    ChannelBankButton bankNextButton;
    int channelBank { 0 };
    std::array<bool, numTracks> selectedTracks {};
};

/** Clicking anywhere in the main console while a side drawer is open returns
    keyboard focus from the drawer's text fields to the main component, so the
    global shortcuts work again without closing the drawer. Clicks inside the
    drawer or inside a main-panel text editor are left alone. */
class MainAreaFocusMouseListener final : public juce::MouseListener
{
public:
    MainAreaFocusMouseListener (MainComponent& ownerToUse, Stage& stageToUse)
        : owner (ownerToUse), stage (stageToUse)
    {
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! owner.isSidePanelOpen())
            return;

        auto* leaf = e.originalComponent;

        if (leaf == nullptr || isInsideSidePanel (leaf))
            return;

        for (auto* c = leaf; c != nullptr; c = c->getParentComponent())
            if (dynamic_cast<juce::TextEditor*> (c) != nullptr)
                return;

        auto* focused = juce::Component::getCurrentlyFocusedComponent();

        if (focused == nullptr || isInsideSidePanel (focused))
            owner.grabKeyboardFocus();
    }

private:
    static bool isWithin (const juce::Component* child, const juce::Component* ancestor)
    {
        for (auto* c = child; c != nullptr; c = c->getParentComponent())
            if (c == ancestor)
                return true;

        return false;
    }

    bool isInsideSidePanel (const juce::Component* component) const
    {
        return isWithin (component, &stage.projectsPanel)
               || isWithin (component, &stage.lyricsPanel)
               || isWithin (component, &stage.ampPanel)
               || isWithin (component, &stage.settingsPanel)
               || isWithin (component, &stage.exportPanel);
    }

    MainComponent& owner;
    Stage& stage;
};

// ===========================================================================
// MainComponent
// ===========================================================================

MainComponent::MainComponent (Mode componentMode, const juce::File& startupProjectFolder)
    : mode (componentMode),
      engine (parameters)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    setLookAndFeel (&lookAndFeel);
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

    if (mode == Mode::live)
        parameters.masterMonitorOut.store (readMonitorOutPreference(), std::memory_order_relaxed);

    stage = std::make_unique<Stage> (*this, parameters, engine);
    addAndMakeVisible (*stage);
    mainAreaFocusMouseListener = std::make_unique<MainAreaFocusMouseListener> (*this, *stage);
    stage->addMouseListener (mainAreaFocusMouseListener.get(), true);
    tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 700);
    Knob::setValueTipCallbacks (
        [safe = juce::Component::SafePointer<MainComponent> (this)]
        (const juce::String& text, juce::Point<int> screenPos)
        {
            if (safe != nullptr && safe->tooltipWindow != nullptr)
                safe->tooltipWindow->displayTip (screenPos, text);
        },
        [safe = juce::Component::SafePointer<MainComponent> (this)]
        {
            if (safe != nullptr && safe->tooltipWindow != nullptr)
                safe->tooltipWindow->hideTip();
        });

    if (mode == Mode::preview)
    {
        project = ProjectState::defaultForFolder (ProjectState::defaultProjectFolder());
        project.projectName = "My Project";

        MixSnapshot snap;
        for (int t = 0; t < numTracks; ++t)
        {
            snap.tracks[(size_t) t] = project.tracks[(size_t) t].settings;
            snap.tracks[(size_t) t].armed = false;
        }

        snap.master = project.master;
        snap.reverb = project.reverb;
        parameters.apply (snap);
        syncUiFromParameters();
        resetMixSnapshots();
        stage->toolbar.setProjectName (project.projectName);
        stage->toolbar.setStatus ("Ready", theme::colours::mute);
        stage->toolbar.setCommandEnabled (false, false);
        return;
    }

    waveformTrimOnlyPreference = readWaveformTrimOnlyPreference();
    waveformVerticalZoomPreference = readWaveformVerticalZoomPreference();

    if (startupProjectFolder != juce::File())
    {
        // Explicit --project-folder: open it for this session without
        // touching the remembered project/library (useful for tests and
        // portable use). The library root starts as its parent folder so
        // sibling projects are visible in the side panel.
        projectFolder = startupProjectFolder;
        rememberProjectFolder = false;
        libraryRootFolder = projectFolder.getParentDirectory();

        if (! libraryRootFolder.isDirectory())
            libraryRootFolder = projectFolder;
    }
    else
    {
        projectFolder = readRememberedProjectFolder();
        libraryRootFolder = readRememberedLibraryFolder();

        if (! libraryRootFolder.isDirectory())
        {
            libraryRootFolder = projectFolder.getParentDirectory();

            if (! libraryRootFolder.isDirectory())
                libraryRootFolder = ProjectState::defaultProjectFolder().getParentDirectory();
        }
    }

    engine.setProjectFolder (projectFolder);

    const juce::String openError = engine.open();
    lastKnownSampleRate = engine.getSampleRate();
    lastDeviceSummary = engine.getDeviceSummary();

    loadProject (projectFolder, true);

    if (openError.isNotEmpty())
        stage->toolbar.setStatus ("No audio device: " + openError, theme::colours::coral);
    else
        stage->toolbar.setStatus ("Ready - " + engine.getDeviceSummary(), theme::colours::mute);

    stage->toolbar.setMonitorOn (engine.outputMonitoringEnabled.load());

    lastFrameMs = juce::Time::getMillisecondCounterHiRes();
    lastDeviceCheckMs = lastFrameMs;
    vBlankAttachment = std::make_unique<juce::VBlankAttachment> (
        this, [this] (double timestampSec) { onDisplayVBlank (timestampSec); });
    startTimerHz (60); // fallback if display vblank callbacks are unavailable
}

MainComponent::~MainComponent()
{
    stopTimer();
    vBlankAttachment.reset();

    if (mode == Mode::live)
    {
        if (engine.isRecording())
        {
            engine.stop();
            handleRecordingFinished();
        }

        // Never abandon an in-flight edited-track save when the window closes:
        // the saver writes to a temporary file and only replaces the project
        // WAV when complete.
        engine.waitForSaveToFinish();
        juce::String ignored;
        std::vector<int> saved;
        engine.consumeSaveFinished (ignored, saved);

        saveProjectNow();

        // A shutdown can also be requested while the history flush/queued save
        // is still pending; drain it before destroying the engine.
        engine.waitForSaveToFinish();
        engine.consumeSaveFinished (ignored, saved);
    }

    exporter.reset();
    fileChooser.reset();
    Knob::setValueTipCallbacks ({}, {});
    tooltipWindow.reset();

    if (stage != nullptr && mainAreaFocusMouseListener != nullptr)
        stage->removeMouseListener (mainAreaFocusMouseListener.get());

    engine.close();
    stage.reset();
    mainAreaFocusMouseListener.reset();
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void MainComponent::preparePreviewSnapshot()
{
    stage->deck.setCounterSeconds (0.0);
    stage->waveform.setOverview ({}, 0.0, false);
    stage->deck.setVuPeaks (0.0f, 0.0f);
    stage->deck.advance (0.016, TransportState::stopped, 0.0);

    for (auto& strip : stage->strips)
        strip->setMeters (0.0f, 0.0f, 0.016f);

    stage->master.setMeters (0.0f, 0.0f, 0.0f, 0.0f, 0.016f);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (theme::colours::windowBackground);
}

void MainComponent::resized()
{
    if (stage == nullptr)
        return;

    const double logicalWidth = (double) canvasWidth + (isSidePanelOpen() ? (double) sidePanelWidth : 0.0);
    const double logicalHeight = (double) canvasHeight;
    const double scale = juce::jmin ((double) getWidth() / logicalWidth,
                                     (double) getHeight() / logicalHeight);
    const double ox = ((double) getWidth() - logicalWidth * scale) * 0.5;
    const double oy = ((double) getHeight() - logicalHeight * scale) * 0.5;

    stage->setBounds (0, 0, (int) std::lround (logicalWidth), canvasHeight);
    stage->setTransform (juce::AffineTransform::scale ((float) scale).translated ((float) ox, (float) oy));
}

// ---------------------------------------------------------------------------
// Keyboard
// ---------------------------------------------------------------------------

bool MainComponent::isEditingText() const
{
    return dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr;
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    if (mode != Mode::live || isEditingText())
        return false;

    const int code = key.getKeyCode();

    if (code == juce::KeyPress::F5Key)
    {
        reloadSkinAssets();
        return true;
    }

    if (code == juce::KeyPress::escapeKey)
    {
        handleStop();
        return true;
    }

    // Home / End jump the playhead to the start / end of the recording
    // timeline (full timeline while stopped or paused; clamped to the active
    // IN/OUT range while rolling, like waveform seeks and REW/FFW).
    if (code == juce::KeyPress::homeKey || code == juce::KeyPress::endKey)
    {
        const auto state = engine.getTransportState();

        if (state != TransportState::recording)
        {
            const double timeline = engine.getTimelineLengthSeconds();
            double target = code == juce::KeyPress::endKey ? timeline : 0.0;

            if (state == TransportState::playing)
            {
                const double rangeStart = engine.getEffectiveRangeStart (timeline);
                const double rangeEnd = engine.getEffectiveRangeEnd (timeline);
                target = juce::jlimit (rangeStart, rangeEnd, target);
            }

            if (std::abs (engine.getPlayheadSeconds() - target) > 1.0e-9)
                engine.seekTo (target);
        }

        return true;
    }

    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
    {
        if (stage != nullptr && stage->waveform.deleteSelectedClip())
            return true;
    }

    const auto mods = key.getModifiers();

    if (mods.isCommandDown() && ! mods.isAltDown())
    {
        if (code == 'Z' || code == 'z')
            return mods.isShiftDown() ? redo() : undo();

        if (code == 'Y' || code == 'y')
            return redo();
    }

    if (mods.isCommandDown() && (code == 'D' || code == 'd'))
    {
        if (stage != nullptr && stage->waveform.duplicateSelectedClip (mods.isAltDown()))
            return true;
    }

    if (! mods.isCommandDown() && (code == 'S' || code == 's'))
    {
        if (stage != nullptr && stage->waveform.sliceSelectedClip (mods.isAltDown()))
            return true;
    }

    if (code == juce::KeyPress::spaceKey)
    {
        if (! spaceKeyHeld)
        {
            spaceKeyHeld = true;
            engine.playTransportSound (true);
            handleTogglePlay();
        }

        return true;
    }

    const auto character = key.getTextCharacter();

    // Number keys 1..6 toggle the REC arm state of the matching visible
    // channel in the current bank (channels 1-6 or 7-12): same effect as
    // clicking its GRAVAR button; activation is not undoable.
    if (! mods.isCommandDown() && ! mods.isAltDown()
        && character >= '1' && character <= '6')
    {
        const int slot = (int) character - (int) '1';

        if (slot >= 0 && slot < tracksPerBank
            && ! numberKeyHeld[(size_t) slot])
        {
            numberKeyHeld[(size_t) slot] = true;

            if (stage != nullptr
                && engine.getTransportState() != TransportState::recording)
            {
                const int track = stage->getVisibleTrackStart() + slot;

                if (track >= 0 && track < numTracks)
                {
                    auto& armed = parameters.tracks[(size_t) track].armed;
                    const bool newState = ! armed.load (std::memory_order_relaxed);
                    armed.store (newState, std::memory_order_relaxed);
                    stage->strips[(size_t) track]->setArmed (newState);
                    parametersToggled();
                }
            }
        }

        return true;
    }

    if (! mods.isCommandDown() && ! mods.isAltDown()
        && (character == 'c' || character == 'C'))
    {
        if (! cKeyHeld)
        {
            cKeyHeld = true;
            metronomeToggled();
        }

        return true;
    }

    if (! mods.isCommandDown() && ! mods.isAltDown()
        && (character == 'm' || character == 'M'))
    {
        if (! mKeyHeld)
        {
            mKeyHeld = true;
            monitorToggled();
        }

        return true;
    }

    // [ / ] toggle IN / OUT, and , / . toggle PUNCH IN / PUNCH OUT, using the
    // same set-at-playhead / clear behavior as the waveform marker buttons.
    // AltGr (Ctrl+Alt) is allowed so layouts that type brackets with AltGr work.
    const bool altGr = mods.isCommandDown() && mods.isAltDown();

    if ((! mods.isCommandDown() || altGr)
        && (character == '[' || character == ']'
            || character == ',' || character == '.'
            || character == ';' || character == '/'))
    {
        if (character == '[')
        {
            if (! inKeyHeld)
            {
                inKeyHeld = true;
                setTrimInAtPlayhead();
            }
        }
        else if (character == ']')
        {
            if (! outKeyHeld)
            {
                outKeyHeld = true;
                setTrimOutAtPlayhead();
            }
        }
        else if (character == ',')
        {
            if (! punchInKeyHeld)
            {
                punchInKeyHeld = true;
                togglePunchIn();
            }
        }
        else if (character == '.')
        {
            if (! punchOutKeyHeld)
            {
                punchOutKeyHeld = true;
                togglePunchOut();
            }
        }
        else if (character == ';')
        {
            if (! trimOnlyKeyHeld)
            {
                trimOnlyKeyHeld = true;

                if (stage != nullptr)
                    stage->waveform.toggleTrimOnly();
            }
        }
        else if (! gridKeyHeld)
        {
            gridKeyHeld = true;

            if (stage != nullptr)
                stage->waveform.toggleGrid();
        }

        return true;
    }

    if (character == 'r' || character == 'R')
    {
        if (! rKeyHeld)
        {
            rKeyHeld = true;
            engine.playTransportSound (true);
            handleToggleRecord();
        }

        return true;
    }

    if (code == juce::KeyPress::leftKey)
    {
        if (! rewKeyHeld)
        {
            rewKeyHeld = true;
            stage->deck.setHeld (TransportAction::rew, true);
            engine.playTransportSound (true);
            updateScrubDirection();
        }

        return true;
    }

    if (code == juce::KeyPress::rightKey)
    {
        if (! ffKeyHeld)
        {
            ffKeyHeld = true;
            stage->deck.setHeld (TransportAction::ff, true);
            engine.playTransportSound (true);
            updateScrubDirection();
        }

        return true;
    }

    if (code == juce::KeyPress::upKey)
    {
        if (! upKeyHeld)
        {
            upKeyHeld = true;
            adjustMonitorOut (0.05f);
        }

        return true;
    }

    if (code == juce::KeyPress::downKey)
    {
        if (! downKeyHeld)
        {
            downKeyHeld = true;
            adjustMonitorOut (-0.05f);
        }

        return true;
    }

    return false;
}

bool MainComponent::keyStateChanged (bool)
{
    if (mode != Mode::live || isEditingText())
        return false;

    bool handled = false;

    if (spaceKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::spaceKey))
    {
        spaceKeyHeld = false;
        engine.playTransportSound (false);
        handled = true;
    }

    if (rKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown ('R'))
    {
        rKeyHeld = false;
        engine.playTransportSound (false);
        handled = true;
    }

    if (cKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown ('C'))
    {
        cKeyHeld = false;
        handled = true;
    }

    if (mKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown ('M'))
    {
        mKeyHeld = false;
        handled = true;
    }

    if (inKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown ('['))
    {
        inKeyHeld = false;
        handled = true;
    }

    if (outKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (']'))
    {
        outKeyHeld = false;
        handled = true;
    }

    if (punchInKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (','))
    {
        punchInKeyHeld = false;
        handled = true;
    }

    if (punchOutKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown ('.'))
    {
        punchOutKeyHeld = false;
        handled = true;
    }

    if (trimOnlyKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (';'))
    {
        trimOnlyKeyHeld = false;
        handled = true;
    }

    if (gridKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown ('/'))
    {
        gridKeyHeld = false;
        handled = true;
    }

    for (int slot = 0; slot < tracksPerBank; ++slot)
    {
        if (numberKeyHeld[(size_t) slot]
            && ! juce::KeyPress::isKeyCurrentlyDown ('1' + slot))
        {
            numberKeyHeld[(size_t) slot] = false;
            handled = true;
        }
    }

    if (rewKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::leftKey))
    {
        rewKeyHeld = false;
        stage->deck.setHeld (TransportAction::rew, false);
        engine.playTransportSound (false);
        updateScrubDirection();
        handled = true;
    }

    if (ffKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::rightKey))
    {
        ffKeyHeld = false;
        stage->deck.setHeld (TransportAction::ff, false);
        engine.playTransportSound (false);
        updateScrubDirection();
        handled = true;
    }

    if (upKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::upKey))
    {
        upKeyHeld = false;
        handled = true;
    }

    if (downKeyHeld && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::downKey))
    {
        downKeyHeld = false;
        handled = true;
    }

    return handled;
}

void MainComponent::focusLost (FocusChangeType)
{
    releaseAllHeldInputs();
}

void MainComponent::releaseAllHeldInputs()
{
    if (spaceKeyHeld)
    {
        spaceKeyHeld = false;
        engine.playTransportSound (false);
    }

    if (rKeyHeld)
    {
        rKeyHeld = false;
        engine.playTransportSound (false);
    }

    cKeyHeld = false;
    mKeyHeld = false;
    upKeyHeld = false;
    downKeyHeld = false;
    inKeyHeld = false;
    outKeyHeld = false;
    punchInKeyHeld = false;
    punchOutKeyHeld = false;
    trimOnlyKeyHeld = false;
    gridKeyHeld = false;
    numberKeyHeld.fill (false);

    if (rewKeyHeld)
    {
        rewKeyHeld = false;
        stage->deck.setHeld (TransportAction::rew, false);
    }

    if (ffKeyHeld)
    {
        ffKeyHeld = false;
        stage->deck.setHeld (TransportAction::ff, false);
    }

    rewMouseHeld = false;
    ffMouseHeld = false;
    waveformScrubHeld = false;
    updateScrubDirection();
}

// ---------------------------------------------------------------------------
// Transport
// ---------------------------------------------------------------------------

void MainComponent::updateScrubDirection()
{
    int direction = 0;

    if (rewMouseHeld || rewKeyHeld)
        --direction;

    if (ffMouseHeld || ffKeyHeld)
        ++direction;

    const bool held = direction != 0;

    if (direction != lastRawScrubDirection)
    {
        lastRawScrubDirection = direction;
        scrubBoundaryReached = false;
    }

    const auto state = engine.getTransportState();
    bool canMove = false;

    if (held && state != TransportState::recording && ! scrubBoundaryReached)
    {
        const double timeline = engine.getTimelineLengthSeconds();
        const double position = engine.getPlayheadSeconds();
        const double rangeStart = engine.getEffectiveRangeStart (timeline);
        const double rangeEnd = engine.getEffectiveRangeEnd (timeline);

        constexpr double epsilon = 1.0e-6;

        if (timeline > 0.0)
        {
            if (direction < 0)
                canMove = position > rangeStart + epsilon;
            else if (direction > 0)
                canMove = position < rangeEnd - epsilon;
        }

        if (! canMove)
            scrubBoundaryReached = true;
    }

    // Reels, roll sound and playhead movement stop at the start/end boundary;
    // holding REW/FFW still mutes playback until the button is released.
    scrubDirection = canMove ? direction : 0;
    engine.setScrubMuted (held || waveformScrubHeld);
    engine.setRollSoundActive (canMove);
}

void MainComponent::handleTransportPress (TransportAction action)
{
    if (mode != Mode::live)
        return;

    switch (action)
    {
        case TransportAction::rew:
            rewMouseHeld = true;
            updateScrubDirection();
            engine.playTransportSound (true);
            break;

        case TransportAction::ff:
            ffMouseHeld = true;
            updateScrubDirection();
            engine.playTransportSound (true);
            break;

        case TransportAction::stop:
            engine.playTransportSound (true);
            handleStop();
            break;

        case TransportAction::play:
            engine.playTransportSound (true);
            handleTogglePlay();
            break;

        case TransportAction::pause:
        {
            engine.playTransportSound (true);
            const auto state = engine.getTransportState();

            if (state == TransportState::recording)
            {
                finishRecordingFromTransport (true);
            }
            else if (state == TransportState::playing)
            {
                engine.pause();
                stage->deck.flashStatus ("Paused", theme::colours::mute);
            }
            else if (state == TransportState::paused)
            {
                handleTogglePlay();
            }
            break;
        }

        case TransportAction::rec:
            engine.playTransportSound (true);
            handleToggleRecord();
            break;
    }
}

void MainComponent::handleTransportRelease (TransportAction action)
{
    if (mode != Mode::live)
        return;

    engine.playTransportSound (false);

    if (action == TransportAction::rew)
    {
        rewMouseHeld = false;
        updateScrubDirection();
    }
    else if (action == TransportAction::ff)
    {
        ffMouseHeld = false;
        updateScrubDirection();
    }
}

void MainComponent::syncArmButtons (TransportState state)
{
    const bool enabled = state != TransportState::recording;

    for (auto& strip : stage->strips)
        strip->setArmEnabled (enabled);
}

void MainComponent::finishRecordingFromTransport (bool pausePlayback)
{
    engine.finishRecordingKeepPlaying();

    if (pausePlayback)
        engine.pause();

    handleRecordingFinished();
    syncArmButtons (engine.getTransportState());

    if (pausePlayback)
    {
        stage->deck.flashStatus ("Paused", theme::colours::mute);
        stage->toolbar.setStatus ("Paused", theme::colours::mute);
    }
    else
    {
        stage->toolbar.setStatus ("Playing", theme::colours::green);
    }
}

void MainComponent::handleTogglePlay()
{
    const auto state = engine.getTransportState();

    if (state == TransportState::recording)
    {
        // Space / PLAY / PAUSE during a recording finalizes the take and
        // pauses playback (sound stops at the current position).
        finishRecordingFromTransport (true);
        return;
    }

    if (state == TransportState::playing)
    {
        engine.pause();
        stage->deck.flashStatus ("Paused", theme::colours::mute);
        return;
    }

    const auto error = engine.play();

    if (error.isNotEmpty())
        stage->deck.flashStatus (error, theme::colours::coral);
}

void MainComponent::handleToggleRecord()
{
    if (mode != Mode::live)
        return;

    const auto state = engine.getTransportState();

    if (state == TransportState::recording)
    {
        // Like the single-track Tape Recorder: REC during a take ends only
        // the recording; the transport keeps playing from the current spot.
        finishRecordingFromTransport (false);
        return;
    }

    if (exporting)
    {
        stage->deck.flashStatus ("Wait for the export to finish", theme::colours::coral);
        return;
    }

    juce::String error;

    const bool usePunchIn = punchInArmed && hasPunchInMarker;
    const bool usePunchOut = punchOutArmed && hasPunchOutMarker;

    if (usePunchOut)
    {
        const double position = engine.getPlayheadSeconds();
        const double captureStart = (usePunchIn && position < punchInSeconds)
                                        ? punchInSeconds
                                        : position;

        if ((usePunchIn && punchOutSeconds <= punchInSeconds + 1.0e-6)
            || punchOutSeconds <= captureStart + 1.0e-6)
        {
            stage->deck.flashStatus ("Punch-out must be after punch-in/playhead",
                                     theme::colours::coral);
            return;
        }
    }

    const bool punchTake = usePunchIn || usePunchOut;

    // Snapshot the pre-take project state and all existing audio layers
    // before the engine starts the non-destructive take (new top layer for
    // tracks with existing content, base layer 0 only for empty tracks).
    PendingRecording pending;
    pending.preEntry.state = captureHistoryState();

    if (punchTake)
    {
        const double position = engine.getPlayheadSeconds();
        const double punchInPoint = usePunchIn ? punchInSeconds : position;
        error = engine.beginPunchRecording (punchInPoint,
                                            usePunchOut ? punchOutSeconds : -1.0);
    }
    else
    {
        error = engine.toggleRecording();
    }

    if (error.isNotEmpty())
    {
        stage->deck.flashStatus (error, theme::colours::coral);
        return;
    }

    pending.active = true;

    // Any take creates or replaces one layer per armed track; existing layers
    // stay untouched. Undo therefore only needs that target layer's pre-state:
    // layer > 0 was absent, while layer 0 was an empty base (present, no audio).
    for (int t = 0; t < numTracks; ++t)
    {
        if (! parameters.tracks[(size_t) t].armed.load (std::memory_order_relaxed))
            continue;

        const int targetLayer = engine.getRecordingLayerIndex (t);
        HistoryLayerAudio snapshot;
        snapshot.track = t;
        snapshot.layer = targetLayer;
        snapshot.present = targetLayer <= 0;
        snapshot.fileName = targetLayer > 0
                                ? "Pista " + juce::String (t + 1)
                                      + " camada " + juce::String (targetLayer) + ".wav"
                                : juce::String();
        pending.preEntry.audio.push_back (std::move (snapshot));
    }

    pendingRecording = std::move (pending);

    recordingTakeHandled = false;
    livePeak = 0.0f;
    liveAccumMs = 0.0;

    if (engine.isPunchPreRollActive())
    {
        // Pre-roll plays the existing tracks toward the punch marker; the live
        // waveform overlay only starts when capture actually begins.
        punchPreRollActiveUi = true;
        stage->waveform.clearLiveCapture();
        waveformLiveCaptureActive = false;
        stage->toolbar.setStatus ("Punch pre-roll...", theme::colours::green);
    }
    else
    {
        punchPreRollActiveUi = false;
        stage->waveform.beginLiveCapture (engine.getRecordingCaptureStartSeconds());
        waveformLiveCaptureActive = true;
    }

    syncArmButtons (engine.getTransportState());
}

void MainComponent::handleStop()
{
    if (mode != Mode::live)
        return;

    const bool wasRecording = engine.isRecording();
    engine.stop();

    if (wasRecording)
        handleRecordingFinished();

    syncArmButtons (engine.getTransportState());
    stage->deck.setCounterSeconds (0.0);
}

void MainComponent::seekToNormalised (double normalised)
{
    if (mode != Mode::live || engine.getTransportState() == TransportState::recording)
        return;

    const double timeline = engine.getTimelineLengthSeconds();

    if (timeline <= 0.0)
        return;

    double seconds = juce::jlimit (0.0, 1.0, normalised) * timeline;

    // While rolling, the playhead stays inside the IN/OUT audible range; when
    // stopped it can go anywhere so IN/OUT can be placed freely.
    if (engine.getTransportState() == TransportState::playing)
    {
        const double start = engine.getEffectiveRangeStart (timeline);
        const double end = engine.getEffectiveRangeEnd (timeline);
        seconds = juce::jlimit (start, end, seconds);
    }

    engine.seekTo (seconds);
}

double MainComponent::effectiveTrimStart (double timeline) const noexcept
{
    timeline = juce::jmax (0.0, timeline);
    return juce::jlimit (0.0, timeline, project.trimStartSeconds);
}

double MainComponent::effectiveTrimEnd (double timeline) const noexcept
{
    timeline = juce::jmax (0.0, timeline);
    const double start = effectiveTrimStart (timeline);

    if (project.trimEndSeconds <= 0.0)
        return timeline;

    return juce::jlimit (start, timeline, project.trimEndSeconds);
}

void MainComponent::applyTrimRangeToEngine()
{
    const double timeline = engine.getTimelineLengthSeconds();
    double start = 0.0;
    double end = 0.0;

    // IN/OUT limits playback/seek/scrub only while the [--] (IN/OUT ONLY)
    // toggle is active. With [--] off the markers remain visible and still
    // drive the mix export trim, but the playhead can be placed before IN (or
    // after OUT) and playback runs across the full timeline.
    if (timeline > 0.0 && waveformTrimOnlyPreference)
    {
        start = effectiveTrimStart (timeline);
        end = effectiveTrimEnd (timeline);

        if (end <= start + 0.001)
            end = 0.0;
    }

    engine.setPlaybackRange (start, end);

    if (timeline > 0.0 && engine.getTransportState() == TransportState::playing)
    {
        const double upper = end > 0.0 ? end : timeline;
        const double position = engine.getPlayheadSeconds();
        const double clamped = juce::jlimit (start, upper, position);

        if (std::abs (clamped - position) > 1.0e-6)
            engine.seekTo (clamped);
    }
}

void MainComponent::syncWaveformMarkers()
{
    const double timeline = engine.getTimelineLengthSeconds();

    stage->waveform.setTimelineSeconds (timeline);
    stage->waveform.setGridBpm (parameters.metronomeBpm.load (std::memory_order_relaxed));

    if (timeline > 0.0)
    {
        const double start = effectiveTrimStart (timeline);
        const double end = effectiveTrimEnd (timeline);
        stage->waveform.setTrim (start / timeline, end / timeline);

        const bool showPunch = punchInArmed && hasPunchInMarker;
        const double punchPos = showPunch
                                    ? juce::jlimit (0.0, timeline, punchInSeconds) / timeline
                                    : 0.0;
        stage->waveform.setPunchMarker (punchPos, showPunch);

        const bool showPunchOut = punchOutArmed && hasPunchOutMarker;
        const double punchOutPos = showPunchOut
                                       ? juce::jlimit (0.0, timeline, punchOutSeconds) / timeline
                                       : 0.0;
        stage->waveform.setPunchOutMarker (punchOutPos, showPunchOut);
    }
    else
    {
        stage->waveform.setTrim (0.0, 1.0);
        stage->waveform.setPunchMarker (0.0, false);
        stage->waveform.setPunchOutMarker (0.0, false);
    }

    stage->waveform.setTrimOnlyEnabled (waveformTrimOnlyPreference);
}

void MainComponent::updateMarkerUi()
{
    if (mode != Mode::live)
    {
        stage->waveform.setMarkerButtonsEnabled (true);
        stage->waveform.setPunchActive (false);
        stage->waveform.setPunchOutActive (false);
        return;
    }

    const auto state = engine.getTransportState();
    const bool busy = exporting || engine.isSavingTracks() || state == TransportState::recording;

    stage->waveform.setMarkerButtonsEnabled (! busy);
    stage->waveform.setPunchActive (punchInArmed && hasPunchInMarker);
    stage->waveform.setPunchOutActive (punchOutArmed && hasPunchOutMarker);
}

void MainComponent::setTrimInAtPlayhead()
{
    if (mode != Mode::live)
        return;

    if (exporting || engine.isSavingTracks() || engine.getTransportState() == TransportState::recording)
    {
        stage->toolbar.setStatus ("Stop before trimming", theme::colours::coral);
        return;
    }

    const double timeline = engine.getTimelineLengthSeconds();
    constexpr double minGap = 0.02;

    if (timeline <= minGap)
    {
        stage->toolbar.setStatus ("No audio to trim", theme::colours::coral);
        return;
    }

    // IN is a toggle: the first press marks IN at the playhead; pressing it
    // again while IN is active clears the IN marker (OUT is kept).
    if (project.trimStartSeconds > 1.0e-6)
    {
        project.trimStartSeconds = 0.0;
        applyTrimRangeToEngine();
        syncWaveformMarkers();
        updateMarkerUi();
        markProjectDirty();
        stage->toolbar.setStatus ("IN cleared", theme::colours::mute);
        return;
    }

    const double position = engine.getPlayheadSeconds();
    const double currentEnd = project.trimEndSeconds > 0.0
                                  ? juce::jlimit (0.0, timeline, project.trimEndSeconds)
                                  : timeline;
    double start = juce::jlimit (0.0, timeline - minGap, position);
    double end = currentEnd;

    if (start > end - minGap)
        end = juce::jmin (timeline, start + minGap);

    project.trimStartSeconds = start < 1.0e-6 ? 0.0 : start;
    project.trimEndSeconds = end >= timeline - 1.0e-6 ? 0.0 : end;

    applyTrimRangeToEngine();
    syncWaveformMarkers();
    updateMarkerUi();
    markProjectDirty();
    stage->toolbar.setStatus ("IN set at " + formatMarkerTime (start), theme::colours::coral);
}

void MainComponent::setTrimOutAtPlayhead()
{
    if (mode != Mode::live)
        return;

    if (exporting || engine.isSavingTracks() || engine.getTransportState() == TransportState::recording)
    {
        stage->toolbar.setStatus ("Stop before trimming", theme::colours::coral);
        return;
    }

    const double timeline = engine.getTimelineLengthSeconds();
    constexpr double minGap = 0.02;

    if (timeline <= minGap)
    {
        stage->toolbar.setStatus ("No audio to trim", theme::colours::coral);
        return;
    }

    // OUT is a toggle: the first press marks OUT at the playhead; pressing it
    // again while OUT is active clears the OUT marker (IN is kept).
    if (project.trimEndSeconds > 1.0e-6)
    {
        project.trimEndSeconds = 0.0;
        applyTrimRangeToEngine();
        syncWaveformMarkers();
        updateMarkerUi();
        markProjectDirty();
        stage->toolbar.setStatus ("OUT cleared", theme::colours::mute);
        return;
    }

    const double position = engine.getPlayheadSeconds();
    double start = juce::jlimit (0.0, timeline - minGap, effectiveTrimStart (timeline));
    const double end = juce::jlimit (start + minGap, timeline, juce::jmax (position, start + minGap));

    project.trimStartSeconds = start;
    project.trimEndSeconds = end >= timeline - 1.0e-6 ? 0.0 : end;

    applyTrimRangeToEngine();
    syncWaveformMarkers();
    updateMarkerUi();
    markProjectDirty();
    stage->toolbar.setStatus ("OUT set at " + formatMarkerTime (end), theme::colours::coral);
}

void MainComponent::clearPunchMarkers()
{
    hasPunchInMarker = false;
    punchInArmed = false;
    punchInSeconds = 0.0;
    hasPunchOutMarker = false;
    punchOutArmed = false;
    punchOutSeconds = 0.0;
    punchPreRollActiveUi = false;

    if (stage != nullptr)
    {
        stage->waveform.setPunchMarker (0.0, false);
        stage->waveform.setPunchActive (false);
        stage->waveform.setPunchOutMarker (0.0, false);
        stage->waveform.setPunchOutActive (false);
    }
}

void MainComponent::togglePunchIn()
{
    if (mode != Mode::live)
        return;

    if (exporting || engine.isSavingTracks() || engine.getTransportState() == TransportState::recording)
    {
        stage->toolbar.setStatus ("Stop before punch-in", theme::colours::coral);
        updateMarkerUi();
        return;
    }

    if (! punchInArmed)
    {
        const double timeline = engine.getTimelineLengthSeconds();

        if (timeline <= 0.001)
        {
            clearPunchMarkers();
            stage->toolbar.setStatus ("No audio for punch-in", theme::colours::coral);
            updateMarkerUi();
            return;
        }

        const double position = juce::jlimit (0.0, timeline, engine.getPlayheadSeconds());

        if (punchOutArmed && hasPunchOutMarker && position >= punchOutSeconds - 1.0e-6)
        {
            stage->toolbar.setStatus ("Punch-in must be before punch-out", theme::colours::coral);
            updateMarkerUi();
            return;
        }

        punchInSeconds = position;
        hasPunchInMarker = true;
        punchInArmed = true;
        stage->toolbar.setStatus ("Punch-in set at " + formatMarkerTime (punchInSeconds),
                                  theme::colours::orange);
    }
    else
    {
        hasPunchInMarker = false;
        punchInArmed = false;
        punchInSeconds = 0.0;
        punchPreRollActiveUi = false;
        stage->waveform.setPunchMarker (0.0, false);
        stage->waveform.setPunchActive (false);
        stage->toolbar.setStatus ("Punch-in off", theme::colours::mute);
    }

    syncWaveformMarkers();
    updateMarkerUi();
}

void MainComponent::togglePunchOut()
{
    if (mode != Mode::live)
        return;

    if (exporting || engine.isSavingTracks() || engine.getTransportState() == TransportState::recording)
    {
        stage->toolbar.setStatus ("Stop before punch-out", theme::colours::coral);
        updateMarkerUi();
        return;
    }

    if (! punchOutArmed)
    {
        const double timeline = engine.getTimelineLengthSeconds();

        if (timeline <= 0.001)
        {
            clearPunchMarkers();
            stage->toolbar.setStatus ("No audio for punch-out", theme::colours::coral);
            updateMarkerUi();
            return;
        }

        const double position = juce::jlimit (0.0, timeline, engine.getPlayheadSeconds());

        if (punchInArmed && hasPunchInMarker && position <= punchInSeconds + 1.0e-6)
        {
            stage->toolbar.setStatus ("Punch-out must be after punch-in", theme::colours::coral);
            updateMarkerUi();
            return;
        }

        punchOutSeconds = position;
        hasPunchOutMarker = true;
        punchOutArmed = true;
        stage->toolbar.setStatus ("Punch-out set at " + formatMarkerTime (punchOutSeconds),
                                  theme::colours::orange);
    }
    else
    {
        hasPunchOutMarker = false;
        punchOutArmed = false;
        punchOutSeconds = 0.0;
        stage->waveform.setPunchOutMarker (0.0, false);
        stage->waveform.setPunchOutActive (false);
        stage->toolbar.setStatus ("Punch-out off", theme::colours::mute);
    }

    syncWaveformMarkers();
    updateMarkerUi();
}

void MainComponent::handleRecordingFinished()
{
    stage->waveform.clearLiveCapture();
    waveformLiveCaptureActive = false;
    punchPreRollActiveUi = false;

    const auto finalizeError = engine.consumeRecordingFinalizeError();

    if (finalizeError.isNotEmpty())
    {
        stage->toolbar.setStatus ("Recording error: " + finalizeError, theme::colours::coral);
        stage->deck.flashStatus ("Recording error", theme::colours::coral);
    }

    for (auto& strip : stage->strips)
        strip->setArmEnabled (true);

    bool capturedTake = false;

    if (! recordingTakeHandled)
    {
        recordingTakeHandled = true;
        const double captureStart = engine.getRecordingCaptureStartSeconds();
        const double captureEnd = engine.getRecordingCaptureEndSeconds();

        if (engine.wasRecordingCaptureStarted() && captureEnd > captureStart + 1.0e-4)
        {
            capturedTake = true;

            for (int t = 0; t < numTracks; ++t)
            {
                if (! engine.wasTrackArmedInLastRecording (t))
                    continue;

                auto& clips = project.tracks[(size_t) t].clips;
                const int layer = engine.getRecordingLayerIndex (t);

                // Totally non-destructive: existing clips/layers stay intact
                // (no WAV overwritten). The new take goes on a new top layer
                // (base layer 0 only on an empty track) and replaces the
                // captured arranger segment; split the existing clips at the
                // replacement boundaries so the clip lane shows left / new /
                // right pieces without stacked rows. The hidden lower pieces
                // remain stored (revealed if the take is trimmed/deleted) and
                // keep the 10 ms crossfade source at both edges.
                clipedit::splitClipsAtTime (clips, captureStart);
                clipedit::splitClipsAtTime (clips, captureEnd);
                clips.emplace_back (captureStart, captureEnd, layer);
                std::sort (clips.begin(), clips.end(), clipLess);

                engine.setTrackClips (t, clips);
            }
        }
    }

    updateProjectDurationsFromEngine();
    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    syncWaveformMarkers();
    updateMarkerUi();
    markProjectDirty();

    // Commit the recording take as an undoable/redoable history entry with
    // audio snapshots (new top layer for punch/overdub or base on empty track).
    if (pendingRecording.active)
    {
        if (capturedTake)
        {
            HistoryEntry post;
            post.state = captureHistoryState();

            const double sr = engine.getSampleRate() > 1000.0 ? engine.getSampleRate() : 48000.0;

            for (int t = 0; t < numTracks; ++t)
            {
                if (! engine.wasTrackArmedInLastRecording (t))
                    continue;

                const int layer = engine.getRecordingLayerIndex (t);
                HistoryLayerAudio snapshot;
                snapshot.track = t;
                snapshot.layer = layer;
                snapshot.present = true;

                if (layer > 0)
                {
                    for (const auto& info : engine.getTrackLayers (t))
                        if (info.index == layer)
                        {
                            snapshot.offsetSamples = (juce::int64) std::llround (info.offsetSeconds * sr);
                            snapshot.fileName = info.file;
                            break;
                        }
                }

                if (auto cloned = engine.cloneTrackAudio (t, layer))
                    snapshot.audio = std::shared_ptr<TrackAudio> (cloned.release());
                else
                    snapshot.present = false;

                post.audio.push_back (std::move (snapshot));
            }

            undoHistory.push_back (std::move (pendingRecording.preEntry));

            if (undoHistory.size() > maxHistoryEntries)
                undoHistory.erase (undoHistory.begin());

            redoHistory.clear();
            lastHistoryTag = "recording";
            lastHistoryTimeMs = juce::Time::getMillisecondCounterHiRes();
            historyCurrentState = std::move (post);
            historyStoreDirty = true;
            updateUndoRedoButtons();
        }

        pendingRecording = PendingRecording{};
    }
}

void MainComponent::handleClipTrimmed (int trackIndex, int clipIndex, double newStart, double newEnd)
{
    if (mode != Mode::live || exporting || engine.isSavingTracks()
        || engine.getTransportState() == TransportState::recording)
        return;

    if (trackIndex < 0 || trackIndex >= numTracks)
        return;

    auto& clips = project.tracks[(size_t) trackIndex].clips;

    if (! clipedit::trimClip (clips, clipIndex, newStart, newEnd))
        return;

    engine.setTrackClips (trackIndex, clips);

    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    recordHistoryStep ("clip", false);
    markProjectDirty();
    saveProjectNow();

    stage->toolbar.setStatus ("Clip trimmed on Track " + juce::String (trackIndex + 1),
                              theme::colours::mute);
}

void MainComponent::handleClipMoved (int trackIndex, int clipIndex, double newStartSeconds)
{
    if (mode != Mode::live || exporting || engine.isSavingTracks()
        || engine.getTransportState() == TransportState::recording)
        return;

    if (trackIndex < 0 || trackIndex >= numTracks)
        return;

    auto& clips = project.tracks[(size_t) trackIndex].clips;

    if (! clipedit::moveClip (clips, clipIndex, newStartSeconds))
        return;

    engine.setTrackClips (trackIndex, clips);

    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    recordHistoryStep ("clip", false);
    markProjectDirty();
    saveProjectNow();

    stage->toolbar.setStatus ("Clip moved on Track " + juce::String (trackIndex + 1)
                                  + " to " + formatMarkerTime (clips[(size_t) clipIndex].startSeconds),
                              theme::colours::mute);
}

void MainComponent::handleClipGainChanging (int trackIndex, int clipIndex, float gainDb)
{
    if (mode != Mode::live || exporting || engine.isSavingTracks()
        || engine.getTransportState() == TransportState::recording)
        return;

    if (trackIndex < 0 || trackIndex >= numTracks)
        return;

    auto& clips = project.tracks[(size_t) trackIndex].clips;

    if (clipIndex < 0 || clipIndex >= (int) clips.size())
        return;

    const float clamped = clampClipGainDb (gainDb);
    auto& clip = clips[(size_t) clipIndex];

    if (std::abs (clip.gainDb - clamped) < 1.0e-4f)
        return;

    // Live preview while dragging: update the timeline audio immediately but
    // leave history/dirty state to the final release commit.
    clip.gainDb = clamped;
    engine.setTrackClips (trackIndex, clips);
    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;

    stage->toolbar.setStatus ("Clip gain: " + clipGainDbText (clamped), theme::colours::mute);
}

void MainComponent::handleClipGainChanged (int trackIndex, int clipIndex, float gainDb)
{
    if (mode != Mode::live || exporting || engine.isSavingTracks()
        || engine.getTransportState() == TransportState::recording)
        return;

    if (trackIndex < 0 || trackIndex >= numTracks)
        return;

    auto& clips = project.tracks[(size_t) trackIndex].clips;

    if (clipIndex < 0 || clipIndex >= (int) clips.size())
        return;

    const float clamped = clampClipGainDb (gainDb);
    auto& clip = clips[(size_t) clipIndex];

    if (std::abs (clip.gainDb - clamped) > 1.0e-4f)
    {
        clip.gainDb = clamped;
        engine.setTrackClips (trackIndex, clips);
        peaksDirty = true;
        rawPeaksDirty = true;
        overviewTimeline = -1.0;
        lastOverviewMs = 0.0;
    }

    recordHistoryStep ("clip-gain", false);
    markProjectDirty();
    saveProjectNow();

    stage->toolbar.setStatus ("Clip gain: " + clipGainDbText (clamped)
                                  + " (Track " + juce::String (trackIndex + 1) + ")",
                              theme::colours::mute);
}

void MainComponent::handleClipSliced (int trackIndex, int clipIndex, double cutSeconds)
{
    if (mode != Mode::live || exporting || engine.isSavingTracks()
        || engine.getTransportState() == TransportState::recording)
        return;

    if (trackIndex < 0 || trackIndex >= numTracks)
        return;

    auto& clips = project.tracks[(size_t) trackIndex].clips;

    if (! clipedit::sliceClip (clips, clipIndex, cutSeconds))
    {
        stage->toolbar.setStatus ("Move the playhead inside the clip to slice", theme::colours::coral);
        return;
    }

    engine.setTrackClips (trackIndex, clips);

    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    recordHistoryStep ("clip", false);
    markProjectDirty();
    saveProjectNow();

    stage->toolbar.setStatus ("Clip sliced on Track " + juce::String (trackIndex + 1)
                                  + " at " + formatMarkerTime (cutSeconds),
                              theme::colours::mute);
}

void MainComponent::handleClipDuplicated (int trackIndex, int clipIndex, double gridSeconds)
{
    if (mode != Mode::live || exporting || engine.isSavingTracks()
        || engine.getTransportState() == TransportState::recording)
        return;

    if (trackIndex < 0 || trackIndex >= numTracks)
        return;

    auto& clips = project.tracks[(size_t) trackIndex].clips;
    const int newIndex = clipedit::duplicateClip (clips, clipIndex, gridSeconds);

    if (newIndex < 0)
    {
        stage->toolbar.setStatus ("No free space to duplicate clip", theme::colours::coral);
        return;
    }

    engine.setTrackClips (trackIndex, clips);

    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    recordHistoryStep ("clip", false);
    markProjectDirty();
    saveProjectNow();

    stage->toolbar.setStatus ("Clip duplicated on Track " + juce::String (trackIndex + 1)
                                  + " at " + formatMarkerTime (clips[(size_t) newIndex].startSeconds),
                              theme::colours::mute);
}

void MainComponent::handleClipDeleted (int trackIndex, int clipIndex)
{
    if (mode != Mode::live || exporting || engine.isSavingTracks()
        || engine.getTransportState() == TransportState::recording)
        return;

    if (trackIndex < 0 || trackIndex >= numTracks)
        return;

    auto& clips = project.tracks[(size_t) trackIndex].clips;

    if (clipIndex < 0 || clipIndex >= (int) clips.size())
        return;

    clips.erase (clips.begin() + clipIndex);
    engine.setTrackClips (trackIndex, clips);

    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    recordHistoryStep ("clip", false);
    markProjectDirty();
    saveProjectNow();

    stage->toolbar.setStatus ("Clip deleted on Track " + juce::String (trackIndex + 1),
                              theme::colours::mute);
}

void MainComponent::syncClipOverlay (TransportState state)
{
    std::vector<WaveformPanel::ClipLane> lanes;
    bool anySolo = false;

    for (int t = 0; t < numTracks; ++t)
    {
        if (! parameters.tracks[(size_t) t].solo.load (std::memory_order_relaxed))
            continue;

        anySolo = true;

        auto& clips = project.tracks[(size_t) t].clips;

        if (clips.empty())
            continue;

        WaveformPanel::ClipLane lane;
        lane.trackIndex = t;
        lane.name = project.tracks[(size_t) t].name;
        lane.colour = skin3d::channelColourForIndex (
            parameters.tracks[(size_t) t].channelColour.load (std::memory_order_relaxed));
        lane.clips = clips;
        lanes.push_back (std::move (lane));
    }

    stage->waveform.setSoloModeActive (anySolo);
    stage->waveform.setClipLanes (std::move (lanes));
    stage->waveform.setClipEditingEnabled (! exporting && ! engine.isSavingTracks()
                                           && state != TransportState::recording);
}

// ---------------------------------------------------------------------------
// Parameters and names
// ---------------------------------------------------------------------------

void MainComponent::markProjectDirty()
{
    lastChangeMs = juce::Time::getMillisecondCounterHiRes();
    projectDirty = true;
}

// ---------------------------------------------------------------------------
// Undo / Redo
// ---------------------------------------------------------------------------

ProjectState MainComponent::captureHistoryState()
{
    ProjectState state = project;
    state.sampleRate = engine.getSampleRate() > 1000.0 ? engine.getSampleRate() : 48000.0;
    state.bitDepth = 24;
    state.channels = 2;

    for (int t = 0; t < numTracks; ++t)
    {
        auto& track = state.tracks[(size_t) t];
        track.audioFile = engine.getTrackBaseFileName (t);
        track.durationSeconds = engine.getTrackDurationSeconds (t);
        track.settings = parameters.tracks[(size_t) t].snapshot();
        track.layers = engine.getTrackLayers (t);
    }

    state.master.eqHigh        = parameters.masterEqHigh.load (std::memory_order_relaxed);
    state.master.eqMid         = parameters.masterEqMid.load (std::memory_order_relaxed);
    state.master.eqLow         = parameters.masterEqLow.load (std::memory_order_relaxed);
    state.master.compThreshold = parameters.masterCompThresh.load (std::memory_order_relaxed);
    state.master.compMakeup    = parameters.masterCompMakeup.load (std::memory_order_relaxed);
    state.master.saturation    = parameters.masterSaturation.load (std::memory_order_relaxed);
    state.master.fader         = parameters.masterFader.load (std::memory_order_relaxed);

    state.reverb.level    = parameters.reverbLevel.load (std::memory_order_relaxed);
    state.reverb.time     = parameters.reverbTime.load (std::memory_order_relaxed);
    state.reverb.preDelay = parameters.reverbPreDelay.load (std::memory_order_relaxed);
    state.reverb.tone     = parameters.reverbTone.load (std::memory_order_relaxed);

    state.metronomeEnabled = parameters.metronomeEnabled.load (std::memory_order_relaxed);
    state.metronomeBpm = juce::jlimit (30.0f, 300.0f, parameters.metronomeBpm.load (std::memory_order_relaxed));
    state.metronomeVolume = juce::jlimit (0.0f, 1.0f, parameters.metronomeVolume.load (std::memory_order_relaxed));

    if (stage != nullptr)
    {
        state.songLyrics = stage->lyricsPanel.getContent();
        state.songNotes.clear();
        state.selectedTracks = stage->getSelectedTracks();
    }

    return state;
}

void MainComponent::updateUndoRedoButtons()
{
    if (mode != Mode::live || stage == nullptr)
        return;

    stage->toolbar.setUndoRedoEnabled (! undoHistory.empty(), ! redoHistory.empty());
}

juce::File MainComponent::historyStoreFolder() const
{
    return projectFolder.getChildFile ("History");
}

juce::File MainComponent::historyAudioFolder() const
{
    return historyStoreFolder().getChildFile ("audio");
}

juce::File MainComponent::historyStoreFile() const
{
    return historyStoreFolder().getChildFile ("undo-history.json");
}

juce::File MainComponent::historyAudioFile (const juce::String& storedFile) const
{
    if (! isSafeHistoryAudioFileName (storedFile))
        return {};

    return historyAudioFolder().getChildFile (storedFile);
}

bool MainComponent::materializeHistoryAudio (HistoryEntry& entry, juce::String& error) const
{
    for (auto& snapshot : entry.audio)
    {
        if (! snapshot.present || snapshot.audio != nullptr)
            continue;

        if (snapshot.storedAudioFile.isEmpty() && snapshot.projectAudioFile.isEmpty())
        {
            // Present but empty snapshot (base layer of an empty track before
            // its first take): restore an empty buffer so undoing removes the
            // base WAV as expected.
            snapshot.audio = std::make_shared<TrackAudio>();
            continue;
        }

        const double targetRate = engine.getSampleRate() > 1000.0
                                      ? engine.getSampleRate()
                                      : (entry.state.sampleRate > 1000.0 ? entry.state.sampleRate : 48000.0);
        juce::String loadError;

        if (snapshot.storedAudioFile.isNotEmpty())
        {
            auto loaded = readHistoryAudioFile (historyAudioFile (snapshot.storedAudioFile),
                                                targetRate, loadError);

            if (loaded == nullptr)
            {
                error = loadError.isNotEmpty()
                            ? loadError
                            : ("Missing History/audio/" + snapshot.storedAudioFile);
                return false;
            }

            snapshot.audio = std::move (loaded);
            continue;
        }

        if (! isSafeProjectAudioFileName (snapshot.projectAudioFile))
        {
            error = "Invalid project audio reference";
            return false;
        }

        auto loaded = readHistoryAudioFile (projectFolder.getChildFile (snapshot.projectAudioFile),
                                            targetRate, loadError);

        if (loaded == nullptr)
        {
            error = loadError.isNotEmpty()
                        ? loadError
                        : ("Missing project audio: " + snapshot.projectAudioFile);
            return false;
        }

        snapshot.audio = std::move (loaded);
    }

    return true;
}

bool MainComponent::preserveHistoryProjectAudio (HistoryEntry& entry, juce::String& error)
{
    error.clear();

    if (mode != Mode::live || projectFolder.getFullPathName().isEmpty())
        return true;

    const double targetRate = engine.getSampleRate() > 1000.0 ? engine.getSampleRate() : 48000.0;

    for (auto& snapshot : entry.audio)
    {
        if (! snapshot.present)
        {
            snapshot.projectAudioFile.clear();
            snapshot.storedAudioFile.clear();
            snapshot.audio.reset();
            continue;
        }

        if (snapshot.storedAudioFile.isNotEmpty())
        {
            snapshot.projectAudioFile.clear();
            continue;
        }

        if (snapshot.projectAudioFile.isEmpty() && snapshot.audio == nullptr)
            continue;

        std::shared_ptr<TrackAudio> audio = snapshot.audio;

        if (audio == nullptr)
        {
            if (! isSafeProjectAudioFileName (snapshot.projectAudioFile))
            {
                error = "Invalid project audio reference";
                return false;
            }

            juce::String loadError;
            audio = readHistoryAudioFile (projectFolder.getChildFile (snapshot.projectAudioFile),
                                          targetRate, loadError);

            if (audio == nullptr)
            {
                error = loadError.isNotEmpty()
                            ? loadError
                            : ("Missing project audio: " + snapshot.projectAudioFile);
                return false;
            }
        }

        const auto storedName = historyAudioHash (*audio) + ".wav";
        const auto destination = historyAudioFolder().getChildFile (storedName);

        if (! destination.existsAsFile() || destination.getSize() <= 0)
        {
            if (! writeHistoryAudioFile (*audio, destination, error))
                return false;
        }

        snapshot.storedAudioFile = storedName;
        snapshot.projectAudioFile.clear();
        snapshot.audio.reset();
    }

    historyStoreDirty = true;
    return true;
}

void MainComponent::clearPersistedHistory()
{
    if (projectFolder.getFullPathName().isEmpty())
        return;

    const auto folder = historyStoreFolder();

    if (folder.exists())
        folder.deleteRecursively();

    historyStoreDirty = false;
}

bool MainComponent::writePersistedHistory (juce::String& error)
{
    error.clear();

    if (mode != Mode::live || projectFolder.getFullPathName().isEmpty())
    {
        error = "No project folder";
        return false;
    }

    const auto historyFolder = historyStoreFolder();
    const auto audioFolder = historyAudioFolder();

    if (! historyFolder.createDirectory())
    {
        error = "Could not create History folder";
        return false;
    }

    std::unordered_map<const TrackAudio*, juce::String> hashCache;

    auto prepareAudio = [this, &error, &audioFolder, &hashCache] (HistoryEntry& entry) -> bool
    {
        for (auto& snapshot : entry.audio)
        {
            if (snapshot.track < 0 || snapshot.track >= numTracks || snapshot.layer < 0)
                continue;

            if (! snapshot.present)
            {
                snapshot.storedAudioFile.clear();
                snapshot.projectAudioFile.clear();
                snapshot.audio.reset();
                continue;
            }

            if (snapshot.audio == nullptr)
            {
                if (snapshot.storedAudioFile.isNotEmpty())
                {
                    const auto existing = historyAudioFile (snapshot.storedAudioFile);

                    if (! existing.existsAsFile() || existing.getSize() <= 0)
                    {
                        error = "Missing History/audio/" + snapshot.storedAudioFile;
                        return false;
                    }

                    snapshot.projectAudioFile.clear();
                    continue;
                }

                if (snapshot.projectAudioFile.isNotEmpty())
                {
                    if (! isSafeProjectAudioFileName (snapshot.projectAudioFile))
                    {
                        error = "Invalid project audio reference";
                        return false;
                    }

                    const auto source = projectFolder.getChildFile (snapshot.projectAudioFile);

                    if (! source.existsAsFile() || source.getSize() <= 0)
                    {
                        error = "Missing project audio: " + snapshot.projectAudioFile;
                        return false;
                    }

                    continue;
                }

                // Present with no audio file = empty base snapshot.
                continue;
            }

            if (snapshot.audio->getLengthSamples() <= 0)
            {
                snapshot.storedAudioFile.clear();
                snapshot.projectAudioFile.clear();
                continue;
            }

            if (snapshot.storedAudioFile.isNotEmpty())
            {
                const auto existing = historyAudioFile (snapshot.storedAudioFile);

                if (existing.existsAsFile() && existing.getSize() > 0)
                {
                    snapshot.projectAudioFile.clear();
                    continue;
                }
            }

            // Recorded layers are memory-mapped directly from their project
            // WAV. Persist a lightweight reference instead of duplicating a
            // potentially huge take into History/audio on every autosave; an
            // explicit undo copies it only when the redo state needs it.
            if (snapshot.audio->isFileBacked())
            {
                const auto source = snapshot.audio->getSourceFile();
                const auto sourceName = source.getFileName();

                if (isSafeProjectAudioFileName (sourceName)
                    && source.getParentDirectory().getFullPathName().equalsIgnoreCase (
                           projectFolder.getFullPathName()))
                {
                    snapshot.projectAudioFile = sourceName;
                    snapshot.storedAudioFile.clear();
                    continue;
                }
            }

            if (snapshot.projectAudioFile.isNotEmpty())
            {
                if (! isSafeProjectAudioFileName (snapshot.projectAudioFile))
                {
                    error = "Invalid project audio reference";
                    return false;
                }

                const auto source = projectFolder.getChildFile (snapshot.projectAudioFile);

                if (! source.existsAsFile() || source.getSize() <= 0)
                {
                    error = "Missing project audio: " + snapshot.projectAudioFile;
                    return false;
                }

                snapshot.storedAudioFile.clear();
                continue;
            }

            const auto cacheKey = snapshot.audio.get();
            juce::String storedName;

            if (const auto it = hashCache.find (cacheKey); it != hashCache.end())
            {
                storedName = it->second;
            }
            else
            {
                storedName = historyAudioHash (*snapshot.audio) + ".wav";
                hashCache[cacheKey] = storedName;
            }

            const auto destination = audioFolder.getChildFile (storedName);

            if (! destination.existsAsFile() || destination.getSize() <= 0)
            {
                if (! writeHistoryAudioFile (*snapshot.audio, destination, error))
                    return false;
            }

            snapshot.storedAudioFile = storedName;
        }

        return true;
    };

    for (auto& entry : undoHistory)
        if (! prepareAudio (entry))
            return false;

    for (auto& entry : redoHistory)
        if (! prepareAudio (entry))
            return false;

    if (! prepareAudio (historyCurrentState))
        return false;

    auto entryToVar = [] (const HistoryEntry& entry)
    {
        juce::var entryVar (new juce::DynamicObject());
        auto* o = entryVar.getDynamicObject();
        o->setProperty ("state", juce::JSON::parse (entry.state.toJson()));

        juce::Array<juce::var> audioArray;

        for (const auto& snapshot : entry.audio)
        {
            if (snapshot.track < 0 || snapshot.track >= numTracks || snapshot.layer < 0)
                continue;

            juce::var audioVar (new juce::DynamicObject());
            auto* ao = audioVar.getDynamicObject();
            ao->setProperty ("track", snapshot.track);
            ao->setProperty ("layer", snapshot.layer);
            ao->setProperty ("present", snapshot.present);
            ao->setProperty ("offsetSamples", snapshot.offsetSamples);
            ao->setProperty ("fileName", snapshot.fileName);

            if (snapshot.present && snapshot.storedAudioFile.isNotEmpty())
                ao->setProperty ("audioFile", snapshot.storedAudioFile);

            if (snapshot.present && snapshot.projectAudioFile.isNotEmpty())
                ao->setProperty ("projectFile", snapshot.projectAudioFile);

            audioArray.add (std::move (audioVar));
        }

        o->setProperty ("audio", audioArray);
        return entryVar;
    };

    juce::var rootVar (new juce::DynamicObject());
    auto* root = rootVar.getDynamicObject();
    root->setProperty ("format", "TR256UndoHistory");
    root->setProperty ("schemaVersion", historyStoreSchemaVersion);
    root->setProperty ("current", entryToVar (historyCurrentState));

    juce::Array<juce::var> undoArray;

    for (const auto& entry : undoHistory)
        undoArray.add (entryToVar (entry));

    juce::Array<juce::var> redoArray;

    for (const auto& entry : redoHistory)
        redoArray.add (entryToVar (entry));

    root->setProperty ("undo", undoArray);
    root->setProperty ("redo", redoArray);

    const auto storeFile = historyStoreFile();

    if (! storeFile.replaceWithText (juce::JSON::toString (rootVar, false)))
    {
        error = "Could not write " + storeFile.getFileName();
        return false;
    }

    // Remove audio snapshots no longer referenced by current/undo/redo so the
    // History folder stays proportional to the 50-step history window.
    std::unordered_set<juce::String> keepNames;

    auto collectAudioNames = [&keepNames] (const HistoryEntry& entry)
    {
        for (const auto& snapshot : entry.audio)
            if (snapshot.present && snapshot.storedAudioFile.isNotEmpty())
                keepNames.insert (snapshot.storedAudioFile);
    };

    collectAudioNames (historyCurrentState);

    for (const auto& entry : undoHistory)
        collectAudioNames (entry);

    for (const auto& entry : redoHistory)
        collectAudioNames (entry);

    collectAudioNames (pendingRecording.preEntry);

    if (audioFolder.isDirectory())
    {
        for (const auto& item : juce::RangedDirectoryIterator (audioFolder, false, "*",
                                                               juce::File::findFiles))
        {
            const auto file = item.getFile();

            if (keepNames.find (file.getFileName()) == keepNames.end())
                file.deleteFile();
        }
    }

    historyStoreDirty = false;

    // The snapshots are now persisted in History/audio; release the in-memory
    // buffers/mappings so undo history does not keep large takes resident.
    auto releaseAudio = [] (HistoryEntry& entry)
    {
        for (auto& snapshot : entry.audio)
            snapshot.audio.reset();
    };

    releaseAudio (historyCurrentState);

    for (auto& entry : undoHistory)
        releaseAudio (entry);

    for (auto& entry : redoHistory)
        releaseAudio (entry);

    return true;
}

void MainComponent::flushPersistedHistory()
{
    if (! historyStoreDirty)
        return;

    if (mode != Mode::live || projectFolder.getFullPathName().isEmpty())
        return;

    juce::String error;

    if (! writePersistedHistory (error))
    {
        historyStoreDirty = true;

        if (stage != nullptr)
            stage->toolbar.setStatus ("Undo history not saved: " + error, theme::colours::coral);
    }
}

void MainComponent::loadHistoryFromProjectStore()
{
    undoHistory.clear();
    redoHistory.clear();
    pendingRecording = PendingRecording{};
    lastHistoryTag.clear();
    lastHistoryTimeMs = -1.0e9;
    historyStoreDirty = false;
    historyCurrentState = HistoryEntry{};

    if (mode == Mode::live && stage != nullptr)
        historyCurrentState.state = captureHistoryState();

    const auto storeFile = historyStoreFile();

    if (storeFile.existsAsFile() && storeFile.getSize() > 0)
    {
        bool valid = false;
        std::vector<HistoryEntry> loadedUndo;
        std::vector<HistoryEntry> loadedRedo;
        HistoryEntry loadedCurrent;

        const auto parsed = juce::JSON::parse (storeFile.loadFileAsString());
        const auto* root = parsed.getDynamicObject();

        if (root != nullptr
            && root->getProperty ("format").toString() == "TR256UndoHistory"
            && (int) readJsonNumber (*root, "schemaVersion", 0) == historyStoreSchemaVersion)
        {
            auto parseEntry = [this] (const juce::var& value, HistoryEntry& out) -> bool
            {
                const auto* entryObject = value.getDynamicObject();

                if (entryObject == nullptr)
                    return false;

                const auto stateValue = entryObject->getProperty ("state");

                if (! stateValue.isObject())
                    return false;

                if (! out.state.fromJson (juce::JSON::toString (stateValue, false)))
                    return false;

                out.audio.clear();
                const auto* audioArray = entryObject->getProperty ("audio").getArray();

                if (audioArray == nullptr)
                    return false;

                for (const auto& audioValue : *audioArray)
                {
                    const auto* ao = audioValue.getDynamicObject();

                    if (ao == nullptr)
                        return false;

                    HistoryLayerAudio snapshot;
                    snapshot.track = (int) readJsonNumber (*ao, "track", -1);
                    snapshot.layer = (int) readJsonNumber (*ao, "layer", -1);
                    snapshot.present = readJsonBool (*ao, "present", true);
                    snapshot.offsetSamples = juce::jmax ((juce::int64) 0,
                                                         readJsonInt64 (*ao, "offsetSamples", 0));
                    snapshot.fileName = ao->getProperty ("fileName").toString();
                    snapshot.storedAudioFile = ao->getProperty ("audioFile").toString();
                    snapshot.projectAudioFile = ao->getProperty ("projectFile").toString();

                    if (snapshot.track < 0 || snapshot.track >= numTracks || snapshot.layer < 0)
                        return false;

                    if (! snapshot.present)
                    {
                        snapshot.storedAudioFile.clear();
                        snapshot.projectAudioFile.clear();
                    }
                    else if (snapshot.storedAudioFile.isNotEmpty())
                    {
                        if (! isSafeHistoryAudioFileName (snapshot.storedAudioFile))
                            return false;

                        const auto audioFile = historyAudioFile (snapshot.storedAudioFile);

                        if (! audioFile.existsAsFile() || audioFile.getSize() <= 0)
                            return false;

                        snapshot.projectAudioFile.clear();
                    }
                    else if (snapshot.projectAudioFile.isNotEmpty())
                    {
                        if (! isSafeProjectAudioFileName (snapshot.projectAudioFile))
                            return false;
                    }

                    out.audio.push_back (std::move (snapshot));
                }

                return true;
            };

            const auto* undoArray = root->getProperty ("undo").getArray();
            const auto* redoArray = root->getProperty ("redo").getArray();

            if (undoArray != nullptr && redoArray != nullptr
                && parseEntry (root->getProperty ("current"), loadedCurrent))
            {
                valid = true;

                for (const auto& item : *undoArray)
                {
                    HistoryEntry entry;

                    if (! parseEntry (item, entry))
                    {
                        valid = false;
                        break;
                    }

                    loadedUndo.push_back (std::move (entry));
                }

                if (valid)
                {
                    for (const auto& item : *redoArray)
                    {
                        HistoryEntry entry;

                        if (! parseEntry (item, entry))
                        {
                            valid = false;
                            break;
                        }

                        loadedRedo.push_back (std::move (entry));
                    }
                }
            }
        }

        if (valid)
        {
            if (loadedUndo.size() > maxHistoryEntries)
                loadedUndo.erase (loadedUndo.begin(),
                                  loadedUndo.begin()
                                      + (std::ptrdiff_t) (loadedUndo.size() - maxHistoryEntries));

            if (loadedRedo.size() > maxHistoryEntries)
                loadedRedo.erase (loadedRedo.begin(),
                                  loadedRedo.begin()
                                      + (std::ptrdiff_t) (loadedRedo.size() - maxHistoryEntries));

            undoHistory = std::move (loadedUndo);
            redoHistory = std::move (loadedRedo);

            // Keep the freshly loaded project/engine state as the current
            // snapshot, plus the persisted audio transitions (e.g. an empty base
            // or a "remove layer N" marker) needed by the next undo/redo.
            historyCurrentState.audio = std::move (loadedCurrent.audio);
        }
    }

    updateUndoRedoButtons();
}

void MainComponent::resetHistory()
{
    undoHistory.clear();
    redoHistory.clear();
    pendingRecording = PendingRecording{};
    lastHistoryTag.clear();
    lastHistoryTimeMs = -1.0e9;
    historyCurrentState = HistoryEntry{};

    if (mode == Mode::live && stage != nullptr)
        historyCurrentState.state = captureHistoryState();

    clearPersistedHistory();
    historyStoreDirty = false;
    updateUndoRedoButtons();
}

void MainComponent::recordHistoryStep (const juce::String& tag, bool coalesce)
{
    if (mode != Mode::live || stage == nullptr || restoringHistory
        || engine.getTransportState() == TransportState::recording)
        return;

    const double now = juce::Time::getMillisecondCounterHiRes();
    const bool mergeWithLast = coalesce && tag == lastHistoryTag
                               && now - lastHistoryTimeMs <= 500.0;

    if (! mergeWithLast)
    {
        undoHistory.push_back (historyCurrentState);

        if (undoHistory.size() > maxHistoryEntries)
            undoHistory.erase (undoHistory.begin());

        redoHistory.clear();
    }

    lastHistoryTag = tag;
    lastHistoryTimeMs = now;
    historyCurrentState = HistoryEntry{};
    historyCurrentState.state = captureHistoryState();
    historyStoreDirty = true;
    updateUndoRedoButtons();
}

void MainComponent::applyHistoryState (const HistoryEntry& entry)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    const ProjectState& state = entry.state;
    restoringHistory = true;

    // Activation and marker states are not part of undo/redo: keep whatever
    // is currently active when restoring an edit snapshot (SOLO/MUTE/arm/EQ IN,
    // IN/OUT trim and metronome on/off; GRID, waveform fit and PUNCH are UI
    // states never stored in ProjectState/history).
    const double liveTrimStart = project.trimStartSeconds;
    const double liveTrimEnd = project.trimEndSeconds;
    const bool liveMetronomeEnabled = parameters.metronomeEnabled.load (std::memory_order_relaxed);
    const bool liveGridEnabled = stage != nullptr
                                     ? stage->waveform.isGridEnabled()
                                     : project.gridEnabled;

    struct LiveTrackToggles
    {
        bool armed { false };
        bool mute { false };
        bool solo { false };
        bool eqEnabled { true };
    };

    std::array<LiveTrackToggles, numTracks> liveToggles;

    for (int t = 0; t < numTracks; ++t)
    {
        const auto live = parameters.tracks[(size_t) t].snapshot();
        liveToggles[(size_t) t] = { live.armed, live.mute, live.solo, live.eqEnabled };
    }

    project = state;

    // Channel moves (and their undo/redo) change only the slot order while
    // audio files keep their identity names: reorder the engine slots so the
    // raw audio/layers/clips match the restored project order before applying
    // any audio snapshots.
    {
        std::array<juce::String, numTracks> desiredBaseFiles;

        for (int t = 0; t < numTracks; ++t)
        {
            const auto& name = project.tracks[(size_t) t].audioFile;
            desiredBaseFiles[(size_t) t] = name.isNotEmpty()
                                               ? name
                                               : ProjectState::defaultAudioFileName (t);
        }

        engine.reorderTracksByBaseFiles (desiredBaseFiles);
    }

    if (const auto folderName = projectFolder.getFileName(); folderName.isNotEmpty())
        project.projectName = folderName;

    project.trimStartSeconds = liveTrimStart;
    project.trimEndSeconds = liveTrimEnd;
    project.metronomeEnabled = liveMetronomeEnabled;
    project.gridEnabled = liveGridEnabled;

    if (stage != nullptr)
        project.selectedTracks = stage->getSelectedTracks();

    MixSnapshot mix;

    for (int t = 0; t < numTracks; ++t)
    {
        auto& trackSettings = project.tracks[(size_t) t].settings;
        trackSettings.armed = liveToggles[(size_t) t].armed;
        trackSettings.mute = liveToggles[(size_t) t].mute;
        trackSettings.solo = liveToggles[(size_t) t].solo;
        trackSettings.eqEnabled = liveToggles[(size_t) t].eqEnabled;
        mix.tracks[t] = trackSettings;
    }

    mix.master = project.master;
    mix.reverb = project.reverb;
    mix.clampToRanges();
    parameters.apply (mix);

    parameters.metronomeEnabled.store (liveMetronomeEnabled, std::memory_order_relaxed);
    parameters.metronomeBpm.store (juce::jlimit (30.0f, 300.0f, project.metronomeBpm),
                                   std::memory_order_relaxed);
    parameters.metronomeVolume.store (juce::jlimit (0.0f, 1.0f, project.metronomeVolume),
                                      std::memory_order_relaxed);

    // Apply recording audio snapshots (base audio or additional layers) and
    // queue only the matching disk updates actually needed (unchanged layers
    // are neither replaced nor rewritten).
    // Removed/emptied files are copied to Backups before leaving the project.
    std::vector<AudioEngine::EditedLayerSave> audioSaves;

    for (const auto& snapshot : entry.audio)
    {
        if (snapshot.track < 0 || snapshot.track >= numTracks)
            continue;

        AudioEngine::EditedLayerSave save;
        save.track = snapshot.track;
        save.layer = snapshot.layer;
        save.fileName = snapshot.fileName;

        auto snapshotAudio = snapshot.audio;

        if (snapshot.present && snapshotAudio == nullptr && snapshot.storedAudioFile.isNotEmpty())
        {
            // Safety fallback: undo/redo already materialized history audio
            // before calling applyHistoryState.
            const double targetRate = engine.getSampleRate() > 1000.0
                                          ? engine.getSampleRate()
                                          : (state.sampleRate > 1000.0 ? state.sampleRate : 48000.0);
            juce::String loadError;
            snapshotAudio = readHistoryAudioFile (historyAudioFile (snapshot.storedAudioFile),
                                                  targetRate, loadError);

            if (snapshotAudio == nullptr)
                continue;
        }

        const bool hasAudio = snapshot.present && snapshotAudio != nullptr;

        if (snapshot.layer <= 0)
        {
            if (hasAudio)
            {
                // Only restore/save the base WAV if it actually differs.
                if (! engine.trackLayerMatches (snapshot.track, 0, *snapshotAudio, 0, {}))
                {
                    engine.replaceTrackAudio (snapshot.track, 0, snapshotAudio->clone());
                    save.remove = false;
                    audioSaves.push_back (std::move (save));
                }
            }
            else if (engine.getTrackLayerDurationSeconds (snapshot.track, 0) > 0.0)
            {
                engine.replaceTrackAudio (snapshot.track, 0, nullptr);
                save.remove = true;
                audioSaves.push_back (std::move (save));
            }
        }
        else if (hasAudio)
        {
            if (! engine.trackLayerMatches (snapshot.track, snapshot.layer,
                                            *snapshotAudio, snapshot.offsetSamples,
                                            snapshot.fileName))
            {
                engine.replaceTrackAudio (snapshot.track, snapshot.layer,
                                          snapshotAudio->clone(),
                                          snapshot.offsetSamples, snapshot.fileName);
                save.remove = false;
                audioSaves.push_back (std::move (save));
            }
        }
        else
        {
            bool exists = false;

            for (const auto& info : engine.getTrackLayers (snapshot.track))
                if (info.index == snapshot.layer)
                {
                    exists = true;
                    break;
                }

            if (exists)
            {
                engine.replaceTrackAudio (snapshot.track, snapshot.layer, nullptr);
                save.remove = true;
                audioSaves.push_back (std::move (save));
            }
        }
    }

    for (int t = 0; t < numTracks; ++t)
        engine.setTrackClips (t, project.tracks[(size_t) t].clips);

    updateProjectDurationsFromEngine();
    stage->lyricsPanel.setContent (project.songLyrics);

    applyTrimRangeToEngine();
    syncUiFromParameters();
    syncWaveformMarkers();
    updateMarkerUi();
    syncClipOverlay (engine.getTransportState());
    storeActiveMixSnapshot();

    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    mixPeaks.clear();

    restoringHistory = false;
    projectDirty = true;
    saveProjectNow();

    if (! audioSaves.empty())
        engine.saveEditedLayers (audioSaves);
}

bool MainComponent::undo()
{
    if (mode != Mode::live || stage == nullptr || restoringHistory)
        return false;

    if (exporting || engine.getTransportState() == TransportState::recording)
    {
        stage->toolbar.setStatus ("Stop before undo", theme::colours::coral);
        return false;
    }

    if (engine.isSavingTracks())
    {
        if (! engine.waitForSaveToFinish())
        {
            stage->toolbar.setStatus ("Wait for saving to finish", theme::colours::coral);
            return false;
        }
    }

    handleSaveFinishedIfAny();

    if (engine.isSavingTracks())
    {
        stage->toolbar.setStatus ("Wait for saving to finish", theme::colours::coral);
        return false;
    }

    if (undoHistory.empty())
        return false;

    HistoryEntry restored = undoHistory.back();
    juce::String audioError;

    if (! materializeHistoryAudio (restored, audioError))
    {
        stage->toolbar.setStatus ("Could not load undo audio: " + audioError, theme::colours::coral);
        return false;
    }

    juce::String preserveError;

    if (! preserveHistoryProjectAudio (historyCurrentState, preserveError))
    {
        stage->toolbar.setStatus ("Could not preserve redo audio: " + preserveError,
                                  theme::colours::coral);
        return false;
    }

    redoHistory.push_back (std::move (historyCurrentState));
    historyCurrentState = std::move (restored);
    undoHistory.pop_back();
    lastHistoryTag.clear();
    lastHistoryTimeMs = -1.0e9;
    historyStoreDirty = true;

    applyHistoryState (historyCurrentState);
    stage->toolbar.setStatus ("Edit undone", theme::colours::mute);
    updateUndoRedoButtons();
    return true;
}

bool MainComponent::redo()
{
    if (mode != Mode::live || stage == nullptr || restoringHistory)
        return false;

    if (exporting || engine.getTransportState() == TransportState::recording)
    {
        stage->toolbar.setStatus ("Stop before redo", theme::colours::coral);
        return false;
    }

    if (engine.isSavingTracks())
    {
        if (! engine.waitForSaveToFinish())
        {
            stage->toolbar.setStatus ("Wait for saving to finish", theme::colours::coral);
            return false;
        }
    }

    handleSaveFinishedIfAny();

    if (engine.isSavingTracks())
    {
        stage->toolbar.setStatus ("Wait for saving to finish", theme::colours::coral);
        return false;
    }

    if (redoHistory.empty())
        return false;

    HistoryEntry restored = redoHistory.back();
    juce::String audioError;

    if (! preserveHistoryProjectAudio (restored, audioError)
        || ! materializeHistoryAudio (restored, audioError))
    {
        stage->toolbar.setStatus ("Could not load redo audio: " + audioError, theme::colours::coral);
        return false;
    }

    undoHistory.push_back (std::move (historyCurrentState));
    historyCurrentState = std::move (restored);
    redoHistory.pop_back();
    lastHistoryTag.clear();
    lastHistoryTimeMs = -1.0e9;
    historyStoreDirty = true;

    applyHistoryState (historyCurrentState);
    stage->toolbar.setStatus ("Edit redone", theme::colours::mute);
    updateUndoRedoButtons();
    return true;
}

MixSnapshot MainComponent::captureMixSnapshot() const
{
    MixSnapshot snapshot = parameters.snapshot();
    snapshot.bypass = false;
    return snapshot;
}

void MainComponent::storeActiveMixSnapshot()
{
    if (activeMixSlot >= 0 && activeMixSlot < (int) mixSnapshots.size())
        mixSnapshots[(size_t) activeMixSlot] = captureMixSnapshot();
}

void MainComponent::resetMixSnapshots()
{
    MixSnapshot current = captureMixSnapshot();
    mixSnapshots[0] = current;
    mixSnapshots[1] = current;
    activeMixSlot = 0;
    parameters.mixBypass.store (false, std::memory_order_relaxed);

    if (stage != nullptr)
    {
        stage->toolbar.setMixSlot (activeMixSlot);
        stage->toolbar.setMixBypass (false);
    }
}

void MainComponent::applyMixSnapshot (const MixSnapshot& snapshot)
{
    MixSnapshot next = snapshot;
    const MixSnapshot current = parameters.snapshot();

    for (int t = 0; t < numTracks; ++t)
    {
        // Routing, arming and channel identity are not part of a mix snapshot.
        next.tracks[(size_t) t].armed = current.tracks[(size_t) t].armed;
        next.tracks[(size_t) t].inputSource = current.tracks[(size_t) t].inputSource;
        next.tracks[(size_t) t].channelColour = current.tracks[(size_t) t].channelColour;
    }

    next.bypass = false;
    parameters.apply (next);
    syncUiFromParameters();
    syncClipOverlay (engine.getTransportState());
    peaksDirty = true;
    markProjectDirty();
}

void MainComponent::selectMixSlot (int slot)
{
    slot = juce::jlimit (0, 1, slot);

    if (slot == activeMixSlot)
    {
        if (stage != nullptr)
            stage->toolbar.setMixSlot (activeMixSlot);

        return;
    }

    storeActiveMixSnapshot();
    activeMixSlot = slot;
    applyMixSnapshot (mixSnapshots[(size_t) activeMixSlot]);

    if (stage != nullptr)
    {
        stage->toolbar.setMixSlot (activeMixSlot);
        stage->toolbar.setStatus (activeMixSlot == 0 ? "Mix A selected" : "Mix B selected",
                                  theme::colours::mute);
    }
}

void MainComponent::toggleMixBypass()
{
    const bool enabled = ! parameters.mixBypass.load (std::memory_order_relaxed);
    parameters.mixBypass.store (enabled, std::memory_order_relaxed);

    if (stage != nullptr)
    {
        stage->toolbar.setMixBypass (enabled);
        stage->toolbar.setStatus (enabled
                                      ? "Mix bypass ON (raw mix: mix processing bypassed)"
                                      : "Mix bypass OFF",
                                  theme::colours::mute);
    }
}

void MainComponent::parametersChanged()
{
    storeActiveMixSnapshot();
    recordHistoryStep ("parameters", true);
    markProjectDirty();
    peaksDirty = true;
}

void MainComponent::parametersToggled()
{
    // Solo / Mute / arm / EQ IN are activation states: persist them in the
    // project but keep them out of the undo/redo history.
    storeActiveMixSnapshot();
    markProjectDirty();
    peaksDirty = true;
}

void MainComponent::reverbChanged()
{
    storeActiveMixSnapshot();
    recordHistoryStep ("reverb", true);
    markProjectDirty();
}

void MainComponent::gridChanged (bool enabled)
{
    if (mode != Mode::live)
        return;

    project.gridEnabled = enabled;
    markProjectDirty();
}

void MainComponent::trackNameChanged (int index, const juce::String& name)
{
    if (index >= 0 && index < numTracks)
    {
        project.tracks[(size_t) index].name = name;
        recordHistoryStep ("track-name-" + juce::String (index), false);
        markProjectDirty();
    }
}

void MainComponent::monitorToggled()
{
    const bool enabled = ! engine.outputMonitoringEnabled.load (std::memory_order_relaxed);
    engine.outputMonitoringEnabled.store (enabled, std::memory_order_relaxed);
    stage->toolbar.setMonitorOn (enabled);
    stage->toolbar.setStatus (enabled ? "Input monitoring on"
                                      : "Input monitoring off (recording and playback continue)",
                              theme::colours::mute);
}

void MainComponent::metronomeToggled()
{
    const bool enabled = ! parameters.metronomeEnabled.load (std::memory_order_relaxed);
    parameters.metronomeEnabled.store (enabled, std::memory_order_relaxed);
    stage->toolbar.setMetronomeOn (enabled);
    stage->toolbar.setStatus (enabled ? "Metronome on (plays in PLAY/REC)"
                                      : "Metronome off",
                              theme::colours::mute);
    markProjectDirty();
}

void MainComponent::metronomeBpmChanged (float bpm)
{
    parameters.metronomeBpm.store (juce::jlimit (30.0f, 300.0f, bpm), std::memory_order_relaxed);

    if (stage != nullptr)
        stage->ampPanel.repaint();

    recordHistoryStep ("metronome-bpm", true);
    markProjectDirty();
}

void MainComponent::metronomeVolumeChanged (float volume)
{
    volume = juce::jlimit (0.0f, 1.0f, volume);
    parameters.metronomeVolume.store (volume, std::memory_order_relaxed);
    stage->toolbar.setStatus ("Metronome volume: "
                                  + juce::String ((int) std::lround (volume * 100.0f)) + "%",
                              theme::colours::mute);
    recordHistoryStep ("metronome-volume", true);
    markProjectDirty();
}

void MainComponent::syncUiFromParameters()
{
    for (int t = 0; t < numTracks; ++t)
    {
        stage->strips[(size_t) t]->setName (project.tracks[(size_t) t].name);
        stage->strips[(size_t) t]->syncFromParameters();
    }

    stage->master.syncFromParameters();
    stage->reverbPanel.syncFromParameters();
    stage->toolbar.setMonitorOn (engine.outputMonitoringEnabled.load (std::memory_order_relaxed));
    stage->toolbar.setMetronomeOn (parameters.metronomeEnabled.load (std::memory_order_relaxed));
    stage->toolbar.setBpm (parameters.metronomeBpm.load (std::memory_order_relaxed));
    stage->toolbar.setMetronomeVolume (parameters.metronomeVolume.load (std::memory_order_relaxed));
    stage->ampPanel.syncFromParameters();
}

void MainComponent::updateProjectDurationsFromEngine()
{
    for (int t = 0; t < numTracks; ++t)
        project.tracks[(size_t) t].durationSeconds = engine.getTrackDurationSeconds (t);
}

// ---------------------------------------------------------------------------
// Project persistence
// ---------------------------------------------------------------------------

juce::File MainComponent::rememberedProjectFile() const
{
    return ProjectState::appDataFolder().getChildFile ("last-project.txt");
}

juce::File MainComponent::rememberedLibraryFile() const
{
    return ProjectState::appDataFolder().getChildFile ("projects-folder.txt");
}

juce::File MainComponent::readRememberedLibraryFolder() const
{
    const auto file = rememberedLibraryFile();

    if (file.existsAsFile())
    {
        const auto path = file.loadFileAsString().trim();

        if (path.isNotEmpty())
        {
            juce::File folder (path);

            if (folder.isDirectory())
                return folder;
        }
    }

    return {};
}

void MainComponent::rememberLibraryFolder (const juce::File& folder)
{
    if (! rememberProjectFolder || folder == juce::File())
        return;

    const auto file = rememberedLibraryFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (folder.getFullPathName());
}

juce::File MainComponent::waveformTrimOnlyPreferenceFile() const
{
    return ProjectState::appDataFolder().getChildFile ("waveform-view.txt");
}

bool MainComponent::readWaveformTrimOnlyPreference() const
{
    const auto file = waveformTrimOnlyPreferenceFile();

    if (! file.existsAsFile())
        return false;

    const auto text = file.loadFileAsString().trim().toLowerCase();
    return text == "on" || text == "1" || text == "true" || text == "yes";
}

void MainComponent::persistWaveformTrimOnlyPreference (bool on)
{
    waveformTrimOnlyPreference = on;

    if (mode != Mode::live)
        return;

    const auto file = waveformTrimOnlyPreferenceFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (on ? "on" : "off");
}

juce::File MainComponent::waveformVerticalZoomPreferenceFile() const
{
    return ProjectState::appDataFolder().getChildFile ("waveform-zoom.txt");
}

float MainComponent::readWaveformVerticalZoomPreference() const
{
    const auto file = waveformVerticalZoomPreferenceFile();

    if (! file.existsAsFile())
        return 0.5f;

    const auto text = file.loadFileAsString().trim();

    if (text.isEmpty())
        return 0.5f;

    const auto first = text[0];

    if (! ((first >= '0' && first <= '9') || first == '.' || first == '-' || first == '+'))
        return 0.5f;

    const double value = text.getDoubleValue();

    if (! std::isfinite (value))
        return 0.5f;

    return (float) juce::jlimit (0.0, 1.0, value);
}

void MainComponent::persistWaveformVerticalZoomPreference (float value)
{
    waveformVerticalZoomPreference = juce::jlimit (0.0f, 1.0f, value);

    if (mode != Mode::live)
        return;

    const auto file = waveformVerticalZoomPreferenceFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (juce::String ((double) waveformVerticalZoomPreference, 6));
}

juce::File MainComponent::monitorOutPreferenceFile() const
{
    return ProjectState::appDataFolder().getChildFile ("monitor-out.txt");
}

float MainComponent::readMonitorOutPreference() const
{
    const auto file = monitorOutPreferenceFile();

    if (! file.existsAsFile())
        return monitorOutUnityValue;

    const auto text = file.loadFileAsString().trim();

    if (text.isEmpty())
        return monitorOutUnityValue;

    const auto first = text[0];

    if (! ((first >= '0' && first <= '9') || first == '.' || first == '-' || first == '+'))
        return monitorOutUnityValue;

    const double value = text.getDoubleValue();

    if (! std::isfinite (value))
        return monitorOutUnityValue;

    return (float) juce::jlimit (0.0, (double) monitorOutUnityValue, value);
}

void MainComponent::persistMonitorOutPreference (float value)
{
    const auto file = monitorOutPreferenceFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (juce::String ((double) juce::jlimit (0.0f, monitorOutUnityValue, value), 6));
}

void MainComponent::monitorOutChanged()
{
    if (mode != Mode::live)
        return;

    persistMonitorOutPreference (parameters.masterMonitorOut.load (std::memory_order_relaxed));
}

void MainComponent::adjustMonitorOut (float deltaKnob)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    const float currentKnob = monitorOutKnobForParam (
        parameters.masterMonitorOut.load (std::memory_order_relaxed));
    const float nextKnob = juce::jlimit (0.0f, 1.0f, currentKnob + deltaKnob);
    parameters.masterMonitorOut.store (monitorOutParamForKnob (nextKnob),
                                       std::memory_order_relaxed);
    stage->master.syncFromParameters();
    monitorOutChanged();
    stage->toolbar.setStatus ("Monitor out: "
                                  + juce::String (juce::roundToInt (nextKnob * 100.0f))
                                  + "%",
                              theme::colours::mute);
}

juce::File MainComponent::readRememberedProjectFolder() const
{
    const auto file = rememberedProjectFile();

    if (file.existsAsFile())
    {
        const auto path = file.loadFileAsString().trim();

        if (path.isNotEmpty())
        {
            juce::File folder (path);

            if (folder.isDirectory())
                return folder;
        }
    }

    return ProjectState::defaultProjectFolder();
}

void MainComponent::rememberProject (const juce::File& folder)
{
    const auto file = rememberedProjectFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (folder.getFullPathName());
}

void MainComponent::loadProject (const juce::File& requested, bool isInitial)
{
    if (mode != Mode::live)
        return;

    juce::File folder = requested.getFullPathName().isNotEmpty() ? requested
                                                                  : ProjectState::defaultProjectFolder();

    if (! folder.isDirectory())
        folder.createDirectory();

    // Stop the transport (finalizing any running take) and wait for pending saves.
    if (engine.getTransportState() != TransportState::stopped)
        engine.stop();

    engine.waitForSaveToFinish();
    {
        juce::String ignored;
        std::vector<int> saved;
        engine.consumeSaveFinished (ignored, saved);
    }

    // Persist the project being left (including its undo/redo store) before
    // switching to another folder so its history stays consistent with the .rec.
    if (mode == Mode::live && stage != nullptr && projectFolder.isDirectory()
        && projectFolder.getFullPathName() != folder.getFullPathName())
    {
        if (projectDirty)
            saveProjectNow();
        else
            flushPersistedHistory();
    }

    projectFolder = folder;
    projectFile = ProjectState::projectFileForFolder (folder);
    engine.setProjectFolder (folder);

    ProjectState loaded = ProjectState::defaultForFolder (folder);
    juce::String error;
    const bool existed = projectFile.existsAsFile();

    if (existed)
    {
        if (! loaded.loadFromFile (projectFile))
        {
            // A corrupted/truncated .rec is restored from the rolling copy
            // kept in Backups before falling back to a brand new project.
            const auto previous = ProjectState::previousProjectBackupFor (projectFile);
            ProjectState recovered = ProjectState::defaultForFolder (folder);

            if (previous.existsAsFile() && recovered.loadFromFile (previous))
            {
                loaded = recovered;
                projectFile.deleteFile();
                previous.copyFileTo (projectFile);
                error = "Main project invalid - restored from previous backup";
            }
            else
            {
                loaded = ProjectState::defaultForFolder (folder);
                error = "Invalid project - new project created";
            }
        }
    }

    project = loaded;

    // Backward compatibility: older projects may have separate "lyrics" and
    // "notes" fields. The UI now offers a single lyrics/notes space, so merge
    // both into the main text field on load.
    if (project.songNotes.isNotEmpty())
    {
        if (project.songLyrics.isEmpty())
            project.songLyrics = project.songNotes;
        else
            project.songLyrics += "\n\n" + project.songNotes;

        project.songNotes.clear();
    }

    const auto folderName = folder.getFileName();
    project.projectName = folderName.isNotEmpty() ? folderName : juce::String ("My Project");

    MixSnapshot snap;

    for (int t = 0; t < numTracks; ++t)
    {
        snap.tracks[(size_t) t] = project.tracks[(size_t) t].settings;
        snap.tracks[(size_t) t].armed = false;
    }

    snap.master = project.master;
    snap.reverb = project.reverb;
    snap.clampToRanges();
    parameters.apply (snap);
    parameters.metronomeEnabled.store (project.metronomeEnabled, std::memory_order_relaxed);
    parameters.metronomeBpm.store (juce::jlimit (30.0f, 300.0f, project.metronomeBpm), std::memory_order_relaxed);
    parameters.metronomeVolume.store (juce::jlimit (0.0f, 1.0f, project.metronomeVolume), std::memory_order_relaxed);

    for (int t = 0; t < numTracks; ++t)
    {
        engine.clearTrack (t);
        // Drop clips from the project being left before reading durations for
        // the new project; otherwise an empty new project could inherit the
        // previous timeline length as placeholder clips.
        engine.setTrackClips (t, std::vector<TrackClip>());
    }

    juce::String importError;

    for (int t = 0; t < numTracks; ++t)
    {
        const auto baseName = project.tracks[(size_t) t].audioFile.isNotEmpty()
                                  ? project.tracks[(size_t) t].audioFile
                                  : ProjectState::defaultAudioFileName (t);
        project.tracks[(size_t) t].audioFile = baseName;
        engine.setTrackBaseFileName (t, baseName);

        const auto wav = folder.getChildFile (baseName);

        if (wav.existsAsFile())
        {
            juce::String trackError;

            if (! engine.loadTrack (t, wav, trackError))
                importError = trackError;
        }

        for (const auto& layerInfo : project.tracks[(size_t) t].layers)
        {
            const auto layerName = layerInfo.file.isNotEmpty()
                                       ? layerInfo.file
                                       : ("Pista " + juce::String (t + 1)
                                          + " camada " + juce::String (layerInfo.index) + ".wav");
            const auto layerFile = folder.getChildFile (layerName);
            juce::String layerError;

            if (! engine.loadTrackLayer (t, layerInfo.index, layerFile,
                                         layerInfo.offsetSeconds, layerError)
                && importError.isEmpty())
                importError = layerError;
        }
    }

    updateProjectDurationsFromEngine();

    for (int t = 0; t < numTracks; ++t)
    {
        project.tracks[(size_t) t].settings = parameters.tracks[(size_t) t].snapshot();
        project.tracks[(size_t) t].settings.armed = false;

        auto& clips = project.tracks[(size_t) t].clips;
        const double duration = engine.getTrackDurationSeconds (t);

        if (! project.tracks[(size_t) t].hasClipsData)
        {
            clips.clear();

            if (duration > 1.0e-4)
                clips.emplace_back (0.0, duration);

            project.tracks[(size_t) t].hasClipsData = true;
        }
        else if (clips.empty() && duration <= 1.0e-4)
        {
            clips.clear();
        }

        engine.setTrackClips (t, clips);
    }

    updateProjectDurationsFromEngine();

    if (stage != nullptr)
    {
        stage->setChannelBank (0);
        stage->setTrackSelection (project.selectedTracks);
    }

    syncUiFromParameters();
    resetMixSnapshots();
    stage->exportPanel.setProjectFolder (projectFolder);
    stage->lyricsPanel.setContent (project.songLyrics);
    stage->toolbar.setProjectName (project.projectName);
    stage->waveform.clearLiveCapture();
    waveformLiveCaptureActive = false;
    stage->deck.setCounterSeconds (0.0);
    stage->waveform.setOverview ({}, 0.0, false, 0.0);
    clearPunchMarkers();
    applyTrimRangeToEngine();
    syncWaveformMarkers();
    updateMarkerUi();
    syncArmButtons (TransportState::stopped);
    stage->toolbar.setMonitorOn (engine.outputMonitoringEnabled.load());

    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    mixPeaks.clear();
    previousState = TransportState::stopped;
    recordingTakeHandled = false;
    projectDirty = false;
    liveAccumMs = 0.0;
    livePeak = 0.0f;

    if (rememberProjectFolder)
        rememberProject (folder);

    if (error.isNotEmpty())
        stage->toolbar.setStatus (error, theme::colours::coral);
    else if (importError.isNotEmpty())
        stage->toolbar.setStatus (importError, theme::colours::coral);
    else if (! isInitial)
        stage->toolbar.setStatus ("Project loaded: " + project.projectName, theme::colours::mute);

    refreshProjectsPanel();
    stage->waveform.setTrimOnlyEnabled (false);
    stage->waveform.resetView();
    stage->waveform.setTrimOnlyEnabled (waveformTrimOnlyPreference);
    stage->waveform.setVerticalZoom (waveformVerticalZoomPreference);
    stage->waveform.setGridEnabled (project.gridEnabled);
    loadHistoryFromProjectStore();
}

void MainComponent::saveProjectNow()
{
    if (mode != Mode::live)
        return;

    if (stage != nullptr)
        project.selectedTracks = stage->getSelectedTracks();

    project.sampleRate = engine.getSampleRate() > 1000.0 ? engine.getSampleRate() : 48000.0;
    project.bitDepth = 24;
    project.channels = 2;

    for (int t = 0; t < numTracks; ++t)
    {
        auto& track = project.tracks[(size_t) t];
        track.audioFile = engine.getTrackBaseFileName (t);
        track.durationSeconds = engine.getTrackDurationSeconds (t);
        track.settings = parameters.tracks[(size_t) t].snapshot();
        track.settings.armed = false;
        track.layers = engine.getTrackLayers (t);
    }

    project.master.eqHigh        = parameters.masterEqHigh.load (std::memory_order_relaxed);
    project.master.eqMid         = parameters.masterEqMid.load (std::memory_order_relaxed);
    project.master.eqLow         = parameters.masterEqLow.load (std::memory_order_relaxed);
    project.master.compThreshold = parameters.masterCompThresh.load (std::memory_order_relaxed);
    project.master.compMakeup    = parameters.masterCompMakeup.load (std::memory_order_relaxed);
    project.master.saturation    = parameters.masterSaturation.load (std::memory_order_relaxed);
    project.master.fader         = parameters.masterFader.load (std::memory_order_relaxed);

    project.reverb.level    = parameters.reverbLevel.load (std::memory_order_relaxed);
    project.reverb.time     = parameters.reverbTime.load (std::memory_order_relaxed);
    project.reverb.preDelay = parameters.reverbPreDelay.load (std::memory_order_relaxed);
    project.reverb.tone     = parameters.reverbTone.load (std::memory_order_relaxed);

    project.metronomeEnabled = parameters.metronomeEnabled.load (std::memory_order_relaxed);
    project.metronomeBpm = juce::jlimit (30.0f, 300.0f, parameters.metronomeBpm.load (std::memory_order_relaxed));
    project.metronomeVolume = juce::jlimit (0.0f, 1.0f, parameters.metronomeVolume.load (std::memory_order_relaxed));

    project.songLyrics = stage->lyricsPanel.getContent();
    project.songNotes.clear();

    const auto folderName = projectFolder.getFileName();

    if (folderName.isNotEmpty())
        project.projectName = folderName;
    else if (project.projectName.isEmpty())
        project.projectName = "My Project";

    projectFile = ProjectState::projectFileForFolder (projectFolder);
    project.saveToFile (projectFile);
    projectDirty = false;
    flushPersistedHistory();
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

bool MainComponent::isTR256ProjectFolder (const juce::File& folder)
{
    if (! folder.isDirectory())
        return false;

    for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*", juce::File::findFiles))
    {
        const auto file = entry.getFile();
        const auto extension = file.getFileExtension().toLowerCase();
        const auto name = file.getFileName().toLowerCase();

        if (extension == ".rec")
            return true;

        if (extension == ".wav" && name.startsWith ("pista "))
            return true;
    }

    return false;
}

std::vector<juce::File> MainComponent::scanLibraryProjects() const
{
    std::vector<juce::File> result;

    if (! libraryRootFolder.isDirectory())
        return result;

    for (const auto& entry : juce::RangedDirectoryIterator (libraryRootFolder, false, "*",
                                                             juce::File::findDirectories))
    {
        const auto folder = entry.getFile();

        if (folder == libraryRootFolder)
            continue;

        if (isTR256ProjectFolder (folder))
            result.push_back (folder);
    }

    std::sort (result.begin(), result.end(),
               [] (const juce::File& a, const juce::File& b)
               {
                   return a.getFileName().compareIgnoreCase (b.getFileName()) < 0;
               });

    return result;
}

void MainComponent::toggleProjectsPanel()
{
    if (mode != Mode::live || stage == nullptr)
        return;

    setProjectsPanelOpen (! projectsPanelOpen);
}

void MainComponent::setProjectsPanelOpen (bool shouldOpen)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (projectsPanelOpen == shouldOpen)
        return;

    const bool sidePanelWasOpen = isSidePanelOpen();

    if (shouldOpen && lyricsPanelOpen)
    {
        lyricsPanelOpen = false;
        stage->lyricsPanel.setVisible (false);
        stage->toolbar.setLyricsPanelOpen (false);
    }

    if (shouldOpen && ampPanelOpen)
    {
        ampPanelOpen = false;
        stage->ampPanel.setVisible (false);
        stage->toolbar.setAmpPanelOpen (false);
    }

    if (shouldOpen && settingsPanelOpen)
    {
        settingsPanelOpen = false;
        stage->settingsPanel.setVisible (false);
        stage->toolbar.setSettingsPanelOpen (false);
    }

    if (shouldOpen && exportPanelOpen)
    {
        exportPanelOpen = false;
        stage->exportPanel.setVisible (false);
        stage->toolbar.setExportPanelOpen (false);
    }

    projectsPanelOpen = shouldOpen;
    stage->projectsPanel.setVisible (shouldOpen);
    stage->toolbar.setProjectPanelOpen (shouldOpen);

    if (shouldOpen)
    {
        refreshProjectsPanel();
        stage->projectsPanel.toFront (false);
    }
    else
    {
        grabKeyboardFocus();
    }

    resized();

    if (isSidePanelOpen() != sidePanelWasOpen && onContentAspectChanged != nullptr)
        onContentAspectChanged();
}

void MainComponent::toggleLyricsPanel()
{
    if (mode != Mode::live || stage == nullptr)
        return;

    setLyricsPanelOpen (! lyricsPanelOpen);
}

void MainComponent::setLyricsPanelOpen (bool shouldOpen)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (lyricsPanelOpen == shouldOpen)
        return;

    const bool sidePanelWasOpen = isSidePanelOpen();

    if (shouldOpen && projectsPanelOpen)
    {
        projectsPanelOpen = false;
        stage->projectsPanel.setVisible (false);
        stage->toolbar.setProjectPanelOpen (false);
    }

    if (shouldOpen && ampPanelOpen)
    {
        ampPanelOpen = false;
        stage->ampPanel.setVisible (false);
        stage->toolbar.setAmpPanelOpen (false);
    }

    if (shouldOpen && settingsPanelOpen)
    {
        settingsPanelOpen = false;
        stage->settingsPanel.setVisible (false);
        stage->toolbar.setSettingsPanelOpen (false);
    }

    if (shouldOpen && exportPanelOpen)
    {
        exportPanelOpen = false;
        stage->exportPanel.setVisible (false);
        stage->toolbar.setExportPanelOpen (false);
    }

    lyricsPanelOpen = shouldOpen;

    if (shouldOpen)
    {
        stage->lyricsPanel.setContent (project.songLyrics);
        stage->lyricsPanel.setVisible (true);
        stage->lyricsPanel.toFront (false);
    }
    else
    {
        stage->lyricsPanel.setVisible (false);
    }

    stage->toolbar.setLyricsPanelOpen (shouldOpen);

    // The side panel sits beside the console, so the preferred aspect ratio
    // changes and the window widens/shrinks around the main panel. Switching
    // directly between PROJECT and LYRICS keeps the same open width.
    resized();

    if (isSidePanelOpen() != sidePanelWasOpen && onContentAspectChanged != nullptr)
        onContentAspectChanged();

    if (! shouldOpen)
        grabKeyboardFocus();
}

void MainComponent::toggleAmpPanel()
{
    if (mode != Mode::live || stage == nullptr)
        return;

    setAmpPanelOpen (! ampPanelOpen, ampPanelTrack);
}

void MainComponent::setAmpPanelOpen (bool shouldOpen, int track)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (track >= 0 && track < numTracks)
        ampPanelTrack = track;

    if (ampPanelOpen == shouldOpen)
    {
        if (shouldOpen)
        {
            stage->ampPanel.setTrack (ampPanelTrack);
            stage->ampPanel.toFront (false);
        }

        stage->toolbar.setAmpPanelOpen (ampPanelOpen);
        return;
    }

    const bool sidePanelWasOpen = isSidePanelOpen();

    if (shouldOpen)
    {
        if (projectsPanelOpen)
        {
            projectsPanelOpen = false;
            stage->projectsPanel.setVisible (false);
            stage->toolbar.setProjectPanelOpen (false);
        }

        if (lyricsPanelOpen)
        {
            lyricsPanelOpen = false;
            stage->lyricsPanel.setVisible (false);
            stage->toolbar.setLyricsPanelOpen (false);
        }

        if (settingsPanelOpen)
        {
            settingsPanelOpen = false;
            stage->settingsPanel.setVisible (false);
            stage->toolbar.setSettingsPanelOpen (false);
        }

        if (exportPanelOpen)
        {
            exportPanelOpen = false;
            stage->exportPanel.setVisible (false);
            stage->toolbar.setExportPanelOpen (false);
        }
    }

    ampPanelOpen = shouldOpen;
    stage->toolbar.setAmpPanelOpen (shouldOpen);

    if (shouldOpen)
    {
        stage->ampPanel.setTrack (ampPanelTrack);
        stage->ampPanel.setVisible (true);
        stage->ampPanel.syncFromParameters();
        stage->ampPanel.toFront (false);
    }
    else
    {
        stage->ampPanel.setVisible (false);
    }

    resized();

    if (isSidePanelOpen() != sidePanelWasOpen && onContentAspectChanged != nullptr)
        onContentAspectChanged();

    if (! shouldOpen)
        grabKeyboardFocus();
}

void MainComponent::selectAmpTrack (int index)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    ampPanelTrack = juce::jlimit (0, numTracks - 1, index);
    stage->ampPanel.setTrack (ampPanelTrack);
}

void MainComponent::moveChannel (int slot, int direction)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    const int other = slot + direction;

    if (slot < 0 || slot >= numTracks || other < 0 || other >= numTracks
        || direction == 0)
        return;

    if (exporting)
    {
        stage->toolbar.setStatus ("Wait for the export to finish", theme::colours::coral);
        return;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->toolbar.setStatus ("Stop recording before moving channels", theme::colours::coral);
        return;
    }

    if (engine.isSavingTracks())
    {
        stage->toolbar.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return;
    }

    const int a = slot;
    const int b = other;

    // Move every per-channel element: project track state (name, clips,
    // layers, colour, audio file identity), live parameters and engine audio.
    std::swap (project.tracks[(size_t) a], project.tracks[(size_t) b]);

    const auto settingsA = parameters.tracks[(size_t) a].snapshot();
    const auto settingsB = parameters.tracks[(size_t) b].snapshot();
    parameters.tracks[(size_t) a].apply (settingsB);
    parameters.tracks[(size_t) b].apply (settingsA);

    engine.swapTrackSlots (a, b);

    project.tracks[(size_t) a].audioFile = engine.getTrackBaseFileName (a);
    project.tracks[(size_t) b].audioFile = engine.getTrackBaseFileName (b);
    stage->swapTrackSelection (a, b);

    recordHistoryStep ("channel-move", false);
    markProjectDirty();

    syncUiFromParameters();
    syncWaveformMarkers();
    updateMarkerUi();
    syncClipOverlay (engine.getTransportState());
    storeActiveMixSnapshot();

    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;
    mixPeaks.clear();

    saveProjectNow();

    stage->toolbar.setStatus ("Channel moved to position " + juce::String (b + 1),
                              theme::colours::mute);
}

void MainComponent::toggleSettingsPanel()
{
    if (mode != Mode::live || stage == nullptr)
        return;

    setSettingsPanelOpen (! settingsPanelOpen);
}

void MainComponent::setSettingsPanelOpen (bool shouldOpen)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (settingsPanelOpen == shouldOpen)
    {
        if (shouldOpen)
        {
            stage->settingsPanel.refreshMidiInputs();
            stage->settingsPanel.toFront (false);
        }

        return;
    }

    const bool sidePanelWasOpen = isSidePanelOpen();

    if (shouldOpen)
    {
        if (projectsPanelOpen)
        {
            projectsPanelOpen = false;
            stage->projectsPanel.setVisible (false);
            stage->toolbar.setProjectPanelOpen (false);
        }

        if (lyricsPanelOpen)
        {
            lyricsPanelOpen = false;
            stage->lyricsPanel.setVisible (false);
            stage->toolbar.setLyricsPanelOpen (false);
        }

        if (ampPanelOpen)
        {
            ampPanelOpen = false;
            stage->ampPanel.setVisible (false);
            stage->toolbar.setAmpPanelOpen (false);
        }

        if (exportPanelOpen)
        {
            exportPanelOpen = false;
            stage->exportPanel.setVisible (false);
            stage->toolbar.setExportPanelOpen (false);
        }
    }

    settingsPanelOpen = shouldOpen;

    if (shouldOpen)
    {
        stage->settingsPanel.refreshMidiInputs();
        stage->settingsPanel.refreshThemeColours();
        stage->settingsPanel.setVisible (true);
        stage->settingsPanel.toFront (false);
    }
    else
    {
        stage->settingsPanel.setVisible (false);
    }

    stage->toolbar.setSettingsPanelOpen (shouldOpen);
    resized();

    if (isSidePanelOpen() != sidePanelWasOpen && onContentAspectChanged != nullptr)
        onContentAspectChanged();

    if (! shouldOpen)
        onSettingsPanelClosed();
}

void MainComponent::handleLyricsChanged()
{
    if (mode != Mode::live || stage == nullptr)
        return;

    project.songLyrics = stage->lyricsPanel.getContent();
    project.songNotes.clear();
    recordHistoryStep ("lyrics", true);
    markProjectDirty();
}

juce::File MainComponent::templatesFolder() const
{
    const auto root = libraryRootFolder.isDirectory() ? libraryRootFolder
                                                      : projectFolder.getParentDirectory();
    return root.getChildFile ("Templates");
}

std::vector<juce::File> MainComponent::scanTemplates() const
{
    std::vector<juce::File> result;
    const auto folder = templatesFolder();

    if (! folder.isDirectory())
        return result;

    for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*.rectpl",
                                                             juce::File::findFiles))
        result.push_back (entry.getFile());

    std::sort (result.begin(), result.end(),
               [] (const juce::File& a, const juce::File& b)
               {
                   return a.getFileName().compareIgnoreCase (b.getFileName()) < 0;
               });
    return result;
}

void MainComponent::refreshProjectsPanel (const juce::File& selectedTemplate)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (! libraryRootFolder.isDirectory())
    {
        const auto parent = projectFolder.getParentDirectory();

        if (parent.isDirectory())
            libraryRootFolder = parent;
    }

    const auto projects = scanLibraryProjects();
    const auto templates = scanTemplates();
    stage->projectsPanel.setLibraryFolder (libraryRootFolder);
    stage->projectsPanel.setProjects (projects, projectFolder);
    stage->projectsPanel.setTemplates (templates, selectedTemplate);

    if (! libraryRootFolder.isDirectory())
        stage->projectsPanel.setStatus ("Choose a library folder to store projects.", theme::colours::coral);
    else if (projects.empty())
        stage->projectsPanel.setStatus ("No projects yet - create one below.", theme::colours::mute);
    else
        stage->projectsPanel.setStatus (juce::String ((int) projects.size())
                                            + (projects.size() == 1 ? " project" : " projects")
                                            + " in this folder",
                                        theme::colours::mute);
}

void MainComponent::chooseLibraryFolder()
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (exporting)
    {
        stage->projectsPanel.setStatus ("Wait for the export to finish", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the export to finish", theme::colours::coral);
        return;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->projectsPanel.setStatus ("Stop recording before changing the folder", theme::colours::coral);
        stage->toolbar.setStatus ("Stop recording before switching projects", theme::colours::coral);
        return;
    }

    if (engine.isSavingTracks())
    {
        stage->projectsPanel.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return;
    }

    const auto initialFolder = libraryRootFolder.isDirectory() ? libraryRootFolder : projectFolder;
    fileChooser = std::make_unique<juce::FileChooser> ("Choose projects library folder",
                                                       initialFolder, juce::String());

    const auto chooserFlags = juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectDirectories;

    juce::Component::SafePointer<MainComponent> safe (this);
    fileChooser->launchAsync (chooserFlags, [safe] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;

        const auto result = chooser.getResult();

        if (result == juce::File())
        {
            safe->refreshProjectsPanel();
            return;
        }

        safe->libraryRootFolder = result.getFullPathName();
        safe->rememberLibraryFolder (result);
        safe->refreshProjectsPanel();
        safe->stage->projectsPanel.setStatus ("Folder changed - select or create a project.",
                                              theme::light::cream);
        safe->stage->toolbar.setStatus ("Projects folder: " + result.getFullPathName(),
                                        theme::colours::mute);
        safe->grabKeyboardFocus();
    });
}

bool MainComponent::createNewProject (const juce::String& requestedName,
                                      const juce::File& templateFile)
{
    if (mode != Mode::live || stage == nullptr)
        return false;

    if (exporting)
    {
        stage->projectsPanel.setStatus ("Wait for the export to finish", theme::colours::coral);
        return false;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->projectsPanel.setStatus ("Stop recording before creating a project", theme::colours::coral);
        return false;
    }

    if (engine.isSavingTracks())
    {
        stage->projectsPanel.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return false;
    }

    if (! libraryRootFolder.isDirectory() && ! libraryRootFolder.createDirectory())
    {
        stage->projectsPanel.setStatus ("Choose a valid library folder first", theme::colours::coral);
        return false;
    }

    const bool useTemplate = templateFile != juce::File();
    ProjectState templateState;

    if (useTemplate)
    {
        ProjectState loadedTemplate = ProjectState::defaultForFolder (libraryRootFolder);

        if (! loadedTemplate.loadFromFile (templateFile))
        {
            const auto message = "Could not load template: " + templateFile.getFileNameWithoutExtension();
            stage->projectsPanel.setStatus (message, theme::colours::coral);
            stage->toolbar.setStatus (message, theme::colours::coral);
            return false;
        }

        templateState = loadedTemplate.asTemplate (templateFile.getFileNameWithoutExtension());
    }

    const auto safeName = sanitizeProjectFolderName (requestedName, "New Project");
    juce::File newFolder = libraryRootFolder.getChildFile (safeName);

    if (newFolder.exists())
    {
        bool foundUnique = false;

        for (int suffix = 2; suffix < 1000; ++suffix)
        {
            const auto candidate = libraryRootFolder.getChildFile (safeName + " " + juce::String (suffix));

            if (! candidate.exists())
            {
                newFolder = candidate;
                foundUnique = true;
                break;
            }
        }

        if (! foundUnique)
        {
            stage->projectsPanel.setStatus ("Could not find a free project name", theme::colours::coral);
            return false;
        }
    }

    if (! newFolder.createDirectory())
    {
        stage->projectsPanel.setStatus ("Could not create the project folder", theme::colours::coral);
        return false;
    }

    if (useTemplate)
    {
        const auto folderName = newFolder.getFileName();
        templateState.projectName = folderName.isNotEmpty() ? folderName : juce::String ("My Project");
        const auto now = juce::Time::getCurrentTime().toISO8601 (true);
        templateState.createdAt = now;
        templateState.modifiedAt = now;
        const auto templateProjectFile = ProjectState::projectFileForFolder (newFolder);

        if (! templateProjectFile.replaceWithText (templateState.toJson()))
        {
            newFolder.deleteRecursively();
            stage->projectsPanel.setStatus ("Could not write the project from the template",
                                            theme::colours::coral);
            return false;
        }
    }

    loadProject (newFolder, false);
    saveProjectNow();
    refreshProjectsPanel();

    const auto message = useTemplate
                             ? "Project created from template: "
                                   + templateFile.getFileNameWithoutExtension()
                             : "Project created: " + newFolder.getFileName();
    stage->projectsPanel.setStatus (message, theme::colours::green);
    stage->toolbar.setStatus (message, theme::colours::mute);
    return true;
}

bool MainComponent::saveCurrentAsTemplate (const juce::String& requestedName)
{
    if (mode != Mode::live || stage == nullptr)
        return false;

    if (exporting)
    {
        stage->projectsPanel.setStatus ("Wait for the export to finish", theme::colours::coral);
        return false;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->projectsPanel.setStatus ("Stop recording before saving a template", theme::colours::coral);
        return false;
    }

    if (engine.isSavingTracks())
    {
        stage->projectsPanel.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return false;
    }

    const auto trimmed = requestedName.trim();

    if (trimmed.isEmpty())
    {
        stage->projectsPanel.setStatus ("Type a template name first", theme::colours::coral);
        return false;
    }

    auto safeName = sanitizeProjectFolderName (trimmed, "Template");

    if (safeName.endsWithIgnoreCase (".rectpl"))
        safeName = safeName.dropLastCharacters (7).trim();

    if (safeName.isEmpty())
        safeName = "Template";

    const auto folder = templatesFolder();

    if (! folder.createDirectory())
    {
        stage->projectsPanel.setStatus ("Could not create the Templates folder", theme::colours::coral);
        return false;
    }

    const auto file = folder.getChildFile (safeName + ".rectpl");
    const bool existed = file.existsAsFile();
    const auto templateState = captureHistoryState().asTemplate (safeName);

    if (! file.replaceWithText (templateState.toJson()))
    {
        stage->projectsPanel.setStatus ("Could not save template: " + safeName, theme::colours::coral);
        return false;
    }

    refreshProjectsPanel (file);
    const auto message = (existed ? "Template updated: " : "Template saved: ") + safeName;
    stage->projectsPanel.setStatus (message, theme::colours::green);
    stage->toolbar.setStatus (message, theme::colours::mute);
    return true;
}

void MainComponent::deleteTemplateRequested (const juce::File& templateFile)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (exporting)
    {
        stage->projectsPanel.setStatus ("Wait for the export to finish", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the export to finish", theme::colours::coral);
        return;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->projectsPanel.setStatus ("Stop recording before deleting a template", theme::colours::coral);
        stage->toolbar.setStatus ("Stop recording before deleting a template", theme::colours::coral);
        return;
    }

    if (engine.isSavingTracks())
    {
        stage->projectsPanel.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return;
    }

    const auto folder = templatesFolder();
    const bool inTemplatesFolder = templateFile.getParentDirectory().getFullPathName()
                                       .equalsIgnoreCase (folder.getFullPathName());

    if (! templateFile.existsAsFile() || ! inTemplatesFolder
        || ! templateFile.hasFileExtension ("rectpl"))
    {
        refreshProjectsPanel();
        stage->projectsPanel.setStatus ("Template not found", theme::colours::coral);
        return;
    }

    const auto name = templateFile.getFileNameWithoutExtension();
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle ("Delete template")
                       .withMessage ("Move template \"" + name
                                     + "\" to the library Backups folder?")
                       .withButton ("Delete", 1)
                       .withButton ("Cancel", 0)
                       .withAssociatedComponent (this);

    juce::Component::SafePointer<MainComponent> safe (this);

    juce::AlertWindow::showAsync (options, [safe, templateFile, name] (int result)
    {
        if (safe == nullptr)
            return;

        if (result == 1)
        {
            const auto backedUp = ProjectState::moveToBackups (templateFile, safe->libraryRootFolder);

            if (backedUp == juce::File())
            {
                safe->stage->projectsPanel.setStatus ("Could not delete template: " + name,
                                                      theme::colours::coral);
            }
            else
            {
                safe->refreshProjectsPanel();
                const auto message = "Template moved to Backups: " + name;
                safe->stage->projectsPanel.setStatus (message, theme::colours::green);
                safe->stage->toolbar.setStatus (message, theme::colours::mute);
            }
        }

        safe->grabKeyboardFocus();
    });
}

void MainComponent::openProjectFromLibrary (const juce::File& folder)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (! folder.isDirectory())
    {
        stage->projectsPanel.setStatus ("Project folder not found", theme::colours::coral);
        return;
    }

    if (folder == projectFolder)
    {
        stage->projectsPanel.setStatus ("This project is already open", theme::colours::mute);
        return;
    }

    if (exporting)
    {
        stage->projectsPanel.setStatus ("Wait for the export to finish", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the export to finish", theme::colours::coral);
        return;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->projectsPanel.setStatus ("Stop recording before switching projects", theme::colours::coral);
        stage->toolbar.setStatus ("Stop recording before switching projects", theme::colours::coral);
        return;
    }

    if (engine.isSavingTracks())
    {
        stage->projectsPanel.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return;
    }

    loadProject (folder, false);
    stage->projectsPanel.setStatus ("Opened: " + folder.getFileName(), theme::colours::green);
}

void MainComponent::renameProjectRequested (const juce::File& requestedFolder)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (exporting)
    {
        stage->projectsPanel.setStatus ("Wait for the export to finish", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the export to finish", theme::colours::coral);
        return;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->projectsPanel.setStatus ("Stop recording before renaming a project", theme::colours::coral);
        stage->toolbar.setStatus ("Stop recording before renaming a project", theme::colours::coral);
        return;
    }

    if (engine.isSavingTracks())
    {
        stage->projectsPanel.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return;
    }

    const auto folder = requestedFolder;
    const bool directChild = libraryRootFolder.isDirectory()
                             && folder.getParentDirectory().getFullPathName()
                                    .equalsIgnoreCase (libraryRootFolder.getFullPathName());

    if (! folder.isDirectory() || ! directChild || ! isTR256ProjectFolder (folder))
    {
        refreshProjectsPanel();
        stage->projectsPanel.setStatus ("Project folder not found", theme::colours::coral);
        return;
    }

    if (folder.getFullPathName().equalsIgnoreCase (libraryRootFolder.getChildFile ("Backups").getFullPathName()))
    {
        stage->projectsPanel.setStatus ("Cannot rename the library Backups folder", theme::colours::coral);
        return;
    }

    auto* window = new juce::AlertWindow ("Rename project",
                                          "Enter a new name for \"" + folder.getFileName() + "\":",
                                          juce::MessageBoxIconType::NoIcon,
                                          this);
    window->addTextEditor ("name", folder.getFileName(), "Project name");

    if (auto* editor = window->getTextEditor ("name"))
    {
        editor->setInputRestrictions (60);
        editor->selectAll();
    }

    window->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<MainComponent> safe (this);
    juce::Component::SafePointer<juce::AlertWindow> safeWindow (window);
    window->enterModalState (true, juce::ModalCallbackFunction::create (
        [safe, safeWindow, folder] (int result)
        {
            if (result != 1 || safe == nullptr || safeWindow == nullptr)
                return;

            const auto newName = safeWindow->getTextEditorContents ("name");
            safe->renameProjectTo (folder, newName);
        }), true);
}

bool MainComponent::renameProjectTo (const juce::File& requestedFolder, const juce::String& requestedName)
{
    if (mode != Mode::live || stage == nullptr)
        return false;

    if (exporting)
    {
        stage->projectsPanel.setStatus ("Wait for the export to finish", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the export to finish", theme::colours::coral);
        return false;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->projectsPanel.setStatus ("Stop recording before renaming a project", theme::colours::coral);
        stage->toolbar.setStatus ("Stop recording before renaming a project", theme::colours::coral);
        return false;
    }

    if (engine.isSavingTracks())
    {
        stage->projectsPanel.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return false;
    }

    const auto folder = requestedFolder;
    const bool directChild = libraryRootFolder.isDirectory()
                             && folder.getParentDirectory().getFullPathName()
                                    .equalsIgnoreCase (libraryRootFolder.getFullPathName());

    if (! folder.isDirectory() || ! directChild || ! isTR256ProjectFolder (folder))
    {
        refreshProjectsPanel();
        stage->projectsPanel.setStatus ("Project folder not found", theme::colours::coral);
        stage->toolbar.setStatus ("Project folder not found", theme::colours::coral);
        return false;
    }

    const auto backupsFolder = libraryRootFolder.getChildFile ("Backups");

    if (folder.getFullPathName().equalsIgnoreCase (backupsFolder.getFullPathName()))
    {
        stage->projectsPanel.setStatus ("Cannot rename the library Backups folder", theme::colours::coral);
        stage->toolbar.setStatus ("Cannot rename the library Backups folder", theme::colours::coral);
        return false;
    }

    const auto oldName = folder.getFileName();
    const auto newName = sanitizeProjectFolderName (requestedName, {});

    if (newName.isEmpty())
    {
        stage->projectsPanel.setStatus ("Invalid project name", theme::colours::coral);
        stage->toolbar.setStatus ("Invalid project name", theme::colours::coral);
        return false;
    }

    if (newName.equalsIgnoreCase (oldName))
    {
        stage->projectsPanel.setStatus ("Project name unchanged", theme::colours::mute);
        return false;
    }

    const auto targetFolder = libraryRootFolder.getChildFile (newName);

    if (targetFolder.getFullPathName().equalsIgnoreCase (backupsFolder.getFullPathName()))
    {
        stage->projectsPanel.setStatus ("Cannot use the reserved name Backups", theme::colours::coral);
        stage->toolbar.setStatus ("Cannot use the reserved name Backups", theme::colours::coral);
        return false;
    }

    if (targetFolder.exists())
    {
        stage->projectsPanel.setStatus ("A project or folder named \"" + newName + "\" already exists",
                                        theme::colours::coral);
        stage->toolbar.setStatus ("A project or folder named \"" + newName + "\" already exists",
                                  theme::colours::coral);
        return false;
    }

    const bool isCurrent = folder.getFullPathName().equalsIgnoreCase (projectFolder.getFullPathName());

    juce::File oldRec = ProjectState::projectFileForFolder (folder);

    if (! oldRec.existsAsFile())
    {
        oldRec = juce::File();

        for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*.rec",
                                                                 juce::File::findFiles))
        {
            oldRec = entry.getFile();
            break;
        }
    }

    const auto oldRecName = oldRec.getFileName();
    const auto renamedRec = folder.getChildFile (newName + ".rec");
    bool recRenamed = false;

    if (oldRec.existsAsFile() && oldRec.getFileName() != renamedRec.getFileName())
    {
        if (renamedRec.existsAsFile())
        {
            stage->projectsPanel.setStatus ("A file named \"" + renamedRec.getFileName()
                                                + "\" already exists in the project folder",
                                            theme::colours::coral);
            stage->toolbar.setStatus ("A file named \"" + renamedRec.getFileName()
                                          + "\" already exists in the project folder",
                                      theme::colours::coral);
            return false;
        }

        if (! oldRec.moveFileTo (renamedRec))
        {
            stage->projectsPanel.setStatus ("Could not rename the project file - project kept",
                                            theme::colours::coral);
            stage->toolbar.setStatus ("Could not rename the project file - project kept",
                                      theme::colours::coral);
            return false;
        }

        recRenamed = true;
    }

    bool moved = folder.moveFileTo (targetFolder);

    if (! moved && folder.copyDirectoryTo (targetFolder))
    {
        if (folder.deleteRecursively())
            moved = true;
        else
            targetFolder.deleteRecursively();
    }

    if (! moved)
    {
        if (targetFolder.exists())
            targetFolder.deleteRecursively();

        if (recRenamed && renamedRec.existsAsFile())
            renamedRec.moveFileTo (folder.getChildFile (oldRecName));

        stage->projectsPanel.setStatus ("Could not rename the project - it was kept", theme::colours::coral);
        stage->toolbar.setStatus ("Could not rename the project - it was kept", theme::colours::coral);
        return false;
    }

    if (isCurrent)
    {
        projectFolder = targetFolder;
        projectFile = ProjectState::projectFileForFolder (targetFolder);
        engine.setProjectFolder (targetFolder);
        project.projectName = newName;

        if (rememberProjectFolder)
            rememberProject (targetFolder);

        saveProjectNow();
        stage->toolbar.setProjectName (project.projectName);
    }

    refreshProjectsPanel();

    const auto message = "Project renamed: " + oldName + " -> " + newName;
    stage->projectsPanel.setStatus (message, theme::colours::green);
    stage->toolbar.setStatus (message, theme::colours::mute);
    grabKeyboardFocus();
    return true;
}

void MainComponent::deleteProjectRequested (const juce::File& requestedFolder)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (exporting)
    {
        stage->projectsPanel.setStatus ("Wait for the export to finish", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the export to finish", theme::colours::coral);
        return;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        stage->projectsPanel.setStatus ("Stop recording before deleting a project", theme::colours::coral);
        stage->toolbar.setStatus ("Stop recording before deleting a project", theme::colours::coral);
        return;
    }

    if (engine.isSavingTracks())
    {
        stage->projectsPanel.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        stage->toolbar.setStatus ("Wait for the tracks to finish saving", theme::colours::coral);
        return;
    }

    const auto folder = requestedFolder;
    const bool directChild = libraryRootFolder.isDirectory()
                             && folder.getParentDirectory().getFullPathName()
                                    .equalsIgnoreCase (libraryRootFolder.getFullPathName());

    if (! folder.isDirectory() || ! directChild || ! isTR256ProjectFolder (folder))
    {
        refreshProjectsPanel();
        stage->projectsPanel.setStatus ("Project folder not found", theme::colours::coral);
        return;
    }

    if (folder.getFullPathName().equalsIgnoreCase (libraryRootFolder.getChildFile ("Backups").getFullPathName()))
    {
        stage->projectsPanel.setStatus ("Cannot delete the library Backups folder", theme::colours::coral);
        return;
    }

    const bool isCurrent = folder.getFullPathName()
                               .equalsIgnoreCase (projectFolder.getFullPathName());
    juce::File nextProject;

    if (isCurrent)
    {
        const auto projects = scanLibraryProjects();

        for (const auto& candidate : projects)
            if (! candidate.getFullPathName().equalsIgnoreCase (folder.getFullPathName()))
            {
                nextProject = candidate;
                break;
            }

        if (nextProject == juce::File())
        {
            stage->projectsPanel.setStatus ("Open or create another project before deleting the current one",
                                            theme::colours::coral);
            stage->toolbar.setStatus ("Open or create another project before deleting the current one",
                                      theme::colours::coral);
            return;
        }
    }

    juce::String message = "Delete project \"" + folder.getFileName()
                           + "\"?\n\nIts project file, recordings, punch layers and mixes will be "
                             "moved to Backups inside the library folder (recoverable manually there).";

    if (isCurrent)
        message << "\n\nThe next project in the library (\"" << nextProject.getFileName()
                << "\") will be opened.";

    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle ("Delete project")
                       .withMessage (message)
                       .withButton ("Delete", 1)
                       .withButton ("Cancel", 0)
                       .withAssociatedComponent (this);

    juce::Component::SafePointer<MainComponent> safe (this);

    juce::AlertWindow::showAsync (options, [safe, folder, isCurrent, nextProject] (int result)
    {
        if (safe == nullptr || result != 1)
            return;

        if (safe->exporting
            || safe->engine.getTransportState() == TransportState::recording
            || safe->engine.isSavingTracks())
        {
            safe->stage->projectsPanel.setStatus ("Stop the transport before deleting a project",
                                                  theme::colours::coral);
            return;
        }

        if (! folder.isDirectory() || ! safe->libraryRootFolder.isDirectory())
        {
            safe->refreshProjectsPanel();
            safe->stage->projectsPanel.setStatus ("Project folder not found", theme::colours::coral);
            return;
        }

        const auto backups = safe->libraryRootFolder.getChildFile ("Backups");

        if (! backups.createDirectory())
        {
            safe->stage->projectsPanel.setStatus ("Could not create the Backups folder - project kept",
                                                  theme::colours::coral);
            safe->stage->toolbar.setStatus ("Could not create the Backups folder - project kept",
                                            theme::colours::coral);
            return;
        }

        const auto timestamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S");
        const auto baseName = folder.getFileName() + " apagado " + timestamp;
        auto target = backups.getChildFile (baseName);

        for (int suffix = 2; suffix < 1000 && target.exists(); ++suffix)
            target = backups.getChildFile (baseName + " " + juce::String (suffix));

        if (target.exists())
        {
            safe->stage->projectsPanel.setStatus ("Could not find a free name in Backups - project kept",
                                                  theme::colours::coral);
            return;
        }

        bool moved = folder.moveFileTo (target);

        if (! moved && folder.copyDirectoryTo (target))
        {
            if (folder.deleteRecursively())
                moved = true;
            else
                target.deleteRecursively();
        }

        if (! moved)
        {
            safe->stage->projectsPanel.setStatus ("Could not delete the project - it was kept",
                                                  theme::colours::coral);
            safe->stage->toolbar.setStatus ("Could not delete the project - it was kept",
                                            theme::colours::coral);
            return;
        }

        if (isCurrent
            && safe->projectFolder.getFullPathName().equalsIgnoreCase (folder.getFullPathName()))
        {
            auto next = nextProject;

            if (! next.isDirectory())
            {
                next = juce::File();

                for (const auto& candidate : safe->scanLibraryProjects())
                    if (! candidate.getFullPathName().equalsIgnoreCase (folder.getFullPathName()))
                    {
                        next = candidate;
                        break;
                    }
            }

            if (next.isDirectory())
                safe->loadProject (next, false);
            else
                safe->createNewProject ("New Project");
        }
        else
        {
            safe->refreshProjectsPanel();
        }

        const auto deletedName = folder.getFileName();
        safe->stage->projectsPanel.setStatus ("Project deleted: " + deletedName
                                                  + " (moved to Backups)",
                                              theme::colours::green);
        safe->stage->toolbar.setStatus ("Project deleted: " + deletedName
                                            + " (moved to Backups)",
                                        theme::colours::mute);
        safe->grabKeyboardFocus();
    });
}

void MainComponent::reloadSkinAssets()
{
    if (mode != Mode::live || stage == nullptr)
        return;

    skin3d::reloadExternalAssets();
    lookAndFeel.refreshThemeColours();
    const auto skin = skin3d::activeSkin();
    stage->applySkin (skin);
    syncUiFromParameters();
    syncWaveformMarkers();
    syncClipOverlay (engine.getTransportState());

    juce::String label = skin3d::skinDisplayName (skin);

    if (skin3d::hasExternalSkinFolder (skin))
        label << " (external)";

    stage->toolbar.setStatus ("Skin reloaded: " + label, theme::colours::mute);
}

void MainComponent::toggleExportPanel()
{
    if (mode != Mode::live || stage == nullptr)
        return;

    setExportPanelOpen (! exportPanelOpen);
}

void MainComponent::setExportPanelOpen (bool shouldOpen)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    if (exportPanelOpen == shouldOpen)
    {
        if (shouldOpen)
        {
            stage->exportPanel.setProjectFolder (projectFolder);
            stage->exportPanel.toFront (false);
        }

        return;
    }

    const bool sidePanelWasOpen = isSidePanelOpen();

    if (shouldOpen)
    {
        if (projectsPanelOpen)
        {
            projectsPanelOpen = false;
            stage->projectsPanel.setVisible (false);
            stage->toolbar.setProjectPanelOpen (false);
        }

        if (lyricsPanelOpen)
        {
            lyricsPanelOpen = false;
            stage->lyricsPanel.setVisible (false);
            stage->toolbar.setLyricsPanelOpen (false);
        }

        if (ampPanelOpen)
        {
            ampPanelOpen = false;
            stage->ampPanel.setVisible (false);
            stage->toolbar.setAmpPanelOpen (false);
        }

        if (settingsPanelOpen)
        {
            settingsPanelOpen = false;
            stage->settingsPanel.setVisible (false);
            stage->toolbar.setSettingsPanelOpen (false);
        }
    }

    exportPanelOpen = shouldOpen;

    if (shouldOpen)
    {
        stage->exportPanel.setProjectFolder (projectFolder);
        stage->exportPanel.setVisible (true);
        stage->exportPanel.toFront (false);
    }
    else
    {
        stage->exportPanel.setVisible (false);
    }

    stage->toolbar.setExportPanelOpen (shouldOpen);
    resized();

    if (isSidePanelOpen() != sidePanelWasOpen && onContentAspectChanged != nullptr)
        onContentAspectChanged();

    if (! shouldOpen)
        grabKeyboardFocus();
}

void MainComponent::handleExportFinished (bool stems, bool success, const juce::String& message,
                                          const juce::File& outputFile, const juce::File& folder)
{
    exporting = false;
    exportingStems = false;
    stage->toolbar.setExportState (false, 0.0f);
    stage->toolbar.setCommandEnabled (true, true);
    stage->exportPanel.setBusy (false);

    if (success)
    {
        const auto summary = stems ? juce::String ("Stems exported: ")
                                         + juce::String (numTracks) + " WAVs"
                                   : ("Mix exported: " + outputFile.getFileName());
        stage->exportPanel.setStatus (summary + " -> " + folder.getFullPathName(),
                                      theme::colours::green);
        stage->toolbar.setStatus (summary, theme::colours::green);
        stage->deck.flashStatus ("Exported", theme::colours::green);
    }
    else
    {
        const auto failure = "Export failed: " + message;
        stage->exportPanel.setStatus (failure, theme::colours::coral);
        stage->toolbar.setStatus (failure, theme::colours::coral);
    }
}

void MainComponent::requestExport (bool stems, const juce::File& destinationFolder)
{
    if (mode != Mode::live || stage == nullptr)
        return;

    auto fail = [this] (const juce::String& message)
    {
        stage->exportPanel.setStatus (message, theme::colours::coral);
        stage->toolbar.setStatus (message, theme::colours::coral);
    };

    if (exporting)
    {
        fail ("Wait for the export to finish");
        return;
    }

    if (engine.getTransportState() == TransportState::recording)
    {
        fail ("Stop recording before exporting");
        return;
    }

    if (engine.isSavingTracks())
    {
        fail ("Wait for the tracks to finish saving");
        return;
    }

    const double timeline = engine.getTimelineLengthSeconds();

    if (timeline <= 0.0
        || (! stems && effectiveTrimEnd (timeline) - effectiveTrimStart (timeline) <= 0.001))
    {
        fail ("Nothing to export");
        return;
    }

    auto folder = destinationFolder;

    if (folder == juce::File() || folder.getFullPathName().isEmpty())
        folder = projectFolder.getChildFile (stems ? "stem" : "mix");

    if (folder.createDirectory().failed())
    {
        fail ("Could not create the export folder");
        return;
    }

    juce::Component::SafePointer<MainComponent> safe (this);

    if (stems)
    {
        std::array<juce::File, numTracks> destinations;

        for (int t = 0; t < numTracks; ++t)
        {
            const auto fallback = "Pista " + juce::String (t + 1);
            const auto safeTrack = sanitizeProjectFolderName (project.tracks[(size_t) t].name, fallback);
            destinations[(size_t) t] = folder.getChildFile (fallback + " - " + safeTrack + ".wav");
        }

        if (stemExporter == nullptr)
            stemExporter = std::make_unique<StemExporter>();

        stemExporter->onFinished = [safe, folder] (StemExporter::Result result)
        {
            if (safe == nullptr)
                return;

            const auto firstFile = result.outputFiles.empty() ? juce::File()
                                                              : result.outputFiles.front();
            safe->handleExportFinished (true, result.success, result.message, firstFile, folder);
        };

        if (stemExporter->begin (engine, destinations))
        {
            exporting = true;
            exportingStems = true;
            stage->exportPanel.setBusy (true);
            stage->exportPanel.setProgress (0.0f);
            stage->exportPanel.setStatus ("Exporting stems...", theme::colours::mute);
            stage->toolbar.setExportState (true, 0.0f);
            stage->toolbar.setCommandEnabled (true, false);
            stage->toolbar.setStatus ("Exporting stems...", theme::colours::mute);
        }
        else
        {
            fail ("Could not start the export");
        }

        return;
    }

    const auto baseName = project.projectName + " (mix)";
    juce::File destination;

    for (int index = 1; index < 1000; ++index)
    {
        const auto suffix = index == 1 ? juce::String() : " " + juce::String (index);
        const auto candidate = folder.getChildFile (baseName + suffix + ".wav");

        if (! candidate.existsAsFile())
        {
            destination = candidate;
            break;
        }
    }

    if (destination == juce::File())
        destination = folder.getChildFile (baseName + " final.wav");

    if (exporter == nullptr)
        exporter = std::make_unique<MixdownExporter>();

    exporter->onFinished = [safe, folder] (MixdownExporter::Result result)
    {
        if (safe != nullptr)
            safe->handleExportFinished (false, result.success, result.message,
                                        result.outputFile, folder);
    };

    if (exporter->begin (engine, parameters.snapshot(), destination,
                         project.trimStartSeconds, project.trimEndSeconds,
                         parameters.metronomeBpm.load (std::memory_order_relaxed)))
    {
        exporting = true;
        exportingStems = false;
        stage->exportPanel.setBusy (true);
        stage->exportPanel.setProgress (0.0f);
        stage->exportPanel.setStatus ("Exporting mix...", theme::colours::mute);
        stage->toolbar.setExportState (true, 0.0f);
        stage->toolbar.setCommandEnabled (true, false);
        stage->toolbar.setStatus ("Exporting mix...", theme::colours::mute);
    }
    else
    {
        fail ("Could not start the export");
    }
}

void MainComponent::onSettingsPanelClosed()
{
    const auto summary = engine.getDeviceSummary();
    lastDeviceSummary = summary;

    if (engine.getSampleRate() != lastKnownSampleRate)
    {
        lastKnownSampleRate = engine.getSampleRate();
        peaksDirty = true;
        rawPeaksDirty = true;
        overviewTimeline = -1.0;
    }

    if (engine.isAudioOnline())
        stage->toolbar.setStatus ("Audio: " + summary, theme::colours::mute);
    else
        stage->toolbar.setStatus ("No audio device", theme::colours::coral);

    grabKeyboardFocus();
}

void MainComponent::trackContextMenu (int index)
{
    if (mode != Mode::live || index < 0 || index >= numTracks)
        return;

    juce::PopupMenu menu;
    menu.addItem (1, "Import WAV into this track...");
    menu.addItem (2, "Clear track", engine.getTrackDurationSeconds (index) > 0.0);
    menu.addSeparator();
    menu.addItem (3, "Hack panel");

    juce::Component::SafePointer<MainComponent> safe (this);
    const auto mousePos = juce::Desktop::getMousePosition();

    menu.showMenuAsync (juce::PopupMenu::Options()
                            .withTargetScreenArea (juce::Rectangle<int> (mousePos.x, mousePos.y, 1, 1))
                            .withPreferredPopupDirection (juce::PopupMenu::Options::PopupDirection::downwards)
                            .withStandardItemHeight (21),
                        [safe, index] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            if (result == 1)
                                safe->importWavIntoTrack (index);
                            else if (result == 2)
                                safe->clearTrackRequested (index);
                            else if (result == 3)
                                safe->setAmpPanelOpen (true, index);
                        });
}

void MainComponent::importWavIntoTrack (int track)
{
    if (exporting || engine.getTransportState() == TransportState::recording || engine.isSavingTracks())
    {
        stage->toolbar.setStatus ("Stop the transport before importing", theme::colours::coral);
        return;
    }

    fileChooser = std::make_unique<juce::FileChooser> ("Import WAV into Track " + juce::String (track + 1),
                                                       projectFolder, "*.wav");
    const auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    juce::Component::SafePointer<MainComponent> safe (this);

    fileChooser->launchAsync (chooserFlags, [safe, track] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;

        const auto file = chooser.getResult();

        if (file == juce::File() || ! file.existsAsFile())
            return;

        juce::String error;

        if (! safe->engine.loadTrack (track, file, error))
        {
            safe->stage->toolbar.setStatus (error.isNotEmpty() ? error : "Failed to import the WAV",
                                            theme::colours::coral);
            return;
        }

        // Persist a canonical project WAV (24-bit stereo, current rate) and
        // reload the track from it so the session references the project copy
        // instead of the external source file.
        const auto projectWav = safe->engine.wavFileForTrack (track);

        if (! safe->engine.saveTrackToProjectFile (track, error))
        {
            safe->stage->toolbar.setStatus (error.isNotEmpty()
                                                ? error
                                                : "Could not save the imported WAV into the project",
                                            theme::colours::coral);
            return;
        }

        // Drop any old punch/extra layers before reloading the imported base.
        safe->engine.clearTrack (track);

        if (! safe->engine.loadTrack (track, projectWav, error))
        {
            safe->stage->toolbar.setStatus (error.isNotEmpty()
                                                ? error
                                                : "Could not reload the imported project WAV",
                                            theme::colours::coral);
            return;
        }

        safe->updateProjectDurationsFromEngine();
        const double importedDuration = safe->engine.getTrackDurationSeconds (track);
        safe->project.tracks[(size_t) track].audioFile = safe->engine.getTrackBaseFileName (track);
        safe->project.tracks[(size_t) track].clips.clear();
        safe->project.tracks[(size_t) track].layers.clear();

        if (importedDuration > 1.0e-4)
            safe->project.tracks[(size_t) track].clips.emplace_back (0.0, importedDuration, 0);

        safe->project.tracks[(size_t) track].hasClipsData = true;
        safe->engine.setTrackClips (track, safe->project.tracks[(size_t) track].clips);
        safe->peaksDirty = true;
        safe->rawPeaksDirty = true;
        safe->overviewTimeline = -1.0;
        safe->lastOverviewMs = 0.0;
        safe->markProjectDirty();
        safe->resetHistory();
        safe->saveProjectNow();
        safe->stage->toolbar.setStatus ("WAV imported into Track " + juce::String (track + 1),
                                        theme::colours::mute);
        safe->grabKeyboardFocus();
    });
}

void MainComponent::clearTrackRequested (int track)
{
    if (exporting || engine.getTransportState() == TransportState::recording || engine.isSavingTracks())
    {
        stage->toolbar.setStatus ("Stop the transport before clearing", theme::colours::coral);
        return;
    }

    if (engine.getTrackDurationSeconds (track) <= 0.0)
        return;

    const auto name = project.tracks[(size_t) track].name;
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle ("Clear track")
                       .withMessage ("Clear the audio of Track " + juce::String (track + 1)
                                     + " (" + name + ")? The track's WAV files (base and punch "
                                       "layers) will be moved to the project's Backups folder, "
                                       "where they can be restored manually.")
                       .withButton ("Clear", 1)
                       .withButton ("Cancel", 0)
                       .withAssociatedComponent (this);

    juce::Component::SafePointer<MainComponent> safe (this);

    juce::AlertWindow::showAsync (options, [safe, track] (int result)
    {
        if (safe == nullptr || result != 1)
            return;

        // Move the raw WAVs (base + punch layers) to Backups first; only clear
        // the track in memory if every file was safely stored away.
        std::vector<juce::File> filesToMove;
        const auto wav = safe->engine.wavFileForTrack (track);

        if (wav.existsAsFile())
            filesToMove.push_back (wav);

        for (const auto& layerInfo : safe->engine.getTrackLayers (track))
        {
            const auto layerFile = safe->projectFolder.getChildFile (layerInfo.file);

            if (layerFile.existsAsFile())
                filesToMove.push_back (layerFile);
        }

        juce::String movedName;

        for (const auto& file : filesToMove)
        {
            const auto backup = ProjectState::moveToBackups (file, safe->projectFolder, "limpa");

            if (backup == juce::File())
            {
                safe->stage->toolbar.setStatus ("Could not move the WAV to Backups - track kept",
                                                theme::colours::coral);
                return;
            }

            if (movedName.isEmpty())
                movedName = backup.getFileName();
        }

        safe->engine.clearTrack (track);
        safe->project.tracks[(size_t) track].clips.clear();
        safe->project.tracks[(size_t) track].layers.clear();
        safe->project.tracks[(size_t) track].hasClipsData = true;
        safe->engine.setTrackClips (track, {});
        safe->updateProjectDurationsFromEngine();
        safe->peaksDirty = true;
        safe->rawPeaksDirty = true;
        safe->overviewTimeline = -1.0;
        safe->lastOverviewMs = 0.0;
        safe->markProjectDirty();
        safe->saveProjectNow();
        safe->resetHistory();
        safe->stage->toolbar.setStatus ("Track " + juce::String (track + 1) + " cleared - WAV saved in Backups/"
                                            + movedName,
                                        theme::colours::mute);
        safe->grabKeyboardFocus();
    });
}

void MainComponent::handleSaveFinishedIfAny()
{
    juce::String message;
    std::vector<int> savedTracks;

    if (! engine.consumeSaveFinished (message, savedTracks))
        return;

    updateProjectDurationsFromEngine();
    peaksDirty = true;
    rawPeaksDirty = true;
    overviewTimeline = -1.0;
    lastOverviewMs = 0.0;

    if (message.isNotEmpty())
    {
        stage->toolbar.setStatus (message, theme::colours::coral);
        stage->deck.flashStatus ("Save error", theme::colours::coral);
        return;
    }

    markProjectDirty();
    saveProjectNow();

    if (savedTracks.size() == 1)
        stage->toolbar.setStatus ("Track " + juce::String (savedTracks[0] + 1) + " saved", theme::colours::mute);
    else if (! savedTracks.empty())
        stage->toolbar.setStatus (juce::String ((int) savedTracks.size()) + " tracks saved", theme::colours::mute);
}

void MainComponent::refreshOverview (bool force)
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();

    if (! force && (! peaksDirty || nowMs - lastOverviewMs < 60.0))
        return;

    lastOverviewMs = nowMs;
    const double timeline = engine.getTimelineLengthSeconds();

    if (timeline <= 0.0)
    {
        mixPeaks.clear();

        for (auto& raw : trackRawPeaks)
            raw.clear();

        overviewTimeline = 0.0;
        peaksDirty = false;
        rawPeaksDirty = false;
        stage->waveform.setOverview (mixPeaks, 0.0, false, 0.0);
        return;
    }

    // Re-scan the audio only when the track content or timeline changed (load,
    // recording finished, import, clear, sample-rate change). Knob/fader moves
    // only recombine the cached peaks below: no locks are taken, so playback
    // never drops a block while controls are being tweaked.
    if (rawPeaksDirty)
    {
        for (int t = 0; t < numTracks; ++t)
            engine.computeTrackPeaks (t, overviewBins, timeline, trackRawPeaks[(size_t) t]);

        rawPeaksDirty = false;
    }

    const auto snapshot = parameters.snapshot();
    bool anySolo = false;

    for (int t = 0; t < numTracks; ++t)
        anySolo = anySolo || snapshot.tracks[(size_t) t].solo;

    mixPeaks.assign ((size_t) overviewBins, 0.0f);

    for (int t = 0; t < numTracks; ++t)
    {
        const auto& s = snapshot.tracks[(size_t) t];

        if (s.mute || (anySolo && ! s.solo))
            continue;

        const auto& raw = trackRawPeaks[(size_t) t];

        if ((int) raw.size() != overviewBins)
            continue;

        const float gain = faderGainForValue (s.fader);

        for (int bin = 0; bin < overviewBins; ++bin)
            mixPeaks[(size_t) bin] += raw[(size_t) bin] * gain;
    }

    for (auto& value : mixPeaks)
        value = juce::jlimit (0.0f, 1.0f, value);

    overviewTimeline = timeline;
    peaksDirty = false;
    stage->waveform.setOverview (mixPeaks, engine.getPlayheadSeconds() / timeline, true, timeline);
}

// ---------------------------------------------------------------------------
// Timer (60 Hz)
// ---------------------------------------------------------------------------

void MainComponent::timerCallback()
{
    if (mode != Mode::live)
        return;

    const double nowMs = juce::Time::getMillisecondCounterHiRes();

    // When the display vblank callbacks are running they drive every UI frame
    // at the exact monitor refresh rate; keep the timer as a fallback for
    // minimized/remote/no-display situations where vblanks are not delivered.
    if (lastVBlankTickMs > 0.0 && nowMs - lastVBlankTickMs < 80.0)
        return;

    runUiFrame (nowMs);
}

void MainComponent::onDisplayVBlank (double timestampSec)
{
    if (mode != Mode::live)
        return;

    const double nowMs = timestampSec > 0.0 ? timestampSec * 1000.0
                                            : juce::Time::getMillisecondCounterHiRes();
    lastVBlankTickMs = nowMs;
    runUiFrame (nowMs);
}

void MainComponent::runUiFrame (double nowMs)
{
   #if JUCE_WINDOWS
    // Activating the window via Alt+Tab, the taskbar or a click on the native
    // title bar can leave the Win32 window foreground without any focused
    // JUCE component (GetFocus() == nullptr): restore keyboard focus to the
    // console so the global shortcuts work without an extra click inside it.
    if (auto* top = getTopLevelComponent())
    {
        if (auto* peer = top->getPeer())
        {
            auto* hwnd = reinterpret_cast<HWND> (peer->getNativeHandle());

            if (hwnd != nullptr
                && GetForegroundWindow() == hwnd
                && ! isCurrentlyBlockedByAnotherModalComponent())
            {
                auto* focused = juce::Component::getCurrentlyFocusedComponent();

                if (focused == nullptr || focused->getPeer() != peer)
                    grabKeyboardFocus();
            }
        }
    }
   #endif

    double dt = lastFrameMs > 0.0 ? (nowMs - lastFrameMs) / 1000.0 : 1.0 / 60.0;
    lastFrameMs = nowMs;
    dt = juce::jlimit (0.0, 0.1, dt);

    handleSaveFinishedIfAny();

    if (engine.consumeRecordingInterrupted())
    {
        engine.finalizeInterruptedRecording();
        handleRecordingFinished();
        stage->deck.flashStatus ("Recording interrupted", theme::colours::coral);
        stage->toolbar.setStatus ("Audio device disconnected during recording", theme::colours::coral);
    }

    if (engine.consumeRecordingOverflow())
        stage->toolbar.setStatus ("Recording buffer full - final section lost", theme::colours::coral);

    engine.consumeAutoStopped();

    const auto state = engine.getTransportState();
    const bool punchOutEnded = engine.consumePunchOutReached();

    if (state != previousState)
    {
        if (punchOutEnded)
        {
            engine.finalizePunchOutRecording();
            handleRecordingFinished();
        }
        else if (previousState == TransportState::recording && state != TransportState::recording)
        {
            handleRecordingFinished();
        }

        syncArmButtons (state);

        if (state == TransportState::recording)
        {
            livePeak = 0.0f;
            liveAccumMs = 0.0;

            if (engine.isPunchPreRollActive())
            {
                punchPreRollActiveUi = true;
                stage->waveform.clearLiveCapture();
                waveformLiveCaptureActive = false;
                stage->toolbar.setStatus ("Punch pre-roll...", theme::colours::green);
            }
            else
            {
                punchPreRollActiveUi = false;

                if (! waveformLiveCaptureActive)
                {
                    stage->waveform.beginLiveCapture (engine.getRecordingCaptureStartSeconds());
                    waveformLiveCaptureActive = true;
                }

                stage->toolbar.setStatus ("Recording", theme::colours::coral);
            }
        }
        else if (state == TransportState::playing)
        {
            stage->toolbar.setStatus (punchOutEnded ? "Punch-out - Playing" : "Playing",
                                      punchOutEnded ? theme::colours::orange : theme::colours::green);
        }
        else if (state == TransportState::paused)
        {
            stage->toolbar.setStatus ("Paused", theme::colours::mute);
        }
        else if (previousState != TransportState::stopped)
        {
            stage->toolbar.setStatus ("Stopped", theme::colours::mute);
        }

        previousState = state;
    }
    else if (punchOutEnded)
    {
        engine.finalizePunchOutRecording();
        handleRecordingFinished();
        syncArmButtons (state);
        stage->toolbar.setStatus ("Punch-out - Playing", theme::colours::orange);
    }

    // Punch pre-roll reached the punch point: start the live overlay from the
    // punch-in point while keeping the existing overview/view on screen.
    if (state == TransportState::recording && punchPreRollActiveUi
        && ! engine.isPunchPreRollActive())
    {
        punchPreRollActiveUi = false;
        stage->waveform.beginLiveCapture (engine.getRecordingCaptureStartSeconds());
        waveformLiveCaptureActive = true;
        livePeak = 0.0f;
        liveAccumMs = 0.0;
        stage->toolbar.setStatus ("Recording", theme::colours::coral);
    }
    else if (state != TransportState::recording)
    {
        punchPreRollActiveUi = false;

        if (waveformLiveCaptureActive)
        {
            stage->waveform.clearLiveCapture();
            waveformLiveCaptureActive = false;
        }
    }

    if (state == TransportState::recording)
    {
        if (! engine.isPunchPreRollActive())
        {
            if (! waveformLiveCaptureActive)
            {
                stage->waveform.beginLiveCapture (engine.getRecordingCaptureStartSeconds());
                waveformLiveCaptureActive = true;
                livePeak = 0.0f;
                liveAccumMs = 0.0;
            }

            const double captureEnd = engine.getRecordingCaptureEndSeconds();
            const float peak = juce::jmax (engine.getMasterPeakLeft(), engine.getMasterPeakRight());
            livePeak = juce::jmax (livePeak, peak);
            liveAccumMs += dt * 1000.0;

            if (liveAccumMs >= 20.0)
            {
                stage->waveform.pushLiveCapturePeak (captureEnd,
                                                     juce::jlimit (0.03f, 1.0f, livePeak * 2.2f));
                livePeak = 0.0f;
                liveAccumMs = 0.0;
            }

            stage->waveform.updateLiveCaptureEnd (captureEnd);
        }
    }

    updateScrubDirection();

    if (state != TransportState::recording && lastRawScrubDirection != 0)
    {
        const double timeline = engine.getTimelineLengthSeconds();
        const double position = engine.getPlayheadSeconds();
        const double rangeStart = engine.getEffectiveRangeStart (timeline);
        const double rangeEnd = engine.getEffectiveRangeEnd (timeline);

        if (rangeEnd > rangeStart)
        {
            if (scrubBoundaryReached)
            {
                // Keep the playhead pinned to the reached boundary while held
                // during playback (the transport itself stays muted).
                if (state == TransportState::playing)
                    engine.seekTo (lastRawScrubDirection < 0 ? rangeStart : rangeEnd);
            }
            else if (scrubDirection != 0)
            {
                const double rawTarget = position + (double) scrubDirection * 10.0 * dt;
                const double target = juce::jlimit (rangeStart, rangeEnd, rawTarget);

                if ((scrubDirection < 0 && rawTarget <= rangeStart + 1.0e-9)
                    || (scrubDirection > 0 && rawTarget >= rangeEnd - 1.0e-9))
                    scrubBoundaryReached = true;

                if (std::abs (target - position) > 1.0e-9)
                    engine.seekTo (target);
            }
        }
    }

    const double playhead = engine.getPlayheadSeconds();
    stage->deck.setCounterSeconds (playhead);

    // Metronome beat dots: beat k falls at k * (60 / bpm) seconds on the
    // timeline; beat 1 of each 4/4 bar is the accented one.
    {
        const bool metronomeActive = parameters.metronomeEnabled.load (std::memory_order_relaxed)
                                     && (state == TransportState::playing || state == TransportState::recording);
        int beatIndex = 0;
        float beatBrightness = 0.0f;

        if (metronomeActive)
        {
            const float bpm = juce::jlimit (30.0f, 300.0f, parameters.metronomeBpm.load (std::memory_order_relaxed));
            const double beats = playhead / (60.0 / (double) bpm);

            if (beats >= 0.0)
            {
                const auto whole = (long long) std::floor (beats);
                beatIndex = (int) (whole % 4);

                if (beatIndex < 0)
                    beatIndex += 4;

                const double phase = beats - (double) whole;
                beatBrightness = (float) juce::jlimit (0.0, 1.0, 1.0 - phase / 0.35);
            }
        }

        stage->toolbar.setBeatIndicator (metronomeActive, beatIndex, beatBrightness);
    }

    // Keep the overview (and current zoom/pan/clip lanes) on screen while
    // recording; the live overlay only redraws the captured interval. The
    // overview itself is refreshed only after the take finishes.
    const double waveformTimeline = engine.getTimelineLengthSeconds();

    if (state != TransportState::recording)
    {
        if (std::abs (waveformTimeline - overviewTimeline) > 1.0e-6)
        {
            peaksDirty = true;
            rawPeaksDirty = true;
        }

        if (peaksDirty && nowMs - lastOverviewMs >= 60.0)
            refreshOverview (false);
    }

    if (waveformTimeline > 0.0 && (int) mixPeaks.size() == overviewBins
        && overviewTimeline > 0.0)
        stage->waveform.setOverview (mixPeaks, playhead / waveformTimeline, true,
                                     overviewTimeline);
    else
        stage->waveform.setOverview ({}, waveformTimeline > 0.0 ? playhead / waveformTimeline : 0.0,
                                     false, overviewTimeline > 0.0 ? overviewTimeline : 0.0);

    // ---- Meters -------------------------------------------------------------
    for (int t = 0; t < numTracks; ++t)
        stage->strips[(size_t) t]->setMeters (engine.getTrackPeak (t),
                                              engine.getTrackReductionDb (t),
                                              (float) dt);

    const float masterL = engine.getMasterPeakLeft();
    const float masterR = engine.getMasterPeakRight();
    stage->master.setMeters (masterL, masterR, engine.getMasterReductionDb(),
                             engine.getLimiterReductionDb(), (float) dt);
    stage->deck.setVuPeaks (masterL, masterR);
    const bool scrubHeld = (rewMouseHeld || rewKeyHeld || ffMouseHeld || ffKeyHeld)
                           && state != TransportState::recording;
    stage->deck.advance (dt, state,
                         state == TransportState::recording ? 0.0 : (double) scrubDirection,
                         scrubHeld);
    syncWaveformMarkers();
    updateMarkerUi();
    syncClipOverlay (state);

    // ---- Export progress ------------------------------------------------------
    if (exporting)
    {
        float exportProgress = 0.0f;

        if (exportingStems && stemExporter != nullptr)
            exportProgress = stemExporter->getProgress();
        else if (! exportingStems && exporter != nullptr)
            exportProgress = exporter->getProgress();

        stage->toolbar.setExportState (true, exportProgress);
        stage->exportPanel.setProgress (exportProgress);
    }

    // ---- Device summary (periodic) ----------------------------------------------
    if (nowMs - lastDeviceCheckMs > 500.0)
    {
        lastDeviceCheckMs = nowMs;
        const auto summary = engine.getDeviceSummary();

        if (summary != lastDeviceSummary)
        {
            lastDeviceSummary = summary;

            if (engine.getSampleRate() != lastKnownSampleRate)
            {
                lastKnownSampleRate = engine.getSampleRate();
                peaksDirty = true;
                rawPeaksDirty = true;
                overviewTimeline = -1.0;
            }
        }
    }

    // ---- Autosave (debounced) ------------------------------------------------------
    // Do not write a .rec that references a new layer WAV while the async
    // saver is still replacing that WAV; the dirty flag stays set and the
    // next timer tick persists it once the save finishes.
    if (projectDirty && ! engine.isSavingTracks() && nowMs - lastChangeMs > 800.0)
        saveProjectNow();
}

} // namespace tr256
