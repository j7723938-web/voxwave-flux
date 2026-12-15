#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <memory>

namespace flux
{
/** Audio loaded into the noise / sample layer (immutable, shared). */
struct SampleData
{
    using Ptr = std::shared_ptr<const SampleData>;

    juce::String name;
    juce::AudioBuffer<float> audio;   // 1 or 2 channels
    double sampleRate = 44100.0;

    static Ptr fromFile (const juce::File&, juce::String& error);
    static Ptr fromInterleaved (const juce::String& name, const float* left, const float* right, int numSamples, double sampleRate);

    /** 16-bit WAV bytes for embedding in presets. */
    juce::MemoryBlock toWav() const;
    static Ptr fromWav (const juce::String& name, const juce::MemoryBlock&);

    static constexpr double maxSeconds = 30.0;
};

/** Per-voice noise / texture generator: eight noise colours plus a sample player.
    Stereo: the right channel is decorrelated by `width`. Own one-pole LP / HP. */
class NoiseEngine
{
public:
    struct Params
    {
        int type = 0;
        float color = 0.5f, width = 1, level = 0.3f, pan = 0;
        float rate = 1;            // pitch ratio (sample playback / digital noise)
        float lowpass = 20000, highpass = 20;
        bool loop = true;
    };

    void prepare (double sampleRate);
    void noteOn (juce::Random& rng, const SampleData* sample, float startPosition);
    void setParams (const Params& p, const SampleData* sample) noexcept;

    inline void tick (float& outL, float& outR) noexcept
    {
        float a, b;
        generate (a, b);
        last = 0.5f * (a + b);

        // One-pole LP + HP per channel
        lpL += lpCoeff * (a - lpL);   lpR += lpCoeff * (b - lpR);
        hpL += hpCoeff * (lpL - hpL); hpR += hpCoeff * (lpR - hpR);
        outL = (lpL - (hasHighpass ? hpL : 0.0f)) * gainL;
        outR = (lpR - (hasHighpass ? hpR : 0.0f)) * gainR;
    }

    float getLast() const noexcept { return last; }

private:
    void generate (float& a, float& b) noexcept;
    float white() noexcept { seed = seed * 1664525u + 1013904223u; return (float) (int32_t) seed * (1.0f / 2147483648.0f); }
    float white2() noexcept { seed2 = seed2 * 22695477u + 1u; return (float) (int32_t) seed2 * (1.0f / 2147483648.0f); }

    struct Colour
    {
        float b0 = 0, b1 = 0, b2 = 0, brown = 0, prevPink = 0, prevWhite = 0;
        float crackle = 0, staticGate = 0, staticTarget = 0, held = 0, holdCounter = 0;
    };
    float colourSample (Colour& c, float w) noexcept;

    double sr = 44100.0;
    Params params;
    const SampleData* sample = nullptr;
    double samplePos = 0.0;
    bool sampleDone = false;
    uint32_t seed = 22222u, seed2 = 1234567u;
    Colour colL, colR;
    float lpL = 0, lpR = 0, hpL = 0, hpR = 0, lpCoeff = 1, hpCoeff = 0, gainL = 0, gainR = 0, last = 0;
    bool hasHighpass = false;
    float staticRate = 0.001f, digitalStep = 0.1f, crackleProb = 0.001f;
};
}
