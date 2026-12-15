#include "WavetableOscillator.h"

namespace flux
{
namespace
{
    constexpr int numBins = WavetableData::numBins;
    constexpr int maxHarmonic = numBins - 2;   // 1023

    inline float hashToUnit (unsigned int x) noexcept
    {
        x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
        return (float) (x & 0xffffff) / (float) 0xffffff;
    }

    inline std::complex<float> lerpBin (const std::complex<float>* bins, float position) noexcept
    {
        const int i = (int) position;
        if (i >= maxHarmonic) return bins[maxHarmonic];
        const float f = position - (float) i;
        return bins[i] + f * (bins[i + 1] - bins[i]);
    }
}

void WavetableOscillator::prepare (double sampleRate)
{
    sr = sampleRate;
    bufferA.assign ((size_t) cycleSize + 4, 0.0f);
    bufferB.assign ((size_t) cycleSize + 4, 0.0f);
    frameBufA.assign ((size_t) cycleSize + 4, 0.0f);
    frameBufB.assign ((size_t) cycleSize + 4, 0.0f);
    frameIdxA = frameIdxB = -1;
    frameTable = nullptr;
    bins.assign ((size_t) numBins, { 0.0f, 0.0f });
    srcBins.assign ((size_t) numBins, { 0.0f, 0.0f });
    magnitudes.assign ((size_t) numBins + 64, 0.0f);
    cycleCur = bufferA.data();
    cycleOld = bufferB.data();
    renderedTable = nullptr;
    xfade = 1.0f;
    seed = (unsigned int) (reinterpret_cast<uintptr_t> (this) >> 4);
}

void WavetableOscillator::noteOn (float startPhase, float randomPhase, juce::Random& rng)
{
    for (int u = 0; u < maxUnison; ++u)
    {
        float p = startPhase + randomPhase * rng.nextFloat();
        phases[u] = p - std::floor (p);
    }
    lastMono = 0.0f;
    jumpLevel = true;
    xfade = 1.0f;   // no cross-fade from the previous note's cycle
    renderedTable = nullptr;
}

void WavetableOscillator::update (const Params& p, const WavetableData* table, CycleFFT& fft, int numSamples)
{
    layout.compute (p.unison, p.detune, p.blend, p.spread, p.pan);
    const float targetLevel = p.level * p.level;   // perceptual level curve
    if (jumpLevel)
    {
        level = targetLevel;
        levelStep = 0.0f;
        jumpLevel = false;
    }
    else
    {
        levelStep = (targetLevel - level) / (float) juce::jmax (1, numSamples);
    }

    const double freq = 440.0 * std::exp2 ((p.pitch - 69.0) / 12.0);
    float maxDetune = 0.0f;
    for (int u = 0; u < layout.count; ++u)
    {
        increments[u] = (float) juce::jmin (0.49, freq * std::exp2 (layout.detune[u] / 12.0) / sr);
        maxDetune = juce::jmax (maxDetune, layout.detune[u]);
    }

    warpMode = p.warpMode;
    warpAmt = juce::jlimit (0.0f, 1.0f, p.warpAmt);
    float warpFactor = 1.0f;
    switch (warpMode)
    {
        case warpSync:       warpRatio = 1.0f + warpAmt * 15.0f; break;
        case warpFormant:    warpRatio = 1.0f + warpAmt * 7.0f;  warpFactor = warpRatio; break;
        case warpQuantize:   quantSteps = std::exp2 (10.0f - warpAmt * 9.0f); break;
        case warpBend:       bendB = -warpAmt * 0.95f; warpFactor = 1.0f + warpAmt * 4.0f; break;
        case warpSqueeze:    bendB = warpAmt * 20.0f; warpFactor = 1.0f + warpAmt * 4.0f; break;
        case warpPulseWidth: pulseWidth = 1.0f - warpAmt * 0.97f; warpFactor = juce::jmin (8.0f, 1.0f / pulseWidth); break;
        case warpFM:         warpFactor = 1.0f + warpAmt * 4.0f; break;
        default: break;
    }

    const double topFreq = freq * std::exp2 (maxDetune / 12.0) * warpFactor;
    const int maxH = juce::jlimit (1, maxHarmonic, (int) (0.45 * sr / juce::jmax (1.0, topFreq)));

    if (table == nullptr)
        return;

    const float pos = juce::jlimit (0.0f, 1.0f, p.wtPos);
    const bool harmChanged = renderedMaxHarm < 0
                          || (maxH != renderedMaxHarm && (maxH < 24 || std::abs ((float) maxH / (float) renderedMaxHarm - 1.0f) > 0.06f));

    const bool needRender = table != renderedTable || std::abs (pos - renderedPos) > 1.0e-5f
                         || p.specMode != renderedSpecMode || (p.specMode != specOff && std::abs (p.specAmt - renderedSpecAmt) > 1.0e-4f)
                         || harmChanged;

    if (! needRender)
        return;

    const bool hadCycle = renderedTable != nullptr;
    const int hmax = harmChanged ? maxH : renderedMaxHarm;

    if (p.specMode == specOff)
    {
        // Fast path: interpolate two cached band-limited frames in the time domain
        // (identical to interpolating their spectra, which is linear).
        if (table != frameTable || harmChanged || renderedMaxHarm != hmax)
        {
            frameIdxA = frameIdxB = -1;
            frameTable = table;
        }

        const int frames = table->getNumFrames();
        const float fpos = pos * (float) (frames - 1);
        const int i0 = juce::jlimit (0, frames - 1, (int) fpos);
        const int i1 = juce::jmin (frames - 1, i0 + 1);
        const float frac = juce::jlimit (0.0f, 1.0f, fpos - (float) i0);

        auto slotFor = [&] (int idx, int keep) -> const float*
        {
            if (frameIdxA == idx) return frameBufA.data();
            if (frameIdxB == idx) return frameBufB.data();
            const bool useA = frameIdxA != keep;
            float* dst = useA ? frameBufA.data() : frameBufB.data();
            renderedSpecMode = specOff;
            renderCycle (*table, frames > 1 ? (float) idx / (float) (frames - 1) : 0.0f, hmax, fft, dst);
            (useA ? frameIdxA : frameIdxB) = idx;
            return dst;
        };
        const float* fa = slotFor (i0, i1);
        const float* fb = i1 == i0 ? fa : slotFor (i1, i0);

        std::swap (cycleCur, cycleOld);
        juce::FloatVectorOperations::copy (cycleCur, fa, cycleSize + 3);
        if (fb != fa && frac > 0.0f)
            for (int i = 0; i < cycleSize + 3; ++i)
                cycleCur[i] += frac * (fb[i] - fa[i]);
    }
    else
    {
        std::swap (cycleCur, cycleOld);
        renderedSpecMode = p.specMode;
        renderCycle (*table, pos, hmax, fft, cycleCur);
    }

    renderedSpecMode = p.specMode;
    renderedSpecAmt = p.specAmt;
    renderedTable = table;
    renderedPos = pos;
    renderedMaxHarm = hmax;
    startCrossfade (hadCycle, numSamples);
}

void WavetableOscillator::startCrossfade (bool hadCycle, int numSamples) noexcept
{
    if (hadCycle)
    {
        xfade = 0.0f;
        xfadeInc = 1.0f / (float) juce::jmax (1, numSamples);
    }
    else
    {
        xfade = 1.0f;
    }
}

void WavetableOscillator::renderCycle (const WavetableData& table, float pos, int maxH, CycleFFT& fft, float* dest)
{
    const int frames = table.getNumFrames();
    const float fpos = pos * (float) (frames - 1);
    const int i0 = (int) fpos;
    const int i1 = juce::jmin (frames - 1, i0 + 1);
    const float frac = fpos - (float) i0;
    const auto* s0 = table.getSpectrum (i0);
    const auto* s1 = table.getSpectrum (i1);
    const int mode = renderedSpecMode;
    const float a = juce::jlimit (0.0f, 1.0f, renderedSpecAmt);

    // Spectral modes that read the source spectrum at other positions need the full band
    const int srcLimit = maxHarmonic;
    auto* out = bins.data();
    std::fill (bins.begin(), bins.end(), std::complex<float> { 0.0f, 0.0f });

    // 1. Interpolated source spectrum (into a stack copy for the remapping modes)
    auto& src = srcBins;
    if (mode == specTimeSkew)
    {
        const float skew = a * (float) (frames - 1);
        for (int k = 1; k <= maxH; ++k)
        {
            float fp = fpos + skew * (float) k / (float) maxH;
            fp = std::fmod (fp, (float) frames);
            const int j0 = juce::jmin (frames - 1, (int) fp);
            const int j1 = (j0 + 1) % frames;
            const float jf = fp - (float) j0;
            const auto* a0 = table.getSpectrum (j0);
            const auto* a1 = table.getSpectrum (j1);
            src[(size_t) k] = a0[k] + jf * (a1[k] - a0[k]);
        }
    }
    else
    {
        const int limit = (mode == specOff || mode == specLowpass || mode == specHighpass || mode == specRandomAmp
                           || mode == specPhaseDisperse) ? maxH : srcLimit;
        for (int k = 1; k <= limit; ++k)
            src[(size_t) k] = s0[k] + frac * (s1[k] - s0[k]);
        for (int k = limit + 1; k <= maxHarmonic; ++k)
            src[(size_t) k] = { 0.0f, 0.0f };
    }
    src[0] = { 0.0f, 0.0f };

    // 2. Spectral warp
    switch (mode)
    {
        case specVocode:
        {
            // Shift the spectral envelope, keep the harmonic positions and phases
            const float shift = std::exp2 ((a - 0.5f) * 4.0f);
            for (int k = 1; k <= maxH; ++k)
            {
                const float srcPos = (float) k / shift;
                const float mag = srcPos < 1.0f ? std::abs (src[1]) * srcPos : std::abs (lerpBin (src.data(), juce::jmin (srcPos, (float) maxHarmonic)));
                const float ph = std::arg (src[(size_t) k]);
                out[k] = std::polar (srcPos > (float) maxHarmonic ? 0.0f : mag, std::abs (src[(size_t) k]) > 1.0e-9f ? ph : 0.0f);
            }
            break;
        }

        case specFormantScale:
        {
            const float scale = std::exp2 ((a - 0.5f) * 4.0f);
            for (int k = 1; k <= maxH; ++k)
            {
                const float srcPos = (float) k / scale;
                if (srcPos >= 1.0f && srcPos <= (float) maxHarmonic)
                    out[k] = lerpBin (src.data(), srcPos);
            }
            break;
        }

        case specHarmonicStretch:
        {
            const float power = std::exp2 ((a - 0.5f) * 1.2f);
            for (int k = 1; k <= maxHarmonic; ++k)
            {
                const int target = (int) std::lround (std::pow ((float) k, power));
                if (target >= 1 && target <= maxH)
                    out[target] += src[(size_t) k];
                else if (target > maxH)
                    break;
            }
            break;
        }

        case specInharmonicStretch:
        {
            const float c = (a - 0.5f) * 0.03f;
            for (int k = 1; k <= maxHarmonic; ++k)
            {
                const float target = (float) k * (1.0f + c * (float) k);
                if (target < 1.0f) continue;
                if (target > (float) maxH) { if (c >= 0.0f) break; continue; }
                const int t0 = (int) target;
                const float tf = target - (float) t0;
                out[t0] += src[(size_t) k] * (1.0f - tf);
                if (t0 + 1 <= maxH) out[t0 + 1] += src[(size_t) k] * tf;
            }
            break;
        }

        case specSmear:
        {
            // Box blur of magnitudes over a window that grows with the amount; phases kept
            const int w = 1 + (int) (a * 24.0f);
            float running = 0.0f;
            int count = 0;
            auto& mags = magnitudes;
            for (int k = 0; k <= maxHarmonic; ++k)
                mags[(size_t) k] = std::abs (src[(size_t) k]);
            for (int k = 1; k <= juce::jmin (maxH + w, maxHarmonic); ++k)
            {
                running += mags[(size_t) k]; ++count;
                if (k - 2 * w - 1 >= 1) { running -= mags[(size_t) (k - 2 * w - 1)]; --count; }
                const int centre = k - w;
                if (centre >= 1 && centre <= maxH)
                {
                    const float m = running / (float) juce::jmax (1, count);
                    const float mix = juce::jmax (0.0f, mags[(size_t) centre] + a * (m - mags[(size_t) centre]));   // std::polar needs rho >= 0
                    const float ph = std::arg (src[(size_t) centre]) + a * 6.0f * hashToUnit ((unsigned) centre * 977u + seed);
                    out[centre] = std::polar (mix, ph);
                }
            }
            break;
        }

        case specRandomAmp:
            for (int k = 1; k <= maxH; ++k)
                out[k] = src[(size_t) k] * (1.0f - a + a * 2.0f * hashToUnit ((unsigned) k * 2654435761u + seed));
            break;

        case specLowpass:
        {
            const float cutoff = std::exp2 ((1.0f - a) * 10.0f);
            for (int k = 1; k <= maxH; ++k)
            {
                const float x = (float) k / cutoff;
                out[k] = src[(size_t) k] / (1.0f + x * x * x * x);
            }
            break;
        }

        case specHighpass:
        {
            const float cutoff = juce::jmax (0.05f, std::exp2 (a * 6.0f) - 1.0f);   // up to harmonic 63
            for (int k = 1; k <= maxH; ++k)
            {
                const float x = (float) k / cutoff;
                const float x4 = x * x * x * x;
                out[k] = src[(size_t) k] * (x4 / (1.0f + x4));
            }
            break;
        }

        case specPhaseDisperse:
            for (int k = 1; k <= maxH; ++k)
                out[k] = src[(size_t) k] * std::polar (1.0f, a * 0.012f * (float) (k * k));
            break;

        case specShepard:
            for (int k = 1; k <= maxH; ++k)
            {
                out[k] = src[(size_t) k] * (1.0f - a);
                if (k % 2 == 0)
                    out[k] += src[(size_t) (k / 2)] * a;
            }
            break;

        case specTimeSkew:
        case specOff:
        default:
            for (int k = 1; k <= maxH; ++k)
                out[k] = src[(size_t) k];
            break;
    }

    // 3. Band limit, no DC
    out[0] = { 0.0f, 0.0f };
    for (int k = maxH + 1; k < numBins; ++k)
        out[k] = { 0.0f, 0.0f };

    fft.inverse (out, dest);
    dest[cycleSize] = dest[0];
    dest[cycleSize + 1] = dest[1];
    dest[cycleSize + 2] = dest[2];
}

void WavetableOscillator::renderPreview (const WavetableData& table, float position, int specMode, float specAmt,
                                         int warpMode, float warpAmt, CycleFFT& fft, float* out, int numPoints)
{
    WavetableOscillator osc;
    osc.prepare (48000.0);
    Params p;
    p.wtPos = position;
    p.pitch = 12.0f;                 // low note: full harmonic content
    p.specMode = specMode;
    p.specAmt = specAmt;
    p.warpMode = warpMode;
    p.warpAmt = warpAmt;
    osc.update (p, &table, fft, 32);

    for (int i = 0; i < numPoints; ++i)
    {
        float gain = 1.0f;
        const float ph = osc.warpPhase ((float) i / (float) numPoints, 0.0f, gain);
        const float pos = ph * (float) cycleSize;
        const int idx = juce::jlimit (0, cycleSize - 1, (int) pos);
        const float f = pos - (float) idx;
        out[i] = (osc.cycleCur[idx] + f * (osc.cycleCur[idx + 1] - osc.cycleCur[idx])) * gain;
    }
}
}
