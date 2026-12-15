{
  "flux_version": "1.0.0",
  "preset_name": "808",
  "author": "VoxWave",
  "category": "Bass",
  "tags": [
    "808",
    "trap",
    "hiphop"
  ],
  "description": "Long 808 with pitch drop and tube drive.",
  "macros": {
    "macro1": {
      "name": "Distortion",
      "value": 0.0
    },
    "macro2": {
      "name": "Decay",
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
      "octave": -1,
      "level": 0.85,
      "random_phase": 0.0,
      "phase": 0.25
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 3000.0
    },
    "voicing": {
      "voice_mode": "mono",
      "glide": 0.06
    },
    "envelopes": [
      {
        "attack": 0.001,
        "decay": 2.5,
        "sustain": 0.0,
        "release": 0.4,
        "decay_curve": 0.6
      },
      {
        "attack": 0.0,
        "decay": 0.08,
        "sustain": 0.0,
        "release": 0.05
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
        "target": "tune",
        "amount": 0.25,
        "bipolar": false
      },
      {
        "source": "macro_1",
        "target": "fx_distortion_mix",
        "amount": 0.4,
        "bipolar": false
      },
      {
        "source": "macro_2",
        "target": "env_1_decay",
        "amount": 0.3,
        "bipolar": false
      }
    ],
    "effects": [
      {
        "type": "distortion",
        "enabled": true,
        "params": {
          "type": "tube",
          "drive": 14.0,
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
