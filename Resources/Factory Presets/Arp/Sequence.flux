{
  "flux_version": "1.0.0",
  "preset_name": "Sequence",
  "author": "VoxWave",
  "category": "Arp",
  "tags": [
    "sequence",
    "random",
    "chip"
  ],
  "description": "Random steps move the table and the filter.",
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
      "wavetable_name": "Chiptune",
      "wavetable_factory": true,
      "wt_position": 0.3
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 1500.0,
      "resonance": 0.3
    },
    "envelopes": [
      {
        "attack": 0.002,
        "decay": 0.2,
        "sustain": 0.1,
        "release": 0.1
      },
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "s_and_h",
        "sync": "tempo",
        "division": "1_16",
        "mode": "free_run"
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
        "target": "filter_a_cutoff",
        "amount": 0.35,
        "bipolar": true
      },
      {
        "source": "lfo_1",
        "target": "osc_a_wt_position",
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
          "mix": 0.25,
          "feedback": 0.4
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
