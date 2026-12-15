{
  "flux_version": "1.0.0",
  "preset_name": "Harp",
  "author": "VoxWave",
  "category": "Pluck",
  "tags": [
    "harp",
    "soft"
  ],
  "description": "Soft plucked strings.",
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
      "wavetable_name": "Triangle",
      "wavetable_factory": true
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Saw",
      "wavetable_factory": true,
      "octave": 1,
      "level": 0.3
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 1500.0,
      "keytrack": 0.5
    },
    "envelopes": [
      {
        "attack": 0.002,
        "decay": 1.8,
        "sustain": 0.0,
        "release": 1.2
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
        "target": "filter_a_cutoff",
        "amount": 0.35,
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
          "mix": 0.15,
          "feedback": 0.3
        }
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
