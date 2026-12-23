// Port of serum2vital (https://github.com/btesser/serum2vital, GPLv3, commit b67d9d3)
// by btesser: serum1.py, mapping.py, filter_map.py, fx_common.py, serum_tables.py,
// serum_params.py and wavetables.py. Comments quote the original's findings where
// they explain a constant. Serum 2 presets are not handled (serum2.py not ported).

#include "SerumToVital.h"
#include "SerumParams.h"
#include "synth_parameters.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <mutex>
#include <set>
#include <tuple>
#include <map>
#include <optional>
#include <regex>

namespace flux
{
namespace
{
using std::string;

constexpr double pi = 3.14159265358979323846;

// Python's round() rounds halves to even; so does nearbyint in the default mode.
int pyRound (double v) { return (int) std::nearbyint (v); }
double clamp01 (double v) { return std::max (0.0, std::min (1.0, v)); }
double clampD (double v, double lo, double hi) { return std::max (lo, std::min (hi, v)); }
double log2Hz (double hz, double lo) { return std::log2 (std::max (hz, lo)); }
double hzToNote (double hz) { return 69.0 + 12.0 * std::log2 (std::max (hz, 1.0e-6) / 440.0); }

using Table = std::vector<std::pair<double, double>>;

double interp (double x, const Table& points)
{
    if (x <= points.front().first)
        return points.front().second;
    for (size_t i = 1; i < points.size(); ++i)
    {
        const auto [x0, y0] = points[i - 1];
        const auto [x1, y1] = points[i];
        if (x <= x1)
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0);
    }
    return points.back().second;
}

double interpInverse (double y, const Table& points)
{
    if (y <= points.front().second)
        return points.front().first;
    for (size_t i = 1; i < points.size(); ++i)
    {
        const auto [x0, y0] = points[i - 1];
        const auto [x1, y1] = points[i];
        if (y <= y1)
            return y1 > y0 ? x0 + (y - y0) / (y1 - y0) * (x1 - x0) : x1;
    }
    return points.back().first;
}

juce::String fmt2 (double v) { return juce::String (v, 2); }

//==============================================================================
// serum_tables.py
namespace st
{
    const char* const filterNames[] = {
        "MG Low 6", "MG Low 12", "MG Low 18", "MG Low 24", "Low 6", "Low 12", "Low 18", "Low 24",
        "High 6", "High 12", "High 18", "High 24", "Band 12", "Band 24", "Peak 12", "Peak 24", "Notch 12", "Notch 24",
        "LH 6", "LH 12", "LB 12", "LP 12", "LN 12", "HB 12", "HP 12", "HN 12", "BP 12", "BN 12", "PP 12", "PN 12", "NN 12",
        "L/B/H 12", "L/B/H 24", "L/P/H 12", "L/P/H 24", "L/N/H 12", "L/N/H 24", "B/P/N 12", "B/P/N 24",
        "Cmb +", "Cmb -", "Cmb L6+", "Cmb L6-", "Cmb H6+", "Cmb H6-", "Cmb HL6+", "Cmb HL6-",
        "Flg +", "Flg -", "Flg L6+", "Flg L6-", "Flg H6+", "Flg H6-", "Flg HL6+", "Flg HL6-",
        "Phs 12+", "Phs 12-", "Phs 24+", "Phs 24-", "Phs 36+", "Phs 36-", "Phs 48+", "Phs 48-",
        "Phs 48L6+", "Phs 48L6-", "Phs 48H6+", "Phs 48H6-", "Phs 48HL6+", "Phs 48HL6-", "FPhs 12HL6+", "FPhs 12HL6-",
        "Low EQ 6", "Low EQ 12", "Band EQ 12", "High EQ 6", "High EQ 12", "Ring Mod", "Ring Modx2", "SampHold", "SampHold-",
        "Combs", "Allpasses", "Reverb", "French LP", "German LP", "Add Bass", "Formant-I", "Formant-II", "Formant-III",
        "Bandreject", "Dist.Comb 1 LP", "Dist.Comb 1 BP", "Dist.Comb 2 LP", "Dist.Comb 2 BP", "Scream LP", "Scream BP",
    };
    constexpr int numFilters = (int) (sizeof (filterNames) / sizeof (filterNames[0]));

    const char* const warpNames[] = {
        "Off", "Sync", "Sync 1/2 Win.", "Sync Window", "Bend +", "Bend -", "Bend +/-", "PWM", "Asym +", "Asym -", "Asym +/-",
        "Flip", "Mirror", "Remap 1", "Remap 2", "Remap 3", "Remap 4", "Quantize", "FM (from B)", "AM (from B)", "RM (from B)",
        "FM (Noise)", "FM (Sub)", "",
    };
    const char* const distModeNames[] = {
        "Tube", "SoftClip", "HardClip", "Diode 1", "Diode 2", "Lin.Fold", "Sin Fold", "Zero-Square", "Downsample", "Asym",
        "Rectify", "X-Shaper", "X-Shaper (Asym)", "Sine Shaper", "Stomp Box", "Tape Sat.",
    };
    const char* const unisonStackNames[] = { "off", "12 (1x)", "12 (2x)", "12 (3x)", "12+7(1x)", "12+7(2x)", "12+7(3x)", "Center-12", "Center-24" };
    const char* const subShapeNames[] = { "Sine", "RoundRect", "Saw", "Square", "Pulse" };
    const char* const delayModeNames[] = { "Normal", "Ping-Pong", "Tap->Delay" };

    struct Run { int first, last; const char* text; };
    const Run lfoBpmRuns[] = {
        { 0, 13, "32 bar" }, { 14, 29, "16 bar" }, { 30, 46, "8 bar" }, { 47, 62, "4 bar" }, { 63, 78, "2 bar" },
        { 79, 94, "bar" }, { 95, 111, "1/2" }, { 112, 127, "1/4" }, { 128, 143, "1/8" }, { 144, 160, "1/16" },
        { 161, 176, "1/32" }, { 177, 192, "1/64" }, { 193, 208, "1/128" }, { 209, 225, "1/256" }, { 226, 228, "fast" },
    };
    const Run delaySyncRuns[] = {
        { 0, 10, "fast" }, { 11, 31, "1/256" }, { 32, 51, "1/128" }, { 52, 72, "1/64" }, { 73, 93, "1/32" }, { 94, 114, "1/16" },
        { 115, 134, "1/8" }, { 135, 155, "1/4" }, { 156, 176, "1/2" }, { 177, 196, "bar" }, { 197, 217, "2 bar" }, { 218, 228, "4 bar" },
    };

    double lfoHz (double n)             { return 100.0 * std::pow (n, 4); }
    double fxRateHz (double n)          { return 20.0 * std::pow (n, 4); }
    double chaosHz (double n)           { return 1000.0 * std::pow (n, 5); }
    double portamentoSeconds (double n) { return 8.0 * std::pow (n, 5); }
    double cutoffHz (double n)          { return 8.0 * std::pow (22050.0 / 8.0, n); }
    double logHz (double n, double lo, double hi) { return lo * std::pow (hi / lo, n); }
    double masterDb (double n)          { return n <= 0.0 ? -200.0 : 60.0 * std::log10 (n); }
    double compMs (double n)            { return std::max (0.1, 1000.0 * n * n); }
    double delaySeconds (double n)      { return (1.0 + 500.0 * std::pow (n, 4)) / 1000.0; }
    double delayOffset (double n)       { return 0.5 + n; }

    string lfoDivision (int step)
    {
        for (const auto& r : lfoBpmRuns)
            if (r.first <= step && step <= r.last)
                return r.text;
        return "fast";
    }

    string delayDivision (int step)
    {
        for (const auto& r : delaySyncRuns)
            if (r.first <= step && step <= r.last)
                return r.text;
        return "4 bar";
    }

    std::optional<int> indexed (double value, std::initializer_list<int> counts)
    {
        for (int count : counts)
        {
            const double scaled = value * count;
            if (std::abs (scaled - std::nearbyint (scaled)) < 0.02)
                return pyRound (scaled);
        }
        return std::nullopt;
    }
}

//==============================================================================
// serum1.py: reader
struct Blob
{
    const uint8_t* d = nullptr;
    size_t n = 0;

    float f32 (size_t off) const { float v = 0; if (off + 4 <= n) std::memcpy (&v, d + off, 4); return juce::ByteOrder::swapIfBigEndian (v); }
    double f64 (size_t off) const
    {
        uint64_t raw = 0;
        if (off + 8 <= n) std::memcpy (&raw, d + off, 8);
        raw = juce::ByteOrder::swapIfBigEndian (raw);
        double v;
        std::memcpy (&v, &raw, 8);
        return v;
    }
    uint8_t u8 (size_t off) const { return off < n ? d[off] : 0; }
    uint16_t u16 (size_t off) const { return off + 2 <= n ? (uint16_t) (d[off] | (d[off + 1] << 8)) : 0; }
    int32_t i32 (size_t off) const { int32_t v = 0; if (off + 4 <= n) std::memcpy (&v, d + off, 4); return juce::ByteOrder::swapIfBigEndian (v); }
    string cstring (size_t off, size_t length) const
    {
        if (off + length > n)
            return {};
        size_t len = 0;
        while (len < length && d[off + len] != 0)
            ++len;
        return juce::String::fromUTF8 ((const char*) d + off, (int) len).trim().toStdString();
    }
    std::optional<std::vector<double>> doubles (size_t off, size_t count) const
    {
        if (off + count * 8 > n)
            return std::nullopt;
        std::vector<double> v (count);
        for (size_t i = 0; i < count; ++i)
            v[i] = f64 (off + 8 * i);
        return v;
    }
};

constexpr size_t offParamsLow = 0x3460, offParamsHigh = 0x4AE0;
constexpr int numParamsLow = 228;
constexpr size_t offFxOrder = 0x3BE0, offWtA = 0x3C08, offWtB = 0x3E08, offNoise = 0x4008;
constexpr size_t offPresetName = 0x4972, offAuthor = 0x49A0, offMenu = 0x49D0, offMacroNames = 0x4A60, macroNameStride = 0x20;
constexpr size_t classicBlocks[2] { 0x0280, 0x1B70 };
constexpr size_t classicArrayStride = 520, classicArrayLen = 65;
constexpr size_t classicSettings[2] { 0x1AE0, 0x6DB8 };
constexpr size_t classicSettingsFlags = 0x14, classicSettingsEnd = 0x2C;
constexpr size_t newLfoBase = 0x84D8, newLfoStride = 0x2D28, newArrayLen = 480, newOffX = 0xF08, newOffY = 0x1E08, newOffFlags = 0x2D08;
constexpr size_t settingsBases[3] { 0x4C48, 0x4C44, 0x4B9C };
constexpr size_t settingsSize = 0x64;
constexpr size_t offReverbHall = 0x3B04;
constexpr size_t modRecordSize = 40, modMarkerOffset = 0x21;

const std::map<int, string>& modSources()
{
    static const std::map<int, string> m {
        { 1, "mod_wheel" }, { 2, "env_1" }, { 3, "env_2" }, { 4, "env_3" },
        { 5, "lfo_1" }, { 6, "lfo_2" }, { 7, "lfo_3" }, { 8, "lfo_4" }, { 9, "lfo_5" }, { 10, "lfo_6" }, { 11, "lfo_7" }, { 12, "lfo_8" },
        { 13, "velocity" }, { 14, "note" }, { 15, "aftertouch" }, { 16, "poly_aftertouch" }, { 17, "chaos_1" }, { 18, "chaos_2" },
        { 19, "noise_osc" }, { 20, "note_random_1" }, { 21, "note_random_2" }, { 22, "note_alt_1" }, { 23, "note_alt_2" },
        { 24, "macro_1" }, { 25, "macro_2" }, { 26, "macro_3" }, { 27, "macro_4" }, { 28, "pitch_bend" },
        { 29, "mpe_x" }, { 30, "mpe_y" }, { 31, "mpe_z" }, { 32, "release_velocity" }, { 33, "fixed" },
    };
    return m;
}

const char* const fxOrderNames[10] { "distortion", "flanger", "phaser", "chorus", "delay", "compressor", "reverb", "eq", "filter", "hyper" };

struct LfoSettings
{
    bool hzMode = false, dotted = false, triplet = false, anchor = true;
    string mode = "off";
    bool known = true;

    static LfoSettings fromFlags (const int f[6])
    {
        LfoSettings s;
        s.anchor = f[0] == 1;
        s.hzMode = f[1] == 1;
        s.dotted = f[2] == 1;
        s.triplet = f[3] == 1;
        s.mode = (f[4] && f[5]) ? "env" : f[4] ? "trig" : "off";
        return s;
    }
    static LfoSettings unknown() { LfoSettings s; s.known = false; return s; }
};

struct GlobalSettings
{
    bool mono = false, legato = false;
    int polyphony = 8;
    bool portaAlways = false, portaScaled = false, noiseOneShot = false, noisePitchTrack = false, filterKeytrack = false;
    double unisonRange[2] { 2.0, 2.0 };
    string unisonTuning[2] { "Linear", "Linear" };
    bool chaosMono[2] { false, false }, chaosSh[2] { false, false };
    bool reverbHall = true;
    double a4Hz = 440.0;
    int oversampling = 1;
    bool chorusMono = false;
    bool known = true;
};

struct LfoShape
{
    std::vector<double> xs, ys, curves;
    LfoSettings settings;
};

struct ModSlot
{
    int slot = 0, source = 0, auxSource = 0, dest = 0;
    double amount = 0.0, outRange = 1.0;
    bool bipolar = false;

    bool active() const { return std::abs (amount) > 1.0e-6 && source != 0; }
    std::optional<string> sourceName() const
    {
        auto it = modSources().find (source);
        return it != modSources().end() ? std::optional<string> (it->second) : std::nullopt;
    }
    std::optional<string> auxName() const
    {
        if (auxSource == 0)
            return std::nullopt;
        auto it = modSources().find (auxSource);
        return it != modSources().end() ? std::optional<string> (it->second) : std::nullopt;
    }
    std::optional<string> destName() const
    {
        return dest >= 0 && dest < serum::numParams ? std::optional<string> (serum::params[dest].name) : std::nullopt;
    }
};

struct Patch
{
    string name, author, menu;
    string macroNames[4];
    std::vector<double> params;
    string wavetableA, wavetableB, noiseSample;
    std::vector<ModSlot> modSlots;
    std::vector<LfoShape> lfoShapes;
    std::vector<int> fxOrder;     // empty: unknown
    GlobalSettings settings;
    string layout = "classic";

    std::vector<string> fxRack() const
    {
        if (fxOrder.empty())
            return { "hyper", "distortion", "flanger", "phaser", "chorus", "delay", "compressor", "reverb", "eq", "filter" };
        std::vector<std::pair<int, string>> pairs;
        for (int i = 0; i < 10; ++i)
            pairs.push_back ({ fxOrder[(size_t) i], fxOrderNames[i] });
        std::sort (pairs.begin(), pairs.end());
        std::vector<string> rack;
        for (auto& p : pairs)
            rack.push_back (p.second);
        return rack;
    }
};

double normalisedDefault (int index)
{
    const auto& p = serum::params[index];
    if (p.max == p.min)
        return 0.5;
    return ((double) p.defaultValue - p.min) / ((double) p.max - p.min);
}

LfoShape buildShape (const std::optional<std::vector<double>>& curves, const std::optional<std::vector<double>>& xs,
                     const std::optional<std::vector<double>>& ys, const LfoSettings& settings)
{
    LfoShape shape;
    shape.settings = settings;
    if (! xs || ! ys || ! curves)
        return shape;

    size_t count = xs->size();
    for (size_t i = 0; i < xs->size(); ++i)
        if ((*xs)[i] >= 1.0 - 1.0e-9)
        {
            count = i + 1;
            break;
        }
    if (count < 2)
        return shape;
    for (size_t i = 0; i < count; ++i)
        if (! ((*xs)[i] >= -0.001 && (*xs)[i] <= 1.001) || ! ((*ys)[i] >= -0.001 && (*ys)[i] <= 1.001))
            return shape;
    shape.xs.assign (xs->begin(), xs->begin() + (long) count);
    shape.ys.assign (ys->begin(), ys->begin() + (long) count);
    shape.curves.assign (curves->begin(), curves->begin() + (long) std::min (curves->size(), std::max<size_t> (count - 1, 1)));
    return shape;
}

std::vector<LfoShape> readLfos (const Blob& b, string& layout)
{
    std::vector<LfoShape> shapes;
    bool isNew = b.n >= newLfoBase + 8 * newLfoStride;
    if (isNew)
        for (size_t i = classicBlocks[0]; i < classicBlocks[0] + 1024; ++i)
            if (b.u8 (i) != 0)
            {
                isNew = false;
                break;
            }

    if (isNew)
    {
        layout = "new";
        for (size_t lfo = 0; lfo < 8; ++lfo)
        {
            const size_t base = newLfoBase + newLfoStride * lfo;
            int flags[6] {};
            bool valid = base + newOffFlags + 6 <= b.n;
            for (int k = 0; k < 6 && valid; ++k)
            {
                flags[k] = b.u8 (base + newOffFlags + (size_t) k);
                valid = flags[k] == 0 || flags[k] == 1;
            }
            shapes.push_back (buildShape (b.doubles (base + 8, newArrayLen), b.doubles (base + newOffX, newArrayLen),
                                          b.doubles (base + newOffY, newArrayLen), valid ? LfoSettings::fromFlags (flags) : LfoSettings::unknown()));
        }
        return shapes;
    }

    layout = "classic";
    std::vector<LfoSettings> settings;
    for (size_t record : classicSettings)
    {
        const size_t base = record + classicSettingsFlags;
        for (size_t i = 0; i < 4; ++i)
        {
            if (record + classicSettingsEnd > b.n)
            {
                settings.push_back (LfoSettings::unknown());
                continue;
            }
            int flags[6];
            bool valid = true;
            for (size_t k = 0; k < 6; ++k)
            {
                flags[k] = b.u8 (base + 4 * k + i);
                valid = valid && (flags[k] == 0 || flags[k] == 1);
            }
            settings.push_back (valid ? LfoSettings::fromFlags (flags) : LfoSettings::unknown());
        }
    }
    for (size_t block = 0; block < 2; ++block)
        for (size_t lfo = 0; lfo < 4; ++lfo)
        {
            auto array = [&] (size_t slot) { return b.doubles (classicBlocks[block] + classicArrayStride * slot, classicArrayLen); };
            shapes.push_back (buildShape (array (lfo), array (4 + lfo), array (8 + lfo), settings[block * 4 + lfo]));
        }
    return shapes;
}

std::vector<int> readFxOrder (const Blob& b)
{
    if (offFxOrder + 40 > b.n)
        return {};
    std::vector<int> order;
    for (size_t i = 0; i < 10; ++i)
        order.push_back (b.i32 (offFxOrder + 4 * i));
    auto sorted = order;
    std::sort (sorted.begin(), sorted.end());
    for (int i = 0; i < 10; ++i)
        if (sorted[(size_t) i] != i)
            return {};
    return order;
}

std::optional<size_t> settingsBase (const Blob& b)
{
    int bestScore = -1;
    size_t bestBase = 0;
    for (size_t base : settingsBases)
    {
        if (base + settingsSize > b.n)
            continue;
        const double poly = b.f32 (base + 0x2C);
        const int score = (int) (std::abs (b.f32 (base) - 0.5) < 1.0e-5) + (int) (std::abs (b.f32 (base + 0x20) - 0.5) < 1.0e-5)
                        + (int) (std::abs (b.f32 (base + 0x30) - 1.0) < 1.0e-5)
                        + (int) (poly > 0.0 && poly <= 1.0 && std::abs (poly * 31 - std::nearbyint (poly * 31)) < 1.0e-3);
        if (score > bestScore)
        {
            bestScore = score;
            bestBase = base;
        }
    }
    if (bestScore >= 3)
        return bestBase;
    return std::nullopt;
}

GlobalSettings readSettings (const Blob& b)
{
    GlobalSettings s;
    s.reverbHall = (b.n > offReverbHall && (b.u8 (offReverbHall) == 0 || b.u8 (offReverbHall) == 1)) ? b.u8 (offReverbHall) == 1 : true;
    const auto base = settingsBase (b);
    if (! base)
    {
        s.known = false;
        return s;
    }
    const size_t o = *base;
    auto flag = [&] (size_t off) { return b.f32 (o + off) > 0.5f; };
    auto tuning = [&] (size_t off) -> string
    {
        static const char* names[] { "Linear", "Super", "Exp", "Inv", "Random" };
        const int index = pyRound (b.f32 (o + off) * 4.0);
        return index >= 0 && index < 5 ? names[index] : "Linear";
    };
    auto semitones = [&] (size_t off) { return clampD (48.0 * b.f32 (o + off), 0.0, 48.0); };

    s.mono = flag (0x10);
    s.legato = flag (0x14);
    s.polyphony = juce::jlimit (1, 32, pyRound (b.f32 (o + 0x2C) * 31) + 1);
    s.portaAlways = flag (0x18);
    s.portaScaled = flag (0x1C);
    s.noiseOneShot = flag (0x24);
    s.noisePitchTrack = flag (0x28);
    s.filterKeytrack = flag (0x34);
    s.unisonRange[0] = semitones (0x38);
    s.unisonRange[1] = semitones (0x3C);
    s.unisonTuning[0] = tuning (0x08);
    s.unisonTuning[1] = tuning (0x0C);
    s.chaosMono[0] = flag (0x40);
    s.chaosMono[1] = flag (0x44);
    s.chaosSh[0] = flag (0x50);
    s.chaosSh[1] = flag (0x54);
    s.reverbHall = flag (0x5C);
    s.a4Hz = 430.0 + 20.0 * clamp01 (b.f32 (o + 0x00));
    s.oversampling = juce::jlimit (0, 2, pyRound (b.f32 (o + 0x20) * 2));
    s.chorusMono = flag (0x48);
    return s;
}

std::vector<ModSlot> readModSlots (const Blob& b)
{
    std::map<int, ModSlot> slots;
    for (size_t i = 0; i + 2 < b.n; ++i)
    {
        if (b.d[i] != 0x80 || b.d[i + 2] != 0xFF)
            continue;
        const int index = b.d[i + 1];
        if (i < modMarkerOffset)
            continue;
        const size_t base = i - modMarkerOffset;
        if (index > 31 || base + modRecordSize > b.n)
            continue;
        if (index < 16 && base != (size_t) index * modRecordSize)
            continue;
        if (slots.count (index))
            continue;
        const float amount = b.f32 (base + 0x04), outRange = b.f32 (base + 0x08);
        if (! (amount >= -8.0f && amount <= 8.0f))
            continue;
        const int source = b.u16 (base + 0x14), aux = b.u16 (base + 0x16), dest = b.u16 (base + 0x1A);
        if (source > 64 || aux > 64 || dest >= 1024)
            continue;
        ModSlot m;
        m.slot = index + 1;
        m.source = source;
        m.auxSource = aux;
        m.dest = dest;
        m.amount = amount;
        m.outRange = outRange;
        m.bipolar = b.u8 (base + 0x0C) == 1;
        slots[index] = m;
    }
    std::vector<ModSlot> out;
    for (auto& [index, slot] : slots)
        out.push_back (slot);
    return out;
}

bool decompress (const void* data, size_t size, juce::MemoryBlock& out, juce::String& error)
{
    const auto* bytes = static_cast<const uint8_t*> (data);
    if (size == 0) { error = "The file is empty."; return false; }
    if (size < 60 || std::memcmp (bytes, "CcnK", 4) != 0) { error = "Not a VST2 .fxp preset."; return false; }
    if (std::memcmp (bytes + 8, "FPCh", 4) != 0) { error = "This .fxp holds no preset chunk (not a Serum preset)."; return false; }
    if (std::memcmp (bytes + 16, "XfsX", 4) != 0)
    {
        error = "This .fxp belongs to another plugin (id " + juce::String::fromUTF8 ((const char*) bytes + 16, 4) + "), not Serum.";
        return false;
    }
    const uint32_t chunkSize = (uint32_t) bytes[56] << 24 | (uint32_t) bytes[57] << 16 | (uint32_t) bytes[58] << 8 | bytes[59];
    juce::MemoryInputStream in (bytes + 60, std::min<size_t> (size - 60, chunkSize), false);
    juce::GZIPDecompressorInputStream zip (&in, false, juce::GZIPDecompressorInputStream::zlibFormat);
    juce::MemoryOutputStream result (out, false);
    result.writeFromInputStream (zip, 64 * 1024 * 1024);
    result.flush();
    if (out.getSize() == 0) { error = "The preset chunk is damaged (not zlib data)."; return false; }
    return true;
}

bool readPatch (const juce::MemoryBlock& chunk, const juce::String& fileName, Patch& patch, juce::String& error)
{
    Blob b { static_cast<const uint8_t*> (chunk.getData()), chunk.getSize() };
    if (b.n < offParamsLow + numParamsLow * 4)
    {
        error = "The Serum preset is too short to hold its parameters.";
        return false;
    }

    patch.params.resize (serum::numParams);
    for (int i = 0; i < numParamsLow; ++i)
        patch.params[(size_t) i] = b.f32 (offParamsLow + 4 * (size_t) i);
    const int highCount = serum::numParams - numParamsLow;
    const bool hasHigh = b.n >= offParamsHigh + (size_t) highCount * 4;
    for (int i = numParamsLow; i < serum::numParams; ++i)
        patch.params[(size_t) i] = hasHigh ? (double) b.f32 (offParamsHigh + 4 * (size_t) (i - numParamsLow)) : normalisedDefault (i);
    for (auto& v : patch.params)
        v = std::isnan (v) ? 0.0 : clamp01 (v);

    // Older builds wrote the second block before all of its entries existed
    const int unreliableFrom = b.n < 21000 ? numParamsLow : b.n < 28000 ? 260 : b.n < 33000 ? 273 : serum::numParams;
    for (int i = unreliableFrom; i < serum::numParams; ++i)
        patch.params[(size_t) i] = normalisedDefault (i);

    patch.lfoShapes = readLfos (b, patch.layout);
    for (size_t i = 0; i < 4; ++i)
        patch.macroNames[i] = b.cstring (offMacroNames + macroNameStride * i, macroNameStride);
    patch.name = b.cstring (offPresetName, 32);
    if (patch.name.empty())
        patch.name = juce::File::createFileWithoutCheckingPath (fileName).getFileNameWithoutExtension().toStdString();
    patch.author = b.cstring (offAuthor, 48);
    patch.menu = b.cstring (offMenu, 48);
    patch.wavetableA = b.cstring (offWtA, 512);
    patch.wavetableB = b.cstring (offWtB, 512);
    patch.noiseSample = b.cstring (offNoise, 512);
    patch.modSlots = readModSlots (b);
    patch.fxOrder = readFxOrder (b);
    patch.settings = readSettings (b);
    return true;
}

//==============================================================================
// filter_map.py
enum { modelAnalog, modelDirty, modelLadder, modelDigital, modelDiode, modelFormant, modelComb, modelPhaser };
enum { style12, style24, styleNotchBlend, styleNotchSpread, styleBpn };
enum { combLhComb, combLhFlangePos, combLhFlangeNeg, combBandComb, combBandFlangePos, combBandFlangeNeg };
constexpr double blendLow = 0.0, blendBand = 1.0, blendHigh = 2.0, blendNotch = 1.0, bpnBand = 0.0, bpnPeak = 1.0;
constexpr double blendTransposeMax = 84.0, blendTransposeDefault = 42.0, formantTransposeRange = 12.0;
constexpr double cutoffMinNote = 8.0, cutoffMaxNote = 136.0, serumCutoffMaxNote = 135.0;

struct FilterTarget
{
    int model = modelAnalog, style = style12;
    double blend = blendLow;
    string varRole = "none", fidelity = "exact", note;
    std::shared_ptr<FilterTarget> second;
    std::optional<double> formantX, formantY, blendTranspose, mixHint, driveHintDb;
    int resonancePolarity = 1;

    std::vector<std::pair<string, double>> slotParams() const
    {
        std::vector<std::pair<string, double>> p { { "model", model }, { "style", style }, { "blend", blend } };
        if (blendTranspose) p.push_back ({ "blend_transpose", *blendTranspose });
        if (formantX) p.push_back ({ "formant_x", *formantX });
        if (formantY) p.push_back ({ "formant_y", *formantY });
        if (mixHint) p.push_back ({ "mix", *mixHint });
        if (driveHintDb) p.push_back ({ "drive", *driveHintDb });
        return p;
    }
};

const char* const combStyleNames[] { "Low High Comb", "Low High Flange+", "Low High Flange-", "Band Spread Comb", "Band Spread Flange+", "Band Spread Flange-" };
const char* const formantStyleNames[] { "AOIE", "AIUO" };
const char* const svfStyleNames[] { "12dB", "24dB", "Notch Blend", "Notch Spread", "B/P/N" };

int slopeStyle (int slope) { return slope >= 18 ? style24 : style12; }

std::pair<string, string> slopeNote (int slope, const string& family = {})
{
    if (slope == 12 || slope == 24)
        return { "exact", "" };
    const string prefix = family.empty() ? "" : family + " ";
    if (slope == 6)
        return { "approximation", prefix + "6 dB/oct slope rendered with Vital's 12 dB style" };
    return { "approximation", prefix + "18 dB/oct slope rendered with Vital's 24 dB style" };
}

FilterTarget svf (char letter, int slope, int model = modelAnalog)
{
    FilterTarget t;
    t.model = model;
    t.style = slopeStyle (slope);
    std::tie (t.fidelity, t.note) = slopeNote (slope);
    if (letter == 'L') { t.blend = blendLow; return t; }
    if (letter == 'H') { t.blend = blendHigh; return t; }
    if (letter == 'B') { t.blend = blendBand; return t; }
    if (letter == 'P') { t.style = styleBpn; t.blend = bpnPeak; }
    else               { t.style = styleNotchBlend; t.blend = blendNotch; }
    if (slope > 12)
    {
        t.fidelity = "approximation";
        t.note = string ("Vital's ") + svfStyleNames[t.style] + " style is 12 dB only; " + std::to_string (slope) + " dB slope not available";
    }
    return t;
}

FilterTarget ladder (int slope)
{
    FilterTarget t;
    t.model = modelLadder;
    t.style = slopeStyle (slope);
    std::tie (t.fidelity, t.note) = slopeNote (slope, "ladder");
    return t;
}

FilterTarget dual (char primary, char secondary, int slope)
{
    auto t = svf (primary, slope);
    t.varRole = "second_cutoff";
    t.second = std::make_shared<FilterTarget> (svf (secondary, slope));
    return t;
}

FilterTarget morph (const string& letters, int slope)
{
    FilterTarget t;
    t.model = modelAnalog;
    t.varRole = "morph_blend";
    if (letters == "LBH")
    {
        t.style = slopeStyle (slope);
        t.blend = blendLow;
        return t;
    }
    t.fidelity = "approximation";
    if (letters == "LNH")
    {
        t.style = styleNotchBlend;
        t.note = string ("Notch Blend style morphs low -> notch -> high like L/N/H; ") + (slope == 24 ? "12 dB only" : "morph curve may differ");
    }
    else if (letters == "BPN")
    {
        t.style = styleBpn;
        t.blend = bpnBand;
        t.note = string ("B/P/N style morphs band -> peak -> notch like B/P/N; ") + (slope == 24 ? "12 dB only" : "morph curve may differ");
    }
    else
    {
        t.style = slopeStyle (slope);
        t.note = "no low -> peak -> high style in Vital; 12/24 dB blend used (band-pass instead of peak at the middle VAR position)";
    }
    return t;
}

FilterTarget comb (const string& kind, const string& sub, bool positive)
{
    const bool band = sub == "HL6";
    FilterTarget t;
    t.model = modelComb;
    if (kind == "Cmb")
        t.style = band ? combBandComb : combLhComb;
    else
        t.style = band ? (positive ? combBandFlangePos : combBandFlangeNeg) : (positive ? combLhFlangePos : combLhFlangeNeg);
    t.blend = sub == "H6" ? blendHigh : sub == "HL6" ? 0.5 : blendLow;
    string note = string ("Serum ") + (kind == "Cmb" ? "comb" : "flanger") + (sub.empty() ? "" : " with " + sub + " feedback filter") + " -> Vital Comb ";
    if (kind == "Cmb")
        note += positive ? "(polarity folded into resonance)" : "(negative feedback folded into resonance)";
    else
        note += string (combStyleNames[t.style]) + " style";
    if (sub.empty())
        note += "; feedback path is a wide-open low-pass";
    t.varRole = sub.empty() ? "none" : "feedback_filter";
    t.fidelity = "approximation";
    t.note = note;
    t.resonancePolarity = positive ? 1 : -1;
    t.blendTranspose = sub.empty() ? blendTransposeMax : (band ? 0.0 : blendTransposeDefault);
    t.mixHint = 0.5;
    return t;
}

FilterTarget phaser (int poles, const string& sub, bool positive, bool flanger)
{
    const double blend = poles == 12 || poles == 24 ? 0.0 : poles == 36 ? 0.5 : 1.0;
    string note = "Serum " + std::to_string (poles) + "-pole phaser -> Vital Phaser (" + (blend == 0.0 ? "4" : blend == 1.0 ? "8" : "4-8") + " all-pass stages)";
    if (poles == 12)
        note += "; Vital's minimum is 4 stages (2 notches vs Serum's 1)";
    if (! sub.empty())
        note += "; " + sub + " feedback filter has no counterpart in Vital's phaser (VAR dropped)";
    if (flanger)
        note += "; Serum flanger-phaser hybrid rendered as a plain phaser";
    FilterTarget t;
    t.model = modelPhaser;
    t.style = positive ? 0 : 1;
    t.blend = blend;
    t.fidelity = "approximation";
    t.note = note;
    t.mixHint = 0.5;
    return t;
}

FilterTarget eqTarget (const string& band, int slope)
{
    FilterTarget t;
    t.model = modelAnalog;
    t.style = slopeStyle (slope);
    t.blend = band == "Low" ? blendLow : band == "Band" ? blendBand : blendHigh;
    t.varRole = "gain";
    t.fidelity = "approximation";
    t.note = band + " EQ " + std::to_string (slope) + ": voice filters have no shelf gain; approximated by mixing dry with the pass band (boost) or its complement (cut)";
    return t;
}

FilterTarget unsupportedFilter (const string& what)
{
    FilterTarget t;
    t.fidelity = "unsupported";
    t.note = what + " has no Vital filter counterpart; the filter is mixed out (dry)";
    t.mixHint = 0.0;
    return t;
}

FilterTarget formant (int variant)
{
    FilterTarget t;
    t.model = modelFormant;
    t.style = variant == 2 ? 1 : 0;
    t.varRole = "formant";
    t.fidelity = "character";
    t.note = string ("Formant-") + (variant == 1 ? "I" : variant == 2 ? "II" : "III") + ": Serum's cutoff morphs between vowels; mapped onto Vital's "
             + formantStyleNames[t.style] + " vowel square; VAR (formant shift) -> formant transpose";
    t.formantX = 0.5;
    t.formantY = 0.5;
    return t;
}

FilterTarget distComb (int version, const string& pass)
{
    FilterTarget t;
    t.model = modelComb;
    if (pass == "BP") { t.style = combBandComb; t.blend = 0.5; }
    else              { t.style = combLhComb; t.blend = blendLow; }
    t.varRole = "comb_freq";
    t.fidelity = "approximation";
    t.note = "Dist.Comb " + std::to_string (version) + " " + pass + ": comb and pass filter swapped in Vital's Comb; comb frequency (VAR) -> cutoff";
    t.resonancePolarity = version == 1 ? 1 : -1;
    t.blendTranspose = blendTransposeDefault;
    return t;
}

FilterTarget scream (const string& pass)
{
    FilterTarget t;
    t.model = modelDirty;
    t.style = style24;
    t.blend = pass == "BP" ? blendBand : blendLow;
    t.varRole = "scream";
    t.fidelity = "character";
    t.note = "Scream " + pass + ": approximated by Vital's Dirty 24 dB with drive; SCREAM (feedback cutoff) has no counterpart";
    t.driveHintDb = 14.0;
    return t;
}

std::optional<FilterTarget> targetForSerum1Name (const string& name)
{
    std::smatch m;
    static const std::regex reMg ("MG Low (\\d+)"), reSingle ("(Low|High|Band|Peak|Notch) (\\d+)"), reDual ("([LHBPN])([LHBPN]) (\\d+)"),
                            reMorph ("([LHBPN])/([LHBPN])/([LHBPN]) (\\d+)"), reComb ("(Cmb|Flg) (L6|H6|HL6)?([+-])"),
                            rePhs ("(F?)Phs (\\d+)(L6|H6|HL6)?([+-])"), reEq ("(Low|Band|High) EQ (\\d+)"),
                            reDistComb ("Dist\\.Comb ([12]) (LP|BP)"), reScream ("Scream (LP|BP)");
    if (std::regex_match (name, m, reMg))       return ladder (std::stoi (m[1]));
    if (std::regex_match (name, m, reSingle))   return svf (m[1].str()[0], std::stoi (m[2]));
    if (std::regex_match (name, m, reDual))     return dual (m[1].str()[0], m[2].str()[0], std::stoi (m[3]));
    if (std::regex_match (name, m, reMorph))    return morph (m[1].str() + m[2].str() + m[3].str(), std::stoi (m[4]));
    if (std::regex_match (name, m, reComb))     return comb (m[1], m[2].matched ? m[2].str() : "", m[3] == "+");
    if (std::regex_match (name, m, rePhs))      return phaser (std::stoi (m[2]), m[3].matched ? m[3].str() : "", m[4] == "+", m[1].length() > 0);
    if (std::regex_match (name, m, reEq))       return eqTarget (m[1], std::stoi (m[2]));
    if (std::regex_match (name, m, reDistComb)) return distComb (std::stoi (m[1]), m[2]);
    if (std::regex_match (name, m, reScream))   return scream (m[1]);
    if (name == "Ring Mod" || name == "Ring Modx2")
    {
        auto t = unsupportedFilter (name + " (ring modulation at the cutoff frequency)");
        t.note += "; oscillator RM warp gives a similar effect";
        return t;
    }
    if (name == "SampHold" || name == "SampHold-")
        return unsupportedFilter (name + " (sample-and-hold distortion)");
    if (name == "Combs" || name == "Allpasses" || name == "Reverb")
    {
        FilterTarget t;
        t.model = modelComb;
        t.style = combLhComb;
        t.varRole = "damp";
        t.fidelity = "approximation";
        t.note = name + ": Serum's delay/all-pass network approximated by one comb with a low-pass in the feedback; DAMP -> blend transpose";
        t.blendTranspose = blendTransposeMax;
        t.mixHint = 0.5;
        return t;
    }
    if (name == "French LP")
    {
        FilterTarget t;
        t.model = modelDiode;
        t.style = 1;
        t.varRole = "boeuf";
        t.fidelity = "character";
        t.note = "French LP: rendered by Vital's Diode Low Cut; BOEUF (secondary resonance) has no counterpart";
        return t;
    }
    if (name == "German LP")
    {
        FilterTarget t;
        t.model = modelLadder;
        t.style = style24;
        t.fidelity = "approximation";
        t.note = "German LP: clean 4-pole low-pass rendered by Vital's Ladder 24 dB";
        return t;
    }
    if (name == "Add Bass")
    {
        FilterTarget t;
        t.varRole = "thru";
        t.fidelity = "character";
        t.note = "Add Bass: phase-rotated low-pass with drive rendered as Analog 12 dB low-pass; THRU -> filter mix";
        t.driveHintDb = 4.0;
        return t;
    }
    if (name.rfind ("Formant-", 0) == 0)
    {
        const auto v = name.substr (8);
        return formant (v == "I" ? 1 : v == "II" ? 2 : 3);
    }
    if (name == "Bandreject")
    {
        FilterTarget t;
        t.style = styleNotchBlend;
        t.blend = blendNotch;
        t.varRole = "width";
        t.fidelity = "approximation";
        t.note = "Bandreject: Notch Blend at the notch position; WIDTH -> resonance";
        return t;
    }
    return std::nullopt;
}

FilterTarget targetForSerum1 (int index)
{
    if (index >= 0 && index < st::numFilters)
    {
        if (auto t = targetForSerum1Name (st::filterNames[index]))
            return *t;
        return unsupportedFilter (st::filterNames[index]);
    }
    return unsupportedFilter ("filter index " + std::to_string (index));
}

double varToCutoffNote (double var) { return clampD (var * serumCutoffMaxNote, cutoffMinNote, cutoffMaxNote); }

double mapResonance (const FilterTarget& t, double resonance)
{
    resonance = clamp01 (resonance);
    if (t.model == modelComb && t.style % 3 == combLhComb)
        return 0.5 + 0.5 * resonance * (t.resonancePolarity >= 0 ? 1 : -1);
    return resonance;
}

std::vector<std::pair<string, double>> applyVar (const FilterTarget& t, double var, double cutoffNote)
{
    var = clamp01 (var);
    const auto& role = t.varRole;
    if (role == "morph_blend")
        return { { "blend", clampD (2.0 * var, 0.0, 2.0) } };
    if (role == "gain")
    {
        const double gain = 2.0 * var - 1.0, amount = std::abs (gain);
        if (amount < 1.0e-6)
            return { { "mix", 0.0 } };
        if (gain > 0)
            return { { "style", (double) t.style }, { "blend", t.blend }, { "mix", amount } };
        if (t.blend == blendBand)
            return { { "style", (double) styleNotchBlend }, { "blend", blendNotch }, { "mix", amount } };
        return { { "style", (double) t.style }, { "blend", blendHigh - t.blend }, { "mix", amount } };
    }
    if (role == "formant")
        return { { "formant_transpose", (2.0 * var - 1.0) * formantTransposeRange } };
    if (role == "width")
        return { { "resonance", clamp01 (1.0 - var) } };
    if (role == "comb_freq")
    {
        const double combNote = varToCutoffNote (var);
        return { { "cutoff", combNote }, { "blend_transpose", clampD (cutoffNote - combNote, 0.0, blendTransposeMax) } };
    }
    if (role == "feedback_filter")
    {
        if (t.style >= combBandComb)
            return { { "blend", clampD (2.0 * var, 0.0, 2.0) }, { "blend_transpose", 0.0 } };
        return { { "blend_transpose", clampD (varToCutoffNote (var) - cutoffNote, 0.0, blendTransposeMax) } };
    }
    if (role == "thru")
        return { { "mix", clamp01 (1.0 - 0.5 * var) } };
    if (role == "damp")
        return { { "blend", blendLow }, { "blend_transpose", blendTransposeMax * (1.0 - var) } };
    return {};
}

//==============================================================================
// fx_common.py
const char* const vitalEffects[] { "chorus", "compressor", "delay", "distortion", "eq", "filter_fx", "flanger", "phaser", "reverb" };

int vitalEffectIndex (const string& name)
{
    for (int i = 0; i < 9; ++i)
        if (name == vitalEffects[i])
            return i;
    return -1;
}

double encodeEffectOrder (const std::vector<string>& order)
{
    std::vector<int> indices;
    for (auto& n : order)
        indices.push_back (vitalEffectIndex (n));
    long long code = 0;
    for (size_t i = 1; i < indices.size(); ++i)
    {
        int index = 0;
        for (size_t j = 0; j < i; ++j)
            if (indices[i] < indices[j])
                ++index;
        code = code * (long long) (i + 1) + index;
    }
    return (double) code;
}

std::vector<string> vitalChainFromRack (const std::vector<string>& rack)
{
    static const std::map<string, string> serumToVital {
        { "distortion", "distortion" }, { "flanger", "flanger" }, { "phaser", "phaser" }, { "chorus", "chorus" }, { "delay", "delay" },
        { "compressor", "compressor" }, { "reverb", "reverb" }, { "eq", "eq" }, { "filter", "filter_fx" }, { "hyper", "chorus" },
    };
    std::vector<string> chain;
    for (auto& name : rack)
    {
        auto it = serumToVital.find (name);
        const string vital = it != serumToVital.end() ? it->second : name;
        if (vitalEffectIndex (vital) >= 0 && std::find (chain.begin(), chain.end(), vital) == chain.end())
            chain.push_back (vital);
    }
    for (auto* name : vitalEffects)
        if (std::find (chain.begin(), chain.end(), string (name)) == chain.end())
            chain.push_back (name);
    return chain;
}

constexpr int syncFree = 0, syncTempo = 1, syncDotted = 2, syncTriplet = 3;
constexpr double hyperWetScale = 0.55, dimensionWetScale = 0.42;

enum { distSoftClip, distHardClip, distLinearFold, distSineFold, distBitCrush, distDownSample };

string normaliseDistName (const string& name)
{
    string key;
    for (char c : name)
        if (std::isalnum ((unsigned char) c))
            key += (char) std::tolower ((unsigned char) c);
    return key;
}

const std::map<string, std::pair<int, bool>>& distModeToVital()
{
    static const std::map<string, std::pair<int, bool>> m {
        { "tube", { distSoftClip, false } }, { "softclip", { distSoftClip, true } }, { "softsat", { distSoftClip, false } },
        { "overdrive", { distSoftClip, false } }, { "hardclip", { distHardClip, true } }, { "diode1", { distSoftClip, false } },
        { "diode2", { distSoftClip, false } }, { "linfold", { distLinearFold, true } }, { "linearfold", { distLinearFold, true } },
        { "sinfold", { distSineFold, true } }, { "sinefold", { distSineFold, true } }, { "zerosquare", { distHardClip, false } },
        { "downsample", { distDownSample, true } }, { "bitcrush", { distBitCrush, true } }, { "asym", { distSoftClip, false } },
        { "rectify", { distSoftClip, false } }, { "xshaper", { distSoftClip, false } }, { "xshaperasym", { distSoftClip, false } },
        { "sineshaper", { distSineFold, false } }, { "stompbox", { distSoftClip, false } }, { "tapesat", { distSoftClip, false } },
    };
    return m;
}

struct DistSettings { int type; double driveDb; bool exact; };

DistSettings distSettings (const string& modeName, double knob)
{
    static const std::map<string, Table> serumLevel {
        { "tube", { { 0.0, -6.0 }, { 0.25, -4.3 }, { 0.5, -2.0 }, { 0.66, -0.1 }, { 0.75, 1.1 }, { 1.0, 7.3 } } },
        { "softclip", { { 0.0, -6.0 }, { 0.25, -5.6 }, { 0.5, -3.3 }, { 0.66, -0.7 }, { 0.75, 0.8 }, { 1.0, 4.3 } } },
        { "hardclip", { { 0.0, -6.0 }, { 0.25, -5.5 }, { 0.5, -2.5 }, { 0.66, 0.6 }, { 0.75, 2.5 }, { 1.0, 6.0 } } },
        { "diode1", { { 0.0, 5.0 }, { 0.25, 5.1 }, { 0.5, 5.9 }, { 0.66, 6.5 }, { 0.75, 6.7 }, { 1.0, 7.3 } } },
        { "diode2", { { 0.0, 5.6 }, { 0.25, 5.6 }, { 0.5, 5.4 }, { 0.66, 5.1 }, { 0.75, 5.0 }, { 1.0, 4.8 } } },
        { "zerosquare", { { 0.0, -6.1 }, { 0.25, 0.7 }, { 0.5, 4.6 }, { 0.66, 6.1 }, { 0.75, 6.8 }, { 1.0, 7.6 } } },
        { "asym", { { 0.0, -4.4 }, { 0.25, 1.1 }, { 0.5, 5.2 }, { 0.66, 6.2 }, { 0.75, 6.4 }, { 1.0, 6.7 } } },
        { "rectify", { { 0.0, -6.0 }, { 0.25, 1.0 }, { 0.5, 6.4 }, { 0.66, 7.1 }, { 0.75, 7.4 }, { 1.0, 7.7 } } },
        { "xshaper", { { 0.0, -6.0 }, { 0.25, -4.3 }, { 0.5, -2.0 }, { 0.66, -0.1 }, { 0.75, 1.1 }, { 1.0, 7.3 } } },
        { "xshaperasym", { { 0.0, -6.0 }, { 0.25, -4.3 }, { 0.5, -2.0 }, { 0.66, -0.1 }, { 0.75, 1.1 }, { 1.0, 7.3 } } },
        { "stompbox", { { 0.0, -6.0 }, { 0.25, 2.5 }, { 0.5, 4.5 }, { 0.66, 5.0 }, { 0.75, 5.1 }, { 1.0, 5.5 } } },
        { "tapesat", { { 0.0, -6.0 }, { 0.25, -1.2 }, { 0.5, 1.6 }, { 0.66, 2.5 }, { 0.75, 2.8 }, { 1.0, 3.5 } } },
    };
    static const std::map<string, Table> foldDrive {
        { "linfold", { { 0.0, -6.0 }, { 0.25, 21.0 }, { 0.5, 27.0 }, { 0.66, 28.0 }, { 0.75, 29.0 }, { 1.0, 30.0 } } },
        { "linearfold", { { 0.0, -6.0 }, { 0.25, 21.0 }, { 0.5, 27.0 }, { 0.66, 28.0 }, { 0.75, 29.0 }, { 1.0, 30.0 } } },
        { "sinfold", { { 0.0, -6.0 }, { 0.25, 18.0 }, { 0.5, 19.0 }, { 0.66, 21.0 }, { 0.75, 21.0 }, { 1.0, 22.0 } } },
        { "sinefold", { { 0.0, -6.0 }, { 0.25, 18.0 }, { 0.5, 19.0 }, { 0.66, 21.0 }, { 0.75, 21.0 }, { 1.0, 22.0 } } },
        { "sineshaper", { { 0.0, 0.0 }, { 0.25, 6.0 }, { 0.5, 9.0 }, { 0.66, 18.0 }, { 0.75, 21.0 }, { 1.0, 21.0 } } },
    };
    static const std::map<int, Table> vitalDriveLevel {
        { distSoftClip, { { -30.0, -30.0 }, { 0.0, -0.5 }, { 3.0, 2.0 }, { 6.0, 4.2 }, { 9.0, 6.0 }, { 12.0, 7.3 }, { 15.0, 8.1 },
                          { 18.0, 8.7 }, { 21.0, 9.0 }, { 24.0, 9.3 }, { 27.0, 9.4 }, { 30.0, 9.5 } } },
        { distHardClip, { { -30.0, -30.0 }, { 0.0, 0.0 }, { 3.0, 3.0 }, { 6.0, 5.9 }, { 9.0, 7.4 }, { 12.0, 8.2 }, { 15.0, 8.7 },
                          { 18.0, 9.1 }, { 21.0, 9.3 }, { 24.0, 9.4 }, { 27.0, 9.5 }, { 30.0, 9.6 } } },
    };

    const auto key = normaliseDistName (modeName);
    knob = clamp01 (knob);
    auto it = distModeToVital().find (key);
    const auto [type, exact] = it != distModeToVital().end() ? it->second : std::pair<int, bool> { distSoftClip, false };
    if (auto f = foldDrive.find (key); f != foldDrive.end())
        return { type, interp (knob, f->second), exact };
    if (key == "downsample")
        return { distDownSample, -27.0 + 40.0 * knob, exact };
    if (key == "bitcrush")
        return { distBitCrush, -30.0 + 45.0 * knob, exact };
    auto levelTable = serumLevel.find (key);
    const double level = interp (knob, levelTable != serumLevel.end() ? levelTable->second : serumLevel.at ("tube"));
    auto vt = vitalDriveLevel.find (type);
    const auto& table = vt != vitalDriveLevel.end() ? vt->second : vitalDriveLevel.at (distSoftClip);
    return { type, clampD (interpInverse (level, table), -30.0, 30.0), exact };
}

const std::vector<std::tuple<double, double, double>>& compThresholdTable();

double compThresholdDb (double knob)
{
    static const Table t {
        { 0.000, 0.0 }, { 0.048, -1.3 }, { 0.096, -2.6 }, { 0.145, -4.1 }, { 0.193, -5.6 }, { 0.241, -7.2 }, { 0.289, -8.9 },
        { 0.338, -10.7 }, { 0.386, -12.7 }, { 0.434, -14.8 }, { 0.482, -17.2 }, { 0.531, -19.7 }, { 0.579, -22.5 }, { 0.627, -25.7 },
        { 0.675, -29.3 }, { 0.724, -33.5 }, { 0.772, -38.5 }, { 0.820, -44.7 }, { 0.868, -52.8 }, { 0.917, -64.7 }, { 0.965, -87.1 },
        { 1.000, -120.0 },
    };
    knob = clamp01 (knob);
    for (size_t i = 1; i < t.size(); ++i)
        if (knob <= t[i].first)
        {
            const double span = t[i].first - t[i - 1].first;
            const double f = span > 0.0 ? (knob - t[i - 1].first) / span : 0.0;
            return t[i - 1].second + f * (t[i].second - t[i - 1].second);
        }
    return -120.0;
}

constexpr double compThresholdOffsetDb = 12.0;

double compTimeToVital (double ms, bool attack)
{
    const double base = attack ? 1.4 : 28.0;
    return clamp01 ((std::log (std::max (ms, 0.05) / base) + 4.0) / 8.0);
}

double compMakeupDb (double knob) { return 20.0 * std::log10 (1.0 + 31.0 * std::pow (clamp01 (knob), 2)); }

double serumWetGain (double wet) { return std::pow (std::sin (0.5 * pi * clamp01 (wet)), 2); }
double serumWetToVital (double wet, double scale = 1.0) { return 2.0 / pi * std::asin (clamp01 (scale * serumWetGain (wet))); }

std::pair<int, int> syncedDelay (int tempoIndex, double multiplier, int lo = 4, int hi = 12)
{
    double bestErr = 1.0e30;
    int bestSync = syncTempo, bestIndex = lo;
    bool first = true;
    for (int index = lo; index <= hi; ++index)
        for (auto [sync, m] : { std::pair<int, double> { syncTempo, 1.0 }, { syncDotted, 1.5 }, { syncTriplet, 2.0 / 3.0 } })
        {
            const double relative = std::pow (2.0, tempoIndex - index) * m;
            const double err = std::abs (std::log (relative / std::max (multiplier, 1.0e-3)));
            if (first || err < bestErr - 1.0e-9)
            {
                bestErr = err;
                bestSync = sync;
                bestIndex = index;
                first = false;
            }
        }
    return { bestSync, bestIndex };
}

std::pair<double, double> chorusLowpass (double hz)
{
    const double lp = hzToNote (clampD (hz, 30.0, 20000.0));
    const double hp = hzToNote (20.0);
    return { (lp + hp) / 2.0, clamp01 ((lp - hp) / 2.0 / 96.0) };
}

std::pair<int, int> fxRateSync (int step)
{
    static const int runs[][3] {   // first knob step, tempo index, sync mode
        { 0, 0, syncTempo }, { 4, 2, syncDotted }, { 12, 1, syncTriplet }, { 19, 2, syncTempo }, { 27, 3, syncDotted }, { 35, 2, syncTriplet },
        { 42, 3, syncTempo }, { 50, 4, syncDotted }, { 57, 3, syncTriplet }, { 65, 4, syncTempo }, { 73, 5, syncDotted }, { 80, 4, syncTriplet },
        { 88, 5, syncTempo }, { 95, 6, syncDotted }, { 103, 5, syncTriplet }, { 111, 6, syncTempo }, { 118, 7, syncDotted }, { 126, 6, syncTriplet },
        { 133, 7, syncTempo }, { 141, 8, syncDotted }, { 149, 7, syncTriplet }, { 156, 8, syncTempo }, { 164, 9, syncDotted }, { 171, 8, syncTriplet },
        { 179, 9, syncTempo }, { 187, 10, syncDotted }, { 194, 9, syncTriplet }, { 202, 10, syncTempo }, { 209, 11, syncDotted },
        { 217, 10, syncTriplet }, { 225, 11, syncTempo },
    };
    int sync = syncTempo, tempo = 0;
    for (auto& r : runs)
        if (step >= r[0])
        {
            sync = r[2];
            tempo = r[1];
        }
    return { sync, tempo };
}

double eqResonance (double q, const string& kind)
{
    if (kind == "peak") return clamp01 (interp (q, { { 0.2, 0.0 }, { 0.6, 0.8 }, { 0.9, 1.0 } }));
    if (kind == "pass") return clamp01 (interp (q, { { 0.2, 0.0 }, { 0.6, 0.7 }, { 0.9, 0.93 }, { 1.0, 1.0 } }));
    return 0.0;
}
constexpr double eqShelfShiftSemitones = -6.0;

double serum1ReverbRt60 (double size, double decaySeconds)
{
    const double floor = interp (clamp01 (size), { { 0.1, 0.7 }, { 0.2, 0.88 }, { 0.35, 1.14 }, { 0.5, 1.81 }, { 0.65, 3.2 }, { 0.8, 5.3 }, { 1.0, 7.0 } });
    if (decaySeconds >= 12.4)
        return 60.0;
    return std::min (60.0, std::max (floor, 2000.0 / std::pow (12.5 - decaySeconds, 3)));
}

double vitalDecayForRt60 (double rt60, double size)
{
    const double factor = interp (clamp01 (size), { { 0.0, 1.52 }, { 0.25, 1.16 }, { 0.35, 1.0 }, { 0.5, 0.9 }, { 0.75, 0.81 }, { 1.0, 0.76 } });
    const double seconds = std::max (0.05, rt60) / (1.45 * factor);
    return clampD (std::log2 (seconds), -6.0, 6.0);
}

std::pair<double, double> reverbTone (double hicut, double locut) { return { 128.0 - 35.0 * clamp01 (hicut), 30.0 + 60.0 * clamp01 (locut) }; }

double mbRatioScale (double ratio) { return clamp01 (ratio / 0.75); }

std::map<string, double> mbBandSettings (double thresholdDb, double ratio, const string& band)
{
    static const std::map<string, double> trim { { "low", -1.5 }, { "band", -3.5 }, { "high", 1.5 } };
    const double scale = mbRatioScale (ratio);
    const double upper = clampD (thresholdDb + 3.0, -80.0, 0.0);
    const double thresholdGain = std::max (-22.0, scale * 0.85 * std::min (0.0, thresholdDb - (-17.6)));
    const double gain = scale * trim.at (band) + (1.0 - scale) * 1.9 + thresholdGain;
    return { { "upper_threshold", upper }, { "lower_threshold", std::max (-80.0, upper - 5.0) },
             { "upper_ratio", clamp01 (ratio) }, { "lower_ratio", 0.8 * scale }, { "gain", gain } };
}

double mbBandGainDb (double percent) { return clampD (33.0 * std::log10 (std::max (percent, 5.0) / 100.0), -12.0, 10.0); }

constexpr double phaserOffsetPer180 = 0.02, flangerOffsetPer180 = 0.1, flangerCenterNote = 34.0;

//==============================================================================
// mapping.py
constexpr double envTimeScale = 2.37842, envHoldMax = 1.4142135624, envCurveScale = 17.5;

double envPower (double curve, const string& stage, bool amplitude)
{
    double base = -envCurveScale * (curve - 0.5);
    if (amplitude)
        base += stage == "attack" ? 3.0 : 2.0;
    return clampD (base, -20.0, 20.0);
}

int vitalTempo (const string& division)
{
    static const std::map<string, int> m {
        { "32 bar", 1 }, { "16 bar", 2 }, { "8 bar", 3 }, { "4 bar", 4 }, { "2 bar", 5 }, { "bar", 6 }, { "1/2", 7 }, { "1/4", 8 },
        { "1/8", 9 }, { "1/16", 10 }, { "1/32", 11 }, { "1/64", 12 }, { "1/128", 12 }, { "1/256", 12 }, { "fast", 12 },
    };
    auto it = m.find (division);
    return it != m.end() ? it->second : 8;
}

bool tempoTooFast (const string& d) { return d == "1/128" || d == "1/256" || d == "fast"; }

struct Warp { int type; const char* transform; bool exact; };
const std::map<string, Warp>& warpToVital()
{
    static const std::map<string, Warp> m {
        { "Off", { 0, "zero", true } }, { "Sync", { 1, "sync", true } }, { "Sync 1/2 Win.", { 1, "sync", false } },
        { "Sync Window", { 2, "sync", false } }, { "Bend +", { 5, "half_up", false } }, { "Bend -", { 5, "half_down", false } },
        { "Bend +/-", { 5, "same", false } }, { "PWM", { 6, "same", true } }, { "Asym +", { 4, "half_up", false } },
        { "Asym -", { 4, "half_down", false } }, { "Asym +/-", { 4, "same", false } }, { "Quantize", { 3, "same", true } },
        { "FM (from B)", { 7, "fm", true } }, { "AM (from B)", { 10, "same", false } }, { "RM (from B)", { 10, "same", true } },
        { "FM (Noise)", { 9, "fm", true } }, { "FM (Sub)", { 8, "fm_sub", true } },
    };
    return m;
}

double warpAmount (const string& transform, double amount)
{
    if (transform == "zero") return 0.0;
    if (transform == "half_up") return 0.5 + 0.5 * amount;
    if (transform == "half_down") return 0.5 - 0.5 * amount;
    if (transform == "fm") return std::pow (amount, 0.8);
    if (transform == "fm_sub") return std::min (1.0, 1.5 * amount);
    if (transform == "fm_osc") return std::pow (amount, 1.5);
    if (transform == "sync") return std::min (1.0, 1.3 * amount);
    return amount;
}

const std::map<string, std::pair<int, bool>>& stackToVital()
{
    static const std::map<string, std::pair<int, bool>> m {
        { "off", { 0, true } }, { "12 (1x)", { 3, true } }, { "12 (2x)", { 4, true } }, { "12 (3x)", { 4, false } },
        { "12+7(1x)", { 5, true } }, { "12+7(2x)", { 6, true } }, { "12+7(3x)", { 6, false } }, { "Center-12", { 1, true } }, { "Center-24", { 2, true } },
    };
    return m;
}

const std::map<string, std::optional<string>>& sourceToVital()
{
    static const std::map<string, std::optional<string>> m = []
    {
        std::map<string, std::optional<string>> s {
            { "env_1", "env_1" }, { "env_2", "env_2" }, { "env_3", "env_3" }, { "env_4", "env_4" },
            { "mod_wheel", "mod_wheel" }, { "velocity", "velocity" }, { "note", "note" }, { "aftertouch", "aftertouch" },
            { "poly_aftertouch", "aftertouch" }, { "pitch_bend", "pitch_wheel" }, { "chaos_1", "random_1" }, { "chaos_2", "random_2" },
            { "note_random_1", "random" }, { "note_random_2", "random" }, { "release_velocity", "lift" }, { "mpe_y", "slide" },
            { "mpe_z", "aftertouch" }, { "note_alt_1", std::nullopt }, { "note_alt_2", std::nullopt }, { "noise_osc", std::nullopt },
            { "fixed", std::nullopt }, { "mpe_x", std::nullopt },
        };
        for (int i = 1; i <= 8; ++i)
            s["lfo_" + std::to_string (i)] = "lfo_" + std::to_string (i);
        for (int i = 1; i <= 4; ++i)
            s["macro_" + std::to_string (i)] = "macro_control_" + std::to_string (i);
        return s;
    }();
    return m;
}

const std::map<int, double>& unisonGainTable()
{
    static const std::map<int, double> m { { 1, 0.0 }, { 2, -1.9 }, { 3, -3.6 }, { 4, -0.6 }, { 5, -1.5 }, { 6, 0.2 }, { 7, -0.3 }, { 8, 0.9 }, { 10, 1.25 }, { 12, 1.5 }, { 16, 1.4 } };
    return m;
}

double serumPhaseToVital (double phase) { return std::fmod (phase + 0.5, 1.0); }

struct Conversion
{
    std::map<string, double> settings;
    std::vector<std::pair<string, string>> modulations;
    std::array<json, 8> lfos;          // null: default triangle
    std::vector<string> notes;
    std::array<string, 3> wavetableRefs;
    string sampleRef;
    std::array<bool, 8> lfoHzMode {};
    bool chorusBusy = false;

    void note (const string& message)
    {
        if (std::find (notes.begin(), notes.end(), message) == notes.end())
            notes.push_back (message);
    }

    void set (const string& key, double value)
    {
        if (! vital::Parameters::isParameter (key))
        {
            note ("unknown Vital parameter '" + key + "' skipped");
            return;
        }
        const auto details = vital::Parameters::getDetails (key);
        settings[key] = clampD (value, details.min, details.max);
    }

    double get (const string& key) const
    {
        auto it = settings.find (key);
        if (it != settings.end())
            return it->second;
        return vital::Parameters::isParameter (key) ? vital::Parameters::getDetails (key).default_value : 0.0;
    }

    std::optional<int> addModulation (const string& source, const string& destination, double amount, bool bipolar)
    {
        if (! vital::Parameters::isParameter (destination))
        {
            note ("unsupported: modulation destination '" + destination + "' is not a Vital parameter");
            return std::nullopt;
        }
        if (modulations.size() >= 64)
        {
            note ("conflict: more than 64 modulations; extra routings dropped");
            return std::nullopt;
        }
        const int index = (int) modulations.size() + 1;
        modulations.push_back ({ source, destination });
        set ("modulation_" + std::to_string (index) + "_amount", amount);
        set ("modulation_" + std::to_string (index) + "_bipolar", bipolar ? 1.0 : 0.0);
        return index;
    }
};

struct Mapper
{
    const Patch& patch;
    Conversion& conv;
    std::map<string, int> nameToIndex;

    Mapper (const Patch& p, Conversion& c) : patch (p), conv (c)
    {
        for (int i = 0; i < serum::numParams; ++i)
            nameToIndex.emplace (serum::params[i].name, i);
    }

    double p (const string& name) const
    {
        auto it = nameToIndex.find (name);
        jassert (it != nameToIndex.end());
        return it != nameToIndex.end() ? patch.params[(size_t) it->second] : 0.0;
    }

    double display (const string& name) const
    {
        auto it = nameToIndex.find (name);
        jassert (it != nameToIndex.end());
        if (it == nameToIndex.end())
            return 0.0;
        const auto& spec = serum::params[it->second];
        return (double) spec.min + ((double) spec.max - (double) spec.min) * patch.params[(size_t) it->second];
    }

    static double envTime (double normalised, double maximum = envTimeScale)
    {
        return std::min (maximum, envTimeScale * std::pow (clamp01 (normalised), 1.25));
    }
    static int rateStep (double n) { return pyRound (clamp01 (n) * 228); }

    int divisionToTempo (const string& division, bool noteIt, const string& what)
    {
        if (noteIt && tempoTooFast (division))
            conv.note ("approximation: " + what + " rate " + division + " is faster than Vital's 1/64; clamped");
        return vitalTempo (division);
    }

    static double serumCutoffToNote (double n) { return hzToNote (st::cutoffHz (n)); }

    //--------------------------------------------------------------------------
    void applyLfoSettings (int slot, const LfoSettings& s, double rateNorm, const string& what, bool used)
    {
        const auto n = std::to_string (slot);
        if (! s.known && used)
            conv.note ("unknown: " + what + " " + n + " sync/trigger switches are not stored in this preset; loaded as Serum does (BPM synced, free-running, anchored)");
        conv.lfoHzMode[(size_t) slot - 1] = s.hzMode;
        if (s.hzMode)
        {
            conv.set ("lfo_" + n + "_sync", syncFree);
            conv.set ("lfo_" + n + "_frequency", log2Hz (st::lfoHz (rateNorm), std::pow (2.0, -7)));
        }
        else
        {
            const auto division = st::lfoDivision (rateStep (rateNorm));
            conv.set ("lfo_" + n + "_tempo", divisionToTempo (division, used, what + " " + n));
            conv.set ("lfo_" + n + "_sync", s.dotted ? syncDotted : s.triplet ? syncTriplet : syncTempo);
        }
        conv.set ("lfo_" + n + "_sync_type", s.mode == "trig" ? 0 : s.mode == "env" ? 2 : 1);
    }

    void route (const std::optional<string>& source, const string& destination, double amount, const std::optional<string>& aux,
                const string& what, bool bipolar)
    {
        if (! source)
        {
            conv.note ("unsupported: modulation source " + (what.empty() ? string ("?") : what) + " has no Vital counterpart; routing dropped");
            return;
        }
        auto it = sourceToVital().find (*source);
        if (it == sourceToVital().end() || ! it->second)
        {
            conv.note ("unsupported: modulation source '" + *source + "' has no Vital counterpart; routing dropped");
            return;
        }
        const string vitalSource = *it->second;
        bipolar = bipolar || vitalSource == "random_1" || vitalSource == "random_2" || vitalSource == "pitch_wheel";

        std::optional<string> vitalAux;
        if (aux)
        {
            auto a = sourceToVital().find (*aux);
            if (a != sourceToVital().end() && a->second)
                vitalAux = a->second;
            else
                conv.note ("approximation: aux source '" + *aux + "' has no Vital counterpart; routing applied without it");
        }
        if (vitalAux)
        {
            // Serum multiplies source by aux: the routing's amount starts at zero and the aux drives it
            if (auto index = conv.addModulation (vitalSource, destination, 0.0, bipolar))
                conv.addModulation (*vitalAux, "modulation_" + std::to_string (*index) + "_amount", amount / 2.0, false);
        }
        else
        {
            conv.addModulation (vitalSource, destination, amount, bipolar);
        }
    }

    void applyFilterTarget (const string& prefix, int index, double var, double cutoffNote)
    {
        const auto target = targetForSerum1 (index);
        auto params = target.slotParams();
        for (auto& kv : applyVar (target, var, cutoffNote))
        {
            bool replaced = false;
            for (auto& existing : params)
                if (existing.first == kv.first)
                {
                    existing.second = kv.second;
                    replaced = true;
                }
            if (! replaced)
                params.push_back (kv);
        }
        for (auto& [key, value] : params)
        {
            if (key == "mix" && conv.get (prefix + "_mix") < value)
                continue;   // a hint only lowers the mix
            conv.set (prefix + "_" + key, value);
        }
        conv.set (prefix + "_resonance", mapResonance (target, conv.get (prefix + "_resonance")));
        if (target.fidelity != "exact" && ! target.note.empty())
            conv.note (target.fidelity + ": filter '" + (index >= 0 && index < st::numFilters ? st::filterNames[index] : std::to_string (index)) + "' -> " + target.note);
        if (target.second != nullptr && prefix == "filter_1")
        {
            const auto& second = *target.second;
            conv.set ("filter_2_on", 1.0);
            conv.set ("filter_2_filter_input", 1.0);
            for (auto& [key, value] : second.slotParams())
                conv.set ("filter_2_" + key, value);
            conv.set ("filter_2_cutoff", serumCutoffToNote (var));
            conv.set ("filter_2_resonance", conv.get ("filter_1_resonance"));
            conv.set ("filter_2_mix", conv.get ("filter_1_mix"));
        }
    }

    //--------------------------------------------------------------------------
    void osc (const string& letter, int slot)
    {
        const string prefix = "osc_" + std::to_string (slot);
        const bool on = p ("Osc " + letter + " On") > 0.5;
        conv.set (prefix + "_on", on ? 1.0 : 0.0);
        if (! on)
            return;

        conv.set (prefix + "_level", std::min (1.0, p (letter + " Vol")));
        conv.set (prefix + "_pan", display (letter + " Pan") / 50.0);

        const int octave = pyRound (display (letter + " Octave"));
        const int semi = pyRound (display (letter + " Semi"));
        const int coarse = pyRound ((p (letter + " CoarsePit") - 0.5) * 128.0);
        const int transpose = octave * 12 + semi + coarse;
        if (std::abs (transpose) > 48)
            conv.note ("approximation: osc " + letter + " pitch offset " + (transpose > 0 ? "+" : "") + std::to_string (transpose) + " st exceeds Vital's +-48; clamped");
        conv.set (prefix + "_transpose", juce::jlimit (-48, 48, transpose));
        conv.set (prefix + "_tune", display (letter + " Fine") / 100.0);

        const int voices = std::max (1, pyRound (display (letter + " Unison")));
        conv.set (prefix + "_unison_voices", voices);
        conv.set (prefix + "_unison_detune", 10.0 * p (letter + " UniDet"));
        const auto& settings = patch.settings;
        conv.set (prefix + "_detune_range", settings.unisonRange[slot - 1]);
        const auto& tuning = settings.unisonTuning[slot - 1];
        const double power = tuning == "Exp" ? 1.5 : tuning == "Inv" ? -2.0 : 0.0;
        conv.set (prefix + "_detune_power", power);
        if ((tuning == "Super" || tuning == "Random") && voices > 1)
            conv.note ("approximation: osc " + letter + " unison tuning '" + tuning + "' has no Vital equivalent; linear spacing used");
        conv.set (prefix + "_unison_blend", display (letter + " UniBlend") / 100.0);
        conv.set (prefix + "_stereo_spread", display (letter + " Uni LR") / 100.0);
        conv.set (prefix + "_frame_spread", display (letter + " Uni WTPos") * 1.28);
        conv.set (prefix + "_distortion_spread", display (letter + " Uni Warp") / 200.0);

        conv.set (prefix + "_wave_frame", p (letter + " WTPos") * 256.0);
        conv.set (prefix + "_phase", serumPhaseToVital (p (letter + " Phase")));
        conv.set (prefix + "_random_phase", display (letter + " RandPhase") / 100.0);
        conv.set (prefix + "_midi_track", p ("Osc" + letter + "PitchTrack") > 0.5 ? 1.0 : 0.0);

        const auto stackIndex = st::indexed (p (letter + " Uni Stack"), { 8 });
        const string stackName = stackIndex && *stackIndex >= 0 && *stackIndex < 9 ? st::unisonStackNames[*stackIndex] : "off";
        auto stackIt = stackToVital().find (stackName);
        const auto [style, stackExact] = stackIt != stackToVital().end() ? stackIt->second : std::pair<int, bool> { 0, true };
        conv.set (prefix + "_stack_style", style);
        if (! stackExact)
            conv.note ("approximation: osc " + letter + " unison stack '" + stackName + "' -> Vital style " + std::to_string (style));

        const auto warpIndex = st::indexed (p ("WarpOsc" + letter), { 23 });
        const string warpName = warpIndex && *warpIndex >= 0 && *warpIndex < 24 ? st::warpNames[*warpIndex] : "Off";
        const double amount = p (letter + " Warp");
        auto warpIt = warpToVital().find (warpName);
        if (warpIt == warpToVital().end())
        {
            conv.set (prefix + "_distortion_type", 0.0);
            static const std::set<string> unsupported { "Flip", "Mirror", "Remap 1", "Remap 2", "Remap 3", "Remap 4" };
            if (unsupported.count (warpName))
                conv.note ("unsupported: osc " + letter + " warp '" + warpName + "' (amount " + fmt2 (amount).toStdString() + ") has no Vital equivalent; left off");
            else
                conv.note ("unknown: osc " + letter + " warp index " + (warpIndex ? std::to_string (*warpIndex) : string ("None")) + " not recognised; left off");
        }
        else
        {
            const auto& w = warpIt->second;
            if (warpName == "FM (Noise)" && p ("Osc N On") < 0.5)
                conv.note ("approximation: osc " + letter + " FM from noise with the noise oscillator off; FM source is the sample");
            if (warpName == "FM (Sub)" && p ("Osc S On") < 0.5)
                conv.note ("approximation: osc " + letter + " FM from sub with the sub oscillator off");
            conv.set (prefix + "_distortion_type", w.type);
            conv.set (prefix + "_distortion_amount", warpAmount (w.transform, amount));
            if (! w.exact)
                conv.note ("approximation: osc " + letter + " warp '" + warpName + "' -> Vital distortion type " + std::to_string (w.type));
        }

        const bool toFilter = p ("Osc" + letter + ">Fil") > 0.5;
        conv.set (prefix + "_destination", toFilter ? 0.0 : 3.0);
    }

    void filter()
    {
        const bool on = p ("Filter On") > 0.5;
        conv.set ("filter_1_on", on ? 1.0 : 0.0);
        if (! on)
            return;
        const double cutoff = serumCutoffToNote (p ("Fil Cutoff"));
        conv.set ("filter_1_cutoff", cutoff);
        conv.set ("filter_1_resonance", display ("Fil Reso") / 100.0);
        conv.set ("filter_1_drive", 20.0 * display ("Fil Driv") / 100.0);
        conv.set ("filter_1_mix", display ("Fil Mix") / 100.0);
        conv.set ("filter_1_filter_input", 0.0);
        conv.set ("filter_1_keytrack", patch.settings.filterKeytrack ? 1.0 : 0.0);
        const auto index = st::indexed (p ("Fil Type"), { 95, 89, 88 });
        if (! index)
        {
            conv.set ("filter_1_model", 0.0);
            conv.set ("filter_1_style", 0.0);
            conv.note ("unknown: filter type value did not decode; analog 12 dB low-pass substituted");
            return;
        }
        applyFilterTarget ("filter_1", *index, p ("Fil Var"), cutoff);
    }

    void envelopes()
    {
        struct E { int slot; const char *atk, *hold, *dec, *sus, *rel; int curves; };
        const E sources[] {
            { 1, "Env1 Atk", "Env1 Hold", "Env1 Dec", "Env1 Sus", "Env1 Rel", 1 },
            { 2, "Env2 Atk", "Env2 Hld", "Env2 Dec", "Env2 Sus", "Env2 Rel", 2 },
            { 3, "Env3 Atk", "Env3 Hld", "Env3 Dec", "Env3 Sus", "Env3 Rel", 3 },
        };
        for (const auto& e : sources)
        {
            const string n = "env_" + std::to_string (e.slot);
            conv.set (n + "_attack", envTime (p (e.atk)));
            conv.set (n + "_hold", envTime (p (e.hold), envHoldMax));
            conv.set (n + "_decay", envTime (p (e.dec)));
            conv.set (n + "_release", envTime (p (e.rel)));
            conv.set (n + "_sustain", e.slot == 1 ? p (e.sus) : display (e.sus) / 100.0);
            const string c = std::to_string (e.curves);
            conv.set (n + "_attack_power", envPower (display ("A curve" + c) / 100.0, "attack", e.slot == 1));
            conv.set (n + "_decay_power", envPower (display ("D curve" + c) / 100.0, "decay", e.slot == 1));
            conv.set (n + "_release_power", envPower (display ("R curve" + c) / 100.0, "release", e.slot == 1));
        }
    }

    static json lfoToVital (const LfoShape& shape, const string& name)
    {
        // close_loop: Serum's editor ties the ends (the default 0-1-1 plays as a triangle)
        auto xs = shape.xs, ys = shape.ys;
        const auto& curves = shape.curves;
        if (ys.size() >= 3)
        {
            auto closed = ys;
            closed.back() = ys.front();
            const auto [mn, mx] = std::minmax_element (closed.begin(), closed.end());
            if (*mx - *mn > 1.0e-3)
                ys = closed;
        }
        json points = json::array(), powers = json::array();
        for (size_t i = 0; i < xs.size(); ++i)
        {
            points.push_back (clamp01 (xs[i]));
            points.push_back (clamp01 (ys[i]));
        }
        for (size_t i = 0; i < xs.size(); ++i)
        {
            const double curve = i < curves.size() ? curves[i] : 0.5;
            powers.push_back (clampD ((curve - 0.5) * 2.0 * 12.0, -20.0, 20.0));
        }
        return { { "name", name }, { "num_points", (int) xs.size() }, { "points", points }, { "powers", powers }, { "smooth", false } };
    }

    void lfos()
    {
        std::set<string> used;
        for (auto& m : patch.modSlots)
            if (m.active())
                if (auto s = m.sourceName())
                    used.insert (*s);
        for (int slot = 1; slot <= 8; ++slot)
        {
            if (slot - 1 >= (int) patch.lfoShapes.size())
                continue;
            const auto& shape = patch.lfoShapes[(size_t) slot - 1];
            const auto n = std::to_string (slot);
            conv.lfos[(size_t) slot - 1] = shape.xs.size() >= 2 ? lfoToVital (shape, "Serum LFO " + n) : json();
            applyLfoSettings (slot, shape.settings, p ("LFO" + n + "Rate"), "LFO", used.count ("lfo_" + n) > 0);

            const double smoothSeconds = 0.5 * std::pow (p ("LFO" + n + " smooth"), 6);
            conv.set ("lfo_" + n + "_smooth_mode", smoothSeconds > 0.003 ? 1.0 : 0.0);
            if (smoothSeconds > 0.003)
                conv.set ("lfo_" + n + "_smooth_time", std::log2 (smoothSeconds));
            conv.set ("lfo_" + n + "_fade_time", 4.0 * p ("LFO" + n + " Rise"));
            conv.set ("lfo_" + n + "_delay_time", 4.0 * p ("LFO" + n + " Delay"));
        }
    }

    void chaos()
    {
        for (int number : { 1, 2 })
        {
            const auto n = std::to_string (number);
            const string prefix = "random_" + n;
            conv.set (prefix + "_style", patch.settings.chaosSh[number - 1] ? 1.0 : 3.0);
            conv.set (prefix + "_sync_type", patch.settings.chaosMono[number - 1] ? 1.0 : 0.0);
            const double rate = p ("Chaos" + n + " Rate");
            if (p ("Chaos" + n + " BPM") > 0.5)
            {
                conv.set (prefix + "_sync", syncTempo);
                conv.set (prefix + "_tempo", divisionToTempo (st::lfoDivision (rateStep (rate)), true, "Chaos " + n));
            }
            else
            {
                conv.set (prefix + "_sync", syncFree);
                conv.set (prefix + "_frequency", clampD (log2Hz (st::chaosHz (rate), 1.0e-4), -7.0, 9.0));
            }
        }
    }

    void fxRate (const string& prefix, bool synced, double rate, const string& what)
    {
        if (synced)
        {
            const auto [sync, tempo] = fxRateSync (rateStep (rate));
            conv.set (prefix + "_sync", sync);
            conv.set (prefix + "_tempo", juce::jlimit (0, 10, tempo));
            if (tempo > 10)
                conv.note ("approximation: " + what + " synced rate 1/32 clamped to Vital's 1/16");
        }
        else
        {
            conv.set (prefix + "_sync", syncFree);
            conv.set (prefix + "_frequency", log2Hz (st::fxRateHz (rate), std::pow (2.0, -6)));
        }
    }

    void hyperToChorus (double wet, double rateHz, double detune, int voices, bool retrig, double dimSize, double dimMix, bool chorusBusy)
    {
        if (retrig)
            conv.note ("unsupported: Hyper retrig (Vital's chorus LFO cannot restart per note)");
        if (chorusBusy)
        {
            conv.set ("flanger_on", 1.0);
            conv.set ("flanger_dry_wet", wet * 0.5);
            conv.set ("flanger_sync", syncFree);
            conv.set ("flanger_frequency", log2Hz (rateHz, 0.01));
            conv.set ("flanger_mod_depth", detune * 0.5);
            conv.set ("flanger_feedback", 0.0);
            conv.note ("resource-conflict: chorus already used, Hyper/Dimension routed to Vital's flanger");
            conv.note ("approximation: Hyper placed in the flanger (wet halved, detune halved, no feedback)");
            return;
        }
        conv.set ("chorus_on", 1.0);
        conv.set ("chorus_sync", syncFree);
        if (voices <= 0)
        {
            conv.set ("chorus_voices", 1.0);
            conv.set ("chorus_mod_depth", 0.05);
            conv.set ("chorus_frequency", std::log2 (0.3));
            conv.set ("chorus_dry_wet", std::min (1.0, dimensionWetScale * dimMix));
            conv.note ("approximation: Dimension expander mapped onto a one-pair chorus with 0.3 Hz / 5 % wobble");
        }
        else
        {
            const int pairs = juce::jlimit (1, 3, (int) std::ceil (voices / 2.0));
            conv.set ("chorus_voices", pairs);
            conv.set ("chorus_frequency", log2Hz (rateHz, 0.01));
            conv.set ("chorus_mod_depth", clamp01 (detune));
            conv.set ("chorus_dry_wet", std::min (1.0, hyperWetScale * wet + dimensionWetScale * dimMix));
            conv.note ("approximation: Hyper (" + std::to_string (voices) + " voices, " + fmt2 (rateHz).toStdString()
                       + " Hz) mapped onto Vital's chorus with " + std::to_string (pairs) + " voice pairs");
        }
        conv.set ("chorus_delay_1", std::log2 (0.001 + 0.019 * clamp01 (dimSize)));
        conv.set ("chorus_delay_2", std::log2 (0.002 + 0.019 * clamp01 (dimSize)));
        conv.set ("chorus_feedback", 0.0);
        if (dimMix > 0.0)
            conv.note ("approximation: Dimension size/mix folded into the chorus base delays and wet amount");
    }

    void effects()
    {
        // reverb
        if (p ("Rev Enable") > 0.5)
        {
            conv.set ("reverb_on", 1.0);
            conv.set ("reverb_dry_wet", serumWetToVital (display ("Verb Wet") / 100.0, 1.0));
            const double size = display ("VerbSize") / 100.0;
            conv.set ("reverb_size", size);
            conv.set ("reverb_decay_time", vitalDecayForRt60 (serum1ReverbRt60 (size, display ("VerbDecay")), size));
            const auto [preHigh, preLow] = reverbTone (display ("VerbHiCt") / 100.0, display ("VerbLoCt") / 100.0);
            conv.set ("reverb_pre_high_cutoff", preHigh);
            conv.set ("reverb_pre_low_cutoff", preLow);
            conv.set ("reverb_high_shelf_gain", 0.0);
            conv.set ("reverb_chorus_amount", display ("VerbSpinDepth") / 100.0);
            conv.set ("reverb_chorus_frequency", log2Hz (st::fxRateHz (p ("VerbSpinRate")), std::pow (2.0, -8)));
            conv.note ("approximation: reverb size/decay/damping mapped by ear; Vital's reverb is a different algorithm");
            if (! patch.settings.reverbHall)
                conv.note ("approximation: Serum's Plate reverb mode has no Vital equivalent; Hall settings used");
        }

        // delay
        if (p ("Dly Enable") > 0.5)
        {
            conv.set ("delay_on", 1.0);
            conv.set ("delay_feedback", display ("Dly_Feed") / 100.0);
            const int modeIndex = st::indexed (p ("Dly_Mode"), { 2 }).value_or (0);
            const string mode = st::delayModeNames[std::min (modeIndex, 2)];
            const bool linked = p ("Dly_Link") > 0.5;
            double wetScale = 1.0;
            if (mode == "Ping-Pong")
            {
                conv.set ("delay_style", 2.0);
                wetScale = 0.707;
            }
            else if (mode == "Tap->Delay")
            {
                conv.set ("delay_style", 0.0);
                conv.note ("approximation: delay mode Tap->Delay has no Vital equivalent; mono delay used");
            }
            else
            {
                conv.set ("delay_style", linked ? 0.0 : 1.0);
            }
            conv.set ("delay_dry_wet", serumWetToVital (display ("Dly_Wet") / 100.0, wetScale));
            const bool synced = p ("Dly_BPM_Sync") > 0.5;
            struct Side { const char *side, *param, *offset, *key; };
            for (const auto& s : { Side { "L", "Dly_TimL", "Dly_Off L", "" }, Side { "R", "Dly_TimR", "Dly_Off R", "aux_" } })
            {
                const string param = linked ? "Dly_TimL" : s.param, offsetParam = linked ? "Dly_Off L" : s.offset, key = s.key;
                const double time = p (param);
                const double multiplier = st::delayOffset (p (offsetParam));
                if (synced)
                {
                    const auto division = st::delayDivision (rateStep (time));
                    const auto [sync, tempo] = syncedDelay (divisionToTempo (division, true, string ("delay ") + s.side), multiplier);
                    conv.set ("delay_" + key + "sync", sync);
                    conv.set ("delay_" + key + "tempo", tempo);
                }
                else
                {
                    const double seconds = clampD (st::delaySeconds (time) * multiplier, 0.001, 4.0);
                    conv.set ("delay_" + key + "sync", syncFree);
                    conv.set ("delay_" + key + "frequency", std::log2 (1.0 / seconds));
                }
            }
            conv.set ("delay_filter_cutoff", hzToNote (st::logHz (p ("Dly_Freq"), 40.0, 18000.0)));
            conv.set ("delay_filter_spread", (display ("Dly_BW") - 0.8) / 7.4);
        }

        // chorus
        if (p ("Cho Enable") > 0.5)
        {
            conv.set ("chorus_on", 1.0);
            conv.chorusBusy = true;
            conv.set ("chorus_dry_wet", serumWetToVital (display ("Cho_Wet") / 100.0));
            conv.set ("chorus_feedback", 0.95 * p ("Cho_Feed"));
            conv.set ("chorus_mod_depth", std::pow (p ("Cho_Dep"), 2));
            conv.set ("chorus_voices", 2.0);
            conv.set ("chorus_delay_1", std::log2 (std::max (0.001, 0.02 * std::pow (p ("Cho_Dly"), 2))));
            conv.set ("chorus_delay_2", std::log2 (std::max (0.001, 0.02 * std::pow (p ("Cho_Dly2"), 2))));
            const auto [cutoff, spread] = chorusLowpass (st::logHz (p ("Cho_Filt"), 50.0, 20000.0));
            conv.set ("chorus_cutoff", cutoff);
            conv.set ("chorus_spread", spread);
            fxRate ("chorus", p ("Cho_BPM_Sync") > 0.5, p ("Cho_Rate"), "chorus");
            if (patch.settings.chorusMono)
                conv.note ("approximation: chorus mono switch (in-phase L/R LFO) has no Vital equivalent");
        }

        // distortion
        if (p ("Dist Enable") > 0.5)
        {
            conv.set ("distortion_on", 1.0);
            conv.set ("distortion_mix", serumWetGain (display ("Dist_Wet") / 100.0));
            const auto modeIndex = st::indexed (p ("Dist_Mode"), { 15, 12 });
            const string mode = modeIndex && *modeIndex >= 0 && *modeIndex < 16 ? st::distModeNames[*modeIndex] : "Tube";
            const auto d = distSettings (mode, p ("Dist_Drv"));
            conv.set ("distortion_drive", d.driveDb);
            conv.set ("distortion_type", d.type);
            if (! d.exact)
                conv.note ("approximation: distortion mode '" + mode + "' -> Vital type " + std::to_string (d.type));
            const int prePost = st::indexed (p ("Dist_PrePost"), { 2 }).value_or (0);
            conv.set ("distortion_filter_order", prePost);
            if (prePost != 0)
            {
                conv.set ("distortion_filter_cutoff", hzToNote (st::logHz (p ("Dist_Freq"), 8.0, 13290.0)));
                conv.set ("distortion_filter_resonance", p ("Dist_BW"));
                conv.set ("distortion_filter_blend", 2.0 * p ("Dist_L/B/H"));
            }
        }

        // phaser / flanger
        if (p ("Phs Enable") > 0.5)
        {
            conv.set ("phaser_on", 1.0);
            conv.set ("phaser_dry_wet", serumWetGain (display ("Phs_Wet") / 100.0));
            conv.set ("phaser_feedback", display ("Phs_Feed") / 100.0);
            conv.set ("phaser_center", hzToNote (st::logHz (p ("Phs_Frq"), 20.0, 18000.0)));
            conv.set ("phaser_mod_depth", 48.0 * display ("Phs_Dpth") / 100.0);
            conv.set ("phaser_phase_offset", phaserOffsetPer180 * display ("Phs_Stereo") / 180.0);
            fxRate ("phaser", p ("Phs_BPM_Sync") > 0.5, p ("Phs_Rate"), "phaser");
        }
        if (p ("Flg Enable") > 0.5)
        {
            conv.set ("flanger_on", 1.0);
            conv.set ("flanger_dry_wet", 0.5 * serumWetGain (display ("Flg_Wet") / 100.0));
            conv.set ("flanger_feedback", 2.0 * display ("Flg_Feed") / 100.0 - 1.0);
            conv.set ("flanger_mod_depth", display ("Flg_Dep") / 100.0);
            conv.set ("flanger_center", flangerCenterNote);
            conv.set ("flanger_phase_offset", flangerOffsetPer180 * display ("Flg_Stereo") / 180.0);
            fxRate ("flanger", p ("Flg_BPM_Sync") > 0.5, p ("Flg_Rate"), "flanger");
        }

        // compressor
        if (p ("Comp Enable") > 0.5)
        {
            conv.set ("compressor_on", 1.0);
            conv.set ("compressor_mix", display ("Comp_Wet") / 100.0);
            conv.set ("compressor_attack", compTimeToVital (st::compMs (p ("Cmp_Att")), true));
            conv.set ("compressor_release", compTimeToVital (st::compMs (p ("Cmp_Rel")), false));
            double threshold = compThresholdDb (p ("Cmp_Thr"));
            const double ratio = p ("Cmp_Rat");
            const double makeup = compMakeupDb (p ("CmpGain"));
            const bool multiband = p ("CmpMBnd") > 0.5;
            conv.set ("compressor_enabled_bands", multiband ? 0.0 : 3.0);
            if (multiband)
            {
                for (auto [band, knob] : { std::pair<const char*, const char*> { "low", "CompMB L" }, { "band", "CompMB M" }, { "high", "CompMB H" } })
                {
                    auto values = mbBandSettings (threshold, ratio, band);
                    for (auto* key : { "upper_threshold", "lower_threshold", "upper_ratio", "lower_ratio" })
                        conv.set (string ("compressor_") + band + "_" + key, values[key]);
                    const double gain = makeup + values["gain"] + mbBandGainDb (display (knob));
                    conv.set (string ("compressor_") + band + "_gain", clampD (gain, -30.0, 30.0));
                }
            }
            else
            {
                threshold += compThresholdOffsetDb;
                for (auto* band : { "low", "band", "high" })
                {
                    const string b = string ("compressor_") + band + "_";
                    conv.set (b + "upper_threshold", clampD (threshold, -80.0, 0.0));
                    conv.set (b + "upper_ratio", clamp01 (ratio));
                    conv.set (b + "lower_threshold", -80.0);
                    conv.set (b + "lower_ratio", 0.0);
                    conv.set (b + "gain", clampD (makeup, -30.0, 30.0));
                }
            }
            conv.note ("approximation: compressor threshold/ratio/makeup mapped onto Vital's multiband compressor");
        }

        // EQ
        if (p ("EQ Enable") > 0.5)
        {
            conv.set ("eq_on", 1.0);
            const int lowType = st::indexed (p ("EQ TypL"), { 2 }).value_or (0);
            const int highType = st::indexed (p ("EQ TypH"), { 2 }).value_or (0);
            const double lowNote = hzToNote (st::logHz (p ("EQ FrqL"), 22.0, 20000.0));
            const double highNote = hzToNote (st::logHz (p ("EQ FrqH"), 22.0, 20000.0));
            const double lowQ = display ("EQ Q L") / 100.0, highQ = display ("EQ Q H") / 100.0;
            const double shift = eqShelfShiftSemitones;
            if (lowType == 1)
            {
                conv.set ("eq_band_cutoff", lowNote);
                conv.set ("eq_band_gain", display ("EQ VolL"));
                conv.set ("eq_band_resonance", eqResonance (lowQ, "peak"));
            }
            else
            {
                conv.set ("eq_low_mode", lowType == 2 ? 1.0 : 0.0);
                conv.set ("eq_low_cutoff", lowType == 2 ? lowNote : lowNote + shift);
                conv.set ("eq_low_gain", display ("EQ VolL"));
                conv.set ("eq_low_resonance", eqResonance (lowQ, lowType == 2 ? "pass" : "shelf"));
            }
            if (highType == 1)
            {
                if (lowType == 1)
                {
                    conv.note ("conflict: both EQ bands are peaks; Vital has one peak band, high band used as shelf");
                    conv.set ("eq_high_mode", 0.0);
                    conv.set ("eq_high_cutoff", highNote + shift);
                    conv.set ("eq_high_gain", display ("EQ VolH"));
                    conv.set ("eq_high_resonance", 0.0);
                }
                else
                {
                    conv.set ("eq_band_cutoff", highNote);
                    conv.set ("eq_band_gain", display ("EQ VolH"));
                    conv.set ("eq_band_resonance", eqResonance (highQ, "peak"));
                }
            }
            else
            {
                conv.set ("eq_high_mode", highType == 2 ? 1.0 : 0.0);
                conv.set ("eq_high_cutoff", highType == 2 ? highNote : highNote + shift);
                conv.set ("eq_high_gain", display ("EQ VolH"));
                conv.set ("eq_high_resonance", eqResonance (highQ, highType == 2 ? "pass" : "shelf"));
            }
        }

        // FX filter
        if (p ("FX Fil Enable") > 0.5)
        {
            conv.set ("filter_fx_on", 1.0);
            const double cutoff = serumCutoffToNote (p ("FX Fil Freq"));
            conv.set ("filter_fx_cutoff", cutoff);
            conv.set ("filter_fx_resonance", display ("FX Fil Reso") / 100.0);
            conv.set ("filter_fx_drive", 20.0 * display ("FX Fil Drive") / 100.0);
            conv.set ("filter_fx_mix", display ("FX Fil Wet") / 100.0);
            if (const auto index = st::indexed (p ("FX Fil Type"), { 95, 89, 88 }))
                applyFilterTarget ("filter_fx", *index, p ("FX Fil Var"), cutoff);
        }

        // Hyper / Dimension
        if (p ("Hyp Enable") > 0.5)
        {
            const auto voices = st::indexed (p ("Hyp_Unison"), { 7 });
            hyperToChorus (p ("Hyp_Wet"), st::fxRateHz (p ("Hyp_Rate")), p ("Hyp_Detune"), voices.value_or (4),
                           p ("Hyp_Retrig") > 0.5, p ("HypDim_Size"), p ("HypDim_Mix"), conv.chorusBusy);
        }

        conv.set ("effect_chain_order", encodeEffectOrder (vitalChainFromRack (patch.fxRack())));
    }

    std::optional<string> destination (const string& name)
    {
        static const std::map<string, string> m {
            { "MasterVol", "volume" }, { "A Vol", "osc_1_level" }, { "A Pan", "osc_1_pan" }, { "A Fine", "osc_1_tune" },
            { "A Octave", "osc_1_transpose" }, { "A Semi", "osc_1_transpose" }, { "A CoarsePit", "osc_1_transpose" },
            { "A UniDet", "osc_1_unison_detune" }, { "A UniBlend", "osc_1_unison_blend" }, { "A Warp", "osc_1_distortion_amount" },
            { "A WTPos", "osc_1_wave_frame" }, { "A Phase", "osc_1_phase" }, { "B Vol", "osc_2_level" }, { "B Pan", "osc_2_pan" },
            { "B Fine", "osc_2_tune" }, { "B Octave", "osc_2_transpose" }, { "B Semi", "osc_2_transpose" }, { "B CoarsePit", "osc_2_transpose" },
            { "B UniDet", "osc_2_unison_detune" }, { "B UniBlend", "osc_2_unison_blend" }, { "B Warp", "osc_2_distortion_amount" },
            { "B WTPos", "osc_2_wave_frame" }, { "B Phase", "osc_2_phase" }, { "Noise Level", "sample_level" }, { "Noise Pan", "sample_pan" },
            { "Noise Pitch", "sample_transpose" }, { "Noise Fine", "sample_tune" }, { "Sub Osc Level", "osc_3_level" }, { "Sub Osc Pan", "osc_3_pan" },
            { "Fil Cutoff", "filter_1_cutoff" }, { "Fil Reso", "filter_1_resonance" }, { "Fil Driv", "filter_1_drive" }, { "Fil Mix", "filter_1_mix" },
            { "Fil Var", "filter_1_blend" }, { "Env1 Atk", "env_1_attack" }, { "Env1 Dec", "env_1_decay" }, { "Env1 Sus", "env_1_sustain" },
            { "Env1 Rel", "env_1_release" }, { "Env2 Atk", "env_2_attack" }, { "Env2 Dec", "env_2_decay" }, { "Env2 Sus", "env_2_sustain" },
            { "Env2 Rel", "env_2_release" }, { "Env3 Atk", "env_3_attack" }, { "Env3 Dec", "env_3_decay" }, { "Env3 Sus", "env_3_sustain" },
            { "Env3 Rel", "env_3_release" }, { "Verb Wet", "reverb_dry_wet" }, { "VerbSize", "reverb_size" }, { "Dly_Wet", "delay_dry_wet" },
            { "Dly_Feed", "delay_feedback" }, { "Cho_Wet", "chorus_dry_wet" }, { "Cho_Dep", "chorus_mod_depth" }, { "Dist_Drv", "distortion_drive" },
            { "Dist_Wet", "distortion_mix" }, { "Phs_Wet", "phaser_dry_wet" }, { "Phs_Frq", "phaser_center" }, { "Flg_Wet", "flanger_dry_wet" },
            { "FX Fil Freq", "filter_fx_cutoff" }, { "FX Fil Reso", "filter_fx_resonance" }, { "Macro 1", "macro_control_1" },
            { "Macro 2", "macro_control_2" }, { "Macro 3", "macro_control_3" }, { "Macro 4", "macro_control_4" }, { "PortTime", "portamento_time" },
            { "Mast.Tun", "voice_tune" }, { "A Uni Warp", "osc_1_distortion_spread" }, { "B Uni Warp", "osc_2_distortion_spread" },
            { "A Uni WTPos", "osc_1_frame_spread" }, { "B Uni WTPos", "osc_2_frame_spread" }, { "FX Fil Var", "filter_fx_blend" },
            { "FX Fil Wet", "filter_fx_mix" }, { "FX Fil Drive", "filter_fx_drive" }, { "Dist_Freq", "distortion_filter_cutoff" },
            { "Cmp_Thr", "compressor_band_upper_threshold" }, { "EQ FrqL", "eq_low_cutoff" }, { "EQ FrqH", "eq_high_cutoff" },
            { "EQ VolL", "eq_low_gain" }, { "EQ VolH", "eq_high_gain" }, { "EQ Q L", "eq_low_resonance" }, { "EQ Q H", "eq_high_resonance" },
            { "VerbDecay", "reverb_decay_time" }, { "VerbSpinDepth", "reverb_chorus_amount" }, { "Cmp_Rat", "compressor_band_upper_ratio" },
            { "Dly_TimL", "delay_tempo" }, { "Dly_TimR", "delay_aux_tempo" }, { "Cho_Rate", "chorus_frequency" }, { "Cho_Feed", "chorus_feedback" },
            { "Phs_Dpth", "phaser_mod_depth" }, { "Phs_Feed", "phaser_feedback" }, { "Flg_Feed", "flanger_feedback" }, { "Flg_Dep", "flanger_mod_depth" },
            { "VerbLoCt", "reverb_pre_low_cutoff" }, { "VerbHiCt", "reverb_high_shelf_cutoff" }, { "Amp.", "volume" },
            { "Hyp_Wet", "chorus_dry_wet" }, { "Hyp_Detune", "chorus_mod_depth" }, { "Hyp_Rate", "chorus_frequency" },
            { "HypDim_Mix", "chorus_dry_wet" }, { "HypDim_Size", "chorus_delay_1" },
        };
        if (auto it = m.find (name); it != m.end())
            return it->second;
        for (int i = 1; i <= 8; ++i)
            if (name == "LFO" + std::to_string (i) + "Rate")
                return conv.lfoHzMode[(size_t) i - 1] ? "lfo_" + std::to_string (i) + "_frequency" : "lfo_" + std::to_string (i) + "_tempo";
        return std::nullopt;
    }

    void modulations()
    {
        for (const auto& slot : patch.modSlots)
        {
            if (! slot.active())
                continue;
            const auto destName = slot.destName();
            const auto vitalDest = destName ? destination (*destName) : std::nullopt;
            if (! vitalDest)
            {
                conv.note ("unsupported: modulation destination " + (destName ? *destName : "index " + std::to_string (slot.dest)) + " has no Vital equivalent");
                continue;
            }
            double amount = slot.amount * clamp01 (slot.outRange);
            if (destName == "A Semi" || destName == "B Semi")
                amount *= 24.0 / 96.0;
            else if (destName == "A CoarsePit" || destName == "B CoarsePit")
                amount *= 128.0 / 96.0;
            route (slot.sourceName(), *vitalDest, amount, slot.auxName(), "id " + std::to_string (slot.source), slot.bipolar);
        }
    }

    void convert()
    {
        double master = st::masterDb (p ("MasterVol")) - st::masterDb (0.7) - 1.6;
        if (p ("Filter On") > 0.5 && p ("Fil Driv") > 0.0 && (p ("OscA>Fil") > 0.5 || p ("OscB>Fil") > 0.5 || p ("OscS>Fil") > 0.5))
        {
            const double driveGain = 12.0 * p ("Fil Driv");
            if (-6.02 + master + driveGain > 6.0)
                conv.note ("approximation: filter drive gain exceeds Vital's headroom; master clamped at +6 dB");
            master += driveGain;
        }
        conv.set ("volume", std::max (0.0, std::pow (80.0 + (-6.02 + master), 2)));

        osc ("A", 1);
        osc ("B", 2);

        const bool subOn = p ("Osc S On") > 0.5;
        conv.set ("osc_3_on", subOn ? 1.0 : 0.0);
        if (subOn)
        {
            conv.set ("osc_3_level", std::sqrt (p ("Sub Osc Level")) * std::pow (10.0, -3.7 / 40.0));
            conv.set ("osc_3_pan", display ("Sub Osc Pan") / 50.0);
            conv.set ("osc_3_transpose", 12 * pyRound (display ("SubOscOctave")));
            conv.set ("osc_3_destination", p ("OscS>Fil") > 0.5 ? 0.0 : 3.0);
            conv.set ("osc_3_phase", serumPhaseToVital (0.5));
            conv.set ("osc_3_random_phase", 0.0);
            const auto shapeIndex = st::indexed (p ("SubOscShape"), { 4 });
            const string shape = shapeIndex && *shapeIndex >= 0 && *shapeIndex < 5 ? st::subShapeNames[*shapeIndex] : "Sine";
            static const std::map<string, string> files { { "Sine", "sin.wav" }, { "RoundRect", "roundrect.wav" }, { "Saw", "saw.wav" },
                                                          { "Square", "square.wav" }, { "Pulse", "pulse.wav" } };
            conv.wavetableRefs[2] = files.count (shape) ? files.at (shape) : "sin.wav";
        }

        const bool noiseOn = p ("Osc N On") > 0.5;
        conv.set ("sample_on", noiseOn ? 1.0 : 0.0);
        if (noiseOn)
        {
            conv.set ("sample_level", p ("Noise Level"));
            conv.set ("sample_pan", display ("Noise Pan") / 50.0);
            conv.set ("sample_loop", patch.settings.noiseOneShot ? 0.0 : 1.0);
            conv.set ("sample_random_phase", p ("Noise RandPhase") > 0.5 ? 1.0 : 0.0);
            conv.set ("sample_keytrack", patch.settings.noisePitchTrack ? 1.0 : 0.0);
            conv.set ("sample_destination", p ("OscN>Fil") > 0.5 ? 0.0 : 3.0);
            const double pitch = p ("Noise Pitch");
            const double semis = pitch >= 0.5 ? (pitch - 0.5) * 96.0 : std::max (-48.0, 100.0 * std::log2 (std::max (2.0 * pitch, 1.0e-3)));
            conv.set ("sample_transpose", pyRound (semis));
            conv.set ("sample_tune", display ("Noise Fine"));
        }

        filter();
        envelopes();
        lfos();
        chaos();
        effects();

        for (int i = 1; i <= 4; ++i)
            conv.set ("macro_control_" + std::to_string (i), p ("Macro " + std::to_string (i)));

        const double porta = st::portamentoSeconds (p ("PortTime"));
        conv.set ("portamento_time", porta < 0.001 ? -10.0 : std::max (-10.0, std::log2 (porta)));
        conv.set ("pitch_bend_range", std::abs (display ("Bend U")));
        const auto& s = patch.settings;
        if (s.mono)
        {
            conv.set ("polyphony", 1.0);
            conv.set ("legato", s.legato ? 1.0 : 0.0);
        }
        else
        {
            conv.set ("polyphony", juce::jlimit (1, 32, s.polyphony));
        }
        conv.set ("portamento_force", s.portaAlways ? 1.0 : 0.0);
        conv.set ("portamento_scale", s.portaScaled ? 1.0 : 0.0);
        conv.set ("oversampling", s.oversampling);
        if (std::abs (s.a4Hz - 440.0) > 0.01)
            conv.set ("voice_tune", clampD (1200.0 * std::log2 (s.a4Hz / 440.0) / 100.0, -1.0, 1.0));
        if (! s.known)
            conv.note ("approximation: preset predates Serum's voicing/unison/noise switch block; defaults assumed");

        static const string defaultTable = "S2 Tables/Default Shapes.wav";
        conv.wavetableRefs[0] = ! patch.wavetableA.empty() ? patch.wavetableA : (p ("Osc A On") > 0.5 ? defaultTable : string());
        conv.wavetableRefs[1] = ! patch.wavetableB.empty() ? patch.wavetableB : (p ("Osc B On") > 0.5 ? defaultTable : string());
        conv.sampleRef = patch.noiseSample;

        modulations();
    }
};

//==============================================================================
// wavetables.py: WAV files, built-in shapes, engine JSON
constexpr int frameSize = 2048;

juce::String encodeFloats (const std::vector<float>& frame)
{
    std::vector<float> resampled ((size_t) frameSize);
    const size_t n = frame.size();
    for (size_t i = 0; i < (size_t) frameSize; ++i)
    {
        if (n == (size_t) frameSize) { resampled[i] = frame[i]; continue; }
        const double position = (double) i * (double) n / frameSize;
        const size_t low = (size_t) position;
        const double frac = position - (double) low;
        const float a = frame[low % n], b = frame[(low + 1) % n];
        resampled[i] = (float) (a + (b - a) * frac);
    }
    for (auto& v : resampled)
        v = juce::ByteOrder::swapIfBigEndian (v);
    return juce::Base64::toBase64 (resampled.data(), resampled.size() * sizeof (float));
}

json waveSourceTable (const string& name, const std::vector<std::vector<float>>& frames, int maxKeyframes = 256)
{
    const int total = (int) frames.size();
    std::vector<int> indices;
    if (total <= maxKeyframes)
        for (int i = 0; i < total; ++i) indices.push_back (i);
    else
    {
        std::set<int> unique;
        for (int i = 0; i < maxKeyframes; ++i)
            unique.insert (pyRound ((double) i * (total - 1) / (maxKeyframes - 1)));
        indices.assign (unique.begin(), unique.end());
    }
    json keyframes = json::array();
    for (size_t slot = 0; slot < indices.size(); ++slot)
    {
        const int position = indices.size() == 1 ? 0 : pyRound ((double) slot * 255.0 / (double) (indices.size() - 1));
        keyframes.push_back ({ { "position", position }, { "wave_data", encodeFloats (frames[(size_t) indices[slot]]).toStdString() } });
    }
    json component = { { "interpolation", 0 }, { "interpolation_style", indices.size() > 1 ? 1 : 0 }, { "keyframes", keyframes }, { "type", "Wave Source" } };
    return { { "author", "" }, { "full_normalize", false }, { "groups", json::array ({ { { "components", json::array ({ component }) } } }) },
             { "name", name }, { "remove_all_dc", false }, { "version", "1.5.5" } };
}

std::optional<std::vector<float>> builtinShape (const string& kind)
{
    const int n = frameSize;
    std::vector<float> f ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / n;
        if (kind == "sin" || kind == "sine")                  f[(size_t) i] = (float) std::sin (2.0 * pi * t);
        else if (kind == "tri" || kind == "triangle")         f[(size_t) i] = (float) (4.0 * std::abs (std::fmod (t + 0.25, 1.0) - 0.5) - 1.0);
        else if (kind == "square" || kind == "sqr")           f[(size_t) i] = i < n / 2 ? 1.0f : -1.0f;
        else if (kind == "saw" || kind == "sawtooth" || kind == "saw up") f[(size_t) i] = (float) (2.0 * t - 1.0);
        else if (kind == "saw down" || kind == "ramp down")   f[(size_t) i] = (float) (1.0 - 2.0 * t);
        else if (kind == "pulse" || kind == "pulse width")    f[(size_t) i] = i < n / 4 ? 1.0f : -1.0f;
        else if (kind == "roundrect" || kind == "round rect" || kind == "rounded square")
            f[(size_t) i] = (float) (std::tanh (4.0 * std::sin (2.0 * pi * t)) / std::tanh (4.0));
        else return std::nullopt;
    }
    return f;
}

string stemOf (const string& reference)
{
    auto r = juce::String (reference).replaceCharacter ('\\', '/');
    return r.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false).trim().toStdString();
}

struct Wav
{
    std::vector<float> samples;   // interleaved
    int channels = 1, sampleRate = 44100, declaredFrameSize = 0;
};

bool readWav (const juce::File& file, Wav& wav, juce::String& error)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data) || data.getSize() < 12)
    {
        error = file.getFileName() + ": cannot be read";
        return false;
    }
    const auto* d = static_cast<const uint8_t*> (data.getData());
    const size_t n = data.getSize();
    if (std::memcmp (d, "RIFF", 4) != 0 || std::memcmp (d + 8, "WAVE", 4) != 0)
    {
        error = file.getFileName() + ": not a RIFF/WAVE file";
        return false;
    }
    auto u16 = [&] (size_t o) { return (int) (d[o] | d[o + 1] << 8); };
    auto u32 = [&] (size_t o) { return (uint32_t) d[o] | (uint32_t) d[o + 1] << 8 | (uint32_t) d[o + 2] << 16 | (uint32_t) d[o + 3] << 24; };
    int format = 0, bits = 0;
    const uint8_t* audio = nullptr;
    size_t audioSize = 0;
    for (size_t off = 12; off + 8 <= n;)
    {
        const uint32_t size = u32 (off + 4);
        const size_t body = off + 8;
        const size_t avail = std::min<size_t> (size, n - std::min (n, body));
        if (std::memcmp (d + off, "fmt ", 4) == 0 && avail >= 16)
        {
            format = u16 (body);
            wav.channels = std::max (1, u16 (body + 2));
            wav.sampleRate = (int) u32 (body + 4);
            bits = u16 (body + 14);
            if (format == 0xFFFE && avail >= 26)
                format = u16 (body + 24);   // WAVE_FORMAT_EXTENSIBLE: sub format
        }
        else if (std::memcmp (d + off, "data", 4) == 0)
        {
            audio = d + body;
            audioSize = avail;
        }
        else if (std::memcmp (d + off, "clm ", 4) == 0)
        {
            const auto text = juce::String::fromUTF8 ((const char*) d + body, (int) avail);
            if (text.startsWith ("<!>"))
            {
                const auto head = text.substring (3).trim().upToFirstOccurrenceOf (" ", false, false);
                if (head.containsOnly ("0123456789") && head.isNotEmpty())
                    wav.declaredFrameSize = head.getIntValue();
            }
        }
        off = body + size + (size & 1);
    }
    if (format == 0 || audio == nullptr)
    {
        error = file.getFileName() + ": missing fmt/data chunk";
        return false;
    }
    if (format == 3 && bits == 32)
    {
        wav.samples.resize (audioSize / 4);
        std::memcpy (wav.samples.data(), audio, wav.samples.size() * 4);
        for (auto& v : wav.samples) v = juce::ByteOrder::swapIfBigEndian (v);
    }
    else if (format == 1 && bits == 16)
    {
        wav.samples.resize (audioSize / 2);
        for (size_t i = 0; i < wav.samples.size(); ++i)
            wav.samples[i] = (float) (int16_t) (audio[2 * i] | audio[2 * i + 1] << 8) / 32768.0f;
    }
    else if (format == 1 && bits == 24)
    {
        wav.samples.resize (audioSize / 3);
        for (size_t i = 0; i < wav.samples.size(); ++i)
        {
            int32_t v = audio[3 * i] | audio[3 * i + 1] << 8 | audio[3 * i + 2] << 16;
            if (v & 0x800000) v |= ~0xFFFFFF;
            wav.samples[i] = (float) v / 8388608.0f;
        }
    }
    else if (format == 1 && bits == 32)
    {
        wav.samples.resize (audioSize / 4);
        for (size_t i = 0; i < wav.samples.size(); ++i)
        {
            int32_t v;
            std::memcpy (&v, audio + 4 * i, 4);
            wav.samples[i] = (float) (juce::ByteOrder::swapIfBigEndian (v) / 2147483648.0);
        }
    }
    else
    {
        error = file.getFileName() + ": unsupported format " + juce::String (format) + "/" + juce::String (bits) + "-bit";
        return false;
    }
    return true;
}

//==============================================================================
// Serum data folder: Tables/ and Noises/ (convert.py _find_asset)
const char* const tableRoots[] { "Tables", "Serum 2 Presets/Tables" };
const char* const noiseRoots[] { "Noises", "Serum 2 Presets/Noises" };

juce::File findAsset (const juce::File& root, std::initializer_list<const char*> subdirs, const string& reference)
{
    if (reference.empty() || ! root.isDirectory())
        return {};
    auto ref = juce::String (reference).replaceCharacter ('\\', '/').trimCharactersAtStart ("/");
    for (auto* sub : subdirs)
    {
        auto candidate = root.getChildFile (sub).getChildFile (ref);
        if (candidate.existsAsFile())
            return candidate;
    }
    // Serum records the path relative to the pack the table came from: fall
    // back to an index of file names (built once per folder)
    static std::mutex lock;
    static std::map<juce::String, std::map<juce::String, juce::File>> indexes;
    const auto name = ref.fromLastOccurrenceOf ("/", false, false).toLowerCase();
    const std::lock_guard<std::mutex> guard (lock);
    for (auto* sub : subdirs)
    {
        const auto base = root.getChildFile (sub);
        if (! base.isDirectory())
            continue;
        auto& index = indexes[base.getFullPathName()];
        if (index.empty())
            for (const auto& entry : juce::RangedDirectoryIterator (base, true, "*.wav", juce::File::findFiles))
                index.emplace (entry.getFile().getFileName().toLowerCase(), entry.getFile());
        if (auto it = index.find (name); it != index.end())
            return it->second;
    }
    return {};
}

json placeholderSample()
{
    juce::Random random (0);
    std::vector<int16_t> pcm (2048);
    for (auto& v : pcm)
        v = juce::ByteOrder::swapIfBigEndian ((int16_t) random.nextInt (juce::Range<int> (-32000, 32001)));
    return { { "name", "White Noise" }, { "length", 2048 }, { "sample_rate", 44100 },
             { "samples", juce::Base64::toBase64 (pcm.data(), pcm.size() * 2).toStdString() } };
}

json defaultLfo()
{
    return { { "name", "Triangle" }, { "num_points", 3 }, { "points", { 0.0, 1.0, 0.5, 0.0, 1.0, 1.0 } }, { "powers", { 0.0, 0.0, 0.0 } }, { "smooth", false } };
}

juce::String categoryFrom (const juce::String& name, const juce::String& menu)
{
    for (const auto& text : { menu.toLowerCase(), name.toLowerCase() })
    {
        if (text.startsWith ("bass") || text.startsWith ("bs ") || text.startsWith ("bs_") || text.contains ("808")) return "Bass";
        if (text.startsWith ("lead") || text.startsWith ("ld ") || text.startsWith ("ld_")) return "Lead";
        if (text.startsWith ("pad")) return "Pad";
        if (text.startsWith ("pluck") || text.startsWith ("pl ") || text.startsWith ("pl_")) return "Pluck";
        if (text.startsWith ("key")) return "Keys";
        if (text.startsWith ("arp") || text.startsWith ("seq")) return "Arp";
        if (text.startsWith ("fx") || text.startsWith ("sfx")) return "FX";
    }
    return "Imported";
}

juce::String noteFor (const string& raw)
{
    // Python prefixes -> Flux groups
    const juce::String s (raw);
    for (auto* prefix : { "unsupported: " })
        if (s.startsWith (prefix))
            return "impossible: " + s.substring ((int) strlen (prefix));
    for (auto* prefix : { "approximation: ", "character: ", "conflict: ", "resource-conflict: ", "unknown: " })
        if (s.startsWith (prefix))
            return "approx: " + s.substring ((int) strlen (prefix));
    return "approx: " + s;
}
}

//==============================================================================
juce::File SerumToVital::findDataFolder()
{
    const auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    juce::Array<juce::File> candidates { docs.getChildFile ("Xfer/Serum Presets") };
   #if JUCE_MAC
    candidates.add (juce::File ("/Library/Audio/Presets/Xfer Records/Serum Presets"));
    candidates.add (juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/Xfer Records/Serum Presets"));
   #endif
    for (const auto& c : candidates)
        if (c.getChildFile ("Tables").isDirectory())
            return c;
    return {};
}

bool SerumToVital::wavetableFromFile (const juce::File& file, json& out, juce::String& error)
{
    Wav wav;
    if (! readWav (file, wav, error))
        return false;
    std::vector<float> mono;
    for (size_t i = 0; i < wav.samples.size(); i += (size_t) wav.channels)
        mono.push_back (wav.samples[i]);
    int size = wav.declaredFrameSize > 0 ? wav.declaredFrameSize : frameSize;
    if (size <= 0 || (int) mono.size() < size)
        size = std::max (1, (int) mono.size());
    std::vector<std::vector<float>> frames;
    for (size_t i = 0; i + (size_t) size <= mono.size() && frames.size() < 256; i += (size_t) size)
        frames.emplace_back (mono.begin() + (long) i, mono.begin() + (long) i + size);
    if (frames.empty())
    {
        error = file.getFileName() + ": no complete frames";
        return false;
    }
    out = waveSourceTable (file.getFileNameWithoutExtension().toStdString(), frames);
    return true;
}

bool SerumToVital::sampleFromFile (const juce::File& file, json& out, juce::String& error)
{
    Wav wav;
    if (! readWav (file, wav, error))
        return false;
    const size_t limit = (size_t) wav.sampleRate * 4;
    std::vector<int16_t> left, right;
    for (size_t i = 0; i + (size_t) wav.channels - 1 < wav.samples.size() && left.size() < limit; i += (size_t) wav.channels)
    {
        auto pcm = [] (float v) { return juce::ByteOrder::swapIfBigEndian ((int16_t) juce::jlimit (-32768, 32767, (int) std::nearbyint (v * 32767.0f))); };
        left.push_back (pcm (wav.samples[i]));
        if (wav.channels > 1)
            right.push_back (pcm (wav.samples[i + 1]));
    }
    out = { { "name", file.getFileNameWithoutExtension().toStdString() }, { "length", (int) left.size() }, { "sample_rate", wav.sampleRate },
            { "samples", juce::Base64::toBase64 (left.data(), left.size() * 2).toStdString() } };
    if (! right.empty() && right.size() == left.size())
        out["samples_stereo"] = juce::Base64::toBase64 (right.data(), right.size() * 2).toStdString();
    return true;
}

bool SerumToVital::convertFile (const juce::File& file, const juce::File& dataFolder, Result& result, juce::String& error)
{
    if (file.hasFileExtension ("SerumPreset"))
    {
        error = "Serum 2 presets (.SerumPreset) can't be imported yet. Save the sound from Serum 1 as .fxp, or use a .fxp version of the preset.";
        return false;
    }
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data))
    {
        error = "Could not read " + file.getFileName();
        return false;
    }
    return convertData (data.getData(), data.getSize(), file.getFileName(), dataFolder, result, error);
}

bool SerumToVital::convertData (const void* data, size_t size, const juce::String& fileName, const juce::File& dataFolder,
                                Result& result, juce::String& error)
{
    juce::MemoryBlock chunk;
    if (! decompress (data, size, chunk, error))
        return false;
    Patch patch;
    if (! readPatch (chunk, fileName, patch, error))
        return false;

    Conversion conv;
    Mapper mapper (patch, conv);
    mapper.convert();

    // Assets: wavetables and the noise sample from Serum's data folder
    json wavetables = json::array();
    for (int slot = 0; slot < 3; ++slot)
    {
        auto reference = conv.wavetableRefs[(size_t) slot];
        json table;
        if (! reference.empty())
        {
            const auto path = findAsset (dataFolder, { tableRoots[0], tableRoots[1] }, reference);
            juce::String readError;
            if (path.existsAsFile() && SerumToVital::wavetableFromFile (path, table, readError))
            {
                table["name"] = stemOf (reference);
            }
            else
            {
                auto shapeRef = juce::String (reference).endsWith ("Default Shapes.wav") ? string ("saw.wav") : reference;
                if (auto shape = builtinShape (juce::String (stemOf (shapeRef)).toLowerCase().toStdString()))
                    table = waveSourceTable (stemOf (shapeRef), { *shape });
                else
                    conv.notes.push_back ("missing-table:" + std::to_string (slot) + ":" + reference);
            }
        }
        if (table.is_null())
            table = waveSourceTable (slot == 0 ? "Init" : "Init " + std::to_string (slot + 1), { *builtinShape ("sin") });
        wavetables.push_back (table);
    }

    json sample;
    if (! conv.sampleRef.empty())
    {
        const auto path = findAsset (dataFolder, { noiseRoots[0], noiseRoots[1] }, conv.sampleRef);
        juce::String readError;
        if (! (path.existsAsFile() && SerumToVital::sampleFromFile (path, sample, readError)))
        {
            sample = json();
            if (conv.get ("sample_on") > 0.5)
                conv.notes.push_back ("missing-sample:" + conv.sampleRef);
        }
        else
        {
            sample["name"] = stemOf (conv.sampleRef);
        }
    }

    // Document (writer.py)
    json settings = json::object();
    for (auto& [key, value] : conv.settings)
        settings[key] = value;
    result.settingsOnly = settings;

    json lfos = json::array();
    for (auto& l : conv.lfos)
        lfos.push_back (l.is_null() ? defaultLfo() : l);
    json modulations = json::array();
    for (auto& [s, d] : conv.modulations)
        modulations.push_back ({ { "source", s }, { "destination", d } });
    result.modulations = modulations;
    while (modulations.size() < 64)
        modulations.push_back ({ { "source", "" }, { "destination", "" } });

    settings["lfos"] = lfos;
    settings["wavetables"] = wavetables;
    settings["modulations"] = modulations;
    settings["sample"] = sample.is_null() ? placeholderSample() : sample;

    PresetMeta meta;
    meta.name = juce::String (patch.name);
    meta.author = juce::String (patch.author);
    meta.category = categoryFrom (meta.name, juce::String (patch.menu));
    meta.description = "Imported from Serum" + (patch.menu.empty() ? juce::String() : ": " + juce::String (patch.menu));

    json document = {
        { "author", patch.author }, { "comments", meta.description.toStdString() },
        { "macro1", patch.macroNames[0].empty() ? "MACRO 1" : patch.macroNames[0] },
        { "macro2", patch.macroNames[1].empty() ? "MACRO 2" : patch.macroNames[1] },
        { "macro3", patch.macroNames[2].empty() ? "MACRO 3" : patch.macroNames[2] },
        { "macro4", patch.macroNames[3].empty() ? "MACRO 4" : patch.macroNames[3] },
        { "preset_name", patch.name }, { "preset_style", meta.category.toStdString() },
        { "settings", settings }, { "synth_version", "1.5.5" },
    };

    result.state = std::move (document);
    result.meta = meta;
    result.notes.clear();
    for (const auto& n : conv.notes)
    {
        if (juce::String (n).startsWith ("missing-"))
            result.notes.add (juce::String (n));
        else
            result.notes.add (noteFor (n));
    }
    return true;
}
}
