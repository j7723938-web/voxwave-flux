{
  "flux_version": "1.0.0",
  "preset_name": "Synth Keys",
  "author": "VoxWave",
  "category": "Keys",
  "tags": [
    "keys",
    "pwm",
    "juno"
  ],
  "description": "PWM keys with a gentle filter envelope.",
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
      "wavetable_name": "Juno Pulse",
      "wavetable_factory": true,
      "wt_position": 0.4
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Saw",
      "wavetable_factory": true,
      "fine": -8.0,
      "level": 0.4
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 2500.0,
      "resonance": 0.2
    },
    "envelopes": [
      {
        "attack": 0.005,
        "decay": 0.8,
        "sustain": 0.6,
        "release": 0.4
      },
      {
        "attack": 0.0,
        "decay": 0.4,
        "sustain": 0.2,
        "release": 0.3
      },
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "sine",
        "sync": "free",
        "rate": 0.5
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
        "target": "osc_a_wt_position",
        "amount": 0.3,
        "bipolar": true
      },
      {
        "source": "env_2",
        "target": "filter_a_cutoff",
        "amount": 0.2,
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
        "enabled": true,
        "params": {
          "mix": 0.4
        }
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
