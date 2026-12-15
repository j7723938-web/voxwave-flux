{
  "flux_version": "1.0.0",
  "preset_name": "Organ",
  "author": "VoxWave",
  "category": "Keys",
  "tags": [
    "organ",
    "drawbar"
  ],
  "description": "Drawbar organ with a rotary-style chorus.",
  "macros": {
    "macro1": {
      "name": "Registration",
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
      "wavetable_name": "Organ Drawbars",
      "wavetable_factory": true,
      "wt_position": 0.0
    },
    "filter_b": {
      "on": false
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 9000.0
    },
    "envelopes": [
      {
        "attack": 0.005,
        "decay": 0.1,
        "sustain": 1.0,
        "release": 0.08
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
      {},
      {}
    ],
    "mod_matrix": [
      {
        "source": "macro_1",
        "target": "osc_a_wt_position",
        "amount": 1.0,
        "bipolar": false
      }
    ],
    "effects": [
      {
        "type": "distortion",
        "enabled": true,
        "params": {
          "type": "tube",
          "drive": 6.0,
          "mix": 0.3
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
        "enabled": true,
        "params": {
          "rate": 5.5,
          "depth": 0.4,
          "mix": 0.5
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
