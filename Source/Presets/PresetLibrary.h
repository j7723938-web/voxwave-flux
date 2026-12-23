#pragma once

#include "PresetMeta.h"
#include "json/json.h"

using json = nlohmann::json;

class FluxProcessor;

namespace flux
{
/** One entry of the preset browser. */
struct PresetEntry
{
    juce::String name, category, author;
    bool factory = false;
    int factoryIndex = -1;        // index into the embedded factory presets
    juce::File file;              // user / imported presets
};

/** A preset file decoded into a Vital-format engine state plus Flux metadata. */
struct LoadedPreset
{
    json state;
    PresetMeta meta;
    juce::StringArray importLog;  // what an importer could not map
};

/** Preset formats:
      .flux   Flux 2: { "format": "VoxWave Flux", "format_version", "flux": {metadata}, "vital": {engine state} }
              Flux 1 files (own JSON layout) are converted on load.
      .vital  loaded natively by the engine (the engine state is the file).
      .fxp    Serum 1 presets, converted to an engine state (best effort).

    Factory presets are embedded; user presets live in
      macOS:   ~/Library/Application Support/VoxWave/Flux/Presets
      Windows: %APPDATA%\VoxWave\Flux\Presets  (sub folders = categories) */
namespace PresetLibrary
{
    constexpr auto formatVersion = "2.0.0";

    juce::File userDirectory();
    const juce::StringArray& categories();     // Bass, Lead, Pad, Pluck, Keys, FX, Arp

    const std::vector<PresetEntry>& factoryPresets();
    std::vector<PresetEntry> scanUserPresets();
    std::vector<PresetEntry> allPresets();

    bool readFile (const juce::File&, LoadedPreset&, juce::String& error);
    bool readFluxText (const juce::String& text, LoadedPreset&, juce::String& error);
    bool readEntry (const PresetEntry&, LoadedPreset&, juce::String& error);
    bool loadEntry (FluxProcessor&, const PresetEntry&, juce::String& error);

    juce::String toFluxText (const json& state, const PresetMeta&);
    bool writeFluxFile (const juce::File&, const json& state, const PresetMeta&);

    /** Reads only the metadata, without decoding the sound (browser). */
    PresetMeta readMeta (const juce::String& text);

    juce::String wildcard();   // "*.flux;*.vital;*.fxp"

    /** Serum's data folder (Tables/, Noises/) used when importing .fxp presets:
        the folder chosen by the user, else the usual install location. */
    juce::File serumDataFolder();
    void setSerumDataFolder (const juce::File&);
}
}
