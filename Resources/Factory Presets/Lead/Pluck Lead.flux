{
  "flux_version": "1.0.0",
  "preset_name": "Pluck Lead",
  "author": "VoxWave",
  "category": "Lead",
  "tags": [
    "pluck",
    "lead"
  ],
  "description": "Snappy filter envelope on a square.",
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
      "wavetable_name": "Analog Square",
      "wavetable_factory": true
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 600.0,
      "resonance": 0.3
    },
    "envelopes": [
      {
        "attack": 0.002,
        "decay": 0.4,
        "sustain": 0.5,
        "release": 0.3
      },
      {
        "attack": 0.001,
        "decay": 0.25,
        "sustain": 0.1,
        "release": 0.2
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
        "target": "filter_a_cutoff",
        "amount": 0.45,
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
          "division": "1_8",
          "mix": 0.25,
          "feedback": 0.3
        }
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
