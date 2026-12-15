{
  "flux_version": "1.0.0",
  "preset_name": "Marimba",
  "author": "VoxWave",
  "category": "Pluck",
  "tags": [
    "marimba",
    "mallet"
  ],
  "description": "Woody mallet with a short overtone burst.",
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
      "wavetable_name": "Sine",
      "wavetable_factory": true,
      "random_phase": 0.0
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Odd Harmonics",
      "wavetable_factory": true,
      "wt_position": 0.2,
      "octave": 2,
      "level": 0.0
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 5000.0
    },
    "envelopes": [
      {
        "attack": 0.001,
        "decay": 0.45,
        "sustain": 0.0,
        "release": 0.3
      },
      {
        "attack": 0.0,
        "decay": 0.06,
        "sustain": 0.0,
        "release": 0.05
      },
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
      {},
      {}
    ],
    "mod_matrix": [
      {
        "source": "env_2",
        "target": "osc_b_level",
        "amount": 0.6,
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
          "mix": 0.15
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
