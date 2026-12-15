#pragma once

#include "../Params.h"
#include "../DSP/WavetableData.h"
#include "../DSP/NoiseEngine.h"
#include "../DSP/ModulationMatrix.h"
#include "../DSP/LFOEngine.h"
#include "../DSP/EffectsChain.h"

namespace flux
{
/** A complete synth state independent of the processor: what presets, importers and
    the plugin state all convert to and from. */
struct Patch
{
    std::vector<float> values;                         // real values, Registry order
    std::array<WavetableData::Ptr, numOscs> tables;
    SampleData::Ptr sample;
    std::vector<ModRouting> mods;
    std::array<LfoShapeData, numLfos> lfoShapes;
    EffectsChain::Order fxOrder = EffectsChain::defaultOrder();

    juce::String name = "Init", author, category, description;
    juce::StringArray tags;
    std::array<juce::String, numMacros> macroNames { "Macro 1", "Macro 2", "Macro 3", "Macro 4" };

    juce::StringArray importLog;                       // what an importer could not map

    /** All defaults, Basic Shapes in every oscillator. */
    static Patch init();

    float get (const juce::String& id) const;
    void set (const juce::String& id, float value);   // clamps, ignores unknown IDs
    void set (int index, float value);
};

/** The .flux preset format (JSON). */
namespace FluxPreset
{
    constexpr auto fileExtension = ".flux";
    constexpr auto formatVersion = "1.0.0";

    juce::var toJson (const Patch&, bool compactFactoryTables = true);
    bool fromJson (const juce::var&, Patch&, juce::String& error);

    juce::String toString (const Patch&);
    bool fromString (const juce::String&, Patch&, juce::String& error);

    bool save (const Patch&, const juce::File&);
    bool load (const juce::File&, Patch&, juce::String& error);

    /** Reads only name / author / category / tags, for the browser. */
    struct Info { juce::String name, author, category; juce::StringArray tags; };
    Info readInfo (const juce::String& json);
}
}
