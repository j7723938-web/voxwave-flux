#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include "Params.h"
#include "DSP/VoiceManager.h"
#include "DSP/EffectsChain.h"
#include "Presets/FluxPreset.h"

/** VoxWave Flux: wavetable synthesizer.

    Threads: everything that isn't a parameter (modulation routings, LFO shapes,
    wavetables, sample, FX order) is edited on the message thread through this class
    and handed to the audio thread with a try-lock, so processBlock never waits. */
class FluxProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    FluxProcessor();
    ~FluxProcessor() override;

    //==========================================================================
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
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override    { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    // Message-thread API
    juce::AudioProcessorValueTreeState apvts;
    flux::ModulationMatrix modMatrix;

    flux::Patch capturePatch() const;
    void applyPatch (const flux::Patch&);

    void setWavetable (int osc, flux::WavetableData::Ptr);
    flux::WavetableData::Ptr getWavetable (int osc) const;
    void setSample (flux::SampleData::Ptr);
    flux::SampleData::Ptr getSample() const;

    const flux::LfoShapeData& getLfoShape (int lfo) const { return lfoShapes[(size_t) lfo]; }
    void setLfoShape (int lfo, const flux::LfoShapeData&);

    flux::EffectsChain::Order getFxOrder() const;
    void setFxOrder (const flux::EffectsChain::Order&);

    juce::String presetName = "Init", presetAuthor, presetCategory, presetDescription;
    juce::StringArray presetTags;
    std::array<juce::String, flux::numMacros> macroNames { "Macro 1", "Macro 2", "Macro 3", "Macro 4" };
    juce::File presetFile;   // file the current preset came from (for prev / next)

    /** Bumped whenever a whole patch was applied (UI refresh). */
    std::atomic<int> patchVersion { 0 };
    /** Bumped when routings / shapes / tables / FX order change. */
    std::atomic<int> structureVersion { 0 };

    /** Plays a note from the UI (keyboard / preview). */
    void addUiNote (int note, bool on);

    //==========================================================================
    // Audio -> UI feedback (written by the audio thread)
    struct UiState
    {
        std::atomic<float> wtPos[flux::numOscs] {};
        std::atomic<float> envValue[flux::numEnvs] {};
        std::atomic<int>   envStage[flux::numEnvs] {};
        std::atomic<float> lfoValue[flux::numLfos] {};
        std::atomic<float> lfoPhase[flux::numLfos] {};
        std::atomic<float> rndValue[flux::numRandoms] {};
        std::atomic<int>   activeVoices { 0 };
        std::atomic<float> outputPeak { 0 };
        std::atomic<bool>  voiceActive { false };
        std::unique_ptr<std::atomic<float>[]> modulatedNorm;   // per parameter, -1 if unmodulated
    } ui;

    double getHostBpm() const noexcept { return hostBpm.load(); }

private:
    void timerCallback() override;
    void rebuildModTable();
    void updateLut (int lfo);
    void handleMidi (const juce::MidiMessage&);
    void updateClock (int numSamples);

    // Parameters
    std::vector<std::atomic<float>*> rawParams;
    std::vector<float> paramValues, paramNorm, fxValues, fxValuesR, fxNorm;

    // Message-thread state
    std::array<flux::LfoShapeData, flux::numLfos> lfoShapes;
    std::array<flux::WavetableData::Ptr, flux::numOscs> tables;
    flux::SampleData::Ptr sample;
    std::vector<flux::WavetableData::Ptr> retiredTables;
    std::vector<flux::SampleData::Ptr> retiredSamples;
    std::array<std::atomic<int>, flux::numFxTypes> fxOrder;

    // Hand-over (guarded by exchangeLock)
    juce::SpinLock exchangeLock;
    flux::ModTable pendingModTable;
    bool modTableDirty = true;
    std::array<flux::LfoShapeData::Lut, flux::numLfos> pendingLuts {};
    bool lutsDirty = true;
    std::array<flux::WavetableData::Ptr, flux::numOscs> pendingTables;
    flux::SampleData::Ptr pendingSample;
    bool tablesDirty = true;

    // Audio-thread copies
    flux::ModTable audioModTable;
    std::array<flux::LfoShapeData::Lut, flux::numLfos> audioLuts {};
    std::array<flux::WavetableData::Ptr, flux::numOscs> audioTables;
    flux::SampleData::Ptr audioSample;

    // Engine
    flux::VoiceManager voices;
    flux::EffectsChain effects;
    flux::CycleFFT fft;
    flux::SynthContext ctx;
    juce::AudioBuffer<float> synthBuffer;
    juce::SmoothedValue<float> masterGain;

    std::atomic<double> hostBpm { 120.0 };
    double ppqPosition = 0.0;
    bool hostPlaying = false;
    double freeLfoPhase[flux::numLfos] {};

    float modWheel = 0, pitchWheel = 0, channelPressure = 0;

    juce::MidiMessageCollector uiNotes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluxProcessor)
};
