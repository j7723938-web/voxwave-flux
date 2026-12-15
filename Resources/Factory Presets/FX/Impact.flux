{
  "flux_version": "1.0.0",
  "preset_name": "Impact",
  "author": "VoxWave",
  "category": "FX",
  "tags": [
    "impact",
    "boom",
    "drop"
  ],
  "description": "Pitch-dropping sub boom with noise.",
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
      "octave": -2,
      "random_phase": 0.0
    },
    "noise": {
      "on": true,
      "type": "brown",
      "level": 0.5
    },
    "envelopes": [
      {
        "attack": 0.001,
        "decay": 1.2,
        "sustain": 0.0,
        "release": 1.0
      },
      {
        "attack": 0.0,
        "decay": 0.5,
        "sustain": 0.0,
        "release": 0.3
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
        "target": "tune",
        "amount": 0.5,
        "bipolar": false
      }
    ],
    "effects": [
      {
        "type": "distortion",
        "enabled": true,
        "params": {
          "type": "tube",
          "drive": 18.0,
          "mix": 0.6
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
        "enabled": true,
        "params": {
          "mix": 0.45,
          "size": 1.0,
          "decay": 6.0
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
