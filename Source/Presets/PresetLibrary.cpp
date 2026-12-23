#include "PresetLibrary.h"
#include "FluxPreset.h"
#include "SerumToVital.h"
#include <mutex>
#include "VitalConvert.h"
#include "../PluginProcessor.h"
#include "FluxFactoryData.h"

namespace flux
{
namespace
{
    juce::String jsonString (const json& data, const char* key)
    {
        if (data.is_object() && data.count (key) && data[key].is_string())
            return juce::String::fromUTF8 (data[key].get<std::string>().c_str());
        return {};
    }

    /** Metadata from a plain Vital preset's own fields. */
    PresetMeta metaFromVital (const json& state, const juce::String& fallbackName)
    {
        PresetMeta m;
        m.name = jsonString (state, "preset_name");
        if (m.name.isEmpty())
            m.name = fallbackName;
        m.author = jsonString (state, "author");
        m.description = jsonString (state, "comments");
        m.category = jsonString (state, "preset_style");
        return m;
    }

    bool fromPatch (const Patch& patch, LoadedPreset& out)
    {
        out.state = VitalConvert::fromPatch (patch, out.importLog);
        out.meta.name = patch.name;
        out.meta.author = patch.author;
        out.meta.category = patch.category;
        out.meta.description = patch.description;
        out.meta.tags = patch.tags;
        out.importLog.addArray (patch.importLog);
        return true;
    }

    /** Finds "key": { ... } near the start of a document and returns the object text. */
    juce::String findObject (const juce::String& text, const juce::String& key)
    {
        const auto start = text.indexOf ("\"" + key + "\"");
        if (start < 0)
            return {};
        const auto open = text.indexOfChar (start, '{');
        if (open < 0)
            return {};

        int depth = 0;
        bool inString = false;
        for (int i = open; i < text.length(); ++i)
        {
            const auto c = text[i];
            if (inString)
            {
                if (c == '\\') ++i;
                else if (c == '"') inString = false;
                continue;
            }
            if (c == '"') inString = true;
            else if (c == '{') ++depth;
            else if (c == '}' && --depth == 0)
                return text.substring (open, i + 1);
        }
        return {};
    }
}

//==============================================================================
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

namespace
{
    std::mutex serumFolderLock;
    juce::File serumFolderOverride;
}

void PresetLibrary::setSerumDataFolder (const juce::File& folder)
{
    const std::lock_guard<std::mutex> guard (serumFolderLock);
    serumFolderOverride = folder;
}

juce::File PresetLibrary::serumDataFolder()
{
    {
        const std::lock_guard<std::mutex> guard (serumFolderLock);
        if (serumFolderOverride.isDirectory())
            return serumFolderOverride;
    }
    return SerumToVital::findDataFolder();
}

//==============================================================================
PresetMeta PresetLibrary::readMeta (const juce::String& text)
{
    // Flux 2: "flux" metadata object comes first in the file
    const auto head = text.substring (0, 16384);
    const auto object = findObject (head, "flux");
    if (object.isNotEmpty())
        return PresetMeta::fromVar (juce::JSON::parse (object));

    // Flux 1 / Vital: top-level fields
    PresetMeta m;
    auto field = [&head] (const char* key) -> juce::String
    {
        const auto k = head.indexOf ("\"" + juce::String (key) + "\"");
        if (k < 0)
            return {};
        const auto colon = head.indexOfChar (k, ':');
        const auto q1 = head.indexOfChar (colon, '"');
        const auto q2 = head.indexOfChar (q1 + 1, '"');
        return q1 > 0 && q2 > q1 ? head.substring (q1 + 1, q2) : juce::String();
    };
    m.name = field ("preset_name");
    m.author = field ("author");
    m.category = field ("category");
    if (m.category.isEmpty())
        m.category = field ("preset_style");
    return m;
}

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
            const auto info = readMeta (juce::String::fromUTF8 (data, juce::jmin (size, 16384)));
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

        if (! file.hasFileExtension ("fxp"))
        {
            juce::FileInputStream in (file);
            juce::MemoryBlock headBytes;
            if (in.openedOk())
                in.readIntoMemoryBlock (headBytes, 16384);
            const auto info = readMeta (headBytes.toString());
            if (info.name.isNotEmpty() && file.hasFileExtension ("flux")) e.name = info.name;
            e.category = info.category;
            e.author = info.author;
        }

        if (e.category.isEmpty())
            e.category = file.getParentDirectory() != dir ? file.getParentDirectory().getFileName() : "User";

        v.push_back (e);
        if (v.size() > 20000)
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

//==============================================================================
bool PresetLibrary::readFluxText (const juce::String& text, LoadedPreset& out, juce::String& error)
{
    json parsed;
    try
    {
        parsed = json::parse (text.toStdString());
    }
    catch (const std::exception&)
    {
        error = "The preset file is damaged (not valid JSON).";
        return false;
    }

    if (parsed.count ("vital") && parsed["vital"].is_object())
    {
        out.state = parsed["vital"];
        out.meta = parsed.count ("flux") ? PresetMeta::fromVar (juce::JSON::parse (juce::String (parsed["flux"].dump())))
                                         : metaFromVital (out.state, "Untitled");
        return true;
    }

    if (parsed.count ("flux_version"))
    {
        // Flux 1 file: own parameter layout, convert
        Patch patch;
        if (! FluxPreset::fromString (text, patch, error))
            return false;
        return fromPatch (patch, out);
    }

    if (parsed.count ("settings"))
    {
        // A Vital preset saved with a .flux extension
        out.state = parsed;
        out.meta = metaFromVital (parsed, "Untitled");
        return true;
    }

    error = "Unknown preset format.";
    return false;
}

bool PresetLibrary::readFile (const juce::File& file, LoadedPreset& out, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "File not found: " + file.getFullPathName();
        return false;
    }

    // Serum 1 (binary .fxp), translated straight into an engine state
    if (file.hasFileExtension ("SerumPreset"))
    {
        error = "Serum 2 presets (.SerumPreset) can't be imported yet. Use the Serum 1 (.fxp) version of the preset.";
        return false;
    }
    {
        juce::FileInputStream in (file);
        char head[4] {};
        if (file.hasFileExtension ("fxp") || (in.openedOk() && in.read (head, 4) == 4 && std::memcmp (head, "CcnK", 4) == 0))
        {
            SerumToVital::Result result;
            if (! SerumToVital::convertFile (file, serumDataFolder(), result, error))
                return false;
            out.state = std::move (result.state);
            out.meta = result.meta;
            if (out.meta.name.isEmpty() || out.meta.name == "Init")
                out.meta.name = file.getFileNameWithoutExtension();
            out.importLog = result.notes;
            return true;
        }
    }

    const auto text = file.loadFileAsString();

    if (file.hasFileExtension ("vital"))
    {
        try
        {
            out.state = json::parse (text.toStdString());
        }
        catch (const std::exception&)
        {
            error = "The preset file is damaged (not valid JSON).";
            return false;
        }
        out.meta = metaFromVital (out.state, file.getFileNameWithoutExtension());
        out.meta.name = file.getFileNameWithoutExtension();   // Vital names presets by file name
        return true;
    }

    if (! readFluxText (text, out, error))
        return false;
    if (out.meta.name.isEmpty())
        out.meta.name = file.getFileNameWithoutExtension();
    return true;
}

bool PresetLibrary::readEntry (const PresetEntry& e, LoadedPreset& out, juce::String& error)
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
        return readFluxText (juce::String::fromUTF8 (data, size), out, error);
    }
    return readFile (e.file, out, error);
}

bool PresetLibrary::loadEntry (FluxProcessor& processor, const PresetEntry& e, juce::String& error)
{
    LoadedPreset loaded;
    if (! readEntry (e, loaded, error))
        return false;
    if (! processor.loadState (loaded.state, loaded.meta, error))
        return false;
    processor.presetFile = e.factory ? juce::File() : e.file;
    processor.lastImportLog = loaded.importLog;
    return true;
}

//==============================================================================
juce::String PresetLibrary::toFluxText (const json& state, const PresetMeta& meta)
{
    // Written by hand so the metadata comes first (fast browser scans).
    juce::String text;
    text << "{\"format\":\"VoxWave Flux\",\"format_version\":\"" << formatVersion << "\",\n"
         << "\"flux\":" << juce::JSON::toString (meta.toVar(), true) << ",\n"
         << "\"vital\":" << juce::String::fromUTF8 (state.dump().c_str()) << "}\n";
    return text;
}

bool PresetLibrary::writeFluxFile (const juce::File& file, const json& state, const PresetMeta& meta)
{
    file.getParentDirectory().createDirectory();
    return file.replaceWithText (toFluxText (state, meta), false, false, "\n");
}
}
