{
  "flux_version": "1.0.0",
  "preset_name": "Evolving",
  "author": "VoxWave",
  "category": "Pad",
  "tags": [
    "evolving",
    "motion"
  ],
  "description": "Two tables scanned by slow LFOs.",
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
      "wavetable_name": "Formant Sweep",
      "wavetable_factory": true,
      "unison_voices": 3
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Spectral Peaks",
      "wavetable_factory": true,
      "level": 0.5,
      "spectral_mode": "smear",
      "spectral_amount": 0.4
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 4000.0
    },
    "master": {
      "volume": -8.0
    },
    "envelopes": [
      {
        "attack": 2.0,
        "decay": 1.0,
        "sustain": 1.0,
        "release": 4.0
      },
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "triangle",
        "sync": "free",
        "rate": 0.08,
        "mode": "free_run"
      },
      {
        "shape": "sine",
        "sync": "free",
        "rate": 0.05,
        "mode": "free_run",
        "stereo": 0.25
      },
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
        "target": "osc_a_wt_position",
        "amount": 0.9,
        "bipolar": false
      },
      {
        "source": "lfo_2",
        "target": "osc_b_wt_position",
        "amount": 0.8,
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
          "mix": 0.3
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
          "mix": 0.4,
          "decay": 6.0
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
