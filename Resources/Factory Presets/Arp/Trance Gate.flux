{
  "flux_version": "1.0.0",
  "preset_name": "Trance Gate",
  "author": "VoxWave",
  "category": "Arp",
  "tags": [
    "gate",
    "trance",
    "rhythm"
  ],
  "description": "Hold a chord: a one-bar gate pattern.",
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
      "wavetable_name": "Saw",
      "wavetable_factory": true,
      "unison_voices": 5,
      "unison_detune": 22.0
    },
    "filter_a": {
      "type": "lowpass_12",
      "cutoff": 6000.0
    },
    "master": {
      "volume": -8.0
    },
    "envelopes": [
      {
        "attack": 0.01,
        "decay": 0.5,
        "sustain": 1.0,
        "release": 0.4
      },
      {},
      {},
      {}
    ],
    "lfos": [
      {
        "shape": "custom",
        "sync": "tempo",
        "division": "1_1",
        "mode": "free_run",
        "points": [
          [
            0.0,
            0.0,
            0.0
          ],
          [
            0.045,
            0.0,
            0.0
          ],
          [
            0.047,
            1.0,
            0.0
          ],
          [
            0.0625,
            0.0,
            0.0
          ],
          [
            0.1075,
            0.0,
            0.0
          ],
          [
            0.1095,
            1.0,
            0.0
          ],
          [
            0.125,
            1.0,
            0.0
          ],
          [
            0.1875,
            0.0,
            0.0
          ],
          [
            0.23249999999999998,
            0.0,
            0.0
          ],
          [
            0.2345,
            1.0,
            0.0
          ],
          [
            0.25,
            0.0,
            0.0
          ],
          [
            0.295,
            0.0,
            0.0
          ],
          [
            0.297,
            1.0,
            0.0
          ],
          [
            0.3125,
            1.0,
            0.0
          ],
          [
            0.375,
            0.0,
            0.0
          ],
          [
            0.42,
            0.0,
            0.0
          ],
          [
            0.422,
            1.0,
            0.0
          ],
          [
            0.4375,
            0.0,
            0.0
          ],
          [
            0.4825,
            0.0,
            0.0
          ],
          [
            0.4845,
            1.0,
            0.0
          ],
          [
            0.5,
            0.0,
            0.0
          ],
          [
            0.545,
            0.0,
            0.0
          ],
          [
            0.547,
            1.0,
            0.0
          ],
          [
            0.5625,
            0.0,
            0.0
          ],
          [
            0.6075,
            0.0,
            0.0
          ],
          [
            0.6095,
            1.0,
            0.0
          ],
          [
            0.625,
            1.0,
            0.0
          ],
          [
            0.6875,
            0.0,
            0.0
          ],
          [
            0.7325,
            0.0,
            0.0
          ],
          [
            0.7345,
            1.0,
            0.0
          ],
          [
            0.75,
            1.0,
            0.0
          ],
          [
            0.8125,
            0.0,
            0.0
          ],
          [
            0.8575,
            0.0,
            0.0
          ],
          [
            0.8595,
            1.0,
            0.0
          ],
          [
            0.875,
            0.0,
            0.0
          ],
          [
            0.92,
            0.0,
            0.0
          ],
          [
            0.922,
            1.0,
            0.0
          ],
          [
            0.9375,
            1.0,
            0.0
          ],
          [
            1.0,
            1.0,
            0.0
          ]
        ]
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
        "target": "osc_a_level",
        "amount": -0.75,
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
          "division": "1_8_d",
          "mix": 0.2,
          "feedback": 0.3
        }
      },
      {
        "type": "reverb",
        "enabled": true,
        "params": {
          "mix": 0.25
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
