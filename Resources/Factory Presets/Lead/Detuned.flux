{
  "flux_version": "1.0.0",
  "preset_name": "Detuned",
  "author": "VoxWave",
  "category": "Lead",
  "tags": [
    "lead",
    "vibrato",
    "analog"
  ],
  "description": "Saw and square slightly apart, delayed vibrato.",
  "macros": {
    "macro1": {
      "name": "Vibrato",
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
      "wavetable_name": "Analog Saw",
      "wavetable_factory": true,
      "unison_voices": 3,
      "unison_detune": 18.0
    },
    "osc_b": {
      "on": true,
      "wavetable_name": "Analog Square",
      "wavetable_factory": true,
      "fine": 14.0,
      "level": 0.55
    },
    "filter_a": {
      "type": "lowpass_24",
      "cutoff": 3500.0,
      "resonance": 0.2
    },
    "voicing": {
      "glide": 0.05
    },
    "envelopes": [
      {},
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "sine",
        "sync": "free",
        "rate": 5.5,
        "delay": 0.4,
        "fade": 0.5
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
        "target": "tune",
        "amount": 0.006,
        "bipolar": true
      },
      {
        "source": "macro_1",
        "target": "tune",
        "amount": 0.01,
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
        "enabled": false,
        "params": {}
      },
      {
        "type": "reverb",
        "enabled": true,
        "params": {
          "mix": 0.18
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
