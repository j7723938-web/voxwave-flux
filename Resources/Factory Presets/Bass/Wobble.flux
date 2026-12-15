{
  "flux_version": "1.0.0",
  "preset_name": "Wobble",
  "author": "VoxWave",
  "category": "Bass",
  "tags": [
    "dubstep",
    "wobble",
    "lfo"
  ],
  "description": "Tempo-synced wobble; Macro 1 opens the filter.",
  "macros": {
    "macro1": {
      "name": "Filter",
      "value": 0.0
    },
    "macro2": {
      "name": "Wobble Speed",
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
      "wavetable_name": "Resonant Sweep",
      "wavetable_factory": true,
      "wt_position": 0.5,
      "octave": -1,
      "unison_voices": 3,
      "unison_detune": 15.0
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 300.0,
      "resonance": 0.55,
      "drive": 0.4
    },
    "voicing": {
      "voice_mode": "mono"
    },
    "envelopes": [
      {
        "attack": 0.003,
        "decay": 0.4,
        "sustain": 1.0,
        "release": 0.15
      },
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "sine",
        "sync": "tempo",
        "division": "1_8"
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
        "amount": 0.45,
        "bipolar": false
      },
      {
        "source": "lfo_1",
        "target": "osc_a_wt_position",
        "amount": 0.3,
        "bipolar": false
      },
      {
        "source": "macro_1",
        "target": "filter_a_cutoff",
        "amount": 0.3,
        "bipolar": false
      },
      {
        "source": "macro_2",
        "target": "lfo_1_rate",
        "amount": 0.4,
        "bipolar": false
      }
    ],
    "effects": [
      {
        "type": "distortion",
        "enabled": true,
        "params": {
          "type": "soft_clip",
          "drive": 10.0,
          "mix": 0.5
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
