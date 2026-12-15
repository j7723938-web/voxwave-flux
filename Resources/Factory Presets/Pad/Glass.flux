{
  "flux_version": "1.0.0",
  "preset_name": "Glass",
  "author": "VoxWave",
  "category": "Pad",
  "tags": [
    "glass",
    "bell",
    "bright"
  ],
  "description": "Bell partials with a soft swell.",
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
      "wavetable_name": "Bell Partials",
      "wavetable_factory": true,
      "wt_position": 0.6,
      "unison_voices": 2,
      "unison_detune": 8.0
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Sine",
      "wavetable_factory": true,
      "octave": 2,
      "level": 0.35
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 7000.0
    },
    "envelopes": [
      {
        "attack": 0.6,
        "decay": 2.0,
        "sustain": 0.6,
        "release": 3.0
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
    "mod_matrix": [],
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
          "division": "1_4",
          "mix": 0.2,
          "feedback": 0.4
        }
      },
      {
        "type": "reverb",
        "enabled": true,
        "params": {
          "mix": 0.4,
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
