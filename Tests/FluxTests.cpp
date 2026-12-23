// VoxWave Flux test program (engine: open-source Vital DSP).
//
//   VoxWaveFluxTests                         core checks (factory presets, .flux round trip, host state)
//   VoxWaveFluxTests --vital <dir> [--max n] load and render every .vital preset below <dir>
//   VoxWaveFluxTests --serum <dir> [--max n] load and render every Serum .fxp below <dir>
//   VoxWaveFluxTests --bench [preset file]   CPU load of a patch (4-note chord, 48 kHz, 512 block)
//   VoxWaveFluxTests --convert <in> <out>    converts Flux 1 .flux files (folder tree) to Flux 2
//   VoxWaveFluxTests --render <preset> <wav> renders a C minor chord to a WAV file
//   VoxWaveFluxTests --ui-bench               opens the editor and measures paint time / repaints
//   VoxWaveFluxTests --reference <out.json>   level + spectrum of every factory preset (regression data)
//   VoxWaveFluxTests --serum-compare <fxp dir> <python json dir>   Serum port against serum2vital's output
//   VoxWaveFluxTests --snapshot <dir>         screenshots of every tab and the wave editor, dark and light

#include "../Source/PluginProcessor.h"
#include "../Source/Presets/PresetLibrary.h"
#include "../Source/Presets/VitalConvert.h"
#include "../Source/PluginEditor.h"
#include "../Source/Presets/SerumToVital.h"
#include "../Source/UI/WaveEditor.h"
#include <juce_dsp/juce_dsp.h>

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

    //==========================================================================
    // Level and spectrum (regression data for the factory presets)

    /** RMS in dB per octave band (31 Hz .. 16 kHz), mono sum, Hann-windowed 4096 FFT. */
    std::vector<float> octaveBands (const juce::AudioBuffer<float>& b)
    {
        constexpr int order = 12, size = 1 << order;
        juce::dsp::FFT fft (order);
        juce::dsp::WindowingFunction<float> window (size, juce::dsp::WindowingFunction<float>::hann);
        const double sampleRate = 48000.0;
        std::vector<double> energy (10, 0.0);
        std::vector<float> frame ((size_t) size * 2);
        int frames = 0;
        for (int start = 0; start + size <= b.getNumSamples(); start += size / 2, ++frames)
        {
            std::fill (frame.begin(), frame.end(), 0.0f);
            for (int i = 0; i < size; ++i)
            {
                float v = 0.0f;
                for (int c = 0; c < b.getNumChannels(); ++c)
                    v += b.getSample (c, start + i);
                frame[(size_t) i] = v / (float) juce::jmax (1, b.getNumChannels());
            }
            window.multiplyWithWindowingTable (frame.data(), (size_t) size);
            fft.performFrequencyOnlyForwardTransform (frame.data());
            for (int bin = 1; bin < size / 2; ++bin)
            {
                const double hz = bin * sampleRate / size;
                const int band = (int) std::floor (std::log2 (hz / 22.0));
                if (band >= 0 && band < 10)
                    energy[(size_t) band] += (double) frame[(size_t) bin] * frame[(size_t) bin];
            }
        }
        std::vector<float> db;
        for (auto e : energy)
            db.push_back ((float) (10.0 * std::log10 (e / juce::jmax (1, frames) + 1.0e-12)));
        return db;
    }

    float toDb (float v) { return 20.0f * std::log10 (juce::jmax (v, 1.0e-9f)); }

    json factoryFingerprints()
    {
        json out = json::object();
        FluxProcessor proc;
        for (const auto& e : PresetLibrary::factoryPresets())
        {
            juce::String error;
            if (! PresetLibrary::loadEntry (proc, e, error))
                continue;
            const auto audio = proc.renderNotes ({ 48, 60, 64, 67 }, 1.5, 48000.0, 1.0);
            const auto s = analyse (audio);
            out[e.name.toStdString()] = { { "rms_db", toDb (s.rms) }, { "peak_db", toDb (s.peak) }, { "bands", octaveBands (audio) } };
        }
        return out;
    }

    //==========================================================================
    // UI benchmark: the real editor in a window, audio running on its own thread

    class AudioRunner final : public juce::Thread
    {
    public:
        explicit AudioRunner (FluxProcessor& p) : juce::Thread ("bench audio"), proc (p) {}
        std::atomic<bool> notesOn { false };

        void run() override
        {
            juce::AudioBuffer<float> buffer (2, 512);
            bool playing = false;
            auto next = juce::Time::getMillisecondCounterHiRes();
            while (! threadShouldExit())
            {
                juce::MidiBuffer midi;
                if (notesOn.load() != playing)
                {
                    playing = notesOn.load();
                    for (int note : { 48, 55, 60, 63 })
                        midi.addEvent (playing ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100)
                                               : juce::MidiMessage::noteOff (1, note), 0);
                }
                buffer.clear();
                proc.processBlock (buffer, midi);
                next += 512.0 * 1000.0 / 48000.0;
                const auto wait = next - juce::Time::getMillisecondCounterHiRes();
                if (wait > 0.0)
                    juce::Thread::sleep ((int) wait);
            }
        }

    private:
        FluxProcessor& proc;
    };

    /** Longest gap between 1 ms timer callbacks: how long the message thread stalls. */
    class StallMeter final : private juce::Timer
    {
    public:
        StallMeter() { startTimer (1); }
        void reset() { maxGap = 0.0; last = juce::Time::getMillisecondCounterHiRes(); }
        double maxGap = 0.0;

    private:
        void timerCallback() override
        {
            const auto now = juce::Time::getMillisecondCounterHiRes();
            maxGap = juce::jmax (maxGap, now - last);
            last = now;
        }
        double last = juce::Time::getMillisecondCounterHiRes();
    };

    void uiBench()
    {
        FluxProcessor proc;
        proc.prepareToPlay (48000.0, 512);
        proc.connectModulation ("lfo_1", "filter_1_cutoff");

        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditorAndMakeActive());
        juce::DocumentWindow window ("Flux UI bench", juce::Colours::black, 0, true);
        window.setUsingNativeTitleBar (false);
        window.setTitleBarHeight (0);
        window.setContentNonOwned (editor.get(), true);
        window.setTopLeftPosition (0, 0);
        window.setVisible (true);

        AudioRunner audio (proc);
        audio.startThread (juce::Thread::Priority::high);
        StallMeter stall;

        auto& stats = fluxPaintStats();
        const auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

        struct Result { juce::String name; int frames; double avgMs, maxMs, stallMs; };
        std::vector<Result> results;

        for (const int scale : { 1, 2 })
        {
            editor->setSize (1120 * scale, 720 * scale);
            pump (1500);   // first paint, settle

            const auto scenario = [&] (const juce::String& name, bool notes, bool drag)
            {
                audio.notesOn = notes;
                pump (600);
                stats.reset();
                stall.reset();
                const auto start = juce::Time::getMillisecondCounterHiRes();
                float frame = 0.0f;
                while (juce::Time::getMillisecondCounterHiRes() - start < 3000.0)
                {
                    if (drag)
                    {
                        frame = std::fmod (frame + 2.0f, 256.0f);
                        proc.setControlFromUi ("osc_1_wave_frame", frame);
                    }
                    pump (16);
                }
                const double secs = (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0;
                results.push_back ({ name + " " + juce::String (scale) + "x", juce::roundToInt (stats.frames / secs),
                                     stats.frames > 0 ? stats.totalMs / stats.frames : 0.0, stats.maxMs, stall.maxGap });
            };

            scenario ("idle (no note)", false, false);
            scenario ("chord + LFO", true, false);
            scenario ("chord + LFO + drag", true, true);

            // Preset switch: how long the message thread is blocked
            audio.notesOn = true;
            pump (300);
            stats.reset();
            stall.reset();
            const auto& factory = PresetLibrary::factoryPresets();
            for (int i = 0; i < 4 && i < (int) factory.size(); ++i)
            {
                juce::String error;
                PresetLibrary::loadEntry (proc, factory[(size_t) (i * 7) % factory.size()], error);
                pump (400);
            }
            results.push_back ({ "preset switch " + juce::String (scale) + "x", 0,
                                 stats.frames > 0 ? stats.totalMs / stats.frames : 0.0, stats.maxMs, stall.maxGap });
            audio.notesOn = false;
        }

        audio.stopThread (2000);
        std::printf ("UI bench (frames/s, paint ms per frame avg / max, longest message-thread stall)\n");
        for (const auto& r : results)
            std::printf ("  %-26s %4d fps   avg %6.2f ms   max %7.2f ms   stall %7.1f ms\n",
                         r.name.toRawUTF8(), r.frames, r.avgMs, r.maxMs, r.stallMs);
        window.clearContentComponent();
    }

    //==========================================================================
    // 2.1 checks: same sound as 2.0.1, wave editor, live edits, modulation, status

    json loadJson (const juce::File& f)
    {
        try { return json::parse (f.loadFileAsString().toStdString()); }
        catch (...) { return {}; }
    }

    /** Factory presets render with the level and spectrum stored from 2.0.1. */
    void referenceTests()
    {
        std::printf ("Same sound as 2.0.1\n");
        const auto reference = loadJson (juce::File (FLUX_SOURCE_DIR).getChildFile ("Tests/reference-2.0.1.json"));
        check (reference.is_object() && ! reference.empty(), "reference-2.0.1.json is readable");
        if (! reference.is_object())
            return;
        const auto now = factoryFingerprints();
        int compared = 0;
        float worstRms = 0.0f, worstBand = 0.0f;
        for (auto it = reference.begin(); it != reference.end(); ++it)
        {
            check (now.count (it.key()) > 0, "factory preset still there: " + juce::String (it.key()));
            if (! now.count (it.key()))
                continue;
            const auto& a = it.value();
            const auto& b = now[it.key()];
            const float rms = std::abs (a["rms_db"].get<float>() - b["rms_db"].get<float>());
            float band = 0.0f;
            for (size_t i = 0; i < a["bands"].size(); ++i)
                if (a["bands"][i].get<float>() > -60.0f)   // ignore bands with (almost) no energy
                    band = std::max (band, std::abs (a["bands"][i].get<float>() - b["bands"][i].get<float>()));
            check (rms < 0.5f, "level as in 2.0.1: " + juce::String (it.key()) + " (" + juce::String (rms, 2) + " dB)");
            check (band < 1.5f, "spectrum as in 2.0.1: " + juce::String (it.key()) + " (" + juce::String (band, 2) + " dB)");
            worstRms = std::max (worstRms, rms);
            worstBand = std::max (worstBand, band);
            ++compared;
        }
        std::printf ("  %d presets compared, largest difference: level %.2f dB, octave band %.2f dB\n", compared, worstRms, worstBand);
    }

    json wavetableState (FluxProcessor& p, int osc)
    {
        return p.captureState()["settings"]["wavetables"][(size_t) osc];
    }

    void waveEditorTests()
    {
        std::printf ("Wave editor\n");
        FluxProcessor proc;
        proc.prepareToPlay (48000.0, 512);
        const auto& factory = PresetLibrary::factoryPresets();
        juce::String error;
        if (! factory.empty())
            PresetLibrary::loadEntry (proc, factory[0], error);

        flux::ui::UiContext ctx (proc);
        const auto stateBefore = proc.captureState()["settings"];
        const auto renderBefore = analyse (proc.renderNotes ({ 48, 60 }, 0.6, 48000.0, 0.4));

        // Opening and closing changes nothing
        {
            auto editor = std::make_unique<flux::ui::WaveEditor> (ctx, 0);
            editor->setSize (1088, 504);
            editor->tick();
            editor.reset();
        }
        check (proc.captureState()["settings"] == stateBefore, "opening / closing the wave editor keeps the state");
        const auto renderAfter = analyse (proc.renderNotes ({ 48, 60 }, 0.6, 48000.0, 0.4));
        check (std::abs (toDb (renderAfter.rms) - toDb (renderBefore.rms)) < 0.5f, "opening / closing the wave editor keeps the level");

        // Cancel restores the table exactly
        {
            flux::ui::WaveEditor editor (ctx, 0);
            if (! editor.isEditable())
                editor.convertToPoints();
            editor.applyShape (2);
            editor.cancel();
        }
        check (wavetableState (proc, 0) == stateBefore["wavetables"][0], "CANCEL restores the original table");

        // Point tables: convert, shapes, keyframes; every keyframe keeps the same point count
        flux::ui::WaveEditor editor (ctx, 0);
        editor.setSize (1088, 504);
        if (! editor.isEditable())
            editor.convertToPoints();
        check (editor.isEditable(), "CONVERT TO POINTS gives an editable table");
        const auto converted = wavetableState (proc, 0);
        editor.addKeyframe (true);
        editor.applyShape (3);     // square: 4 points; the other keyframes are resampled
        editor.addKeyframe (false);
        check (editor.numKeyframes() >= 3, "keyframes can be added");
        editor.moveKeyframe (editor.numKeyframes() - 1, 200);

        auto pointCountsMatch = [] (const json& table)
        {
            const auto& component = table["groups"][0]["components"][0];
            const int numPoints = component.value ("num_points", -1);
            bool ok = numPoints > 1;
            for (const auto& k : component["keyframes"])
                ok = ok && k["line"]["num_points"].get<int>() == numPoints;
            return ok;
        };
        const auto edited = wavetableState (proc, 0);
        check (pointCountsMatch (edited), "all keyframes keep the same number of points (num_points kept)");

        editor.getUndoManager().undo();     // move
        editor.getUndoManager().undo();     // add
        editor.getUndoManager().undo();     // shape
        editor.getUndoManager().undo();     // duplicate
        check (wavetableState (proc, 0)["groups"] == converted["groups"], "undo goes back to the converted table");
        editor.getUndoManager().redo();
        editor.getUndoManager().redo();
        check (pointCountsMatch (wavetableState (proc, 0)), "redo keeps the point counts equal");

        // Save / load keeps the point wave
        const auto table = wavetableState (proc, 0);
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("flux-points.flux");
        PresetMeta meta;
        meta.name = "Points";
        check (proc.savePresetFile (file, meta), "point wave saves");
        FluxProcessor other;
        check (other.loadPresetFile (file, error), "point wave loads: " + error);
        check (wavetableState (other, 0)["groups"] == table["groups"], "point wave round trip keeps every point");
        const auto s = analyse (other.renderNotes ({ 48, 60 }, 1.2, 48000.0, 0.8));
        const auto reference = analyse (proc.renderNotes ({ 48, 60 }, 1.2, 48000.0, 0.8));
        std::printf ("  point wave after save / load: peak %.3f (editing instance %.3f)\n", s.peak, reference.peak);
        check (std::abs (toDb (s.rms) - toDb (reference.rms)) < 0.5f, "point wave sounds the same after save / load (level)");
        check (s.finite && s.peak > 1.0e-3f, "point wave plays");
        file.deleteFile();
    }

    /** Point edits and routing changes while notes play: no NaN, no long block, no crash. */
    void liveEditTests()
    {
        std::printf ("Live edits while playing\n");
        FluxProcessor proc;
        proc.prepareToPlay (48000.0, 512);
        flux::ui::UiContext ctx (proc);

        struct Player final : juce::Thread
        {
            explicit Player (FluxProcessor& p) : juce::Thread ("live audio"), proc (p) {}
            void run() override
            {
                juce::AudioBuffer<float> buffer (2, 512);
                juce::MidiBuffer midi;
                for (int note : { 48, 55, 60, 63 })
                    midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
                while (! threadShouldExit())
                {
                    buffer.clear();
                    const auto start = juce::Time::getMillisecondCounterHiRes();
                    proc.processBlock (buffer, midi);
                    longest = std::max (longest.load(), juce::Time::getMillisecondCounterHiRes() - start);
                    midi.clear();
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < 512; ++i)
                        {
                            const float v = buffer.getSample (c, i);
                            if (! std::isfinite (v)) finite = false;
                            peak = std::max (peak.load(), std::abs (v));
                        }
                    ++blocks;
                    juce::Thread::sleep (2);
                }
            }
            FluxProcessor& proc;
            std::atomic<double> longest { 0.0 };
            std::atomic<float> peak { 0.0f };
            std::atomic<bool> finite { true };
            std::atomic<int> blocks { 0 };
        };

        flux::ui::WaveEditor editor (ctx, 0);
        if (! editor.isEditable())
            editor.convertToPoints();

        Player player (proc);
        // Realtime scheduling like a host's audio thread, so a busy machine
        // (e.g. a compile running) does not count as the edits blocking audio.
        player.startRealtimeThread (juce::Thread::RealtimeOptions{}.withApproximateAudioProcessingTime (512, 48000.0));
        juce::Thread::sleep (200);
        player.longest = 0.0;

        juce::Random random (7);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        int edits = 0;
        while (juce::Time::getMillisecondCounterHiRes() - start < 2500.0)
        {
            // Point edits: same frame count, rendered live without a pause
            if (edits % 3 == 0) editor.applyShape (random.nextInt (5));
            proc.renderOscillatorWavetable (0);
            // Routings
            if (edits % 2 == 0) ctx.connect ("lfo_1", "osc_1_wave_frame", random.nextFloat());
            else                ctx.disconnect ("lfo_1", "osc_1_wave_frame");
            ctx.setAmount ("env_2", "filter_1_cutoff", random.nextFloat() * 2.0f - 1.0f);
            ++edits;
            juce::Thread::sleep (5);
        }
        player.stopThread (2000);
        std::printf ("  %d edits, %d audio blocks, longest block %.2f ms, peak %.2f\n", edits, player.blocks.load(), player.longest.load(), player.peak.load());
        check (player.finite.load(), "no NaN / inf while editing during a note");
        check (player.blocks.load() > 50, "audio kept running while editing");
        check (player.peak.load() < 8.0f, "no level blow-up while editing");
        check (player.longest.load() < 50.0, "no audio block blocked by the edits (longest " + juce::String (player.longest.load(), 1) + " ms)");
    }

    void modulationTests()
    {
        std::printf ("Modulation (drag and drop path)\n");
        FluxProcessor proc;
        flux::ui::UiContext ctx (proc);
        ctx.refreshModulations();
        const auto count = ctx.modulations.size();

        check (ctx.connect ("lfo_2", "osc_1_level", 0.5f), "connect");
        check (ctx.isConnected ("lfo_2", "osc_1_level"), "connection exists");
        check (ctx.modulations.size() == count + 1, "shows up in the matrix list");
        auto slotOf = [&] { for (auto& m : ctx.modulations) if (m.source == "lfo_2" && m.destination == "osc_1_level") return m.slot; return -1; };
        check (std::abs (ctx.amountOf (slotOf()) - 0.5f) < 1.0e-4f, "amount set on connect");

        ctx.undo.beginNewTransaction();
        ctx.setAmount ("lfo_2", "osc_1_level", 0.25f);
        check (std::abs (ctx.amountOf (slotOf()) - 0.25f) < 1.0e-4f, "amount changes");
        ctx.undo.undo();
        check (std::abs (ctx.amountOf (slotOf()) - 0.5f) < 1.0e-4f, "amount change undoes");

        ctx.undo.beginNewTransaction();
        ctx.disconnect ("lfo_2", "osc_1_level");
        check (! ctx.isConnected ("lfo_2", "osc_1_level"), "remove");
        ctx.undo.undo();
        check (ctx.isConnected ("lfo_2", "osc_1_level") && std::abs (ctx.amountOf (slotOf()) - 0.5f) < 1.0e-4f, "remove undoes with its amount");
        ctx.undo.redo();
        check (! ctx.isConnected ("lfo_2", "osc_1_level"), "remove redoes");

        // Saved and loaded with the preset
        ctx.connect ("macro_control_2", "filter_1_cutoff", -0.4f);
        juce::MemoryBlock block;
        proc.getStateInformation (block);
        FluxProcessor restored;
        restored.setStateInformation (block.getData(), (int) block.getSize());
        flux::ui::UiContext ctx2 (restored);
        ctx2.refreshModulations();
        int slot = -1;
        for (auto& m : ctx2.modulations)
            if (m.source == "macro_control_2" && m.destination == "filter_1_cutoff")
                slot = m.slot;
        check (slot >= 0 && std::abs (ctx2.amountOf (slot) + 0.4f) < 1.0e-4f, "modulation and amount survive save / load");
    }

    void statusTests()
    {
        std::printf ("Status\n");
        FluxProcessor proc;
        proc.prepareToPlay (48000.0, 512);
        flux::ui::UiContext ctx (proc);
        check (ctx.activeVoices() == 0, "0 voices before any note (was -2147483648)");
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        proc.processBlock (buffer, midi);
        midi.clear();
        for (int i = 0; i < 4; ++i)
            proc.processBlock (buffer, midi);
        check (ctx.activeVoices() >= 1, "a held note counts as a voice");
        midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
        proc.processBlock (buffer, midi);
        midi.clear();
        for (int i = 0; i < 48000 * 8 / 512; ++i)
            proc.processBlock (buffer, midi);
        check (ctx.activeVoices() == 0, "0 voices after the release");
    }

    //==========================================================================
    // Serum: this port against the Python original (serum2vital)

    void serumCompare (const juce::File& fxpDir, const juce::File& refDir)
    {
        const auto files = findFiles (fxpDir, "*.fxp", 0);
        int presets = 0, keysCompared = 0, keysDiffer = 0, modsDiffer = 0, lfosDiffer = 0, notesDiffer = 0;
        double worst = 0.0;
        juce::String worstKey;
        for (const auto& f : files)
        {
            const auto ref = loadJson (refDir.getChildFile (f.getFileNameWithoutExtension() + ".json"));
            if (! ref.is_object())
                continue;
            SerumToVital::Result r;
            juce::String error;
            if (! SerumToVital::convertFile (f, {}, r, error))
            {
                std::printf ("  %s: %s\n", f.getFileName().toRawUTF8(), error.toRawUTF8());
                continue;
            }
            ++presets;
            const auto& a = ref["settings"];
            const auto& b = r.settingsOnly;
            for (auto it = a.begin(); it != a.end(); ++it)
            {
                ++keysCompared;
                if (! b.count (it.key()))
                {
                    ++keysDiffer;
                    std::printf ("  %s: %s missing\n", f.getFileName().toRawUTF8(), it.key().c_str());
                    continue;
                }
                const double d = std::abs (it.value().get<double>() - b[it.key()].get<double>());
                const double tolerance = 1.0e-4 * std::max (1.0, std::abs (it.value().get<double>()));
                if (d > tolerance)
                {
                    ++keysDiffer;
                    std::printf ("  %s: %s python %.6f, c++ %.6f\n", f.getFileName().toRawUTF8(), it.key().c_str(),
                                 it.value().get<double>(), b[it.key()].get<double>());
                }
                if (d > worst) { worst = d; worstKey = f.getFileName() + " " + it.key(); }
            }
            for (auto it = b.begin(); it != b.end(); ++it)
                if (! a.count (it.key()))
                {
                    ++keysDiffer;
                    std::printf ("  %s: %s only in c++\n", f.getFileName().toRawUTF8(), it.key().c_str());
                }
            json mods = json::array();
            for (const auto& m : ref["modulations"])
                mods.push_back (m);
            if (mods != r.modulations) { ++modsDiffer; std::printf ("  %s: modulations differ\n", f.getFileName().toRawUTF8()); }
            const auto& lfos = r.state["settings"]["lfos"];
            for (size_t i = 0; i < 8; ++i)
            {
                const auto& pl = ref["lfos"][i];
                if (pl.is_null())
                    continue;
                bool same = pl["num_points"] == lfos[i]["num_points"];
                for (size_t k = 0; same && k < pl["points"].size(); ++k)
                    same = std::abs (pl["points"][k].get<double>() - lfos[i]["points"][k].get<double>()) < 1.0e-6;
                for (size_t k = 0; same && k < pl["powers"].size(); ++k)
                    same = std::abs (pl["powers"][k].get<double>() - lfos[i]["powers"][k].get<double>()) < 1.0e-6;
                if (! same) { ++lfosDiffer; std::printf ("  %s: LFO %d differs\n", f.getFileName().toRawUTF8(), (int) i + 1); }
            }
            int pythonNotes = 0;
            for (const auto& n : ref["notes"])
                if (n.get<std::string>().find ("unknown Vital parameter") == std::string::npos)
                    ++pythonNotes;
            int ours = 0;
            for (const auto& n : r.notes)
                if (! n.startsWith ("missing-"))
                    ++ours;
            if (ours != pythonNotes) { ++notesDiffer; std::printf ("  %s: %d notes, python %d\n", f.getFileName().toRawUTF8(), ours, pythonNotes); }
        }
        std::printf ("Serum port vs Python serum2vital: %d presets, %d settings compared, %d differ (worst %.3g at %s), "
                     "modulation lists differ in %d, LFO shapes differ in %d, note counts differ in %d\n",
                     presets, keysCompared, keysDiffer, worst, worstKey.toRawUTF8(), modsDiffer, lfosDiffer, notesDiffer);
        check (presets == (int) files.size(), "every Serum test preset converts");
        check (keysDiffer == 0 && modsDiffer == 0 && lfosDiffer == 0, "C++ port matches the Python conversion");
    }

    //==========================================================================
    // Screenshots of every tab and the wave editor, dark and light

    void snapshots (const juce::File& dir)
    {
        dir.createDirectory();
        juce::SharedResourcePointer<FluxUserSettings> settings;
        const bool hadKey = settings->file.containsKey ("lightMode");
        const auto previous = settings->file.getValue ("lightMode");

        FluxProcessor proc;
        proc.prepareToPlay (48000.0, 512);
        juce::String error;
        const auto& factory = PresetLibrary::factoryPresets();
        if (factory.size() > 3)
            PresetLibrary::loadEntry (proc, factory[3], error);
        proc.connectModulation ("lfo_1", "filter_1_cutoff");
        proc.connectModulation ("env_2", "osc_1_wave_frame");

        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditorAndMakeActive());
        auto* fluxEditor = dynamic_cast<FluxEditor*> (editor.get());
        juce::DocumentWindow window ("Flux", juce::Colours::black, 0, true);
        window.setUsingNativeTitleBar (false);
        window.setTitleBarHeight (0);
        window.setContentNonOwned (editor.get(), true);
        editor->setSize (1120, 720);
        window.setVisible (true);
        const auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

        for (const bool light : { false, true })
        {
            settings->file.setValue ("lightMode", light);
            pump (700);
            auto& view = fluxEditor->getView();
            const char* names[] { "synth", "effects", "matrix" };
            for (int page = 0; page < 3; ++page)
            {
                view.showPage (page);
                pump (400);
                const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
                const auto file = dir.getChildFile (juce::String ("flux-") + names[page] + (light ? "-light" : "-dark") + ".png");
                file.deleteFile();
                juce::FileOutputStream out (file);
                juce::PNGImageFormat().writeImageToStream (image, out);
            }
            view.showPage (0);
            view.openWaveEditor (0);
            pump (400);
            {
                const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
                const auto file = dir.getChildFile (juce::String ("flux-wave-editor") + (light ? "-light" : "-dark") + ".png");
                file.deleteFile();
                juce::FileOutputStream out (file);
                juce::PNGImageFormat().writeImageToStream (image, out);
            }
            view.closeWaveEditor();
            pump (200);
        }
        window.clearContentComponent();
        editor.reset();

        // Leave the user's theme as it was
        if (hadKey)
            settings->file.setValue ("lightMode", previous);
        else
            settings->file.removeValue ("lightMode");
        settings->file.saveIfNeeded();
        std::printf ("wrote screenshots to %s\n", dir.getFullPathName().toRawUTF8());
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
    if (args.contains ("--ui-bench"))
    {
        uiBench();
        return 0;
    }
    if (args.contains ("--reference"))
    {
        const juce::File out (value ("--reference"));
        out.replaceWithText (juce::String (factoryFingerprints().dump (1)));
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
        return 0;
    }
    if (args.contains ("--snapshot"))
    {
        snapshots (juce::File (value ("--snapshot")));
        return 0;
    }
    if (args.contains ("--serum-compare"))
    {
        serumCompare (juce::File (value ("--serum-compare")), juce::File (args[args.indexOf ("--serum-compare") + 2]));
        std::printf ("%d checks, %d failures\n", checks, failures);
        return failures == 0 ? 0 : 1;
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
    {
        referenceTests();   // first: the engine's random generators depend on what was rendered before
        coreTests();
        waveEditorTests();
        liveEditTests();
        modulationTests();
        statusTests();
    }

    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
