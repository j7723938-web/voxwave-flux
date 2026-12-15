{
  "flux_version": "1.0.0",
  "preset_name": "Dark Ambient",
  "author": "VoxWave",
  "category": "Pad",
  "tags": [
    "dark",
    "ambient",
    "texture"
  ],
  "description": "Brown noise and drifting tables.",
  "macros": {
    "macro1": {
      "name": "Macro 1",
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
      "wavetable_name": "Noise Cycle",
      "wavetable_factory": true,
      "wt_position": 0.5,
      "unison_voices": 3,
      "unison_detune": 12.0
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Formant Male",
      "wavetable_factory": true,
      "octave": -1,
      "level": 0.5
    },
    "noise": {
      "on": true,
      "type": "brown",
      "level": 0.3
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 700.0,
      "resonance": 0.3
    },
    "master": {
      "volume": -8.0
    },
    "envelopes": [
      {
        "attack": 3.0,
        "decay": 1.0,
        "sustain": 1.0,
        "release": 6.0
      },
      {},
      {},
      {}
    ],
    "lfos": [
      {},
      {},
      {},
      {}
    ],
    "randoms": [
      {
        "style": "perlin",
        "rate": 0.2
      },
      {
        "style": "smooth_s_and_h",
        "rate": 0.3
      }
    ],
    "mod_matrix": [
      {
        "source": "random_1",
        "target": "osc_a_wt_position",
        "amount": 0.5,
        "bipolar": true
      },
      {
        "source": "random_2",
        "target": "filter_a_cutoff",
        "amount": 0.15,
        "bipolar": true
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
        "enabled": true,
        "params": {
          "mix": 0.5,
          "decay": 12.0,
          "size": 0.9,
          "damping": 0.7
        }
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
