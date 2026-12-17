# Vendored Vital engine

Source: https://github.com/mtytel/vital (GPLv3), commit recorded in `UPSTREAM_COMMIT`.

VoxWave Flux uses the **headless DSP part only**: `src/common` (engine state, presets,
wavetable creator, modulation bank), `src/synthesis` (oscillators, filters, effects,
modulators) and `src/plugin/value_bridge.h`. The GUI, standalone app, authentication
and the effects-only plugin (`synthesis/effects_engine`) are not included. Third-party
code shipped with it: `third_party/json` (nlohmann/json, MIT) and
`third_party/concurrentqueue` (moodycamel, BSD).

Compiled with `HEADLESS=1 NO_AUTH=1` through the two unity files `src/common.cpp` and
`src/synthesis.cpp`. `shim/JuceHeader.h` stands in for the Projucer-generated header.

## Changes to upstream

1. `src/common/load_save.cpp`
   - `getDataDirectory()` returns `<user app data>/VoxWave/Flux/EngineData`
     instead of `~/Music/Vial` / `Documents/Vial`. The folder is never created, so the
     engine's startup checks, pack and skin code stay inactive and Flux never reads or
     writes the data folders of a Vital installation.
   - The engine's own config / favourites / skin files use the application name
     `FluxEngine` instead of `Vial`.
2. `src/common/synth_strings.h` copied from `src/interface/look_and_feel` (needed by
   `synth_parameters.cpp` for value names; unchanged).
3. `shim/JuceHeader.h` is new. `ProjectInfo::versionString` is `1.5.5` so presets saved
   by current Vital releases (1.5.x) load; the engine's preset upgrade code is unchanged.
4. `src/common/synth_parameters.cpp`: the parameters `view_spectrogram`, `view_2d` and
   the filter `style` lose their value-name tables. Their ranges (0..2, 0..9) are larger
   than the tables (2 and 5 names), and JUCE 8's Audio Unit wrapper reads every value
   name when the plugin opens, which read past the arrays and failed the AU open. The
   values themselves are unchanged; only the host shows numbers for them.

No DSP code was changed: a sound loaded from a `.vital` file runs through the same
code as in Vital.

The names "Vital", "Vital Audio", "Tytel" and "Matt Tytel" are trademarks of their
owner and are not used for the product. VoxWave Flux does not connect to any online
service and ships no presets or wavetables from Vital.
