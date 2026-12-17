#include "VitalConvert.h"
#include "../Params.h"

namespace flux
{
namespace
{
    constexpr int vitalFrameSize = 2048;
    constexpr float vitalLastFrame = 256.0f;

    float hzToNote (float hz)
    {
        return juce::jlimit (8.0f, 136.0f, 69.0f + 12.0f * std::log2 (juce::jmax (1.0f, hz) / 440.0f));
    }

    float secondsToQuartic (float s)     { return std::pow (juce::jmax (0.0f, s), 0.25f); }
    float gainToQuadratic (float g)      { return std::sqrt (juce::jlimit (0.0f, 1.0f, g)); }
    float rateToLog2 (float hz)          { return std::log2 (juce::jmax (0.0001f, hz)); }

    /** v1 division index (8/1 .. 1/64) -> engine tempo index (cycles per beat table). */
    int divisionToTempo (int division)   { return juce::jlimit (1, 12, division + 3); }

    /** v1 delay divisions -> engine tempo index + sync style (1 normal, 2 dotted, 3 triplet). */
    std::pair<int, int> delayDivision (int division)
    {
        // "1/1", "1/2", "1/2 D", "1/2 T", "1/4", "1/4 D", "1/4 T", "1/8", "1/8 D", "1/8 T", "1/16", "1/16 D", "1/16 T", "1/32"
        static const int tempo[] { 6, 7, 7, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10, 11 };
        static const int style[] { 1, 1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3, 1 };
        const int d = juce::jlimit (0, 13, division);
        return { tempo[d], style[d] };
    }

    struct FilterSetting { int model, style; float blend; };

    FilterSetting filterType (int type, float morph, juce::StringArray& log, const juce::String& name)
    {
        // Order of filterTypeNames() in Params.cpp
        switch (type)
        {
            case 0:  return { 0, 0, 0.0f };   // Lowpass 12
            case 1:  return { 0, 1, 0.0f };   // Lowpass 24
            case 2:  return { 0, 0, 2.0f };   // Highpass 12
            case 3:  return { 0, 1, 2.0f };   // Highpass 24
            case 4:  return { 0, 0, 1.0f };   // Bandpass 12
            case 5:  return { 0, 1, 1.0f };   // Bandpass 24
            case 6:  return { 0, 2, 1.0f };   // Notch 12
            case 7:  return { 0, 3, 1.0f };   // Notch 24
            case 8:  return { 0, 4, 1.0f };   // Peak
            case 9:  return { 7, 0, 1.0f };   // All Pass -> phaser model
            case 10: return { 3, 0, morph * 2.0f }; // SVF Morph -> digital, blend = morph
            case 11: return { 2, 1, 0.0f };   // Ladder LP 24
            case 12: return { 2, 0, 0.0f };   // Ladder LP 12
            case 13: return { 2, 1, 2.0f };   // Ladder HP 24
            case 14: return { 2, 0, 1.0f };   // Ladder BP
            case 15: return { 4, 0, 0.0f };   // Diode LP
            case 16: return { 1, 0, 0.0f };   // Dirty LP
            case 17: return { 1, 0, 2.0f };   // Dirty HP
            case 18: return { 1, 1, 0.0f };   // Scream
            case 19: return { 6, 0, 0.0f };   // Comb +
            case 20: return { 6, 1, 0.0f };   // Comb -
            case 21: return { 6, 2, 0.0f };   // Comb Damped
            case 22: return { 6, 3, 0.0f };   // Flange +
            case 23: return { 6, 4, 0.0f };   // Flange -
            case 24: return { 7, 0, 1.0f };   // Phaser 4
            case 25: return { 7, 1, 1.0f };   // Phaser 8
            case 26: return { 5, 0, 1.0f };   // Vowel
            case 27: return { 5, 1, 1.0f };   // Formant Shift
            case 29: return { 0, 3, 0.0f };   // Dual LP
            case 30: return { 0, 3, 2.0f };   // Dual HP
            case 31: return { 0, 3, 1.0f };   // Dual BP
            case 32: return { 0, 2, 1.0f };   // Dual Notch
            case 33: return { 0, 2, 0.0f };   // LP + HP
            case 34: return { 0, 5, 0.0f };   // Low Shelf
            case 35: return { 0, 5, 2.0f };   // High Shelf
            default: break;
        }
        log.add (name + ": filter type has no engine equivalent, using Lowpass 12");
        return { 0, 0, 0.0f };
    }

    /** v1 parameter id -> engine control, for modulation targets. */
    juce::String engineTarget (const juce::String& id)
    {
        for (int o = 0; o < numOscs; ++o)
        {
            const auto p = "osc_" + juce::String::charToString ((juce::juce_wchar) ('a' + o)) + "_";
            const auto v = "osc_" + juce::String (o + 1) + "_";
            if (! id.startsWith (p))
                continue;
            const auto k = id.substring (p.length());
            if (k == "wt_position")     return v + "wave_frame";
            if (k == "level")           return v + "level";
            if (k == "pan")             return v + "pan";
            if (k == "fine")            return v + "tune";
            if (k == "semi")            return v + "transpose";
            if (k == "unison_detune")   return v + "unison_detune";
            if (k == "unison_blend")    return v + "unison_blend";
            if (k == "unison_spread")   return v + "stereo_spread";
            if (k == "spectral_amount") return v + "spectral_morph_amount";
            if (k == "warp_amount")     return v + "distortion_amount";
            if (k == "phase")           return v + "phase";
            return {};
        }
        for (int f = 0; f < numFilters; ++f)
        {
            const auto p = juce::String ("filter_") + (f == 0 ? "a_" : "b_");
            const auto v = "filter_" + juce::String (f + 1) + "_";
            if (! id.startsWith (p))
                continue;
            const auto k = id.substring (p.length());
            if (k == "cutoff" || k == "resonance" || k == "drive" || k == "mix" || k == "keytrack") return v + k;
            if (k == "morph") return v + "blend";
            return {};
        }
        if (id.startsWith ("env_"))
        {
            const auto rest = id.substring (4);
            const auto n = rest.upToFirstOccurrenceOf ("_", false, false);
            const auto k = rest.fromFirstOccurrenceOf ("_", false, false);
            if (k == "delay" || k == "attack" || k == "hold" || k == "decay" || k == "sustain" || k == "release")
                return "env_" + n + "_" + k;
            return {};
        }
        if (id.startsWith ("lfo_"))
        {
            const auto rest = id.substring (4);
            const auto n = rest.upToFirstOccurrenceOf ("_", false, false);
            const auto k = rest.fromFirstOccurrenceOf ("_", false, false);
            if (k == "rate")   return "lfo_" + n + "_frequency";
            if (k == "phase")  return "lfo_" + n + "_phase";
            if (k == "stereo") return "lfo_" + n + "_stereo";
            return {};
        }
        if (id.startsWith ("macro_"))       return "macro_control_" + id.substring (6);
        if (id == "noise_level")            return "sample_level";
        if (id == "noise_pan")              return "sample_pan";
        if (id == "glide")                  return "portamento_time";
        if (id == "master_volume")          return "volume";
        if (id == "tune")                   return "voice_transpose";
        if (id == "fx_distortion_drive")    return "distortion_drive";
        if (id == "fx_distortion_mix")      return "distortion_mix";
        if (id == "fx_chorus_mix")          return "chorus_dry_wet";
        if (id == "fx_chorus_depth")        return "chorus_mod_depth";
        if (id == "fx_delay_mix")           return "delay_dry_wet";
        if (id == "fx_delay_feedback")      return "delay_feedback";
        if (id == "fx_reverb_mix")          return "reverb_dry_wet";
        if (id == "fx_reverb_size")         return "reverb_size";
        if (id == "fx_phaser_mix")          return "phaser_dry_wet";
        if (id == "fx_flanger_mix")         return "flanger_dry_wet";
        if (id == "fx_filter_cutoff")       return "filter_fx_cutoff";
        if (id == "fx_filter_resonance")    return "filter_fx_resonance";
        return {};
    }

    juce::String engineSource (int s)
    {
        switch (s)
        {
            case srcEnv1: return "env_1";
            case srcEnv2: return "env_2";
            case srcEnv3: return "env_3";
            case srcEnv4: return "env_4";
            case srcLfo1: return "lfo_1";
            case srcLfo2: return "lfo_2";
            case srcLfo3: return "lfo_3";
            case srcLfo4: return "lfo_4";
            case srcRnd1: return "random_1";
            case srcRnd2: return "random_2";
            case srcVelocity: return "velocity";
            case srcNote: return "note";
            case srcAftertouch: return "aftertouch";
            case srcModWheel: return "mod_wheel";
            case srcPitchWheel: return "pitch_wheel";
            case srcMacro1: return "macro_control_1";
            case srcMacro2: return "macro_control_2";
            case srcMacro3: return "macro_control_3";
            case srcMacro4: return "macro_control_4";
            case srcNoteRandom: return "random";
            default: return {};
        }
    }

    json lfoShapeJson (int shape, const LfoShapeData& custom, float smooth)
    {
        // Engine line generators: y = 0 is the top (value 1).
        std::vector<std::array<float, 3>> pts;   // x, value, power
        bool smoothShape = false;

        switch (shape)
        {
            case 0: pts = { { 0.0f, 0.0f, 0 }, { 0.5f, 1.0f, 0 }, { 1.0f, 0.0f, 0 } }; smoothShape = true; break;  // Sine
            case 1: pts = { { 0.0f, 0.0f, 0 }, { 0.5f, 1.0f, 0 }, { 1.0f, 0.0f, 0 } }; break;                       // Triangle
            case 2: pts = { { 0.0f, 0.0f, 0 }, { 1.0f, 1.0f, 0 } }; break;                                           // Saw up
            case 3: pts = { { 0.0f, 1.0f, 0 }, { 1.0f, 0.0f, 0 } }; break;                                           // Saw down
            case 4: pts = { { 0.0f, 1.0f, 0 }, { 0.5f, 1.0f, 0 }, { 0.5f, 0.0f, 0 }, { 1.0f, 0.0f, 0 } }; break;     // Square
            case 5: case 6:                                                                                          // S&H / Random: steps
                pts = { { 0.0f, 0.7f, 0 }, { 0.25f, 0.7f, 0 }, { 0.25f, 0.2f, 0 }, { 0.5f, 0.2f, 0 },
                        { 0.5f, 0.9f, 0 }, { 0.75f, 0.9f, 0 }, { 0.75f, 0.4f, 0 }, { 1.0f, 0.4f, 0 } };
                break;
            default:
                for (const auto& p : custom.points)
                    pts.push_back ({ juce::jlimit (0.0f, 1.0f, p.x), juce::jlimit (0.0f, 1.0f, p.y), p.curve * 4.0f });
                if (pts.size() < 2)
                    pts = { { 0.0f, 0.0f, 0 }, { 0.5f, 1.0f, 0 }, { 1.0f, 0.0f, 0 } };
                break;
        }

        json points = json::array(), powers = json::array();
        for (const auto& p : pts)
        {
            points.push_back (p[0]);
            points.push_back (1.0f - p[1]);
            powers.push_back (p[2]);
        }

        json data;
        data["num_points"] = (int) pts.size();
        data["points"] = points;
        data["powers"] = powers;
        data["name"] = lfoShapeNames()[juce::jlimit (0, lfoShapeNames().size() - 1, shape)].toStdString();
        data["smooth"] = smoothShape || smooth > 0.5f;
        return data;
    }
}

//==============================================================================
json VitalConvert::wavetableJson (const WavetableData& table, int maxKeyframes)
{
    const int frames = juce::jmax (1, table.getNumFrames());
    const int keys = juce::jlimit (1, frames, maxKeyframes);
    json keyframes = json::array();

    for (int k = 0; k < keys; ++k)
    {
        static_assert (WavetableData::frameSize == vitalFrameSize, "frame sizes must match");
        const int i = keys == 1 ? 0 : juce::roundToInt ((float) k * (float) (frames - 1) / (float) (keys - 1));
        const auto* frame = table.getFrame (i);
        const auto encoded = juce::Base64::toBase64 (frame, sizeof (float) * vitalFrameSize);

        json key;
        key["position"] = keys == 1 ? 0 : juce::roundToInt ((float) k * vitalLastFrame / (float) (keys - 1));
        key["wave_data"] = encoded.toStdString();
        keyframes.push_back (key);
    }

    json component;
    component["type"] = "Wave Source";
    component["interpolation_style"] = 1;   // linear between keyframes
    component["interpolation"] = 0;         // time domain
    component["keyframes"] = keyframes;

    json group;
    group["components"] = json::array ({ component });

    json data;
    data["groups"] = json::array ({ group });
    data["name"] = table.getName().toStdString();
    data["author"] = "";
    data["version"] = "1.5.5";
    data["remove_all_dc"] = true;
    data["full_normalize"] = true;
    return data;
}

//==============================================================================
json VitalConvert::fromPatch (const Patch& patch, juce::StringArray& log, int maxKeyframes)
{
    json s;   // engine settings (controls not set here keep their defaults)
    auto get = [&patch] (const juce::String& id) { return patch.get (id); };
    auto on  = [&get] (const juce::String& id) { return get (id) >= 0.5f; };
    auto idx = [&get] (const juce::String& id) { return juce::roundToInt (get (id)); };

    //---------------------------------------------------------------- oscillators
    for (int o = 0; o < numOscs; ++o)
    {
        const auto p = "osc_" + juce::String::charToString ((juce::juce_wchar) ('a' + o)) + "_";
        const auto v = ("osc_" + juce::String (o + 1) + "_").toStdString();

        s[v + "on"] = on (p + "on") ? 1.0f : 0.0f;
        s[v + "level"] = gainToQuadratic (get (p + "level"));
        s[v + "pan"] = get (p + "pan");
        s[v + "transpose"] = (float) (idx (p + "octave") * 12 + idx (p + "semi"));
        s[v + "tune"] = get (p + "fine") / 100.0f;
        s[v + "wave_frame"] = get (p + "wt_position") * vitalLastFrame;
        s[v + "phase"] = get (p + "phase");
        s[v + "random_phase"] = get (p + "random_phase");
        s[v + "unison_voices"] = (float) idx (p + "unison_voices");
        s[v + "unison_detune"] = std::sqrt (juce::jmax (0.0f, get (p + "unison_detune") / 2.0f));
        s[v + "unison_blend"] = get (p + "unison_blend");
        s[v + "stereo_spread"] = get (p + "unison_spread");
        s[v + "spectral_morph_type"] = (float) idx (p + "spectral_mode");
        s[v + "spectral_morph_amount"] = get (p + "spectral_amount");

        const int warp = idx (p + "warp_mode");
        static const int warpMap[] { 0, 1, 2, 3, 4, 5, 6, 0, 7, 10, 10 };   // Mirror has no equivalent
        s[v + "distortion_type"] = (float) warpMap[juce::jlimit (0, 10, warp)];
        s[v + "distortion_amount"] = get (p + "warp_amount");
        if (warp == 7)
            log.add ("OSC " + juce::String (o + 1) + ": Mirror warp has no engine equivalent");

        static const int destMap[] { 0, 1, 2, 3 };   // Filter A, Filter B, Both, Direct (-> effects)
        s[v + "destination"] = (float) destMap[juce::jlimit (0, 3, idx (p + "destination"))];
    }

    // Sub oscillator -> a free oscillator with a single-cycle shape
    int subOsc = -1;
    if (on ("sub_on"))
    {
        for (int o = numOscs - 1; o >= 0 && subOsc < 0; --o)
            if (! on ("osc_" + juce::String::charToString ((juce::juce_wchar) ('a' + o)) + "_on"))
                subOsc = o;

        if (subOsc < 0)
        {
            log.add ("Sub oscillator: all three oscillators are in use, sub left out");
        }
        else
        {
            const auto v = ("osc_" + juce::String (subOsc + 1) + "_").toStdString();
            s[v + "on"] = 1.0f;
            s[v + "level"] = gainToQuadratic (get ("sub_level"));
            s[v + "pan"] = get ("sub_pan");
            s[v + "transpose"] = (float) (idx ("sub_octave") * 12);
            s[v + "tune"] = 0.0f;
            s[v + "wave_frame"] = 0.0f;
            s[v + "unison_voices"] = 1.0f;
            s[v + "distortion_type"] = 0.0f;
            s[v + "spectral_morph_type"] = 0.0f;
            s[v + "destination"] = (float) juce::jlimit (0, 3, idx ("sub_destination"));
        }
    }

    //---------------------------------------------------------------- noise -> sample oscillator
    s["sample_on"] = on ("noise_on") ? 1.0f : 0.0f;
    s["sample_level"] = gainToQuadratic (get ("noise_level"));
    s["sample_pan"] = get ("noise_pan");
    s["sample_keytrack"] = on ("noise_keytrack") ? 1.0f : 0.0f;
    s["sample_loop"] = on ("noise_loop") ? 1.0f : 0.0f;
    s["sample_destination"] = (float) juce::jlimit (0, 3, idx ("noise_destination"));
    if (on ("noise_on") && idx ("noise_type") != 0)
        log.add ("Noise: only white noise is available, colour approximated");

    //---------------------------------------------------------------- filters
    for (int f = 0; f < numFilters; ++f)
    {
        const auto p = juce::String ("filter_") + (f == 0 ? "a_" : "b_");
        const auto v = ("filter_" + juce::String (f + 1) + "_").toStdString();
        const auto type = filterType (idx (p + "type"), get (p + "morph"), log, "Filter " + juce::String (f + 1));

        s[v + "on"] = on (p + "on") ? 1.0f : 0.0f;
        s[v + "model"] = (float) type.model;
        s[v + "style"] = (float) type.style;
        s[v + "blend"] = type.blend;
        s[v + "cutoff"] = hzToNote (get (p + "cutoff"));
        s[v + "resonance"] = get (p + "resonance");
        s[v + "drive"] = get (p + "drive") * 20.0f;
        s[v + "mix"] = get (p + "mix");
        s[v + "keytrack"] = get (p + "keytrack");
    }
    s["filter_2_filter_input"] = idx ("filter_routing") == 0 ? 1.0f : 0.0f;   // serial: filter 1 feeds filter 2

    //---------------------------------------------------------------- envelopes
    for (int e = 0; e < numEnvs; ++e)
    {
        const auto p = "env_" + juce::String (e + 1) + "_";
        const auto v = p.toStdString();
        s[v + "delay"] = secondsToQuartic (get (p + "delay"));
        s[v + "attack"] = secondsToQuartic (get (p + "attack"));
        s[v + "hold"] = secondsToQuartic (get (p + "hold"));
        s[v + "decay"] = secondsToQuartic (get (p + "decay"));
        s[v + "sustain"] = get (p + "sustain");
        s[v + "release"] = secondsToQuartic (get (p + "release"));
        s[v + "attack_power"] = -4.0f * get (p + "attack_curve");
        s[v + "decay_power"] = -4.0f * get (p + "decay_curve");
        s[v + "release_power"] = -4.0f * get (p + "release_curve");
    }

    //---------------------------------------------------------------- LFOs
    json lfos = json::array();
    for (int l = 0; l < 8; ++l)
    {
        if (l >= numLfos)
        {
            lfos.push_back (lfoShapeJson (1, {}, 0.0f));
            continue;
        }

        const auto p = "lfo_" + juce::String (l + 1) + "_";
        const auto v = p.toStdString();
        const int sync = idx (p + "sync");   // Free, Tempo, Dotted, Triplet

        s[v + "sync"] = (float) sync;
        s[v + "frequency"] = rateToLog2 (get (p + "rate"));
        s[v + "tempo"] = (float) divisionToTempo (idx (p + "division"));
        const int mode = idx (p + "mode");   // Retrigger, Free Run, Envelope
        s[v + "sync_type"] = mode == 0 ? 0.0f : (mode == 1 ? 1.0f : 2.0f);
        s[v + "phase"] = get (p + "phase");
        s[v + "fade_time"] = get (p + "fade");
        s[v + "delay_time"] = get (p + "delay");
        s[v + "stereo"] = get (p + "stereo");
        s[v + "smooth_mode"] = get (p + "smooth") > 0.0f ? 1.0f : 0.0f;
        s[v + "smooth_time"] = get (p + "smooth") > 0.0f ? std::log2 (juce::jmax (0.001f, get (p + "smooth") * 0.5f)) : -7.5f;

        lfos.push_back (lfoShapeJson (idx (p + "shape"), patch.lfoShapes[(size_t) l], get (p + "smooth")));
    }

    //---------------------------------------------------------------- random modulators
    for (int r = 0; r < numRandoms; ++r)
    {
        const auto p = "rnd_" + juce::String (r + 1) + "_";
        const auto v = ("random_" + juce::String (r + 1) + "_").toStdString();
        static const int styleMap[] { 0, 1, 2, 3 };   // Perlin, S&H, Smooth S&H -> sine interp., Drift -> Lorenz
        s[v + "style"] = (float) styleMap[juce::jlimit (0, 3, idx (p + "style"))];
        s[v + "sync"] = (float) idx (p + "sync");
        s[v + "frequency"] = rateToLog2 (get (p + "rate"));
        s[v + "tempo"] = (float) divisionToTempo (idx (p + "division"));
        s[v + "stereo"] = on (p + "stereo") ? 1.0f : 0.0f;
    }

    //---------------------------------------------------------------- macros, voicing, master
    for (int m = 0; m < numMacros; ++m)
        s["macro_control_" + std::to_string (m + 1)] = get ("macro_" + juce::String (m + 1));

    const int voiceMode = idx ("voice_mode");   // Poly, Mono, Legato
    s["polyphony"] = voiceMode == 0 ? (float) idx ("polyphony") : 1.0f;
    s["legato"] = voiceMode == 2 ? 1.0f : 0.0f;
    const float glide = get ("glide");
    s["portamento_time"] = glide > 0.0005f ? juce::jlimit (-10.0f, 4.0f, std::log2 (glide)) : -10.0f;
    s["portamento_force"] = idx ("glide_mode") == 0 ? 1.0f : 0.0f;
    s["pitch_bend_range"] = (float) idx ("pitch_bend_range");
    s["velocity_track"] = get ("velocity");
    const float tune = get ("tune");
    s["voice_transpose"] = std::trunc (tune);
    s["voice_tune"] = tune - std::trunc (tune);
    s["volume"] = std::pow (juce::jlimit (0.0f, 86.0f, get ("master_volume") + 80.0f), 2.0f);

    //---------------------------------------------------------------- effects
    s["eq_on"] = on ("fx_eq_on") ? 1.0f : 0.0f;
    s["eq_low_cutoff"] = hzToNote (get ("fx_eq_low_freq"));
    s["eq_low_gain"] = juce::jlimit (-15.0f, 15.0f, get ("fx_eq_low_gain"));
    s["eq_band_cutoff"] = hzToNote (get ("fx_eq_mid_freq"));
    s["eq_band_gain"] = juce::jlimit (-15.0f, 15.0f, get ("fx_eq_mid_gain"));
    s["eq_band_resonance"] = juce::jlimit (0.0f, 1.0f, get ("fx_eq_mid_q") / 10.0f);
    s["eq_high_cutoff"] = hzToNote (get ("fx_eq_high_freq"));
    s["eq_high_gain"] = juce::jlimit (-15.0f, 15.0f, get ("fx_eq_high_gain"));

    s["distortion_on"] = on ("fx_distortion_on") ? 1.0f : 0.0f;
    static const int distMap[] { 0, 1, 3, 4, 5, 0, 0 };   // Soft, Hard, Wavefold, Bitcrush, Downsample, Tube, Asym
    s["distortion_type"] = (float) distMap[juce::jlimit (0, 6, idx ("fx_distortion_type"))];
    s["distortion_drive"] = juce::jlimit (-30.0f, 30.0f, get ("fx_distortion_drive"));
    s["distortion_mix"] = get ("fx_distortion_mix");
    if (get ("fx_distortion_tone") < 19000.0f)
    {
        s["distortion_filter_order"] = 2.0f;   // post filter
        s["distortion_filter_cutoff"] = hzToNote (get ("fx_distortion_tone"));
        s["distortion_filter_blend"] = 0.0f;
    }

    s["chorus_on"] = on ("fx_chorus_on") ? 1.0f : 0.0f;
    s["chorus_frequency"] = rateToLog2 (get ("fx_chorus_rate"));
    s["chorus_mod_depth"] = get ("fx_chorus_depth");
    s["chorus_feedback"] = get ("fx_chorus_feedback");
    s["chorus_voices"] = (float) juce::jlimit (1, 4, idx ("fx_chorus_voices"));
    s["chorus_dry_wet"] = get ("fx_chorus_mix");
    s["chorus_delay_1"] = juce::jlimit (-10.0f, -5.64386f, std::log2 (get ("fx_chorus_delay") / 1000.0f));

    s["phaser_on"] = on ("fx_phaser_on") ? 1.0f : 0.0f;
    s["phaser_frequency"] = rateToLog2 (get ("fx_phaser_rate"));
    s["phaser_mod_depth"] = get ("fx_phaser_depth") * 48.0f;
    s["phaser_center"] = hzToNote (get ("fx_phaser_centre"));
    s["phaser_feedback"] = std::abs (get ("fx_phaser_feedback"));
    s["phaser_dry_wet"] = get ("fx_phaser_mix");

    s["flanger_on"] = on ("fx_flanger_on") ? 1.0f : 0.0f;
    s["flanger_frequency"] = rateToLog2 (get ("fx_flanger_rate"));
    s["flanger_mod_depth"] = get ("fx_flanger_depth");
    s["flanger_feedback"] = get ("fx_flanger_feedback");
    s["flanger_dry_wet"] = get ("fx_flanger_mix");

    s["delay_on"] = on ("fx_delay_on") ? 1.0f : 0.0f;
    if (on ("fx_delay_sync"))
    {
        const auto [tempo, style] = delayDivision (idx ("fx_delay_division"));
        s["delay_sync"] = (float) style;
        s["delay_tempo"] = (float) juce::jlimit (4, 12, tempo);
    }
    else
    {
        s["delay_sync"] = 0.0f;
        s["delay_frequency"] = juce::jlimit (-2.0f, 9.0f, std::log2 (1000.0f / juce::jmax (1.0f, get ("fx_delay_time"))));
    }
    static const int delayStyle[] { 1, 2, 0 };   // Stereo, Ping-Pong, Mono
    s["delay_style"] = (float) delayStyle[juce::jlimit (0, 2, idx ("fx_delay_mode"))];
    s["delay_feedback"] = get ("fx_delay_feedback");
    s["delay_filter_cutoff"] = hzToNote (get ("fx_delay_tone") * 0.5f);
    s["delay_dry_wet"] = get ("fx_delay_mix");

    s["reverb_on"] = on ("fx_reverb_on") ? 1.0f : 0.0f;
    s["reverb_size"] = get ("fx_reverb_size");
    s["reverb_decay_time"] = juce::jlimit (-6.0f, 6.0f, std::log2 (get ("fx_reverb_decay")));
    s["reverb_high_shelf_gain"] = -12.0f * get ("fx_reverb_damping");
    s["reverb_delay"] = juce::jlimit (0.0f, 0.3f, get ("fx_reverb_predelay") / 1000.0f);
    s["reverb_dry_wet"] = get ("fx_reverb_mix");

    s["filter_fx_on"] = on ("fx_filter_on") ? 1.0f : 0.0f;
    {
        static const FilterSetting fxFilters[] { { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 2 }, { 0, 1, 2 }, { 0, 0, 1 }, { 0, 2, 1 } };
        const auto t = fxFilters[juce::jlimit (0, 5, idx ("fx_filter_type"))];
        s["filter_fx_model"] = (float) t.model;
        s["filter_fx_style"] = (float) t.style;
        s["filter_fx_blend"] = t.blend;
        s["filter_fx_cutoff"] = hzToNote (get ("fx_filter_cutoff"));
        s["filter_fx_resonance"] = get ("fx_filter_resonance");
        s["filter_fx_mix"] = get ("fx_filter_mix");
    }

    if (on ("fx_compressor_on"))
        log.add ("Compressor: the engine's compressor is multiband, left off");
    s["compressor_on"] = 0.0f;

    //---------------------------------------------------------------- modulations
    json modulations = json::array();
    int slot = 0;
    const auto& R = Registry::get();
    for (const auto& m : patch.mods)
    {
        if (m.target < 0 || m.target >= R.size() || slot >= 64)
            continue;

        const auto source = engineSource (m.source);
        const auto dest = engineTarget (R.defs()[(size_t) m.target].id);
        if (source.isEmpty() || dest.isEmpty())
        {
            log.add ("Modulation to " + R.defs()[(size_t) m.target].name + " not mapped");
            continue;
        }

        json entry;
        entry["source"] = source.toStdString();
        entry["destination"] = dest.toStdString();
        modulations.push_back (entry);

        const auto prefix = "modulation_" + std::to_string (slot + 1) + "_";
        // Amounts are fractions of the target range; master tune spans 48 st in Flux 1, 96 st here
        const float scale = dest == "voice_transpose" ? 0.5f : 1.0f;
        s[prefix + "amount"] = juce::jlimit (-1.0f, 1.0f, m.amount * scale);
        s[prefix + "bipolar"] = m.bipolar ? 1.0f : 0.0f;
        ++slot;
    }
    while (modulations.size() < 64)
        modulations.push_back ({ { "source", "" }, { "destination", "" } });
    s["modulations"] = modulations;

    //---------------------------------------------------------------- wavetables
    json wavetables = json::array();
    for (int o = 0; o < numOscs; ++o)
    {
        if (o == subOsc)
        {
            std::vector<float> wave ((size_t) vitalFrameSize);
            const int shape = idx ("sub_shape");   // Sine, Triangle, Square, Saw
            for (int i = 0; i < vitalFrameSize; ++i)
            {
                const float ph = (float) i / (float) vitalFrameSize;
                wave[(size_t) i] = shape == 0 ? std::sin (juce::MathConstants<float>::twoPi * ph)
                                 : shape == 1 ? 1.0f - 4.0f * std::abs (ph - 0.5f)
                                 : shape == 2 ? (ph < 0.5f ? 1.0f : -1.0f)
                                              : 1.0f - 2.0f * ph;
            }
            static const char* names[] { "Sub Sine", "Sub Triangle", "Sub Square", "Sub Saw" };
            wavetables.push_back (wavetableJson (*WavetableData::fromFrames (names[juce::jlimit (0, 3, shape)], wave.data(), 1), maxKeyframes));
            continue;
        }

        const bool used = patch.get ("osc_" + juce::String::charToString ((juce::juce_wchar) ('a' + o)) + "_on") >= 0.5f;
        if (const auto& table = patch.tables[(size_t) o]; used && table != nullptr && table->getNumFrames() > 0)
            wavetables.push_back (wavetableJson (*table, maxKeyframes));
        else
            wavetables.push_back (nullptr);
    }
    // Missing tables: let the engine keep its default (basic shapes)
    bool allPresent = true;
    for (const auto& w : wavetables)
        allPresent = allPresent && ! w.is_null();
    if (allPresent)
        s["wavetables"] = wavetables;
    else
    {
        json filled = json::array();
        for (int o = 0; o < numOscs; ++o)
        {
            if (! wavetables[(size_t) o].is_null())
                filled.push_back (wavetables[(size_t) o]);
            else
            {
                std::vector<float> saw ((size_t) vitalFrameSize);
                for (int i = 0; i < vitalFrameSize; ++i)
                    saw[(size_t) i] = 1.0f - 2.0f * (float) i / (float) vitalFrameSize;
                filled.push_back (wavetableJson (*WavetableData::fromFrames ("Saw", saw.data(), 1)));
            }
        }
        s["wavetables"] = filled;
    }

    s["lfos"] = lfos;

    //---------------------------------------------------------------- top level
    json data;
    data["synth_version"] = "1.5.5";
    data["preset_name"] = patch.name.toStdString();
    data["author"] = patch.author.toStdString();
    data["comments"] = patch.description.toStdString();
    data["preset_style"] = patch.category.toStdString();
    for (int m = 0; m < numMacros; ++m)
        data["macro" + std::to_string (m + 1)] = patch.macroNames[(size_t) m].toStdString();
    data["settings"] = s;
    return data;
}
}
