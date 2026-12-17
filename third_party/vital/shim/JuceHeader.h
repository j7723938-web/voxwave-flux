// VoxWave Flux: stand-in for the Projucer-generated JuceHeader.h that Vital's
// sources include. Vital's synthesis engine only needs the non-GUI modules.
#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

using namespace juce;

namespace ProjectInfo
{
    // Vital's preset loader compares preset versions against this. 1.5.5 is the
    // latest public Vital release, so presets saved by it are accepted; the
    // per-feature upgrade steps of older presets still run by their own versions.
    const char* const projectName   = "VoxWaveFlux";
    const char* const companyName   = "VoxWave";
    const char* const versionString = "1.5.5";
    const int         versionNumber = 0x10505;
}
