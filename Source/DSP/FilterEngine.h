#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <vector>

namespace flux
{
/** Order must match filterTypeNames() in Params.cpp. */
enum FilterType
{
    fLP12, fLP24, fHP12, fHP24, fBP12, fBP24, fNotch12, fNotch24, fPeak, fAllPass, fSvfMorph,
    fLadderLP24, fLadderLP12, fLadderHP24, fLadderBP, fDiodeLP,
    fDirtyLP, fDirtyHP, fScream,
    fCombPlus, fCombMinus, fCombDamped, fFlangePlus, fFlangeMinus, fPhaser4, fPhaser8,
    fVowel, fFormantShift, fRingMod,
    fDualLP, fDualHP, fDualBP, fDualNotch, fLPplusHP,
    fLowShelf, fHighShelf, fDownsample, fWavefoldLP,
    numFilterTypes
};

namespace dsp
{
    /** Rational tanh approximation (accurate to ~1e-3 in [-3, 3], clamps beyond). */
    inline float fastTanh (float x) noexcept
    {
        x = juce::jlimit (-3.0f, 3.0f, x);
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }

    /** Coefficients of a TPT state-variable filter (Simper / Zavalishin). */
    struct SvfCoeffs
    {
        float g = 0.1f, k = 1.4f, a1 = 0, a2 = 0, a3 = 0;

        void set (float cutoff, float sampleRate, float kValue) noexcept
        {
            cutoff = juce::jlimit (8.0f, sampleRate * 0.45f, cutoff);
            g  = std::tan (juce::MathConstants<float>::pi * cutoff / sampleRate);
            k  = kValue;
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }

        /** Resonance 0..1 -> damping (2 = no resonance, ~0.02 = self oscillation). */
        static float kFromResonance (float res) noexcept { return 2.0f - 1.96f * juce::jlimit (0.0f, 1.0f, res); }
    };

    struct SvfState
    {
        float ic1 = 0, ic2 = 0;
        float lp = 0, bp = 0, hp = 0;

        inline void tick (float v0, const SvfCoeffs& c) noexcept
        {
            const float v3 = v0 - ic2;
            const float v1 = c.a1 * ic1 + c.a2 * v3;
            const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            lp = v2; bp = v1; hp = v0 - c.k * v1 - v2;
        }

        void reset() noexcept { ic1 = ic2 = lp = bp = hp = 0; }
    };
}

/** Stereo multi-mode filter used twice per voice (Filter A / B). Call setParams at
    control rate and process per sample. Cutoff may differ per channel (stereo LFOs). */
class FilterEngine
{
public:
    void prepare (double sampleRate);
    void reset();

    void setParams (int type, float cutoffL, float cutoffR, float resonance, float drive, float morph) noexcept;

    /** Processes one stereo sample in place (wet signal only; mixing is the caller's job). */
    void process (float& l, float& r) noexcept
    {
        if (driveGain > 1.001f)
        {
            l = dsp::fastTanh (l * driveGain) * driveComp;
            r = dsp::fastTanh (r * driveGain) * driveComp;
        }
        l = processChannel (0, l);
        r = processChannel (1, r);
    }

    static juce::String describeMorph (int type);

private:
    float processChannel (int ch, float x) noexcept;
    float ladder (int ch, float x, bool diode) noexcept;
    float combRead (int ch, float delaySamples) const noexcept;

    float sr = 44100.0f;
    int type = 0;
    float res = 0, morph = 0, driveGain = 1, driveComp = 1;

    struct Channel
    {
        dsp::SvfCoeffs c[4];
        dsp::SvfState s[4];
        float ladderG = 0.1f, ladderK = 0, lz[4] {};
        float apA[8] {}, apS[8] {}, apOut = 0;
        float combDelay = 100, combFb = 0, combLp = 0, combFf = 0;
        std::vector<float> comb;
        int combPos = 0;
        float prevOut = 0;
        float ringPhase = 0, ringInc = 0;
        float holdValue = 0, holdCounter = 0, holdStep = 1;
        float formantGain[3] {};
    } ch[2];

    float weights[5] {};   // generic output mix (SVF: lp, bp, hp | ladder taps)
    float shelfGain = 1, foldGain = 1, bitLevels = 65536;
};
}
