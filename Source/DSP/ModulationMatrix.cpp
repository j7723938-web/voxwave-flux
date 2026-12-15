#include "ModulationMatrix.h"

namespace flux
{
const juce::StringArray& modSourceNames()
{
    static const juce::StringArray s { "ENV 1", "ENV 2", "ENV 3", "ENV 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4",
                                       "RND 1", "RND 2", "Velocity", "Note", "Aftertouch", "Mod Wheel", "Pitch Wheel",
                                       "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Note Random" };
    return s;
}

const juce::StringArray& modSourceKeys()
{
    static const juce::StringArray s { "env_1", "env_2", "env_3", "env_4", "lfo_1", "lfo_2", "lfo_3", "lfo_4",
                                       "random_1", "random_2", "velocity", "note", "aftertouch", "mod_wheel", "pitch_wheel",
                                       "macro_1", "macro_2", "macro_3", "macro_4", "note_random" };
    return s;
}

int modSourceFromKey (const juce::String& key)
{
    return modSourceKeys().indexOf (key.trim().toLowerCase());
}

juce::Colour modSourceColour (int s)
{
    if (s <= srcEnv4)  return juce::Colour (0xffff2d55);   // accent pink
    if (s <= srcLfo4)  return juce::Colour (0xff5ac8fa);   // cyan
    if (s <= srcRnd2)  return juce::Colour (0xffffd60a);   // yellow
    if (s >= srcMacro1 && s <= srcMacro4) return juce::Colour (0xffbf5af2);   // purple
    return juce::Colour (0xff30d158);                       // green: MIDI sources
}

//==============================================================================
void ModTable::build (const std::vector<ModRouting>& list)
{
    numRoutings = 0;
    for (const auto& r : list)
        if (numRoutings < maxRoutings && r.target >= 0 && r.target < reg().size() && r.source >= 0 && r.source < numModSources
            && reg()[r.target].modulatable)
            routings[(size_t) numRoutings++] = r;

    for (int i = 0; i < numRoutings; ++i)
        order[(size_t) i] = i;
    std::sort (order.begin(), order.begin() + numRoutings,
               [this] (int a, int b) { return routings[(size_t) a].target < routings[(size_t) b].target; });

    numTargets = 0;
    for (int i = 0; i < numRoutings; ++i)
    {
        const int t = routings[(size_t) order[(size_t) i]].target;
        if (numTargets == 0 || targets[(size_t) numTargets - 1] != t)
        {
            targets[(size_t) numTargets] = t;
            targetStart[(size_t) numTargets] = i;
            ++numTargets;
        }
    }
    targetStart[(size_t) numTargets] = numRoutings;
}

void ModTable::apply (const float* baseNorm, const float* srcL, const float* srcR,
                      float* outL, float* outR, float* outNorm, int firstParam, int endParam) const noexcept
{
    const auto& registry = reg();

    for (int t = 0; t < numTargets; ++t)
    {
        const int param = targets[(size_t) t];
        if (param < firstParam || param >= endParam)
            continue;

        float sumL = 0.0f, sumR = 0.0f;
        for (int i = targetStart[(size_t) t]; i < targetStart[(size_t) t + 1]; ++i)
        {
            const auto& r = routings[(size_t) order[(size_t) i]];
            float vl = srcL[r.source], vr = srcR[r.source];
            if (r.bipolar && ! isBipolarSource (r.source))
            {
                vl = vl * 2.0f - 1.0f;
                vr = vr * 2.0f - 1.0f;
            }
            sumL += vl * r.amount;
            sumR += vr * r.amount;
        }

        const auto& def = registry[param];
        const float nL = juce::jlimit (0.0f, 1.0f, baseNorm[param] + sumL);
        outL[param] = def.range.convertFrom0to1 (nL);
        outR[param] = sumR == sumL ? outL[param] : def.range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, baseNorm[param] + sumR));
        if (outNorm != nullptr)
            outNorm[param] = nL;
    }
}

//==============================================================================
void ModulationMatrix::setRoutings (std::vector<ModRouting> r)
{
    if (r.size() > (size_t) ModTable::maxRoutings)
        r.resize ((size_t) ModTable::maxRoutings);
    routings = std::move (r);
    changed();
}

int ModulationMatrix::add (int source, int target, float amount, bool bipolar)
{
    for (size_t i = 0; i < routings.size(); ++i)
        if (routings[i].source == source && routings[i].target == target)
            return (int) i;

    if (routings.size() >= (size_t) ModTable::maxRoutings)
        return -1;

    routings.push_back ({ source, target, juce::jlimit (-1.0f, 1.0f, amount), bipolar });
    changed();
    return (int) routings.size() - 1;
}

void ModulationMatrix::remove (int index)
{
    if (juce::isPositiveAndBelow (index, (int) routings.size()))
    {
        routings.erase (routings.begin() + index);
        changed();
    }
}

void ModulationMatrix::removeAllForTarget (int target)
{
    const auto before = routings.size();
    routings.erase (std::remove_if (routings.begin(), routings.end(), [target] (const ModRouting& r) { return r.target == target; }),
                    routings.end());
    if (routings.size() != before)
        changed();
}

void ModulationMatrix::set (int index, const ModRouting& r)
{
    if (juce::isPositiveAndBelow (index, (int) routings.size()) && ! (routings[(size_t) index] == r))
    {
        routings[(size_t) index] = r;
        routings[(size_t) index].amount = juce::jlimit (-1.0f, 1.0f, r.amount);
        changed();
    }
}

std::vector<int> ModulationMatrix::routingsForTarget (int target) const
{
    std::vector<int> result;
    for (size_t i = 0; i < routings.size(); ++i)
        if (routings[i].target == target)
            result.push_back ((int) i);
    return result;
}

//==============================================================================
void UnisonLayout::compute (int voices, float detuneCents, float blend, float spread, float pan) noexcept
{
    count = juce::jlimit (1, maxVoices, voices);
    float power = 0.0f;
    float w[maxVoices];

    for (int i = 0; i < count; ++i)
    {
        const float x = count > 1 ? -1.0f + 2.0f * (float) i / (float) (count - 1) : 0.0f;
        detune[i] = x * detuneCents * 0.01f;

        const bool centre = count == 1 || (count % 2 == 1 && i == count / 2)
                         || (count % 2 == 0 && (i == count / 2 || i == count / 2 - 1));
        w[i] = centre ? 1.0f : blend;
        power += w[i] * w[i];

        // Alternate sides so detune and stereo position are not correlated
        const float side = (i % 2 == 0) ? -1.0f : 1.0f;
        const float p = juce::jlimit (-1.0f, 1.0f, pan + spread * std::abs (x) * side);
        const float angle = (p + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        gainL[i] = std::cos (angle) * juce::MathConstants<float>::sqrt2;
        gainR[i] = std::sin (angle) * juce::MathConstants<float>::sqrt2;
    }

    const float norm = power > 0.0f ? 1.0f / std::sqrt (power) : 1.0f;
    for (int i = 0; i < count; ++i)
    {
        gainMono[i] = w[i] * norm;
        gainL[i] *= gainMono[i];
        gainR[i] *= gainMono[i];
    }
}
}
