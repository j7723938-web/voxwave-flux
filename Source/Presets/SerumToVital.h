#pragma once

#include "PresetMeta.h"
#include "json/json.h"

using json = nlohmann::json;

namespace flux
{
/** Serum 1 presets (.fxp) translated directly into an engine (Vital format)
    state.

    This is a C++ port of serum2vital by btesser (https://github.com/btesser/serum2vital,
    GPLv3, commit b67d9d3): the .fxp reader (serum1.py), the parameter mapping
    (mapping.py), the filter table (filter_map.py), the effect laws
    (fx_common.py), Serum's display tables (serum_tables.py, serum_params.py)
    and the wavetable / LFO conversion (wavetables.py). Every unit curve and
    calibration constant comes from that project, which measured them against
    the Serum plugin. The result is an approximation, not a bit-exact copy.

    Import notes are written with a prefix:
      "approx: ..."                   approximated (Vital has something similar)
      "impossible: ..."               nothing in the engine can stand in for it
      "missing-table:<osc>:<ref>"     wavetable not found (osc 0..2); a sine plays
      "missing-sample:<ref>"          noise sample not found; white noise plays

    Serum's own tables and noise samples are read from Serum's data folder
    ("Serum Presets") if it exists; nothing is copied into Flux. */
namespace SerumToVital
{
    struct Result
    {
        json state;                 // full preset document (like a .vital file)
        PresetMeta meta;
        juce::StringArray notes;
        json settingsOnly;          // the scalar settings that were set (tests)
        json modulations;           // [{source, destination}] that were added (tests)
    };

    /** Serum's data folder (Tables/, Noises/) if one of the usual places exists. */
    juce::File findDataFolder();

    bool convertFile (const juce::File&, const juce::File& dataFolder, Result&, juce::String& error);
    bool convertData (const void* data, size_t size, const juce::String& fileName, const juce::File& dataFolder,
                      Result&, juce::String& error);

    /** A Serum wavetable WAV (frame size from its "clm " chunk) as an engine wavetable. */
    bool wavetableFromFile (const juce::File&, json& out, juce::String& error);
    /** A noise / sample WAV as the engine's sample object (up to 4 s, 16 bit). */
    bool sampleFromFile (const juce::File&, json& out, juce::String& error);
}
}
