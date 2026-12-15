#pragma once

#include "FluxPreset.h"

namespace flux
{
/** Reads Xfer Serum 1 presets (.fxp: "CcnK" / "FPCh" / "XfsX" + zlib chunk) into a Patch.

    Only the file format is read. Layout knowledge comes from public reverse-engineering
    notes (0xdevalias' gist, btesser/serum2vital docs) and was checked against real
    presets. The goal is "sounds as close as possible", not a bit-exact conversion:
    filter types, warp modes and FX are mapped best-effort and logged in importLog.

    Wavetables: user tables embedded in the preset (second zlib stream: N * 2048 floats)
    are imported into OSC A; factory table names are matched to similar Flux tables. */
namespace SerumPresetLoader
{
    bool load (const juce::File&, Patch&, juce::String& error);
    bool fromData (const void* data, size_t size, Patch&, juce::String& error);
}
}
