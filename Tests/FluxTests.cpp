// VoxWave Flux test program (engine: open-source Vital DSP).
//
//   VoxWaveFluxTests                         core checks (factory presets, .flux round trip, host state)
//   VoxWaveFluxTests --vital <dir> [--max n] load and render every .vital preset below <dir>
//   VoxWaveFluxTests --serum <dir> [--max n] load and render every Serum .fxp below <dir>
//   VoxWaveFluxTests --bench [preset file]   CPU load of a patch (4-note chord, 48 kHz, 512 block)
//   VoxWaveFluxTests --convert <in> <out>    converts Flux 1 .flux files (folder tree) to Flux 2
//   VoxWaveFluxTests --render <preset> <wav> renders a C minor chord to a WAV file

#include "../Source/PluginProcessor.h"
#include "../Source/Presets/PresetLibrary.h"
#include "../Source/Presets/VitalConvert.h"

using namespace flux;

namespace
{
    int failures = 0, checks = 0;

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok)
        {
            ++failures;
            std::printf ("  FAIL: %s\n", what.toRawUTF8());
        }
    }

    struct Stats { float peak = 0.0f, rms = 0.0f; bool finite = true; };

    Stats analyse (const juce::AudioBuffer<float>& b)
    {
        Stats s;
        double sum = 0.0;
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            const auto* d = b.getReadPointer (c);
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                if (! std::isfinite (d[i])) { s.finite = false; continue; }
                s.peak = std::max (s.peak, std::abs (d[i]));
                sum += (double) d[i] * d[i];
            }
        }
        s.rms = (float) std::sqrt (sum / juce::jmax (1, b.getNumChannels() * b.getNumSamples()));
        return s;
    }

    std::vector<juce::File> findFiles (const juce::File& dir, const juce::String& pattern, int max)
    {
        std::vector<juce::File> files;
        for (const auto& e : juce::RangedDirectoryIterator (dir, true, pattern, juce::File::findFiles))
        {
            files.push_back (e.getFile());
            if (max > 0 && (int) files.size() >= max)
                break;
        }
        std::sort (files.begin(), files.end());
        return files;
    }

    /** Loads every file, renders a chord, checks it's finite and bounded. */
    void importFolder (const juce::File& dir, const juce::String& pattern, int max)
    {
        const auto files = findFiles (dir, pattern, max);
        std::printf ("Importing %d %s files from %s\n", (int) files.size(), pattern.toRawUTF8(), dir.getFullPathName().toRawUTF8());

        FluxProcessor proc;
        int loaded = 0, failed = 0, silent = 0, nonFinite = 0, loud = 0;
        juce::StringArray errors;
        const auto start = juce::Time::getMillisecondCounterHiRes();

        for (const auto& f : files)
        {
            juce::String error;
            if (! proc.loadPresetFile (f, error))
            {
                ++failed;
                if (errors.size() < 12)
                    errors.add (f.getFileName() + ": " + error);
                continue;
            }
            ++loaded;
            const auto audio = proc.renderNotes ({ 48, 55, 63 }, 1.0, 48000.0, 0.7);
            const auto s = analyse (audio);
            if (! s.finite) ++nonFinite;
            else if (s.peak < 1.0e-4f) ++silent;
            else if (s.peak > 8.0f) ++loud;
        }

        const auto seconds = (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0;
        std::printf ("  loaded %d / %d (%.1f s), failed %d, silent %d, non-finite %d, peak > +18 dB %d\n",
                     loaded, (int) files.size(), seconds, failed, silent, nonFinite, loud);
        for (const auto& e : errors)
            std::printf ("    %s\n", e.toRawUTF8());

        check (nonFinite == 0, "all imported presets render finite audio");
        check (loaded >= (int) files.size() * 95 / 100, "at least 95 % of the presets load");
    }

    void coreTests()
    {
        std::printf ("Core\n");
        FluxProcessor proc;

        // Factory presets
        const auto& factory = PresetLibrary::factoryPresets();
        check (! factory.empty(), "factory presets are embedded");
        int factoryOk = 0;
        for (const auto& e : factory)
        {
            juce::String error;
            if (! PresetLibrary::loadEntry (proc, e, error))
            {
                check (false, "factory preset loads: " + e.name + " (" + error + ")");
                continue;
            }
            const auto s = analyse (proc.renderNotes ({ 48, 60, 64, 67 }, 1.2, 48000.0, 0.8));
            check (s.finite, "finite: " + e.name);
            check (s.peak > 1.0e-3f, "audible: " + e.name);
            check (s.peak < 4.0f, "bounded: " + e.name + " peak " + juce::String (s.peak));
            ++factoryOk;
        }
        std::printf ("  %d factory presets load and render\n", factoryOk);

        // .flux round trip: state -> file -> state must be identical
        {
            juce::String error;
            if (! factory.empty())
                PresetLibrary::loadEntry (proc, factory[factory.size() / 2], error);
            proc.setControlFromUi ("filter_1_cutoff", 77.5f);
            proc.connectModulation ("lfo_3", "osc_2_wave_frame");

            PresetMeta meta;
            meta.name = "Round Trip";
            meta.author = "Tests";
            meta.category = "Pad";
            meta.tags = { "test", "glass" };
            meta.description = "Checks that .flux keeps the whole sound";

            const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("flux-roundtrip.flux");
            check (proc.savePresetFile (file, meta), ".flux saves");
            auto before = proc.captureState();

            FluxProcessor other;
            check (other.loadPresetFile (file, error), ".flux loads: " + error);
            auto after = other.captureState();
            // Samples are stored as 16-bit PCM by the engine: compare them by name / length only
            auto withoutSampleData = [] (json s)
            {
                if (s.count ("sample") && s["sample"].is_object())
                    s["sample"].erase ("samples");
                return s;
            };
            before["settings"] = withoutSampleData (before["settings"]);
            after["settings"] = withoutSampleData (after["settings"]);
            check (before["settings"] == after["settings"], ".flux round trip keeps every setting");
            if (before["settings"] != after["settings"])
                for (auto it = before["settings"].begin(); it != before["settings"].end(); ++it)
                    if (! after["settings"].count (it.key()) || after["settings"][it.key()] != it.value())
                        std::printf ("    differs: %s %s -> %s\n", it.key().c_str(), it.value().dump().substr (0, 60).c_str(),
                                     after["settings"].count (it.key()) ? after["settings"][it.key()].dump().substr (0, 60).c_str() : "missing");
            check (other.meta.name == "Round Trip" && other.meta.category == "Pad" && other.meta.tags.size() == 2,
                   ".flux keeps metadata");
            check (PresetLibrary::readMeta (file.loadFileAsString()).name == "Round Trip", "metadata header is fast-readable");

            // Host state
            juce::MemoryBlock block;
            proc.getStateInformation (block);
            FluxProcessor restored;
            restored.setStateInformation (block.getData(), (int) block.getSize());
            check (withoutSampleData (restored.captureState()["settings"]) == before["settings"], "host state round trip");
            file.deleteFile();
        }

        // Two instances with the same state render the same level
        {
            juce::String error;
            FluxProcessor a, b;
            if (! factory.empty())
            {
                PresetLibrary::loadEntry (a, factory[0], error);
                PresetLibrary::loadEntry (b, factory[0], error);
            }
            const auto sx = analyse (a.renderNotes ({ 60 }, 0.5, 48000.0, 0.3));
            const auto sy = analyse (b.renderNotes ({ 60 }, 0.5, 48000.0, 0.3));
            check (std::abs (sx.rms - sy.rms) < 0.1f * juce::jmax (sx.rms, 1.0e-6f), "two instances render the same level");
        }
    }

    void bench (const juce::File& presetFile)
    {
        FluxProcessor proc;
        juce::String error;
        if (presetFile != juce::File() && ! proc.loadPresetFile (presetFile, error))
            std::printf ("could not load %s: %s\n", presetFile.getFullPathName().toRawUTF8(), error.toRawUTF8());

        constexpr double seconds = 10.0;
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto audio = proc.renderNotes ({ 48, 55, 60, 63 }, seconds, 48000.0, seconds * 0.8);
        const auto elapsed = (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0;
        std::printf ("bench '%s': %.1f s audio in %.2f s -> %.1f %% of one core (4 voices, 48 kHz)\n",
                     proc.meta.name.toRawUTF8(), seconds, elapsed, 100.0 * elapsed / seconds);
        juce::ignoreUnused (audio);
    }

    void convertFolder (const juce::File& in, const juce::File& out)
    {
        int converted = 0;
        for (const auto& f : findFiles (in, "*.flux", 0))
        {
            LoadedPreset loaded;
            juce::String error;
            Patch patch;
            if (! FluxPreset::load (f, patch, error))
            {
                std::printf ("  %s: %s\n", f.getFileName().toRawUTF8(), error.toRawUTF8());
                continue;
            }
            // Factory presets: 12 keyframes per table keeps the plugin binary small
            loaded.state = VitalConvert::fromPatch (patch, loaded.importLog, 12);
            loaded.meta.name = patch.name;
            loaded.meta.author = patch.author;
            loaded.meta.category = patch.category;
            loaded.meta.description = patch.description;
            loaded.meta.tags = patch.tags;

            // Normalise through the engine, so the file holds a complete engine state
            FluxProcessor proc;
            if (! proc.loadState (loaded.state, loaded.meta, error))
            {
                std::printf ("  %s: %s\n", f.getFileName().toRawUTF8(), error.toRawUTF8());
                continue;
            }

            const auto target = out.getChildFile (f.getRelativePathFrom (in));
            PresetLibrary::writeFluxFile (target, proc.captureState(), loaded.meta);
            for (const auto& note : loaded.importLog)
                std::printf ("  %s: %s\n", f.getFileName().toRawUTF8(), note.toRawUTF8());
            ++converted;
        }
        std::printf ("converted %d presets\n", converted);
    }

    void renderToWav (const juce::File& preset, const juce::File& wav)
    {
        FluxProcessor proc;
        juce::String error;
        if (! proc.loadPresetFile (preset, error))
        {
            std::printf ("could not load: %s\n", error.toRawUTF8());
            return;
        }
        const auto audio = proc.renderNotes ({ 48, 55, 63 }, 3.0, 48000.0, 2.0);
        wav.deleteFile();
        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream = wav.createOutputStream();
        if (auto writer = format.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (48000.0)
                                                                                           .withNumChannels (2)
                                                                                           .withBitsPerSample (24)))
            writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
        std::printf ("wrote %s (peak %.3f)\n", wav.getFullPathName().toRawUTF8(), analyse (audio).peak);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (argv[i]);

    const auto value = [&args] (const char* key) { const int i = args.indexOf (key); return i >= 0 ? args[i + 1] : juce::String(); };
    const int max = value ("--max").getIntValue();

    if (args.contains ("--convert"))
    {
        convertFolder (juce::File (value ("--convert")), juce::File (args[args.indexOf ("--convert") + 2]));
        return 0;
    }
    if (args.contains ("--render"))
    {
        renderToWav (juce::File (value ("--render")), juce::File (args[args.indexOf ("--render") + 2]));
        return 0;
    }
    if (args.contains ("--bench"))
    {
        const auto file = value ("--bench");
        bench (file.isNotEmpty() && ! file.startsWith ("--") ? juce::File (file) : juce::File());
        return 0;
    }

    if (args.contains ("--vital"))
        importFolder (juce::File (value ("--vital")), "*.vital", max);
    else if (args.contains ("--serum"))
        importFolder (juce::File (value ("--serum")), "*.fxp", max);
    else
        coreTests();

    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
