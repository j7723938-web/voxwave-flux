{
  "flux_version": "1.0.0",
  "preset_name": "Metallic",
  "author": "VoxWave",
  "category": "Pluck",
  "tags": [
    "metal",
    "comb",
    "inharmonic"
  ],
  "description": "Inharmonic FM through a tuned comb.",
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
      "wavetable_name": "Metallic FM",
      "wavetable_factory": true,
      "wt_position": 0.5,
      "spectral_mode": "inharmonic_stretch",
      "spectral_amount": 0.65
    },
    "filter_a": {
      "type": "comb_plus",
      "cutoff": 440.0,
      "resonance": 0.5,
      "keytrack": 1.0,
      "mix": 0.7
    },
    "envelopes": [
      {
        "attack": 0.001,
        "decay": 0.9,
        "sustain": 0.0,
        "release": 0.6
      },
      {
        "attack": 0.0,
        "decay": 0.3,
        "sustain": 0.0,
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
        "target": "osc_a_wt_position",
        "amount": 0.3,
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
          "division": "1_8_d",
          "mix": 0.2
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
