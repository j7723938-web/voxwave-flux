{
  "flux_version": "1.0.0",
  "preset_name": "Screech",
  "author": "VoxWave",
  "category": "Lead",
  "tags": [
    "screech",
    "sync",
    "aggressive"
  ],
  "description": "Synced FM screech into the Scream filter.",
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
      "wt_position": 0.6,
      "warp_mode": "sync",
      "warp_amount": 0.4
    },
    "filter_a": {
      "type": "scream",
      "cutoff": 2500.0,
      "resonance": 0.6,
      "morph": 0.5
    },
    "voicing": {
      "voice_mode": "mono",
      "glide": 0.03
    },
    "master": {
      "volume": -9.0
    },
    "envelopes": [
      {},
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "saw_down",
        "sync": "tempo",
        "division": "1_16"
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
        "target": "osc_a_warp_amount",
        "amount": 0.4,
        "bipolar": false
      }
    ],
    "effects": [
      {
        "type": "distortion",
        "enabled": true,
        "params": {
          "type": "hard_clip",
          "drive": 12.0,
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
