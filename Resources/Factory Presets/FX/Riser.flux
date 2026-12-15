{
  "flux_version": "1.0.0",
  "preset_name": "Riser",
  "author": "VoxWave",
  "category": "FX",
  "tags": [
    "riser",
    "build",
    "noise"
  ],
  "description": "Eight-second build: hold a note.",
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
      "wavetable_name": "Hard Sync",
      "wavetable_factory": true,
      "unison_voices": 5,
      "unison_detune": 30.0
    },
    "noise": {
      "on": true,
      "type": "white",
      "level": 0.6
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 200.0,
      "resonance": 0.4
    },
    "master": {
      "volume": -9.0
    },
    "envelopes": [
      {
        "attack": 0.5,
        "decay": 1.0,
        "sustain": 1.0,
        "release": 2.0
      },
      {},
      {
        "attack": 8.0,
        "decay": 1.0,
        "sustain": 1.0,
        "release": 1.0,
        "attack_curve": -0.4
      },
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
        "source": "env_3",
        "target": "filter_a_cutoff",
        "amount": 0.7,
        "bipolar": false
      },
      {
        "source": "env_3",
        "target": "osc_a_wt_position",
        "amount": 0.9,
        "bipolar": false
      },
      {
        "source": "env_3",
        "target": "tune",
        "amount": 0.25,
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
        "enabled": true,
        "params": {
          "mix": 0.25,
          "feedback": 0.5
        }
      },
      {
        "type": "reverb",
        "enabled": true,
        "params": {
          "mix": 0.4,
          "decay": 4.0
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
