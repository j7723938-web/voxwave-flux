#include "SerumPresetLoader.h"
#include "../DSP/FactoryWavetables.h"
#include "../DSP/FilterEngine.h"

namespace flux
{
namespace
{
    constexpr int paramsLowOffset = 0x3460, paramsHighOffset = 0x4AE0, numLowParams = 228, numParams = 299;

    struct Blob
    {
        juce::MemoryBlock data;

        size_t size() const { return data.getSize(); }
        const juce::uint8* bytes() const { return static_cast<const juce::uint8*> (data.getData()); }

        float f32 (size_t offset, float def = 0.0f) const
        {
            if (offset + 4 > size()) return def;
            float v;
            std::memcpy (&v, bytes() + offset, 4);
            v = juce::ByteOrder::swapIfBigEndian (v);
            return std::isfinite (v) ? v : def;
        }
        double f64 (size_t offset) const
        {
            if (offset + 8 > size()) return 0.0;
            double v;
            std::memcpy (&v, bytes() + offset, 8);
            return std::isfinite (v) ? v : 0.0;
        }
        int i32 (size_t offset) const
        {
            if (offset + 4 > size()) return 0;
            return (int) juce::ByteOrder::littleEndianInt (bytes() + offset);
        }
        int u16 (size_t offset) const { return offset + 2 <= size() ? (int) juce::ByteOrder::littleEndianShort (bytes() + offset) : 0; }
        int u8 (size_t offset) const  { return offset < size() ? (int) bytes()[offset] : 0; }
        juce::String str (size_t offset, size_t maxLen) const
        {
            if (offset >= size()) return {};
            const auto n = juce::jmin (maxLen, size() - offset);
            const auto* p = reinterpret_cast<const char*> (bytes() + offset);
            size_t len = 0;
            while (len < n && p[len] != 0) ++len;
            return juce::String::fromUTF8 (p, (int) len).trim();
        }
    };

    /** Normalised (0..1) Serum parameter by index. */
    struct Params
    {
        const Blob& b;
        float operator[] (int i) const
        {
            if (i < numLowParams)  return b.f32 ((size_t) (paramsLowOffset + 4 * i));
            const size_t off = (size_t) (paramsHighOffset + 4 * (i - numLowParams));
            // Older (small) blobs don't hold the high block reliably
            if (b.size() < 21000 || off + 4 > b.size()) return defaultHigh (i);
            return b.f32 (off, defaultHigh (i));
        }
        static float defaultHigh (int) { return 0.0f; }
    };

    bool decompress (const void* data, size_t size, juce::MemoryBlock& out)
    {
        juce::MemoryInputStream in (data, size, false);
        juce::GZIPDecompressorInputStream zip (&in, false, juce::GZIPDecompressorInputStream::zlibFormat);
        juce::MemoryOutputStream result (out, false);
        result.writeFromInputStream (zip, 64 * 1024 * 1024);
        return out.getSize() > 0;
    }

    float envSeconds (float v) { return 32.0f * std::pow (juce::jlimit (0.0f, 1.0f, v), 5.0f); }
    float cutoffHz (float v)   { return 8.0f * std::pow (22050.0f / 8.0f, juce::jlimit (0.0f, 1.0f, v)); }
    float lfoRateHz (float v)  { return 100.0f * std::pow (juce::jlimit (0.0f, 1.0f, v), 4.0f); }
    float fxRateHz (float v)   { return 0.05f * std::pow (200.0f, juce::jlimit (0.0f, 1.0f, v)); }

    /** Serum filter menu index (0..95) -> Flux type + morph. */
    std::pair<int, float> mapFilterType (int index, float var, juce::StringArray& log)
    {
        if (index <= 3)  return { index <= 1 ? fLadderLP12 : fLadderLP24, 0.0f };
        if (index <= 7)  return { index <= 5 ? fLP12 : fLP24, 0.0f };
        if (index <= 11) return { index <= 9 ? fHP12 : fHP24, 0.0f };
        if (index <= 13) return { index == 12 ? fBP12 : fBP24, 0.0f };
        if (index <= 15) return { fPeak, 0.3f };
        if (index <= 17) return { index == 16 ? fNotch12 : fNotch24, 0.0f };
        if (index <= 37) return { fSvfMorph, var };                       // multi-mode filters morph with Var
        if (index <= 53) return { index % 2 == 0 ? fCombPlus : fCombMinus, var * 0.6f };
        if (index <= 61) return { index <= 57 ? fPhaser4 : fPhaser8, var };
        if (index <= 63) return { fLowShelf, var };
        if (index <= 64) return { fPeak, var };
        if (index <= 66) return { fHighShelf, var };
        if (index <= 68) return { fRingMod, var };
        if (index <= 70) return { fDownsample, var };
        if (index == 71) return { fCombDamped, var };
        if (index == 72) return { fAllPass, var };
        if (index == 73) return { fCombDamped, 0.6f };
        if (index == 74) return { fLadderLP24, 0.0f };
        if (index == 75) return { fDiodeLP, 0.0f };
        if (index == 76) return { fLowShelf, 0.75f };
        if (index <= 79) return { fVowel, var };
        if (index == 80) return { fNotch24, 0.0f };
        if (index <= 86) return { fCombPlus, var * 0.5f };
        log.add ("Serum filter #" + juce::String (index) + " mapped to Scream.");
        return { fScream, var };
    }

    juce::String categoryFromName (const juce::String& name)
    {
        const auto n = name.toLowerCase();
        if (n.startsWith ("bass") || n.startsWith ("bs") || n.contains ("808")) return "Bass";
        if (n.startsWith ("lead") || n.startsWith ("ld")) return "Lead";
        if (n.startsWith ("pad")) return "Pad";
        if (n.startsWith ("pluck") || n.startsWith ("pl")) return "Pluck";
        if (n.startsWith ("key")) return "Keys";
        if (n.startsWith ("arp") || n.startsWith ("seq")) return "Arp";
        if (n.startsWith ("fx") || n.startsWith ("sfx")) return "FX";
        return "Imported";
    }

    /** Serum destination parameter index -> Flux parameter id + amount scale. */
    std::pair<juce::String, float> mapDestination (int d)
    {
        auto osc = [] (int base, int idx) -> std::pair<juce::String, float>
        {
            const juce::String p = base == 0 ? "osc_a_" : "osc_b_";
            switch (idx)
            {
                case 1:  return { p + "level", 1.0f };
                case 2:  return { p + "pan", 1.0f };
                case 4:  return { p + "semi", 0.5f };
                case 5:  return { p + "fine", 1.0f };
                case 7:  return { p + "unison_detune", 1.0f };
                case 8:  return { p + "unison_blend", 1.0f };
                case 9:  return { p + "warp_amount", 1.0f };
                case 11: return { p + "wt_position", 1.0f };
                case 12: return { p + "random_phase", 1.0f };
                case 13: return { p + "phase", 1.0f };
                default: return {};
            }
        };

        if (d >= 1 && d <= 13)  return osc (0, d);
        if (d >= 14 && d <= 26) return osc (1, d - 13);

        switch (d)
        {
            case 0:   return { "master_volume", 1.0f };
            case 27:  return { "noise_level", 1.0f };
            case 30:  return { "noise_pan", 1.0f };
            case 33:  return { "sub_level", 1.0f };
            case 34:  return { "sub_pan", 1.0f };
            case 35:  return { "env_1_attack", 1.0f };
            case 36:  return { "env_1_hold", 1.0f };
            case 37:  return { "env_1_decay", 1.0f };
            case 38:  return { "env_1_sustain", 1.0f };
            case 39:  return { "env_1_release", 1.0f };
            case 45:  return { "filter_a_cutoff", 1.1f };
            case 46:  return { "filter_a_resonance", 1.0f };
            case 47:  return { "filter_a_drive", 1.0f };
            case 48:  return { "filter_a_morph", 1.0f };
            case 49:  return { "filter_a_mix", 1.0f };
            case 51:  return { "env_2_attack", 1.0f };
            case 52:  return { "env_2_hold", 1.0f };
            case 53:  return { "env_2_decay", 1.0f };
            case 54:  return { "env_2_sustain", 1.0f };
            case 55:  return { "env_2_release", 1.0f };
            case 56:  return { "env_3_attack", 1.0f };
            case 57:  return { "env_3_hold", 1.0f };
            case 58:  return { "env_3_decay", 1.0f };
            case 59:  return { "env_3_sustain", 1.0f };
            case 60:  return { "env_3_release", 1.0f };
            case 61:  return { "lfo_1_rate", 1.0f };
            case 62:  return { "lfo_2_rate", 1.0f };
            case 63:  return { "lfo_3_rate", 1.0f };
            case 64:  return { "lfo_4_rate", 1.0f };
            case 65:  return { "glide", 1.0f };
            case 81:  return { "fx_reverb_mix", 1.0f };
            case 82:  return { "fx_reverb_size", 1.0f };
            case 92:  return { "fx_eq_low_gain", 1.0f };
            case 93:  return { "fx_eq_high_gain", 1.0f };
            case 96:  return { "fx_distortion_mix", 1.0f };
            case 97:  return { "fx_distortion_drive", 1.0f };
            case 103: return { "fx_flanger_mix", 1.0f };
            case 105: return { "fx_flanger_rate", 1.0f };
            case 109: return { "fx_phaser_mix", 1.0f };
            case 111: return { "fx_phaser_rate", 1.0f };
            case 113: return { "fx_phaser_centre", 1.0f };
            case 116: return { "fx_chorus_mix", 1.0f };
            case 118: return { "fx_chorus_rate", 1.0f };
            case 124: return { "fx_delay_mix", 1.0f };
            case 132: return { "fx_delay_feedback", 1.0f };
            case 141: return { "fx_filter_mix", 1.0f };
            case 143: return { "fx_filter_cutoff", 1.1f };
            case 144: return { "fx_filter_resonance", 1.0f };
            default:  return {};
        }
    }

    int mapSource (int s)
    {
        switch (s)
        {
            case 1:  return srcModWheel;
            case 2:  return srcEnv1;
            case 3:  return srcEnv2;
            case 4:  return srcEnv3;
            case 5:  return srcLfo1;
            case 6:  return srcLfo2;
            case 7:  return srcLfo3;
            case 8:  return srcLfo4;
            case 13: return srcVelocity;
            case 14: return srcNote;
            case 15: case 16: return srcAftertouch;
            case 17: return srcRnd1;
            case 18: return srcRnd2;
            case 20: case 21: return srcNoteRandom;
            case 24: return srcMacro1;
            case 25: return srcMacro2;
            case 26: return srcMacro3;
            case 27: return srcMacro4;
            case 28: return srcPitchWheel;
            default: return -1;
        }
    }

    /** LFO shape i (0..3) for both layouts. */
    bool readLfoShape (const Blob& b, int lfo, LfoShapeData& shape, int& flagsHz, int& flagsDot, int& flagsTrip, int& notOff, int& env)
    {
        std::vector<LfoShapeData::Point> pts;
        bool classic = false;
        for (size_t i = 0x0280; i < 0x0280 + 520 && i < b.size(); ++i)
            if (b.bytes()[i] != 0) { classic = true; break; }

        if (! classic && b.size() >= 0x84D8 + 0x2D28 * 4)
        {
            const size_t base = 0x84D8 + (size_t) 0x2D28 * (size_t) lfo;
            const int count = juce::jlimit (0, 480, b.i32 (base + 0x2D10));
            for (int i = 0; i < count; ++i)
            {
                const float x = (float) b.f64 (base + 0x0F08 + 8 * (size_t) i);
                const float y = (float) b.f64 (base + 0x1E08 + 8 * (size_t) i);
                const float t = (float) b.f64 (base + 0x0008 + 8 * (size_t) i);
                pts.push_back ({ x, 1.0f - y, juce::jlimit (-1.0f, 1.0f, (t - 0.5f) * 2.0f) });
                if (x >= 1.0f) break;
            }
            flagsHz = b.u8 (base + 0x2D09); flagsDot = b.u8 (base + 0x2D0A); flagsTrip = b.u8 (base + 0x2D0B);
            notOff = b.u8 (base + 0x2D0C); env = b.u8 (base + 0x2D0D);
        }
        else if (classic)
        {
            const int count = juce::jlimit (0, 65, b.u8 (0x1AE0 + (size_t) lfo));
            for (int i = 0; i < count; ++i)
            {
                const float t = (float) b.f64 (0x0280 + (size_t) (lfo) * 520 + 8 * (size_t) i);
                const float x = (float) b.f64 (0x0280 + (size_t) (4 + lfo) * 520 + 8 * (size_t) i);
                const float y = (float) b.f64 (0x0280 + (size_t) (8 + lfo) * 520 + 8 * (size_t) i);
                pts.push_back ({ x, 1.0f - y, juce::jlimit (-1.0f, 1.0f, (t - 0.5f) * 2.0f) });
                if (x >= 1.0f) break;
            }
            flagsHz = b.u8 (0x1AE0 + 0x18 + (size_t) lfo); flagsDot = b.u8 (0x1AE0 + 0x1C + (size_t) lfo);
            flagsTrip = b.u8 (0x1AE0 + 0x20 + (size_t) lfo);
            notOff = b.u8 (0x1AE0 + 0x24 + (size_t) lfo); env = b.u8 (0x1AE0 + 0x28 + (size_t) lfo);
        }

        // Plausibility: monotonic x within [0, 1]
        if (pts.size() < 2)
            return false;
        for (size_t i = 0; i < pts.size(); ++i)
            if (pts[i].x < -0.01f || pts[i].x > 1.01f || pts[i].y < -0.01f || pts[i].y > 1.01f || (i > 0 && pts[i].x + 1.0e-4f < pts[i - 1].x))
                return false;

        shape.points = pts;
        shape.sanitise();
        return true;
    }

    int nearestDivision (double beats, int& style)
    {
        int best = 0;
        double bestErr = 1.0e9;
        style = 1;
        for (int s = 1; s <= 3; ++s)
            for (int d = 0; d < divisionNames().size(); ++d)
            {
                const double err = std::abs (std::log2 (divisionBeats (d, s) / beats));
                if (err < bestErr - 1.0e-6) { bestErr = err; best = d; style = s; }
            }
        return best;
    }
}

//==============================================================================
bool SerumPresetLoader::load (const juce::File& file, Patch& patch, juce::String& error)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data))
    {
        error = "Could not read the file.";
        return false;
    }
    if (! fromData (data.getData(), data.getSize(), patch, error))
        return false;
    if (patch.name.isEmpty() || patch.name == "Init")
        patch.name = file.getFileNameWithoutExtension();
    return true;
}

bool SerumPresetLoader::fromData (const void* raw, size_t size, Patch& patch, juce::String& error)
{
    const auto* bytes = static_cast<const char*> (raw);
    if (size < 60 || std::memcmp (bytes, "CcnK", 4) != 0)
    {
        error = "Not an FXP preset.";
        return false;
    }
    if (std::memcmp (bytes + 8, "FPCh", 4) != 0)
    {
        error = "Only chunk-based FXP presets (FPCh) are supported.";
        return false;
    }
    if (std::memcmp (bytes + 16, "XfsX", 4) != 0)
    {
        error = "This FXP preset is not a Serum preset (plugin ID " + juce::String (bytes + 16, 4) + ").";
        return false;
    }

    const auto chunkSize = (size_t) juce::ByteOrder::bigEndianInt (bytes + 56);
    if (60 + chunkSize > size || chunkSize < 8)
    {
        error = "The preset is truncated.";
        return false;
    }
    const auto* chunk = bytes + 60;

    // The chunk ends with the length of the first zlib stream (checked against real presets)
    auto firstLength = (size_t) juce::ByteOrder::littleEndianInt (chunk + chunkSize - 4);
    if (firstLength == 0 || firstLength > chunkSize - 4)
        firstLength = chunkSize;

    Blob b;
    if (! decompress (chunk, firstLength, b.data) || b.size() < (size_t) paramsLowOffset + numLowParams * 4)
    {
        error = "Could not decompress the Serum data.";
        return false;
    }

    patch = Patch::init();
    auto& log = patch.importLog;
    const Params P { b };
    patch.tags.add ("serum-import");

    patch.name = b.str (0x4972, 32);
    patch.author = b.str (0x49A0, 48);
    patch.category = categoryFromName (patch.name);
    for (int m = 0; m < numMacros; ++m)
    {
        const auto n = b.str (0x4A60 + 0x20 * (size_t) m, 32);
        if (n.isNotEmpty()) patch.macroNames[(size_t) m] = n;
        patch.set ("macro_" + juce::String (m + 1), P[218 + m]);
    }

    //------------------------------------------------------------------ wavetables
    std::vector<float> embedded;
    if (firstLength + 4 < chunkSize)
    {
        juce::MemoryBlock wt;
        if (decompress (chunk + firstLength, chunkSize - 4 - firstLength, wt) && wt.getSize() >= WavetableData::frameSize * sizeof (float))
        {
            embedded.resize (wt.getSize() / sizeof (float));
            std::memcpy (embedded.data(), wt.getData(), embedded.size() * sizeof (float));
            for (auto& x : embedded) x = juce::ByteOrder::swapIfBigEndian (x);
        }
    }

    const juce::String tableNames[2] { b.str (0x3C08, 512), b.str (0x3E08, 512) };
    for (int o = 0; o < 2; ++o)
    {
        const auto base = tableNames[o].replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false)
                                        .upToLastOccurrenceOf (".", false, false);
        if (o == 0 && ! embedded.empty())
        {
            const int frames = juce::jmin (WavetableData::maxFrames, (int) embedded.size() / WavetableData::frameSize);
            patch.tables[0] = WavetableData::fromFrames (base.isNotEmpty() ? base : "Serum Table", embedded.data(), frames);
            log.add ("OSC A: embedded Serum wavetable imported (" + juce::String (frames) + " frames).");
        }
        else
        {
            patch.tables[(size_t) o] = closestFactoryWavetable (tableNames[o]);
            if (tableNames[o].isNotEmpty())
                log.add ("OSC " + juce::String (o == 0 ? "A" : "B") + ": Serum table \"" + base + "\" replaced by \""
                         + patch.tables[(size_t) o]->getName() + "\".");
        }
    }
    patch.tables[2] = defaultWavetable();

    //------------------------------------------------------------------ oscillators
    for (int o = 0; o < 2; ++o)
    {
        const int base = o * 13;
        const juce::String p = o == 0 ? "osc_a_" : "osc_b_";
        patch.set (p + "on", P[212 + o] >= 0.5f ? 1.0f : 0.0f);
        patch.set (p + "level", P[base + 1]);
        patch.set (p + "pan", P[base + 2] * 2.0f - 1.0f);
        patch.set (p + "octave", std::round (P[base + 3] * 8.0f - 4.0f));
        patch.set (p + "semi", std::round (P[base + 4] * 24.0f - 12.0f));
        patch.set (p + "fine", P[base + 5] * 200.0f - 100.0f);
        patch.set (p + "unison_voices", juce::jmax (1.0f, std::round (P[base + 6] * 16.0f)));
        patch.set (p + "unison_detune", P[base + 7] * P[base + 7] * 100.0f);
        patch.set (p + "unison_blend", P[base + 8]);
        patch.set (p + "wt_position", P[base + 11]);
        patch.set (p + "random_phase", P[base + 12]);
        patch.set (p + "phase", P[base + 13]);
        patch.set (p + "destination", P[40 + o] >= 0.5f ? (float) destFilterA : (float) destDirect);
        patch.set (p + "warp_mode", 0.0f);
        if (P[base + 9] > 0.01f)
            log.add ("OSC " + juce::String (o == 0 ? "A" : "B") + ": Serum warp mode is not stored in a known place; warp skipped.");
    }
    patch.set ("osc_c_on", 0.0f);

    // Sub
    patch.set ("sub_on", P[215] >= 0.5f ? 1.0f : 0.0f);
    {
        const int shape = juce::jlimit (0, 4, (int) std::lround (P[170] * 4.0f));
        static const int map[] { 0, 2, 3, 2, 2 };   // Sine, RoundRect, Saw, Square, Pulse
        patch.set ("sub_shape", (float) map[shape]);
    }
    patch.set ("sub_octave", juce::jlimit (-2.0f, 2.0f, std::round (P[171] * 8.0f - 4.0f)));
    patch.set ("sub_level", P[33]);
    patch.set ("sub_pan", P[34] * 2.0f - 1.0f);
    patch.set ("sub_destination", P[43] >= 0.5f ? (float) destFilterA : (float) destDirect);

    // Noise
    patch.set ("noise_on", P[214] >= 0.5f ? 1.0f : 0.0f);
    {
        const auto noiseName = b.str (0x4008, 512).toLowerCase();
        int type = noiseWhite;
        if (noiseName.contains ("pink"))       type = noisePink;
        else if (noiseName.contains ("brown")) type = noiseBrown;
        else if (noiseName.contains ("vinyl") || noiseName.contains ("crackle")) type = noiseCrackle;
        else if (noiseName.contains ("digital") || noiseName.contains ("bit")) type = noiseDigital;
        patch.set ("noise_type", (float) type);
        if (P[214] >= 0.5f && noiseName.isNotEmpty() && type == noiseWhite && ! noiseName.contains ("white"))
            log.add ("Noise sample \"" + b.str (0x4008, 512) + "\" replaced by white noise.");
    }
    patch.set ("noise_level", P[27]);
    patch.set ("noise_pan", P[30] * 2.0f - 1.0f);
    patch.set ("noise_pitch", (P[28] - 0.5f) * 48.0f);
    patch.set ("noise_destination", P[42] >= 0.5f ? (float) destFilterA : (float) destDirect);

    //------------------------------------------------------------------ global switches
    size_t sw = 0;
    for (const size_t candidate : { (size_t) 0x4C48, (size_t) 0x4C44, (size_t) 0x4B9C })
        if (std::abs (b.f32 (candidate) - 0.5f) < 0.3f && std::abs (b.f32 (candidate + 0x30) - 1.0f) < 0.01f)
        {
            sw = candidate;
            break;
        }

    //------------------------------------------------------------------ filter
    {
        const int typeIndex = juce::jlimit (0, 95, (int) std::lround (P[44] * 95.0f));
        const auto mapped = mapFilterType (typeIndex, P[48], log);
        patch.set ("filter_a_on", P[216] >= 0.5f ? 1.0f : 0.0f);
        patch.set ("filter_a_type", (float) mapped.first);
        patch.set ("filter_a_morph", mapped.second);
        patch.set ("filter_a_cutoff", cutoffHz (P[45]));
        patch.set ("filter_a_resonance", P[46] * 0.9f);
        patch.set ("filter_a_drive", P[47]);
        patch.set ("filter_a_mix", P[49]);
        patch.set ("filter_a_keytrack", sw != 0 && b.f32 (sw + 0x34) >= 0.5f ? 1.0f : 0.0f);
        patch.set ("filter_b_on", 0.0f);
        patch.set ("filter_routing", (float) routeSerial);
    }

    //------------------------------------------------------------------ envelopes
    const int envIdx[3] { 35, 51, 56 };
    const int curveIdx[3] { 71, 74, 77 };
    for (int e = 0; e < 3; ++e)
    {
        const auto k = "env_" + juce::String (e + 1) + "_";
        patch.set (k + "attack", envSeconds (P[envIdx[e]]));
        patch.set (k + "hold", envSeconds (P[envIdx[e] + 1]));
        patch.set (k + "decay", juce::jmax (0.001f, envSeconds (P[envIdx[e] + 2])));
        patch.set (k + "sustain", P[envIdx[e] + 3]);
        patch.set (k + "release", juce::jmax (0.001f, envSeconds (P[envIdx[e] + 4])));
        patch.set (k + "attack_curve", juce::jlimit (-1.0f, 1.0f, (P[curveIdx[e]] - 0.5f) * 2.0f));
        patch.set (k + "decay_curve", juce::jlimit (-1.0f, 1.0f, (P[curveIdx[e] + 1] - 0.5f) * 2.0f));
        patch.set (k + "release_curve", juce::jlimit (-1.0f, 1.0f, (P[curveIdx[e] + 2] - 0.5f) * 2.0f));
    }

    //------------------------------------------------------------------ LFOs
    for (int l = 0; l < numLfos; ++l)
    {
        const auto k = "lfo_" + juce::String (l + 1) + "_";
        LfoShapeData shape;
        int hz = 0, dot = 0, trip = 0, notOff = 1, env = 0;
        const bool gotShape = readLfoShape (b, l, shape, hz, dot, trip, notOff, env);
        patch.set (k + "shape", gotShape ? (float) shapeCustom : (float) shapeTriangle);
        if (gotShape)
            patch.lfoShapes[(size_t) l] = shape;

        const float rate = P[61 + l];
        if (hz != 0)
        {
            patch.set (k + "sync", 0.0f);
            patch.set (k + "rate", lfoRateHz (rate));
        }
        else
        {
            const double beats = std::exp2 (7.0 - (rate - 0.06) * 14.6);
            int style = 1;
            const int div = nearestDivision (beats, style);
            patch.set (k + "sync", dot != 0 ? 2.0f : (trip != 0 ? 3.0f : (float) style));
            patch.set (k + "division", (float) div);
        }
        patch.set (k + "mode", (float) (notOff == 0 ? LfoEngine::FreeRun : (env != 0 ? LfoEngine::OneShot : LfoEngine::Retrigger)));
        patch.set (k + "smooth", P[223 + l] * 0.5f);
    }

    //------------------------------------------------------------------ modulation matrix (slots 1-16)
    const auto& R = reg();
    for (int slot = 0; slot < 16; ++slot)
    {
        const size_t base = (size_t) slot * 40;
        const int src = b.u16 (base + 0x14);
        if (src == 0) continue;
        const int dst = b.u16 (base + 0x1A);
        const float amount = juce::jlimit (-1.0f, 1.0f, b.f32 (base + 0x04));
        const bool bipolar = b.u8 (base + 0x0C) == 1;

        const int source = mapSource (src);
        const auto target = mapDestination (dst);
        const int targetIndex = target.first.isNotEmpty() ? R.indexOf (target.first) : -1;
        if (source < 0 || targetIndex < 0 || ! R[targetIndex].modulatable)
        {
            log.add ("Serum modulation slot " + juce::String (slot + 1) + " (source " + juce::String (src) + " -> parameter "
                     + juce::String (dst) + ") has no equivalent and was skipped.");
            continue;
        }
        if (std::abs (amount) < 1.0e-4f) continue;

        ModRouting m;
        m.source = source;
        m.target = targetIndex;
        m.amount = juce::jlimit (-1.0f, 1.0f, amount * target.second);
        m.bipolar = bipolar;
        patch.mods.push_back (m);
    }

    //------------------------------------------------------------------ voicing
    if (sw != 0)
    {
        const bool mono = b.f32 (sw + 0x10) >= 0.5f;
        const bool legato = b.f32 (sw + 0x14) >= 0.5f;
        patch.set ("voice_mode", mono ? (legato ? 2.0f : 1.0f) : 0.0f);
        patch.set ("polyphony", juce::jlimit (1.0f, 32.0f, std::round (b.f32 (sw + 0x2C) * 31.0f) + 1.0f));
        patch.set ("glide_mode", b.f32 (sw + 0x18) >= 0.5f ? 0.0f : 1.0f);
    }
    patch.set ("glide", 8.0f * std::pow (P[65], 5.0f));
    patch.set ("pitch_bend_range", std::abs (std::round (P[166] * 48.0f - 24.0f)));
    const float masterVol = juce::jmax (0.001f, P[0]);
    patch.set ("master_volume", juce::jlimit (-60.0f, 6.0f, -6.0f + 60.0f * std::log10 (masterVol / 0.7f)));

    //------------------------------------------------------------------ effects
    patch.set ("fx_distortion_on", P[154] >= 0.5f ? 1.0f : 0.0f);
    {
        static const int modes[] { 5, 0, 1, 6, 6, 2, 2, 1, 4, 6, 6, 0, 0, 2, 5, 0 };
        patch.set ("fx_distortion_type", (float) modes[juce::jlimit (0, 15, (int) std::lround (P[99] * 15.0f))]);
        patch.set ("fx_distortion_drive", P[97] * 36.0f);
        patch.set ("fx_distortion_mix", P[96]);
    }

    patch.set ("fx_flanger_on", P[155] >= 0.5f ? 1.0f : 0.0f);
    patch.set ("fx_flanger_mix", P[103]);
    patch.set ("fx_flanger_rate", fxRateHz (P[105]));
    patch.set ("fx_flanger_depth", P[106]);
    patch.set ("fx_flanger_feedback", P[107] * 0.95f);

    patch.set ("fx_phaser_on", P[156] >= 0.5f ? 1.0f : 0.0f);
    patch.set ("fx_phaser_mix", P[109]);
    patch.set ("fx_phaser_rate", fxRateHz (P[111]));
    patch.set ("fx_phaser_depth", P[112]);
    patch.set ("fx_phaser_centre", 20.0f * std::pow (1000.0f, P[113]));
    patch.set ("fx_phaser_feedback", P[114] * 0.95f);

    patch.set ("fx_chorus_on", P[157] >= 0.5f ? 1.0f : 0.0f);
    patch.set ("fx_chorus_mix", P[116]);
    patch.set ("fx_chorus_rate", fxRateHz (P[118]));
    patch.set ("fx_chorus_delay", 1.0f + P[119] * 20.0f);
    patch.set ("fx_chorus_depth", P[121]);
    patch.set ("fx_chorus_feedback", P[122] * 0.9f);
    patch.set ("fx_chorus_voices", 2.0f);

    patch.set ("fx_delay_on", P[158] >= 0.5f ? 1.0f : 0.0f);
    patch.set ("fx_delay_mix", P[124]);
    patch.set ("fx_delay_sync", P[127] >= 0.5f ? 1.0f : 0.0f);
    patch.set ("fx_delay_division", 7.0f);   // 1/8
    patch.set ("fx_delay_time", (1.0f + 500.0f * std::pow (P[129], 4.0f)));
    {
        const int mode = (int) std::lround (P[131] * 2.0f);
        patch.set ("fx_delay_mode", mode == 1 ? 1.0f : 0.0f);
    }
    patch.set ("fx_delay_feedback", P[132] * 0.95f);
    if (P[158] >= 0.5f && P[127] >= 0.5f)
        log.add ("Synced delay time approximated as 1/8.");

    patch.set ("fx_compressor_on", P[159] >= 0.5f ? 1.0f : 0.0f);
    patch.set ("fx_compressor_threshold", -60.0f + P[135] * 60.0f);
    patch.set ("fx_compressor_ratio", 1.0f + P[136] * 5.0f);
    patch.set ("fx_compressor_attack", 0.1f + P[137] * 100.0f);
    patch.set ("fx_compressor_release", 10.0f + P[138] * 990.0f);
    patch.set ("fx_compressor_makeup", P[139] * 24.0f);
    if (P[159] >= 0.5f && P[140] >= 0.5f)
        log.add ("Serum multiband compression approximated with a single-band compressor.");

    patch.set ("fx_reverb_on", P[160] >= 0.5f ? 1.0f : 0.0f);
    patch.set ("fx_reverb_mix", P[81]);
    patch.set ("fx_reverb_size", P[82]);
    patch.set ("fx_reverb_decay", 0.8f + P[83] * 11.2f);
    patch.set ("fx_reverb_damping", 1.0f - P[86]);

    patch.set ("fx_eq_on", P[161] >= 0.5f ? 1.0f : 0.0f);
    patch.set ("fx_eq_low_freq", 20.0f * std::pow (1000.0f, P[88]));
    patch.set ("fx_eq_high_freq", 20.0f * std::pow (1000.0f, P[89]));
    patch.set ("fx_eq_low_gain", P[92] * 48.0f - 24.0f);
    patch.set ("fx_eq_high_gain", P[93] * 48.0f - 24.0f);

    patch.set ("fx_filter_on", P[162] >= 0.5f ? 1.0f : 0.0f);
    patch.set ("fx_filter_mix", P[141]);
    patch.set ("fx_filter_cutoff", cutoffHz (P[143]));
    patch.set ("fx_filter_resonance", P[144] * 0.9f);

    if (P[163] >= 0.5f)
    {
        log.add ("Serum Hyper/Dimension approximated with the chorus.");
        if (P[157] < 0.5f)
        {
            patch.set ("fx_chorus_on", 1.0f);
            patch.set ("fx_chorus_mix", P[147]);
            patch.set ("fx_chorus_voices", 4.0f);
            patch.set ("fx_chorus_depth", 0.3f + P[149] * 0.5f);
        }
    }

    // FX order: one rack position per effect
    {
        static const int serumToFlux[10] { fxDistortion, fxFlanger, fxPhaser, fxChorus, fxDelay, fxCompressor, fxReverb, fxEQ, fxFilter, -1 };
        std::vector<std::pair<int, int>> slots;
        for (int i = 0; i < 10; ++i)
            slots.push_back ({ b.i32 (0x3BE0 + 4 * (size_t) i), i });
        std::stable_sort (slots.begin(), slots.end());

        EffectsChain::Order order {};
        int n = 0;
        for (const auto& s : slots)
            if (serumToFlux[s.second] >= 0)
                order[(size_t) n++] = serumToFlux[s.second];
        order[(size_t) n++] = fxLimiter;
        if (n == numFxTypes)
            patch.fxOrder = order;
    }
    patch.set ("fx_limiter_on", 1.0f);

    log.removeDuplicates (false);
    return true;
}
}
