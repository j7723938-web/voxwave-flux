{
  "flux_version": "1.0.0",
  "preset_name": "Sweep",
  "author": "VoxWave",
  "category": "FX",
  "tags": [
    "sweep",
    "noise",
    "transition"
  ],
  "description": "Band-passed noise swept by a one-shot LFO.",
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
      "on": false
    },
    "noise": {
      "on": true,
      "type": "pink",
      "level": 0.8
    },
    "filter_a": {
      "type": "bandpass_24",
      "cutoff": 1000.0,
      "resonance": 0.6
    },
    "envelopes": [
      {
        "attack": 0.5,
        "decay": 0.1,
        "sustain": 1.0,
        "release": 3.0
      },
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "triangle",
        "sync": "free",
        "rate": 0.25,
        "mode": "envelope"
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
        "target": "filter_a_cutoff",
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
        "enabled": true,
        "params": {
          "mix": 0.4
        }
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
          "mix": 0.4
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
