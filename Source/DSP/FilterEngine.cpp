#include "FilterEngine.h"

namespace flux
{
namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;

    // Vowel formants (Hz) and gains, A E I O U
    constexpr float vowelF[5][3] { { 800, 1150, 2900 }, { 400, 2000, 2800 }, { 270, 2140, 2950 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
    constexpr float vowelG[5][3] { { 1.0f, 0.5f, 0.1f }, { 1.0f, 0.3f, 0.18f }, { 1.0f, 0.25f, 0.16f }, { 1.0f, 0.6f, 0.05f }, { 1.0f, 0.4f, 0.04f } };

    inline float fold (float x) noexcept
    {
        // triangle fold into [-1, 1]
        x = 0.25f * x + 0.25f;
        x -= std::floor (x);
        return 4.0f * std::abs (x - 0.5f) - 1.0f;
    }

    /** SVF output weights (lp, bp, hp) for LP / BP / HP / Notch blended by morph towards the next type. */
    void svfWeights (float position, float* w)
    {
        static const float table[5][3] { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 1 }, { 1, 0, 0 } };
        position = juce::jlimit (0.0f, 4.0f, position);
        const int i = juce::jmin (3, (int) position);
        const float f = position - (float) i;
        for (int j = 0; j < 3; ++j)
            w[j] = table[i][j] + f * (table[i + 1][j] - table[i][j]);
    }
}

juce::String FilterEngine::describeMorph (int t)
{
    switch (t)
    {
        case fLadderLP24: case fLadderLP12: case fLadderHP24: case fLadderBP: case fDiodeLP: return "Morph: slides along the ladder taps (LP24, LP12, BP, HP)";
        case fDirtyLP: case fDirtyHP: case fScream:            return "Morph: saturation in the feedback path";
        case fCombPlus: case fCombMinus: case fCombDamped:     return "Morph: damping of the comb feedback";
        case fFlangePlus: case fFlangeMinus:                   return "Morph: feed-forward depth";
        case fPhaser4: case fPhaser8:                          return "Morph: spread of the notches";
        case fVowel:                                           return "Morph: vowel A - E - I - O - U (cutoff shifts the formants)";
        case fFormantShift:                                    return "Morph: formant shift (cutoff selects the vowel)";
        case fRingMod:                                         return "Morph: sine to square carrier";
        case fDualLP: case fDualHP: case fDualBP: case fDualNotch: case fLPplusHP: return "Morph: spread between the two filters";
        case fLowShelf: case fHighShelf:                       return "Morph: shelf gain (-24 .. +24 dB)";
        case fDownsample:                                      return "Morph: bit reduction";
        case fWavefoldLP:                                      return "Morph: fold amount";
        default:                                               return "Morph: blends towards the next type (LP > BP > HP > Notch)";
    }
}

void FilterEngine::prepare (double sampleRate)
{
    sr = (float) sampleRate;
    const int combSize = juce::nextPowerOfTwo ((int) (sampleRate / 10.0) + 4);
    for (auto& c : ch)
        c.comb.assign ((size_t) combSize, 0.0f);
    reset();
}

void FilterEngine::reset()
{
    for (auto& c : ch)
    {
        for (auto& s : c.s) s.reset();
        std::fill (std::begin (c.lz), std::end (c.lz), 0.0f);
        std::fill (std::begin (c.apS), std::end (c.apS), 0.0f);
        std::fill (c.comb.begin(), c.comb.end(), 0.0f);
        c.apOut = c.combLp = c.prevOut = c.ringPhase = c.holdValue = c.holdCounter = 0.0f;
        c.combPos = 0;
    }
}

void FilterEngine::setParams (int newType, float cutoffL, float cutoffR, float resonance, float drive, float newMorph) noexcept
{
    if (newType != type)
    {
        type = newType;
        reset();
    }

    res = juce::jlimit (0.0f, 1.0f, resonance);
    morph = juce::jlimit (0.0f, 1.0f, newMorph);
    driveGain = dsp::dbToGain (juce::jlimit (0.0f, 1.0f, drive) * 24.0f);
    driveComp = 1.0f / std::sqrt (driveGain);

    const float k = dsp::SvfCoeffs::kFromResonance (res);
    const float nyq = sr * 0.45f;

    for (int c = 0; c < 2; ++c)
    {
        auto& C = ch[c];
        const float fc = juce::jlimit (10.0f, nyq, c == 0 ? cutoffL : cutoffR);

        if (c == 1 && cutoffL == cutoffR)
        {
            // Same cutoff on both sides: copy all coefficients
            for (int i = 0; i < 4; ++i) C.c[i] = ch[0].c[i];
            C.ladderG = ch[0].ladderG; C.ladderK = ch[0].ladderK;
            std::copy (std::begin (ch[0].apA), std::end (ch[0].apA), std::begin (C.apA));
            C.combDelay = ch[0].combDelay; C.combFb = ch[0].combFb; C.combFf = ch[0].combFf;
            C.ringInc = ch[0].ringInc; C.holdStep = ch[0].holdStep;
            std::copy (std::begin (ch[0].formantGain), std::end (ch[0].formantGain), std::begin (C.formantGain));
            continue;
        }

        switch (type)
        {
            case fLP12: case fHP12: case fBP12: case fNotch12: case fPeak: case fAllPass: case fSvfMorph:
            case fDirtyLP: case fDirtyHP: case fScream:
                C.c[0].set (fc, sr, k);
                break;

            case fLP24: case fHP24: case fBP24: case fNotch24:
                C.c[0].set (fc, sr, k);
                C.c[1].set (fc, sr, juce::jmax (k, 1.0f));
                break;

            case fLadderLP24: case fLadderLP12: case fLadderHP24: case fLadderBP: case fDiodeLP:
                C.ladderG = std::tan (pi * fc / sr);
                C.ladderK = res * (type == fDiodeLP ? 4.6f : 4.1f);
                break;

            case fCombPlus: case fCombMinus: case fCombDamped: case fFlangePlus: case fFlangeMinus:
            {
                const float maxDelay = (float) C.comb.size() - 4.0f;
                C.combDelay = juce::jlimit (1.0f, maxDelay, sr / fc);
                const float fb = 0.98f * res;
                C.combFb = (type == fCombMinus || type == fFlangeMinus) ? -fb : fb;
                C.combFf = (type == fFlangePlus || type == fFlangeMinus) ? (C.combFb >= 0 ? 1.0f : -1.0f) * (0.3f + 0.7f * morph) : 0.0f;
                break;
            }

            case fPhaser4: case fPhaser8:
            {
                const int stages = type == fPhaser4 ? 4 : 8;
                const float spread = 0.25f + morph * 2.5f;   // octaves
                for (int i = 0; i < stages; ++i)
                {
                    const float pos = stages > 1 ? ((float) i / (float) (stages - 1) - 0.5f) : 0.0f;
                    const float f = juce::jlimit (10.0f, nyq, fc * std::pow (2.0f, pos * spread));
                    const float g = std::tan (pi * f / sr);
                    C.apA[i] = (g - 1.0f) / (g + 1.0f);
                }
                break;
            }

            case fVowel: case fFormantShift:
            {
                float vpos, shift;
                if (type == fVowel)
                {
                    vpos = morph * 4.0f;
                    shift = juce::jlimit (0.25f, 4.0f, fc / 1000.0f);
                }
                else
                {
                    vpos = juce::jlimit (0.0f, 4.0f, std::log2 (fc / 100.0f) / std::log2 (100.0f) * 4.0f);   // 100 Hz..10 kHz -> A..U
                    shift = std::pow (2.0f, (morph - 0.5f) * 2.0f);
                }
                const int vi = juce::jmin (3, (int) vpos);
                const float vf = vpos - (float) vi;
                const float q = 4.0f + res * 16.0f;
                for (int j = 0; j < 3; ++j)
                {
                    const float f = (vowelF[vi][j] + vf * (vowelF[vi + 1][j] - vowelF[vi][j])) * shift;
                    C.c[j].set (juce::jlimit (30.0f, nyq, f), sr, 1.0f / q);
                    C.formantGain[j] = vowelG[vi][j] + vf * (vowelG[vi + 1][j] - vowelG[vi][j]);
                }
                break;
            }

            case fRingMod:
                C.ringInc = fc / sr;
                break;

            case fDualLP: case fDualHP: case fDualBP: case fDualNotch: case fLPplusHP:
            {
                const float spread = std::pow (2.0f, morph * 2.0f);
                C.c[0].set (fc / spread, sr, k);
                C.c[1].set (fc * spread, sr, k);
                break;
            }

            case fLowShelf: case fHighShelf:
                C.c[0].set (fc, sr, juce::jmax (0.5f, k));
                break;

            case fDownsample:
                C.holdStep = juce::jlimit (0.0001f, 1.0f, 2.0f * fc / sr);
                break;

            case fWavefoldLP:
                C.c[0].set (fc, sr, k);
                break;

            default:
                C.c[0].set (fc, sr, k);
                break;
        }
    }

    // Shared, cutoff-independent settings
    switch (type)
    {
        case fLP12: case fLP24:       svfWeights (0.0f + morph, weights); break;
        case fBP12: case fBP24:       svfWeights (1.0f + morph, weights); break;
        case fHP12: case fHP24:       svfWeights (2.0f + morph, weights); break;
        case fNotch12: case fNotch24: svfWeights (3.0f + morph, weights); break;
        case fSvfMorph:               svfWeights (morph * 3.0f, weights); break;
        case fLadderLP24: case fDiodeLP: weights[0] = morph * 4.0f * 0.5f; break;          // position along taps
        case fLadderLP12:             weights[0] = 1.0f + morph * 1.5f; break;
        case fLadderBP:               weights[0] = 2.0f + morph * 1.5f; break;
        case fLadderHP24:             weights[0] = 4.0f - morph * 2.0f; break;
        case fLowShelf: case fHighShelf: shelfGain = dsp::dbToGain ((morph - 0.5f) * 48.0f); break;
        case fDownsample:             bitLevels = std::pow (2.0f, 16.0f - morph * 14.0f); break;
        case fWavefoldLP:             foldGain = 1.0f + morph * 8.0f; break;
        default: break;
    }
}

float FilterEngine::combRead (int c, float delay) const noexcept
{
    const auto& C = ch[c];
    const int size = (int) C.comb.size();
    float pos = (float) C.combPos - delay;
    while (pos < 0.0f) pos += (float) size;
    const int i0 = (int) pos;
    const float f = pos - (float) i0;
    const float a = C.comb[(size_t) (i0 & (size - 1))], b = C.comb[(size_t) ((i0 + 1) & (size - 1))];
    return a + f * (b - a);
}

float FilterEngine::ladder (int c, float x, bool diode) noexcept
{
    auto& C = ch[c];
    const float g = C.ladderG, G = g / (1.0f + g);
    const float inv = 1.0f / (1.0f + g);
    float* s = C.lz;

    const float S = (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]) * inv;
    const float G4 = G * G * G * G;
    float u = (x - C.ladderK * S) / (1.0f + C.ladderK * G4);
    u = dsp::fastTanh (u);

    float y[4];
    float in = u;
    for (int i = 0; i < 4; ++i)
    {
        if (diode)
            in = dsp::fastTanh (in * 1.2f);
        const float v = (in - s[i]) * G;
        y[i] = v + s[i];
        s[i] = y[i] + v;
        in = y[i];
    }

    // Taps: LP4, LP2, BP2, HP2, HP4
    const float taps[5] { y[3], y[1], 2.0f * (y[0] - y[1]), u - 2.0f * y[0] + y[1], u - 4.0f * y[0] + 6.0f * y[1] - 4.0f * y[2] + y[3] };
    const float pos = juce::jlimit (0.0f, 4.0f, weights[0]);
    const int i0 = juce::jmin (3, (int) pos);
    const float f = pos - (float) i0;
    const float out = taps[i0] + f * (taps[i0 + 1] - taps[i0]);
    return out * (1.0f + C.ladderK * 0.3f);   // passband loss compensation
}

float FilterEngine::processChannel (int c, float x) noexcept
{
    auto& C = ch[c];
    auto& s0 = C.s[0];

    switch (type)
    {
        case fLP12: case fBP12: case fHP12: case fNotch12: case fSvfMorph:
            s0.tick (x, C.c[0]);
            return weights[0] * s0.lp + weights[1] * s0.bp * C.c[0].k + weights[2] * s0.hp;

        case fLP24: case fBP24: case fHP24: case fNotch24:
        {
            s0.tick (x, C.c[0]);
            const float y1 = weights[0] * s0.lp + weights[1] * s0.bp * C.c[0].k + weights[2] * s0.hp;
            auto& s1 = C.s[1];
            s1.tick (y1, C.c[1]);
            return weights[0] * s1.lp + weights[1] * s1.bp * C.c[1].k + weights[2] * s1.hp;
        }

        case fPeak:
            s0.tick (x, C.c[0]);
            return x + (s0.lp - s0.hp - x) * 0.5f + s0.bp * C.c[0].k * (1.0f + 4.0f * morph) * res;

        case fAllPass:
            s0.tick (x, C.c[0]);
            return (x - 2.0f * C.c[0].k * s0.bp) * (1.0f - morph) + morph * (s0.lp + s0.hp);

        case fLadderLP24: case fLadderLP12: case fLadderHP24: case fLadderBP:
            return ladder (c, x, false);

        case fDiodeLP:
            return ladder (c, x, true);

        case fDirtyLP: case fDirtyHP:
        {
            const float sat = 1.0f + morph * 4.0f;
            s0.tick (dsp::fastTanh (x * sat) / sat * 1.2f, C.c[0]);
            s0.ic1 = dsp::fastTanh (s0.ic1 * (1.0f + morph)) / (1.0f + morph * 0.5f);
            return type == fDirtyLP ? s0.lp : s0.hp;
        }

        case fScream:
        {
            const float in = x + morph * 1.5f * dsp::fastTanh (3.0f * C.prevOut);
            s0.tick (in, C.c[0]);
            C.prevOut = dsp::fastTanh (s0.bp * C.c[0].k * 1.5f);
            return C.prevOut;
        }

        case fCombPlus: case fCombMinus: case fCombDamped: case fFlangePlus: case fFlangeMinus:
        {
            float d = combRead (c, C.combDelay);
            const float damp = (type == fFlangePlus || type == fFlangeMinus) ? 0.0f : morph * 0.95f;
            C.combLp = d + damp * (C.combLp - d);
            d = C.combLp;
            const float fbIn = x + C.combFb * d;
            C.comb[(size_t) C.combPos] = dsp::fastTanh (fbIn * 0.5f) * 2.0f;
            C.combPos = (C.combPos + 1) & ((int) C.comb.size() - 1);
            const float out = (type == fFlangePlus || type == fFlangeMinus) ? (x + C.combFf * d) * 0.5f + C.combFb * d * 0.3f
                                                                            : (fbIn) * (1.0f - std::abs (C.combFb) * 0.5f);
            return out;
        }

        case fPhaser4: case fPhaser8:
        {
            const int stages = type == fPhaser4 ? 4 : 8;
            float y = x + C.apOut * res * 0.9f;
            for (int i = 0; i < stages; ++i)
            {
                const float out = C.apA[i] * y + C.apS[i];
                C.apS[i] = y - C.apA[i] * out;
                y = out;
            }
            C.apOut = y;
            return 0.5f * (x + y);
        }

        case fVowel: case fFormantShift:
        {
            float out = 0.0f;
            for (int j = 0; j < 3; ++j)
            {
                C.s[j].tick (x, C.c[j]);
                out += C.s[j].bp * C.c[j].k * C.formantGain[j];
            }
            return out * 1.6f;
        }

        case fRingMod:
        {
            C.ringPhase += C.ringInc;
            C.ringPhase -= std::floor (C.ringPhase);
            const float sine = std::sin (C.ringPhase * 2.0f * pi);
            const float sq = C.ringPhase < 0.5f ? 1.0f : -1.0f;
            const float carrier = sine + morph * (sq - sine);
            return x * carrier * (1.0f - res * 0.5f) + x * res * 0.5f;
        }

        case fDualLP: case fDualHP: case fDualBP: case fDualNotch: case fLPplusHP:
        {
            auto& s1 = C.s[1];
            s0.tick (x, C.c[0]);
            s1.tick (x, C.c[1]);
            switch (type)
            {
                case fDualLP:    return 0.5f * (s0.lp + s1.lp);
                case fDualHP:    return 0.5f * (s0.hp + s1.hp);
                case fDualBP:    return s0.bp * C.c[0].k + s1.bp * C.c[1].k;
                case fDualNotch: return 0.5f * (s0.lp + s0.hp + s1.lp + s1.hp);
                default:         return s0.lp + s1.hp;   // LP below, HP above
            }
        }

        case fLowShelf:
            s0.tick (x, C.c[0]);
            return x + (shelfGain - 1.0f) * s0.lp;

        case fHighShelf:
            s0.tick (x, C.c[0]);
            return x + (shelfGain - 1.0f) * s0.hp;

        case fDownsample:
        {
            C.holdCounter += C.holdStep;
            if (C.holdCounter >= 1.0f)
            {
                C.holdCounter -= 1.0f;
                C.holdValue = std::round (x * bitLevels) / bitLevels;
            }
            s0.tick (C.holdValue, C.c[0]);
            return C.holdValue * (1.0f - res) + res * s0.lp;
        }

        case fWavefoldLP:
            s0.tick (fold (x * foldGain), C.c[0]);
            return s0.lp;

        default:
            return x;
    }
}
}
