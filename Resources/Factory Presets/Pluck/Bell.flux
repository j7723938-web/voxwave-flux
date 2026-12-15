{
  "flux_version": "1.0.0",
  "preset_name": "Bell",
  "author": "VoxWave",
  "category": "Pluck",
  "tags": [
    "bell",
    "fm"
  ],
  "description": "FM bell; the envelope sweeps the table.",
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
      "wavetable_name": "FM Bell",
      "wavetable_factory": true,
      "wt_position": 0.7
    },
    "envelopes": [
      {
        "attack": 0.001,
        "decay": 3.0,
        "sustain": 0.0,
        "release": 1.5,
        "decay_curve": 0.8
      },
      {
        "attack": 0.0,
        "decay": 0.8,
        "sustain": 0.0,
        "release": 0.5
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
        "target": "osc_a_wt_position",
        "amount": -0.6,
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
          "mix": 0.3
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
