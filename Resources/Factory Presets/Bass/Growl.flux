{
  "flux_version": "1.0.0",
  "preset_name": "Growl",
  "author": "VoxWave",
  "category": "Bass",
  "tags": [
    "growl",
    "fm",
    "vocal"
  ],
  "description": "Formant growl with FM from OSC B and a vowel filter.",
  "macros": {
    "macro1": {
      "name": "FM",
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
      "wavetable_name": "Vocal Growl",
      "wavetable_factory": true,
      "wt_position": 0.3,
      "octave": -1,
      "unison_voices": 2,
      "unison_detune": 10.0,
      "warp_mode": "fm",
      "warp_amount": 0.3,
      "warp_source": "osc_b"
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Sine",
      "wavetable_factory": true,
      "octave": -1,
      "level": 0.0
    },
    "filter_a": {
      "type": "vowel",
      "cutoff": 900.0,
      "resonance": 0.4,
      "morph": 0.3
    },
    "voicing": {
      "voice_mode": "mono"
    },
    "envelopes": [
      {},
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "triangle",
        "sync": "tempo",
        "division": "1_4"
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
        "target": "osc_a_wt_position",
        "amount": 0.6,
        "bipolar": false
      },
      {
        "source": "lfo_1",
        "target": "filter_a_morph",
        "amount": 0.5,
        "bipolar": false
      },
      {
        "source": "macro_1",
        "target": "osc_a_warp_amount",
        "amount": 0.6,
        "bipolar": false
      }
    ],
    "effects": [
      {
        "type": "distortion",
        "enabled": true,
        "params": {
          "type": "hard_clip",
          "drive": 8.0,
          "mix": 0.4
        }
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
        "enabled": false,
        "params": {}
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
