{
  "flux_version": "1.0.0",
  "preset_name": "Sub Bass",
  "author": "VoxWave",
  "category": "Bass",
  "tags": [
    "sub",
    "clean",
    "mono"
  ],
  "description": "Pure sine sub with a touch of saturation.",
  "macros": {
    "macro1": {
      "name": "Drive",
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
      "wavetable_name": "Sine",
      "wavetable_factory": true,
      "level": 0.85,
      "octave": -1,
      "random_phase": 0.0
    },
    "sub": {
      "on": true,
      "shape": "sine",
      "octave": -1,
      "level": 0.35
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 1800.0,
      "resonance": 0.0
    },
    "voicing": {
      "voice_mode": "legato",
      "glide": 0.04,
      "glide_mode": "legato_only"
    },
    "envelopes": [
      {
        "attack": 0.003,
        "decay": 0.3,
        "sustain": 1.0,
        "release": 0.12
      },
      {},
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
        "source": "macro_1",
        "target": "fx_distortion_drive",
        "amount": 0.5,
        "bipolar": false
      }
    ],
    "effects": [
      {
        "type": "distortion",
        "enabled": true,
        "params": {
          "type": "soft_clip",
          "drive": 6.0,
          "mix": 0.35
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
