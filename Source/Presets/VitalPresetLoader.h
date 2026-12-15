#pragma once

#include "FluxPreset.h"

namespace flux
{
/** Reads Vital presets (.vital, a single JSON object) into a Patch.

    Only the file format is read; nothing of Vital's engine is used. Parameters are
    mapped to the closest VoxWave Flux equivalent; features without an equivalent
    (envelopes 5-6, LFOs 5-8, randoms 3-4, MPE sources, wavetable modifiers, ...)
    are skipped and listed in Patch::importLog. */
namespace VitalPresetLoader
{
    bool load (const juce::File&, Patch&, juce::String& error);
    bool fromJson (const juce::var& root, Patch&, juce::String& error);
}
}
