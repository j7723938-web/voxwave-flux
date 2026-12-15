#pragma once

#include "FluxPreset.h"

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

/** Factory presets (embedded in the binary) plus user presets on disk:
      macOS:   ~/Library/Application Support/VoxWave/Flux/Presets
      Windows: %APPDATA%\VoxWave\Flux\Presets
    User folders may also contain .vital and .fxp files; they are imported on load. */
namespace PresetLibrary
{
    juce::File userDirectory();
    const juce::StringArray& categories();     // Bass, Lead, Pad, Pluck, Keys, FX, Arp

    const std::vector<PresetEntry>& factoryPresets();
    std::vector<PresetEntry> scanUserPresets();
    std::vector<PresetEntry> allPresets();

    bool load (const PresetEntry&, Patch&, juce::String& error);

    /** Loads .flux, .vital or .fxp by extension (falls back to sniffing the content). */
    bool loadFile (const juce::File&, Patch&, juce::String& error);

    juce::String wildcard();   // "*.flux;*.vital;*.fxp"
}
}
