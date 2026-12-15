#include "FactoryWavetables.h"

#include <functional>
#include <map>
#include <mutex>
#include <random>

namespace flux
{
namespace
{
    constexpr int N = WavetableData::frameSize;
    constexpr int maxHarm = N / 2 - 1;
    constexpr float pi = juce::MathConstants<float>::pi, twoPi = juce::MathConstants<float>::twoPi;

    /** One frame under construction: harmonics (added via harmonic()) plus/or raw samples. */
    struct Frame
    {
        std::vector<std::complex<float>> bins = std::vector<std::complex<float>> ((size_t) WavetableData::numBins);
        std::vector<float> x = std::vector<float> ((size_t) N, 0.0f);
        bool spectral = false;

        /** Adds amp * sin(k*theta + phase). */
        void harmonic (int k, float amp, float phase = 0.0f)
        {
            if (k < 1 || k > maxHarm || amp == 0.0f) return;
            spectral = true;
            if (amp < 0.0f) { amp = -amp; phase += pi; }   // std::polar needs a non-negative magnitude
            bins[(size_t) k] += std::polar (amp * (float) N * 0.5f, phase - pi * 0.5f);
        }

        float theta (int i) const { return twoPi * (float) i / (float) N; }
        float ph (int i) const    { return (float) i / (float) N; }
    };

    using GenFn = std::function<void (Frame&, float t, int frameIndex)>;

    struct Gen
    {
        FactoryWavetableInfo info;
        int frames;
        GenFn fn;
    };

    //--------------------------------------------------------------------------
    // Spectral building blocks
    void saw (Frame& fr, float gain = 1.0f, int limit = maxHarm, float tilt = 0.0f)
    {
        for (int k = 1; k <= limit; ++k)
            fr.harmonic (k, gain / (float) k * std::pow ((float) k, -tilt), (k % 2 == 0) ? pi : 0.0f);
    }

    void square (Frame& fr, float gain = 1.0f, int limit = maxHarm)
    {
        for (int k = 1; k <= limit; k += 2)
            fr.harmonic (k, gain / (float) k);
    }

    void triangle (Frame& fr, float gain = 1.0f)
    {
        for (int k = 1; k <= 255; k += 2)
            fr.harmonic (k, gain / (float) (k * k), ((k / 2) % 2 == 0) ? 0.0f : pi);
    }

    /** Pulse of width w (0..1) as harmonics. */
    void pulse (Frame& fr, float w, float gain = 1.0f)
    {
        for (int k = 1; k <= maxHarm; ++k)
            fr.harmonic (k, gain * 2.0f * std::sin (pi * (float) k * w) / ((float) k * pi), pi * 0.5f - pi * (float) k * w);
    }

    float gaussian (float x, float centre, float width)
    {
        const float d = (x - centre) / width;
        return std::exp (-d * d);
    }

    struct Vowel { float f[3]; float g[3]; };
    const Vowel vowels[5] {
        { { 800, 1150, 2900 }, { 1.0f, 0.50f, 0.10f } },   // A
        { { 400, 2000, 2800 }, { 1.0f, 0.30f, 0.18f } },   // E
        { { 270, 2140, 2950 }, { 1.0f, 0.25f, 0.16f } },   // I
        { { 450,  800, 2830 }, { 1.0f, 0.60f, 0.05f } },   // O
        { { 325,  700, 2530 }, { 1.0f, 0.40f, 0.04f } },   // U
    };

    Vowel vowelAt (float pos)   // 0..4
    {
        pos = juce::jlimit (0.0f, 4.0f, pos);
        const int i = juce::jmin (3, (int) pos);
        const float fr = pos - (float) i;
        Vowel v;
        for (int j = 0; j < 3; ++j)
        {
            v.f[j] = vowels[i].f[j] + fr * (vowels[i + 1].f[j] - vowels[i].f[j]);
            v.g[j] = vowels[i].g[j] + fr * (vowels[i + 1].g[j] - vowels[i].g[j]);
        }
        return v;
    }

    void formant (Frame& fr, const Vowel& v, float f0, float shift = 1.0f, float bw = 90.0f)
    {
        for (int k = 1; k * f0 < 9000.0f && k <= maxHarm; ++k)
        {
            const float hz = (float) k * f0;
            float a = 0.0f;
            for (int j = 0; j < 3; ++j)
                a += v.g[j] * gaussian (hz, v.f[j] * shift, bw * (1.0f + (float) j * 0.6f));
            a += 0.02f / (float) k;
            fr.harmonic (k, a, (k % 2 == 0) ? pi : 0.0f);
        }
    }

    float rnd (std::mt19937& g) { return std::uniform_real_distribution<float> (0.0f, 1.0f) (g); }

    float softSat (float x) { return std::tanh (x); }

    //--------------------------------------------------------------------------
    const std::vector<Gen>& generators()
    {
        static const std::vector<Gen> gens = []
        {
            std::vector<Gen> g;
            auto add = [&] (const char* name, const char* cat, int frames, GenFn fn) { g.push_back ({ { name, cat }, frames, std::move (fn) }); };

            //================================================================ Basic
            add ("Basic Shapes", "Basic", 64, [] (Frame& fr, float t, int)
            {
                // sine -> triangle -> saw -> square, crossfaded in time domain
                const float seg = t * 3.0f;
                const int s = juce::jmin (2, (int) seg);
                const float m = seg - (float) s;
                auto shape = [&fr] (int which, int i)
                {
                    const float p = fr.ph (i);
                    switch (which)
                    {
                        case 0:  return std::sin (twoPi * p);
                        case 1:  return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
                        case 2:  return p < 0.5f ? 2.0f * p : 2.0f * p - 2.0f;
                        default: return p < 0.5f ? 1.0f : -1.0f;
                    }
                };
                for (int i = 0; i < N; ++i)
                    fr.x[(size_t) i] = (1.0f - m) * shape (s, i) + m * shape (s + 1, i);
            });
            add ("Sine", "Basic", 1, [] (Frame& fr, float, int) { fr.harmonic (1, 1.0f); });
            add ("Triangle", "Basic", 1, [] (Frame& fr, float, int) { triangle (fr); });
            add ("Saw", "Basic", 1, [] (Frame& fr, float, int) { saw (fr); });
            add ("Square", "Basic", 1, [] (Frame& fr, float, int) { square (fr); });
            add ("Pulse 25", "Basic", 1, [] (Frame& fr, float, int) { pulse (fr, 0.25f); });
            add ("Pulse 10", "Basic", 1, [] (Frame& fr, float, int) { pulse (fr, 0.10f); });
            add ("Sine to Saw", "Basic", 32, [] (Frame& fr, float t, int)
            {
                const int limit = juce::jmax (1, (int) std::round (std::pow (2.0f, t * 9.0f)));
                saw (fr, 1.0f, limit);
            });

            //================================================================ Analog
            add ("Analog Saw", "Analog", 16, [] (Frame& fr, float t, int f)
            {
                std::mt19937 rng (100u + (unsigned) f);
                for (int k = 1; k <= maxHarm; ++k)
                    fr.harmonic (k, (1.0f / (float) k) * std::exp (-(float) k / (300.0f + 500.0f * t)) * (1.0f + 0.05f * (rnd (rng) - 0.5f)),
                                 (k % 2 == 0 ? pi : 0.0f) + 0.15f * (rnd (rng) - 0.5f) * std::sqrt ((float) k));
            });
            add ("Analog Square", "Analog", 16, [] (Frame& fr, float t, int f)
            {
                std::mt19937 rng (200u + (unsigned) f);
                for (int k = 1; k <= maxHarm; ++k)
                {
                    const float even = (k % 2 == 0) ? 0.04f * (1.0f - t) : 1.0f;   // slight asymmetry -> some even harmonics
                    fr.harmonic (k, even / (float) k * std::exp (-(float) k / 250.0f), 0.1f * (rnd (rng) - 0.5f));
                }
            });
            add ("Warm Saw", "Analog", 64, [] (Frame& fr, float t, int)
            {
                const float cutoff = 4.0f + std::pow (t, 2.0f) * 400.0f;   // in harmonics
                for (int k = 1; k <= maxHarm; ++k)
                    fr.harmonic (k, 1.0f / (float) k / std::sqrt (1.0f + std::pow ((float) k / cutoff, 4.0f)), (k % 2 == 0) ? pi : 0.0f);
            });
            add ("Juno Pulse", "Analog", 32, [] (Frame& fr, float t, int)
            {
                const float w = 0.5f - 0.42f * t;
                for (int i = 0; i < N; ++i)
                {
                    const float p = fr.ph (i);
                    fr.x[(size_t) i] = 0.6f * (p < w ? 1.0f : -1.0f) + 0.4f * (2.0f * p - 1.0f);
                }
            });
            add ("Moog Ramp", "Analog", 32, [] (Frame& fr, float t, int)
            {
                const float drive = 1.0f + 6.0f * t;
                for (int i = 0; i < N; ++i)
                    fr.x[(size_t) i] = softSat (drive * (2.0f * fr.ph (i) - 1.0f)) / softSat (drive);
            });
            add ("Detuned Drift", "Analog", 64, [] (Frame& fr, float t, int)
            {
                // Two saws whose relative phase drifts across the table (beating snapshot)
                for (int k = 1; k <= maxHarm; ++k)
                {
                    const float base = (k % 2 == 0) ? pi : 0.0f;
                    fr.harmonic (k, 0.5f / (float) k, base);
                    fr.harmonic (k, 0.5f / (float) k, base + twoPi * t * (float) k * 0.5f);
                }
            });
            add ("Resonant Sweep", "Analog", 64, [] (Frame& fr, float t, int)
            {
                const float cutoff = 2.0f + std::pow (t, 2.2f) * 200.0f;
                for (int k = 1; k <= maxHarm; ++k)
                {
                    const float x = (float) k / cutoff;
                    const float lp = 1.0f / std::sqrt (1.0f + std::pow (x, 8.0f));
                    const float peak = 3.0f * gaussian ((float) k, cutoff, juce::jmax (1.0f, cutoff * 0.15f));
                    fr.harmonic (k, (lp + peak) / (float) k, (k % 2 == 0) ? pi : 0.0f);
                }
            });

            //================================================================ Digital
            add ("Bitcrush Saw", "Digital", 32, [] (Frame& fr, float t, int)
            {
                const float levels = std::pow (2.0f, 8.0f - 7.0f * t);
                for (int i = 0; i < N; ++i)
                    fr.x[(size_t) i] = std::round ((2.0f * fr.ph (i) - 1.0f) * levels) / levels;
            });
            add ("Hard Sync", "Digital", 64, [] (Frame& fr, float t, int)
            {
                const float ratio = 1.0f + t * 7.0f;
                for (int i = 0; i < N; ++i)
                {
                    const float p = fr.ph (i) * ratio;
                    fr.x[(size_t) i] = 2.0f * (p - std::floor (p)) - 1.0f;
                }
            });
            add ("Metallic FM", "Digital", 64, [] (Frame& fr, float t, int)
            {
                const float index = t * 8.0f;
                for (int i = 0; i < N; ++i)
                    fr.x[(size_t) i] = std::sin (fr.theta (i) + index * std::sin (7.0f * fr.theta (i)));
            });
            add ("FM Bell", "Digital", 64, [] (Frame& fr, float t, int)
            {
                const float index = t * 5.0f;
                for (int i = 0; i < N; ++i)
                    fr.x[(size_t) i] = std::sin (fr.theta (i) + index * std::sin (3.0f * fr.theta (i) + index * 0.3f * std::sin (fr.theta (i))));
            });
            add ("Digital Fold", "Digital", 64, [] (Frame& fr, float t, int)
            {
                const float gain = 1.0f + t * 9.0f;
                for (int i = 0; i < N; ++i)
                    fr.x[(size_t) i] = std::sin (gain * std::sin (fr.theta (i)));
            });
            add ("Downsampled", "Digital", 32, [] (Frame& fr, float t, int)
            {
                const int hold = 1 << juce::jlimit (0, 8, (int) (t * 8.0f));
                for (int i = 0; i < N; ++i)
                {
                    const int j = (i / hold) * hold;
                    fr.x[(size_t) i] = 0.5f * std::sin (fr.theta (j)) + 0.5f * (2.0f * fr.ph (j) - 1.0f);
                }
            });
            add ("Chiptune", "Digital", 16, [] (Frame& fr, float t, int)
            {
                const float widths[] { 0.5f, 0.25f, 0.125f, 0.75f };
                const float w = widths[juce::jlimit (0, 3, (int) (t * 4.0f))];
                const int steps = 16;
                for (int i = 0; i < N; ++i)
                {
                    const float p = std::floor (fr.ph (i) * steps) / steps;
                    fr.x[(size_t) i] = t < 0.75f ? (p < w ? 1.0f : -1.0f)
                                                 : std::round (4.0f * (p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p)) / 4.0f;
                }
            });

            //================================================================ Vocal
            add ("Vowel AEIOU", "Vocal", 64, [] (Frame& fr, float t, int) { formant (fr, vowelAt (t * 4.0f), 110.0f); });
            add ("Formant Male", "Vocal", 32, [] (Frame& fr, float t, int) { formant (fr, vowelAt (t * 4.0f), 98.0f, 0.92f, 70.0f); });
            add ("Formant Female", "Vocal", 32, [] (Frame& fr, float t, int) { formant (fr, vowelAt (t * 4.0f), 220.0f, 1.18f, 120.0f); });
            add ("Choir Ah", "Vocal", 16, [] (Frame& fr, float t, int f)
            {
                std::mt19937 rng (300u + (unsigned) f);
                auto v = vowelAt (0.15f * t);
                for (int k = 1; k * 130.0f < 8000.0f; ++k)
                {
                    const float hz = (float) k * 130.0f;
                    float a = 0.0f;
                    for (int j = 0; j < 3; ++j)
                        a += v.g[j] * gaussian (hz, v.f[j], 140.0f);
                    fr.harmonic (k, a * (0.8f + 0.4f * rnd (rng)) + 0.01f / (float) k, twoPi * rnd (rng));
                }
            });
            add ("Talkbox", "Vocal", 64, [] (Frame& fr, float t, int)
            {
                const auto v = vowelAt (2.0f + 2.0f * std::sin (t * twoPi));
                for (int k = 1; k <= 160; ++k)
                {
                    const float hz = (float) k * 90.0f;
                    float a = 0.0f;
                    for (int j = 0; j < 3; ++j)
                        a += v.g[j] * gaussian (hz, v.f[j], 60.0f);
                    fr.harmonic (k, a + 0.05f / (float) k, (k % 2 == 0) ? pi : 0.0f);   // saw carrier through formants
                }
            });
            add ("Vocal Growl", "Vocal", 64, [] (Frame& fr, float t, int)
            {
                const auto v = vowelAt (4.0f * t);
                for (int k = 1; k <= 200; ++k)
                {
                    const float hz = (float) k * 65.0f;
                    float a = 0.0f;
                    for (int j = 0; j < 3; ++j)
                        a += v.g[j] * gaussian (hz, v.f[j] * (0.8f + 0.5f * t), 50.0f);
                    fr.harmonic (k, a * (1.0f + 0.5f * std::sin ((float) k * 0.7f)) + 0.08f / (float) k, (float) k * t * 2.0f);
                }
            });

            //================================================================ Noise / Texture
            add ("Noise Cycle", "Noise", 64, [] (Frame& fr, float, int f)
            {
                std::mt19937 rng (400u + (unsigned) f);
                for (int k = 1; k <= maxHarm; ++k)
                    fr.harmonic (k, rnd (rng) / std::sqrt ((float) k), twoPi * rnd (rng));
            });
            add ("Grain Dust", "Noise", 32, [] (Frame& fr, float t, int f)
            {
                std::mt19937 rng (500u + (unsigned) f);
                const int grains = 2 + (int) (t * 40.0f);
                for (int gi = 0; gi < grains; ++gi)
                {
                    const int pos = (int) (rnd (rng) * N);
                    const float amp = rnd (rng) * 2.0f - 1.0f;
                    for (int j = 0; j < 64; ++j)
                        fr.x[(size_t) ((pos + j) % N)] += amp * std::exp (-(float) j / 10.0f) * std::sin ((float) j * 1.3f);
                }
            });
            add ("Static Field", "Noise", 32, [] (Frame& fr, float t, int f)
            {
                std::mt19937 rng (600u + (unsigned) f);
                float lp = 0.0f;
                const float coeff = 0.05f + 0.9f * t;
                for (int i = 0; i < N; ++i)
                {
                    lp += coeff * ((rnd (rng) * 2.0f - 1.0f) - lp);
                    fr.x[(size_t) i] = lp + 0.3f * std::sin (fr.theta (i));
                }
            });
            add ("Random Steps", "Noise", 32, [] (Frame& fr, float t, int f)
            {
                std::mt19937 rng (700u + (unsigned) f);
                const int steps = 4 + (int) (t * 60.0f);
                std::vector<float> values ((size_t) steps);
                for (auto& v : values) v = rnd (rng) * 2.0f - 1.0f;
                for (int i = 0; i < N; ++i)
                    fr.x[(size_t) i] = values[(size_t) (i * steps / N)];
            });
            add ("Breath", "Noise", 32, [] (Frame& fr, float t, int f)
            {
                std::mt19937 rng (800u + (unsigned) f);
                const auto v = vowelAt (t * 4.0f);
                for (int k = 1; k <= maxHarm; ++k)
                {
                    const float hz = (float) k * 40.0f;
                    float a = 0.0f;
                    for (int j = 0; j < 3; ++j)
                        a += v.g[j] * gaussian (hz, v.f[j], 300.0f);
                    fr.harmonic (k, (a + 0.02f) * rnd (rng), twoPi * rnd (rng));
                }
            });
            add ("Glitch Table", "Noise", 64, [] (Frame& fr, float, int f)
            {
                std::mt19937 rng (900u + (unsigned) f);
                const int type = (int) (rnd (rng) * 4.0f);
                const float a = 1.0f + rnd (rng) * 12.0f;
                for (int i = 0; i < N; ++i)
                {
                    const float p = fr.ph (i);
                    switch (type)
                    {
                        case 0:  fr.x[(size_t) i] = std::sin (twoPi * p * std::floor (a)); break;
                        case 1:  fr.x[(size_t) i] = std::fmod (p * a, 1.0f) * 2.0f - 1.0f; break;
                        case 2:  fr.x[(size_t) i] = std::sin (twoPi * p + a * std::sin (twoPi * p * 5.0f)); break;
                        default: fr.x[(size_t) i] = (std::fmod (p * a, 1.0f) < 0.5f ? 1.0f : -1.0f) * std::sin (pi * p); break;
                    }
                }
            });

            //================================================================ Harmonic
            add ("Odd Harmonics", "Harmonic", 32, [] (Frame& fr, float t, int)
            {
                const int count = 1 + (int) (t * 63.0f);
                for (int i = 0; i < count; ++i)
                    fr.harmonic (2 * i + 1, 1.0f / (float) (2 * i + 1));
            });
            add ("Even Harmonics", "Harmonic", 32, [] (Frame& fr, float t, int)
            {
                fr.harmonic (1, 1.0f);
                const int count = (int) (t * 64.0f);
                for (int i = 1; i <= count; ++i)
                    fr.harmonic (2 * i, 0.8f / (float) (2 * i));
            });
            add ("Organ Drawbars", "Harmonic", 16, [] (Frame& fr, float, int f)
            {
                // Classic registrations, one per frame
                static const float regs[16][9] {
                    { 8,8,8,0,0,0,0,0,0 }, { 8,8,8,8,8,8,8,8,8 }, { 8,0,8,0,0,0,0,0,8 }, { 0,0,8,8,0,0,0,0,0 },
                    { 8,6,8,0,0,0,0,0,0 }, { 6,8,8,6,0,0,0,0,0 }, { 8,8,8,8,0,0,0,0,0 }, { 0,0,8,0,0,0,0,0,8 },
                    { 8,8,6,8,0,0,0,0,0 }, { 0,0,6,8,8,6,0,0,0 }, { 8,3,8,0,0,3,0,0,0 }, { 8,8,8,8,8,0,0,0,0 },
                    { 0,8,8,8,0,0,0,0,4 }, { 8,8,8,6,6,6,4,4,4 }, { 4,4,8,8,4,4,8,8,8 }, { 8,0,0,0,0,0,0,0,8 } };
                static const int harmonicFor[9] { 1, 3, 2, 4, 6, 8, 10, 12, 16 };   // 16', 5 1/3', 8', 4', ...
                for (int d = 0; d < 9; ++d)
                    fr.harmonic (harmonicFor[d], regs[f][d] / 8.0f);
            });
            add ("Additive Sweep", "Harmonic", 64, [] (Frame& fr, float t, int)
            {
                const int count = 1 + (int) (t * 63.0f);
                for (int k = 1; k <= count; ++k)
                    fr.harmonic (k, 1.0f / std::sqrt ((float) k));
            });
            add ("Octaves", "Harmonic", 32, [] (Frame& fr, float t, int)
            {
                for (int o = 0; o < 9; ++o)
                    fr.harmonic (1 << o, std::exp (-std::pow ((float) o - t * 8.0f, 2.0f) * 0.5f) + (o == 0 ? 0.3f : 0.0f));
            });
            add ("Bell Partials", "Harmonic", 32, [] (Frame& fr, float t, int)
            {
                const int partials[] { 1, 2, 3, 5, 7, 9, 11, 14, 17, 21 };
                const float amps[]   { 1.0f, 0.7f, 0.6f, 0.45f, 0.5f, 0.3f, 0.25f, 0.2f, 0.15f, 0.1f };
                for (int i = 0; i < 10; ++i)
                    fr.harmonic (partials[i], amps[i] * std::exp (-(float) i * (1.0f - t) * 0.6f), (float) i);
            });
            add ("Harmonic Scan", "Harmonic", 64, [] (Frame& fr, float t, int)
            {
                const float centre = 1.0f + t * 32.0f;
                for (int k = 1; k <= 48; ++k)
                    fr.harmonic (k, gaussian ((float) k, centre, 1.2f));
            });

            //================================================================ PWM
            add ("PWM Sweep", "PWM", 64, [] (Frame& fr, float t, int) { pulse (fr, 0.5f - 0.48f * t); });
            add ("PWM Saw", "PWM", 32, [] (Frame& fr, float t, int)
            {
                const float w = 0.5f - 0.45f * t;
                for (int i = 0; i < N; ++i)
                {
                    const float p = fr.ph (i);
                    fr.x[(size_t) i] = (p < w ? 1.0f : -1.0f) * 0.5f + (2.0f * p - 1.0f) * 0.5f;
                }
            });
            add ("Double Pulse", "PWM", 32, [] (Frame& fr, float t, int)
            {
                const float w = 0.05f + 0.2f * t;
                for (int i = 0; i < N; ++i)
                {
                    const float p = fr.ph (i);
                    fr.x[(size_t) i] = ((p < w) || (p >= 0.5f && p < 0.5f + w)) ? 1.0f : -0.3f;
                }
            });
            add ("PWM Soft", "PWM", 32, [] (Frame& fr, float t, int)
            {
                const float w = 0.5f - 0.4f * t;
                for (int k = 1; k <= 64; ++k)
                    fr.harmonic (k, 2.0f * std::sin (pi * (float) k * w) / ((float) k * pi) * std::exp (-(float) k / 24.0f),
                                 pi * 0.5f - pi * (float) k * w);
            });
            add ("Trapezoid", "PWM", 32, [] (Frame& fr, float t, int)
            {
                const float slope = 0.25f - 0.24f * t;
                for (int i = 0; i < N; ++i)
                {
                    const float p = fr.ph (i);
                    const float tri = p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
                    fr.x[(size_t) i] = juce::jlimit (-1.0f, 1.0f, tri * 0.25f / slope);
                }
            });

            //================================================================ Spectral
            add ("Spectral Comb", "Spectral", 64, [] (Frame& fr, float t, int)
            {
                const float spacing = 2.0f + t * 14.0f;
                for (int k = 1; k <= maxHarm; ++k)
                    fr.harmonic (k, (0.5f + 0.5f * std::cos (twoPi * (float) k / spacing)) / (float) k, (k % 2 == 0) ? pi : 0.0f);
            });
            add ("Formant Sweep", "Spectral", 64, [] (Frame& fr, float t, int)
            {
                const float centre = 2.0f + std::pow (t, 1.5f) * 120.0f;
                for (int k = 1; k <= maxHarm; ++k)
                    fr.harmonic (k, 0.15f / (float) k + gaussian ((float) k, centre, 2.0f + centre * 0.1f) / std::sqrt ((float) k), 0.0f);
            });
            add ("Spectral Tilt", "Spectral", 32, [] (Frame& fr, float t, int)
            {
                const float tilt = 2.5f - 2.4f * t;
                for (int k = 1; k <= maxHarm; ++k)
                    fr.harmonic (k, std::pow ((float) k, -tilt), (k % 2 == 0) ? pi : 0.0f);
            });
            add ("Phase Smear", "Spectral", 32, [] (Frame& fr, float t, int)
            {
                for (int k = 1; k <= maxHarm; ++k)
                    fr.harmonic (k, 1.0f / (float) k, (float) (k * k) * t * 0.004f);
            });
            add ("Spectral Peaks", "Spectral", 64, [] (Frame& fr, float t, int)
            {
                const float c1 = 3.0f + t * 40.0f, c2 = 60.0f - t * 50.0f;
                for (int k = 1; k <= 128; ++k)
                    fr.harmonic (k, 0.1f / (float) k + gaussian ((float) k, c1, 1.5f) + 0.7f * gaussian ((float) k, c2, 2.5f));
            });
            add ("Shepard Ladder", "Spectral", 64, [] (Frame& fr, float t, int)
            {
                for (int o = 0; o < 9; ++o)
                {
                    const float pos = (float) o + t;
                    const float env = std::exp (-std::pow ((pos - 4.5f) / 2.0f, 2.0f));
                    const float k = std::pow (2.0f, pos);
                    const int k0 = (int) k;
                    fr.harmonic (k0, env * (1.0f - (k - (float) k0)));
                    fr.harmonic (k0 + 1, env * (k - (float) k0));
                }
            });

            return g;
        }();
        return gens;
    }

    WavetableData::Ptr generate (const Gen& gen)
    {
        CycleFFT fft;
        std::vector<float> all ((size_t) gen.frames * N);
        std::vector<float> tmp ((size_t) N);

        for (int f = 0; f < gen.frames; ++f)
        {
            Frame fr;
            const float t = gen.frames > 1 ? (float) f / (float) (gen.frames - 1) : 0.0f;
            gen.fn (fr, t, f);

            float* dst = all.data() + (size_t) f * N;
            std::copy (fr.x.begin(), fr.x.end(), dst);
            if (fr.spectral)
            {
                fft.inverse (fr.bins.data(), tmp.data());
                for (int i = 0; i < N; ++i)
                    dst[i] += tmp[(size_t) i];
            }
        }

        auto table = WavetableData::fromFrames (gen.info.name, all.data(), gen.frames);
        std::const_pointer_cast<WavetableData> (table)->setFactoryName (gen.info.name);
        return table;
    }
}

//==============================================================================
const std::vector<FactoryWavetableInfo>& factoryWavetables()
{
    static const std::vector<FactoryWavetableInfo> infos = []
    {
        std::vector<FactoryWavetableInfo> v;
        for (const auto& g : generators())
            v.push_back (g.info);
        return v;
    }();
    return infos;
}

juce::StringArray factoryWavetableCategories()
{
    juce::StringArray cats;
    for (const auto& i : factoryWavetables())
        cats.addIfNotAlreadyThere (i.category);
    return cats;
}

WavetableData::Ptr createFactoryWavetable (int index)
{
    static std::mutex mutex;
    static std::map<int, std::weak_ptr<const WavetableData>> cache;

    const auto& gens = generators();
    index = juce::jlimit (0, (int) gens.size() - 1, index);

    const std::lock_guard<std::mutex> lock (mutex);
    if (auto existing = cache[index].lock())
        return existing;

    auto table = generate (gens[(size_t) index]);
    cache[index] = table;
    return table;
}

int findFactoryWavetableIndex (const juce::String& name)
{
    const auto& infos = factoryWavetables();
    for (size_t i = 0; i < infos.size(); ++i)
        if (infos[i].name.equalsIgnoreCase (name.trim()))
            return (int) i;
    return -1;
}

WavetableData::Ptr findFactoryWavetable (const juce::String& name)
{
    const auto i = findFactoryWavetableIndex (name);
    return i >= 0 ? createFactoryWavetable (i) : nullptr;
}

WavetableData::Ptr defaultWavetable()
{
    return createFactoryWavetable (0);   // Basic Shapes
}

WavetableData::Ptr closestFactoryWavetable (const juce::String& foreignName)
{
    auto base = foreignName.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false)
                           .upToLastOccurrenceOf (".", false, false).toLowerCase();
    if (base.isEmpty())
        base = foreignName.toLowerCase();

    if (auto exact = findFactoryWavetable (base))
        return exact;

    struct Rule { const char* keyword; const char* table; };
    static const Rule rules[] {
        { "basic shapes", "Basic Shapes" }, { "basic", "Basic Shapes" }, { "pwm", "PWM Sweep" }, { "pulse", "PWM Sweep" },
        { "sync", "Hard Sync" }, { "saw", "Analog Saw" }, { "square", "Analog Square" }, { "sqr", "Analog Square" },
        { "sin", "Sine" }, { "sub", "Sine" }, { "tri", "Triangle" }, { "vowel", "Vowel AEIOU" }, { "vox", "Vowel AEIOU" },
        { "speak", "Talkbox" }, { "formant", "Formant Sweep" }, { "allophone", "Vowel AEIOU" }, { "choir", "Choir Ah" },
        { "fm", "Metallic FM" }, { "bell", "FM Bell" }, { "fold", "Digital Fold" }, { "8bit", "Bitcrush Saw" },
        { "bit", "Bitcrush Saw" }, { "crush", "Bitcrush Saw" }, { "chip", "Chiptune" }, { "noise", "Noise Cycle" },
        { "organ", "Organ Drawbars" }, { "harm", "Additive Sweep" }, { "spectral", "Spectral Tilt" }, { "monster", "Vocal Growl" },
        { "growl", "Vocal Growl" }, { "squelch", "Resonant Sweep" }, { "acid", "Resonant Sweep" }, { "reso", "Resonant Sweep" },
        { "lpf", "Warm Saw" }, { "mini", "Moog Ramp" }, { "analog", "Analog Saw" }, { "digital", "Glitch Table" },
        { "dist", "Digital Fold" }, { "reese", "Detuned Drift" }, { "comb", "Spectral Comb" },
    };

    for (const auto& r : rules)
        if (base.contains (r.keyword))
            return findFactoryWavetable (r.table);

    return defaultWavetable();
}
}
