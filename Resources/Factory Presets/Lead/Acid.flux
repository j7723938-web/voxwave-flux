{
  "flux_version": "1.0.0",
  "preset_name": "Acid",
  "author": "VoxWave",
  "category": "Lead",
  "tags": [
    "acid",
    "303",
    "squelch"
  ],
  "description": "Resonant ladder squelch with slides.",
  "macros": {
    "macro1": {
      "name": "Cutoff",
      "value": 0.0
    },
    "macro2": {
      "name": "Resonance",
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
      "wavetable_factory": true
    },
    "filter_a": {
      "type": "ladder_lp_24",
      "cutoff": 400.0,
      "resonance": 0.8,
      "drive": 0.4
    },
    "voicing": {
      "voice_mode": "legato",
      "glide": 0.08,
      "glide_mode": "legato_only"
    },
    "envelopes": [
      {
        "attack": 0.002,
        "decay": 0.3,
        "sustain": 0.7,
        "release": 0.1
      },
      {
        "attack": 0.0,
        "decay": 0.18,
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
        "amount": 0.5,
        "bipolar": false
      },
      {
        "source": "macro_1",
        "target": "filter_a_cutoff",
        "amount": 0.4,
        "bipolar": false
      },
      {
        "source": "macro_2",
        "target": "filter_a_resonance",
        "amount": 0.2,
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
        "enabled": true,
        "params": {
          "division": "1_8_d",
          "mix": 0.15,
          "feedback": 0.3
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
