#pragma once

// The synthesis engine is the open-source Vital engine (GPLv3), vendored in
// third_party/vital. Its headers pull in "JuceHeader.h" (our shim).
#include "synth_base.h"
#include "value_bridge.h"

#include "Presets/PresetMeta.h"

/** VoxWave Flux: wavetable synthesizer on the Vital engine.

    The processor is Vital's SynthBase (engine, wavetables, modulation bank,
    preset state) plus a juce::AudioProcessor with one host parameter per engine
    control (ValueBridge), the same structure as Vital's own plugin.

    Threads:
      - processBlock never takes a lock. Engine controls are vital::Value objects
        (single floats written by the UI / host, read by the engine); modulation
        changes travel through SynthBase's lock-free queue.
      - Loading a whole preset (or host state) swaps wavetables and LFO shapes;
        that happens under suspendProcessing(), as in Vital. It's the only point
        where an audio block can be skipped, and only during a load. */
class FluxProcessor final : public SynthBase, public juce::AudioProcessor, public ValueBridge::Listener
{
public:
    FluxProcessor();
    ~FluxProcessor() override;

    //==========================================================================
    // SynthBase
    SynthGuiInterface* getGuiInterface() override { return nullptr; }
    void beginChangeGesture (const std::string& name) override;
    void endChangeGesture (const std::string& name) override;
    void setValueNotifyHost (const std::string& name, vital::mono_float value) override;
    const juce::CriticalSection& getCriticalSection() override { return getCallbackLock(); }
    void pauseProcessing (bool pause) override { suspendProcessing (pause); }

    //==========================================================================
    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool supportsMPE() const override  { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override    { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return meta.name; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParameter; }

    // ValueBridge::Listener (host automation)
    void parameterChanged (std::string name, vital::mono_float value) override;

    //==========================================================================
    // Message-thread API for the editor

    /** Current engine value of a control (lock-free read). */
    float getControlValue (const std::string& name);

    /** Sets a control from the UI and tells the host. */
    void setControlFromUi (const std::string& name, float value);

    /** Loads .flux, .vital or .fxp (or a legacy Flux 1 .flux). */
    bool loadPresetFile (const juce::File&, juce::String& error);

    /** Loads a complete Vital-format state plus Flux metadata. */
    bool loadState (const json& state, const flux::PresetMeta& meta, juce::String& error);

    /** Saves the current sound as .flux (Vital state + Flux metadata). */
    bool savePresetFile (const juce::File&, const flux::PresetMeta& meta);

    /** The whole sound as Vital-format JSON (what .flux stores under "vital"). */
    json captureState();

    flux::PresetMeta meta;     // metadata of the current preset
    juce::File presetFile;     // file it came from (for prev / next), may be empty
    juce::StringArray lastImportLog;

    /** Bumped after every preset / state load (the UI refreshes everything). */
    std::atomic<int> stateVersion { 0 };

    /** processBlock load (0..1 of the real-time budget), smoothed. */
    float getCpuLoad() const noexcept { return cpuLoad.load(); }

    /** Engine modulation sources / destinations (names as used in presets). */
    std::vector<std::string> getModulationSourceNames();
    std::vector<std::string> getModulationDestinationNames();

    /** Replaces an oscillator's wavetable (frames of 2048 samples). */
    void setOscillatorWavetable (int osc, const json& wavetableJson);

    /** Re-renders an oscillator's wavetable after its WavetableCreator was edited
        in place (wave editor). No audio pause: the engine's wavetable swaps its
        frame data itself, as in Vital's own editor. */
    void renderOscillatorWavetable (int osc);

    /** Loads an audio file into the noise / sample oscillator. */
    bool loadSampleFile (const juce::File&, juce::String& error);

    /** Renders `seconds` of audio offline with the given notes (tests). */
    juce::AudioBuffer<float> renderNotes (const std::vector<int>& notes, double seconds, double sampleRate, double releaseAfter);

private:
    void loadDefaultPreset();

    ValueBridge* bypassParameter = nullptr;
    std::map<std::string, ValueBridge*> bridgeLookup;

    double lastSecondsTime = 0.0;
    std::atomic<float> cpuLoad { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluxProcessor)
};
