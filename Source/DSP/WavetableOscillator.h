#pragma once

#include "WavetableData.h"
#include "ModulationMatrix.h"

namespace flux
{
/** One wavetable oscillator of one voice, with up to 16 unison voices.

    At control rate, update() builds a band-limited single cycle from the table's
    spectra (frame interpolation + spectral warp + harmonic limit for the current
    pitch) with one inverse FFT - but only when something relevant changed. When it
    changes, the old cycle is cross-faded into the new one over the control block,
    so wavetable scanning is click-free. Per sample, tick() reads the cycle with a
    (warped) phase for every unison voice. */
class WavetableOscillator
{
public:
    static constexpr int maxUnison = UnisonLayout::maxVoices;
    static constexpr int cycleSize = WavetableData::frameSize;

    struct Params
    {
        float wtPos = 0, level = 0.7f, pan = 0, pitch = 60;   // pitch: MIDI note incl. all offsets
        int unison = 1;
        float detune = 20, blend = 0.75f, spread = 0.8f;
        int specMode = 0;
        float specAmt = 0.5f;
        int warpMode = 0;
        float warpAmt = 0.5f;
    };

    void prepare (double sampleRate);

    /** Resets phases for a new note. */
    void noteOn (float startPhase, float randomPhase, juce::Random& rng);

    /** Control-rate update. numSamples: length of the following block (for the cross-fade). */
    void update (const Params& p, const WavetableData* table, CycleFFT& fft, int numSamples);

    /** Mono output of the previous sample (FM / AM source for other oscillators). */
    float getLastMono() const noexcept { return lastMono; }

    /** Renders one sample. mod: value of the warp source (-1..1) for FM / AM / RM. */
    /** Fractional part in [0, 1); NaN and out-of-range values map to 0. Cheaper than
        std::floor on x86 without SSE4.1. */
    static inline float wrap01 (float x) noexcept
    {
        if (! (std::abs (x) < 8388608.0f)) return 0.0f;
        float f = x - (float) (int) x;
        if (f < 0.0f) f += 1.0f;
        return f < 1.0f ? f : 0.0f;
    }

    inline void tick (float mod, float& outL, float& outR) noexcept
    {
        float l = 0.0f, r = 0.0f, mono = 0.0f;
        const float* cur = cycleCur;
        const float* prev = cycleOld;
        const bool fading = xfade < 1.0f;

        for (int u = 0; u < layout.count; ++u)
        {
            float ph = phases[u] + increments[u];
            ph = wrap01 (ph);
            phases[u] = ph;

            float gain = 1.0f;
            float p = ph;
            if (warpMode != warpOff)
                p = wrap01 (warpPhase (ph, mod, gain));   // FM / bend can leave 0..1

            const float pos = p * (float) cycleSize;
            const int i = (int) pos;
            const float f = pos - (float) i;
            float v = cur[i] + f * (cur[i + 1] - cur[i]);
            if (fading)
            {
                const float vo = prev[i] + f * (prev[i + 1] - prev[i]);
                v = vo + xfade * (v - vo);
            }
            v *= gain;

            l += v * layout.gainL[u];
            r += v * layout.gainR[u];
            mono += v * layout.gainMono[u];
        }

        if (fading)
            xfade = juce::jmin (1.0f, xfade + xfadeInc);

        if (warpMode == warpAM)      { const float m = 1.0f - warpAmt + warpAmt * (0.5f + 0.5f * mod); l *= m; r *= m; mono *= m; }
        else if (warpMode == warpRM) { const float m = 1.0f - warpAmt + warpAmt * mod; l *= m; r *= m; mono *= m; }

        lastMono = mono;
        level += levelStep;
        outL = l * level;
        outR = r * level;
    }

    /** UI preview: the single cycle the oscillator would play for these settings
        (spectral + waveform warp applied, FM/AM sources silent). */
    static void renderPreview (const WavetableData& table, float position, int specMode, float specAmt,
                               int warpMode, float warpAmt, CycleFFT& fft, float* out, int numPoints);

    /** Current (modulated) position, for the UI. */
    float getRenderedPosition() const noexcept { return renderedPos; }

private:
    inline float warpPhase (float p, float mod, float& gain) const noexcept
    {
        switch (warpMode)
        {
            case warpSync:
            {
                const float q = p * warpRatio;
                return q - (float) (int) q;
            }
            case warpFormant:
            {
                const float q = p * warpRatio;
                gain = std::sin (p * juce::MathConstants<float>::pi);   // window removes the discontinuity
                return q - (float) (int) q;
            }
            case warpQuantize:
                return std::floor (p * quantSteps) / quantSteps;
            case warpBend:
                return juce::jmin (0.99999f, curve (p));
            case warpSqueeze:
                return p < 0.5f ? 0.5f * curve (2.0f * p)
                                : juce::jmin (0.99999f, 1.0f - 0.5f * curve (2.0f * (1.0f - p)));
            case warpPulseWidth:
                return p < pulseWidth ? p / pulseWidth : 0.0f;
            case warpMirror:
            {
                const float m = p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p;
                return juce::jmin (0.99999f, p + warpAmt * (m * 0.5f - p));
            }
            case warpFM:
            {
                float q = p + warpAmt * 2.0f * mod;
                q -= std::floor (q);
                return juce::jmin (q, 0.99999f);
            }
            default:
                return p;
        }
    }

    /** Rational bend curve (no pow per sample): t(1+b)/(1+bt). */
    inline float curve (float t) const noexcept { return t * (1.0f + bendB) / (1.0f + bendB * t); }

    void renderCycle (const WavetableData& table, float pos, int maxHarmonic, CycleFFT& fft, float* dest);
    void startCrossfade (bool hadCycle, int numSamples) noexcept;

    double sr = 44100.0;
    UnisonLayout layout;
    float phases[maxUnison] {}, increments[maxUnison] {};

    std::vector<float> bufferA, bufferB;

    // Band-limited single frames for the fast path (no spectral warp): moving the
    // wavetable position only mixes these two in the time domain; the FFT runs only
    // when the frame pair, the table or the harmonic limit changes.
    std::vector<float> frameBufA, frameBufB;
    int frameIdxA = -1, frameIdxB = -1;
    const WavetableData* frameTable = nullptr;
    float* cycleCur = nullptr;
    float* cycleOld = nullptr;
    float xfade = 1.0f, xfadeInc = 1.0f;
    std::vector<std::complex<float>> bins, srcBins;
    std::vector<float> magnitudes;

    // Cache key of the rendered cycle
    const WavetableData* renderedTable = nullptr;
    float renderedPos = -1.0f, renderedSpecAmt = -1.0f;
    int renderedSpecMode = -1, renderedMaxHarm = -1;
    unsigned int seed = 1;

    int warpMode = 0;
    float warpAmt = 0, warpRatio = 1, quantSteps = 1024, bendB = 0, pulseWidth = 1;
    float level = 0, levelStep = 0, lastMono = 0;
    bool jumpLevel = true;
};

//==============================================================================
/** Sub oscillator: band-limited (polyBLEP) sine / triangle / square / saw. */
class SubOscillator
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; }
    void noteOn() noexcept { phase = 0.0f; triState = 0.0f; }

    void set (int newShape, float pitch, float level, float pan) noexcept
    {
        shape = newShape;
        inc = (float) (440.0 * std::exp2 ((pitch - 69.0) / 12.0) / sr);
        inc = juce::jmin (inc, 0.45f);
        const float angle = (juce::jlimit (-1.0f, 1.0f, pan) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        gainL = level * std::cos (angle) * juce::MathConstants<float>::sqrt2;
        gainR = level * std::sin (angle) * juce::MathConstants<float>::sqrt2;
    }

    inline float tick() noexcept
    {
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;

        float v;
        switch (shape)
        {
            case 0: v = std::sin (phase * juce::MathConstants<float>::twoPi); break;
            case 1:
            {
                // Integrated band-limited square
                float sq = (phase < 0.5f ? 1.0f : -1.0f) + blep (phase) - blep (std::fmod (phase + 0.5f, 1.0f));
                triState = triState + 4.0f * inc * sq;
                triState *= 0.9995f;
                v = triState;
                break;
            }
            case 2: v = (phase < 0.5f ? 1.0f : -1.0f) + blep (phase) - blep (std::fmod (phase + 0.5f, 1.0f)); v *= 0.7f; break;
            default: v = (2.0f * phase - 1.0f) - blep (phase); v *= 0.8f; break;
        }
        last = v;
        return v;
    }

    float getLast() const noexcept { return last; }
    float getGainL() const noexcept { return gainL; }
    float getGainR() const noexcept { return gainR; }

private:
    inline float blep (float t) const noexcept
    {
        if (t < inc)          { t /= inc; return t + t - t * t - 1.0f; }
        if (t > 1.0f - inc)   { t = (t - 1.0f) / inc; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    double sr = 44100.0;
    int shape = 0;
    float phase = 0, inc = 0.01f, triState = 0, gainL = 0, gainR = 0, last = 0;
};
}
