{
  "flux_version": "1.0.0",
  "preset_name": "Electric Piano",
  "author": "VoxWave",
  "category": "Keys",
  "tags": [
    "ep",
    "keys",
    "tine"
  ],
  "description": "Sine body plus an FM tine.",
  "macros": {
    "macro1": {
      "name": "Tine",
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
      "wavetable_name": "FM Bell",
      "wavetable_factory": true,
      "wt_position": 0.25,
      "level": 0.45
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 6000.0
    },
    "envelopes": [
      {
        "attack": 0.002,
        "decay": 1.8,
        "sustain": 0.3,
        "release": 0.5
      },
      {
        "attack": 0.0,
        "decay": 0.5,
        "sustain": 0.1,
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
        "target": "osc_b_wt_position",
        "amount": 0.3,
        "bipolar": false
      },
      {
        "source": "velocity",
        "target": "osc_b_level",
        "amount": 0.2,
        "bipolar": false
      },
      {
        "source": "macro_1",
        "target": "osc_b_level",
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
          "mix": 0.35,
          "rate": 0.6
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
