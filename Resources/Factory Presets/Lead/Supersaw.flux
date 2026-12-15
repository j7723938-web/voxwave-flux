{
  "flux_version": "1.0.0",
  "preset_name": "Supersaw",
  "author": "VoxWave",
  "category": "Lead",
  "tags": [
    "trance",
    "supersaw",
    "wide"
  ],
  "description": "Seven-voice supersaw with an octave layer.",
  "macros": {
    "macro1": {
      "name": "Width",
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
      "unison_voices": 7,
      "unison_detune": 30.0,
      "unison_blend": 0.7,
      "unison_spread": 0.9
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Saw",
      "wavetable_factory": true,
      "octave": 1,
      "unison_voices": 5,
      "unison_detune": 20.0,
      "level": 0.45
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 9000.0,
      "resonance": 0.1
    },
    "master": {
      "volume": -10.0
    },
    "envelopes": [
      {
        "attack": 0.005,
        "decay": 0.5,
        "sustain": 0.8,
        "release": 0.35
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
        "target": "osc_a_unison_detune",
        "amount": 0.3,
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
          "division": "1_8_d",
          "mix": 0.2,
          "feedback": 0.35
        }
      },
      {
        "type": "reverb",
        "enabled": true,
        "params": {
          "mix": 0.2,
          "size": 0.6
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
