#include "FluxPreset.h"
#include "../DSP/FactoryWavetables.h"

namespace flux
{
//==============================================================================
Patch Patch::init()
{
    Patch p;
    const auto& R = reg();
    p.values.resize ((size_t) R.size());
    for (int i = 0; i < R.size(); ++i)
        p.values[(size_t) i] = R[i].def;
    for (auto& t : p.tables)
        t = defaultWavetable();
    for (int l = 0; l < numLfos; ++l)
        p.lfoShapes[(size_t) l] = LfoShapeData::forShape (1);
    return p;
}

float Patch::get (const juce::String& id) const
{
    const auto i = reg().indexOf (id);
    return i >= 0 ? values[(size_t) i] : 0.0f;
}

void Patch::set (const juce::String& id, float value)
{
    const auto i = reg().indexOf (id);
    if (i >= 0)
        set (i, value);
    else
        jassertfalse;   // unknown parameter ID
}

void Patch::set (int i, float value)
{
    if (! juce::isPositiveAndBelow (i, (int) values.size()) || ! std::isfinite (value))
        return;
    const auto& d = reg()[i];
    value = juce::jlimit (d.min, d.max, value);
    if (d.kind != Kind::Float)
        value = std::round (value);
    values[(size_t) i] = value;
}

//==============================================================================
namespace
{
    juce::DynamicObject* objectIn (juce::var& v)
    {
        if (! v.isObject())
            v = juce::var (new juce::DynamicObject());
        return v.getDynamicObject();
    }

    /** settings[group] (creating it). */
    juce::var& child (juce::var& parent, const juce::String& key)
    {
        auto* obj = objectIn (parent);
        if (! obj->hasProperty (key))
            obj->setProperty (key, juce::var (new juce::DynamicObject()));
        return *obj->getProperties().getVarPointer (key);
    }

    juce::var valueToJson (const ParamDef& d, float v)
    {
        switch (d.kind)
        {
            case Kind::Bool:   return v >= 0.5f;
            case Kind::Choice: return toKey (d.choices[juce::jlimit (0, d.choices.size() - 1, (int) std::lround (v))]);
            case Kind::Int:    return (int) std::lround (v);
            case Kind::Float:
            default:           return std::round ((double) v * 1.0e6) / 1.0e6;
        }
    }

    std::optional<float> valueFromJson (const ParamDef& d, const juce::var& v)
    {
        if (v.isVoid() || v.isUndefined())
            return std::nullopt;

        if (d.kind == Kind::Choice && v.isString())
        {
            const auto key = toKey (v.toString());
            for (int i = 0; i < d.choices.size(); ++i)
                if (toKey (d.choices[i]) == key || d.choices[i].equalsIgnoreCase (v.toString()))
                    return (float) i;
            return std::nullopt;
        }

        if (v.isBool())
            return (bool) v ? 1.0f : 0.0f;

        if (v.isInt() || v.isInt64() || v.isDouble())
            return (float) (double) v;

        if (v.isString())
        {
            const auto s = v.toString().trim();
            if (s.equalsIgnoreCase ("true") || s.equalsIgnoreCase ("on")) return 1.0f;
            if (s.equalsIgnoreCase ("false") || s.equalsIgnoreCase ("off")) return 0.0f;
            if (s.containsOnly ("0123456789.-+eE")) return s.getFloatValue();
        }
        return std::nullopt;
    }

    juce::var arrayElement (juce::var& arrayVar, int index)
    {
        if (! arrayVar.isArray())
            arrayVar = juce::var (juce::Array<juce::var>());
        auto* arr = arrayVar.getArray();
        while (arr->size() <= index)
            arr->add (juce::var (new juce::DynamicObject()));
        return arr->getReference (index);
    }

    juce::String encodeTable (const WavetableData& t)
    {
        const auto raw = t.toRawFloats();
        return juce::Base64::toBase64 (raw.getData(), raw.getSize());
    }

    WavetableData::Ptr decodeTable (const juce::String& name, const juce::String& base64)
    {
        juce::MemoryOutputStream out;
        if (! juce::Base64::convertFromBase64 (out, base64))
            return nullptr;
        return WavetableData::fromRawFloats (name, out.getData(), out.getDataSize());
    }
}

//==============================================================================
juce::var FluxPreset::toJson (const Patch& patch, bool compactFactoryTables)
{
    const auto& R = reg();
    juce::var root (new juce::DynamicObject());
    auto* rootObj = root.getDynamicObject();

    rootObj->setProperty ("flux_version", formatVersion);
    rootObj->setProperty ("preset_name", patch.name);
    rootObj->setProperty ("author", patch.author);
    rootObj->setProperty ("category", patch.category);
    juce::Array<juce::var> tags;
    for (const auto& t : patch.tags) tags.add (t);
    rootObj->setProperty ("tags", tags);
    rootObj->setProperty ("description", patch.description);

    juce::var macros (new juce::DynamicObject());
    juce::var settings (new juce::DynamicObject());
    juce::var envelopes, lfos, randoms;
    juce::Array<juce::var> effectList;

    // Effects in chain order
    std::array<juce::var, numFxTypes> fxObjects;
    for (int t = 0; t < numFxTypes; ++t)
    {
        fxObjects[(size_t) t] = juce::var (new juce::DynamicObject());
        fxObjects[(size_t) t].getDynamicObject()->setProperty ("type", fxTypeKeys()[t]);
        fxObjects[(size_t) t].getDynamicObject()->setProperty ("params", juce::var (new juce::DynamicObject()));
    }

    for (int i = 0; i < R.size(); ++i)
    {
        const auto& d = R[i];
        const auto value = valueToJson (d, patch.values[(size_t) i]);

        if (d.fxType.isNotEmpty())
        {
            const int t = fxTypeKeys().indexOf (d.fxType);
            auto* fxObj = fxObjects[(size_t) t].getDynamicObject();
            if (d.key == "enabled")
                fxObj->setProperty ("enabled", value);
            else
                fxObj->getProperty ("params").getDynamicObject()->setProperty (d.key, value);
        }
        else if (d.group == "macros")
        {
            auto& m = child (macros, "macro" + juce::String (d.groupIndex + 1));
            m.getDynamicObject()->setProperty ("name", patch.macroNames[(size_t) d.groupIndex]);
            m.getDynamicObject()->setProperty ("value", value);
        }
        else if (d.groupIndex >= 0)
        {
            auto& arr = d.group == "envelopes" ? envelopes : (d.group == "lfos" ? lfos : randoms);
            arrayElement (arr, d.groupIndex).getDynamicObject()->setProperty (d.key, value);
        }
        else if (d.group.isEmpty())
        {
            settings.getDynamicObject()->setProperty (d.key, value);
        }
        else
        {
            child (settings, d.group).getDynamicObject()->setProperty (d.key, value);
        }
    }

    // LFO shapes
    for (int l = 0; l < numLfos; ++l)
    {
        juce::Array<juce::var> points;
        for (const auto& p : patch.lfoShapes[(size_t) l].points)
            points.add (juce::Array<juce::var> { std::round (p.x * 1.0e4) / 1.0e4, std::round (p.y * 1.0e4) / 1.0e4, std::round (p.curve * 1.0e3) / 1.0e3 });
        arrayElement (lfos, l).getDynamicObject()->setProperty ("points", points);
    }

    // Wavetables
    for (int o = 0; o < numOscs; ++o)
    {
        auto& osc = child (settings, "osc_" + juce::String::charToString ((juce::juce_wchar) ('a' + o)));
        const auto& table = patch.tables[(size_t) o];
        if (table == nullptr) continue;
        osc.getDynamicObject()->setProperty ("wavetable_name", table->getName());
        const bool isFactory = table->getFactoryName().isNotEmpty();
        if (isFactory)
            osc.getDynamicObject()->setProperty ("wavetable_factory", true);
        if (! isFactory || ! compactFactoryTables)
            osc.getDynamicObject()->setProperty ("wavetable", encodeTable (*table));
    }

    // Sample
    if (patch.sample != nullptr)
    {
        auto& noise = child (settings, "noise");
        const auto wav = patch.sample->toWav();
        noise.getDynamicObject()->setProperty ("sample_name", patch.sample->name);
        noise.getDynamicObject()->setProperty ("sample", juce::Base64::toBase64 (wav.getData(), wav.getSize()));
    }

    // Modulation matrix
    juce::Array<juce::var> mods;
    for (const auto& m : patch.mods)
    {
        if (m.target < 0 || m.target >= R.size()) continue;
        juce::var mv (new juce::DynamicObject());
        mv.getDynamicObject()->setProperty ("source", modSourceKeys()[m.source]);
        mv.getDynamicObject()->setProperty ("target", R[m.target].id);
        mv.getDynamicObject()->setProperty ("amount", std::round (m.amount * 1.0e5) / 1.0e5);
        mv.getDynamicObject()->setProperty ("bipolar", m.bipolar);
        mods.add (mv);
    }

    for (const auto t : patch.fxOrder)
        if (juce::isPositiveAndBelow (t, (int) numFxTypes))
            effectList.add (fxObjects[(size_t) t]);

    auto* s = settings.getDynamicObject();
    s->setProperty ("envelopes", envelopes);
    s->setProperty ("lfos", lfos);
    s->setProperty ("randoms", randoms);
    s->setProperty ("mod_matrix", mods);
    s->setProperty ("effects", effectList);

    rootObj->setProperty ("macros", macros);
    rootObj->setProperty ("settings", settings);
    return root;
}

bool FluxPreset::fromJson (const juce::var& root, Patch& patch, juce::String& error)
{
    const auto& R = reg();
    if (! root.isObject() || ! root.hasProperty ("settings"))
    {
        error = "Not a VoxWave Flux preset (missing \"settings\").";
        return false;
    }

    patch = Patch::init();
    patch.name = root.getProperty ("preset_name", "Untitled").toString();
    patch.author = root.getProperty ("author", {}).toString();
    patch.category = root.getProperty ("category", {}).toString();
    patch.description = root.getProperty ("description", {}).toString();
    if (const auto* tags = root.getProperty ("tags", {}).getArray())
        for (const auto& t : *tags)
            patch.tags.add (t.toString());

    const auto settings = root.getProperty ("settings", {});
    const auto macros = root.getProperty ("macros", {});
    const auto effects = settings.getProperty ("effects", {});

    auto fxObject = [&effects] (const juce::String& type) -> juce::var
    {
        if (const auto* arr = effects.getArray())
            for (const auto& e : *arr)
                if (e.getProperty ("type", {}).toString() == type)
                    return e;
        return {};
    };

    for (int i = 0; i < R.size(); ++i)
    {
        const auto& d = R[i];
        juce::var v;

        if (d.fxType.isNotEmpty())
        {
            const auto fx = fxObject (d.fxType);
            v = d.key == "enabled" ? fx.getProperty ("enabled", {}) : fx.getProperty ("params", {}).getProperty (d.key, {});
        }
        else if (d.group == "macros")
        {
            const auto m = macros.getProperty ("macro" + juce::String (d.groupIndex + 1), {});
            v = m.isObject() ? m.getProperty ("value", {}) : juce::var();
            if (m.isObject())
                patch.macroNames[(size_t) d.groupIndex] = m.getProperty ("name", patch.macroNames[(size_t) d.groupIndex]).toString();
            else if (m.isString())
                patch.macroNames[(size_t) d.groupIndex] = m.toString();
        }
        else if (d.groupIndex >= 0)
        {
            const auto arr = settings.getProperty (d.group, {});
            if (const auto* a = arr.getArray())
                if (d.groupIndex < a->size())
                    v = (*a)[d.groupIndex].getProperty (d.key, {});
        }
        else if (d.group.isEmpty())
        {
            v = settings.getProperty (d.key, {});
        }
        else
        {
            v = settings.getProperty (d.group, {}).getProperty (d.key, {});
        }

        if (const auto value = valueFromJson (d, v))
            patch.set (i, *value);
    }

    // LFO shapes
    if (const auto* lfoArr = settings.getProperty ("lfos", {}).getArray())
        for (int l = 0; l < juce::jmin (numLfos, lfoArr->size()); ++l)
        {
            const auto pts = (*lfoArr)[l].getProperty ("points", {});
            if (const auto* pa = pts.getArray())
            {
                LfoShapeData shape;
                shape.points.clear();
                for (const auto& pt : *pa)
                    if (pt.isArray() && pt.size() >= 2)
                        shape.points.push_back ({ (float) pt[0], (float) pt[1], pt.size() > 2 ? (float) pt[2] : 0.0f });
                shape.sanitise();
                patch.lfoShapes[(size_t) l] = shape;
            }
            else if (pts.isString())
            {
                patch.lfoShapes[(size_t) l] = LfoShapeData::fromString (pts.toString());
            }
        }

    // Wavetables
    for (int o = 0; o < numOscs; ++o)
    {
        const auto osc = settings.getProperty ("osc_" + juce::String::charToString ((juce::juce_wchar) ('a' + o)), {});
        const auto name = osc.getProperty ("wavetable_name", {}).toString();
        const auto data = osc.getProperty ("wavetable", {}).toString();

        WavetableData::Ptr table;
        if (data.isNotEmpty())
            table = decodeTable (name.isNotEmpty() ? name : "Custom", data);
        if (table == nullptr && name.isNotEmpty())
            table = findFactoryWavetable (name);
        if (table == nullptr && name.isNotEmpty())
        {
            patch.importLog.add ("Wavetable \"" + name + "\" not found, using the closest factory table.");
            table = closestFactoryWavetable (name);
        }
        if (table != nullptr)
            patch.tables[(size_t) o] = table;
    }

    // Sample
    {
        const auto noise = settings.getProperty ("noise", {});
        const auto data = noise.getProperty ("sample", {}).toString();
        if (data.isNotEmpty())
        {
            juce::MemoryOutputStream out;
            if (juce::Base64::convertFromBase64 (out, data))
                patch.sample = SampleData::fromWav (noise.getProperty ("sample_name", "Sample").toString(), out.getMemoryBlock());
        }
    }

    // Modulation
    if (const auto* mods = settings.getProperty ("mod_matrix", {}).getArray())
        for (const auto& m : *mods)
        {
            const int src = modSourceFromKey (m.getProperty ("source", {}).toString());
            const int target = R.indexOf (m.getProperty ("target", {}).toString());
            if (src < 0 || target < 0 || ! R[target].modulatable)
            {
                patch.importLog.add ("Skipped modulation " + m.getProperty ("source", {}).toString() + " -> "
                                     + m.getProperty ("target", {}).toString());
                continue;
            }
            ModRouting r;
            r.source = src;
            r.target = target;
            r.amount = juce::jlimit (-1.0f, 1.0f, (float) (double) m.getProperty ("amount", 0.0));
            r.bipolar = (bool) m.getProperty ("bipolar", false);
            if (patch.mods.size() < (size_t) ModTable::maxRoutings)
                patch.mods.push_back (r);
        }

    // FX order
    if (const auto* arr = effects.getArray())
    {
        EffectsChain::Order order {};
        int n = 0;
        for (const auto& e : *arr)
        {
            const int t = fxTypeKeys().indexOf (e.getProperty ("type", {}).toString());
            if (t >= 0 && n < numFxTypes && std::find (order.begin(), order.begin() + n, t) == order.begin() + n)
                order[(size_t) n++] = t;
        }
        // Missing types keep their default relative order at the end
        for (const auto t : EffectsChain::defaultOrder())
            if (std::find (order.begin(), order.begin() + n, t) == order.begin() + n && n < numFxTypes)
                order[(size_t) n++] = t;
        patch.fxOrder = order;
    }

    return true;
}

juce::String FluxPreset::toString (const Patch& patch)
{
    return juce::JSON::toString (toJson (patch), false);
}

bool FluxPreset::fromString (const juce::String& text, Patch& patch, juce::String& error)
{
    juce::var root;
    const auto result = juce::JSON::parse (text, root);
    if (result.failed())
    {
        error = "Invalid JSON: " + result.getErrorMessage();
        return false;
    }
    return fromJson (root, patch, error);
}

bool FluxPreset::save (const Patch& patch, const juce::File& file)
{
    file.getParentDirectory().createDirectory();
    return file.replaceWithText (toString (patch));
}

bool FluxPreset::load (const juce::File& file, Patch& patch, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "File not found: " + file.getFullPathName();
        return false;
    }
    return fromString (file.loadFileAsString(), patch, error);
}

FluxPreset::Info FluxPreset::readInfo (const juce::String& json)
{
    Info info;
    const auto root = juce::JSON::parse (json);
    info.name = root.getProperty ("preset_name", {}).toString();
    info.author = root.getProperty ("author", {}).toString();
    info.category = root.getProperty ("category", {}).toString();
    if (const auto* tags = root.getProperty ("tags", {}).getArray())
        for (const auto& t : *tags)
            info.tags.add (t.toString());
    return info;
}
}
