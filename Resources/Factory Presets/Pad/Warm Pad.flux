{
  "flux_version": "1.0.0",
  "preset_name": "Warm Pad",
  "author": "VoxWave",
  "category": "Pad",
  "tags": [
    "pad",
    "warm",
    "analog"
  ],
  "description": "Slow, warm and wide.",
  "macros": {
    "macro1": {
      "name": "Brightness",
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
      "wavetable_name": "Warm Saw",
      "wavetable_factory": true,
      "wt_position": 0.4,
      "unison_voices": 6,
      "unison_detune": 20.0,
      "unison_spread": 1.0
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Analog Square",
      "wavetable_factory": true,
      "octave": -1,
      "level": 0.4,
      "unison_voices": 3
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 1800.0,
      "resonance": 0.15
    },
    "master": {
      "volume": -9.0
    },
    "envelopes": [
      {
        "attack": 1.2,
        "decay": 1.0,
        "sustain": 0.85,
        "release": 2.5
      },
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "sine",
        "sync": "free",
        "rate": 0.15,
        "mode": "free_run"
      },
      {
        "shape": "sine",
        "sync": "free",
        "rate": 0.07,
        "mode": "free_run"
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
        "target": "filter_a_cutoff",
        "amount": 0.1,
        "bipolar": true
      },
      {
        "source": "lfo_2",
        "target": "osc_a_wt_position",
        "amount": 0.3,
        "bipolar": true
      },
      {
        "source": "macro_1",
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
        "enabled": true,
        "params": {
          "mix": 0.4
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
          "mix": 0.35,
          "size": 0.8,
          "decay": 5.0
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
