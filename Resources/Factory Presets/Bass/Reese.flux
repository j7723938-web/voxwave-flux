{
  "flux_version": "1.0.0",
  "preset_name": "Reese",
  "author": "VoxWave",
  "category": "Bass",
  "tags": [
    "reese",
    "dnb",
    "detuned"
  ],
  "description": "Wide detuned saws through a moving low-pass.",
  "macros": {
    "macro1": {
      "name": "Cutoff",
      "value": 0.0
    },
    "macro2": {
      "name": "Macro 2",
      "value": 0.0
    },
    "macro3": {
      "name": "Macro 3",
      "value": 0.0
    },
    "macro4": {
      "name": "Macro 4",
      "value": 0.0
    }
  },
  "settings": {
    "osc_a": {
      "wavetable_name": "Analog Saw",
      "wavetable_factory": true,
      "octave": -1,
      "unison_voices": 4,
      "unison_detune": 25.0,
      "unison_blend": 0.8,
      "unison_spread": 0.6
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Analog Saw",
      "wavetable_factory": true,
      "octave": -1,
      "fine": 12.0,
      "level": 0.6,
      "unison_voices": 2,
      "unison_detune": 15.0
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 900.0,
      "resonance": 0.25,
      "drive": 0.3
    },
    "voicing": {
      "voice_mode": "legato",
      "glide": 0.05
    },
    "master": {
      "volume": -8.0
    },
    "envelopes": [
      {
        "attack": 0.005,
        "decay": 0.5,
        "sustain": 1.0,
        "release": 0.2
      },
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "sine",
        "sync": "free",
        "rate": 0.3,
        "mode": "free_run"
      },
      {},
      {},
      {}
    ],
    "randoms": [
      {},
      {}
    ],
    "mod_matrix": [
      {
        "source": "lfo_1",
        "target": "filter_a_cutoff",
        "amount": 0.1,
        "bipolar": true
      },
      {
        "source": "macro_1",
        "target": "filter_a_cutoff",
        "amount": 0.4,
        "bipolar": false
      }
    ],
    "effects": [
      {
        "type": "distortion",
        "enabled": false,
        "params": {}
      },
      {
        "type": "eq",
        "enabled": false,
        "params": {}
      },
      {
        "type": "filter",
        "enabled": false,
        "params": {}
      },
      {
        "type": "chorus",
        "enabled": true,
        "params": {
          "mix": 0.3,
          "rate": 0.4,
          "depth": 0.4
        }
      },
      {
        "type": "phaser",
        "enabled": false,
        "params": {}
      },
      {
        "type": "flanger",
        "enabled": false,
        "params": {}
      },
      {
        "type": "delay",
        "enabled": false,
        "params": {}
      },
      {
        "type": "reverb",
        "enabled": false,
        "params": {}
      },
      {
        "type": "compressor",
        "enabled": false,
        "params": {}
      },
      {
        "type": "limiter",
        "enabled": true,
        "params": {}
      }
    ]
  }
}
