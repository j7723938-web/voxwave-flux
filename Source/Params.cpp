#include "Params.h"

namespace flux
{
//==============================================================================
const juce::StringArray& spectralModeNames()
{
    static const juce::StringArray s { "Off", "Vocode", "Formant Scale", "Harmonic Stretch", "Inharmonic Stretch",
                                       "Smear", "Random Amplitudes", "Lowpass", "Highpass", "Phase Disperse",
                                       "Shepard Tone", "Spectral Time Skew" };
    return s;
}

const juce::StringArray& warpModeNames()
{
    static const juce::StringArray s { "Off", "Sync", "Formant", "Quantize", "Bend", "Squeeze", "Pulse Width",
                                       "Mirror", "FM", "AM", "RM" };
    return s;
}

// Order must match flux::FilterType in DSP/FilterEngine.h
const juce::StringArray& filterTypeNames()
{
    static const juce::StringArray s {
        "Lowpass 12", "Lowpass 24", "Highpass 12", "Highpass 24", "Bandpass 12", "Bandpass 24", "Notch 12",
        "Notch 24", "Peak", "All Pass", "SVF Morph",
        "Ladder LP 24", "Ladder LP 12", "Ladder HP 24", "Ladder BP", "Diode LP",
        "Dirty LP", "Dirty HP", "Scream",
        "Comb +", "Comb -", "Comb Damped", "Flange +", "Flange -", "Phaser 4", "Phaser 8",
        "Vowel", "Formant Shift", "Ring Mod",
        "Dual LP", "Dual HP", "Dual BP", "Dual Notch", "LP + HP",
        "Low Shelf", "High Shelf", "Downsample", "Wavefold LP" };
    return s;
}

const juce::StringArray& noiseTypeNames()
{
    static const juce::StringArray s { "White", "Pink", "Brown", "Blue", "Violet", "Crackle", "Static", "Digital", "Sample" };
    return s;
}

const juce::StringArray& lfoShapeNames()
{
    static const juce::StringArray s { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Random", "Custom" };
    return s;
}

const juce::StringArray& divisionNames()
{
    static const juce::StringArray s { "8/1", "4/1", "2/1", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };
    return s;
}

const juce::StringArray& delayDivisionNames()
{
    static const juce::StringArray s { "1/1", "1/2", "1/2 D", "1/2 T", "1/4", "1/4 D", "1/4 T", "1/8", "1/8 D",
                                       "1/8 T", "1/16", "1/16 D", "1/16 T", "1/32" };
    return s;
}

const juce::StringArray& fxTypeNames()
{
    static const juce::StringArray s { "EQ", "Distortion", "Chorus", "Phaser", "Flanger", "Delay", "Reverb",
                                       "Compressor", "Filter", "Limiter" };
    return s;
}

const juce::StringArray& fxTypeKeys()
{
    static const juce::StringArray s { "eq", "distortion", "chorus", "phaser", "flanger", "delay", "reverb",
                                       "compressor", "filter", "limiter" };
    return s;
}

double divisionBeats (int division, int syncStyle)
{
    static const double beats[] { 32.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 0.0625 };
    const double b = beats[juce::jlimit (0, 9, division)];
    return syncStyle == 2 ? b * 1.5 : (syncStyle == 3 ? b * 2.0 / 3.0 : b);
}

double delayDivisionBeats (int division)
{
    static const double beats[] { 4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0, 0.5, 0.75, 1.0 / 3.0, 0.25, 0.375,
                                  1.0 / 6.0, 0.125 };
    return beats[juce::jlimit (0, 13, division)];
}

juce::String toKey (const juce::String& displayName)
{
    // Must match to_key() in tools/make_factory_presets.py
    const auto s = displayName.toLowerCase();
    juce::String out;
    for (int i = 0; i < s.length(); ++i)
    {
        const auto c = s[i];
        if (juce::CharacterFunctions::isLetterOrDigit (c))
            out << juce::String::charToString (c);
        else if (c == '+')
            out << "_plus_";
        else if (c == '-' && (i == s.length() - 1 || (i > 0 && s[i - 1] == ' ')))
            out << "_minus_";
        else if (c == '&')
            out << "_and_";
        else
            out << "_";
    }
    while (out.contains ("__"))
        out = out.replace ("__", "_");
    return out.trimCharactersAtStart ("_").trimCharactersAtEnd ("_");
}

//==============================================================================
juce::String ParamDef::format (float v) const
{
    auto num = [] (float x, int decimals) { return juce::String (x, decimals); };

    switch (unit)
    {
        case Unit::Percent:        return num (v * 100.0f, 0) + " %";
        case Unit::BipolarPercent: return (v > 0.0005f ? "+" : "") + num (v * 100.0f, 0) + " %";
        case Unit::Hz:             return std::abs (v) >= 1000.0f ? num (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz"
                                                                  : num (v, v < 10.0f ? 2 : (v < 100.0f ? 1 : 0)) + " Hz";
        case Unit::Seconds:        return v < 1.0f ? num (v * 1000.0f, v < 0.1f ? 1 : 0) + " ms" : num (v, 2) + " s";
        case Unit::Milliseconds:   return num (v, v < 10.0f ? 2 : 1) + " ms";
        case Unit::Decibels:       return v <= -59.9f ? juce::String ("-inf dB") : (v > 0.05f ? "+" : "") + num (v, 1) + " dB";
        case Unit::Semitones:      return (v > 0.0f ? "+" : "") + num (v, step >= 1.0f ? 0 : 2) + " st";
        case Unit::Cents:          return (v > 0.0f ? "+" : "") + num (v, 0) + " ct";
        case Unit::Pan:            return std::abs (v) < 0.005f ? juce::String ("C")
                                                                : num (std::abs (v) * 100.0f, 0) + (v < 0 ? " L" : " R");
        case Unit::Ratio:          return num (v, 1) + ":1";
        case Unit::Count:          return juce::String (juce::roundToInt (v));
        case Unit::Choice:         return choices[juce::jlimit (0, choices.size() - 1, juce::roundToInt (v))];
        case Unit::Toggle:         return v >= 0.5f ? "On" : "Off";
        case Unit::None:
        default:                   return num (v, 2);
    }
}

//==============================================================================
namespace
{
    struct Builder
    {
        ParamDef d;

        Builder (juce::String id, juce::String name) { d.id = std::move (id); d.name = std::move (name); d.shortName = d.name; }

        Builder& flt (float mn, float mx, float df, Unit u, float centre = 0.0f, bool mod = true)
        { d.kind = Kind::Float; d.min = mn; d.max = mx; d.def = df; d.unit = u; d.centre = centre; d.modulatable = mod; return *this; }
        Builder& integer (int mn, int mx, int df, Unit u = Unit::Count)
        { d.kind = Kind::Int; d.min = (float) mn; d.max = (float) mx; d.def = (float) df; d.unit = u; d.step = 1.0f; return *this; }
        Builder& choice (const juce::StringArray& c, int df)
        { d.kind = Kind::Choice; d.choices = c; d.min = 0; d.max = (float) (c.size() - 1); d.def = (float) df; d.unit = Unit::Choice; d.step = 1.0f; return *this; }
        Builder& toggle (bool df)
        { d.kind = Kind::Bool; d.min = 0; d.max = 1; d.def = df ? 1.0f : 0.0f; d.unit = Unit::Toggle; d.step = 1.0f; return *this; }
        Builder& stepped (float s) { d.step = s; return *this; }
        Builder& json (juce::String group, juce::String key, int index = -1) { d.group = std::move (group); d.key = std::move (key); d.groupIndex = index; return *this; }
        Builder& fx (FxType t, juce::String key) { d.fxType = fxTypeKeys()[t]; d.group = "effects"; d.key = std::move (key); return *this; }
        Builder& shortName (juce::String s) { d.shortName = std::move (s); return *this; }
        operator ParamDef() const { return d; }
    };
}

int Registry::add (ParamDef d)
{
    d.range = juce::NormalisableRange<float> (d.min, d.max);
    if (d.step > 0.0f)
        d.range.interval = d.step;
    if (d.centre > d.min && d.centre < d.max)
        d.range.setSkewForCentre (d.centre);

    jassert (byId.find (d.id) == byId.end());
    byId[d.id] = (int) params.size();
    params.push_back (std::move (d));
    return (int) params.size() - 1;
}

int Registry::indexOf (const juce::String& id) const
{
    const auto it = byId.find (id);
    return it != byId.end() ? it->second : -1;
}

const Registry& Registry::get()
{
    static const Registry r;
    return r;
}

Registry::Registry()
{
    params.reserve (300);
    const juce::StringArray dests { "Filter A", "Filter B", "Filter A+B", "Direct" };
    const juce::StringArray syncModes { "Free", "Tempo", "Dotted", "Triplet" };

    //------------------------------------------------------------------ oscillators
    for (int o = 0; o < numOscs; ++o)
    {
        const juce::String letter = juce::String::charToString ((juce::juce_wchar) ('A' + o));
        const juce::String p = "osc_" + letter.toLowerCase() + "_", g = "osc_" + letter.toLowerCase(), n = "OSC " + letter + " ";
        const juce::StringArray warpSources { "OSC A", "OSC B", "OSC C", "Sub", "Noise" };

        oscBase[o] = add (Builder (p + "on", n + "On").toggle (o == 0).json (g, "on"));
        add (Builder (p + "wt_position", n + "WT Position").flt (0, 1, 0, Unit::Percent).json (g, "wt_position").shortName ("WT POS"));
        add (Builder (p + "level", n + "Level").flt (0, 1, 0.7f, Unit::Percent).json (g, "level").shortName ("LEVEL"));
        add (Builder (p + "pan", n + "Pan").flt (-1, 1, 0, Unit::Pan).json (g, "pan").shortName ("PAN"));
        add (Builder (p + "octave", n + "Octave").integer (-4, 4, 0).json (g, "octave").shortName ("OCT"));
        add (Builder (p + "semi", n + "Semi").flt (-24, 24, 0, Unit::Semitones).stepped (1.0f).json (g, "semi").shortName ("SEMI"));
        add (Builder (p + "fine", n + "Fine").flt (-100, 100, 0, Unit::Cents).json (g, "fine").shortName ("FINE"));
        add (Builder (p + "phase", n + "Phase").flt (0, 1, 0, Unit::Percent).json (g, "phase").shortName ("PHASE"));
        add (Builder (p + "random_phase", n + "Random Phase").flt (0, 1, 1, Unit::Percent).json (g, "random_phase").shortName ("RAND"));
        add (Builder (p + "unison_voices", n + "Unison").integer (1, 16, 1).json (g, "unison_voices").shortName ("UNISON"));
        add (Builder (p + "unison_detune", n + "Detune").flt (0, 100, 20, Unit::Cents, 25).json (g, "unison_detune").shortName ("DETUNE"));
        add (Builder (p + "unison_blend", n + "Blend").flt (0, 1, 0.75f, Unit::Percent).json (g, "unison_blend").shortName ("BLEND"));
        add (Builder (p + "unison_spread", n + "Stereo Spread").flt (0, 1, 0.8f, Unit::Percent).json (g, "unison_spread").shortName ("SPREAD"));
        add (Builder (p + "spectral_mode", n + "Spectral Warp").choice (spectralModeNames(), 0).json (g, "spectral_mode"));
        add (Builder (p + "spectral_amount", n + "Spectral Amount").flt (0, 1, 0.5f, Unit::Percent).json (g, "spectral_amount").shortName ("SPEC"));
        add (Builder (p + "warp_mode", n + "Warp").choice (warpModeNames(), 0).json (g, "warp_mode"));
        add (Builder (p + "warp_amount", n + "Warp Amount").flt (0, 1, 0.5f, Unit::Percent).json (g, "warp_amount").shortName ("WARP"));
        add (Builder (p + "warp_source", n + "Warp Source").choice (warpSources, o == 0 ? 1 : 0).json (g, "warp_source"));
        add (Builder (p + "destination", n + "Destination").choice (dests, destFilterA).json (g, "destination"));
    }

    //------------------------------------------------------------------ sub
    subBase = add (Builder ("sub_on", "Sub On").toggle (false).json ("sub", "on"));
    add (Builder ("sub_shape", "Sub Shape").choice ({ "Sine", "Triangle", "Square", "Saw" }, 0).json ("sub", "shape"));
    add (Builder ("sub_octave", "Sub Octave").integer (-2, 2, -1).json ("sub", "octave").shortName ("OCT"));
    add (Builder ("sub_level", "Sub Level").flt (0, 1, 0.6f, Unit::Percent).json ("sub", "level").shortName ("LEVEL"));
    add (Builder ("sub_pan", "Sub Pan").flt (-1, 1, 0, Unit::Pan).json ("sub", "pan").shortName ("PAN"));
    add (Builder ("sub_destination", "Sub Destination").choice (dests, destFilterA).json ("sub", "destination"));

    //------------------------------------------------------------------ noise
    noiseBase = add (Builder ("noise_on", "Noise On").toggle (false).json ("noise", "on"));
    add (Builder ("noise_type", "Noise Type").choice (noiseTypeNames(), noiseWhite).json ("noise", "type"));
    add (Builder ("noise_level", "Noise Level").flt (0, 1, 0.3f, Unit::Percent).json ("noise", "level").shortName ("LEVEL"));
    add (Builder ("noise_pan", "Noise Pan").flt (-1, 1, 0, Unit::Pan).json ("noise", "pan").shortName ("PAN"));
    add (Builder ("noise_width", "Noise Width").flt (0, 1, 1, Unit::Percent).json ("noise", "width").shortName ("WIDTH"));
    add (Builder ("noise_color", "Noise Color").flt (0, 1, 0.5f, Unit::Percent).json ("noise", "color").shortName ("COLOR"));
    add (Builder ("noise_pitch", "Noise Pitch").flt (-48, 48, 0, Unit::Semitones).json ("noise", "pitch").shortName ("PITCH"));
    add (Builder ("noise_keytrack", "Noise Keytrack").toggle (false).json ("noise", "keytrack"));
    add (Builder ("noise_loop", "Noise Loop").toggle (true).json ("noise", "loop"));
    add (Builder ("noise_lowpass", "Noise Lowpass").flt (20, 20000, 20000, Unit::Hz, 1000).json ("noise", "lowpass").shortName ("LP"));
    add (Builder ("noise_highpass", "Noise Highpass").flt (20, 20000, 20, Unit::Hz, 1000).json ("noise", "highpass").shortName ("HP"));
    add (Builder ("noise_destination", "Noise Destination").choice (dests, destFilterA).json ("noise", "destination"));

    //------------------------------------------------------------------ filters
    for (int f = 0; f < numFilters; ++f)
    {
        const juce::String letter = f == 0 ? "a" : "b", p = "filter_" + letter + "_", g = "filter_" + letter,
                           n = "Filter " + letter.toUpperCase() + " ";
        filterBase[f] = add (Builder (p + "on", n + "On").toggle (f == 0).json (g, "on"));
        add (Builder (p + "type", n + "Type").choice (filterTypeNames(), f == 0 ? 1 : 2).json (g, "type"));
        add (Builder (p + "cutoff", n + "Cutoff").flt (20, 20000, f == 0 ? 8000.0f : 80.0f, Unit::Hz, 1000).json (g, "cutoff").shortName ("CUTOFF"));
        add (Builder (p + "resonance", n + "Resonance").flt (0, 1, 0.15f, Unit::Percent).json (g, "resonance").shortName ("RES"));
        add (Builder (p + "drive", n + "Drive").flt (0, 1, 0, Unit::Percent).json (g, "drive").shortName ("DRIVE"));
        add (Builder (p + "morph", n + "Morph").flt (0, 1, 0, Unit::Percent).json (g, "morph").shortName ("MORPH"));
        add (Builder (p + "mix", n + "Mix").flt (0, 1, 1, Unit::Percent).json (g, "mix").shortName ("MIX"));
        add (Builder (p + "keytrack", n + "Keytrack").flt (-1, 1, 0, Unit::BipolarPercent).json (g, "keytrack").shortName ("KEY"));
    }
    routingIndex = add (Builder ("filter_routing", "Filter Routing").choice ({ "Serial", "Parallel", "Split" }, routeSerial).json ("", "filter_routing"));

    //------------------------------------------------------------------ envelopes
    for (int e = 0; e < numEnvs; ++e)
    {
        const juce::String p = "env_" + juce::String (e + 1) + "_", n = "Env " + juce::String (e + 1) + " ";
        envBase[e] = add (Builder (p + "delay", n + "Delay").flt (0, 8, 0, Unit::Seconds, 0.5f).json ("envelopes", "delay", e).shortName ("DLY"));
        add (Builder (p + "attack", n + "Attack").flt (0, 16, 0.002f, Unit::Seconds, 0.5f).json ("envelopes", "attack", e).shortName ("ATK"));
        add (Builder (p + "hold", n + "Hold").flt (0, 8, 0, Unit::Seconds, 0.5f).json ("envelopes", "hold", e).shortName ("HOLD"));
        add (Builder (p + "decay", n + "Decay").flt (0.001f, 30, 0.6f, Unit::Seconds, 1.0f).json ("envelopes", "decay", e).shortName ("DEC"));
        add (Builder (p + "sustain", n + "Sustain").flt (0, 1, e == 0 ? 0.8f : 0.0f, Unit::Percent).json ("envelopes", "sustain", e).shortName ("SUS"));
        add (Builder (p + "release", n + "Release").flt (0.001f, 30, e == 0 ? 0.25f : 0.5f, Unit::Seconds, 1.0f).json ("envelopes", "release", e).shortName ("REL"));
        add (Builder (p + "attack_curve", n + "Attack Curve").flt (-1, 1, 0, Unit::BipolarPercent).json ("envelopes", "attack_curve", e).shortName ("A CRV"));
        add (Builder (p + "decay_curve", n + "Decay Curve").flt (-1, 1, 0.5f, Unit::BipolarPercent).json ("envelopes", "decay_curve", e).shortName ("D CRV"));
        add (Builder (p + "release_curve", n + "Release Curve").flt (-1, 1, 0.5f, Unit::BipolarPercent).json ("envelopes", "release_curve", e).shortName ("R CRV"));
    }

    //------------------------------------------------------------------ LFOs
    for (int l = 0; l < numLfos; ++l)
    {
        const juce::String p = "lfo_" + juce::String (l + 1) + "_", n = "LFO " + juce::String (l + 1) + " ";
        lfoBase[l] = add (Builder (p + "shape", n + "Shape").choice (lfoShapeNames(), shapeSine).json ("lfos", "shape", l));
        add (Builder (p + "rate", n + "Rate").flt (0.01f, 40, 2, Unit::Hz, 2).json ("lfos", "rate", l).shortName ("RATE"));
        add (Builder (p + "sync", n + "Sync").choice (syncModes, 1).json ("lfos", "sync", l));
        add (Builder (p + "division", n + "Division").choice (divisionNames(), 5).json ("lfos", "division", l));
        add (Builder (p + "mode", n + "Mode").choice ({ "Retrigger", "Free Run", "Envelope" }, 0).json ("lfos", "mode", l));
        add (Builder (p + "phase", n + "Phase").flt (0, 1, 0, Unit::Percent).json ("lfos", "phase", l).shortName ("PHASE"));
        add (Builder (p + "fade", n + "Fade In").flt (0, 10, 0, Unit::Seconds, 1).json ("lfos", "fade", l).shortName ("FADE"));
        add (Builder (p + "delay", n + "Delay").flt (0, 10, 0, Unit::Seconds, 1).json ("lfos", "delay", l).shortName ("DELAY"));
        add (Builder (p + "stereo", n + "Stereo Offset").flt (-0.5f, 0.5f, 0, Unit::BipolarPercent).json ("lfos", "stereo", l).shortName ("STEREO"));
        add (Builder (p + "smooth", n + "Smooth").flt (0, 1, 0, Unit::Percent).json ("lfos", "smooth", l).shortName ("SMOOTH"));
    }

    //------------------------------------------------------------------ random modulators
    for (int r = 0; r < numRandoms; ++r)
    {
        const juce::String p = "rnd_" + juce::String (r + 1) + "_", n = "Random " + juce::String (r + 1) + " ";
        rndBase[r] = add (Builder (p + "style", n + "Style").choice ({ "Perlin", "Sample & Hold", "Smooth S&H", "Drift" }, r == 0 ? 0 : 1).json ("randoms", "style", r));
        add (Builder (p + "rate", n + "Rate").flt (0.01f, 40, 2, Unit::Hz, 2).json ("randoms", "rate", r).shortName ("RATE"));
        add (Builder (p + "sync", n + "Sync").choice (syncModes, 0).json ("randoms", "sync", r));
        add (Builder (p + "division", n + "Division").choice (divisionNames(), 6).json ("randoms", "division", r));
        add (Builder (p + "stereo", n + "Stereo").toggle (false).json ("randoms", "stereo", r));
    }

    //------------------------------------------------------------------ macros
    for (int m = 0; m < numMacros; ++m)
    {
        const auto i = add (Builder ("macro_" + juce::String (m + 1), "Macro " + juce::String (m + 1))
                                .flt (0, 1, 0, Unit::Percent, 0, false).json ("macros", "value", m).shortName ("M" + juce::String (m + 1)));
        if (m == 0) macroBase = i;
    }

    //------------------------------------------------------------------ voicing / master
    voiceBase = add (Builder ("polyphony", "Polyphony").integer (1, 32, 8).json ("voicing", "polyphony").shortName ("VOICES"));
    add (Builder ("voice_mode", "Voice Mode").choice ({ "Poly", "Mono", "Legato" }, 0).json ("voicing", "voice_mode"));
    add (Builder ("glide", "Glide").flt (0, 4, 0, Unit::Seconds, 0.3f).json ("voicing", "glide").shortName ("GLIDE"));
    add (Builder ("glide_mode", "Glide Mode").choice ({ "Always", "Legato Only" }, 0).json ("voicing", "glide_mode"));
    add (Builder ("pitch_bend_range", "Pitch Bend Range").integer (0, 24, 2, Unit::Semitones).json ("voicing", "pitch_bend_range").shortName ("BEND"));
    add (Builder ("velocity", "Velocity Sensitivity").flt (0, 1, 0.6f, Unit::Percent).json ("voicing", "velocity_sensitivity").shortName ("VELO"));
    add (Builder ("tune", "Master Tune").flt (-24, 24, 0, Unit::Semitones).json ("voicing", "tune").shortName ("TUNE"));
    add (Builder ("master_volume", "Master Volume").flt (-60, 6, -6, Unit::Decibels, -12).json ("master", "volume").shortName ("VOLUME"));

    //------------------------------------------------------------------ effects
    auto fxOn = [&] (FxType t, bool def)
    {
        const auto key = fxTypeKeys()[t];
        fxBase[t] = add (Builder ("fx_" + key + "_on", fxTypeNames()[t] + " On").toggle (def).fx (t, "enabled"));
    };
    auto fp = [&] (FxType t, const juce::String& key, const juce::String& name) -> Builder
    {
        return std::move (Builder ("fx_" + fxTypeKeys()[t] + "_" + key, fxTypeNames()[t] + " " + name).fx (t, key));
    };

    fxOn (fxEQ, false);
    add (fp (fxEQ, "low_freq", "Low Freq").flt (20, 1000, 120, Unit::Hz, 150).shortName ("LOW F"));
    add (fp (fxEQ, "low_gain", "Low Gain").flt (-18, 18, 0, Unit::Decibels).shortName ("LOW"));
    add (fp (fxEQ, "mid_freq", "Mid Freq").flt (100, 10000, 1000, Unit::Hz, 1000).shortName ("MID F"));
    add (fp (fxEQ, "mid_gain", "Mid Gain").flt (-18, 18, 0, Unit::Decibels).shortName ("MID"));
    add (fp (fxEQ, "mid_q", "Mid Q").flt (0.2f, 10, 0.8f, Unit::None, 1.5f).shortName ("Q"));
    add (fp (fxEQ, "high_freq", "High Freq").flt (1000, 20000, 6000, Unit::Hz, 5000).shortName ("HIGH F"));
    add (fp (fxEQ, "high_gain", "High Gain").flt (-18, 18, 0, Unit::Decibels).shortName ("HIGH"));

    fxOn (fxDistortion, false);
    add (fp (fxDistortion, "type", "Type").choice ({ "Soft Clip", "Hard Clip", "Wavefold", "Bitcrush", "Downsample", "Tube", "Asymmetric" }, 0));
    add (fp (fxDistortion, "drive", "Drive").flt (0, 48, 12, Unit::Decibels).shortName ("DRIVE"));
    add (fp (fxDistortion, "tone", "Tone").flt (200, 20000, 20000, Unit::Hz, 3000).shortName ("TONE"));
    add (fp (fxDistortion, "mix", "Mix").flt (0, 1, 1, Unit::Percent).shortName ("MIX"));

    fxOn (fxChorus, false);
    add (fp (fxChorus, "rate", "Rate").flt (0.02f, 10, 0.8f, Unit::Hz, 1).shortName ("RATE"));
    add (fp (fxChorus, "depth", "Depth").flt (0, 1, 0.5f, Unit::Percent).shortName ("DEPTH"));
    add (fp (fxChorus, "delay", "Delay").flt (1, 40, 12, Unit::Milliseconds, 10).shortName ("DELAY"));
    add (fp (fxChorus, "feedback", "Feedback").flt (0, 0.95f, 0.2f, Unit::Percent).shortName ("FDBK"));
    add (fp (fxChorus, "voices", "Voices").integer (1, 4, 2).shortName ("VOICES"));
    add (fp (fxChorus, "mix", "Mix").flt (0, 1, 0.5f, Unit::Percent).shortName ("MIX"));

    fxOn (fxPhaser, false);
    add (fp (fxPhaser, "rate", "Rate").flt (0.02f, 10, 0.4f, Unit::Hz, 1).shortName ("RATE"));
    add (fp (fxPhaser, "depth", "Depth").flt (0, 1, 0.6f, Unit::Percent).shortName ("DEPTH"));
    add (fp (fxPhaser, "centre", "Center").flt (100, 8000, 800, Unit::Hz, 800).shortName ("CENTER"));
    add (fp (fxPhaser, "feedback", "Feedback").flt (-0.95f, 0.95f, 0.5f, Unit::BipolarPercent).shortName ("FDBK"));
    add (fp (fxPhaser, "mix", "Mix").flt (0, 1, 0.5f, Unit::Percent).shortName ("MIX"));

    fxOn (fxFlanger, false);
    add (fp (fxFlanger, "rate", "Rate").flt (0.02f, 10, 0.25f, Unit::Hz, 1).shortName ("RATE"));
    add (fp (fxFlanger, "depth", "Depth").flt (0, 1, 0.7f, Unit::Percent).shortName ("DEPTH"));
    add (fp (fxFlanger, "delay", "Delay").flt (0.3f, 12, 2.5f, Unit::Milliseconds, 3).shortName ("DELAY"));
    add (fp (fxFlanger, "feedback", "Feedback").flt (-0.95f, 0.95f, 0.6f, Unit::BipolarPercent).shortName ("FDBK"));
    add (fp (fxFlanger, "mix", "Mix").flt (0, 1, 0.5f, Unit::Percent).shortName ("MIX"));

    fxOn (fxDelay, false);
    add (fp (fxDelay, "sync", "Sync").toggle (true));
    add (fp (fxDelay, "division", "Division").choice (delayDivisionNames(), 8));
    add (fp (fxDelay, "time", "Time").flt (1, 2000, 375, Unit::Milliseconds, 300).shortName ("TIME"));
    add (fp (fxDelay, "mode", "Mode").choice ({ "Stereo", "Ping-Pong", "Mono" }, 1));
    add (fp (fxDelay, "feedback", "Feedback").flt (0, 0.98f, 0.4f, Unit::Percent).shortName ("FDBK"));
    add (fp (fxDelay, "tone", "Tone").flt (500, 20000, 6000, Unit::Hz, 4000).shortName ("TONE"));
    add (fp (fxDelay, "mix", "Mix").flt (0, 1, 0.3f, Unit::Percent).shortName ("MIX"));

    fxOn (fxReverb, false);
    add (fp (fxReverb, "size", "Size").flt (0, 1, 0.6f, Unit::Percent).shortName ("SIZE"));
    add (fp (fxReverb, "decay", "Decay").flt (0.2f, 20, 2.5f, Unit::Seconds, 2.5f).shortName ("DECAY"));
    add (fp (fxReverb, "damping", "Damping").flt (0, 1, 0.4f, Unit::Percent).shortName ("DAMP"));
    add (fp (fxReverb, "width", "Width").flt (0, 1, 1, Unit::Percent).shortName ("WIDTH"));
    add (fp (fxReverb, "predelay", "Pre-Delay").flt (0, 200, 10, Unit::Milliseconds, 40).shortName ("PRE"));
    add (fp (fxReverb, "mix", "Mix").flt (0, 1, 0.25f, Unit::Percent).shortName ("MIX"));

    fxOn (fxCompressor, false);
    add (fp (fxCompressor, "threshold", "Threshold").flt (-60, 0, -18, Unit::Decibels).shortName ("THRESH"));
    add (fp (fxCompressor, "ratio", "Ratio").flt (1, 20, 4, Unit::Ratio, 4).shortName ("RATIO"));
    add (fp (fxCompressor, "attack", "Attack").flt (0.1f, 200, 10, Unit::Milliseconds, 15).shortName ("ATK"));
    add (fp (fxCompressor, "release", "Release").flt (5, 2000, 120, Unit::Milliseconds, 150).shortName ("REL"));
    add (fp (fxCompressor, "makeup", "Makeup").flt (0, 24, 0, Unit::Decibels).shortName ("GAIN"));

    fxOn (fxFilter, false);
    add (fp (fxFilter, "type", "Type").choice ({ "Lowpass 12", "Lowpass 24", "Highpass 12", "Highpass 24", "Bandpass", "Notch" }, 1));
    add (fp (fxFilter, "cutoff", "Cutoff").flt (20, 20000, 2000, Unit::Hz, 1000).shortName ("CUTOFF"));
    add (fp (fxFilter, "resonance", "Resonance").flt (0, 1, 0.2f, Unit::Percent).shortName ("RES"));
    add (fp (fxFilter, "mix", "Mix").flt (0, 1, 1, Unit::Percent).shortName ("MIX"));

    fxOn (fxLimiter, true);
    add (fp (fxLimiter, "mode", "Mode").choice ({ "Limiter", "Soft Clip" }, 0));
    add (fp (fxLimiter, "input", "Input").flt (-12, 24, 0, Unit::Decibels).shortName ("INPUT"));
    add (fp (fxLimiter, "ceiling", "Ceiling").flt (-24, 0, -0.3f, Unit::Decibels).shortName ("CEIL"));
    add (fp (fxLimiter, "release", "Release").flt (5, 1000, 80, Unit::Milliseconds, 100).shortName ("REL"));

    for (int t = 0; t < numFxTypes; ++t)
        fxCount[t] = (t + 1 < numFxTypes ? fxBase[t + 1] : (int) params.size()) - fxBase[t];
}

juce::AudioProcessorValueTreeState::ParameterLayout Registry::createLayout() const
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (const auto& d : params)
    {
        const juce::ParameterID pid { d.id, 1 };
        const auto* def = &d;

        switch (d.kind)
        {
            case Kind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def >= 0.5f));
                break;

            case Kind::Choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, d.choices, (int) d.def));
                break;

            case Kind::Int:
            case Kind::Float:
            {
                auto attrs = juce::AudioParameterFloatAttributes()
                                 .withStringFromValueFunction ([def] (float v, int) { return def->format (v); });
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, d.range, d.def, attrs));
                break;
            }
        }
    }

    return layout;
}
}
