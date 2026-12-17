#pragma once

#include "FluxPreset.h"
#include "PresetLibrary.h"

namespace flux
{
/** Converts a Flux 1 Patch (what the Flux 1 .flux reader and the Serum .fxp
    importer produce) into a Vital-format engine state.

    Values are translated into the engine's own units (cutoff in MIDI notes,
    envelope times on its quartic scale, LFO rates as log2 Hz, ...). Wavetables
    become "Wave Source" keyframes. Anything without an engine equivalent
    (sub oscillator, limiter, single-band compressor) is listed in `log`. */
namespace VitalConvert
{
    json fromPatch (const Patch&, juce::StringArray& log, int maxKeyframes = 64);

    /** Encodes frames (2048 samples each) as a Vital wavetable JSON. The engine
        interpolates between keyframes, so long tables are stored as at most
        maxKeyframes evenly spaced frames (one frame is 11 kB of base64). */
    json wavetableJson (const WavetableData&, int maxKeyframes = 64);
}
}
