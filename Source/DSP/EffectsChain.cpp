#include "EffectsChain.h"

namespace flux
{
namespace
{
    constexpr float pi = juce::MathConstants<float>::pi, twoPi = juce::MathConstants<float>::twoPi;

    inline float onePoleCoeff (float hz, double sr) noexcept
    {
        return 1.0f - std::exp (-twoPi * juce::jlimit (1.0f, (float) sr * 0.49f, hz) / (float) sr);
    }

    inline float fold (float x) noexcept
    {
        x = 0.25f * x + 0.25f;
        x -= std::floor (x);
        return 4.0f * std::abs (x - 0.5f) - 1.0f;
    }

    // FDN delay lengths in ms at size 1 (mutually prime-ish)
    constexpr float fdnMs[8] { 31.7f, 37.9f, 41.3f, 47.1f, 53.9f, 59.3f, 67.1f, 73.7f };
    constexpr float diffMs[4] { 4.7f, 3.6f, 12.7f, 9.3f };
}

void fx::Biquad::set (Type t, float freq, float q, float gainDb, float sr) noexcept
{
    freq = juce::jlimit (10.0f, sr * 0.45f, freq);
    const float A = std::pow (10.0f, gainDb / 40.0f);
    const float w0 = twoPi * freq / sr;
    const float cw = std::cos (w0), sw = std::sin (w0);
    const float alpha = sw / (2.0f * juce::jmax (0.05f, q));
    float a0;

    switch (t)
    {
        case LowShelf:
        {
            const float s = 2.0f * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) - (A - 1) * cw + s);
            b1 = 2 * A * ((A - 1) - (A + 1) * cw);
            b2 = A * ((A + 1) - (A - 1) * cw - s);
            a0 = (A + 1) + (A - 1) * cw + s;
            a1 = -2 * ((A - 1) + (A + 1) * cw);
            a2 = (A + 1) + (A - 1) * cw - s;
            break;
        }
        case HighShelf:
        {
            const float s = 2.0f * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) + (A - 1) * cw + s);
            b1 = -2 * A * ((A - 1) + (A + 1) * cw);
            b2 = A * ((A + 1) + (A - 1) * cw - s);
            a0 = (A + 1) - (A - 1) * cw + s;
            a1 = 2 * ((A - 1) - (A + 1) * cw);
            a2 = (A + 1) - (A - 1) * cw - s;
            break;
        }
        case Peak:
        default:
            b0 = 1 + alpha * A;
            b1 = -2 * cw;
            b2 = 1 - alpha * A;
            a0 = 1 + alpha / A;
            a1 = -2 * cw;
            a2 = 1 - alpha / A;
            break;
    }

    b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
}

//==============================================================================
void EffectsChain::prepare (double sampleRate, int)
{
    sr = sampleRate;
    const auto ms = [this] (float m) { return (int) std::ceil (m * 0.001 * sr); };

    chorusL.prepare (ms (90.0f));   chorusR.prepare (ms (90.0f));
    flangerL.prepare (ms (30.0f));  flangerR.prepare (ms (30.0f));
    delayL.prepare (ms (4100.0f));  delayR.prepare (ms (4100.0f));
    for (int i = 0; i < fdnSize; ++i) fdn[(size_t) i].prepare (ms (fdnMs[i] * 2.2f + 4.0f));
    for (int i = 0; i < 4; ++i) { diffL[(size_t) i].prepare (ms (diffMs[i] * 2.2f)); diffR[(size_t) i].prepare (ms (diffMs[i] * 2.2f * 1.13f)); }
    preDelayL.prepare (ms (210.0f)); preDelayR.prepare (ms (210.0f));

    std::fill (std::begin (eqCache), std::end (eqCache), -12345.0f);
    reset();
}

void EffectsChain::reset()
{
    eqLow.reset(); eqMid.reset(); eqHigh.reset();
    distHold[0] = distHold[1] = distCounter = distToneState[0] = distToneState[1] = 0;
    chorusL.clear(); chorusR.clear(); flangerL.clear(); flangerR.clear();
    chorusFb[0] = chorusFb[1] = flangerFb[0] = flangerFb[1] = 0;
    for (auto& ch : phaserS) std::fill (std::begin (ch), std::end (ch), 0.0f);
    phaserFb[0] = phaserFb[1] = 0;
    delayL.clear(); delayR.clear();
    delayLp[0] = delayLp[1] = delayHp[0] = delayHp[1] = 0;
    delayTime = -1;
    for (auto& d : fdn) d.clear();
    for (auto& d : diffL) d.clear();
    for (auto& d : diffR) d.clear();
    preDelayL.clear(); preDelayR.clear();
    std::fill (std::begin (fdnDamp), std::end (fdnDamp), 0.0f);
    compEnv = compGrDb = 0;
    for (auto& a : fxFilterS) for (auto& s : a) s.reset();
    limEnv = 0; limGain = 1; limGrDb = 0;
}

void EffectsChain::process (float* l, float* r, int n, const float* params, const Order& order, double bpm)
{
    const auto& R = reg();

    for (int slot = 0; slot < numFxTypes; ++slot)
    {
        const int type = order[(size_t) slot];
        if (! juce::isPositiveAndBelow (type, (int) numFxTypes))
            continue;

        const float* p = params + R.fx ((FxType) type, 0);
        const bool enabled = p[0] >= 0.5f;

        if (! enabled)
        {
            wasEnabled[type] = false;
            if (type == fxCompressor) compGrDb = 0;
            if (type == fxLimiter) limGrDb = 0;
            continue;
        }

        if (! wasEnabled[type])
        {
            // Fresh start: no stale tails from the last time the effect was on
            switch (type)
            {
                case fxChorus:  chorusL.clear(); chorusR.clear(); break;
                case fxFlanger: flangerL.clear(); flangerR.clear(); break;
                case fxDelay:   delayL.clear(); delayR.clear(); break;
                case fxReverb:  for (auto& d : fdn) d.clear(); preDelayL.clear(); preDelayR.clear(); break;
                default: break;
            }
            wasEnabled[type] = true;
        }

        switch (type)
        {
            case fxEQ:         processEq (l, r, n, p); break;
            case fxDistortion: processDistortion (l, r, n, p); break;
            case fxChorus:     processChorus (l, r, n, p); break;
            case fxPhaser:     processPhaser (l, r, n, p); break;
            case fxFlanger:    processFlanger (l, r, n, p); break;
            case fxDelay:      processDelay (l, r, n, p, bpm); break;
            case fxReverb:     processReverb (l, r, n, p); break;
            case fxCompressor: processCompressor (l, r, n, p); break;
            case fxFilter:     processFilter (l, r, n, p); break;
            case fxLimiter:    processLimiter (l, r, n, p); break;
            default: break;
        }
    }
}

//==============================================================================
void EffectsChain::processEq (float* l, float* r, int n, const float* p)
{
    bool changed = false;
    for (int i = 0; i < 7; ++i)
        if (p[i + 1] != eqCache[i]) { eqCache[i] = p[i + 1]; changed = true; }

    if (changed)
    {
        eqLow.set (fx::Biquad::LowShelf, p[eqLowFreq], 0.707f, p[eqLowGain], (float) sr);
        eqMid.set (fx::Biquad::Peak, p[eqMidFreq], p[eqMidQ], p[eqMidGain], (float) sr);
        eqHigh.set (fx::Biquad::HighShelf, p[eqHighFreq], 0.707f, p[eqHighGain], (float) sr);
    }

    for (int i = 0; i < n; ++i)
    {
        l[i] = eqHigh.process (0, eqMid.process (0, eqLow.process (0, l[i])));
        r[i] = eqHigh.process (1, eqMid.process (1, eqLow.process (1, r[i])));
    }
}

void EffectsChain::processDistortion (float* l, float* r, int n, const float* p)
{
    const int type = (int) std::lround (p[distType]);
    const float driveDb = p[distDrive];
    const float g = dsp::dbToGain (driveDb);
    const float mix = p[distMix];
    const float toneC = onePoleCoeff (p[distTone], sr);
    const float amount = driveDb / 48.0f;
    const float levels = std::exp2 (16.0f - amount * 14.0f);
    const float holdStep = 1.0f - amount * 0.97f;

    auto shape = [&] (float x, int ch) -> float
    {
        switch (type)
        {
            case 1:  return juce::jlimit (-1.0f, 1.0f, x * g);
            case 2:  return fold (x * g);
            case 3:  return std::round (x * levels) / levels;
            case 4:  return distHold[ch];
            case 5:  { const float y = x * g; return y >= 0.0f ? 1.0f - std::exp (-y) : -(1.0f - std::exp (y)) * 0.85f; }
            case 6:  return std::tanh (x * g + 0.4f) - std::tanh (0.4f);
            default: return std::tanh (x * g);
        }
    };

    for (int i = 0; i < n; ++i)
    {
        if (type == 4)
        {
            distCounter += holdStep;
            if (distCounter >= 1.0f) { distCounter -= 1.0f; distHold[0] = l[i]; distHold[1] = r[i]; }
        }

        float wl = shape (l[i], 0), wr = shape (r[i], 1);
        distToneState[0] += toneC * (wl - distToneState[0]);
        distToneState[1] += toneC * (wr - distToneState[1]);
        wl = distToneState[0]; wr = distToneState[1];
        l[i] += mix * (wl - l[i]);
        r[i] += mix * (wr - r[i]);
    }
}

void EffectsChain::processChorus (float* l, float* r, int n, const float* p)
{
    const int voices = juce::jlimit (1, 4, (int) std::lround (p[choVoices]));
    const double inc = p[choRate] / sr;
    const float base = p[choDelay] * 0.001f * (float) sr;
    const float depth = p[choDepth] * 5.0f * 0.001f * (float) sr;
    const float fb = p[choFeedback];
    const float mix = p[choMix];

    for (int i = 0; i < n; ++i)
    {
        chorusL.push (l[i] + chorusFb[0] * fb);
        chorusR.push (r[i] + chorusFb[1] * fb);

        float wl = 0, wr = 0;
        for (int v = 0; v < voices; ++v)
        {
            const float ph = (float) chorusPhase + (float) v / (float) voices;
            const float ml = std::sin (twoPi * ph), mr = std::sin (twoPi * (ph + 0.25f));
            wl += chorusL.read (juce::jmax (1.0f, base + depth * (0.5f + 0.5f * ml) * (1.0f + 0.15f * (float) v)));
            wr += chorusR.read (juce::jmax (1.0f, base + depth * (0.5f + 0.5f * mr) * (1.0f + 0.15f * (float) v)));
        }
        wl /= (float) voices; wr /= (float) voices;
        chorusFb[0] = wl; chorusFb[1] = wr;

        chorusPhase += inc;
        if (chorusPhase >= 1.0) chorusPhase -= 1.0;

        l[i] += mix * (wl - l[i]);
        r[i] += mix * (wr - r[i]);
    }
}

void EffectsChain::processPhaser (float* l, float* r, int n, const float* p)
{
    const double inc = p[phsRate] / sr;
    const float depth = p[phsDepth], centre = p[phsCentre], fb = p[phsFeedback], mix = p[phsMix];
    constexpr int stages = 6;

    for (int i = 0; i < n; ++i)
    {
        if (phaserCounter-- <= 0)
        {
            phaserCounter = 16;
            for (int c = 0; c < 2; ++c)
            {
                const float lfo = std::sin (twoPi * (float) (phaserPhase + c * 0.25));
                const float f = juce::jlimit (20.0f, (float) sr * 0.45f, centre * std::exp2 (depth * 2.0f * lfo));
                const float g = std::tan (pi * f / (float) sr);
                phaserA[c] = (g - 1.0f) / (g + 1.0f);
            }
        }
        phaserPhase += inc;
        if (phaserPhase >= 1.0) phaserPhase -= 1.0;

        float* io[2] { l + i, r + i };
        for (int c = 0; c < 2; ++c)
        {
            float y = *io[c] + phaserFb[c] * fb;
            for (int s = 0; s < stages; ++s)
            {
                const float out = phaserA[c] * y + phaserS[c][s];
                phaserS[c][s] = y - phaserA[c] * out;
                y = out;
            }
            phaserFb[c] = dsp::fastTanh (y);
            const float wet = 0.5f * (*io[c] + y);
            *io[c] += mix * (wet - *io[c]);
        }
    }
}

void EffectsChain::processFlanger (float* l, float* r, int n, const float* p)
{
    const double inc = p[flgRate] / sr;
    const float base = p[flgDelay] * 0.001f * (float) sr;
    const float depth = p[flgDepth];
    const float fb = p[flgFeedback], mix = p[flgMix];

    for (int i = 0; i < n; ++i)
    {
        const float ml = std::sin (twoPi * (float) flangerPhase), mr = std::sin (twoPi * (float) (flangerPhase + 0.25));
        const float dl = juce::jmax (1.0f, base * (1.0f + depth * 0.9f * ml));
        const float dr = juce::jmax (1.0f, base * (1.0f + depth * 0.9f * mr));

        const float wl = flangerL.read (dl), wr = flangerR.read (dr);
        flangerL.push (l[i] + dsp::fastTanh (wl * fb));
        flangerR.push (r[i] + dsp::fastTanh (wr * fb));

        flangerPhase += inc;
        if (flangerPhase >= 1.0) flangerPhase -= 1.0;

        const float outL = 0.5f * (l[i] + wl), outR = 0.5f * (r[i] + wr);
        l[i] += mix * (outL - l[i]);
        r[i] += mix * (outR - r[i]);
    }
}

void EffectsChain::processDelay (float* l, float* r, int n, const float* p, double bpm)
{
    const bool sync = p[dlySync] >= 0.5f;
    const double seconds = sync ? delayDivisionBeats ((int) std::lround (p[dlyDivision])) * 60.0 / juce::jmax (20.0, bpm)
                                : p[dlyTime] * 0.001;
    const float target = (float) juce::jlimit (1.0, 4.0 * sr, seconds * sr);
    if (delayTime < 0.0f) delayTime = target;

    const int mode = (int) std::lround (p[dlyMode]);
    const float fb = p[dlyFeedback], mix = p[dlyMix];
    const float lpC = onePoleCoeff (p[dlyTone], sr), hpC = onePoleCoeff (60.0f, sr);
    const float smooth = 1.0f - std::exp (-1.0f / (0.05f * (float) sr));

    for (int i = 0; i < n; ++i)
    {
        delayTime += smooth * (target - delayTime);
        float wl = delayL.read (delayTime), wr = delayR.read (delayTime);

        // Feedback tone: LP + gentle HP
        delayLp[0] += lpC * (wl - delayLp[0]); delayLp[1] += lpC * (wr - delayLp[1]);
        delayHp[0] += hpC * (delayLp[0] - delayHp[0]); delayHp[1] += hpC * (delayLp[1] - delayHp[1]);
        const float fl = delayLp[0] - delayHp[0], fr = delayLp[1] - delayHp[1];

        switch (mode)
        {
            case 1:   // ping-pong: mono input into the left line, lines feed each other
                delayL.push (0.5f * (l[i] + r[i]) + dsp::fastTanh (fr * fb));
                delayR.push (dsp::fastTanh (fl * fb));
                break;
            case 2:   // mono
            {
                const float m = 0.5f * (l[i] + r[i]);
                delayL.push (m + dsp::fastTanh (fl * fb));
                delayR.push (m + dsp::fastTanh (fl * fb));
                wr = wl;
                break;
            }
            default:
                delayL.push (l[i] + dsp::fastTanh (fl * fb));
                delayR.push (r[i] + dsp::fastTanh (fr * fb));
                break;
        }

        // Dry stays at full level up to 50 % mix, the wet signal reaches full level at 50 %
        const float dryGain = juce::jmin (1.0f, 2.0f * (1.0f - mix)), wetGain = juce::jmin (1.0f, 2.0f * mix);
        l[i] = l[i] * dryGain + wl * wetGain;
        r[i] = r[i] * dryGain + wr * wetGain;
    }
}

void EffectsChain::processReverb (float* l, float* r, int n, const float* p)
{
    const float size = 0.3f + p[revSize] * 1.9f;
    const float decay = juce::jmax (0.1f, p[revDecay]);
    const float damping = p[revDamping];
    const float width = p[revWidth];
    const float mix = p[revMix];
    const float pre = p[revPreDelay] * 0.001f * (float) sr;
    const float dampC = 1.0f - (0.05f + 0.9f * damping) * 0.9f;   // one-pole LP coefficient in the loop

    float lengths[fdnSize], gains[fdnSize];
    for (int k = 0; k < fdnSize; ++k)
    {
        lengths[k] = fdnMs[k] * size * 0.001f * (float) sr;
        gains[k] = std::pow (10.0f, -3.0f * lengths[k] / (decay * (float) sr));   // RT60
    }

    const float modInc = (float) (0.37 / sr);
    for (int i = 0; i < n; ++i)
    {
        preDelayL.push (l[i]);
        preDelayR.push (r[i]);
        float inL = pre > 0.5f ? preDelayL.read (pre) : l[i];
        float inR = pre > 0.5f ? preDelayR.read (pre) : r[i];

        // Input diffusion: 4 all-passes per side
        for (int d = 0; d < 4; ++d)
        {
            const float dl = diffMs[d] * size * 0.5f * 0.001f * (float) sr;
            const float dr = dl * 1.13f;
            const float vL = diffL[(size_t) d].read (dl), vR = diffR[(size_t) d].read (dr);
            const float g = 0.6f;
            const float wL = inL + g * vL, wR = inR + g * vR;
            diffL[(size_t) d].push (wL);
            diffR[(size_t) d].push (wR);
            inL = vL - g * wL;
            inR = vR - g * wR;
        }

        // Read delay outputs (two lines gently modulated)
        reverbModPhase += modInc;
        if (reverbModPhase >= 1.0) reverbModPhase -= 1.0;
        const float mod = std::sin (twoPi * (float) reverbModPhase) * 6.0f;

        float y[fdnSize];
        for (int k = 0; k < fdnSize; ++k)
        {
            const float len = lengths[k] + (k == 1 ? mod : (k == 5 ? -mod : 0.0f));
            float v = fdn[(size_t) k].read (juce::jmax (1.0f, len)) * gains[k];
            fdnDamp[k] = v + dampC * (fdnDamp[k] - v);
            y[k] = fdnDamp[k];
        }

        // Hadamard mixing (fast Walsh-Hadamard, normalised)
        for (int h = 1; h < fdnSize; h <<= 1)
            for (int a = 0; a < fdnSize; a += h << 1)
                for (int b = a; b < a + h; ++b)
                {
                    const float x0 = y[b], x1 = y[b + h];
                    y[b] = x0 + x1;
                    y[b + h] = x0 - x1;
                }
        const float norm = 1.0f / std::sqrt ((float) fdnSize);

        for (int k = 0; k < fdnSize; ++k)
            fdn[(size_t) k].push (y[k] * norm + ((k & 1) ? inR : inL));

        float wetL = 0, wetR = 0;
        for (int k = 0; k < fdnSize; ++k)
        {
            const float v = fdnDamp[k];
            if (k & 1) wetR += v; else wetL += v;
        }
        wetL *= 0.35f; wetR *= 0.35f;
        const float mid = 0.5f * (wetL + wetR), side = 0.5f * (wetL - wetR) * width;
        wetL = mid + side; wetR = mid - side;

        const float dryGain = juce::jmin (1.0f, 2.0f * (1.0f - mix)), wetGain = juce::jmin (1.0f, 2.0f * mix);
        l[i] = l[i] * dryGain + wetL * wetGain;
        r[i] = r[i] * dryGain + wetR * wetGain;
    }
}

void EffectsChain::processCompressor (float* l, float* r, int n, const float* p)
{
    const float threshold = p[cmpThreshold], ratio = juce::jmax (1.0f, p[cmpRatio]);
    const float attack = std::exp (-1.0f / (juce::jmax (0.05f, p[cmpAttack]) * 0.001f * (float) sr));
    const float release = std::exp (-1.0f / (juce::jmax (1.0f, p[cmpRelease]) * 0.001f * (float) sr));
    const float makeup = dsp::dbToGain (p[cmpMakeup]);
    constexpr float knee = 6.0f;

    float maxGr = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float peak = juce::jmax (std::abs (l[i]), std::abs (r[i]));
        const float levelDb = juce::Decibels::gainToDecibels (peak, -120.0f);

        float over = levelDb - threshold;
        float gr;
        if (over <= -knee * 0.5f)      gr = 0.0f;
        else if (over >= knee * 0.5f)  gr = over * (1.0f - 1.0f / ratio);
        else                           { over += knee * 0.5f; gr = (1.0f - 1.0f / ratio) * over * over / (2.0f * knee); }

        compEnv = gr > compEnv ? gr + attack * (compEnv - gr) : gr + release * (compEnv - gr);
        const float g = dsp::dbToGain (-compEnv) * makeup;
        l[i] *= g;
        r[i] *= g;
        maxGr = juce::jmax (maxGr, compEnv);
    }
    compGrDb = maxGr;
}

void EffectsChain::processFilter (float* l, float* r, int n, const float* p)
{
    const int type = (int) std::lround (p[fflType]);
    const float k = dsp::SvfCoeffs::kFromResonance (p[fflResonance]);
    fxFilterC.set (p[fflCutoff], (float) sr, k);
    const float mix = p[fflMix];
    const bool twoStage = type == 1 || type == 3;

    auto out = [type, &k = fxFilterC.k] (const dsp::SvfState& s, float x)
    {
        switch (type)
        {
            case 0: case 1: return s.lp;
            case 2: case 3: return s.hp;
            case 4:         return s.bp * k;
            default:        return x - k * s.bp;   // notch
        }
    };

    for (int i = 0; i < n; ++i)
    {
        float* io[2] { l + i, r + i };
        for (int c = 0; c < 2; ++c)
        {
            const float x = *io[c];
            fxFilterS[c][0].tick (x, fxFilterC);
            float y = out (fxFilterS[c][0], x);
            if (twoStage)
            {
                fxFilterS[c][1].tick (y, fxFilterC);
                y = out (fxFilterS[c][1], y);
            }
            *io[c] = x + mix * (y - x);
        }
    }
}

void EffectsChain::processLimiter (float* l, float* r, int n, const float* p)
{
    const int mode = (int) std::lround (p[limMode]);
    const float in = dsp::dbToGain (p[limInput]);
    const float ceiling = dsp::dbToGain (p[limCeiling]);

    if (mode == 1)
    {
        for (int i = 0; i < n; ++i)
        {
            l[i] = ceiling * dsp::fastTanh (l[i] * in / ceiling);
            r[i] = ceiling * dsp::fastTanh (r[i] * in / ceiling);
        }
        limGrDb = 0;
        return;
    }

    const float release = std::exp (-1.0f / (juce::jmax (1.0f, p[limRelease]) * 0.001f * (float) sr));
    const float attack = std::exp (-1.0f / (0.0005f * (float) sr));
    float minGain = 1.0f;

    for (int i = 0; i < n; ++i)
    {
        const float xl = l[i] * in, xr = r[i] * in;
        const float peak = juce::jmax (std::abs (xl), std::abs (xr));
        const float target = peak > ceiling ? ceiling / peak : 1.0f;
        limGain = target < limGain ? target + attack * (limGain - target) : target + release * (limGain - target);
        const float g = juce::jmin (limGain, target);   // never let a peak through
        l[i] = juce::jlimit (-ceiling, ceiling, xl * g);
        r[i] = juce::jlimit (-ceiling, ceiling, xr * g);
        minGain = juce::jmin (minGain, g);
    }
    limGrDb = -juce::Decibels::gainToDecibels (minGain, -60.0f);
}
}
