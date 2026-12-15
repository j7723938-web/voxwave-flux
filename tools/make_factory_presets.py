#!/usr/bin/env python3
"""Generates the VoxWave Flux factory presets (.flux JSON) into Resources/Factory Presets.

Only values that differ from the parameter defaults are written; the loader fills in
everything else. Choice values use the same keys as the plugin (see to_key()).

Usage: python3 tools/make_factory_presets.py
"""
import json
import os
import re

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Resources", "Factory Presets")


def to_key(s):
    """Must match flux::toKey() in Source/Params.cpp."""
    s = s.lower()
    out = ""
    for i, c in enumerate(s):
        if c.isalnum():
            out += c
        elif c == "+":
            out += "_plus_"
        elif c == "-" and (i == len(s) - 1 or (i > 0 and s[i - 1] == " ")):
            out += "_minus_"
        elif c == "&":
            out += "_and_"
        else:
            out += "_"
    out = re.sub("_+", "_", out)
    return out.strip("_")


FX_ORDER = ["distortion", "eq", "filter", "chorus", "phaser", "flanger", "delay", "reverb", "compressor", "limiter"]


class P:
    def __init__(self, name, category, author="VoxWave", tags=(), description=""):
        self.name, self.category, self.tags, self.description, self.author = name, category, list(tags), description, author
        self.s = {}
        self.env = [{} for _ in range(4)]
        self.lfo = [{} for _ in range(4)]
        self.rnd = [{} for _ in range(2)]
        self.fx = {k: {"enabled": False, "params": {}} for k in FX_ORDER}
        self.fx["limiter"]["enabled"] = True
        self.mods = []
        self.macros = {}

    def osc(self, letter, **kw):
        g = self.s.setdefault("osc_" + letter, {})
        for k, v in kw.items():
            if k == "wt":
                g["wavetable_name"] = v
                g["wavetable_factory"] = True
            elif k in ("spectral_mode", "warp_mode", "warp_source", "destination") and isinstance(v, str):
                g[k] = to_key(v)
            else:
                g[k] = v
        return self

    def group(self, name, **kw):
        g = self.s.setdefault(name, {})
        for k, v in kw.items():
            g[k] = to_key(v) if isinstance(v, str) else v
        return self

    def envelope(self, i, **kw):
        self.env[i - 1].update(kw)
        return self

    def lfo_(self, i, **kw):
        for k, v in kw.items():
            self.lfo[i - 1][k] = to_key(v) if isinstance(v, str) else v
        return self

    def random(self, i, **kw):
        for k, v in kw.items():
            self.rnd[i - 1][k] = to_key(v) if isinstance(v, str) else v
        return self

    def effect(self, kind, **params):
        self.fx[kind]["enabled"] = True
        for k, v in params.items():
            self.fx[kind]["params"][k] = to_key(v) if isinstance(v, str) else v
        return self

    def mod(self, source, target, amount, bipolar=False):
        self.mods.append({"source": source, "target": target, "amount": amount, "bipolar": bipolar})
        return self

    def macro(self, i, name, value=0.0):
        self.macros["macro%d" % i] = {"name": name, "value": value}
        return self

    def json(self):
        settings = dict(self.s)
        settings["envelopes"] = self.env
        settings["lfos"] = self.lfo
        settings["randoms"] = self.rnd
        settings["mod_matrix"] = self.mods
        settings["effects"] = [{"type": k, "enabled": self.fx[k]["enabled"], "params": self.fx[k]["params"]} for k in FX_ORDER]
        macros = {"macro%d" % i: {"name": "Macro %d" % i, "value": 0.0} for i in range(1, 5)}
        macros.update(self.macros)
        return {
            "flux_version": "1.0.0",
            "preset_name": self.name,
            "author": self.author,
            "category": self.category,
            "tags": self.tags,
            "description": self.description,
            "macros": macros,
            "settings": settings,
        }


def gate_points(pattern, duty=0.72):
    """Trance gate: 0 = open, 1 = closed (the LFO pulls the level down)."""
    pts = []
    n = len(pattern)
    for i, on in enumerate(pattern):
        x0, x1 = i / n, (i + duty) / n
        if on:
            pts += [[x0, 0.0, 0.0], [x1, 0.0, 0.0], [min(1.0, x1 + 0.002), 1.0, 0.0]]
        else:
            pts += [[x0, 1.0, 0.0]]
    pts.append([1.0, 1.0, 0.0])
    return pts[:64]


presets = []

# ------------------------------------------------------------------ Bass
p = P("Sub Bass", "Bass", tags=["sub", "clean", "mono"], description="Pure sine sub with a touch of saturation.")
p.osc("a", wt="Sine", level=0.85, octave=-1, random_phase=0.0)
p.group("sub", on=True, shape="Sine", octave=-1, level=0.35)
p.group("filter_a", type="Lowpass 12", cutoff=1800.0, resonance=0.0)
p.envelope(1, attack=0.003, decay=0.3, sustain=1.0, release=0.12)
p.group("voicing", voice_mode="Legato", glide=0.04, glide_mode="Legato Only")
p.effect("distortion", type="Soft Clip", drive=6.0, mix=0.35)
p.macro(1, "Drive").mod("macro_1", "fx_distortion_drive", 0.5)
presets.append(p)

p = P("Reese", "Bass", tags=["reese", "dnb", "detuned"], description="Wide detuned saws through a moving low-pass.")
p.osc("a", wt="Analog Saw", octave=-1, unison_voices=4, unison_detune=25.0, unison_blend=0.8, unison_spread=0.6)
p.osc("b", on=True, wt="Analog Saw", octave=-1, fine=12.0, level=0.6, unison_voices=2, unison_detune=15.0)
p.group("filter_a", type="Lowpass 24", cutoff=900.0, resonance=0.25, drive=0.3)
p.envelope(1, attack=0.005, decay=0.5, sustain=1.0, release=0.2)
p.lfo_(1, shape="Sine", sync="Free", rate=0.3, mode="Free Run")
p.mod("lfo_1", "filter_a_cutoff", 0.1, True)
p.group("voicing", voice_mode="Legato", glide=0.05)
p.effect("chorus", mix=0.3, rate=0.4, depth=0.4)
p.group("master", volume=-8.0)
p.macro(1, "Cutoff").mod("macro_1", "filter_a_cutoff", 0.4)
presets.append(p)

p = P("Wobble", "Bass", tags=["dubstep", "wobble", "lfo"], description="Tempo-synced wobble; Macro 1 opens the filter.")
p.osc("a", wt="Resonant Sweep", wt_position=0.5, octave=-1, unison_voices=3, unison_detune=15.0)
p.group("filter_a", type="Lowpass 24", cutoff=300.0, resonance=0.55, drive=0.4)
p.envelope(1, attack=0.003, decay=0.4, sustain=1.0, release=0.15)
p.lfo_(1, shape="Sine", sync="Tempo", division="1/8")
p.mod("lfo_1", "filter_a_cutoff", 0.45).mod("lfo_1", "osc_a_wt_position", 0.3)
p.group("voicing", voice_mode="Mono")
p.effect("distortion", type="Soft Clip", drive=10.0, mix=0.5)
p.macro(1, "Filter").mod("macro_1", "filter_a_cutoff", 0.3)
p.macro(2, "Wobble Speed").mod("macro_2", "lfo_1_rate", 0.4)
presets.append(p)

p = P("808", "Bass", tags=["808", "trap", "hiphop"], description="Long 808 with pitch drop and tube drive.")
p.osc("a", wt="Sine", octave=-1, level=0.85, random_phase=0.0, phase=0.25)
p.group("filter_a", type="Lowpass 12", cutoff=3000.0)
p.envelope(1, attack=0.001, decay=2.5, sustain=0.0, release=0.4, decay_curve=0.6)
p.envelope(2, attack=0.0, decay=0.08, sustain=0.0, release=0.05)
p.mod("env_2", "tune", 0.25)
p.group("voicing", voice_mode="Mono", glide=0.06)
p.effect("distortion", type="Tube", drive=14.0, mix=0.6)
p.macro(1, "Distortion").mod("macro_1", "fx_distortion_mix", 0.4)
p.macro(2, "Decay").mod("macro_2", "env_1_decay", 0.3)
presets.append(p)

p = P("Growl", "Bass", tags=["growl", "fm", "vocal"], description="Formant growl with FM from OSC B and a vowel filter.")
p.osc("a", wt="Vocal Growl", wt_position=0.3, octave=-1, unison_voices=2, unison_detune=10.0, warp_mode="FM", warp_amount=0.3, warp_source="OSC B")
p.osc("b", on=True, wt="Sine", octave=-1, level=0.0)
p.group("filter_a", type="Vowel", cutoff=900.0, resonance=0.4, morph=0.3)
p.lfo_(1, shape="Triangle", sync="Tempo", division="1/4")
p.mod("lfo_1", "osc_a_wt_position", 0.6).mod("lfo_1", "filter_a_morph", 0.5)
p.group("voicing", voice_mode="Mono")
p.effect("distortion", type="Hard Clip", drive=8.0, mix=0.4)
p.macro(1, "FM").mod("macro_1", "osc_a_warp_amount", 0.6)
presets.append(p)

# ------------------------------------------------------------------ Lead
p = P("Supersaw", "Lead", tags=["trance", "supersaw", "wide"], description="Seven-voice supersaw with an octave layer.")
p.osc("a", wt="Saw", unison_voices=7, unison_detune=30.0, unison_blend=0.7, unison_spread=0.9)
p.osc("b", on=True, wt="Saw", octave=1, unison_voices=5, unison_detune=20.0, level=0.45)
p.group("filter_a", type="Lowpass 12", cutoff=9000.0, resonance=0.1)
p.envelope(1, attack=0.005, decay=0.5, sustain=0.8, release=0.35)
p.effect("delay", mode="Ping-Pong", division="1/8 D", mix=0.2, feedback=0.35)
p.effect("reverb", mix=0.2, size=0.6)
p.group("master", volume=-10.0)
p.macro(1, "Width").mod("macro_1", "osc_a_unison_detune", 0.3)
presets.append(p)

p = P("Pluck Lead", "Lead", tags=["pluck", "lead"], description="Snappy filter envelope on a square.")
p.osc("a", wt="Analog Square")
p.group("filter_a", type="Lowpass 24", cutoff=600.0, resonance=0.3)
p.envelope(1, attack=0.002, decay=0.4, sustain=0.5, release=0.3)
p.envelope(2, attack=0.001, decay=0.25, sustain=0.1, release=0.2)
p.mod("env_2", "filter_a_cutoff", 0.45)
p.effect("delay", division="1/8", mix=0.25, feedback=0.3)
presets.append(p)

p = P("Acid", "Lead", tags=["acid", "303", "squelch"], description="Resonant ladder squelch with slides.")
p.osc("a", wt="Saw")
p.group("filter_a", type="Ladder LP 24", cutoff=400.0, resonance=0.8, drive=0.4)
p.envelope(1, attack=0.002, decay=0.3, sustain=0.7, release=0.1)
p.envelope(2, attack=0.0, decay=0.18, sustain=0.0, release=0.1)
p.mod("env_2", "filter_a_cutoff", 0.5)
p.group("voicing", voice_mode="Legato", glide=0.08, glide_mode="Legato Only")
p.effect("distortion", type="Soft Clip", drive=10.0, mix=0.5)
p.effect("delay", division="1/8 D", mix=0.15, feedback=0.3)
p.macro(1, "Cutoff").mod("macro_1", "filter_a_cutoff", 0.4)
p.macro(2, "Resonance").mod("macro_2", "filter_a_resonance", 0.2)
presets.append(p)

p = P("Detuned", "Lead", tags=["lead", "vibrato", "analog"], description="Saw and square slightly apart, delayed vibrato.")
p.osc("a", wt="Analog Saw", unison_voices=3, unison_detune=18.0)
p.osc("b", on=True, wt="Analog Square", fine=14.0, level=0.55)
p.group("filter_a", type="Lowpass 24", cutoff=3500.0, resonance=0.2)
p.lfo_(1, shape="Sine", sync="Free", rate=5.5, delay=0.4, fade=0.5)
p.mod("lfo_1", "tune", 0.006, True)
p.group("voicing", glide=0.05)
p.effect("reverb", mix=0.18)
p.macro(1, "Vibrato").mod("macro_1", "tune", 0.01)
presets.append(p)

p = P("Screech", "Lead", tags=["screech", "sync", "aggressive"], description="Synced FM screech into the Scream filter.")
p.osc("a", wt="Metallic FM", wt_position=0.6, warp_mode="Sync", warp_amount=0.4)
p.group("filter_a", type="Scream", cutoff=2500.0, resonance=0.6, morph=0.5)
p.lfo_(1, shape="Saw Down", sync="Tempo", division="1/16")
p.mod("lfo_1", "osc_a_warp_amount", 0.4)
p.group("voicing", voice_mode="Mono", glide=0.03)
p.effect("distortion", type="Hard Clip", drive=12.0, mix=0.6)
p.group("master", volume=-9.0)
presets.append(p)

# ------------------------------------------------------------------ Pad
p = P("Warm Pad", "Pad", tags=["pad", "warm", "analog"], description="Slow, warm and wide.")
p.osc("a", wt="Warm Saw", wt_position=0.4, unison_voices=6, unison_detune=20.0, unison_spread=1.0)
p.osc("b", on=True, wt="Analog Square", octave=-1, level=0.4, unison_voices=3)
p.group("filter_a", type="Lowpass 24", cutoff=1800.0, resonance=0.15)
p.envelope(1, attack=1.2, decay=1.0, sustain=0.85, release=2.5)
p.lfo_(1, shape="Sine", sync="Free", rate=0.15, mode="Free Run")
p.lfo_(2, shape="Sine", sync="Free", rate=0.07, mode="Free Run")
p.mod("lfo_1", "filter_a_cutoff", 0.1, True).mod("lfo_2", "osc_a_wt_position", 0.3, True)
p.effect("chorus", mix=0.4)
p.effect("reverb", mix=0.35, size=0.8, decay=5.0)
p.group("master", volume=-9.0)
p.macro(1, "Brightness").mod("macro_1", "filter_a_cutoff", 0.35)
presets.append(p)

p = P("Shimmer", "Pad", tags=["pad", "shimmer", "airy"], description="Octave-up shimmer with a huge reverb.")
p.osc("a", wt="Additive Sweep", wt_position=0.7, octave=1, unison_voices=4, spectral_mode="Shepard Tone", spectral_amount=0.3)
p.osc("b", on=True, wt="Sine", octave=2, level=0.3)
p.group("filter_a", type="Highpass 12", cutoff=250.0)
p.envelope(1, attack=1.5, decay=1.0, sustain=0.9, release=4.0)
p.lfo_(1, shape="Triangle", sync="Free", rate=0.1, mode="Free Run")
p.mod("lfo_1", "osc_a_spectral_amount", 0.4)
p.effect("delay", mode="Ping-Pong", division="1/4 D", mix=0.3, feedback=0.55)
p.effect("reverb", mix=0.55, size=1.0, decay=9.0)
p.group("master", volume=-9.0)
presets.append(p)

p = P("Dark Ambient", "Pad", tags=["dark", "ambient", "texture"], description="Brown noise and drifting tables.")
p.osc("a", wt="Noise Cycle", wt_position=0.5, unison_voices=3, unison_detune=12.0)
p.osc("b", on=True, wt="Formant Male", octave=-1, level=0.5)
p.group("noise", on=True, type="Brown", level=0.3)
p.group("filter_a", type="Lowpass 24", cutoff=700.0, resonance=0.3)
p.envelope(1, attack=3.0, decay=1.0, sustain=1.0, release=6.0)
p.random(1, style="Perlin", rate=0.2)
p.random(2, style="Smooth S&H", rate=0.3)
p.mod("random_1", "osc_a_wt_position", 0.5, True).mod("random_2", "filter_a_cutoff", 0.15, True)
p.effect("reverb", mix=0.5, decay=12.0, size=0.9, damping=0.7)
p.group("master", volume=-8.0)
presets.append(p)

p = P("Evolving", "Pad", tags=["evolving", "motion"], description="Two tables scanned by slow LFOs.")
p.osc("a", wt="Formant Sweep", unison_voices=3)
p.osc("b", on=True, wt="Spectral Peaks", level=0.5, spectral_mode="Smear", spectral_amount=0.4)
p.group("filter_a", type="Lowpass 12", cutoff=4000.0)
p.envelope(1, attack=2.0, decay=1.0, sustain=1.0, release=4.0)
p.lfo_(1, shape="Triangle", sync="Free", rate=0.08, mode="Free Run")
p.lfo_(2, shape="Sine", sync="Free", rate=0.05, mode="Free Run", stereo=0.25)
p.mod("lfo_1", "osc_a_wt_position", 0.9).mod("lfo_2", "osc_b_wt_position", 0.8)
p.effect("chorus", mix=0.3)
p.effect("reverb", mix=0.4, decay=6.0)
p.group("master", volume=-8.0)
presets.append(p)

p = P("Glass", "Pad", tags=["glass", "bell", "bright"], description="Bell partials with a soft swell.")
p.osc("a", wt="Bell Partials", wt_position=0.6, unison_voices=2, unison_detune=8.0)
p.osc("b", on=True, wt="Sine", octave=2, level=0.35)
p.group("filter_a", type="Lowpass 12", cutoff=7000.0)
p.envelope(1, attack=0.6, decay=2.0, sustain=0.6, release=3.0)
p.effect("delay", mode="Ping-Pong", division="1/4", mix=0.2, feedback=0.4)
p.effect("reverb", mix=0.4, decay=5.0)
presets.append(p)

# ------------------------------------------------------------------ Pluck
p = P("Piano Pluck", "Pluck", tags=["piano", "keys", "pluck"], description="Piano-like pluck: velocity opens the filter.")
p.osc("a", wt="Saw", level=0.6)
p.osc("b", on=True, wt="Triangle", octave=1, level=0.5)
p.group("filter_a", type="Lowpass 24", cutoff=600.0, resonance=0.05, keytrack=0.6)
p.envelope(1, attack=0.002, decay=2.2, sustain=0.0, release=0.5, decay_curve=0.7)
p.envelope(2, attack=0.0, decay=0.6, sustain=0.05, release=0.4)
p.mod("env_2", "filter_a_cutoff", 0.45).mod("velocity", "filter_a_cutoff", 0.2)
p.group("voicing", velocity_sensitivity=0.8)
p.effect("reverb", mix=0.2)
presets.append(p)

p = P("Bell", "Pluck", tags=["bell", "fm"], description="FM bell; the envelope sweeps the table.")
p.osc("a", wt="FM Bell", wt_position=0.7)
p.envelope(1, attack=0.001, decay=3.0, sustain=0.0, release=1.5, decay_curve=0.8)
p.envelope(2, attack=0.0, decay=0.8, sustain=0.0, release=0.5)
p.mod("env_2", "osc_a_wt_position", -0.6)
p.effect("reverb", mix=0.3)
presets.append(p)

p = P("Marimba", "Pluck", tags=["marimba", "mallet"], description="Woody mallet with a short overtone burst.")
p.osc("a", wt="Sine", random_phase=0.0)
p.osc("b", on=True, wt="Odd Harmonics", wt_position=0.2, octave=2, level=0.0)
p.group("filter_a", type="Lowpass 12", cutoff=5000.0)
p.envelope(1, attack=0.001, decay=0.45, sustain=0.0, release=0.3)
p.envelope(2, attack=0.0, decay=0.06, sustain=0.0, release=0.05)
p.mod("env_2", "osc_b_level", 0.6)
p.effect("reverb", mix=0.15)
presets.append(p)

p = P("Harp", "Pluck", tags=["harp", "soft"], description="Soft plucked strings.")
p.osc("a", wt="Triangle")
p.osc("b", on=True, wt="Saw", octave=1, level=0.3)
p.group("filter_a", type="Lowpass 12", cutoff=1500.0, keytrack=0.5)
p.envelope(1, attack=0.002, decay=1.8, sustain=0.0, release=1.2)
p.envelope(2, attack=0.0, decay=0.5, sustain=0.0, release=0.3)
p.mod("env_2", "filter_a_cutoff", 0.35)
p.effect("delay", division="1/8", mix=0.15, feedback=0.3)
p.effect("reverb", mix=0.3)
presets.append(p)

p = P("Metallic", "Pluck", tags=["metal", "comb", "inharmonic"], description="Inharmonic FM through a tuned comb.")
p.osc("a", wt="Metallic FM", wt_position=0.5, spectral_mode="Inharmonic Stretch", spectral_amount=0.65)
p.group("filter_a", type="Comb +", cutoff=440.0, resonance=0.5, keytrack=1.0, mix=0.7)
p.envelope(1, attack=0.001, decay=0.9, sustain=0.0, release=0.6)
p.envelope(2, attack=0.0, decay=0.3, sustain=0.0, release=0.2)
p.mod("env_2", "osc_a_wt_position", 0.3)
p.effect("delay", division="1/8 D", mix=0.2)
presets.append(p)

# ------------------------------------------------------------------ Keys
p = P("Electric Piano", "Keys", tags=["ep", "keys", "tine"], description="Sine body plus an FM tine.")
p.osc("a", wt="Sine", random_phase=0.0)
p.osc("b", on=True, wt="FM Bell", wt_position=0.25, level=0.45)
p.group("filter_a", type="Lowpass 12", cutoff=6000.0)
p.envelope(1, attack=0.002, decay=1.8, sustain=0.3, release=0.5)
p.envelope(2, attack=0.0, decay=0.5, sustain=0.1, release=0.3)
p.mod("env_2", "osc_b_wt_position", 0.3).mod("velocity", "osc_b_level", 0.2)
p.effect("chorus", mix=0.35, rate=0.6)
p.effect("reverb", mix=0.15)
p.macro(1, "Tine").mod("macro_1", "osc_b_level", 0.4)
presets.append(p)

p = P("Organ", "Keys", tags=["organ", "drawbar"], description="Drawbar organ with a rotary-style chorus.")
p.osc("a", wt="Organ Drawbars", wt_position=0.0)
p.group("filter_b", on=False)
p.group("filter_a", type="Lowpass 12", cutoff=9000.0)
p.envelope(1, attack=0.005, decay=0.1, sustain=1.0, release=0.08)
p.effect("chorus", rate=5.5, depth=0.4, mix=0.5)
p.effect("distortion", type="Tube", drive=6.0, mix=0.3)
p.macro(1, "Registration").mod("macro_1", "osc_a_wt_position", 1.0)
presets.append(p)

p = P("Synth Keys", "Keys", tags=["keys", "pwm", "juno"], description="PWM keys with a gentle filter envelope.")
p.osc("a", wt="Juno Pulse", wt_position=0.4)
p.osc("b", on=True, wt="Saw", fine=-8.0, level=0.4)
p.group("filter_a", type="Lowpass 24", cutoff=2500.0, resonance=0.2)
p.envelope(1, attack=0.005, decay=0.8, sustain=0.6, release=0.4)
p.envelope(2, attack=0.0, decay=0.4, sustain=0.2, release=0.3)
p.lfo_(1, shape="Sine", sync="Free", rate=0.5)
p.mod("lfo_1", "osc_a_wt_position", 0.3, True).mod("env_2", "filter_a_cutoff", 0.2)
p.effect("chorus", mix=0.4)
presets.append(p)

# ------------------------------------------------------------------ FX
p = P("Riser", "FX", tags=["riser", "build", "noise"], description="Eight-second build: hold a note.")
p.osc("a", wt="Hard Sync", unison_voices=5, unison_detune=30.0)
p.group("noise", on=True, type="White", level=0.6)
p.group("filter_a", type="Lowpass 24", cutoff=200.0, resonance=0.4)
p.envelope(1, attack=0.5, decay=1.0, sustain=1.0, release=2.0)
p.envelope(3, attack=8.0, decay=1.0, sustain=1.0, release=1.0, attack_curve=-0.4)
p.mod("env_3", "filter_a_cutoff", 0.7).mod("env_3", "osc_a_wt_position", 0.9).mod("env_3", "tune", 0.25)
p.effect("delay", mix=0.25, feedback=0.5)
p.effect("reverb", mix=0.4, decay=4.0)
p.group("master", volume=-9.0)
presets.append(p)

p = P("Impact", "FX", tags=["impact", "boom", "drop"], description="Pitch-dropping sub boom with noise.")
p.osc("a", wt="Sine", octave=-2, random_phase=0.0)
p.group("noise", on=True, type="Brown", level=0.5)
p.envelope(1, attack=0.001, decay=1.2, sustain=0.0, release=1.0)
p.envelope(2, attack=0.0, decay=0.5, sustain=0.0, release=0.3)
p.mod("env_2", "tune", 0.5)
p.effect("distortion", type="Tube", drive=18.0, mix=0.6)
p.effect("reverb", mix=0.45, size=1.0, decay=6.0)
presets.append(p)

p = P("Sweep", "FX", tags=["sweep", "noise", "transition"], description="Band-passed noise swept by a one-shot LFO.")
p.osc("a", on=False)
p.group("noise", on=True, type="Pink", level=0.8)
p.group("filter_a", type="Bandpass 24", cutoff=1000.0, resonance=0.6)
p.envelope(1, attack=0.5, decay=0.1, sustain=1.0, release=3.0)
p.lfo_(1, shape="Triangle", sync="Free", rate=0.25, mode="Envelope")
p.mod("lfo_1", "filter_a_cutoff", 0.6, True)
p.effect("phaser", mix=0.4)
p.effect("reverb", mix=0.4)
presets.append(p)

p = P("Atmosphere", "FX", tags=["atmosphere", "texture", "crackle"], description="Breathing choir texture with vinyl crackle.")
p.osc("a", wt="Breath", wt_position=0.5, unison_voices=4, unison_detune=15.0)
p.osc("b", on=True, wt="Choir Ah", level=0.5)
p.group("noise", on=True, type="Crackle", level=0.25, color=0.3)
p.group("filter_a", type="Lowpass 12", cutoff=3000.0)
p.envelope(1, attack=2.5, decay=1.0, sustain=1.0, release=6.0)
p.random(1, style="Perlin", rate=0.1)
p.mod("random_1", "osc_a_wt_position", 0.6, True)
p.effect("delay", mode="Ping-Pong", mix=0.25, feedback=0.5)
p.effect("reverb", mix=0.6, size=1.0, decay=14.0)
p.group("master", volume=-8.0)
presets.append(p)

# ------------------------------------------------------------------ Arp
p = P("Classic Arp", "Arp", tags=["arp", "sequence"], description="Short, punchy notes for arpeggiators.")
p.osc("a", wt="Analog Square")
p.osc("b", on=True, wt="Saw", fine=7.0, level=0.5)
p.group("filter_a", type="Lowpass 24", cutoff=1200.0, resonance=0.35)
p.envelope(1, attack=0.002, decay=0.25, sustain=0.2, release=0.15)
p.envelope(2, attack=0.0, decay=0.15, sustain=0.0, release=0.1)
p.mod("env_2", "filter_a_cutoff", 0.45)
p.effect("delay", mode="Ping-Pong", division="1/8 D", mix=0.3, feedback=0.45)
p.macro(1, "Cutoff").mod("macro_1", "filter_a_cutoff", 0.4)
presets.append(p)

p = P("Trance Gate", "Arp", tags=["gate", "trance", "rhythm"], description="Hold a chord: a one-bar gate pattern.")
p.osc("a", wt="Saw", unison_voices=5, unison_detune=22.0)
p.group("filter_a", type="Lowpass 12", cutoff=6000.0)
p.envelope(1, attack=0.01, decay=0.5, sustain=1.0, release=0.4)
p.lfo_(1, shape="Custom", sync="Tempo", division="1/1", mode="Free Run",
       points=gate_points([1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 0, 1, 0, 1, 1, 0]))
p.mod("lfo_1", "osc_a_level", -0.75)
p.effect("delay", division="1/8 D", mix=0.2, feedback=0.3)
p.effect("reverb", mix=0.25)
p.group("master", volume=-8.0)
presets.append(p)

p = P("Sequence", "Arp", tags=["sequence", "random", "chip"], description="Random steps move the table and the filter.")
p.osc("a", wt="Chiptune", wt_position=0.3)
p.group("filter_a", type="Lowpass 24", cutoff=1500.0, resonance=0.3)
p.envelope(1, attack=0.002, decay=0.2, sustain=0.1, release=0.1)
p.lfo_(1, shape="S&H", sync="Tempo", division="1/16", mode="Free Run")
p.mod("lfo_1", "filter_a_cutoff", 0.35, True).mod("lfo_1", "osc_a_wt_position", 0.4)
p.effect("delay", division="1/8 D", mix=0.25, feedback=0.4)
presets.append(p)

assert len(presets) == 30, len(presets)

for p in presets:
    folder = os.path.join(ROOT, p.category)
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, p.name + ".flux"), "w") as f:
        json.dump(p.json(), f, indent=2)
        f.write("\n")

print("wrote %d presets to %s" % (len(presets), os.path.normpath(ROOT)))
