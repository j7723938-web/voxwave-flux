#include "VitalPresetLoader.h"
#include "../DSP/FactoryWavetables.h"
#include "../DSP/FilterEngine.h"

namespace flux
{
namespace
{
    float midiToHz (float note) { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }

    /** Vital tempo list "32/1" .. "1/64" (index) -> our LFO division index. */
    int vitalTempoToDivision (int idx) { return juce::jlimit (0, 9, idx - 2); }

    double vitalTempoBeats (int idx)
    {
        static const double beats[] { 128, 64, 32, 16, 8, 4, 2, 1, 0.5, 0.25, 0.125, 0.0625 };
        return beats[juce::jlimit (0, 11, idx)];
    }

    struct Reader
    {
        const juce::var& s;
        float get (const juce::String& key, float def = 0.0f) const
        {
            const auto v = s.getProperty (key, juce::var());
            return v.isVoid() || v.isUndefined() ? def : (float) (double) v;
        }
        bool has (const juce::String& key) const { return s.hasProperty (key); }
    };

    std::vector<float> decodeFloats (const juce::String& base64)
    {
        juce::MemoryOutputStream out;
        if (! juce::Base64::convertFromBase64 (out, base64))
            return {};
        std::vector<float> v (out.getDataSize() / sizeof (float));
        std::memcpy (v.data(), out.getData(), v.size() * sizeof (float));
        for (auto& x : v)
            x = juce::ByteOrder::swapIfBigEndian (x);
        return v;
    }

    /** Vital stores audio (sample source, wavetable audio files) as 16-bit little-endian PCM. */
    std::vector<float> decodePcm16 (const juce::String& base64)
    {
        juce::MemoryOutputStream out;
        if (! juce::Base64::convertFromBase64 (out, base64))
            return {};
        const auto* bytes = static_cast<const juce::uint8*> (out.getData());
        std::vector<float> v (out.getDataSize() / 2);
        for (size_t i = 0; i < v.size(); ++i)
            v[i] = (float) (juce::int16) juce::ByteOrder::littleEndianShort (bytes + 2 * i) / 32768.0f;
        return v;
    }

    /** Renders a Vital line (points x,y with y = 0 at the top) to a 2048-sample cycle. */
    void renderLine (const juce::var& line, float* out)
    {
        LfoShapeData shape;
        shape.points.clear();
        const auto* pts = line.getProperty ("points", {}).getArray();
        const auto* powers = line.getProperty ("powers", {}).getArray();
        if (pts != nullptr)
            for (int i = 0; i + 1 < pts->size(); i += 2)
            {
                const float power = powers != nullptr && i / 2 < powers->size() ? (float) (*powers)[i / 2] : 0.0f;
                shape.points.push_back ({ (float) (*pts)[i], 1.0f - (float) (*pts)[i + 1], juce::jlimit (-1.0f, 1.0f, -power / 8.0f) });
            }
        shape.sanitise();
        for (int i = 0; i < WavetableData::frameSize; ++i)
            out[i] = shape.evaluate ((float) i / (float) WavetableData::frameSize) * 2.0f - 1.0f;
    }

    /** Builds a wavetable from settings.wavetables[i]. Returns nullptr if nothing usable. */
    WavetableData::Ptr readWavetable (const juce::var& wt, juce::StringArray& log, int oscIndex)
    {
        const auto name = wt.getProperty ("name", "Vital Table").toString();
        const auto* groups = wt.getProperty ("groups", {}).getArray();
        if (groups == nullptr || groups->isEmpty())
            return nullptr;

        if (groups->size() > 1)
            log.add ("OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + oscIndex)) + ": only the first of "
                     + juce::String (groups->size()) + " wavetable layers was imported.");

        const auto* components = (*groups)[0].getProperty ("components", {}).getArray();
        if (components == nullptr || components->isEmpty())
            return nullptr;

        const auto& source = (*components)[0];
        const auto type = source.getProperty ("type", {}).toString();
        if (components->size() > 1)
            log.add ("OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + oscIndex)) + ": wavetable modifiers ("
                     + juce::String (components->size() - 1) + ") skipped.");

        constexpr int N = WavetableData::frameSize;

        if (type == "Audio File Source")
        {
            const auto audio = decodePcm16 (source.getProperty ("audio_file", {}).toString());
            if (audio.empty())
                return nullptr;
            const int window = (int) (double) source.getProperty ("window_size", N);
            log.add ("OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + oscIndex)) + ": audio-file wavetable approximated.");
            return WavetableData::fromAudio (name, audio.data(), (int) audio.size(), juce::jlimit (16, N * 4, window));
        }

        const auto* keyframes = source.getProperty ("keyframes", {}).getArray();
        if (keyframes == nullptr || keyframes->isEmpty())
            return nullptr;

        struct Key { int pos; std::vector<float> data; };
        std::vector<Key> keys;
        for (const auto& k : *keyframes)
        {
            Key key { (int) (double) k.getProperty ("position", 0), std::vector<float> ((size_t) N, 0.0f) };
            if (k.hasProperty ("wave_data"))
            {
                const auto d = decodeFloats (k.getProperty ("wave_data", {}).toString());
                if ((int) d.size() >= N)
                    std::copy (d.begin(), d.begin() + N, key.data.begin());
            }
            else if (k.hasProperty ("line"))
            {
                renderLine (k.getProperty ("line", {}), key.data.data());
            }
            else
            {
                continue;
            }
            keys.push_back (std::move (key));
        }
        if (keys.empty())
            return nullptr;

        std::sort (keys.begin(), keys.end(), [] (const Key& a, const Key& b) { return a.pos < b.pos; });
        const int interpolation = (int) (double) source.getProperty ("interpolation_style", 1);
        const int lastPos = juce::jlimit (0, 256, keys.back().pos);
        const int frames = juce::jlimit (1, WavetableData::maxFrames, lastPos + 1);

        std::vector<float> all ((size_t) frames * N);
        for (int f = 0; f < frames; ++f)
        {
            const float pos = frames > 1 ? (float) f * (float) lastPos / (float) (frames - 1) : 0.0f;
            size_t k1 = 0;
            while (k1 + 1 < keys.size() && (float) keys[k1 + 1].pos <= pos)
                ++k1;
            const size_t k2 = juce::jmin (keys.size() - 1, k1 + 1);
            float t = 0.0f;
            if (k2 != k1 && interpolation != 0)
                t = (pos - (float) keys[k1].pos) / (float) juce::jmax (1, keys[k2].pos - keys[k1].pos);
            float* dst = all.data() + (size_t) f * N;
            for (int i = 0; i < N; ++i)
                dst[i] = keys[k1].data[(size_t) i] + t * (keys[k2].data[(size_t) i] - keys[k1].data[(size_t) i]);
        }

        return WavetableData::fromFrames (name, all.data(), frames);
    }

    /** Vital filter model/style/blend -> Flux filter type + morph. */
    std::pair<int, float> mapFilter (int model, int style, float blend)
    {
        const int region = juce::jlimit (0, 2, (int) std::floor (blend + 0.25f));   // 0 LP, 1 BP, 2 HP
        const float frac = juce::jlimit (0.0f, 1.0f, blend - (float) region);
        const bool steep = style == 1;

        switch (model)
        {
            case 0: case 3:   // Analog / Digital
                if (style >= 2) return { style == 2 ? fDualNotch : fDualBP, 0.3f };
                if (region == 0) return { steep ? fLP24 : fLP12, frac };
                if (region == 1) return { steep ? fBP24 : fBP12, frac };
                return { steep ? fHP24 : fHP12, 0.0f };
            case 1:           // Dirty
                return { region >= 2 ? fDirtyHP : fDirtyLP, 0.4f };
            case 2:           // Ladder
                if (region == 0) return { steep ? fLadderLP24 : fLadderLP12, 0.0f };
                if (region == 1) return { fLadderBP, 0.0f };
                return { fLadderHP24, 0.0f };
            case 4:           // Diode
                return { fDiodeLP, 0.0f };
            case 5:           // Formant
                return { fVowel, 0.5f };
            case 6:           // Comb
                return { (style % 2 == 1) ? fCombMinus : fCombPlus, juce::jlimit (0.0f, 1.0f, blend * 0.25f) };
            case 7:           // Phaser
                return { style == 1 ? fPhaser4 : fPhaser8, 0.5f };
            default:
                return { fLP12, 0.0f };
        }
    }

    juce::String categoryFromStyle (const juce::String& style)
    {
        const auto s = style.toLowerCase();
        if (s.contains ("bass")) return "Bass";
        if (s.contains ("lead")) return "Lead";
        if (s.contains ("pad")) return "Pad";
        if (s.contains ("key")) return "Keys";
        if (s.contains ("pluck")) return "Pluck";
        if (s.contains ("seq") || s.contains ("arp")) return "Arp";
        if (s.contains ("fx") || s.contains ("experiment") || s.contains ("drum")) return "FX";
        return style.isNotEmpty() ? style : "Imported";
    }

    /** Vital modulation destination -> Flux parameter id and amount scale. */
    std::pair<juce::String, float> mapDestination (const juce::String& d)
    {
        auto oscLetter = [] (const juce::String& n) { return juce::String::charToString ((juce::juce_wchar) ('a' + n.getIntValue() - 1)); };

        if (d.startsWith ("osc_"))
        {
            const auto n = d.substring (4, 5);
            if (n.getIntValue() < 1 || n.getIntValue() > 3) return {};
            const auto field = d.substring (6);
            const auto p = "osc_" + oscLetter (n) + "_";
            if (field == "wave_frame")              return { p + "wt_position", 1.0f };
            if (field == "level")                   return { p + "level", 1.0f };
            if (field == "pan")                     return { p + "pan", 1.0f };
            if (field == "transpose")               return { p + "semi", 2.0f };
            if (field == "tune")                    return { p + "fine", 1.0f };
            if (field == "unison_detune")           return { p + "unison_detune", 1.0f };
            if (field == "unison_blend")            return { p + "unison_blend", 1.0f };
            if (field == "stereo_spread")           return { p + "unison_spread", 1.0f };
            if (field == "phase")                   return { p + "phase", 1.0f };
            if (field == "random_phase")            return { p + "random_phase", 1.0f };
            if (field == "spectral_morph_amount")   return { p + "spectral_amount", 1.0f };
            if (field == "distortion_amount")       return { p + "warp_amount", 1.0f };
            return {};
        }

        if (d.startsWith ("filter_1_") || d.startsWith ("filter_2_"))
        {
            const auto p = juce::String ("filter_") + (d[7] == '1' ? "a_" : "b_");
            const auto field = d.substring (9);
            if (field == "cutoff")       return { p + "cutoff", 1.07f };
            if (field == "resonance")    return { p + "resonance", 1.0f };
            if (field == "drive")        return { p + "drive", 0.83f };
            if (field == "mix")          return { p + "mix", 1.0f };
            if (field == "keytrack")     return { p + "keytrack", 1.0f };
            if (field == "blend")        return { p + "morph", 0.5f };
            if (field == "formant_x")    return { p + "morph", 1.0f };
            return {};
        }

        if (d.startsWith ("filter_fx_"))
        {
            const auto field = d.substring (10);
            if (field == "cutoff")    return { "fx_filter_cutoff", 1.07f };
            if (field == "resonance") return { "fx_filter_resonance", 1.0f };
            if (field == "mix")       return { "fx_filter_mix", 1.0f };
            return {};
        }

        if (d.startsWith ("env_"))
        {
            const int n = d.substring (4, 5).getIntValue();
            if (n < 1 || n > numEnvs) return {};
            const auto field = d.substring (6);
            const auto p = "env_" + juce::String (n) + "_";
            for (auto* f : { "delay", "attack", "hold", "decay", "sustain", "release" })
                if (field == f) return { p + f, 1.0f };
            return {};
        }

        if (d.startsWith ("lfo_"))
        {
            const int n = d.substring (4, 5).getIntValue();
            if (n < 1 || n > numLfos) return {};
            const auto field = d.substring (6);
            const auto p = "lfo_" + juce::String (n) + "_";
            if (field == "frequency")  return { p + "rate", 1.0f };
            if (field == "phase")      return { p + "phase", 1.0f };
            if (field == "fade_time")  return { p + "fade", 1.0f };
            if (field == "delay_time") return { p + "delay", 1.0f };
            if (field == "stereo")     return { p + "stereo", 1.0f };
            return {};
        }

        if (d.startsWith ("random_"))
        {
            const int n = d.substring (7, 8).getIntValue();
            if (n < 1 || n > numRandoms) return {};
            if (d.endsWith ("frequency")) return { "rnd_" + juce::String (n) + "_rate", 1.0f };
            return {};
        }

        static const std::map<juce::String, std::pair<juce::String, float>> fx {
            { "chorus_dry_wet", { "fx_chorus_mix", 1.0f } },        { "chorus_mod_depth", { "fx_chorus_depth", 1.0f } },
            { "chorus_feedback", { "fx_chorus_feedback", 1.0f } },  { "chorus_frequency", { "fx_chorus_rate", 1.0f } },
            { "delay_dry_wet", { "fx_delay_mix", 1.0f } },          { "delay_feedback", { "fx_delay_feedback", 1.0f } },
            { "delay_filter_cutoff", { "fx_delay_tone", 1.0f } },
            { "reverb_dry_wet", { "fx_reverb_mix", 1.0f } },        { "reverb_size", { "fx_reverb_size", 1.0f } },
            { "reverb_decay_time", { "fx_reverb_decay", 1.0f } },
            { "distortion_drive", { "fx_distortion_drive", 1.0f } },{ "distortion_mix", { "fx_distortion_mix", 1.0f } },
            { "phaser_dry_wet", { "fx_phaser_mix", 1.0f } },        { "phaser_feedback", { "fx_phaser_feedback", 1.0f } },
            { "phaser_center", { "fx_phaser_centre", 1.0f } },      { "phaser_frequency", { "fx_phaser_rate", 1.0f } },
            { "flanger_dry_wet", { "fx_flanger_mix", 1.0f } },      { "flanger_feedback", { "fx_flanger_feedback", 1.0f } },
            { "flanger_frequency", { "fx_flanger_rate", 1.0f } },   { "flanger_mod_depth", { "fx_flanger_depth", 1.0f } },
            { "eq_low_gain", { "fx_eq_low_gain", 1.0f } },          { "eq_band_gain", { "fx_eq_mid_gain", 1.0f } },
            { "eq_high_gain", { "fx_eq_high_gain", 1.0f } },        { "eq_band_cutoff", { "fx_eq_mid_freq", 1.0f } },
            { "volume", { "master_volume", 1.0f } },                { "portamento_time", { "glide", 1.0f } },
            { "sample_level", { "noise_level", 1.0f } },            { "sample_pan", { "noise_pan", 1.0f } },
            { "sample_transpose", { "noise_pitch", 1.0f } },        { "voice_transpose", { "tune", 1.0f } },
        };
        const auto it = fx.find (d);
        return it != fx.end() ? it->second : std::pair<juce::String, float> {};
    }

    int mapSource (const juce::String& s)
    {
        if (s.startsWith ("env_"))     { const int n = s.substring (4).getIntValue(); return n >= 1 && n <= numEnvs ? srcEnv1 + n - 1 : -1; }
        if (s.startsWith ("lfo_"))     { const int n = s.substring (4).getIntValue(); return n >= 1 && n <= numLfos ? srcLfo1 + n - 1 : -1; }
        if (s.startsWith ("random_"))  { const int n = s.substring (7).getIntValue(); return n >= 1 && n <= numRandoms ? srcRnd1 + n - 1 : -1; }
        if (s.startsWith ("macro_control_")) { const int n = s.substring (14).getIntValue(); return n >= 1 && n <= numMacros ? srcMacro1 + n - 1 : -1; }
        if (s == "velocity")      return srcVelocity;
        if (s == "note" || s == "note_in_octave") return srcNote;
        if (s == "aftertouch")    return srcAftertouch;
        if (s == "mod_wheel")     return srcModWheel;
        if (s == "pitch_wheel")   return srcPitchWheel;
        if (s == "random")        return srcNoteRandom;
        return -1;
    }
}

//==============================================================================
bool VitalPresetLoader::load (const juce::File& file, Patch& patch, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "File not found.";
        return false;
    }

    juce::var root;
    const auto result = juce::JSON::parse (file.loadFileAsString(), root);
    if (result.failed())
    {
        error = "Not a valid Vital preset: " + result.getErrorMessage();
        return false;
    }

    if (! fromJson (root, patch, error))
        return false;

    if (patch.name.isEmpty() || patch.name == "Init")
        patch.name = file.getFileNameWithoutExtension();
    return true;
}

bool VitalPresetLoader::fromJson (const juce::var& root, Patch& patch, juce::String& error)
{
    const auto settings = root.getProperty ("settings", {});
    if (! settings.isObject())
    {
        error = "Not a Vital preset (no \"settings\" object).";
        return false;
    }

    patch = Patch::init();
    auto& log = patch.importLog;
    const Reader v { settings };

    patch.name = root.getProperty ("preset_name", "").toString();
    patch.author = root.getProperty ("author", "").toString();
    patch.description = root.getProperty ("comments", "").toString();
    patch.category = categoryFromStyle (root.getProperty ("preset_style", "").toString());
    patch.tags.add ("vital-import");
    for (int m = 0; m < numMacros; ++m)
    {
        const auto n = root.getProperty ("macro" + juce::String (m + 1), "").toString();
        if (n.isNotEmpty()) patch.macroNames[(size_t) m] = n;
        patch.set ("macro_" + juce::String (m + 1), v.get ("macro_control_" + juce::String (m + 1)));
    }

    //------------------------------------------------------------------ oscillators
    const auto* tables = settings.getProperty ("wavetables", {}).getArray();
    float frameScale[numOscs] { 1.0f, 1.0f, 1.0f };

    for (int o = 0; o < numOscs; ++o)
    {
        const auto vk = "osc_" + juce::String (o + 1) + "_";
        const auto fk = "osc_" + juce::String::charToString ((juce::juce_wchar) ('a' + o)) + "_";

        WavetableData::Ptr table;
        if (tables != nullptr && o < tables->size())
            table = readWavetable ((*tables)[o], log, o);
        if (table == nullptr && v.has (vk + "wave_data"))
        {
            const auto d = decodeFloats (settings.getProperty (vk + "wave_data", {}).toString());
            table = WavetableData::fromAudio ("Vital " + juce::String (o + 1), d.data(), (int) d.size(), WavetableData::frameSize);
        }
        if (table == nullptr)
        {
            log.add ("OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + o)) + ": wavetable could not be read, using Basic Shapes.");
            table = defaultWavetable();
        }
        patch.tables[(size_t) o] = table;

        // Vital frame index 0..256 -> our position (table may have been built from fewer keyframes)
        int lastKey = 256;
        if (tables != nullptr && o < tables->size())
            if (const auto* groups = (*tables)[o].getProperty ("groups", {}).getArray())
                if (! groups->isEmpty())
                    if (const auto* comps = (*groups)[0].getProperty ("components", {}).getArray())
                        if (! comps->isEmpty())
                            if (const auto* keys = (*comps)[0].getProperty ("keyframes", {}).getArray())
                            {
                                lastKey = 0;
                                for (const auto& k : *keys)
                                    lastKey = juce::jmax (lastKey, (int) (double) k.getProperty ("position", 0));
                            }
        frameScale[o] = lastKey > 0 ? 256.0f / (float) lastKey : 0.0f;

        patch.set (fk + "on", v.get (vk + "on", o == 0 ? 1.0f : 0.0f));
        patch.set (fk + "level", v.get (vk + "level", 0.707f));
        patch.set (fk + "pan", v.get (vk + "pan"));

        const float transpose = v.get (vk + "transpose");
        const int octave = juce::jlimit (-4, 4, (int) std::lround (transpose / 12.0f));
        patch.set (fk + "octave", (float) octave);
        patch.set (fk + "semi", transpose - 12.0f * (float) octave);
        patch.set (fk + "fine", v.get (vk + "tune") * 100.0f);

        const float frame = v.get (vk + "wave_frame");
        patch.set (fk + "wt_position", lastKey > 0 ? juce::jlimit (0.0f, 1.0f, frame / (float) lastKey) : 0.0f);

        patch.set (fk + "unison_voices", v.get (vk + "unison_voices", 1));
        const float detune = v.get (vk + "unison_detune", 4.472f) / 10.0f;
        patch.set (fk + "unison_detune", detune * detune * v.get (vk + "detune_range", 2.0f) * 50.0f);
        patch.set (fk + "unison_blend", v.get (vk + "unison_blend", 0.8f));
        patch.set (fk + "unison_spread", v.get (vk + "stereo_spread", 1.0f));
        patch.set (fk + "phase", v.get (vk + "phase", 0.5f));
        patch.set (fk + "random_phase", v.get (vk + "random_phase", 1.0f));

        patch.set (fk + "spectral_mode", juce::jlimit (0.0f, 11.0f, v.get (vk + "spectral_morph_type")));
        patch.set (fk + "spectral_amount", v.get (vk + "spectral_morph_amount", 0.5f));

        const int dist = (int) v.get (vk + "distortion_type");
        const int others[numOscs][2] { { 1, 2 }, { 0, 2 }, { 0, 1 } };
        int warp = warpOff, warpSource = o == 0 ? 1 : 0;
        switch (dist)
        {
            case 0: case 1: case 2: case 3: case 4: case 5: case 6: warp = dist; break;
            case 7:  warp = warpFM; warpSource = others[o][0]; break;
            case 8:  warp = warpFM; warpSource = others[o][1]; break;
            case 9:  warp = warpFM; warpSource = 4; break;
            case 10: warp = warpRM; warpSource = others[o][0]; break;
            case 11: warp = warpRM; warpSource = others[o][1]; break;
            case 12: warp = warpRM; warpSource = 4; break;
            default: break;
        }
        patch.set (fk + "warp_mode", (float) warp);
        patch.set (fk + "warp_source", (float) warpSource);
        patch.set (fk + "warp_amount", v.get (vk + "distortion_amount", 0.5f));

        const int dest = (int) v.get (vk + "destination", 0);
        patch.set (fk + "destination", (float) (dest <= 2 ? dest : destDirect));
    }

    //------------------------------------------------------------------ sample -> noise layer
    {
        const auto sampleObj = settings.getProperty ("sample", {});
        const auto sampleName = sampleObj.getProperty ("name", "").toString();
        const bool on = v.get ("sample_on") >= 0.5f;
        int type = noiseSample;
        const auto lower = sampleName.toLowerCase();
        if (lower.contains ("white"))      type = noiseWhite;
        else if (lower.contains ("pink"))  type = noisePink;
        else if (lower.contains ("brown")) type = noiseBrown;
        else if (lower.contains ("blue"))  type = noiseBlue;
        else if (lower.contains ("violet")) type = noiseViolet;

        if (type == noiseSample && on)
        {
            const auto left = decodePcm16 (sampleObj.getProperty ("samples", {}).toString());
            const auto right = decodePcm16 (sampleObj.getProperty ("samples_stereo", {}).toString());
            const auto rate = (double) sampleObj.getProperty ("sample_rate", 44100);
            if (! left.empty())
                patch.sample = SampleData::fromInterleaved (sampleName, left.data(), right.size() == left.size() ? right.data() : nullptr,
                                                            (int) std::min<size_t> (left.size(), (size_t) (rate * SampleData::maxSeconds)), rate);
            if (patch.sample == nullptr)
                type = noiseWhite;
        }

        patch.set ("noise_on", on ? 1.0f : 0.0f);
        patch.set ("noise_type", (float) type);
        patch.set ("noise_level", v.get ("sample_level", 0.707f));
        patch.set ("noise_pan", v.get ("sample_pan"));
        patch.set ("noise_pitch", v.get ("sample_transpose"));
        patch.set ("noise_keytrack", v.get ("sample_keytrack"));
        patch.set ("noise_loop", v.get ("sample_loop", 1.0f));
        const int dest = (int) v.get ("sample_destination", 0);
        patch.set ("noise_destination", (float) (dest <= 2 ? dest : destDirect));
    }
    patch.set ("sub_on", 0.0f);

    //------------------------------------------------------------------ filters
    for (int f = 0; f < numFilters; ++f)
    {
        const auto vk = "filter_" + juce::String (f + 1) + "_";
        const auto fk = juce::String ("filter_") + (f == 0 ? "a_" : "b_");
        const auto mapped = mapFilter ((int) v.get (vk + "model"), (int) v.get (vk + "style"), v.get (vk + "blend"));

        patch.set (fk + "on", v.get (vk + "on"));
        patch.set (fk + "type", (float) mapped.first);
        patch.set (fk + "morph", mapped.first == fVowel ? v.get (vk + "formant_x", 0.5f) : mapped.second);
        float cutoff = midiToHz (v.get (vk + "cutoff", 60.0f));
        if (mapped.first == fVowel)
            cutoff = 1000.0f * std::exp2 (v.get (vk + "formant_transpose") / 12.0f);
        patch.set (fk + "cutoff", cutoff);
        patch.set (fk + "resonance", v.get (vk + "resonance", 0.5f) * 0.9f);
        patch.set (fk + "drive", v.get (vk + "drive") / 24.0f);
        patch.set (fk + "mix", v.get (vk + "mix", 1.0f));
        patch.set (fk + "keytrack", v.get (vk + "keytrack"));
    }
    patch.set ("filter_routing", (float) (v.get ("filter_2_filter_input") >= 0.5f ? routeSerial : routeParallel));

    //------------------------------------------------------------------ envelopes
    for (int e = 0; e < numEnvs; ++e)
    {
        const auto k = "env_" + juce::String (e + 1) + "_";
        auto time = [&] (const char* name, float def) { const float x = v.get (k + name, def); return x * x * x * x; };
        patch.set (k + "delay", time ("delay", 0.0f));
        patch.set (k + "attack", time ("attack", 0.1495f));
        patch.set (k + "hold", time ("hold", 0.0f));
        patch.set (k + "decay", time ("decay", 1.0f));
        patch.set (k + "sustain", v.get (k + "sustain", 1.0f));
        patch.set (k + "release", time ("release", 0.5476f));
        patch.set (k + "attack_curve", juce::jlimit (-1.0f, 1.0f, -v.get (k + "attack_power") / 6.0f));
        patch.set (k + "decay_curve", juce::jlimit (-1.0f, 1.0f, -v.get (k + "decay_power", -2.0f) / 6.0f));
        patch.set (k + "release_curve", juce::jlimit (-1.0f, 1.0f, -v.get (k + "release_power", -2.0f) / 6.0f));
    }

    //------------------------------------------------------------------ LFOs
    const auto* lfoShapes = settings.getProperty ("lfos", {}).getArray();
    for (int l = 0; l < numLfos; ++l)
    {
        const auto k = "lfo_" + juce::String (l + 1) + "_";
        const int sync = (int) v.get (k + "sync", 1.0f);
        patch.set (k + "shape", (float) shapeCustom);
        patch.set (k + "rate", std::exp2 (v.get (k + "frequency", 1.0f)));
        patch.set (k + "sync", (float) (sync >= 1 && sync <= 3 ? sync : 0));
        patch.set (k + "division", (float) vitalTempoToDivision ((int) v.get (k + "tempo", 7.0f)));
        const int syncType = (int) v.get (k + "sync_type");
        patch.set (k + "mode", (float) (syncType == 1 ? LfoEngine::FreeRun : (syncType == 2 || syncType == 3) ? LfoEngine::OneShot : LfoEngine::Retrigger));
        patch.set (k + "phase", v.get (k + "phase"));
        patch.set (k + "fade", v.get (k + "fade_time"));
        patch.set (k + "delay", v.get (k + "delay_time"));
        patch.set (k + "stereo", v.get (k + "stereo"));

        if (lfoShapes != nullptr && l < lfoShapes->size())
        {
            const auto& shape = (*lfoShapes)[l];
            const auto* pts = shape.getProperty ("points", {}).getArray();
            const auto* powers = shape.getProperty ("powers", {}).getArray();
            if (pts != nullptr && pts->size() >= 4)
            {
                LfoShapeData data;
                data.points.clear();
                for (int i = 0; i + 1 < pts->size(); i += 2)
                {
                    const float power = powers != nullptr && i / 2 < powers->size() ? (float) (*powers)[i / 2] : 0.0f;
                    data.points.push_back ({ (float) (*pts)[i], 1.0f - (float) (*pts)[i + 1], juce::jlimit (-1.0f, 1.0f, -power / 8.0f) });
                }
                data.sanitise();
                patch.lfoShapes[(size_t) l] = data;
            }
        }
    }

    //------------------------------------------------------------------ randoms
    for (int r = 0; r < numRandoms; ++r)
    {
        const auto k = "random_" + juce::String (r + 1) + "_";
        const auto fk = "rnd_" + juce::String (r + 1) + "_";
        const int style = (int) v.get (k + "style");
        patch.set (fk + "style", (float) juce::jlimit (0, 3, style));
        patch.set (fk + "rate", std::exp2 (v.get (k + "frequency", 1.0f)));
        const int sync = (int) v.get (k + "sync", 1.0f);
        patch.set (fk + "sync", (float) (sync >= 1 && sync <= 3 ? sync : 0));
        patch.set (fk + "division", (float) vitalTempoToDivision ((int) v.get (k + "tempo", 8.0f)));
        patch.set (fk + "stereo", v.get (k + "stereo"));
    }

    //------------------------------------------------------------------ modulations
    if (const auto* mods = settings.getProperty ("modulations", {}).getArray())
    {
        const auto& R = reg();
        for (int i = 0; i < mods->size(); ++i)
        {
            const auto src = (*mods)[i].getProperty ("source", "").toString();
            const auto dst = (*mods)[i].getProperty ("destination", "").toString();
            if (src.isEmpty() || dst.isEmpty())
                continue;

            const auto prefix = "modulation_" + juce::String (i + 1) + "_";
            if (v.get (prefix + "bypass") >= 0.5f)
                continue;

            const int source = mapSource (src);
            const auto target = mapDestination (dst);
            const int targetIndex = target.first.isNotEmpty() ? R.indexOf (target.first) : -1;
            if (source < 0 || targetIndex < 0 || ! R[targetIndex].modulatable)
            {
                log.add ("Modulation " + src + " -> " + dst + " has no equivalent and was skipped.");
                continue;
            }

            ModRouting m;
            m.source = source;
            m.target = targetIndex;
            float amount = v.get (prefix + "amount") * target.second;
            if (dst.endsWith ("wave_frame"))
            {
                const int o = dst.substring (4, 5).getIntValue() - 1;
                amount *= juce::isPositiveAndBelow (o, numOscs) ? frameScale[o] : 1.0f;
            }
            m.amount = juce::jlimit (-1.0f, 1.0f, amount);
            m.bipolar = v.get (prefix + "bipolar") >= 0.5f;
            if (patch.mods.size() < (size_t) ModTable::maxRoutings)
                patch.mods.push_back (m);
        }
    }

    //------------------------------------------------------------------ voicing
    const int poly = (int) v.get ("polyphony", 8.0f);
    patch.set ("polyphony", (float) juce::jlimit (1, 32, poly));
    patch.set ("voice_mode", poly <= 1 ? (v.get ("legato") >= 0.5f ? 2.0f : 1.0f) : 0.0f);
    const float porta = v.get ("portamento_time", -10.0f);
    patch.set ("glide", porta <= -9.5f ? 0.0f : std::exp2 (porta));
    patch.set ("glide_mode", v.get ("portamento_force") >= 0.5f ? 0.0f : 1.0f);
    patch.set ("pitch_bend_range", v.get ("pitch_bend_range", 2.0f));
    patch.set ("velocity", std::abs (v.get ("velocity_track")));
    patch.set ("tune", v.get ("voice_transpose") + v.get ("voice_tune"));
    const float volume = v.get ("volume", 5473.04f);
    patch.set ("master_volume", -6.0f + (volume > 1.0f ? 20.0f * std::log10 (volume / 5473.04f) : -60.0f));

    //------------------------------------------------------------------ effects
    const double bpm = 120.0;
    auto rateFrom = [&] (const juce::String& k) -> float
    {
        if (v.get (k + "_sync") >= 0.5f)
            return (float) (1.0 / (vitalTempoBeats ((int) v.get (k + "_tempo", 4.0f)) * 60.0 / bpm));
        return std::exp2 (v.get (k + "_frequency", -2.0f));
    };

    patch.set ("fx_chorus_on", v.get ("chorus_on"));
    patch.set ("fx_chorus_mix", v.get ("chorus_dry_wet", 0.5f));
    patch.set ("fx_chorus_feedback", std::abs (v.get ("chorus_feedback", 0.4f)));
    patch.set ("fx_chorus_rate", rateFrom ("chorus"));
    patch.set ("fx_chorus_depth", v.get ("chorus_mod_depth", 0.5f));
    patch.set ("fx_chorus_delay", 1000.0f * 0.5f * (std::exp2 (v.get ("chorus_delay_1", -9.0f)) + std::exp2 (v.get ("chorus_delay_2", -7.0f))));
    patch.set ("fx_chorus_voices", juce::jlimit (1.0f, 4.0f, v.get ("chorus_voices", 4.0f)));

    patch.set ("fx_delay_on", v.get ("delay_on"));
    patch.set ("fx_delay_mix", v.get ("delay_dry_wet", 0.33f));
    patch.set ("fx_delay_feedback", std::abs (v.get ("delay_feedback", 0.5f)));
    {
        const int sync = (int) v.get ("delay_sync", 1.0f);
        patch.set ("fx_delay_sync", sync >= 1 ? 1.0f : 0.0f);
        double beats = vitalTempoBeats ((int) v.get ("delay_tempo", 9.0f));
        if (sync == 2) beats *= 1.5;
        if (sync == 3) beats *= 2.0 / 3.0;
        int best = 0;
        for (int i = 0; i < delayDivisionNames().size(); ++i)
            if (std::abs (delayDivisionBeats (i) - beats) < std::abs (delayDivisionBeats (best) - beats))
                best = i;
        patch.set ("fx_delay_division", (float) best);
        patch.set ("fx_delay_time", 1000.0f / std::exp2 (v.get ("delay_frequency", 2.0f)));
        const int style = (int) v.get ("delay_style");
        patch.set ("fx_delay_mode", style == 0 ? 2.0f : (style == 1 ? 0.0f : 1.0f));
        patch.set ("fx_delay_tone", midiToHz (v.get ("delay_filter_cutoff", 60.0f) + 24.0f));
    }

    patch.set ("fx_reverb_on", v.get ("reverb_on"));
    patch.set ("fx_reverb_mix", v.get ("reverb_dry_wet", 0.25f));
    patch.set ("fx_reverb_size", v.get ("reverb_size", 0.5f));
    patch.set ("fx_reverb_decay", std::exp2 (v.get ("reverb_decay_time", 0.0f)));
    patch.set ("fx_reverb_damping", juce::jlimit (0.0f, 1.0f, 0.3f - v.get ("reverb_high_shelf_gain", -1.0f) / 8.0f));
    patch.set ("fx_reverb_predelay", v.get ("reverb_delay") * 1000.0f);

    patch.set ("fx_distortion_on", v.get ("distortion_on"));
    {
        static const int types[] { 0, 1, 2, 2, 3, 4 };
        patch.set ("fx_distortion_type", (float) types[juce::jlimit (0, 5, (int) v.get ("distortion_type"))]);
        patch.set ("fx_distortion_drive", v.get ("distortion_drive"));
        patch.set ("fx_distortion_mix", v.get ("distortion_mix", 1.0f));
    }

    patch.set ("fx_compressor_on", v.get ("compressor_on"));
    if (v.get ("compressor_on") >= 0.5f)
    {
        patch.set ("fx_compressor_threshold", v.get ("compressor_band_upper_threshold", -25.0f));
        patch.set ("fx_compressor_ratio", 4.0f);
        patch.set ("fx_compressor_makeup", juce::jlimit (0.0f, 24.0f, v.get ("compressor_band_gain", 0.0f) * 0.4f * v.get ("compressor_mix", 1.0f)));
        log.add ("Vital's multiband compressor was approximated with a single-band compressor.");
    }

    patch.set ("fx_eq_on", v.get ("eq_on"));
    patch.set ("fx_eq_low_freq", midiToHz (v.get ("eq_low_cutoff", 40.0f)));
    patch.set ("fx_eq_low_gain", v.get ("eq_low_gain"));
    patch.set ("fx_eq_mid_freq", midiToHz (v.get ("eq_band_cutoff", 80.0f)));
    patch.set ("fx_eq_mid_gain", v.get ("eq_band_gain"));
    patch.set ("fx_eq_mid_q", 0.4f + v.get ("eq_band_resonance", 0.447f) * 4.0f);
    patch.set ("fx_eq_high_freq", midiToHz (v.get ("eq_high_cutoff", 100.0f)));
    patch.set ("fx_eq_high_gain", v.get ("eq_high_gain"));

    patch.set ("fx_phaser_on", v.get ("phaser_on"));
    patch.set ("fx_phaser_mix", v.get ("phaser_dry_wet", 1.0f));
    patch.set ("fx_phaser_feedback", v.get ("phaser_feedback", 0.5f));
    patch.set ("fx_phaser_rate", rateFrom ("phaser"));
    patch.set ("fx_phaser_depth", juce::jlimit (0.0f, 1.0f, v.get ("phaser_mod_depth", 24.0f) / 48.0f));
    patch.set ("fx_phaser_centre", midiToHz (v.get ("phaser_center", 80.0f)));

    patch.set ("fx_flanger_on", v.get ("flanger_on"));
    patch.set ("fx_flanger_mix", v.get ("flanger_dry_wet", 0.5f));
    patch.set ("fx_flanger_feedback", v.get ("flanger_feedback", 0.5f));
    patch.set ("fx_flanger_rate", rateFrom ("flanger"));
    patch.set ("fx_flanger_depth", v.get ("flanger_mod_depth", 0.5f));
    patch.set ("fx_flanger_delay", 1000.0f / midiToHz (v.get ("flanger_center", 64.0f)));

    patch.set ("fx_filter_on", v.get ("filter_fx_on"));
    {
        const auto mapped = mapFilter ((int) v.get ("filter_fx_model"), (int) v.get ("filter_fx_style"), v.get ("filter_fx_blend"));
        int t = 1;
        switch (mapped.first)
        {
            case fLP12: case fLadderLP12: t = 0; break;
            case fHP12: t = 2; break;
            case fHP24: case fLadderHP24: case fDirtyHP: t = 3; break;
            case fBP12: case fBP24: case fLadderBP: t = 4; break;
            case fNotch12: case fNotch24: case fDualNotch: t = 5; break;
            default: t = 1; break;
        }
        patch.set ("fx_filter_type", (float) t);
        patch.set ("fx_filter_cutoff", midiToHz (v.get ("filter_fx_cutoff", 60.0f)));
        patch.set ("fx_filter_resonance", v.get ("filter_fx_resonance", 0.5f) * 0.9f);
        patch.set ("fx_filter_mix", v.get ("filter_fx_mix", 1.0f));
    }

    patch.fxOrder = { fxDistortion, fxCompressor, fxEQ, fxFilter, fxChorus, fxPhaser, fxFlanger, fxDelay, fxReverb, fxLimiter };
    patch.set ("fx_limiter_on", 1.0f);

    if (v.get ("mpe_enabled") >= 0.5f)
        log.add ("MPE settings were skipped.");

    log.removeDuplicates (false);
    return true;
}
}
