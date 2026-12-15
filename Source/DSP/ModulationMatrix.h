#pragma once

#include "../Params.h"
#include <array>
#include <functional>

namespace flux
{
enum ModSource
{
    srcEnv1, srcEnv2, srcEnv3, srcEnv4,
    srcLfo1, srcLfo2, srcLfo3, srcLfo4,
    srcRnd1, srcRnd2,
    srcVelocity, srcNote, srcAftertouch, srcModWheel, srcPitchWheel,
    srcMacro1, srcMacro2, srcMacro3, srcMacro4,
    srcNoteRandom,
    numModSources
};

const juce::StringArray& modSourceNames();   // "ENV 1", ...
const juce::StringArray& modSourceKeys();    // "env_1", ... (.flux JSON)
int modSourceFromKey (const juce::String& key);   // -1 if unknown
juce::Colour modSourceColour (int source);

/** Sources that are naturally bipolar (-1..1). Everything else is 0..1. */
inline bool isBipolarSource (int s) noexcept { return s == srcPitchWheel; }

/** Default polarity when a new routing is created by drag and drop. */
inline bool defaultBipolar (int s) noexcept { return (s >= srcLfo1 && s <= srcRnd2) || s == srcNoteRandom; }

struct ModRouting
{
    int source = srcEnv2;
    int target = -1;           // parameter index (Registry)
    float amount = 0.5f;       // -1..1 of the target's full range
    bool bipolar = false;

    bool operator== (const ModRouting& o) const noexcept
    {
        return source == o.source && target == o.target && amount == o.amount && bipolar == o.bipolar;
    }
};

/** Fixed-size copy of the routings for the audio thread, with targets grouped. */
struct ModTable
{
    static constexpr int maxRoutings = 64;

    int numRoutings = 0;
    std::array<ModRouting, maxRoutings> routings {};

    int numTargets = 0;
    std::array<int, maxRoutings> targets {};        // unique target parameter indices
    std::array<int, maxRoutings> firstRouting {};   // routings sorted by target: [firstRouting[t], firstRouting[t+1])
    std::array<int, maxRoutings + 1> targetStart {};
    std::array<int, maxRoutings> order {};          // routing indices sorted by target

    void build (const std::vector<ModRouting>& list);

    /** Applies modulation. base / baseNorm: unmodulated values (real units / 0..1).
        Writes modulated real values into outL / outR for every target whose index is
        in [firstParam, endParam). srcL / srcR: source values. */
    void apply (const float* baseNorm, const float* srcL, const float* srcR,
                float* outL, float* outR, float* outNorm, int firstParam, int endParam) const noexcept;
};

/** Message-thread model of the modulation matrix. */
class ModulationMatrix
{
public:
    const std::vector<ModRouting>& getRoutings() const noexcept { return routings; }
    void setRoutings (std::vector<ModRouting> r);

    /** Adds a routing (or returns the existing one for this source/target). Returns its index. */
    int add (int source, int target, float amount, bool bipolar);
    void remove (int index);
    void removeAllForTarget (int target);
    void set (int index, const ModRouting& r);
    void clear() { setRoutings ({}); }

    std::vector<int> routingsForTarget (int target) const;

    std::function<void()> onChange;   // called on every edit (message thread)

private:
    void changed() { if (onChange) onChange(); }
    std::vector<ModRouting> routings;
};

//==============================================================================
/** Detune / pan / gain layout of the unison voices of one oscillator. */
struct UnisonLayout
{
    static constexpr int maxVoices = 16;
    int count = 1;
    float detune[maxVoices] {};       // semitones
    float gainL[maxVoices] {}, gainR[maxVoices] {};
    float gainMono[maxVoices] {};

    void compute (int voices, float detuneCents, float blend, float spread, float pan) noexcept;
};
}
