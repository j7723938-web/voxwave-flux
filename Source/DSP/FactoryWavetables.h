#pragma once

#include "WavetableData.h"

namespace flux
{
struct FactoryWavetableInfo
{
    juce::String name, category;
};

/** The built-in wavetables. They are generated in code on first use (no binary
    resources), so the plugin stays small. */
const std::vector<FactoryWavetableInfo>& factoryWavetables();
juce::StringArray factoryWavetableCategories();

/** Generates (or returns the cached) table. index into factoryWavetables(). */
WavetableData::Ptr createFactoryWavetable (int index);

/** Lookup by name (case-insensitive). nullptr if there is no such factory table. */
WavetableData::Ptr findFactoryWavetable (const juce::String& name);
int findFactoryWavetableIndex (const juce::String& name);

/** Best-effort match of a foreign table name (e.g. Serum "Analog/PWM Reso.wav")
    to a similar factory table. Never returns nullptr. */
WavetableData::Ptr closestFactoryWavetable (const juce::String& foreignName);

WavetableData::Ptr defaultWavetable();
}
