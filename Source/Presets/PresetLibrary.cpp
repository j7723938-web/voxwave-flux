#include "PresetLibrary.h"
#include "VitalPresetLoader.h"
#include "SerumPresetLoader.h"
#include "FluxFactoryData.h"

namespace flux
{
juce::File PresetLibrary::userDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
               .getChildFile ("Application Support")
#endif
               .getChildFile ("VoxWave").getChildFile ("Flux").getChildFile ("Presets");
}

const juce::StringArray& PresetLibrary::categories()
{
    static const juce::StringArray c { "Bass", "Lead", "Pad", "Pluck", "Keys", "FX", "Arp" };
    return c;
}

juce::String PresetLibrary::wildcard() { return "*.flux;*.vital;*.fxp"; }

const std::vector<PresetEntry>& PresetLibrary::factoryPresets()
{
    static const std::vector<PresetEntry> list = []
    {
        std::vector<PresetEntry> v;
        for (int i = 0; i < FluxFactoryData::namedResourceListSize; ++i)
        {
            int size = 0;
            const auto* data = FluxFactoryData::getNamedResource (FluxFactoryData::namedResourceList[i], size);
            if (data == nullptr || size <= 0)
                continue;
            const auto info = FluxPreset::readInfo (juce::String::fromUTF8 (data, size));
            PresetEntry e;
            e.name = info.name.isNotEmpty() ? info.name : juce::String (FluxFactoryData::originalFilenames[i]);
            e.category = info.category;
            e.author = info.author;
            e.factory = true;
            e.factoryIndex = i;
            v.push_back (e);
        }

        // Sort by category order, then name
        const auto& cats = categories();
        std::sort (v.begin(), v.end(), [&cats] (const PresetEntry& a, const PresetEntry& b)
        {
            const int ca = cats.indexOf (a.category), cb = cats.indexOf (b.category);
            if (ca != cb) return (ca < 0 ? 99 : ca) < (cb < 0 ? 99 : cb);
            return a.name.compareNatural (b.name) < 0;
        });
        return v;
    }();
    return list;
}

std::vector<PresetEntry> PresetLibrary::scanUserPresets()
{
    std::vector<PresetEntry> v;
    const auto dir = userDirectory();
    if (! dir.isDirectory())
        return v;

    for (const auto& entry : juce::RangedDirectoryIterator (dir, true, wildcard(), juce::File::findFiles))
    {
        const auto file = entry.getFile();
        PresetEntry e;
        e.file = file;
        e.name = file.getFileNameWithoutExtension();
        if (file.hasFileExtension ("flux") && file.getSize() < 8 * 1024 * 1024)
        {
            // Small header read: name / category without decoding wavetables
            const auto info = FluxPreset::readInfo (file.loadFileAsString());
            if (info.name.isNotEmpty()) e.name = info.name;
            e.category = info.category;
            e.author = info.author;
        }
        else
        {
            e.category = file.getParentDirectory() != dir ? file.getParentDirectory().getFileName() : "Imported";
        }
        v.push_back (e);
        if (v.size() > 5000)
            break;
    }

    std::sort (v.begin(), v.end(), [] (const PresetEntry& a, const PresetEntry& b) { return a.name.compareNatural (b.name) < 0; });
    return v;
}

std::vector<PresetEntry> PresetLibrary::allPresets()
{
    auto v = factoryPresets();
    const auto user = scanUserPresets();
    v.insert (v.end(), user.begin(), user.end());
    return v;
}

bool PresetLibrary::load (const PresetEntry& e, Patch& patch, juce::String& error)
{
    if (e.factory)
    {
        int size = 0;
        const auto* data = FluxFactoryData::getNamedResource (FluxFactoryData::namedResourceList[e.factoryIndex], size);
        if (data == nullptr)
        {
            error = "Factory preset missing.";
            return false;
        }
        return FluxPreset::fromString (juce::String::fromUTF8 (data, size), patch, error);
    }
    return loadFile (e.file, patch, error);
}

bool PresetLibrary::loadFile (const juce::File& file, Patch& patch, juce::String& error)
{
    if (file.hasFileExtension ("vital"))
        return VitalPresetLoader::load (file, patch, error);
    if (file.hasFileExtension ("fxp"))
        return SerumPresetLoader::load (file, patch, error);
    if (file.hasFileExtension ("flux"))
        return FluxPreset::load (file, patch, error);

    // Unknown extension: sniff
    juce::FileInputStream in (file);
    char head[4] {};
    if (in.openedOk() && in.read (head, 4) == 4 && std::memcmp (head, "CcnK", 4) == 0)
        return SerumPresetLoader::load (file, patch, error);

    juce::var root;
    if (juce::JSON::parse (file.loadFileAsString(), root).wasOk())
    {
        if (root.hasProperty ("flux_version"))
            return FluxPreset::fromJson (root, patch, error);
        if (root.hasProperty ("synth_version") || root.getProperty ("settings", {}).hasProperty ("osc_1_level"))
            return VitalPresetLoader::fromJson (root, patch, error);
    }

    error = "Unknown preset format: " + file.getFileName();
    return false;
}
}
