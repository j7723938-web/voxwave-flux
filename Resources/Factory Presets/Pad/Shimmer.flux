{
  "flux_version": "1.0.0",
  "preset_name": "Shimmer",
  "author": "VoxWave",
  "category": "Pad",
  "tags": [
    "pad",
    "shimmer",
    "airy"
  ],
  "description": "Octave-up shimmer with a huge reverb.",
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
      "wavetable_name": "Additive Sweep",
      "wavetable_factory": true,
      "wt_position": 0.7,
      "octave": 1,
      "unison_voices": 4,
      "spectral_mode": "shepard_tone",
      "spectral_amount": 0.3
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Sine",
      "wavetable_factory": true,
      "octave": 2,
      "level": 0.3
    },
    "filter_a": {
      "type": "highpass_12",
      "cutoff": 250.0
    },
    "master": {
      "volume": -9.0
    },
    "envelopes": [
      {
        "attack": 1.5,
        "decay": 1.0,
        "sustain": 0.9,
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
        "rate": 0.1,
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
        "target": "osc_a_spectral_amount",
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
          "mode": "ping_pong",
          "division": "1_4_d",
          "mix": 0.3,
          "feedback": 0.55
        }
      },
      {
        "type": "reverb",
        "enabled": true,
        "params": {
          "mix": 0.55,
          "size": 1.0,
          "decay": 9.0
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
