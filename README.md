# VoxWave Flux

Wavetable synthesizer plugin (VST3 / AU) in the VoxWave family. Version 2 runs on the
open-source **Vital synthesis engine** (GPLv3). The interface follows the VoxWave 808
Enhancer: light and dark mode, accent `#FF2D55`, no OpenGL.

| Dark | Light |
|---|---|
| ![Synth page, dark](docs/screenshot-synth-dark.png) | ![Synth page, light](docs/screenshot-synth-light.png) |
| ![Effects page, dark](docs/screenshot-effects-dark.png) | ![Effects page, light](docs/screenshot-effects-light.png) |
| ![Matrix page, dark](docs/screenshot-matrix-dark.png) | ![Matrix page, light](docs/screenshot-matrix-light.png) |
| ![Wave editor, dark](docs/screenshot-wave-editor-dark.png) | ![Wave editor, light](docs/screenshot-wave-editor-light.png) |

## What's new in 2.1

- **New interface** in the style of the 808 Enhancer: header with the SYNTH / EFFECTS /
  MATRIX pages, the logo in the middle and the preset controls on the right; big domed
  knobs with the value inside the cap; a footer with macros, glide, voices, volume and
  the output meter on every page. Window 1120 x 720, resizable.
- **Wave editor** (EDIT on the wavetable panel, or double-click the display): edit the
  table with points like in Vital. Drag points, drag a line to bend it, double-click to
  add or remove a point, rectangle selection, pencil, X/Y grid (Alt = no snapping),
  start shapes, flip, normalize, randomize, keyframes along the table, undo / redo,
  CANCEL and DONE. Changes are heard while you drag. Sample tables stay as they are
  until you press CONVERT TO POINTS (the original stays in grey behind the points).
- **Drag modulation**: drag an ENV or LFO number, a macro handle or a source chip onto
  any knob. Targets light up while you drag; hovering a page tab switches to it. A thin
  ring around the knob shows the amount (drag the ring to change it) and a dot shows the
  live value. Right-click a knob for the modulation menu. Everything shows up in the
  MATRIX page and is undoable.
- **EFFECTS page**: the 9 effects in chain order (drag to reorder), the selected effect
  large with an EQ / filter / distortion display.
- **MATRIX page**: every routing with source, destination (grouped menus), amount,
  bipolar, bypass and remove.
- **Serum import** rewritten as a C++ port of
  [serum2vital](https://github.com/btesser/serum2vital) (see below). Missing wavetables
  are listed with a CHOOSE button.
- **Faster**: background, panels and curves are drawn once into cached images; only
  changed controls repaint; the preset list is scanned in the background.
- Fixed: the status line showed `-2147483648 voices` with no note playing.

Existing projects and presets sound as before: parameter IDs, their order, plugin codes,
bundle IDs and the `.flux` format are unchanged, and the engine code is untouched.

## Features

- **3 wavetable oscillators** with unison (up to 16 voices), spectral morphs and
  waveform warps, plus a sample / noise oscillator.
- **2 filters**: analog, dirty, ladder, digital, diode, formant, comb and phaser
  models, serial or parallel; a filter effect in the rack.
- **Modulation**: 6 envelopes, 8 LFOs with editable shapes, 4 random sources,
  4 macros, velocity, note, aftertouch, wheels, MPE; up to 64 routings.
- **Effects**: chorus, compressor, delay, distortion, EQ, filter, flanger, phaser,
  reverb.
- **Presets**
  - `.flux` (native): the complete engine state plus metadata (`preset_name`,
    `author`, `category`, `tags`, `description`).
  - `.vital`: loaded natively.
  - Serum 1 `.fxp`: translated directly into an engine state by a C++ port of
    [serum2vital](https://github.com/btesser/serum2vital) by btesser (GPLv3, commit
    `b67d9d3`): its .fxp reader, parameter mapping, filter table, effect laws and the
    unit curves it measured from Serum. The result is an approximation, not a copy:
    what was approximated and what is not possible is listed behind the `!` button.
    Serum's own wavetables and noise samples are read from Serum's data folder if it
    is installed (`Documents/Xfer/Serum Presets`, or a folder you choose); nothing is
    copied into Flux. Serum 2 `.SerumPreset` files are not supported yet.
  - Flux 1 `.flux` files are converted on load.
- **Factory presets**: 30 sounds, designed with `tools/make_factory_presets.py` and
  converted to the engine format with `VoxWaveFluxTests --convert <in> <out>`.
- **Wavetables**: 52 built-in tables (generated in code, no sample data shipped),
  or load any `.wav` / `.aif` / `.flac` (drag it onto the window).

User presets live in `~/Library/Application Support/VoxWave/Flux/Presets`
(Windows: `%APPDATA%\VoxWave\Flux\Presets`); sub folders are categories. `.vital` and
`.fxp` files placed there appear in the preset menu too. Flux never reads or writes a
Vital installation's folders and makes no network connections.

## Threading

`processBlock` takes no locks: engine controls are single values written by the UI or
host, modulation routing changes go through a lock-free queue. Loading a whole preset
(or a wavetable) pauses the audio callback for the duration of the swap, exactly as in
Vital.

## Building

Requires CMake 3.22+ and a C++17 compiler. Minimum systems: macOS 10.15 (Intel and
Apple Silicon), Windows 10 64-bit.

```sh
git clone --recursive https://github.com/j7723938-web/voxwave-flux.git
cd voxwave-flux
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Artefacts: `build/VoxWaveFlux_artefacts/Release/VST3/VoxWave Flux.vst3` and
(macOS) `.../AU/VoxWave Flux.component`.

Tests:

```sh
cmake -B build -DVOXWAVE_BUILD_TESTS=ON
cmake --build build --target VoxWaveFluxTests
build/VoxWaveFluxTests_artefacts/Release/VoxWaveFluxTests                 # core checks
build/VoxWaveFluxTests_artefacts/Release/VoxWaveFluxTests --vital <folder> # every .vital below the folder
build/VoxWaveFluxTests_artefacts/Release/VoxWaveFluxTests --serum <folder> # every .fxp below the folder
build/VoxWaveFluxTests_artefacts/Release/VoxWaveFluxTests --bench [preset] # CPU load
build/VoxWaveFluxTests_artefacts/Release/VoxWaveFluxTests --ui-bench       # editor paint times
build/VoxWaveFluxTests_artefacts/Release/VoxWaveFluxTests --snapshot <dir> # screenshots
```

The core checks include: factory presets render with the level and spectrum stored
from 2.0.1 (`Tests/reference-2.0.1.json`), wave editor save / load / undo, point edits
and routing changes while notes play, modulation connect / amount / remove / undo, and
the voice count.

## Licence

**GPLv3** (see [LICENSE](LICENSE)), because Flux contains the Vital engine, which is
GPLv3. The Serum import (`Source/Presets/SerumToVital.cpp`, `SerumParams.h`) is a port
of serum2vital by btesser, also GPLv3. The other VoxWave plugins stay MIT. "Vital" is a trademark of its owner; this
project is not affiliated with or endorsed by Vital Audio.
