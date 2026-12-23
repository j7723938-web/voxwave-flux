#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets/PresetLibrary.h"

#include "load_save.h"
#include "sound_engine.h"
#include "sample_source.h"
#include "wavetable_creator.h"
#include "wavetable_group.h"
#include "wavetable.h"

FluxProcessor::FluxProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    // One host parameter per engine control, as in Vital's plugin
    const int numParams = vital::Parameters::getNumParameters();
    for (int i = 0; i < numParams; ++i)
    {
        const auto* d = vital::Parameters::getDetails (i);
        if (controls_.count (d->name) == 0)
            continue;

        auto* bridge = new ValueBridge (d->name, controls_[d->name]);
        bridge->setListener (this);
        bridgeLookup[d->name] = bridge;
        addParameter (bridge);
    }

    bypassParameter = bridgeLookup["bypass"];
    loadDefaultPreset();
}

FluxProcessor::~FluxProcessor()
{
    midi_manager_ = nullptr;
    keyboard_state_ = nullptr;
}

void FluxProcessor::loadDefaultPreset()
{
    juce::String error;

    for (const auto& entry : flux::PresetLibrary::factoryPresets())
        if (entry.name == "Init")
            if (flux::PresetLibrary::loadEntry (*this, entry, error))
                return;

    // Engine defaults
    meta = {};
    stateVersion++;
}

//==============================================================================
void FluxProcessor::beginChangeGesture (const std::string& name)
{
    if (auto it = bridgeLookup.find (name); it != bridgeLookup.end())
        it->second->beginChangeGesture();
}

void FluxProcessor::endChangeGesture (const std::string& name)
{
    if (auto it = bridgeLookup.find (name); it != bridgeLookup.end())
        it->second->endChangeGesture();
}

void FluxProcessor::setValueNotifyHost (const std::string& name, vital::mono_float value)
{
    if (auto it = bridgeLookup.find (name); it != bridgeLookup.end())
        it->second->setValueNotifyHost (it->second->convertToPluginValue (value));
}

void FluxProcessor::parameterChanged (std::string name, vital::mono_float value)
{
    valueChangedExternal (name, value);
}

float FluxProcessor::getControlValue (const std::string& name)
{
    const auto it = controls_.find (name);
    return it != controls_.end() ? it->second->value() : 0.0f;
}

void FluxProcessor::setControlFromUi (const std::string& name, float value)
{
    if (controls_.count (name) == 0)
        return;

    const auto& d = vital::Parameters::getDetails (name);
    value = juce::jlimit (d.min, d.max, value);
    if (d.value_scale == vital::ValueDetails::kIndexed)
        value = std::round (value);

    valueChangedInternal (name, value);
}

//==============================================================================
bool FluxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void FluxProcessor::prepareToPlay (double sampleRate, int)
{
    engine_->setSampleRate ((int) sampleRate);
    engine_->updateAllModulationSwitches();
    midi_manager_->setSampleRate (sampleRate);
}

void FluxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // No locks here: controls are plain values, modulation changes come through
    // SynthBase's lock-free queue (processModulationChanges).
    juce::ScopedNoDenormals noDenormals;
    const auto start = juce::Time::getHighResolutionTicks();

    if (bypassParameter != nullptr && bypassParameter->getValue() >= 0.5f)
    {
        buffer.clear();
        return;
    }

    const int totalSamples = buffer.getNumSamples();
    const int numChannels = getTotalNumOutputChannels();

    if (auto* playHead = getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            if (const auto bpm = position->getBpm())
            {
                engine_->setBpm ((float) *bpm);

                if (position->getIsPlaying())
                    if (const auto ppq = position->getPpqPosition())
                        lastSecondsTime = *ppq / (*bpm / 60.0);
            }
        }
    }

    processModulationChanges();
    if (totalSamples > 0)
        processKeyboardEvents (midi, totalSamples);

    const double sampleTime = 1.0 / AudioProcessor::getSampleRate();
    for (int offset = 0; offset < totalSamples;)
    {
        const int numSamples = std::min (totalSamples - offset, vital::kMaxBufferSize);

        engine_->correctToTime (lastSecondsTime);
        processMidi (midi, offset, offset + numSamples);
        processAudio (&buffer, numChannels, numSamples, offset);

        lastSecondsTime += numSamples * sampleTime;
        offset += numSamples;
    }

    // Load meter for the status bar (relaxed atomic, no allocation)
    if (totalSamples > 0)
    {
        const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - start);
        const double budget = totalSamples / AudioProcessor::getSampleRate();
        const auto load = (float) (used / budget);
        cpuLoad.store (cpuLoad.load (std::memory_order_relaxed) * 0.95f + load * 0.05f, std::memory_order_relaxed);
    }
}

//==============================================================================
std::vector<std::string> FluxProcessor::getModulationSourceNames()
{
    std::vector<std::string> names;
    for (auto& s : engine_->getModulationSources())
        names.push_back (s.first);
    return names;
}

std::vector<std::string> FluxProcessor::getModulationDestinationNames()
{
    std::set<std::string> names;
    for (auto& d : engine_->getMonoModulationDestinations())
        names.insert (d.first);
    for (auto& d : engine_->getPolyModulationDestinations())
        names.insert (d.first);
    return { names.begin(), names.end() };
}

void FluxProcessor::setOscillatorWavetable (int osc, const json& wavetableJson)
{
    auto* creator = getWavetableCreator (osc);
    if (creator == nullptr)
        return;

    // Same as a preset load: the audio callback pauses while the table is swapped.
    pauseProcessing (true);
    creator->jsonToState (wavetableJson);
    creator->render();
    pauseProcessing (false);
}

void FluxProcessor::renderOscillatorWavetable (int osc)
{
    auto* creator = getWavetableCreator (osc);
    if (creator == nullptr)
        return;

    // Same frame count: the frames are rewritten in place, the audio keeps
    // running (as in Vital's editor). A new frame count reallocates the table,
    // so the audio callback pauses for that one render.
    int lastFrame = 0;
    for (int i = 0; i < creator->numGroups(); ++i)
        lastFrame = juce::jmax (lastFrame, creator->getGroup (i)->getLastKeyframePosition());
    auto* table = getWavetable (osc);
    const bool resize = table == nullptr || table->numFrames() != lastFrame + 1;

    if (resize)
        pauseProcessing (true);
    creator->render();
    if (resize)
        pauseProcessing (false);
}

bool FluxProcessor::loadSampleFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Could not read " + file.getFileName();
        return false;
    }
    // The engine keeps samples up to ~10 s
    const int length = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 10.0));
    if (length <= 0)
    {
        error = file.getFileName() + " is empty";
        return false;
    }
    juce::AudioBuffer<float> audio ((int) juce::jmin (2u, reader->numChannels), length);
    reader->read (&audio, 0, length, 0, true, audio.getNumChannels() > 1);

    auto* sample = getSample();
    if (sample == nullptr)
        return false;
    pauseProcessing (true);
    if (audio.getNumChannels() > 1)
        sample->loadSample (audio.getReadPointer (0), audio.getReadPointer (1), length, (int) reader->sampleRate);
    else
        sample->loadSample (audio.getReadPointer (0), length, (int) reader->sampleRate);
    sample->setName (file.getFileNameWithoutExtension().toStdString());
    pauseProcessing (false);
    return true;
}

//==============================================================================
json FluxProcessor::captureState()
{
    json data = LoadSave::stateToJson (this, getCallbackLock());
    data["tuning"] = getTuning()->stateToJson();
    data["preset_name"] = meta.name.toStdString();
    data["author"] = meta.author.toStdString();
    data["comments"] = meta.description.toStdString();
    data["preset_style"] = meta.category.toStdString();
    return data;
}

bool FluxProcessor::loadState (const json& original, const flux::PresetMeta& newMeta, juce::String& error)
{
    try
    {
        // Converted presets (Serum, Flux 1) carry no sample: keep the engine's current one
        json state = original;
        if (state.count ("settings") && state["settings"].is_object() && ! state["settings"].count ("sample"))
            if (auto* sample = getSample())
                state["settings"]["sample"] = sample->stateToJson();

        if (! loadFromJson (state))
        {
            error = "This preset was made with a newer engine version.";
            return false;
        }

        if (state.count ("tuning"))
            getTuning()->jsonToState (state["tuning"]);
    }
    catch (const std::exception& e)
    {
        error = juce::String ("The preset data is damaged: ") + e.what();
        return false;
    }

    meta = newMeta;
    setPresetName (meta.name);
    setAuthor (meta.author);
    setComments (meta.description);
    setStyle (meta.category);
    stateVersion++;
    updateHostDisplay (ChangeDetails().withParameterInfoChanged (true));
    return true;
}

bool FluxProcessor::loadPresetFile (const juce::File& file, juce::String& error)
{
    flux::LoadedPreset loaded;
    if (! flux::PresetLibrary::readFile (file, loaded, error))
        return false;

    if (! loadState (loaded.state, loaded.meta, error))
        return false;

    presetFile = file;
    lastImportLog = loaded.importLog;
    return true;
}

bool FluxProcessor::savePresetFile (const juce::File& file, const flux::PresetMeta& newMeta)
{
    meta = newMeta;
    setPresetName (meta.name);
    const auto ok = flux::PresetLibrary::writeFluxFile (file, captureState(), meta);
    if (ok)
        presetFile = file;
    return ok;
}

//==============================================================================
void FluxProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    json data;
    data["format"] = "VoxWave Flux";
    data["vital"] = captureState();
    data["flux"] = json::parse (juce::JSON::toString (meta.toVar(), true).toStdString());
    data["preset_file"] = presetFile.getFullPathName().toStdString();

    const auto text = data.dump();
    juce::MemoryOutputStream stream (dest, false);
    stream.writeString (text);
}

void FluxProcessor::setStateInformation (const void* data, int size)
{
    juce::MemoryInputStream stream (data, (size_t) size, false);
    const auto text = stream.readEntireStreamAsString();

    try
    {
        json parsed = json::parse (text.toStdString());
        flux::PresetMeta m;
        json state = parsed;

        if (parsed.count ("vital"))
        {
            state = parsed["vital"];
            if (parsed.count ("flux"))
                m = flux::PresetMeta::fromVar (juce::JSON::parse (juce::String (parsed["flux"].dump())));
            if (parsed.count ("preset_file"))
                presetFile = juce::File (juce::String (parsed["preset_file"].get<std::string>()));
        }
        else if (state.count ("preset_name"))
        {
            m.name = juce::String (state["preset_name"].get<std::string>());
        }

        juce::String error;
        loadState (state, m, error);
    }
    catch (const std::exception&)
    {
        // Not a Flux 2 state (e.g. a Flux 1 session): keep the current sound.
    }
}

//==============================================================================
juce::AudioBuffer<float> FluxProcessor::renderNotes (const std::vector<int>& notes, double seconds,
                                                     double sampleRate, double releaseAfter)
{
    setRateAndBufferSizeDetails (sampleRate, 512);
    prepareToPlay (sampleRate, 512);

    const int total = (int) (seconds * sampleRate);
    const int releaseSample = (int) (releaseAfter * sampleRate);
    juce::AudioBuffer<float> out (2, total);
    juce::AudioBuffer<float> block (2, 512);

    for (int pos = 0; pos < total; pos += 512)
    {
        const int n = std::min (512, total - pos);
        block.setSize (2, n, false, false, true);
        block.clear();

        juce::MidiBuffer midi;
        if (pos == 0)
            for (auto note : notes)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
        if (releaseSample >= pos && releaseSample < pos + n)
            for (auto note : notes)
                midi.addEvent (juce::MidiMessage::noteOff (1, note), releaseSample - pos);

        processBlock (block, midi);
        for (int c = 0; c < 2; ++c)
            out.copyFrom (c, pos, block, c, 0, n);
    }

    return out;
}

juce::AudioProcessorEditor* FluxProcessor::createEditor()
{
    return new FluxEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FluxProcessor();
}
