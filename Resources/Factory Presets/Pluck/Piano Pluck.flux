{
  "flux_version": "1.0.0",
  "preset_name": "Piano Pluck",
  "author": "VoxWave",
  "category": "Pluck",
  "tags": [
    "piano",
    "keys",
    "pluck"
  ],
  "description": "Piano-like pluck: velocity opens the filter.",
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
      "wavetable_name": "Saw",
      "wavetable_factory": true,
      "level": 0.6
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Triangle",
      "wavetable_factory": true,
      "octave": 1,
      "level": 0.5
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 600.0,
      "resonance": 0.05,
      "keytrack": 0.6
    },
    "voicing": {
      "velocity_sensitivity": 0.8
    },
    "envelopes": [
      {
        "attack": 0.002,
        "decay": 2.2,
        "sustain": 0.0,
        "release": 0.5,
        "decay_curve": 0.7
      },
      {
        "attack": 0.0,
        "decay": 0.6,
        "sustain": 0.05,
        "release": 0.4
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
      },
      {
        "source": "velocity",
        "target": "filter_a_cutoff",
        "amount": 0.2,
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
          "mix": 0.2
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
