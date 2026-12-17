# VoxWave Flux

Wavetable synthesizer plugin (VST3 / AU) in the VoxWave family. Version 2 runs on the
open-source **Vital synthesis engine** (GPLv3) and has a shader-based **Liquid Glass**
interface shared with VoxWave Glue and VoxWave Master. Accent `#FF2D55`, dark mode by
default, light mode as an option.

## What's new in 2.0

- **Engine**: the DSP of the open-source Vital synthesizer, compiled in unchanged
  (see [third_party/vital/PATCHES.md](third_party/vital/PATCHES.md)). `.vital` presets
  are loaded by the engine's own state loader, with no parameter mapping in between,
  so they sound the same as in Vital.
- **Interface**: Liquid Glass (real-time refraction, chromatic dispersion, specular
  highlights, depth shadows) rendered on the GPU with OpenGL; the knobs, panels,
  buttons and menus are glass.
- **Layout**: three oscillator panels, a large central wavetable display, two filters
  with a response curve, a draggable DAHDSR envelope, an LFO shape editor, a modulation
  matrix table and a collapsible effects rack; the preset menu is sorted by category.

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
  - Serum `.fxp`: converted into an engine state (best effort; the mapping follows
    the published Serum format notes and btesser/serum2vital). What could not be
    converted is listed behind the `!` button.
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
```

## Licence

**GPLv3** (see [LICENSE](LICENSE)), because Flux contains the Vital engine, which is
GPLv3. The other VoxWave plugins stay MIT. "Vital" is a trademark of its owner; this
project is not affiliated with or endorsed by Vital Audio.
