{
  "flux_version": "1.0.0",
  "preset_name": "Classic Arp",
  "author": "VoxWave",
  "category": "Arp",
  "tags": [
    "arp",
    "sequence"
  ],
  "description": "Short, punchy notes for arpeggiators.",
  "macros": {
    "macro1": {
      "name": "Cutoff",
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
      "wavetable_name": "Analog Square",
      "wavetable_factory": true
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Saw",
      "wavetable_factory": true,
      "fine": 7.0,
      "level": 0.5
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 1200.0,
      "resonance": 0.35
    },
    "envelopes": [
      {
        "attack": 0.002,
        "decay": 0.25,
        "sustain": 0.2,
        "release": 0.15
      },
      {
        "attack": 0.0,
        "decay": 0.15,
        "sustain": 0.0,
        "release": 0.1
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
        "target": "filter_a_cutoff",
        "amount": 0.45,
        "bipolar": false
      },
      {
        "source": "macro_1",
        "target": "filter_a_cutoff",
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
          "division": "1_8_d",
          "mix": 0.3,
          "feedback": 0.45
        }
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
