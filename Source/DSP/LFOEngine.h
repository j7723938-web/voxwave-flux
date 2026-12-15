#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>
#include <vector>

namespace flux
{
//==============================================================================
/** Custom LFO shape: points (x 0..1, y 0..1 with 1 = top) joined by curved segments.
    The curve of a segment bends it (0 = straight). Rendered to a lookup table for
    the audio thread. */
struct LfoShapeData
{
    struct Point { float x, y, curve; };
    std::vector<Point> points { { 0.0f, 0.0f, 0.0f }, { 0.5f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } };

    static constexpr int lutSize = 1024;
    using Lut = std::array<float, lutSize + 1>;

    void sanitise();
    float evaluate (float x) const;
    void render (Lut& lut) const;

    juce::String toString() const;                      // "x,y,c;x,y,c;..."
    static LfoShapeData fromString (const juce::String&);

    static LfoShapeData forShape (int basicShape);       // editable start points for Sine, Triangle, ...

    bool operator== (const LfoShapeData& o) const;
};

//==============================================================================
/** Per-voice LFO. Output 0..1 (L and R; R is offset by the stereo phase). */
class LfoEngine
{
public:
    enum Mode { Retrigger, FreeRun, OneShot };

    struct Settings
    {
        int shape = 0;
        double cycleSeconds = 0.5;     // computed from rate or tempo
        int mode = Retrigger;
        float phaseOffset = 0, fade = 0, delay = 0, stereo = 0, smooth = 0;
        const LfoShapeData::Lut* customLut = nullptr;
        double globalPhase = 0;        // for FreeRun (host locked / free clock), in cycles
    };

    void prepare (double sampleRate) noexcept { sr = sampleRate; }

    void noteOn (const Settings& s, juce::Random& rng) noexcept
    {
        random = &rng;
        phase = s.mode == FreeRun ? s.globalPhase : 0.0;
        lastCycle = (int64_t) std::floor (phase);
        elapsed = 0.0;
        finished = false;
        holdA = rng.nextFloat(); holdB = rng.nextFloat();
        holdAR = rng.nextFloat(); holdBR = rng.nextFloat();
        first = true;
    }

    /** Advances n samples and updates the outputs. */
    void advance (int n, const Settings& s) noexcept
    {
        elapsed += n / sr;

        if (s.mode == FreeRun)
            phase = s.globalPhase;
        else if (! finished && elapsed > s.delay)
            phase += n / (sr * juce::jmax (0.0005, s.cycleSeconds));

        if (s.mode == OneShot && phase >= 1.0)
        {
            phase = 0.999999;
            finished = true;
        }

        const auto cycle = (int64_t) std::floor (phase);
        if (cycle != lastCycle)
        {
            lastCycle = cycle;
            holdA = holdB;         holdB = random != nullptr ? random->nextFloat() : 0.5f;
            holdAR = holdBR;       holdBR = random != nullptr ? random->nextFloat() : 0.5f;
        }

        const double p = phase + s.phaseOffset;
        float l = evaluate (s, p, false);
        float r = s.stereo != 0.0f ? evaluate (s, p + s.stereo, true) : l;

        // Delay + fade-in: towards the centre (0.5), which is neutral for bipolar routings
        float fadeGain = elapsed < s.delay ? 0.0f : 1.0f;
        if (s.fade > 0.0f && elapsed >= s.delay)
            fadeGain = (float) juce::jmin (1.0, (elapsed - s.delay) / s.fade);
        l = 0.5f + (l - 0.5f) * fadeGain;
        r = 0.5f + (r - 0.5f) * fadeGain;

        if (s.smooth > 0.0f && ! first)
        {
            const float tau = s.smooth * s.smooth * 0.5f;
            const float a = std::exp (-(float) n / (float) (tau * sr + 1.0));
            l = l + a * (outL - l);
            r = r + a * (outR - r);
        }
        first = false;
        outL = l;
        outR = r;
    }

    float getL() const noexcept { return outL; }
    float getR() const noexcept { return outR; }
    double getPhase() const noexcept { return phase; }

    /** Shape value at phase p (0..1), deterministic shapes only (for drawing). */
    static float shapeValue (int shape, float p, const LfoShapeData::Lut* lut) noexcept;

private:
    float evaluate (const Settings& s, double p, bool right) const noexcept
    {
        const float frac = (float) (p - std::floor (p));
        const float a = right ? holdAR : holdA, b = right ? holdBR : holdB;
        switch (s.shape)
        {
            case 5:  return b;                                                    // S&H
            case 6:  return a + (b - a) * (0.5f - 0.5f * std::cos (frac * juce::MathConstants<float>::pi));   // smooth random
            default: return shapeValue (s.shape, frac, s.customLut);
        }
    }

    double sr = 44100.0, phase = 0.0, elapsed = 0.0;
    int64_t lastCycle = 0;
    bool finished = false, first = true;
    float holdA = 0.5f, holdB = 0.5f, holdAR = 0.5f, holdBR = 0.5f;
    float outL = 0.5f, outR = 0.5f;
    juce::Random* random = nullptr;
};

//==============================================================================
/** Per-voice random modulator: Perlin noise, sample & hold, smooth S&H or drift. */
class RandomModulator
{
public:
    enum Style { Perlin, SampleHold, SmoothSampleHold, Drift };

    void prepare (double sampleRate) noexcept { sr = sampleRate; }

    void noteOn (juce::Random& rng) noexcept
    {
        random = &rng;
        phase = rng.nextDouble() * 4.0;
        for (auto& v : values) v = rng.nextFloat();
        for (auto& v : valuesR) v = rng.nextFloat();
        driftL = rng.nextFloat(); driftR = rng.nextFloat();
        lastCycle = (int64_t) std::floor (phase);
        outL = driftL; outR = driftR;
    }

    void advance (int n, int style, double cycleSeconds, bool stereo) noexcept
    {
        const double inc = n / (sr * juce::jmax (0.001, cycleSeconds));
        phase += inc;

        const auto cycle = (int64_t) std::floor (phase);
        while (lastCycle < cycle)
        {
            ++lastCycle;
            for (int i = 0; i < 3; ++i) { values[i] = values[i + 1]; valuesR[i] = valuesR[i + 1]; }
            values[3] = next(); valuesR[3] = next();
        }

        const float f = (float) (phase - std::floor (phase));
        outL = compute (style, f, values, driftL, (float) inc);
        outR = stereo ? compute (style, f, valuesR, driftR, (float) inc) : outL;
    }

    float getL() const noexcept { return outL; }
    float getR() const noexcept { return outR; }

private:
    float next() noexcept { return random != nullptr ? random->nextFloat() : 0.5f; }

    float compute (int style, float f, const float* v, float& drift, float inc) noexcept
    {
        switch (style)
        {
            case SampleHold:       return v[2];
            case SmoothSampleHold: return v[1] + (v[2] - v[1]) * (0.5f - 0.5f * std::cos (f * juce::MathConstants<float>::pi));
            case Drift:
            {
                drift += (next() - 0.5f) * 2.0f * std::sqrt (juce::jmax (inc, 1.0e-6f)) * 0.5f;
                if (drift < 0.0f) drift = -drift;
                if (drift > 1.0f) drift = 2.0f - drift;
                return drift;
            }
            case Perlin:
            default:
            {
                // Catmull-Rom through the last four random points: smooth, natural motion
                const float y0 = v[0], y1 = v[1], y2 = v[2], y3 = v[3];
                const float r = y1 + 0.5f * f * (y2 - y0 + f * (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3 + f * (3.0f * (y1 - y2) + y3 - y0)));
                return juce::jlimit (0.0f, 1.0f, r);
            }
        }
    }

    double sr = 44100.0, phase = 0.0;
    int64_t lastCycle = 0;
    float values[4] { 0.5f, 0.5f, 0.5f, 0.5f }, valuesR[4] { 0.5f, 0.5f, 0.5f, 0.5f };
    float driftL = 0.5f, driftR = 0.5f, outL = 0.5f, outR = 0.5f;
    juce::Random* random = nullptr;
};
}
