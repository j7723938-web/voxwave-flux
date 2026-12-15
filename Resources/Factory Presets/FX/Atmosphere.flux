{
  "flux_version": "1.0.0",
  "preset_name": "Atmosphere",
  "author": "VoxWave",
  "category": "FX",
  "tags": [
    "atmosphere",
    "texture",
    "crackle"
  ],
  "description": "Breathing choir texture with vinyl crackle.",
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
      "wavetable_name": "Breath",
      "wavetable_factory": true,
      "wt_position": 0.5,
      "unison_voices": 4,
      "unison_detune": 15.0
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Choir Ah",
      "wavetable_factory": true,
      "level": 0.5
    },
    "noise": {
      "on": true,
      "type": "crackle",
      "level": 0.25,
      "color": 0.3
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 3000.0
    },
    "master": {
      "volume": -8.0
    },
    "envelopes": [
      {
        "attack": 2.5,
        "decay": 1.0,
        "sustain": 1.0,
        "release": 6.0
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
      {
        "style": "perlin",
        "rate": 0.1
      },
      {}
    ],
    "mod_matrix": [
      {
        "source": "random_1",
        "target": "osc_a_wt_position",
        "amount": 0.6,
        "bipolar": true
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
          "mix": 0.25,
          "feedback": 0.5
        }
      },
      {
        "type": "reverb",
        "enabled": true,
        "params": {
          "mix": 0.6,
          "size": 1.0,
          "decay": 14.0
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
