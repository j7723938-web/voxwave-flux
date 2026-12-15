#pragma once

#include "../Params.h"
#include "FilterEngine.h"
#include <array>
#include <vector>

namespace flux
{
namespace fx
{
    /** Power-of-two circular delay line with linear interpolation. */
    struct DelayLine
    {
        std::vector<float> buffer;
        int mask = 0, pos = 0;

        void prepare (int maxSamples)
        {
            const int size = juce::nextPowerOfTwo (juce::jmax (4, maxSamples + 2));
            buffer.assign ((size_t) size, 0.0f);
            mask = size - 1;
            pos = 0;
        }
        void clear() { std::fill (buffer.begin(), buffer.end(), 0.0f); }
        inline void push (float x) noexcept { buffer[(size_t) pos] = x; pos = (pos + 1) & mask; }
        inline float read (float delay) const noexcept
        {
            float p = (float) pos - 1.0f - delay;
            while (p < 0.0f) p += (float) (mask + 1);
            const int i = (int) p;
            const float f = p - (float) i;
            const float a = buffer[(size_t) (i & mask)], b = buffer[(size_t) ((i + 1) & mask)];
            return a + f * (b - a);
        }
        inline float readInt (int delay) const noexcept { return buffer[(size_t) ((pos - 1 - delay) & mask)]; }
    };

    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1[2] {}, z2[2] {};

        enum Type { LowShelf, Peak, HighShelf };
        void set (Type t, float freq, float q, float gainDb, float sr) noexcept;
        inline float process (int ch, float x) noexcept
        {
            const float y = b0 * x + z1[ch];
            z1[ch] = b1 * x - a1 * y + z2[ch];
            z2[ch] = b2 * x - a2 * y;
            return y;
        }
        void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    };
}

/** Ten effect slots in a user-defined order. Parameters are read from a flat array
    of real values in Registry order (so FX parameters can be modulated globally). */
class EffectsChain
{
public:
    using Order = std::array<int, numFxTypes>;
    static Order defaultOrder() { return { fxDistortion, fxEQ, fxFilter, fxChorus, fxPhaser, fxFlanger, fxDelay, fxReverb, fxCompressor, fxLimiter }; }

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void process (float* left, float* right, int numSamples, const float* params, const Order& order, double bpm);

    float getCompressorReductionDb() const noexcept { return compGrDb; }
    float getLimiterReductionDb() const noexcept    { return limGrDb; }

private:
    void processEq (float* l, float* r, int n, const float* p);
    void processDistortion (float* l, float* r, int n, const float* p);
    void processChorus (float* l, float* r, int n, const float* p);
    void processPhaser (float* l, float* r, int n, const float* p);
    void processFlanger (float* l, float* r, int n, const float* p);
    void processDelay (float* l, float* r, int n, const float* p, double bpm);
    void processReverb (float* l, float* r, int n, const float* p);
    void processCompressor (float* l, float* r, int n, const float* p);
    void processFilter (float* l, float* r, int n, const float* p);
    void processLimiter (float* l, float* r, int n, const float* p);

    double sr = 44100.0;
    bool wasEnabled[numFxTypes] {};

    // EQ
    fx::Biquad eqLow, eqMid, eqHigh;
    float eqCache[7] {};

    // Distortion
    float distHold[2] {}, distCounter = 0, distToneState[2] {};

    // Chorus / flanger
    fx::DelayLine chorusL, chorusR, flangerL, flangerR;
    double chorusPhase = 0, flangerPhase = 0;
    float chorusFb[2] {}, flangerFb[2] {};

    // Phaser
    double phaserPhase = 0;
    float phaserA[2] {}, phaserS[2][8] {}, phaserFb[2] {};
    int phaserCounter = 0;

    // Delay
    fx::DelayLine delayL, delayR;
    float delayTime = -1, delayLp[2] {}, delayHp[2] {};

    // Reverb (8-line FDN)
    static constexpr int fdnSize = 8;
    std::array<fx::DelayLine, fdnSize> fdn;
    std::array<fx::DelayLine, 4> diffL, diffR;
    fx::DelayLine preDelayL, preDelayR;
    float fdnDamp[fdnSize] {};
    double reverbModPhase = 0;

    // Compressor
    float compEnv = 0, compGrDb = 0;

    // Filter
    dsp::SvfCoeffs fxFilterC;
    dsp::SvfState fxFilterS[2][2];

    // Limiter
    float limEnv = 0, limGain = 1, limGrDb = 0;
};
}
