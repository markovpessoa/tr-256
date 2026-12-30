#include "AudioEngine.h"

#include <TR256Data.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "ProjectState.h"

namespace tr256
{

namespace
{
    // The transport click sounds are mixed after the limiter; this trim lowers
    // them by 6 dB relative to the original recordings embedded in the binary.
    constexpr float transportClickGain = 0.5f;
    constexpr float rollSoundFadeSeconds = 0.020f;
    // Short equal-gain crossfade at upper-layer clip edges so the transition
    // between the new layer and the lower layer is smooth at punch-in/out and
    // at non-destructive overdub boundaries.
    constexpr double punchLayerCrossfadeSeconds = 0.010;

    float punchLayerCrossfadeGain (juce::int64 sample, juce::int64 clipStart,
                                   juce::int64 clipEnd, juce::int64 fadeSamples) noexcept
    {
        const auto duration = clipEnd - clipStart;

        if (fadeSamples <= 0 || duration <= 0)
            return 1.0f;

        const auto fade = juce::jmin (fadeSamples, duration / 2);

        if (fade <= 0)
            return 1.0f;

        const auto relStart = sample - clipStart;
        const auto relEnd = clipEnd - sample;
        float u = 1.0f;

        if (relStart < fade)
            u = (float) juce::jmax ((juce::int64) 0, relStart) / (float) fade;
        else if (relEnd < fade)
            u = (float) juce::jmax ((juce::int64) 0, relEnd) / (float) fade;
        else
            return 1.0f;

        // Smoothstep has zero slope at both ends of the crossfade.
        u = juce::jlimit (0.0f, 1.0f, u);
        return u * u * (3.0f - 2.0f * u);
    }

    /** Extra chunks needed to hold targetSamples in a track (0 if already big). */
    int extraChunksFor (const TrackAudio& track, juce::int64 targetSamples) noexcept
    {
        const auto maxSamples = (juce::int64) TrackAudio::maxChunks * TrackAudio::chunkSamples;
        const auto clamped = juce::jlimit ((juce::int64) 0, maxSamples,
                                           juce::jmax ((juce::int64) 0, targetSamples));
        const int desired = (int) ((clamped + TrackAudio::chunkSamples - 1) / TrackAudio::chunkSamples);
        const int current = (int) (track.getCapacitySamples() / TrackAudio::chunkSamples);
        return juce::jmax (0, desired - current);
    }

    juce::String defaultLayerFileNameForBase (const juce::String& baseFileName, int layer)
    {
        auto stem = juce::File (baseFileName).getFileNameWithoutExtension();

        if (stem.isEmpty())
            stem = "Pista";

        return stem + " camada " + juce::String (layer) + ".wav";
    }

    bool decodeClickSound (const char* data, int size,
                           juce::AudioBuffer<float>& destination,
                           double& sampleRate)
    {
        if (data == nullptr || size <= 0)
            return false;

        auto stream = std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false);
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (stream.release(), true));

        if (reader == nullptr || reader->lengthInSamples <= 0)
            return false;

        const int numSamples = (int) reader->lengthInSamples;
        destination.setSize (2, numSamples);

        if (! reader->read (&destination, 0, numSamples, 0, true, true))
            return false;

        sampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
        return true;
    }
}

// ---------------------------------------------------------------------------
// Background WAV saver
// ---------------------------------------------------------------------------

class AudioEngine::SaveThread final : public juce::Thread
{
public:
    SaveThread (AudioEngine& engineToUse, std::vector<SaveTarget> targetsToSave)
        : juce::Thread ("TR-256 track saver"),
          engine (engineToUse),
          targets (std::move (targetsToSave))
    {
    }

    void run() override
    {
        bool ok = true;
        juce::String message;

        for (const auto& target : targets)
        {
            if (threadShouldExit())
                break;

            if (target.track < 0 || target.track >= numTracks)
                continue;

            if (target.remove)
            {
                juce::String error;

                if (! engine.removeTrackLayerFile (target.destination, error))
                {
                    ok = false;
                    message = error.isNotEmpty()
                                  ? error
                                  : ("Failed to remove Track " + juce::String (target.track + 1)
                                     + " audio");
                    break;
                }

                continue;
            }

            if (engine.getTrackLayerDurationSeconds (target.track, target.layer) <= 0.0)
            {
                if (target.removeIfEmpty)
                {
                    juce::String error;

                    if (! engine.removeTrackLayerFile (target.destination, error))
                    {
                        ok = false;
                        message = error.isNotEmpty()
                                      ? error
                                      : ("Failed to remove empty Track "
                                         + juce::String (target.track + 1) + " audio");
                        break;
                    }
                }

                continue;
            }

            juce::String error;

            if (! engine.saveTrackLayerToFile (target.track, target.layer, target.destination, error))
            {
                ok = false;
                message = error.isNotEmpty()
                              ? error
                              : ("Failed to save Track " + juce::String (target.track + 1));
                break;
            }
        }

        engine.saveOk.store (ok, std::memory_order_relaxed);
        engine.saveErrorMessage = message;
        engine.saveDone.store (true, std::memory_order_release);
        engine.savingActive.store (false, std::memory_order_release);
    }

private:
    AudioEngine& engine;
    std::vector<SaveTarget> targets;
};

// ---------------------------------------------------------------------------
// Construction / device
// ---------------------------------------------------------------------------

AudioEngine::AudioEngine (Parameters& parametersToUse)
    : parameters (parametersToUse),
      sampledPiano (24, 0.46f, 0.60f, 0.20f, 0.0015f, false),
      sampledBass (12, 0.45f, 1.10f, 0.25f, 0.0020f, true),
      drumKick (10, 1.0f, 0.25f, 0.05f, 0.0004f, false, SampledInstrument::Mode::drums),
      drumSnare (10, 1.0f, 0.25f, 0.05f, 0.0004f, false, SampledInstrument::Mode::drums),
      drumHiHat (12, 1.0f, 0.25f, 0.05f, 0.0004f, false, SampledInstrument::Mode::hiHat),
      drumToms (10, 1.0f, 0.25f, 0.05f, 0.0004f, false, SampledInstrument::Mode::drums),
      drumCymbal (16, 1.0f, 0.25f, 0.05f, 0.0004f, false, SampledInstrument::Mode::drums)
{
    for (int t = 0; t < numTracks; ++t)
    {
        recordingArmed[(size_t) t].store (false, std::memory_order_relaxed);
        recordingTargetLayer[(size_t) t].store (0, std::memory_order_relaxed);
    }

    loadTransportSounds();
    midiCollector.reset (48000.0);
    midiCollector.ensureStorageAllocated (8192);
    midiMessageBuffer.ensureSize (8192);
    midiStatusText = "MIDI: off";
    deviceManager.addChangeListener (this);
    deviceManager.addAudioCallback (this);
}

AudioEngine::~AudioEngine()
{
    deviceManager.removeChangeListener (this);
    deviceManager.removeAudioCallback (this);
    close();
}

void AudioEngine::loadTransportSounds()
{
    decodeClickSound (tr256::assets::clickpress_wav, tr256::assets::clickpress_wavSize,
                      pressSound.samples, pressSound.sampleRate);
    decodeClickSound (tr256::assets::clickrelease_wav, tr256::assets::clickrelease_wavSize,
                      releaseSound.samples, releaseSound.sampleRate);

    // REW/FFW roll sound: prefer a replaceable Som_Rolo.wav in the working
    // directory or beside/above the executable, falling back to the embedded
    // copy (assets/transport-sounds/roll.wav).
    auto tryRollFile = [this] (const juce::File& file) -> bool
    {
        if (! file.existsAsFile())
            return false;

        juce::MemoryBlock block;

        if (! file.loadFileAsData (block) || block.getSize() == 0)
            return false;

        juce::AudioBuffer<float> buffer;
        double rate = 44100.0;

        if (! decodeClickSound ((const char*) block.getData(), (int) block.getSize(), buffer, rate))
            return false;

        rollSound.samples = std::move (buffer);
        rollSound.sampleRate = rate;
        return true;
    };

    bool rollLoaded = tryRollFile (
        juce::File::getCurrentWorkingDirectory().getChildFile ("Som_Rolo.wav"));

    if (! rollLoaded)
    {
        auto dir = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                       .getParentDirectory();

        for (int depth = 0; depth < 5 && ! rollLoaded; ++depth)
        {
            rollLoaded = tryRollFile (dir.getChildFile ("Som_Rolo.wav"));
            const auto parent = dir.getParentDirectory();

            if (parent == dir || parent.getFullPathName().isEmpty())
                break;

            dir = parent;
        }
    }

    if (! rollLoaded)
    {
        juce::AudioBuffer<float> buffer;
        double rate = 44100.0;

        if (decodeClickSound (tr256::assets::roll_wav, tr256::assets::roll_wavSize, buffer, rate))
        {
            rollSound.samples = std::move (buffer);
            rollSound.sampleRate = rate;
        }
    }

    rollSound.position = 0.0;
    rollSound.gain = 0.0f;
    rollSound.wasActive = false;
}

void AudioEngine::playTransportSound (bool press) noexcept
{
    auto& sound = press ? pressSound : releaseSound;

    if (sound.samples.getNumSamples() > 0)
        sound.trigger.fetch_add (1, std::memory_order_release);
}

void AudioEngine::mixTransportSounds (float* left, float* right,
                                      int numSamples, double deviceSampleRate) noexcept
{
    auto renderVoice = [&] (TransportSound& sound)
    {
        const auto pendingTrigger = sound.trigger.load (std::memory_order_acquire);

        if (pendingTrigger != sound.seenTrigger)
        {
            sound.seenTrigger = pendingTrigger;
            sound.position = 0.0;
            sound.playing = sound.samples.getNumSamples() > 0;
        }

        if (! sound.playing)
            return;

        const int length = sound.samples.getNumSamples();

        if (length < 2)
        {
            sound.playing = false;
            return;
        }

        const auto* sourceLeft = sound.samples.getReadPointer (0);
        const auto* sourceRight = sound.samples.getNumChannels() > 1
                                      ? sound.samples.getReadPointer (1)
                                      : sourceLeft;
        const double rate = sound.sampleRate > 0.0 ? sound.sampleRate : 44100.0;
        const double step = rate / juce::jmax (1.0, deviceSampleRate);
        double position = sound.position;

        for (int i = 0; i < numSamples; ++i)
        {
            const int index = (int) position;

            if (index >= length - 1)
            {
                sound.playing = false;
                break;
            }

            const float fraction = (float) (position - (double) index);
            const float l = (sourceLeft[index] + (sourceLeft[index + 1] - sourceLeft[index]) * fraction)
                            * transportClickGain;
            const float r = (sourceRight[index] + (sourceRight[index + 1] - sourceRight[index]) * fraction)
                            * transportClickGain;

            left[i] = juce::jlimit (-1.0f, 1.0f, left[i] + l);
            right[i] = juce::jlimit (-1.0f, 1.0f, right[i] + r);
            position += step;
        }

        sound.position = position;
    };

    renderVoice (pressSound);
    renderVoice (releaseSound);

    // REW/FFW roll sound: loop while held, with 20 ms fade-in/out and direct
    // wrap on the audio thread (never recorded/exported or shown in meters).
    {
        const int length = rollSound.samples.getNumSamples();
        const bool active = rollSoundActive.load (std::memory_order_relaxed);

        if (length < 2)
        {
            rollSound.gain = 0.0f;
            rollSound.position = 0.0;
            rollSound.wasActive = active;
        }
        else
        {
            if (active && ! rollSound.wasActive)
                rollSound.position = 0.0;

            rollSound.wasActive = active;

            const auto* sourceLeft = rollSound.samples.getReadPointer (0);
            const auto* sourceRight = rollSound.samples.getNumChannels() > 1
                                          ? rollSound.samples.getReadPointer (1)
                                          : sourceLeft;
            const double rate = rollSound.sampleRate > 0.0 ? rollSound.sampleRate : 44100.0;
            const double step = rate / juce::jmax (1.0, deviceSampleRate);
            const double loopLength = (double) (length - 1);
            const float fadeStep = 1.0f / juce::jmax (1.0f, rollSoundFadeSeconds * (float) deviceSampleRate);
            float gain = rollSound.gain;
            double position = rollSound.position;

            for (int i = 0; i < numSamples; ++i)
            {
                if (active)
                    gain = juce::jmin (1.0f, gain + fadeStep);
                else
                    gain = juce::jmax (0.0f, gain - fadeStep);

                if (gain > 0.0f)
                {
                    if (position >= loopLength)
                        position = std::fmod (position, loopLength);

                    const int index = (int) position;
                    const int next = juce::jmin (index + 1, length - 1);
                    const float fraction = (float) (position - (double) index);
                    const float l = (sourceLeft[index] + (sourceLeft[next] - sourceLeft[index]) * fraction) * gain;
                    const float r = (sourceRight[index] + (sourceRight[next] - sourceRight[index]) * fraction) * gain;

                    left[i] = juce::jlimit (-1.0f, 1.0f, left[i] + l);
                    right[i] = juce::jlimit (-1.0f, 1.0f, right[i] + r);

                    position += step;

                    if (position >= loopLength)
                        position = std::fmod (position, loopLength);
                }
                else if (! active)
                {
                    position = 0.0;
                }
            }

            rollSound.gain = gain;
            rollSound.position = (active || gain > 0.0f) ? position : 0.0;
        }
    }
}

juce::File AudioEngine::getDeviceStateFile() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("TR-256")
               .getChildFile ("audio-device.xml");
}

juce::String AudioEngine::open()
{
    suppressDeviceSave = true;
    loadMidiChoiceFromStateFile();
    close();

    // Decode the embedded sampled instruments before the audio device starts,
    // so no allocation/decoding ever happens in the audio callback or on the
    // message thread while audio is running. (Preview mode never calls open().)
    if (! sampledInstrumentsLoaded)
    {
        sampledPiano.loadFromPackedMemory (tr256::assets::piano_pack,
                                           (size_t) tr256::assets::piano_packSize);
        sampledBass.loadFromPackedMemory (tr256::assets::bass_pack,
                                          (size_t) tr256::assets::bass_packSize);
        drumKick.loadFromPackedMemory (tr256::assets::kick_pack,
                                       (size_t) tr256::assets::kick_packSize);
        drumSnare.loadFromPackedMemory (tr256::assets::snare_pack,
                                        (size_t) tr256::assets::snare_packSize);
        drumHiHat.loadFromPackedMemory (tr256::assets::hihat_pack,
                                        (size_t) tr256::assets::hihat_packSize);
        drumToms.loadFromPackedMemory (tr256::assets::toms_pack,
                                       (size_t) tr256::assets::toms_packSize);
        drumCymbal.loadFromPackedMemory (tr256::assets::cymbals_pack,
                                         (size_t) tr256::assets::cymbals_packSize);
        sampledInstrumentsLoaded = true;
    }

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    setup.sampleRate = 48000.0;
    setup.bufferSize = 256;

    // Stereo input, stereo output. The interface may expose 2 inputs (records
    // stereo sources, IN 1+2) or only 1 (mono sources, IN 1).
    setup.inputChannels.clear();
    setup.inputChannels.setRange (0, 2, true);
    setup.outputChannels.clear();
    setup.outputChannels.setRange (0, 2, true);
    setup.useDefaultInputChannels = false;
    setup.useDefaultOutputChannels = false;

    std::unique_ptr<juce::XmlElement> savedState;

    if (auto stateFile = getDeviceStateFile(); stateFile.existsAsFile())
        savedState = juce::XmlDocument::parse (stateFile);

    const auto savedType = savedState != nullptr
                               ? savedState->getStringAttribute ("deviceType")
                               : juce::String();

    const auto findType = [this] (const juce::String& name) -> juce::AudioIODeviceType*
    {
        if (name.isEmpty())
            return nullptr;

        const auto& types = deviceManager.getAvailableDeviceTypes();

        for (auto* type : types)
            if (type->getTypeName() == name)
                return type;

        for (auto* type : types)
            if (type->getTypeName().startsWithIgnoreCase (name))
                return type;

        return nullptr;
    };

    const auto typeHasDevices = [] (juce::AudioIODeviceType* type)
    {
        return type != nullptr
               && (! type->getDeviceNames (true).isEmpty()
                   || ! type->getDeviceNames (false).isEmpty());
    };

    juce::String preferredType;

    if (auto* type = findType (savedType))
        preferredType = type->getTypeName();

    // No saved driver yet: ASIO is preferred when a driver is installed.
    if (preferredType.isEmpty())
        if (auto* asio = findType ("ASIO"); typeHasDevices (asio))
            preferredType = asio->getTypeName();

    if (savedState != nullptr && preferredType.isNotEmpty())
        savedState->setAttribute ("deviceType", preferredType);

    const auto pickDeviceName = [] (const juce::StringArray& names,
                                    const juce::String& savedName)
    {
        if (names.isEmpty())
            return juce::String();

        if (savedName.isNotEmpty())
        {
            for (const auto& name : names)
                if (name.equalsIgnoreCase (savedName))
                    return name;

            for (const auto& name : names)
                if (name.containsIgnoreCase (savedName) || savedName.containsIgnoreCase (name))
                    return name;
        }

        // JUCE registers a generic "Steinberg built-in ASIO Driver"; prefer a
        // real hardware driver when one is installed.
        for (const auto& name : names)
            if (! name.containsIgnoreCase ("steinberg built-in"))
                return name;

        return names[0];
    };

    const auto savedOutputName = savedState != nullptr
                                     ? savedState->getStringAttribute ("audioOutputDeviceName")
                                     : juce::String();
    const auto savedInputName = savedState != nullptr
                                    ? savedState->getStringAttribute ("audioInputDeviceName")
                                    : juce::String();

    const auto makeFallbackState = [&] () -> std::unique_ptr<juce::XmlElement>
    {
        auto* type = findType (preferredType);

        if (! typeHasDevices (type))
            return {};

        const auto outputs = type->getDeviceNames (false);
        const auto inputs = type->getDeviceNames (true);

        const auto outputName = pickDeviceName (outputs, savedOutputName);
        const auto inputName = inputs.contains (outputName, true)
                                   ? outputName
                                   : pickDeviceName (inputs, savedInputName);

        auto state = std::make_unique<juce::XmlElement> ("DEVICESETUP");
        state->setAttribute ("deviceType", type->getTypeName());
        state->setAttribute ("audioOutputDeviceName", outputName);

        if (inputName.isNotEmpty())
            state->setAttribute ("audioInputDeviceName", inputName);

        const bool sameInputDevice = inputName.isNotEmpty()
                                     && savedInputName.isNotEmpty()
                                     && inputName.equalsIgnoreCase (savedInputName);

        if (sameInputDevice && savedState != nullptr
            && savedState->hasAttribute ("audioDeviceInChans"))
            state->setAttribute ("audioDeviceInChans",
                                 savedState->getStringAttribute ("audioDeviceInChans"));

        return state;
    };

    const auto isOpen = [this, &preferredType]
    {
        return deviceManager.getCurrentAudioDevice() != nullptr
               && (preferredType.isEmpty()
                   || deviceManager.getCurrentAudioDeviceType() == preferredType);
    };

    const auto openFallback = [&] (int inputs, int outputs) -> juce::String
    {
        deviceManager.closeAudioDevice();

        auto fallback = makeFallbackState();

        if (fallback == nullptr)
            return preferredType.isNotEmpty()
                       ? "Audio driver unavailable: " + preferredType
                       : juce::String();

        return deviceManager.initialise (inputs, outputs, fallback.get(), false);
    };

    juce::String error;

    if (savedState != nullptr && preferredType.isNotEmpty())
        error = deviceManager.initialise (2, 2, savedState.get(), false);

    if (! isOpen())
        error = openFallback (2, 2);

    // ASIO drivers may take a moment to appear after boot; retry the same type
    // before giving up so a cold start keeps the saved ASIO selection.
    if (! isOpen() && preferredType == "ASIO")
    {
        for (int attempt = 0; attempt < 2 && ! isOpen(); ++attempt)
        {
            juce::Thread::sleep (350);
            error = openFallback (2, 2);
        }
    }

    if (! isOpen())
        error = openFallback (1, 2);

    if (! isOpen())
        error = openFallback (0, 2);

    if (! isOpen() && preferredType.isEmpty())
    {
        deviceManager.closeAudioDevice();
        error = deviceManager.initialise (2, 2, nullptr, false, {}, &setup);
    }

    auto* device = deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
    {
        suppressDeviceSave = false;
        return error.isNotEmpty() ? error : juce::String ("No audio device available");
    }

    online.store (true, std::memory_order_relaxed);
    suppressDeviceSave = false;
    openSavedMidiInput();
    saveDeviceState();
    return {};
}

void AudioEngine::close()
{
    if (getTransportState() == TransportState::recording)
        stop();

    closeMidiInput();

    if (deviceManager.getCurrentAudioDevice() == nullptr && ! online.load (std::memory_order_relaxed))
    {
        if (saveThread != nullptr)
            joinFinishedSaveThread();

        return;
    }

    if (deviceManager.getCurrentAudioDevice() != nullptr)
        saveDeviceState();

    if (saveThread != nullptr)
    {
        saveThread->waitForThreadToExit (8000);
        joinFinishedSaveThread();
    }

    deviceManager.closeAudioDevice();
    online.store (false, std::memory_order_relaxed);
    inputChannels.store (0, std::memory_order_relaxed);
    transportState.store (TransportState::stopped, std::memory_order_relaxed);
}

void AudioEngine::saveDeviceState() const
{
    auto* device = deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
        return;

    const auto setup = deviceManager.getAudioDeviceSetup();

    juce::XmlElement state ("DEVICESETUP");
    state.setAttribute ("deviceType", deviceManager.getCurrentAudioDeviceType());
    state.setAttribute ("audioOutputDeviceName", setup.outputDeviceName);
    state.setAttribute ("audioInputDeviceName", setup.inputDeviceName);
    state.setAttribute ("audioDeviceRate", device->getCurrentSampleRate());
    state.setAttribute ("audioDeviceBufferSize", device->getCurrentBufferSizeSamples());

    if (! setup.useDefaultInputChannels)
        state.setAttribute ("audioDeviceInChans", setup.inputChannels.toString (2));

    if (! setup.useDefaultOutputChannels)
        state.setAttribute ("audioDeviceOutChans", setup.outputChannels.toString (2));

    state.setAttribute ("midiInputEnabled", midiSelectOff ? "0" : "1");

    const auto& savedId = midiInput != nullptr ? midiInputIdentifier : midiSavedIdentifier;
    const auto& savedName = midiInput != nullptr ? midiInputName : midiSavedName;

    if (savedId.isNotEmpty())
        state.setAttribute ("midiInputIdentifier", savedId);

    if (savedName.isNotEmpty())
        state.setAttribute ("midiInputName", savedName);

    auto file = getDeviceStateFile();
    file.getParentDirectory().createDirectory();
    state.writeTo (file);
}

juce::String AudioEngine::getDeviceSummary() const
{
    auto* device = deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
        return "No audio device";

    const auto inputs = device->getActiveInputChannels().countNumberOfSetBits();
    const auto outputs = device->getActiveOutputChannels().countNumberOfSetBits();

    return device->getTypeName()
           + "   -   " + device->getName()
           + "   -   " + juce::String (device->getCurrentSampleRate(), 0) + " Hz"
           + "   -   " + juce::String (device->getCurrentBufferSizeSamples()) + " spf"
           + "   -   " + juce::String (inputs) + " in / " + juce::String (outputs) + " out";
}

void AudioEngine::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (! suppressDeviceSave)
        saveDeviceState();
}

// ---------------------------------------------------------------------------
// MIDI input and the built-in virtual piano
// ---------------------------------------------------------------------------

juce::Array<juce::MidiDeviceInfo> AudioEngine::getAvailableMidiInputs()
{
    return juce::MidiInput::getAvailableDevices();
}

void AudioEngine::loadMidiChoiceFromStateFile()
{
    midiSelectOff = false;
    midiSavedIdentifier.clear();
    midiSavedName.clear();

    const auto stateFile = getDeviceStateFile();

    if (! stateFile.existsAsFile())
        return;

    if (auto state = juce::XmlDocument::parse (stateFile))
    {
        if (state->hasAttribute ("midiInputEnabled"))
            midiSelectOff = ! state->getBoolAttribute ("midiInputEnabled");

        midiSavedIdentifier = state->getStringAttribute ("midiInputIdentifier");
        midiSavedName = state->getStringAttribute ("midiInputName");
    }
}

void AudioEngine::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
{
    midiMessagesReceived.fetch_add (1, std::memory_order_relaxed);

    juce::MidiMessage stamped (message);

    if (stamped.getTimeStamp() <= 0.0)
        stamped.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);

    midiCollector.addMessageToQueue (stamped);
}

bool AudioEngine::openMidiDevice (const juce::MidiDeviceInfo& info)
{
    closeMidiInput();

    auto device = juce::MidiInput::openDevice (info.identifier, this);

    if (device == nullptr)
        return false;

    midiInput = std::move (device);
    midiInputIdentifier = info.identifier;
    midiInputName = info.name;
    midiInput->start();
    return true;
}

void AudioEngine::closeMidiInput()
{
    if (midiInput != nullptr)
    {
        midiInput->stop();
        midiInput.reset();
    }

    midiInputIdentifier.clear();
    midiInputName.clear();
}

void AudioEngine::openSavedMidiInput()
{
    closeMidiInput();

    if (midiSelectOff)
    {
        midiStatusText = "MIDI: off";
        return;
    }

    const auto devices = juce::MidiInput::getAvailableDevices();

    if (devices.isEmpty())
    {
        midiStatusText = "MIDI: no input device found";
        return;
    }

    int chosen = -1;

    if (midiSavedIdentifier.isNotEmpty() || midiSavedName.isNotEmpty())
    {
        for (int i = 0; i < devices.size(); ++i)
            if (devices.getReference (i).identifier == midiSavedIdentifier)
                chosen = i;

        if (chosen < 0 && midiSavedName.isNotEmpty())
            for (int i = 0; i < devices.size(); ++i)
                if (devices.getReference (i).name == midiSavedName)
                    chosen = i;

        if (chosen < 0)
        {
            const auto missing = midiSavedName.isNotEmpty() ? midiSavedName : midiSavedIdentifier;
            midiStatusText = "MIDI: not connected - " + missing;
            return;
        }
    }
    else
    {
        chosen = 0;
    }

    const auto info = devices.getReference (chosen);
    midiSavedIdentifier = info.identifier;
    midiSavedName = info.name;

    if (openMidiDevice (info))
        midiStatusText = "MIDI: " + info.name;
    else
        midiStatusText = "MIDI: could not open " + info.name;
}

bool AudioEngine::setMidiInputDevice (const juce::String& identifier)
{
    if (identifier.isEmpty())
    {
        closeMidiInput();
        midiSelectOff = true;
        midiSavedIdentifier.clear();
        midiSavedName.clear();
        midiStatusText = "MIDI: off";
        saveDeviceState();
        return true;
    }

    const auto devices = juce::MidiInput::getAvailableDevices();

    for (const auto& info : devices)
    {
        if (info.identifier != identifier)
            continue;

        midiSelectOff = false;
        midiSavedIdentifier = info.identifier;
        midiSavedName = info.name;

        const bool opened = openMidiDevice (info);
        midiStatusText = opened ? ("MIDI: " + info.name)
                                : ("MIDI: could not open " + info.name);
        saveDeviceState();
        return opened;
    }

    midiStatusText = "MIDI: device not found";
    return false;
}

void AudioEngine::refreshMidiInput()
{
    const auto devices = juce::MidiInput::getAvailableDevices();

    if (midiInput != nullptr)
    {
        for (const auto& info : devices)
        {
            if (info.identifier == midiInputIdentifier)
            {
                midiStatusText = "MIDI: " + midiInputName;
                return;
            }
        }
    }

    openSavedMidiInput();
}

// ---------------------------------------------------------------------------
// Device lifecycle
// ---------------------------------------------------------------------------

void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    online.store (true, std::memory_order_relaxed);

    const int activeInputs = device->getActiveInputChannels().countNumberOfSetBits();
    inputChannels.store (juce::jlimit (0, 2, activeInputs), std::memory_order_relaxed);

    prepare (device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
}

void AudioEngine::audioDeviceStopped()
{
    const auto previousState = transportState.load (std::memory_order_relaxed);

    online.store (false, std::memory_order_relaxed);
    inputChannels.store (0, std::memory_order_relaxed);
    transportState.store (TransportState::stopped, std::memory_order_release);
    punchPreRollActive.store (false, std::memory_order_relaxed);
    punchCaptureStarted.store (false, std::memory_order_relaxed);
    punchOutReached.store (false, std::memory_order_relaxed);
    punchPointSample.store (0, std::memory_order_relaxed);
    punchOutPointSample.store (-1, std::memory_order_relaxed);
    fadeRequested.store (false, std::memory_order_relaxed);
    fadeRemaining = 0;
    scrubFadeGain = 1.0f;
    masterPeakLeft.store (0.0f, std::memory_order_relaxed);
    masterPeakRight.store (0.0f, std::memory_order_relaxed);

    if (previousState == TransportState::recording)
        recordingInterrupted.store (true, std::memory_order_release);
}

void AudioEngine::prepare (double newSampleRate, int newBlockSize)
{
    const double sr = newSampleRate > 1000.0 ? newSampleRate : 48000.0;
    const int maxBlockSamples = juce::jmax (newBlockSize, 2048);

    const juce::SpinLock::ScopedLockType lock (structuralLock);

    sampleRate.store (sr, std::memory_order_relaxed);
    blockSize.store (newBlockSize, std::memory_order_relaxed);

    // Tracks always live at the device sample rate; resample if the device
    // changed its rate (tracks and layers were stored at the old rate). Layer
    // timeline offsets are rescaled along with their audio.
    for (auto& track : tracks)
        if (track.hasAudio() && std::abs (track.getSampleRate() - sr) > 1.0)
            track.resampleTo (sr);

    for (auto& layers : extraLayers)
    {
        for (auto& layer : layers)
        {
            if (layer.audio == nullptr)
                continue;

            const double oldRate = layer.audio->getSampleRate() > 1000.0
                                       ? layer.audio->getSampleRate()
                                       : sr;

            if (std::abs (oldRate - sr) > 1.0)
            {
                layer.offsetSamples = (juce::int64) std::llround ((double) layer.offsetSamples * sr / oldRate);
                layer.audio->resampleTo (sr);
            }
            else
            {
                layer.audio->setSampleRate (sr);
            }
        }
    }

    sourceBuffer.setSize (numTracks * 2, maxBlockSamples, false, true, false);
    sourceBuffer.clear();
    outBuffer.setSize (2, maxBlockSamples, false, true, false);
    outBuffer.clear();
    metronomeBuffer.setSize (2, maxBlockSamples, false, true, false);
    metronomeBuffer.clear();
    synthBuffer.setSize (2, maxBlockSamples, false, true, false);
    synthBuffer.clear();
    sampledPianoBuffer.setSize (2, maxBlockSamples, false, true, false);
    sampledPianoBuffer.clear();
    sampledBassBuffer.setSize (2, maxBlockSamples, false, true, false);
    sampledBassBuffer.clear();
    kickBuffer.setSize (2, maxBlockSamples, false, true, false);
    kickBuffer.clear();
    snareBuffer.setSize (2, maxBlockSamples, false, true, false);
    snareBuffer.clear();
    hiHatBuffer.setSize (2, maxBlockSamples, false, true, false);
    hiHatBuffer.clear();
    tomsBuffer.setSize (2, maxBlockSamples, false, true, false);
    tomsBuffer.clear();
    cymbalBuffer.setSize (2, maxBlockSamples, false, true, false);
    cymbalBuffer.clear();
    layerScratch.setSize (2, maxBlockSamples, false, true, false);
    layerScratch.clear();
    ampMonoBuffer.setSize (1, maxBlockSamples, false, true, false);
    ampMonoBuffer.clear();

    midiMessageBuffer.clear();
    midiMessageBuffer.ensureSize (8192);
    midiCollector.ensureStorageAllocated (8192);
    midiCollector.reset (sr);
    virtualPiano.prepare (sr);
    sampledPiano.prepare (sr);
    sampledBass.prepare (sr);
    drumKick.prepare (sr);
    drumSnare.prepare (sr);
    drumHiHat.prepare (sr);
    drumToms.prepare (sr);
    drumCymbal.prepare (sr);

    for (auto& amp : ampSims)
        amp.prepare (sr);

    for (auto& fx : ampPostFx)
        fx.prepare (sr);

    mixProcessor.prepare (sr, maxBlockSamples);
    monitorOutGain.reset (sr, 0.02);
    monitorOutGain.setCurrentAndTargetValue (monitorOutGainForValue (
        parameters.masterMonitorOut.load (std::memory_order_relaxed)));
    metronome.prepare (sr);

    for (auto* sound : { &pressSound, &releaseSound })
    {
        sound->seenTrigger = sound->trigger.load (std::memory_order_acquire);
        sound->position = 0.0;
        sound->playing = false;
    }

    fadeRemaining = 0;
    fadeRequested.store (false, std::memory_order_relaxed);
    scrubFadeGain = 1.0f;
}

// ---------------------------------------------------------------------------
// Transport
// ---------------------------------------------------------------------------

double AudioEngine::takePendingSeek() noexcept
{
    if (seekPending.exchange (false, std::memory_order_acq_rel))
    {
        const double target = juce::jmax (0.0, seekTarget.load (std::memory_order_relaxed));
        playheadSeconds.store (target, std::memory_order_relaxed);
        return target;
    }

    return juce::jmax (0.0, playheadSeconds.load (std::memory_order_relaxed));
}

void AudioEngine::seekTo (double seconds)
{
    seekTarget.store (juce::jmax (0.0, seconds), std::memory_order_relaxed);
    seekPending.store (true, std::memory_order_release);
}

void AudioEngine::setPlaybackRange (double startSeconds, double endSeconds) noexcept
{
    playbackRangeStart.store (juce::jmax (0.0, startSeconds), std::memory_order_relaxed);
    playbackRangeEnd.store (juce::jmax (0.0, endSeconds), std::memory_order_relaxed);
}

double AudioEngine::getEffectiveRangeStart (double timelineSeconds) const noexcept
{
    const double timeline = juce::jmax (0.0, timelineSeconds);
    return juce::jlimit (0.0, timeline, playbackRangeStart.load (std::memory_order_relaxed));
}

double AudioEngine::getEffectiveRangeEnd (double timelineSeconds) const noexcept
{
    const double timeline = juce::jmax (0.0, timelineSeconds);
    const double start = getEffectiveRangeStart (timeline);
    const double end = playbackRangeEnd.load (std::memory_order_relaxed);

    if (end <= 0.0)
        return timeline;

    return juce::jlimit (start, timeline, end);
}

double AudioEngine::getTrackDurationSeconds (int track) const noexcept
{
    if (track < 0 || track >= numTracks)
        return 0.0;

    double duration = tracks[(size_t) track].getDurationSeconds();

    for (const auto& layer : extraLayers[(size_t) track])
    {
        if (layer.audio == nullptr || ! layer.audio->hasAudio())
            continue;

        const double sr = layer.audio->getSampleRate() > 1000.0
                              ? layer.audio->getSampleRate()
                              : 48000.0;
        duration = juce::jmax (duration,
                               (double) layer.offsetSamples / sr + layer.audio->getDurationSeconds());
    }

    // Duplicated (or moved) clips can extend the audible timeline beyond the
    // raw layer audio; their clip ends keep the timeline long enough.
    for (const auto& clip : trackClips[(size_t) track])
        duration = juce::jmax (duration, clip.endSeconds);

    return duration;
}

double AudioEngine::getTrackLayerDurationSeconds (int track, int layer) const noexcept
{
    const TrackAudio* audio = getLayerAudioPtr (track, layer);
    return audio != nullptr ? audio->getDurationSeconds() : 0.0;
}

double AudioEngine::getTimelineLengthSeconds() const noexcept
{
    double length = 0.0;

    for (int t = 0; t < numTracks; ++t)
        length = juce::jmax (length, getTrackDurationSeconds (t));

    const bool recording = transportState.load (std::memory_order_relaxed)
                           == TransportState::recording;

    if (length <= 1.0e-9)
        return juce::jmax (emptyProjectTimelineSeconds,
                           recording ? playheadSeconds.load (std::memory_order_relaxed) : 0.0);

    if (recording)
        length = juce::jmax (length, playheadSeconds.load (std::memory_order_relaxed));

    return length;
}

juce::String AudioEngine::play()
{
    if (! online.load (std::memory_order_relaxed))
        return "No device";

    const auto state = getTransportState();

    if (state == TransportState::recording)
        return "Recording";

    if (state == TransportState::playing)
        return {};

    const double timeline = getTimelineLengthSeconds();

    if (timeline <= 0.0)
        return "No recorded audio";

    double position = takePendingSeek();

    // IN/OUT trim: start at IN when outside the audible range and wrap back
    // to IN after OUT (playback stops at OUT in the audio callback).
    const double rangeStart = getEffectiveRangeStart (timeline);
    const double rangeEnd = getEffectiveRangeEnd (timeline);

    if (position < rangeStart - 0.001 || position >= rangeEnd - 0.001)
    {
        seekTo (rangeStart);
        position = rangeStart;
    }

    autoStopped.store (false, std::memory_order_relaxed);
    fadeRequested.store (true, std::memory_order_relaxed);
    transportState.store (TransportState::playing, std::memory_order_release);
    return {};
}

juce::String AudioEngine::pause()
{
    if (getTransportState() == TransportState::playing)
        transportState.store (TransportState::paused, std::memory_order_release);

    return {};
}

void AudioEngine::startRecordingLocked (double fromSeconds,
                                        std::array<std::vector<std::unique_ptr<float[]>>, numTracks>& preallocatedBase,
                                        std::array<PendingPunchLayer, numTracks>& pendingPunchLayers)
{
    const double sr = getSampleRate();

    for (int t = 0; t < numTracks; ++t)
    {
        const bool armed = parameters.tracks[(size_t) t].armed.load (std::memory_order_relaxed);
        recordingArmed[(size_t) t].store (armed, std::memory_order_relaxed);
        recordingTargetLayer[(size_t) t].store (0, std::memory_order_relaxed);

        if (! armed)
            continue;

        auto& track = tracks[(size_t) t];
        track.setSampleRate (sr);

        if (pendingPunchLayers[(size_t) t].index > 0)
        {
            auto& pending = pendingPunchLayers[(size_t) t];
            pending.audio->setSampleRate (sr);
            pending.audio->appendChunks (std::move (pending.preallocatedChunks));
            pending.preallocatedChunks.clear();

            ExtraLayer layer;
            layer.index = pending.index;
            layer.offsetSamples = pending.offsetSamples;
            layer.fileName = pending.fileName;
            layer.audio = std::move (pending.audio);
            extraLayers[(size_t) t].push_back (std::move (layer));
            recordingTargetLayer[(size_t) t].store (pending.index, std::memory_order_relaxed);
        }
        else
        {
            // Chunks were allocated outside the lock: publishing them here is
            // just a few pointer moves, so the callback never misses a block.
            track.appendChunks (std::move (preallocatedBase[(size_t) t]));
        }
    }

    recordingStartSeconds = fromSeconds;
    recordingCaptureStartSeconds.store (fromSeconds, std::memory_order_relaxed);
    recordingCaptureEndSeconds.store (fromSeconds, std::memory_order_relaxed);
    recordingCaptureStarted.store (true, std::memory_order_relaxed);
    recordingOverflow.store (false, std::memory_order_relaxed);
    autoStopped.store (false, std::memory_order_relaxed);
    punchPreRollActive.store (false, std::memory_order_relaxed);
    punchCaptureStarted.store (false, std::memory_order_relaxed);
    punchOutReached.store (false, std::memory_order_relaxed);
    punchPointSample.store (0, std::memory_order_relaxed);
    punchOutPointSample.store (-1, std::memory_order_relaxed);

    if (seekPending.exchange (false, std::memory_order_acq_rel))
        playheadSeconds.store (juce::jmax (0.0, seekTarget.load (std::memory_order_relaxed)),
                               std::memory_order_relaxed);

    fadeRequested.store (true, std::memory_order_relaxed);
    transportState.store (TransportState::recording, std::memory_order_release);
}

juce::String AudioEngine::toggleRecording()
{
    if (! online.load (std::memory_order_relaxed))
        return "No device";

    if (getTransportState() == TransportState::recording)
        return finishRecordingKeepPlaying();

    if (isSavingTracks())
        return "Wait for saving to finish";

    bool anyArmed = false;

    for (int t = 0; t < numTracks; ++t)
        anyArmed = anyArmed || parameters.tracks[(size_t) t].armed.load (std::memory_order_relaxed);

    if (! anyArmed)
        return "Arm a track";

    const double position = takePendingSeek();

    // Allocate headroom outside the audio lock. A track that already has any
    // audio, layers or clips is recorded non-destructively into a brand-new
    // top layer (never overwriting the base/lower layers); only a truly empty
    // track records into base layer 0.
    const double sr = getSampleRate() > 1000.0 ? getSampleRate() : 48000.0;
    const auto positionSample = (juce::int64) std::llround (juce::jmax (0.0, position) * sr);
    std::array<std::vector<std::unique_ptr<float[]>>, numTracks> preallocated;
    std::array<PendingPunchLayer, numTracks> pendingPunchLayers;

    for (int t = 0; t < numTracks; ++t)
    {
        if (! parameters.tracks[(size_t) t].armed.load (std::memory_order_relaxed))
            continue;

        const bool hasExistingContent = ! extraLayers[(size_t) t].empty()
                                        || tracks[(size_t) t].hasAudio()
                                        || ! trackClips[(size_t) t].empty();

        if (hasExistingContent)
        {
            auto& pending = pendingPunchLayers[(size_t) t];
            pending.index = getNextLayerIndex (t);
            pending.offsetSamples = positionSample;
            pending.fileName = defaultLayerFileNameForBase (baseFileNameForSlot (t), pending.index);
            pending.audio = std::make_unique<TrackAudio>();
            pending.audio->setSampleRate (sr);

            const int extra = extraChunksFor (*pending.audio, (juce::int64) std::llround (30.0 * sr));

            if (extra > 0)
                pending.preallocatedChunks = TrackAudio::allocateZeroedChunks (extra);
        }
        else
        {
            const auto target = positionSample + (juce::int64) std::llround (30.0 * sr);
            const int extra = extraChunksFor (tracks[(size_t) t], target);

            if (extra > 0)
                preallocated[(size_t) t] = TrackAudio::allocateZeroedChunks (extra);
        }
    }

    {
        const juce::SpinLock::ScopedLockType lock (structuralLock);
        startRecordingLocked (position, preallocated, pendingPunchLayers);
    }

    return {};
}

juce::String AudioEngine::beginPunchRecording (double punchPointSeconds, double punchOutSeconds)
{
    if (! online.load (std::memory_order_relaxed))
        return "No device";

    if (getTransportState() == TransportState::recording)
        return "Recording";

    if (isSavingTracks())
        return "Wait for saving to finish";

    bool anyArmed = false;

    for (int t = 0; t < numTracks; ++t)
        anyArmed = anyArmed || parameters.tracks[(size_t) t].armed.load (std::memory_order_relaxed);

    if (! anyArmed)
        return "Arm a track";

    const double position = takePendingSeek();
    const double sr = getSampleRate() > 1000.0 ? getSampleRate() : 48000.0;
    const double punchPoint = juce::jmax (0.0, punchPointSeconds);
    const auto punchSample = (juce::int64) std::llround (punchPoint * sr);
    const auto positionSample = (juce::int64) std::llround (position * sr);
    const bool preRoll = positionSample < punchSample;
    const double captureStart = preRoll ? punchPoint : position;
    const auto captureStartSample = (juce::int64) std::llround (captureStart * sr);

    // Punch takes are non-destructive: each armed track records into a brand
    // new top layer whose local sample 0 is the capture start, so the existing
    // base/lower layers are never modified. Allocate 30 s of layer headroom
    // outside the audio lock so the callback never allocates while punching.
    std::array<std::vector<std::unique_ptr<float[]>>, numTracks> preallocatedBase;
    std::array<PendingPunchLayer, numTracks> pendingPunchLayers;

    for (int t = 0; t < numTracks; ++t)
    {
        if (! parameters.tracks[(size_t) t].armed.load (std::memory_order_relaxed))
            continue;

        auto& pending = pendingPunchLayers[(size_t) t];
        pending.index = getNextLayerIndex (t);
        pending.offsetSamples = captureStartSample;
        pending.fileName = defaultLayerFileNameForBase (baseFileNameForSlot (t), pending.index);
        pending.audio = std::make_unique<TrackAudio>();
        pending.audio->setSampleRate (sr);

        const int extra = extraChunksFor (*pending.audio, (juce::int64) std::llround (30.0 * sr));

        if (extra > 0)
            pending.preallocatedChunks = TrackAudio::allocateZeroedChunks (extra);
    }

    {
        const juce::SpinLock::ScopedLockType lock (structuralLock);
        startRecordingLocked (position, preallocatedBase, pendingPunchLayers);

        recordingCaptureStartSeconds.store (captureStart, std::memory_order_relaxed);
        recordingCaptureEndSeconds.store (captureStart, std::memory_order_relaxed);
        recordingCaptureStarted.store (! preRoll, std::memory_order_relaxed);

        punchPointSample.store (punchSample, std::memory_order_relaxed);
        punchPreRollActive.store (preRoll, std::memory_order_relaxed);
        punchCaptureStarted.store (! preRoll, std::memory_order_relaxed);
        punchOutPointSample.store (punchOutSeconds > 0.0
                                       ? (juce::int64) std::llround (punchOutSeconds * sr)
                                       : (juce::int64) -1,
                                   std::memory_order_relaxed);
    }

    return {};
}

juce::String AudioEngine::stop()
{
    const auto previous = getTransportState();

    punchPreRollActive.store (false, std::memory_order_relaxed);
    punchCaptureStarted.store (false, std::memory_order_relaxed);
    punchPointSample.store (0, std::memory_order_relaxed);
    punchOutPointSample.store (-1, std::memory_order_relaxed);

    if (previous == TransportState::stopped)
    {
        // STOP on an already stopped machine still rewinds the counter.
        if (getPlayheadSeconds() != 0.0)
            seekTo (0.0);

        return {};
    }

    transportState.store (TransportState::stopped, std::memory_order_release);
    autoStopped.store (false, std::memory_order_relaxed);
    fadeRequested.store (false, std::memory_order_relaxed);

    bool capturedAnything = false;

    {
        // Wait for any in-flight callback block before reading the capture
        // interval and dropping empty layers / starting the saver.
        const juce::SpinLock::ScopedLockType lock (structuralLock);
        capturedAnything = previous == TransportState::recording
                           && recordingCaptureStarted.load (std::memory_order_relaxed)
                           && recordingCaptureEndSeconds.load (std::memory_order_relaxed)
                                  > recordingCaptureStartSeconds.load (std::memory_order_relaxed) + 1.0e-4;
    }

    const bool cancelNewLayers = previous == TransportState::recording && ! capturedAnything;

    if (cancelNewLayers)
        discardNewRecordingLayers();

    seekTarget.store (0.0, std::memory_order_relaxed);
    seekPending.store (true, std::memory_order_release);
    autoStopped.store (false, std::memory_order_release);

    // A take that stopped before capturing anything never touched the disk:
    // any new layers were dropped above and no WAV is rewritten.
    if (capturedAnything)
        beginSaveOfArmedTracks();

    return {};
}

void AudioEngine::discardNewRecordingLayers()
{
    std::vector<ExtraLayer> discarded;
    const juce::SpinLock::ScopedLockType lock (structuralLock);

    for (int t = 0; t < numTracks; ++t)
    {
        if (! recordingArmed[(size_t) t].load (std::memory_order_relaxed))
            continue;

        const int layerIndex = recordingTargetLayer[(size_t) t].load (std::memory_order_relaxed);

        if (layerIndex <= 0)
            continue;

        auto& layers = extraLayers[(size_t) t];

        for (auto it = layers.begin(); it != layers.end();)
        {
            if (it->index == layerIndex)
            {
                discarded.push_back (std::move (*it));
                it = layers.erase (it);
            }
            else
            {
                ++it;
            }
        }

        recordingTargetLayer[(size_t) t].store (0, std::memory_order_relaxed);
    }
}

juce::String AudioEngine::finishRecordingKeepPlaying()
{
    const auto previous = getTransportState();

    if (previous != TransportState::recording)
        return {};

    punchPreRollActive.store (false, std::memory_order_relaxed);
    punchCaptureStarted.store (false, std::memory_order_relaxed);
    punchPointSample.store (0, std::memory_order_relaxed);
    punchOutPointSample.store (-1, std::memory_order_relaxed);
    punchOutReached.store (false, std::memory_order_relaxed);

    // Switch to PLAY at the current playhead (no seek, no stop): the next
    // callback renders playback, while any block already in flight finishes
    // writing under structuralLock before the captured interval is read.
    transportState.store (TransportState::playing, std::memory_order_release);
    autoStopped.store (false, std::memory_order_relaxed);

    bool capturedAnything = false;

    {
        const juce::SpinLock::ScopedLockType lock (structuralLock);
        capturedAnything = recordingCaptureStarted.load (std::memory_order_relaxed)
                           && recordingCaptureEndSeconds.load (std::memory_order_relaxed)
                                  > recordingCaptureStartSeconds.load (std::memory_order_relaxed) + 1.0e-4;
    }

    if (! capturedAnything)
        discardNewRecordingLayers();

    if (capturedAnything)
        beginSaveOfArmedTracks();

    return {};
}

juce::String AudioEngine::finishRecording()
{
    return stop();
}

void AudioEngine::finalizeInterruptedRecording()
{
    const bool capturedAnything = recordingCaptureStarted.load (std::memory_order_relaxed)
                                  && recordingCaptureEndSeconds.load (std::memory_order_relaxed)
                                         > recordingCaptureStartSeconds.load (std::memory_order_relaxed) + 1.0e-4;

    if (! capturedAnything)
    {
        discardNewRecordingLayers();
    }
    else
    {
        const juce::SpinLock::ScopedLockType lock (structuralLock);
    }

    if (capturedAnything)
        beginSaveOfArmedTracks();
}

void AudioEngine::finalizePunchOutRecording()
{
    {
        // Wait for any in-flight callback block so no more samples are written
        // into the track buffers before the saver starts reading them.
        juce::SpinLock::ScopedLockType lock (structuralLock);
    }

    beginSaveOfArmedTracks();
}

void AudioEngine::ensureRecordingHeadroom()
{
    if (getTransportState() != TransportState::recording)
        return;

    const double sr = getSampleRate();

    double position = getPlayheadSeconds();
    if (seekPending.load (std::memory_order_acquire))
        position = juce::jmax (position, seekTarget.load (std::memory_order_relaxed));

    const auto neededAbsolute = (juce::int64) std::llround ((position + 12.0) * sr);
    bool needsGrowth = false;
    std::array<int, numTracks> targetLayers {};
    std::array<TrackAudio*, numTracks> targetAudios {};

    for (int t = 0; t < numTracks; ++t)
    {
        if (! recordingArmed[(size_t) t].load (std::memory_order_relaxed))
            continue;

        targetLayers[(size_t) t] = recordingTargetLayer[(size_t) t].load (std::memory_order_relaxed);
        auto* audio = getLayerAudioPtr (t, targetLayers[(size_t) t]);

        if (audio == nullptr)
            continue;

        targetAudios[(size_t) t] = audio;
        const auto offset = getLayerOffsetSamples (t, targetLayers[(size_t) t]);
        const auto neededLocal = juce::jmax ((juce::int64) 0, neededAbsolute - offset);

        if (audio->getCapacitySamples() < neededLocal)
            needsGrowth = true;
    }

    if (! needsGrowth)
        return;

    // Allocate and zero the new chunks on this (message) thread without holding
    // the audio lock; the callback only sees a few pointer moves under the lock.
    const auto extraHeadroom = (juce::int64) std::llround (20.0 * sr);
    std::array<std::vector<std::unique_ptr<float[]>>, numTracks> pending;

    for (int t = 0; t < numTracks; ++t)
    {
        if (targetAudios[(size_t) t] == nullptr)
            continue;

        const auto offset = getLayerOffsetSamples (t, targetLayers[(size_t) t]);
        const auto targetLocal = juce::jmax ((juce::int64) 0, neededAbsolute - offset) + extraHeadroom;
        const int extra = extraChunksFor (*targetAudios[(size_t) t], targetLocal);

        if (extra > 0)
            pending[(size_t) t] = TrackAudio::allocateZeroedChunks (extra);
    }

    const juce::SpinLock::ScopedLockType lock (structuralLock);

    for (int t = 0; t < numTracks; ++t)
    {
        if (pending[(size_t) t].empty())
            continue;

        if (auto* audio = getLayerAudioPtr (t, targetLayers[(size_t) t]))
            audio->appendChunks (std::move (pending[(size_t) t]));
    }
}

// ---------------------------------------------------------------------------
// Audio callback
// ---------------------------------------------------------------------------

bool AudioEngine::wasTrackArmedInLastRecording (int track) const noexcept
{
    return track >= 0 && track < numTracks
               && recordingArmed[(size_t) track].load (std::memory_order_relaxed);
}

void AudioEngine::setTrackClips (int track, const std::vector<TrackClip>& clips)
{
    if (track < 0 || track >= numTracks)
        return;

    const juce::SpinLock::ScopedLockType lock (structuralLock);
    trackClips[(size_t) track] = clips;
}

TrackAudio* AudioEngine::getLayerAudioPtr (int track, int layer) noexcept
{
    if (track < 0 || track >= numTracks)
        return nullptr;

    if (layer <= 0)
        return &tracks[(size_t) track];

    for (auto& extra : extraLayers[(size_t) track])
        if (extra.index == layer)
            return extra.audio.get();

    return nullptr;
}

const TrackAudio* AudioEngine::getLayerAudioPtr (int track, int layer) const noexcept
{
    if (track < 0 || track >= numTracks)
        return nullptr;

    if (layer <= 0)
        return &tracks[(size_t) track];

    for (const auto& extra : extraLayers[(size_t) track])
        if (extra.index == layer)
            return extra.audio.get();

    return nullptr;
}

juce::int64 AudioEngine::getLayerOffsetSamples (int track, int layer) const noexcept
{
    if (track < 0 || track >= numTracks || layer <= 0)
        return 0;

    for (const auto& extra : extraLayers[(size_t) track])
        if (extra.index == layer)
            return extra.offsetSamples;

    return 0;
}

int AudioEngine::getMaxLayerIndex (int track) const noexcept
{
    if (track < 0 || track >= numTracks)
        return 0;

    int maxLayer = 0;

    for (const auto& extra : extraLayers[(size_t) track])
        maxLayer = juce::jmax (maxLayer, extra.index);

    return maxLayer;
}

int AudioEngine::getNextLayerIndex (int track) const noexcept
{
    if (track < 0 || track >= numTracks)
        return 1;

    int maxLayer = 0;

    for (const auto& extra : extraLayers[(size_t) track])
        maxLayer = juce::jmax (maxLayer, extra.index);

    return juce::jmax (1, maxLayer + 1);
}

int AudioEngine::writeLayerBlock (int track, int layer, juce::int64 absoluteStartSample,
                                  const float* left, const float* right, int numSamples) noexcept
{
    auto* audio = getLayerAudioPtr (track, layer);

    if (audio == nullptr)
        return 0;

    const auto offset = getLayerOffsetSamples (track, layer);
    return audio->writeBlock (absoluteStartSample - offset, left, right, numSamples);
}

void AudioEngine::resolveTrackBlock (int track, juce::int64 startSample, float* dstL, float* dstR,
                                     int numSamples, double sr) noexcept
{
    if (numSamples <= 0 || dstL == nullptr || dstR == nullptr)
        return;

    const int n = juce::jmin (numSamples, layerScratch.getNumSamples());
    juce::FloatVectorOperations::clear (dstL, numSamples);
    juce::FloatVectorOperations::clear (dstR, numSamples);

    if (n <= 0 || track < 0 || track >= numTracks)
        return;

    const auto& clips = trackClips[(size_t) track];

    if (clips.empty())
        return;

    const double rate = sr > 1000.0 ? sr : 48000.0;
    const auto blockEnd = startSample + n;
    const auto crossfadeSamples = (juce::int64) std::llround (punchLayerCrossfadeSeconds * rate);
    auto* scratchL = layerScratch.getWritePointer (0);
    auto* scratchR = layerScratch.getWritePointer (1);
    const int maxLayer = getMaxLayerIndex (track);

    // Resolve from the base upward. Higher layers replace the lower ones,
    // except for a short equal-gain crossfade at each upper-layer clip edge:
    // at punch-in/out or overdub boundaries the new layer fades over the audio
    // that would play underneath, so the handoff is smooth instead of hard cut.
    for (int layer = 0; layer <= maxLayer; ++layer)
    {
        const TrackAudio* audio = getLayerAudioPtr (track, layer);

        if (audio == nullptr)
            continue;

        const auto offset = getLayerOffsetSamples (track, layer);

        for (const auto& clip : clips)
        {
            if (clip.layer != layer || clip.endSeconds <= clip.startSeconds)
                continue;

            const auto clipStart = (juce::int64) std::llround (clip.startSeconds * rate);
            const auto clipEnd = (juce::int64) std::llround (clip.endSeconds * rate);

            if (clipEnd <= startSample || clipStart >= blockEnd)
                continue;

            const auto overlapStart = juce::jmax (startSample, clipStart);
            const auto overlapEnd = juce::jmin (blockEnd, clipEnd);

            if (overlapEnd <= overlapStart)
                continue;

            const int a = (int) (overlapStart - startSample);
            const int count = (int) (overlapEnd - overlapStart);
            const auto sourceStartSample = (juce::int64) std::llround (clip.sourceStartSeconds * rate);
            const auto audioStart = sourceStartSample + (overlapStart - clipStart) - offset;
            audio->readBlock (audioStart, scratchL, scratchR, count);
            const float clipGain = clipGainLinearForDb (clip.gainDb);

            if (layer <= 0)
            {
                for (int i = 0; i < count; ++i)
                {
                    const int pos = a + i;
                    dstL[pos] = scratchL[i] * clipGain;
                    dstR[pos] = scratchR[i] * clipGain;
                }
            }
            else
            {
                for (int i = 0; i < count; ++i)
                {
                    const int pos = a + i;
                    const float xfadeGain = punchLayerCrossfadeGain (overlapStart + i, clipStart,
                                                                     clipEnd, crossfadeSamples);
                    const float lowerGain = 1.0f - xfadeGain;
                    dstL[pos] = dstL[pos] * lowerGain + scratchL[i] * clipGain * xfadeGain;
                    dstR[pos] = dstR[pos] * lowerGain + scratchR[i] * clipGain * xfadeGain;
                }
            }
        }
    }
}

void AudioEngine::silenceTrackRange (int track, double startSeconds, double endSeconds) noexcept
{
    if (track < 0 || track >= numTracks)
        return;

    startSeconds = juce::jmax (0.0, startSeconds);
    endSeconds = juce::jmax (startSeconds, endSeconds);

    if (endSeconds <= startSeconds)
        return;

    const double sr = sampleRate.load (std::memory_order_relaxed) > 1000.0
                          ? sampleRate.load (std::memory_order_relaxed)
                          : 48000.0;
    const auto startSample = (juce::int64) std::llround (startSeconds * sr);
    const auto endSample = (juce::int64) std::llround (endSeconds * sr);

    if (endSample <= startSample)
        return;

    const juce::SpinLock::ScopedLockType lock (structuralLock);
    tracks[(size_t) track].clearRange (startSample, endSample);
}

void AudioEngine::saveEditedTrack (int track)
{
    saveEditedTracks ({ track });
}

void AudioEngine::saveEditedTracks (const std::vector<int>& trackList)
{
    std::vector<EditedLayerSave> requests;

    for (int track : trackList)
    {
        EditedLayerSave request;
        request.track = track;
        request.layer = 0;
        requests.push_back (std::move (request));
    }

    saveEditedLayers (requests);
}

void AudioEngine::saveEditedLayers (const std::vector<EditedLayerSave>& layers)
{
    if (getTransportState() == TransportState::recording || isSavingTracks())
        return;

    std::vector<SaveTarget> targets;

    for (const auto& request : layers)
    {
        if (request.track < 0 || request.track >= numTracks || request.layer < 0)
            continue;

        const auto destination = request.layer <= 0
                                     ? wavFileForTrack (request.track)
                                     : projectFolder.getChildFile (
                                           request.fileName.isNotEmpty()
                                               ? request.fileName
                                               : defaultLayerFileNameForBase (
                                                     baseFileNameForSlot (request.track),
                                                     request.layer));

        SaveTarget target;
        target.track = request.track;
        target.layer = request.layer;
        target.destination = destination;
        target.remove = request.remove;
        target.removeIfEmpty = true;
        targets.push_back (std::move (target));
    }

    if (! targets.empty())
        beginSaveTargets (targets);
}

std::unique_ptr<TrackAudio> AudioEngine::cloneTrackAudio (int track, int layer) const
{
    if (track < 0 || track >= numTracks)
        return nullptr;

    const juce::SpinLock::ScopedLockType lock (structuralLock);
    const auto* audio = getLayerAudioPtr (track, layer);
    return audio != nullptr ? audio->clone() : nullptr;
}

bool AudioEngine::trackLayerMatches (int track, int layer, const TrackAudio& audio,
                                     juce::int64 offsetSamples,
                                     const juce::String& fileName) const
{
    if (track < 0 || track >= numTracks)
        return false;

    const juce::SpinLock::ScopedLockType lock (structuralLock);
    const TrackAudio* current = getLayerAudioPtr (track, layer);

    if (current == nullptr || ! current->contentEquals (audio))
        return false;

    if (layer > 0)
    {
        for (const auto& extra : extraLayers[(size_t) track])
        {
            if (extra.index != layer)
                continue;

            if (extra.offsetSamples != offsetSamples)
                return false;

            if (fileName.isNotEmpty())
            {
                const auto currentName = extra.fileName.isNotEmpty()
                                             ? extra.fileName
                                             : defaultLayerFileNameForBase (baseFileNameForSlot (track), layer);

                if (currentName != fileName)
                    return false;
            }

            return true;
        }

        return false;
    }

    return true;
}

void AudioEngine::replaceTrackAudio (int track, int layer, std::unique_ptr<TrackAudio> audio,
                                     juce::int64 offsetSamples, const juce::String& fileName)
{
    if (track < 0 || track >= numTracks)
        return;

    const juce::SpinLock::ScopedLockType lock (structuralLock);
    const double sr = sampleRate.load (std::memory_order_relaxed) > 1000.0
                          ? sampleRate.load (std::memory_order_relaxed)
                          : 48000.0;

    if (layer <= 0)
    {
        TrackAudio replacement;

        if (audio != nullptr)
            replacement.swapWith (*audio);

        replacement.setSampleRate (sr);
        tracks[(size_t) track].swapWith (replacement);
        return;
    }

    auto& layers = extraLayers[(size_t) track];

    for (auto it = layers.begin(); it != layers.end(); ++it)
    {
        if (it->index == layer)
        {
            layers.erase (it);
            break;
        }
    }

    if (audio != nullptr)
    {
        ExtraLayer restored;
        restored.index = layer;
        restored.audio = std::move (audio);
        restored.audio->setSampleRate (sr);
        restored.offsetSamples = offsetSamples;
        restored.fileName = fileName.isNotEmpty()
                                ? fileName
                                : defaultLayerFileNameForBase (baseFileNameForSlot (track), layer);
        layers.push_back (std::move (restored));
        std::sort (layers.begin(), layers.end(),
                   [] (const ExtraLayer& a, const ExtraLayer& b) { return a.index < b.index; });
    }
}

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                                    int numInputChannels,
                                                    float* const* outputChannelData,
                                                    int numOutputChannels,
                                                    int numSamples,
                                                    const juce::AudioIODeviceCallbackContext&)
{
    const juce::ScopedNoDenormals noDenormals;

    if (outputChannelData != nullptr)
        for (int channel = 0; channel < numOutputChannels; ++channel)
            if (outputChannelData[channel] != nullptr)
                juce::FloatVectorOperations::clear (outputChannelData[channel], numSamples);

    if (numSamples <= 0 || outputChannelData == nullptr || ! online.load (std::memory_order_relaxed))
        return;

    const int capacity = outBuffer.getNumSamples();

    if (capacity <= 0)
        return;

    const int n = juce::jmin (numSamples, capacity);
    auto* outL = outBuffer.getWritePointer (0);
    auto* outR = outBuffer.getWritePointer (1);
    juce::FloatVectorOperations::clear (outL, capacity);
    juce::FloatVectorOperations::clear (outR, capacity);

    const double sr = sampleRate.load (std::memory_order_relaxed) > 1000.0
                          ? sampleRate.load (std::memory_order_relaxed)
                          : 48000.0;

    float peakL = 0.0f;
    float peakR = 0.0f;
    juce::int64 metronomeStartSample = 0;
    bool metronomeTransportRunning = false;
    float scrubGainStart = 1.0f;
    float scrubGainTarget = 1.0f;
    float scrubGainStep = 0.0f;

    {
        const juce::SpinLock::ScopedTryLockType lock (structuralLock);

        if (lock.isLocked())
        {
            auto state = transportState.load (std::memory_order_acquire);
            const MixSnapshot snapshot = parameters.snapshot();
            const bool hasInput = numInputChannels > 0 && inputChannelData != nullptr
                                  && inputChannelData[0] != nullptr;
            const bool hasRight = hasInput && numInputChannels > 1 && inputChannelData[1] != nullptr;
            const bool monitorOn = outputMonitoringEnabled.load (std::memory_order_relaxed);
            const bool advancing = state == TransportState::playing || state == TransportState::recording;

            // USB MIDI -> built-in piano, rendered live every block so it can
            // be monitored/recorded like a microphone on tracks with source
            // PIANO (3). The buffers were preallocated in prepare().
            midiMessageBuffer.clear();
            midiCollector.removeNextBlockOfMessages (midiMessageBuffer, n);
            virtualPiano.renderNextBlock (synthBuffer, midiMessageBuffer, n);
            sampledPiano.renderNextBlock (sampledPianoBuffer, midiMessageBuffer, n);
            sampledBass.renderNextBlock (sampledBassBuffer, midiMessageBuffer, n);
            drumKick.renderNextBlock (kickBuffer, midiMessageBuffer, n);
            drumSnare.renderNextBlock (snareBuffer, midiMessageBuffer, n);
            drumHiHat.renderNextBlock (hiHatBuffer, midiMessageBuffer, n);
            drumToms.renderNextBlock (tomsBuffer, midiMessageBuffer, n);
            drumCymbal.renderNextBlock (cymbalBuffer, midiMessageBuffer, n);

            // Raw input peak (pre anything) for telemetry.
            float rawPeak = 0.0f;

            if (hasInput)
            {
                const float* in0 = inputChannelData[0];
                const float* in1 = hasRight ? inputChannelData[1] : nullptr;

                for (int i = 0; i < n; ++i)
                {
                    rawPeak = juce::jmax (rawPeak, std::abs (in0[i]));

                    if (in1 != nullptr)
                        rawPeak = juce::jmax (rawPeak, std::abs (in1[i]));
                }

                // Raw input tap for the tuner (both hardware inputs; IN2
                // falls back to IN1 when the device only exposes one channel).
                const juce::SpinLock::ScopedTryLockType tunerScope (tunerLock);

                if (tunerScope.isLocked())
                {
                    const float* in1Or0 = in1 != nullptr ? in1 : in0;
                    auto& ring0 = tunerInput[0];
                    auto& ring1 = tunerInput[1];
                    int write = tunerWriteIndex;

                    for (int i = 0; i < n; ++i)
                    {
                        ring0[(size_t) write] = in0[i];
                        ring1[(size_t) write] = in1Or0[i];

                        if (++write >= tunerRingSize)
                            write = 0;
                    }

                    tunerWriteIndex = write;
                    tunerSamplesWritten += n;
                }
            }

            inputPeak.store (rawPeak, std::memory_order_relaxed);

            double current = playheadSeconds.load (std::memory_order_relaxed);

            if (seekPending.exchange (false, std::memory_order_acq_rel))
            {
                current = seekTarget.load (std::memory_order_relaxed);
                playheadSeconds.store (current, std::memory_order_relaxed);

                // A hard playhead jump restarts every amp filter state so
                // insert processing never carries audio across the seek.
                for (auto& amp : ampSims)
                    amp.reset();

                for (auto& fx : ampPostFx)
                    fx.reset();
            }

            current = juce::jmax (0.0, current);

            if (state == TransportState::playing)
            {
                const double timelineNow = getTimelineLengthSeconds();
                const double rangeStart = getEffectiveRangeStart (timelineNow);
                const double rangeEnd = getEffectiveRangeEnd (timelineNow);

                if (timelineNow > 0.0 && rangeEnd > rangeStart)
                {
                    if (current < rangeStart - 1.0e-9)
                    {
                        current = rangeStart;
                        playheadSeconds.store (current, std::memory_order_relaxed);
                    }
                    else if (current > rangeEnd + 1.0e-9)
                    {
                        current = rangeEnd;
                        playheadSeconds.store (current, std::memory_order_relaxed);
                    }
                }
            }

            const auto startSample = (juce::int64) std::llround (current * sr);
            metronomeStartSample = startSample;
            metronomeTransportRunning = advancing;

            // Punch-out: leave REC sample-accurately at punchOutPointSample.
            // If the boundary is at/before this block, switch to PLAY before
            // rendering; if it falls inside the block, capture only the prefix
            // and play the existing track audio for the remainder.
            int punchOutOffset = n;
            bool punchOutMidBlock = false;

            if (state == TransportState::recording)
            {
                const auto punchOut = punchOutPointSample.load (std::memory_order_relaxed);

                if (punchOut >= 0)
                {
                    if (startSample >= punchOut)
                    {
                        state = TransportState::playing;
                        transportState.store (state, std::memory_order_release);
                        punchOutPointSample.store (-1, std::memory_order_relaxed);
                        punchPreRollActive.store (false, std::memory_order_relaxed);
                        punchCaptureStarted.store (false, std::memory_order_relaxed);
                        punchOutReached.store (true, std::memory_order_release);
                    }
                    else if (startSample + n > punchOut)
                    {
                        punchOutMidBlock = true;
                        punchOutOffset = (int) (punchOut - startSample);
                    }
                }
            }

            // Punch-in pre-roll: while the transport rolls toward the punch
            // point, armed tracks keep playing their existing audio; capture
            // starts sample-accurately at the punch point.
            int captureOffset = 0;

            if (state == TransportState::recording
                && punchPreRollActive.load (std::memory_order_relaxed))
            {
                const auto punchSample = punchPointSample.load (std::memory_order_relaxed);
                const auto blockEnd = startSample + n;

                if (blockEnd <= punchSample)
                {
                    captureOffset = n;
                }
                else
                {
                    captureOffset = (int) juce::jlimit ((juce::int64) 0, (juce::int64) n,
                                                        punchSample - startSample);
                    punchPreRollActive.store (false, std::memory_order_release);
                    punchCaptureStarted.store (true, std::memory_order_release);
                }
            }

            // Track the actual captured interval for the clip created when the
            // take finishes (punch-in pre-roll and punch-out are excluded).
            const bool capturingThisBlock = state == TransportState::recording
                                            && ! punchPreRollActive.load (std::memory_order_relaxed);

            if (capturingThisBlock)
            {
                recordingCaptureStarted.store (true, std::memory_order_relaxed);
                const double captureEnd = punchOutMidBlock
                                              ? (double) (startSample + punchOutOffset) / sr
                                              : current + (double) n / sr;
                recordingCaptureEndSeconds.store (
                    juce::jmax (recordingCaptureStartSeconds.load (std::memory_order_relaxed), captureEnd),
                    std::memory_order_relaxed);
            }

            const float* srcL[numTracks];
            const float* srcR[numTracks];

            for (int t = 0; t < numTracks; ++t)
            {
                float* dstL = sourceBuffer.getWritePointer (t * 2);
                float* dstR = sourceBuffer.getWritePointer (t * 2 + 1);
                const TrackSettings& s = snapshot.tracks[t];
                const bool armed = state == TransportState::recording
                                       ? recordingArmed[(size_t) t].load (std::memory_order_relaxed)
                                       : s.armed;

                if (armed)
                {
                    int liveStart = 0;
                    int liveEnd = n;

                    if (state == TransportState::recording)
                    {
                        liveStart = captureOffset;

                        if (punchOutMidBlock)
                            liveEnd = juce::jlimit (liveStart, n, punchOutOffset);

                        // Existing top-layer audio under pre-roll, under the
                        // capture (overwritten below) and after punch-out.
                        // The captured take itself goes into its target layer
                        // (new top layer for overdub/punch; base only if the
                        // track was empty).
                        resolveTrackBlock (t, startSample, dstL, dstR, n, sr);
                    }

                    if (liveStart < liveEnd)
                    {
                        const int liveCount = liveEnd - liveStart;
                        const int source = s.inputSource;
                        bool hasLiveSignal = false;

                        if (source >= 3)
                        {
                            // Built-in virtual instruments: 3 = synth PIANO,
                            // 4 = sampled S.PIANO, 5 = sampled S.BASS, 6..10 =
                            // GM drum kits (KICK, SNARE, HI-HAT, TOMS, CYMBAL).
                            // Always available even when the audio device has no
                            // hardware input channels at all.
                            const juce::AudioBuffer<float>* instrumentBuffer = &synthBuffer;

                            switch (source)
                            {
                                case 4: instrumentBuffer = &sampledPianoBuffer; break;
                                case 5: instrumentBuffer = &sampledBassBuffer; break;
                                case 6: instrumentBuffer = &kickBuffer; break;
                                case 7: instrumentBuffer = &snareBuffer; break;
                                case 8: instrumentBuffer = &hiHatBuffer; break;
                                case 9: instrumentBuffer = &tomsBuffer; break;
                                case 10: instrumentBuffer = &cymbalBuffer; break;
                                default: break;
                            }

                            const float* instL = instrumentBuffer->getReadPointer (0);
                            const float* instR = instrumentBuffer->getReadPointer (1);

                            for (int i = liveStart; i < liveEnd; ++i)
                            {
                                dstL[i] = instL[i];
                                dstR[i] = instR[i];
                            }

                            hasLiveSignal = true;
                        }
                        else if (hasInput)
                        {
                            const float* in0 = inputChannelData[0];
                            const float* in1 = hasRight ? inputChannelData[1] : in0;

                            for (int i = liveStart; i < liveEnd; ++i)
                            {
                                if (source == 0)
                                {
                                    const float v = in0[i];
                                    dstL[i] = v;
                                    dstR[i] = v;
                                }
                                else if (source == 1)
                                {
                                    const float v = in1[i];
                                    dstL[i] = v;
                                    dstR[i] = v;
                                }
                                else
                                {
                                    dstL[i] = in0[i];
                                    dstR[i] = in1[i];
                                }
                            }

                            hasLiveSignal = true;
                        }

                        if (hasLiveSignal)
                        {
                            // Raw capture: what is written to the target layer
                            // WAV is the bare input, before trim/EQ/comp. During
                            // pre-roll nothing is written until the punch point;
                            // after punch-out nothing is written.
                            if (state == TransportState::recording)
                            {
                                const int targetLayer =
                                    recordingTargetLayer[(size_t) t].load (std::memory_order_relaxed);
                                const int written = writeLayerBlock (t, targetLayer,
                                                                     startSample + liveStart,
                                                                     dstL + liveStart,
                                                                     dstR + liveStart,
                                                                     liveCount);

                                if (written < liveCount)
                                    recordingOverflow.store (true, std::memory_order_relaxed);
                            }
                        }
                        else
                        {
                            juce::FloatVectorOperations::clear (dstL + liveStart, liveCount);
                            juce::FloatVectorOperations::clear (dstR + liveStart, liveCount);
                        }

                        // MONITOR gates only the live-input portion; the raw
                        // capture above already happened and pre-roll/tail
                        // audio from the existing layers is never gated.
                        if (! monitorOn)
                        {
                            juce::FloatVectorOperations::clear (dstL + liveStart, liveCount);
                            juce::FloatVectorOperations::clear (dstR + liveStart, liveCount);
                        }
                    }
                }
                else if (advancing)
                {
                    resolveTrackBlock (t, startSample, dstL, dstR, n, sr);
                }
                else
                {
                    juce::FloatVectorOperations::clear (dstL, n);
                    juce::FloatVectorOperations::clear (dstR, n);
                }

                // AMP insert processing runs after the raw capture above:
                // dstL/dstR (monitoring or raw track playback) are processed
                // in place for the output/channel strip while the RAM layer
                // and WAV keep the dry signal. The amp insert is independent
                // of the channel source (hardware, synth or sampled). BYPASS
                // skips only the amp + cabinet; the post-amp chorus/delay
                // still process the signal.
                if (s.ampInsert && ! snapshot.bypass && (armed || advancing))
                {
                    if (s.ampBypass)
                    {
                        ampSims[(size_t) t].reset();
                    }
                    else
                    {
                        ampSims[(size_t) t].processStereoSum (
                            s.ampModel, true,
                            s.ampGain, s.ampBass, s.ampMid, s.ampTreble,
                            s.ampPresence, s.ampMaster,
                            dstL, dstR, dstL, dstR,
                            ampMonoBuffer.getWritePointer (0), n);
                    }

                    // Small chorus + delay after the amp (monitor/playback
                    // only; the raw capture above was written dry). These keep
                    // running whether or not the amp/cabinet is bypassed.
                    ampPostFx[(size_t) t].process (
                        ampPostFxSettingsFor (s, parameters.metronomeBpm.load (std::memory_order_relaxed)),
                        dstL, dstR, n);
                }
                else
                {
                    // Idle tracks restart the amp filters next time so no
                    // processed tail leaks after STOP/PAUSE.
                    ampSims[(size_t) t].reset();
                    ampPostFx[(size_t) t].reset();
                }

                srcL[t] = dstL;
                srcR[t] = dstR;
            }

            if (punchOutMidBlock)
            {
                state = TransportState::playing;
                transportState.store (state, std::memory_order_release);
                punchOutPointSample.store (-1, std::memory_order_relaxed);
                punchPreRollActive.store (false, std::memory_order_relaxed);
                punchCaptureStarted.store (false, std::memory_order_relaxed);
                punchOutReached.store (true, std::memory_order_release);
            }

            mixProcessor.processBlock (snapshot, srcL, srcR, outL, outR, n);

            // Short fade-in when playback/recording starts.
            if (advancing && fadeRequested.exchange (false, std::memory_order_acq_rel))
            {
                fadeTotal = juce::jmax (1, (int) std::lround (0.005 * sr));
                fadeRemaining = fadeTotal;
            }

            if (fadeRemaining > 0)
            {
                for (int i = 0; i < n && fadeRemaining > 0; ++i)
                {
                    const float g = (float) (fadeTotal - fadeRemaining + 1) / (float) fadeTotal;
                    outL[i] *= g;
                    outR[i] *= g;
                    --fadeRemaining;
                }
            }

            // Short fade-out toward the end of the audible range (IN/OUT trim
            // or timeline end) so stopping at OUT never clicks.
            if (state == TransportState::playing)
            {
                constexpr double fadeOutSeconds = 0.005;
                const double timelineNow = getTimelineLengthSeconds();
                const double rangeEnd = getEffectiveRangeEnd (timelineNow);

                if (timelineNow > 0.0 && rangeEnd - current < (double) n / sr)
                {
                    for (int i = 0; i < n; ++i)
                    {
                        const double remaining = rangeEnd - (current + (double) i / sr);

                        if (remaining >= fadeOutSeconds)
                            continue;

                        const float g = (float) juce::jlimit (0.0, 1.0, remaining / fadeOutSeconds);
                        outL[i] *= g;
                        outR[i] *= g;
                    }
                }
            }

            if (advancing)
            {
                double next = current + (double) n / sr;

                if (state == TransportState::playing)
                {
                    const double timeline = getTimelineLengthSeconds();
                    const double rangeEnd = getEffectiveRangeEnd (timeline);

                    if (timeline > 0.0 && next >= rangeEnd - 1.0e-9)
                    {
                        next = rangeEnd;
                        transportState.store (TransportState::stopped, std::memory_order_release);
                        autoStopped.store (true, std::memory_order_release);
                        fadeRemaining = 0;
                    }
                }

                playheadSeconds.store (next, std::memory_order_relaxed);
            }
            else if (state == TransportState::stopped || state == TransportState::paused)
            {
                fadeRemaining = 0;
            }

            // While scrubbing (REW/FFW held during PLAY) fade the playback
            // smoothly to silence; each hard playhead jump is then inaudible,
            // and releasing the key fades back in at the final position.
            const bool scrubSilenced = state == TransportState::playing
                                       && scrubMuteRequested.load (std::memory_order_relaxed);
            scrubGainStart = scrubFadeGain;
            scrubGainTarget = scrubSilenced ? 0.0f : 1.0f;
            scrubGainStep = 1.0f / juce::jmax (1.0f, 0.006f * (float) sr);

            for (int i = 0; i < n; ++i)
            {
                if (scrubFadeGain < scrubGainTarget)
                    scrubFadeGain = juce::jmin (scrubGainTarget, scrubFadeGain + scrubGainStep);
                else if (scrubFadeGain > scrubGainTarget)
                    scrubFadeGain = juce::jmax (scrubGainTarget, scrubFadeGain - scrubGainStep);

                outL[i] *= scrubFadeGain;
                outR[i] *= scrubFadeGain;

                peakL = juce::jmax (peakL, std::abs (outL[i]));
                peakR = juce::jmax (peakR, std::abs (outR[i]));
            }
        }
    }

    // The metronome is scheduled from the timeline playhead and mixed after the
    // limiter together with the transport clicks: it is never written to the
    // track WAVs, included in the meters or in the exported mix. It passes
    // through the same scrub fade as the playback so REW/FFW searches are
    // completely silent while held.
    auto* metL = metronomeBuffer.getWritePointer (0);
    auto* metR = metronomeBuffer.getWritePointer (1);
    juce::FloatVectorOperations::clear (metL, n);
    juce::FloatVectorOperations::clear (metR, n);

    metronome.process (metL, metR, n, metronomeStartSample, metronomeTransportRunning,
                       parameters.metronomeEnabled.load (std::memory_order_relaxed),
                       parameters.metronomeBpm.load (std::memory_order_relaxed),
                       parameters.metronomeVolume.load (std::memory_order_relaxed));

    {
        float g = scrubGainStart;

        for (int i = 0; i < n; ++i)
        {
            if (scrubGainStep > 0.0f)
            {
                if (g < scrubGainTarget)
                    g = juce::jmin (scrubGainTarget, g + scrubGainStep);
                else if (g > scrubGainTarget)
                    g = juce::jmax (scrubGainTarget, g - scrubGainStep);
            }

            outL[i] = juce::jlimit (-1.0f, 1.0f, outL[i] + metL[i] * g);
            outR[i] = juce::jlimit (-1.0f, 1.0f, outR[i] + metR[i] * g);
        }
    }

    // Click sounds are mixed after the chain (never recorded or exported) and
    // stay audible during REW/FFW as tactile transport feedback.
    mixTransportSounds (outL, outR, n, sr);

    // MONITOR OUT: live output/monitoring attenuator applied only to what
    // reaches the audio device (after the limiter, metronome and transport
    // clicks). Its gain is capped at unity (never boosts) and the final clamp
    // uses the same -0.1 dBFS ceiling as the master limiter, so it cannot clip
    // the sound card output. Raw track WAVs and exported mixes are never hit.
    {
        const float outputCeiling = juce::Decibels::decibelsToGain (MixProcessor::limiterCeilingDb);
        monitorOutGain.setTargetValue (
            monitorOutGainForValue (parameters.masterMonitorOut.load (std::memory_order_relaxed)));

        for (int i = 0; i < n; ++i)
        {
            const float gain = monitorOutGain.getNextValue();
            outL[i] = juce::jlimit (-outputCeiling, outputCeiling, outL[i] * gain);
            outR[i] = juce::jlimit (-outputCeiling, outputCeiling, outR[i] * gain);
        }
    }

    const float heldLeft = masterPeakLeft.load (std::memory_order_relaxed) * 0.90f;
    const float heldRight = masterPeakRight.load (std::memory_order_relaxed) * 0.90f;
    masterPeakLeft.store (juce::jmax (peakL, heldLeft), std::memory_order_relaxed);
    masterPeakRight.store (juce::jmax (peakR, heldRight), std::memory_order_relaxed);

    if (numOutputChannels == 1 && outputChannelData[0] != nullptr)
    {
        auto* out = outputChannelData[0];

        for (int i = 0; i < n; ++i)
            out[i] = (outL[i] + outR[i]) * 0.5f;
    }
    else
    {
        for (int channel = 0; channel < numOutputChannels; ++channel)
        {
            if (outputChannelData[channel] == nullptr)
                continue;

            const auto* source = (channel % 2 == 0) ? outL : outR;
            juce::FloatVectorOperations::copy (outputChannelData[channel], source, n);
        }
    }
}

// ---------------------------------------------------------------------------
// Tracks
// ---------------------------------------------------------------------------

juce::String AudioEngine::baseFileNameForSlot (int track) const
{
    const int t = juce::jlimit (0, numTracks - 1, track);
    const auto& stored = baseFileNames[(size_t) t];
    return stored.isNotEmpty() ? stored : ("Pista " + juce::String (t + 1) + ".wav");
}

void AudioEngine::setTrackBaseFileName (int track, const juce::String& fileName)
{
    if (track < 0 || track >= numTracks)
        return;

    const juce::SpinLock::ScopedLockType lock (structuralLock);
    const auto clean = juce::File (fileName).getFileName();
    baseFileNames[(size_t) track] = clean.isNotEmpty()
                                        ? clean
                                        : ("Pista " + juce::String (track + 1) + ".wav");
}

juce::String AudioEngine::getTrackBaseFileName (int track) const
{
    if (track < 0 || track >= numTracks)
        return {};

    const juce::SpinLock::ScopedLockType lock (structuralLock);
    return baseFileNameForSlot (track);
}

void AudioEngine::swapTrackSlotsLocked (int a, int b)
{
    if (a == b || a < 0 || a >= numTracks || b < 0 || b >= numTracks)
        return;

    const auto nameA = baseFileNameForSlot (a);
    const auto nameB = baseFileNameForSlot (b);

    tracks[(size_t) a].swapWith (tracks[(size_t) b]);
    extraLayers[(size_t) a].swap (extraLayers[(size_t) b]);
    trackClips[(size_t) a].swap (trackClips[(size_t) b]);
    baseFileNames[(size_t) a] = nameB;
    baseFileNames[(size_t) b] = nameA;

    ampSims[(size_t) a].reset();
    ampSims[(size_t) b].reset();
    ampPostFx[(size_t) a].reset();
    ampPostFx[(size_t) b].reset();
}

void AudioEngine::swapTrackSlots (int a, int b)
{
    if (a == b || a < 0 || a >= numTracks || b < 0 || b >= numTracks)
        return;

    const juce::SpinLock::ScopedLockType lock (structuralLock);
    swapTrackSlotsLocked (a, b);
}

bool AudioEngine::reorderTracksByBaseFiles (const std::array<juce::String, numTracks>& desiredBaseFiles)
{
    const juce::SpinLock::ScopedLockType lock (structuralLock);

    std::array<juce::String, numTracks> desired;

    for (int t = 0; t < numTracks; ++t)
    {
        const auto clean = juce::File (desiredBaseFiles[(size_t) t]).getFileName();
        desired[(size_t) t] = clean.isNotEmpty()
                                  ? clean
                                  : ("Pista " + juce::String (t + 1) + ".wav");
    }

    // Validate the permutation first so a mismatch never leaves the engine
    // partially reordered.
    std::array<bool, numTracks> used {};

    for (int t = 0; t < numTracks; ++t)
    {
        int found = -1;

        for (int s = 0; s < numTracks; ++s)
        {
            if (! used[(size_t) s] && baseFileNameForSlot (s) == desired[(size_t) t])
            {
                found = s;
                break;
            }
        }

        if (found < 0)
            return false;

        used[(size_t) found] = true;
    }

    for (int t = 0; t < numTracks; ++t)
    {
        if (baseFileNameForSlot (t) == desired[(size_t) t])
            continue;

        for (int s = t + 1; s < numTracks; ++s)
        {
            if (baseFileNameForSlot (s) == desired[(size_t) t])
            {
                swapTrackSlotsLocked (t, s);
                break;
            }
        }
    }

    return true;
}

juce::File AudioEngine::wavFileForTrack (int track) const
{
    return projectFolder.getChildFile (baseFileNameForSlot (track));
}

juce::File AudioEngine::wavFileForLayer (int track, int layer) const
{
    if (layer <= 0)
        return wavFileForTrack (track);

    if (track >= 0 && track < numTracks)
    {
        for (const auto& extra : extraLayers[(size_t) track])
        {
            if (extra.index == layer)
            {
                return projectFolder.getChildFile (extra.fileName.isNotEmpty()
                                                        ? extra.fileName
                                                        : defaultLayerFileNameForBase (baseFileNameForSlot (track), layer));
            }
        }
    }

    return projectFolder.getChildFile (defaultLayerFileNameForBase (baseFileNameForSlot (track), layer));
}

std::vector<TrackLayerInfo> AudioEngine::getTrackLayers (int track) const
{
    std::vector<TrackLayerInfo> result;

    if (track < 0 || track >= numTracks)
        return result;

    const double sr = sampleRate.load (std::memory_order_relaxed) > 1000.0
                          ? sampleRate.load (std::memory_order_relaxed)
                          : 48000.0;

    for (const auto& extra : extraLayers[(size_t) track])
    {
        TrackLayerInfo info;
        info.index = extra.index;
        info.file = extra.fileName.isNotEmpty()
                        ? extra.fileName
                        : defaultLayerFileNameForBase (baseFileNameForSlot (track), extra.index);
        info.offsetSeconds = (double) extra.offsetSamples / sr;
        result.push_back (info);
    }

    std::sort (result.begin(), result.end(),
               [] (const TrackLayerInfo& a, const TrackLayerInfo& b)
               {
                   return a.index < b.index;
               });

    return result;
}

void AudioEngine::clearTrack (int track)
{
    if (track < 0 || track >= numTracks)
        return;

    TrackAudio old;
    std::vector<ExtraLayer> oldLayers;

    {
        const juce::SpinLock::ScopedLockType lock (structuralLock);
        tracks[(size_t) track].swapWith (old);
        oldLayers.swap (extraLayers[(size_t) track]);
    }
}

bool AudioEngine::loadTrack (int track, const juce::File& wavFile, juce::String& error)
{
    if (track < 0 || track >= numTracks)
        return false;

    if (getTransportState() == TransportState::recording)
    {
        error = "Stop recording before importing audio";
        return false;
    }

    TrackAudio loaded;

    if (! loaded.loadWav (wavFile, getSampleRate(), error))
        return false;

    std::vector<ExtraLayer> oldLayers;

    {
        const juce::SpinLock::ScopedLockType lock (structuralLock);
        loaded.swapWith (tracks[(size_t) track]);
        oldLayers.swap (extraLayers[(size_t) track]);
    }

    return true;
}

bool AudioEngine::loadTrackLayer (int track, int layerIndex, const juce::File& wavFile,
                                  double offsetSeconds, juce::String& error)
{
    if (track < 0 || track >= numTracks || layerIndex <= 0)
        return false;

    if (getTransportState() == TransportState::recording)
    {
        error = "Stop recording before loading audio layers";
        return false;
    }

    const double sr = getSampleRate() > 1000.0 ? getSampleRate() : 48000.0;
    auto audio = std::make_unique<TrackAudio>();
    audio->setSampleRate (sr);
    bool ok = true;

    if (wavFile.existsAsFile())
    {
        juce::String loadError;

        if (! audio->loadWav (wavFile, sr, loadError))
        {
            ok = false;
            error = loadError.isNotEmpty() ? loadError
                                           : ("Could not read " + wavFile.getFileName());
            audio->clear();
            audio->setSampleRate (sr);
        }
    }

    ExtraLayer layer;
    layer.index = layerIndex;
    layer.offsetSamples = (juce::int64) std::llround (juce::jmax (0.0, offsetSeconds) * sr);
    layer.fileName = wavFile.getFileName().isNotEmpty()
                         ? wavFile.getFileName()
                         : defaultLayerFileNameForBase (baseFileNameForSlot (track), layerIndex);
    layer.audio = std::move (audio);

    {
        const juce::SpinLock::ScopedLockType lock (structuralLock);
        auto& layers = extraLayers[(size_t) track];
        layers.erase (std::remove_if (layers.begin(), layers.end(),
                                      [layerIndex] (const ExtraLayer& l)
                                      {
                                          return l.index == layerIndex;
                                      }),
                      layers.end());
        layers.push_back (std::move (layer));
        std::sort (layers.begin(), layers.end(),
                   [] (const ExtraLayer& a, const ExtraLayer& b)
                   {
                       return a.index < b.index;
                   });
    }

    return ok;
}

void AudioEngine::readTrackBlock (int track, juce::int64 startSample, float* dstL, float* dstR, int numSamples)
{
    if (track < 0 || track >= numTracks)
        return;

    const double sr = sampleRate.load (std::memory_order_relaxed) > 1000.0
                          ? sampleRate.load (std::memory_order_relaxed)
                          : 48000.0;
    const juce::SpinLock::ScopedLockType lock (structuralLock);
    resolveTrackBlock (track, startSample, dstL, dstR, numSamples, sr);
}

void AudioEngine::readTracksBlock (juce::int64 startSample, float* const* dstL, float* const* dstR, int numSamples)
{
    const double sr = sampleRate.load (std::memory_order_relaxed) > 1000.0
                          ? sampleRate.load (std::memory_order_relaxed)
                          : 48000.0;
    const juce::SpinLock::ScopedLockType lock (structuralLock);

    for (int t = 0; t < numTracks; ++t)
    {
        if (dstL[t] != nullptr && dstR[t] != nullptr)
            resolveTrackBlock (t, startSample, dstL[t], dstR[t], numSamples, sr);
    }
}

void AudioEngine::computeTrackPeaks (int track, int numBins, double timelineSeconds,
                                     std::vector<float>& outPeaks) const
{
    outPeaks.assign ((size_t) juce::jmax (1, numBins), 0.0f);

    if (track < 0 || track >= numTracks || numBins <= 0 || timelineSeconds <= 0.0)
        return;

    const double sr = sampleRate.load (std::memory_order_relaxed);
    const double duration = getTrackDurationSeconds (track);

    if (sr <= 1000.0 || duration <= 0.0)
        return;

    // Deliberately lock-free: while playing the callback only reads the chunks
    // and this is never called during recording, so refreshing the waveform
    // overview can never make the audio thread miss a block.
    const auto& clips = trackClips[(size_t) track];
    const int maxLayer = getMaxLayerIndex (track);
    std::vector<std::pair<juce::int64, juce::int64>> remaining;
    std::vector<std::pair<juce::int64, juce::int64>> pieces;
    std::vector<std::pair<juce::int64, juce::int64>> nextPieces;

    for (int bin = 0; bin < numBins; ++bin)
    {
        const double binStart = timelineSeconds * (double) bin / (double) numBins;

        if (binStart >= duration)
            break;

        const double binEnd = timelineSeconds * (double) (bin + 1) / (double) numBins;
        const auto start = (juce::int64) std::llround (binStart * sr);
        const auto end = (juce::int64) std::llround (juce::jmin (binEnd, duration) * sr);

        if (end <= start)
            continue;

        float peak = 0.0f;
        remaining.clear();
        remaining.emplace_back (start, end);

        // Resolve the top layer per sub-interval like resolveTrackBlock
        // (waveform peaks ignore the short punch-layer edge crossfade).
        for (int layer = maxLayer; layer >= 0 && ! remaining.empty(); --layer)
        {
            const TrackAudio* audio = getLayerAudioPtr (track, layer);
            const auto offset = getLayerOffsetSamples (track, layer);
            pieces = remaining;

            for (const auto& clip : clips)
            {
                if (clip.layer != layer || clip.endSeconds <= clip.startSeconds)
                    continue;

                const auto clipStart = (juce::int64) std::llround (clip.startSeconds * sr);
                const auto clipEnd = (juce::int64) std::llround (clip.endSeconds * sr);

                if (clipEnd <= clipStart)
                    continue;

                nextPieces.clear();

                for (const auto& span : pieces)
                {
                    const auto a = span.first;
                    const auto b = span.second;

                    if (clipEnd <= a || clipStart >= b)
                    {
                        nextPieces.push_back (span);
                        continue;
                    }

                    if (a < clipStart)
                        nextPieces.emplace_back (a, clipStart);

                    const auto ov0 = juce::jmax (a, clipStart);
                    const auto ov1 = juce::jmin (b, clipEnd);

                    if (ov1 > ov0 && audio != nullptr)
                    {
                        const auto sourceStartSample = (juce::int64) std::llround (clip.sourceStartSeconds * sr);
                        const auto sourceOv0 = sourceStartSample + (ov0 - clipStart) - offset;
                        const auto sourceOv1 = sourceStartSample + (ov1 - clipStart) - offset;
                        const float clipGain = clipGainLinearForDb (clip.gainDb);
                        peak = juce::jmax (peak, audio->peakInRange (sourceOv0, sourceOv1, 384) * clipGain);
                    }

                    if (b > clipEnd)
                        nextPieces.emplace_back (clipEnd, b);
                }

                pieces.swap (nextPieces);
            }

            remaining.swap (pieces);
        }

        outPeaks[(size_t) bin] = juce::jlimit (0.0f, 1.0f, peak);
    }
}

// ---------------------------------------------------------------------------
// Saving recorded tracks
// ---------------------------------------------------------------------------

bool AudioEngine::saveTrackLayerToFile (int track, int layer, const juce::File& destination,
                                        juce::String& error) const
{
    const TrackAudio* audio = getLayerAudioPtr (track, layer);

    if (audio == nullptr)
    {
        error = "Track " + juce::String (track + 1) + " layer " + juce::String (layer)
                + " is unavailable";
        return false;
    }

    const auto length = audio->getLengthSamples();
    const double sr = audio->getSampleRate() > 1000.0 ? audio->getSampleRate() : 48000.0;

    if (length <= 0)
    {
        error = "Track " + juce::String (track + 1)
                + (layer > 0 ? (" layer " + juce::String (layer)) : juce::String())
                + " has no audio to save";
        return false;
    }

    destination.getParentDirectory().createDirectory();

    auto temp = destination.getSiblingFile (destination.getFileName() + ".tmp");
    temp.deleteFile();

    auto fileStream = std::make_unique<juce::FileOutputStream> (temp);

    if (! fileStream->openedOk())
    {
        error = "Could not create: " + destination.getFileName();
        return false;
    }

    std::unique_ptr<juce::OutputStream> stream = std::move (fileStream);

    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}
                             .withSampleRate (sr)
                             .withNumChannels (2)
                             .withBitsPerSample (24);

    auto writer = wav.createWriterFor (stream, options);

    if (writer == nullptr)
    {
        error = "Could not create WAV: " + destination.getFileName();
        return false;
    }

    constexpr int writeChunk = 8192;
    juce::AudioBuffer<float> buffer (2, writeChunk);
    bool ok = true;

    for (juce::int64 position = 0; position < length; position += writeChunk)
    {
        const int count = (int) juce::jmin ((juce::int64) writeChunk, length - position);

        {
            const juce::SpinLock::ScopedLockType lock (structuralLock);
            audio->readBlock (position, buffer.getWritePointer (0), buffer.getWritePointer (1), count);
        }

        if (! writer->writeFromAudioSampleBuffer (buffer, 0, count))
        {
            ok = false;
            error = "Failed to write: " + destination.getFileName();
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

    // Never lose the previous take: before replacing an existing track file,
    // keep a copy of it in "<project>/Backups". If the copy fails the old WAV
    // is left untouched.
    if (destination.existsAsFile() && destination.getSize() > 0)
    {
        if (ProjectState::copyToBackups (destination, destination.getParentDirectory(), "anterior")
                == juce::File())
        {
            temp.deleteFile();
            error = "Could not back up " + destination.getFileName() + " (nothing was changed)";
            return false;
        }
    }

    if (destination.existsAsFile())
        destination.deleteFile();

    if (! temp.moveFileTo (destination))
    {
        error = "Could not finalize: " + destination.getFileName();
        temp.deleteFile();
        return false;
    }

    return true;
}

bool AudioEngine::removeTrackLayerFile (const juce::File& destination,
                                        juce::String& error) const
{
    if (! destination.existsAsFile() || destination.getSize() <= 0)
    {
        if (destination.existsAsFile())
            destination.deleteFile();

        return ! destination.existsAsFile();
    }

    // Keep the file recoverable in Backups before removing it from the project.
    if (ProjectState::copyToBackups (destination, destination.getParentDirectory(), "anterior")
        == juce::File())
    {
        error = "Could not back up " + destination.getFileName() + " (nothing was removed)";
        return false;
    }

    if (! destination.deleteFile())
    {
        error = "Could not remove " + destination.getFileName();
        return false;
    }

    return true;
}

void AudioEngine::joinFinishedSaveThread()
{
    if (saveThread != nullptr)
    {
        saveThread->stopThread (2000);
        saveThread.reset();
    }

    saveTrackList.clear();
    saveDone.store (false, std::memory_order_relaxed);
    savingActive.store (false, std::memory_order_release);
}

void AudioEngine::beginSaveOfArmedTracks()
{
    std::vector<SaveTarget> targets;

    for (int t = 0; t < numTracks; ++t)
    {
        if (! recordingArmed[(size_t) t].load (std::memory_order_relaxed))
            continue;

        const int layer = recordingTargetLayer[(size_t) t].load (std::memory_order_relaxed);
        targets.push_back ({ t, layer, wavFileForLayer (t, layer) });
    }

    beginSaveTargets (targets);
}

void AudioEngine::beginSaveTracks (const std::vector<int>& list)
{
    std::vector<SaveTarget> targets;

    for (int track : list)
        targets.push_back ({ track, 0, wavFileForLayer (track, 0) });

    beginSaveTargets (targets);
}

void AudioEngine::beginSaveTargets (const std::vector<SaveTarget>& targets)
{
    joinFinishedSaveThread();

    if (targets.empty())
        return;

    saveTrackList.clear();

    for (const auto& target : targets)
        saveTrackList.push_back (target.track);

    saveFolder = projectFolder;
    saveErrorMessage.clear();
    saveOk.store (true, std::memory_order_relaxed);
    saveDone.store (false, std::memory_order_relaxed);
    savingActive.store (true, std::memory_order_release);

    saveThread = std::make_unique<SaveThread> (*this, targets);
    saveThread->startThread (juce::Thread::Priority::normal);
}

bool AudioEngine::waitForSaveToFinish (int milliseconds)
{
    const double deadline = juce::Time::getMillisecondCounterHiRes() + (double) milliseconds;

    while (savingActive.load (std::memory_order_acquire) || (saveThread != nullptr && ! saveDone.load (std::memory_order_acquire)))
    {
        if (juce::Time::getMillisecondCounterHiRes() >= deadline)
            return false;

        juce::Thread::sleep (2);
    }

    return true;
}

bool AudioEngine::consumeSaveFinished (juce::String& message, std::vector<int>& savedTracks)
{
    savedTracks.clear();

    if (saveThread == nullptr || ! saveDone.load (std::memory_order_acquire))
        return false;

    saveThread->stopThread (2000);
    saveThread.reset();
    savingActive.store (false, std::memory_order_release);

    savedTracks = saveTrackList;
    message = saveOk.load (std::memory_order_relaxed) ? juce::String() : saveErrorMessage;
    saveTrackList.clear();
    saveDone.store (false, std::memory_order_relaxed);
    return true;
}

int AudioEngine::copyLatestTunerInput (int inputIndex, float* destination, int maxSamples,
                                       juce::int64& sequence) const noexcept
{
    sequence = 0;

    if (destination == nullptr || maxSamples <= 0)
        return 0;

    const int channel = juce::jlimit (0, 1, inputIndex);
    const juce::SpinLock::ScopedLockType lock (tunerLock);
    sequence = tunerSamplesWritten;

    if (tunerSamplesWritten <= 0)
        return 0;

    const int available = (int) juce::jmin ((juce::int64) tunerRingSize,
                                             juce::jmin ((juce::int64) maxSamples,
                                                         tunerSamplesWritten));
    const auto& ring = tunerInput[(size_t) channel];
    int read = tunerWriteIndex - available;

    if (read < 0)
        read += tunerRingSize;

    for (int i = 0; i < available; ++i)
    {
        destination[i] = ring[(size_t) read];

        if (++read >= tunerRingSize)
            read = 0;
    }

    return available;
}

} // namespace tr256
