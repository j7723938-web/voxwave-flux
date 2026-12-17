#pragma once

#include <juce_core/juce_core.h>

namespace flux
{
/** Flux metadata stored next to the Vital-format sound in a .flux file. */
struct PresetMeta
{
    juce::String name = "Init", author, category, description;
    juce::StringArray tags;

    juce::var toVar() const
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("preset_name", name);
        o->setProperty ("author", author);
        o->setProperty ("category", category);
        o->setProperty ("description", description);
        juce::Array<juce::var> t;
        for (const auto& s : tags)
            t.add (s);
        o->setProperty ("tags", t);
        return juce::var (o);
    }

    static PresetMeta fromVar (const juce::var& v)
    {
        PresetMeta m;
        if (! v.isObject())
            return m;
        m.name = v.getProperty ("preset_name", m.name).toString();
        m.author = v.getProperty ("author", {}).toString();
        m.category = v.getProperty ("category", {}).toString();
        m.description = v.getProperty ("description", {}).toString();
        if (const auto* t = v.getProperty ("tags", {}).getArray())
            for (const auto& s : *t)
                m.tags.add (s.toString());
        return m;
    }
};
}
