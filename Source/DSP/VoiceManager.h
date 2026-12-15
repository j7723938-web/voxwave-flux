#pragma once

#include "WavetableOscillator.h"
#include "NoiseEngine.h"
#include "FilterEngine.h"
#include "EnvelopeGenerator.h"
#include "LFOEngine.h"
#include "ModulationMatrix.h"
#include <array>

namespace flux
{
/** Everything a voice needs from the processor for one block (audio thread only). */
struct SynthContext
{
    double sampleRate = 44100.0;
    const float* params = nullptr;          // real values, Registry order
    const float* paramsNorm = nullptr;      // 0..1
    const ModTable* modTable = nullptr;
    const WavetableData* tables[numOscs] {};
    const SampleData* sample = nullptr;
    const LfoShapeData::Lut* luts[numLfos] {};
    double lfoGlobalPhase[numLfos] {};
    double lfoCycleSeconds[numLfos] {};
    double rndCycleSeconds[numRandoms] {};
    float modWheel = 0, pitchWheel = 0, channelPressure = 0;
    CycleFFT* fft = nullptr;
};

//==============================================================================
class Voice
{
public:
    static constexpr int controlBlock = 32;

    void prepare (double sampleRate, int numParams, int voiceIndex);

    /** Starts a note. glideFrom < 0: no glide. retrigger = false keeps the envelopes running (legato). */
    void start (int note, float velocity, float glideFrom, bool retrigger, uint64_t order, const SynthContext&);
    /** Changes the pitch of a running voice (mono / legato). */
    void changeNote (int note, float velocity, bool glide, bool retrigger, uint64_t order, const SynthContext&);
    void release();
    void steal();              // quick fade-out
    void killNow();

    /** Adds n samples to the output buffers. */
    void render (float* outL, float* outR, int numSamples, const SynthContext&);

    bool isActive() const noexcept          { return active; }
    bool isKeyDown() const noexcept         { return keyDown; }
    bool isStolen() const noexcept          { return stealing; }
    bool isReleasing() const noexcept       { return active && ! keyDown; }
    int getNote() const noexcept            { return note; }
    uint64_t getOrder() const noexcept      { return order; }
    float getAmplitude() const noexcept     { return envs[0].getValue(); }

    bool sustainedByPedal = false;
    float polyPressure = 0.0f;

    // UI / global modulation feedback (read on the audio thread by the processor)
    const float* getSourcesL() const noexcept { return srcL.data(); }
    const float* getSourcesR() const noexcept { return srcR.data(); }
    const float* getModulatedNorm() const noexcept { return valsNorm.data(); }
    float getWtPosition (int osc) const noexcept { return oscs[osc].getRenderedPosition(); }
    const EnvelopeGenerator& getEnvelope (int i) const noexcept { return envs[(size_t) i]; }
    double getLfoPhase (int i) const noexcept { return lfos[(size_t) i].getPhase(); }

private:
    void updateModulation (const SynthContext&);
    void configure (const SynthContext&, int blockLength);

    double sr = 44100.0;
    int index = 0;
    bool active = false, keyDown = false, stealing = false;
    int note = 60;
    float velocity = 1.0f, noteRandom = 0.5f;
    uint64_t order = 0;

    // Pitch / glide (semitones)
    float pitch = 60.0f, glideStart = 60.0f, glideTarget = 60.0f;
    int glideTotal = 0, glideRemaining = 0;

    float stealGain = 1.0f, stealStep = 0.0f;
    float ampGain = 1.0f, prevAmp = 0.0f;

    juce::Random rng;
    std::array<WavetableOscillator, numOscs> oscs;
    SubOscillator sub;
    NoiseEngine noise;
    std::array<FilterEngine, numFilters> filters;
    std::array<EnvelopeGenerator, numEnvs> envs;
    std::array<LfoEngine, numLfos> lfos;
    std::array<RandomModulator, numRandoms> rnds;
    std::array<LfoEngine::Settings, numLfos> lfoSettings;

    std::array<float, numModSources> srcL {}, srcR {};
    std::vector<float> vals, valsR, valsNorm;

    // Per-block configuration
    bool oscEnabled[numOscs] {}, subEnabled = false, noiseEnabled = false, filterEnabled[numFilters] {};
    int oscDestination[numOscs] {}, subDestination = 0, noiseDestination = 0, warpSrc[numOscs] {}, routing = 0;
    float filterMix[numFilters] {};
};

//==============================================================================
class VoiceManager
{
public:
    static constexpr int numVoiceSlots = 40;   // 32 voices + room for fading stolen ones

    void prepare (double sampleRate, int numParams);

    void noteOn (int note, float velocity, const SynthContext&);
    void noteOff (int note, const SynthContext&);
    void setSustain (bool down);
    void polyPressure (int note, float value);
    void allNotesOff();
    void killAll();

    void render (float* outL, float* outR, int numSamples, const SynthContext&);

    /** Most recently started active voice (nullptr if none). */
    const Voice* getNewestVoice() const noexcept;
    int getNumActiveVoices() const noexcept;

private:
    Voice* findFreeSlot();
    void startPoly (int note, float velocity, const SynthContext&);

    std::array<Voice, numVoiceSlots> voices;
    std::vector<int> heldNotes;        // mono note stack
    uint64_t counter = 0;
    int lastNote = -1;
    bool sustain = false;
    Voice* monoVoice = nullptr;
};
}
