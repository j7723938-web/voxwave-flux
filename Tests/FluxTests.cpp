// VoxWave Flux test program.
// Usage: VoxWaveFluxTests [--vital <dir>] [--serum <dir>] [--max <n>] [--bench]
//
// Renders audio through the real processor and checks that it is finite, audible and
// bounded; round-trips presets; imports real Vital / Serum presets if folders are given.

#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/DSP/FactoryWavetables.h"
#include "../Source/Presets/PresetLibrary.h"
#include "../Source/Presets/VitalPresetLoader.h"
#include "../Source/Presets/SerumPresetLoader.h"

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

    struct RenderResult { float peak = 0, rms = 0; bool finite = true; };

    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;

    /** Plays a note (or chord) for `seconds`, then releases for `tail` seconds. */
    RenderResult render (FluxProcessor& p, std::initializer_list<int> notes, double seconds = 0.6, double tail = 0.2, float velocity = 0.9f)
    {
        RenderResult r;
        juce::AudioBuffer<float> buffer (2, blockSize);
        const int onBlocks = (int) (seconds * sampleRate / blockSize);
        const int offBlocks = (int) (tail * sampleRate / blockSize);
        double sum = 0;
        long count = 0;

        for (int b = 0; b < onBlocks + offBlocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                for (auto n : notes) midi.addEvent (juce::MidiMessage::noteOn (1, n, velocity), 0);
            if (b == onBlocks)
                for (auto n : notes) midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);

            buffer.clear();
            p.processBlock (buffer, midi);

            for (int c = 0; c < 2; ++c)
            {
                const float* d = buffer.getReadPointer (c);
                for (int i = 0; i < blockSize; ++i)
                {
                    if (! std::isfinite (d[i])) r.finite = false;
                    r.peak = juce::jmax (r.peak, std::abs (d[i]));
                    if (b < onBlocks) { sum += (double) d[i] * d[i]; ++count; }
                }
            }
        }
        r.rms = count > 0 ? (float) std::sqrt (sum / (double) count) : 0.0f;
        return r;
    }

    void setParam (FluxProcessor& p, const juce::String& id, float value)
    {
        auto* param = p.apvts.getParameter (id);
        jassert (param != nullptr);
        if (param != nullptr)
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    }

    std::unique_ptr<FluxProcessor> makeProcessor()
    {
        auto p = std::make_unique<FluxProcessor>();
        p->setPlayConfigDetails (0, 2, sampleRate, blockSize);
        p->prepareToPlay (sampleRate, blockSize);
        return p;
    }

    //==========================================================================
    void testFft()
    {
        std::printf ("FFT round trip\n");
        CycleFFT fft;
        std::vector<float> x (2048), y (2048);
        std::vector<std::complex<float>> bins (1025);
        juce::Random rng (1);
        for (auto& v : x) v = rng.nextFloat() * 2.0f - 1.0f;
        fft.forward (x.data(), bins.data());
        fft.inverse (bins.data(), y.data());
        float err = 0;
        for (int i = 0; i < 2048; ++i) err = juce::jmax (err, std::abs (x[(size_t) i] - y[(size_t) i]));
        check (err < 1.0e-4f, "FFT round trip error " + juce::String (err));
    }

    void testRegistry()
    {
        std::printf ("Parameter registry (%d parameters)\n", reg().size());
        const auto& R = reg();
        check (R[R.osc (1, oscLevel)].id == "osc_b_level", "osc index");
        check (R[R.filter (1, filtCutoff)].id == "filter_b_cutoff", "filter index");
        check (R[R.env (3, envRelease)].id == "env_4_release", "env index");
        check (R[R.lfo (2, lfoRate)].id == "lfo_3_rate", "lfo index");
        check (R[R.fx (fxReverb, revMix)].id == "fx_reverb_mix", "fx index");
        check (R[R.fx (fxLimiter, limRelease)].id == "fx_limiter_release", "last fx index");
        check (R[R.voice (vMasterVolume)].id == "master_volume", "voice index");
        check (filterTypeNames().size() == numFilterTypes, "filter type count");
        check (filterTypeNames().size() >= 32, "at least 32 filter modes");
        check (toKey ("Comb +") == "comb_plus" && toKey ("S&H") == "s_and_h" && toKey ("1/8 D") == "1_8_d", "toKey");
    }

    void testFactoryWavetables()
    {
        std::printf ("Factory wavetables (%d)\n", (int) factoryWavetables().size());
        check (factoryWavetables().size() >= 50, "at least 50 factory wavetables");
        for (int i = 0; i < (int) factoryWavetables().size(); ++i)
        {
            const auto t = createFactoryWavetable (i);
            bool ok = t != nullptr && t->getNumFrames() >= 1;
            float peak = 0;
            if (ok)
                for (int f = 0; f < t->getNumFrames(); ++f)
                    for (int s = 0; s < WavetableData::frameSize; ++s)
                    {
                        const float v = t->getFrame (f)[s];
                        if (! std::isfinite (v)) ok = false;
                        peak = juce::jmax (peak, std::abs (v));
                    }
            check (ok && peak > 0.1f && peak <= 1.0001f, "wavetable " + factoryWavetables()[(size_t) i].name + " peak " + juce::String (peak));
        }
    }

    void testBasicSound()
    {
        std::printf ("Default patch\n");
        auto p = makeProcessor();
        const auto r = render (*p, { 60 });
        std::printf ("  peak %.3f rms %.4f\n", r.peak, r.rms);
        check (r.finite, "finite");
        check (r.rms > 0.01f, "audible");
        check (r.peak <= 1.0f, "limited");

        const auto chord = render (*p, { 48, 55, 60, 64, 67, 72, 76, 79 });
        check (chord.finite && chord.peak <= 1.0f && chord.rms > 0.01f, "8-note chord");

        // Silence after release
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        for (int b = 0; b < 200; ++b) { buffer.clear(); p->processBlock (buffer, midi); }
        check (buffer.getMagnitude (0, blockSize) < 1.0e-4f, "silent after release");
    }

    void testModes()
    {
        std::printf ("Filter modes, spectral / waveform warps, noise types, sub shapes\n");
        auto p = makeProcessor();
        setParam (*p, "osc_a_unison_voices", 4);

        for (int t = 0; t < numFilterTypes; ++t)
        {
            setParam (*p, "filter_a_type", (float) t);
            setParam (*p, "filter_a_resonance", 0.95f);
            setParam (*p, "filter_a_drive", 0.5f);
            setParam (*p, "filter_a_morph", 0.7f);
            setParam (*p, "filter_a_cutoff", 800.0f);
            const auto r = render (*p, { 48, 60 }, 0.4, 0.1);
            check (r.finite && r.peak <= 1.0f && r.rms > 1.0e-4f, "filter " + filterTypeNames()[t] + " peak " + juce::String (r.peak) + " rms " + juce::String (r.rms));
        }
        setParam (*p, "filter_a_type", (float) fLP24);
        setParam (*p, "filter_a_resonance", 0.1f);
        setParam (*p, "filter_a_cutoff", 8000.0f);

        setParam (*p, "osc_a_wt_position", 0.7f);   // a bright frame (frame 0 of Basic Shapes is a sine)
        for (int m = 0; m < numSpectralModes; ++m)
        {
            setParam (*p, "osc_a_spectral_mode", (float) m);
            setParam (*p, "osc_a_spectral_amount", 0.8f);
            const auto r = render (*p, { 57 }, 0.3, 0.05);
            check (r.finite && r.rms > 1.0e-3f, "spectral " + spectralModeNames()[m] + " rms " + juce::String (r.rms) + " finite " + juce::String ((int) r.finite));
        }
        setParam (*p, "osc_a_spectral_mode", 0);

        setParam (*p, "osc_b_on", 1);
        for (int w = 0; w < numWarpModes; ++w)
        {
            setParam (*p, "osc_a_warp_mode", (float) w);
            setParam (*p, "osc_a_warp_amount", 0.7f);
            const auto r = render (*p, { 57 }, 0.3, 0.05);
            check (r.finite && r.rms > 1.0e-3f, "warp " + warpModeNames()[w]);
        }
        setParam (*p, "osc_a_warp_mode", 0);

        setParam (*p, "noise_on", 1);
        setParam (*p, "noise_level", 0.8f);
        for (int n = 0; n < numNoiseTypes - 1; ++n)
        {
            setParam (*p, "noise_type", (float) n);
            const auto r = render (*p, { 60 }, 0.3, 0.05);
            check (r.finite && r.peak <= 1.0f, "noise " + noiseTypeNames()[n]);
        }
        // Sample layer
        {
            std::vector<float> s (48000);
            for (size_t i = 0; i < s.size(); ++i) s[i] = std::sin ((float) i * 0.05f);
            p->setSample (SampleData::fromInterleaved ("Test", s.data(), nullptr, (int) s.size(), 48000.0));
            setParam (*p, "noise_type", (float) noiseSample);
            setParam (*p, "osc_a_on", 0);
            setParam (*p, "osc_b_on", 0);
            const auto r = render (*p, { 60 }, 0.3, 0.05);
            check (r.finite && r.rms > 1.0e-3f, "sample layer");
            setParam (*p, "osc_a_on", 1);
        }
        setParam (*p, "noise_on", 0);

        setParam (*p, "sub_on", 1);
        for (int s = 0; s < 4; ++s)
        {
            setParam (*p, "sub_shape", (float) s);
            const auto r = render (*p, { 60 }, 0.3, 0.05);
            check (r.finite && r.rms > 1.0e-3f, "sub shape " + juce::String (s));
        }

        // Routings
        for (int routing = 0; routing < 3; ++routing)
        {
            setParam (*p, "filter_routing", (float) routing);
            setParam (*p, "filter_b_on", 1);
            const auto r = render (*p, { 60 }, 0.3, 0.05);
            check (r.finite && r.rms > 1.0e-3f, "routing " + juce::String (routing));
        }

        // Mono / legato / glide
        setParam (*p, "voice_mode", 2);
        setParam (*p, "glide", 0.1f);
        const auto r = render (*p, { 60, 64 }, 0.3, 0.1);
        check (r.finite && r.rms > 1.0e-3f, "legato");
    }

    void testEffects()
    {
        std::printf ("Effects\n");
        auto p = makeProcessor();
        for (int t = 0; t < numFxTypes; ++t)
            setParam (*p, "fx_" + fxTypeKeys()[t] + "_on", 1);
        setParam (*p, "fx_delay_feedback", 0.95f);
        setParam (*p, "fx_reverb_decay", 20.0f);
        setParam (*p, "fx_distortion_drive", 48.0f);
        for (int d = 0; d < 7; ++d)
        {
            setParam (*p, "fx_distortion_type", (float) d);
            const auto r = render (*p, { 48, 60, 67 }, 0.5, 0.5);
            check (r.finite && r.peak <= 1.0f && r.rms > 1.0e-3f, "all effects, distortion type " + juce::String (d) + " peak " + juce::String (r.peak));
        }

        // Reordering
        auto order = p->getFxOrder();
        std::reverse (order.begin(), order.end());
        p->setFxOrder (order);
        const auto r = render (*p, { 60 }, 0.3, 0.2);
        check (r.finite && r.peak <= 1.0f, "reversed FX order");
    }

    void testModulation()
    {
        std::printf ("Modulation\n");
        auto p = makeProcessor();
        const auto& R = reg();
        setParam (*p, "lfo_1_sync", 0);
        setParam (*p, "lfo_1_rate", 6.0f);
        p->modMatrix.add (srcLfo1, R.indexOf ("filter_a_cutoff"), 0.6f, true);
        p->modMatrix.add (srcEnv2, R.indexOf ("osc_a_wt_position"), 1.0f, false);
        p->modMatrix.add (srcMacro1, R.indexOf ("fx_reverb_mix"), 0.5f, false);
        p->modMatrix.add (srcVelocity, R.indexOf ("master_volume"), -0.2f, false);
        const auto r = render (*p, { 60 });
        check (r.finite && r.rms > 1.0e-3f, "modulated render");
        check (p->ui.modulatedNorm[(size_t) R.indexOf ("filter_a_cutoff")].load() >= 0.0f, "UI sees modulated cutoff");

        LfoShapeData shape;
        shape.points = { { 0, 0, 0 }, { 0.25f, 1, 0.5f }, { 0.6f, 0.2f, -0.5f }, { 1, 0, 0 } };
        p->setLfoShape (0, shape);
        setParam (*p, "lfo_1_shape", (float) shapeCustom);
        const auto r2 = render (*p, { 60 });
        check (r2.finite && r2.rms > 1.0e-3f, "custom LFO shape");
    }

    void testPresetRoundTrip()
    {
        std::printf ("Preset round trip\n");
        auto p = makeProcessor();
        juce::Random rng (42);
        const auto& R = reg();
        for (int i = 0; i < R.size(); ++i)
            if (auto* param = p->apvts.getParameter (R[i].id))
                param->setValueNotifyingHost (rng.nextFloat());
        p->modMatrix.add (srcLfo2, R.indexOf ("osc_b_pan"), -0.3f, true);
        std::vector<float> frames (2048 * 3);
        for (size_t i = 0; i < frames.size(); ++i) frames[i] = std::sin ((float) i * 0.01f * (1 + (float) (i / 2048)));
        p->setWavetable (1, WavetableData::fromFrames ("Custom", frames.data(), 3));
        auto order = p->getFxOrder();
        std::swap (order[0], order[5]);
        p->setFxOrder (order);
        p->presetName = "Round Trip";

        const auto before = p->capturePatch();
        const auto json = FluxPreset::toString (before);

        Patch after;
        juce::String error;
        check (FluxPreset::fromString (json, after, error), "parse: " + error);

        int mismatches = 0;
        for (int i = 0; i < R.size(); ++i)
        {
            const float a = before.values[(size_t) i], b = after.values[(size_t) i];
            if (std::abs (a - b) > 1.0e-4f * juce::jmax (1.0f, std::abs (a)))
            {
                if (++mismatches < 5) std::printf ("  %s: %f vs %f\n", R[i].id.toRawUTF8(), a, b);
            }
        }
        check (mismatches == 0, "all parameter values survive");
        check (after.mods.size() == 1 && after.mods[0].source == srcLfo2, "modulation survives");
        check (after.tables[1] != nullptr && after.tables[1]->getNumFrames() == 3, "custom wavetable survives");
        check (after.fxOrder == order, "FX order survives");
        check (after.name == "Round Trip", "name survives");

        // Plugin state
        juce::MemoryBlock state;
        p->getStateInformation (state);
        auto q = makeProcessor();
        q->setStateInformation (state.getData(), (int) state.getSize());
        check (q->presetName == "Round Trip" && q->getWavetable (1)->getNumFrames() == 3, "plugin state restore");
        std::printf ("  state size %d bytes, preset JSON %d bytes\n", (int) state.getSize(), json.length());
    }

    void testFactoryPresets()
    {
        const auto& list = PresetLibrary::factoryPresets();
        std::printf ("Factory presets (%d)\n", (int) list.size());
        check (list.size() >= 30, "at least 30 factory presets");
        auto p = makeProcessor();
        for (const auto& e : list)
        {
            Patch patch;
            juce::String error;
            const bool ok = PresetLibrary::load (e, patch, error);
            check (ok, "load " + e.name + ": " + error);
            check (patch.importLog.isEmpty(), e.name + " log: " + patch.importLog.joinIntoString ("; "));
            p->applyPatch (patch);
            const bool isRiser = e.name == "Riser";
            const auto r = render (*p, { 48, 60, 64 }, isRiser ? 1.5 : 0.8, 0.2);
            std::printf ("  %-16s %-6s peak %.2f rms %.3f\n", e.name.toRawUTF8(), e.category.toRawUTF8(), r.peak, r.rms);
            check (r.finite && r.peak <= 1.0f && r.rms > 0.003f, "render " + e.name);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            juce::AudioBuffer<float> buffer (2, blockSize);
            for (int b = 0; b < 600; ++b) { buffer.clear(); p->processBlock (buffer, midi); midi.clear(); }
        }
    }


    /** Renders one factory preset with each module toggled off to find NaN sources. */
    void diagnose (const juce::String& name)
    {
        std::vector<PresetEntry> list (PresetLibrary::factoryPresets());
        if (juce::File::isAbsolutePath (name) && juce::File (name).existsAsFile())
        {
            PresetEntry e; e.name = name; e.file = juce::File (name);
            list = { e };
        }
        for (const auto& e : list)
        {
            if (e.name != name) continue;
            Patch patch; juce::String error;
            if (e.file.existsAsFile())
            {
                auto t0 = juce::Time::getMillisecondCounterHiRes();
                const auto text = e.file.loadFileAsString();
                auto t1 = juce::Time::getMillisecondCounterHiRes();
                const auto parsed = juce::JSON::parse (text);
                auto t2 = juce::Time::getMillisecondCounterHiRes();
                PresetLibrary::loadFile (e.file, patch, error);
                auto t3 = juce::Time::getMillisecondCounterHiRes();
                std::printf ("  read %.0f ms, JSON %.0f ms, full load %.0f ms\n", t1 - t0, t2 - t1, t3 - t2);
            }
            else PresetLibrary::load (e, patch, error);
            std::printf ("  sample: %s %d samples\n", patch.sample != nullptr ? patch.sample->name.toRawUTF8() : "-", patch.sample != nullptr ? patch.sample->audio.getNumSamples() : 0); if (patch.sample) std::printf ("  sample peak %g ch %d\n", patch.sample->audio.getMagnitude (0, patch.sample->audio.getNumSamples()), patch.sample->audio.getNumChannels());
            std::printf ("  log: %s\n", patch.importLog.joinIntoString (" | ").toRawUTF8());
            const auto& R = reg();
            for (int i = 0; i < R.size(); ++i)
                if (std::abs (patch.values[(size_t) i] - R[i].def) > 1.0e-4f)
                    std::printf ("    %s = %g\n", R[i].id.toRawUTF8(), patch.values[(size_t) i]);
            for (const auto& m : patch.mods)
                std::printf ("    mod %s -> %s %g %d\n", modSourceKeys()[m.source].toRawUTF8(), m.target >= 0 ? R[m.target].id.toRawUTF8() : "-", m.amount, (int) m.bipolar);
            auto run = [&] (const juce::String& label, std::function<void (FluxProcessor&)> tweak)
            {
                auto p = makeProcessor();
                p->applyPatch (patch);
                tweak (*p);
                const auto r = render (*p, { 48, 60, 64 }, 0.8, 0.2);
                std::printf ("  %-24s peak %.3f rms %.4f finite %d\n", label.toRawUTF8(), r.peak, r.rms, (int) r.finite);
            };
            run ("as is", [] (FluxProcessor&) {});
            for (const auto& fx : fxTypeKeys())
                run ("no fx " + fx, [fx] (FluxProcessor& p) { setParam (p, "fx_" + fx + "_on", 0); });
            run ("no fx at all", [] (FluxProcessor& p) { for (const auto& fx : fxTypeKeys()) setParam (p, "fx_" + fx + "_on", 0); });
            run ("no mods", [] (FluxProcessor& p) { p.modMatrix.clear(); });
            for (const char* o : { "osc_a", "osc_b", "osc_c", "sub", "noise" })
                run (juce::String ("no ") + o, [o] (FluxProcessor& p) { setParam (p, juce::String (o) + "_on", 0); });
            run ("noise level 1", [] (FluxProcessor& p) { setParam (p, "noise_level", 1.0f); });
            run ("noise level 1 white", [] (FluxProcessor& p) { setParam (p, "noise_level", 1.0f); setParam (p, "noise_type", 0); });
            run ("noise lvl1 pitch0", [] (FluxProcessor& p) { setParam (p, "noise_level", 1.0f); setParam (p, "noise_pitch", 0); });
            run ("no filters", [] (FluxProcessor& p) { setParam (p, "filter_a_on", 0); setParam (p, "filter_b_on", 0); });
        }
    }

    void testImports (const juce::File& dir, const juce::String& extension, int maxFiles)
    {
        std::printf ("Import %s from %s\n", extension.toRawUTF8(), dir.getFullPathName().toRawUTF8());
        auto p = makeProcessor();
        int loaded = 0, failed = 0, silent = 0, total = 0;
        std::map<juce::String, int> logCounts;

        for (const auto& entry : juce::RangedDirectoryIterator (dir, true, "*" + extension, juce::File::findFiles))
        {
            if (total >= maxFiles) break;
            const auto file = entry.getFile();
            if (extension == ".fxp")
            {
                juce::FileInputStream in (file);
                char head[20] {};
                in.read (head, 20);
                if (std::memcmp (head + 16, "XfsX", 4) != 0) continue;
            }
            ++total;

            Patch patch;
            juce::String error;
            const auto start = juce::Time::getMillisecondCounterHiRes();
            const bool ok = PresetLibrary::loadFile (file, patch, error);
            const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
            if (! ok)
            {
                ++failed;
                std::printf ("  FAILED %s: %s\n", file.getFileName().toRawUTF8(), error.toRawUTF8());
                continue;
            }
            ++loaded;
            for (const auto& l : patch.importLog)
                ++logCounts[l.upToFirstOccurrenceOf (":", false, false).substring (0, 50)];

            p->applyPatch (patch);
            const auto r = render (*p, { 48, 60, 67 }, 1.0, 0.1);
            if (! r.finite || r.peak > 1.0f)
                check (false, "import render " + file.getFileName() + " peak " + juce::String (r.peak));
            if (r.rms < 1.0e-4f)
            {
                ++silent;
                if (silent <= 8)
                    std::printf ("  silent: %s\n", file.getFileName().toRawUTF8());
            }
            if (ms > 1500)
                std::printf ("  slow load (%.0f ms): %s\n", ms, file.getFileName().toRawUTF8());

            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::allSoundOff (1), 0);
            juce::AudioBuffer<float> buffer (2, blockSize);
            buffer.clear();
            p->processBlock (buffer, midi);
            p->processBlock (buffer, midi);
        }

        std::printf ("  %d files: %d loaded, %d failed, %d silent\n", total, loaded, failed, silent);
        check (failed == 0, extension + " imports without failures");
        check (loaded == 0 || silent * 10 <= loaded, extension + " imports mostly audible");
        int shown = 0;
        for (const auto& [msg, count] : logCounts)
            if (shown++ < 12)
                std::printf ("  log x%d: %s\n", count, msg.toRawUTF8());
    }

    void benchmark (int unison = 4, bool fx = true, bool filters = true)
    {
        std::printf ("Benchmark (8 voices, 3 oscillators x 4 unison, 2 filters, reverb + delay)\n");
        auto p = makeProcessor();
        setParam (*p, "osc_b_on", 1);
        setParam (*p, "osc_c_on", 1);
        for (auto o : { "a", "b", "c" })
            setParam (*p, juce::String ("osc_") + o + "_unison_voices", (float) unison);
        setParam (*p, "filter_a_on", filters ? 1.0f : 0.0f);
        setParam (*p, "filter_b_on", filters ? 1.0f : 0.0f);
        setParam (*p, "fx_reverb_on", fx ? 1.0f : 0.0f);
        setParam (*p, "fx_delay_on", fx ? 1.0f : 0.0f);
        setParam (*p, "fx_limiter_on", fx ? 1.0f : 0.0f);
        p->modMatrix.add (srcLfo1, reg().indexOf ("osc_a_wt_position"), 0.5f, true);
        p->modMatrix.add (srcEnv2, reg().indexOf ("filter_a_cutoff"), 0.5f, false);

        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        for (int n : { 48, 52, 55, 59, 60, 64, 67, 71 })
            midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);

        const int blocks = (int) (5.0 * sampleRate / blockSize);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            p->processBlock (buffer, midi);
            midi.clear();
        }
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        std::printf ("  5 s of audio in %.0f ms = %.1f %% of one core\n", ms, ms / 50.0);
    }
}


//==============================================================================
/** Renders the editor (all pages, dark and light) to PNG files for a visual check. */
static void snapshot (const juce::File& dir)
{
    dir.createDirectory();
    juce::SharedResourcePointer<FluxUserSettings> settings;
    const bool wasLight = settings->file.getBoolValue ("lightMode", false);

    auto proc = makeProcessor();
    {
        juce::String error;
        flux::Patch patch;
        const auto& presets = flux::PresetLibrary::factoryPresets();
        for (const auto& e : presets)
            if (e.name == "Evolving" && flux::PresetLibrary::load (e, patch, error))
                proc->applyPatch (patch);
    }

    juce::AudioBuffer<float> buffer (2, blockSize);
    auto play = [&] (int blocks)
    {
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                for (int n : { 48, 55, 60, 64 })
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
            proc->processBlock (buffer, midi);
        }
    };

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc->createEditor());
    editor->setSize (1100, 768);
    editor->addToDesktop (0);   // hidden window: makes fonts / scale behave like the real thing

    for (bool light : { false, true })
    {
        settings->file.setValue ("lightMode", light);
        for (const char* page : { "tab-synth", "tab-matrix", "tab-fx", "preset-button" })
        {
            std::function<juce::Component* (juce::Component&)> find = [&] (juce::Component& c) -> juce::Component*
            {
                if (c.getComponentID() == page) return &c;
                for (auto* child : c.getChildren())
                    if (auto* f = find (*child)) return f;
                return nullptr;
            };
            if (auto* b = dynamic_cast<juce::Button*> (find (*editor)))
                if (b->onClick) b->onClick();

            play (40);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
            const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.5f);
            const auto file = dir.getChildFile (juce::String (light ? "light-" : "dark-") + juce::String (page).fromFirstOccurrenceOf ("-", false, false) + ".png");
            file.deleteFile();
            juce::FileOutputStream out (file);
            juce::PNGImageFormat().writeImageToStream (image, out);
            std::printf ("snapshot %s\n", file.getFullPathName().toRawUTF8());

            if (juce::String (page) == "preset-button")   // close the browser again
                if (auto* b = dynamic_cast<juce::Button*> (find (*editor)))
                    if (b->onClick) b->onClick();
        }
    }
    settings->file.setValue ("lightMode", wasLight);
    editor->removeFromDesktop();
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (argv[i]);

    if (args.contains ("--benchonly"))
    {
        if (args.contains ("--presets"))
        {
            const auto only = args.contains ("--only") ? args[args.indexOf ("--only") + 1] : juce::String();
            for (int rep = 0; rep < (only.isEmpty() ? 1 : 5); ++rep)
            for (const auto& e : PresetLibrary::factoryPresets())
            {
                if (only.isNotEmpty() && e.name != only) continue;
                auto p = makeProcessor();
                Patch patch; juce::String error;
                PresetLibrary::load (e, patch, error);
                p->applyPatch (patch);
                juce::AudioBuffer<float> buffer (2, blockSize);
                juce::MidiBuffer midi;
                for (int n : { 48, 55, 60, 64, 67, 72 })
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
                const int blocks = (int) (3.0 * sampleRate / blockSize);
                const auto start = juce::Time::getMillisecondCounterHiRes();
                for (int b = 0; b < blocks; ++b) { buffer.clear(); p->processBlock (buffer, midi); midi.clear(); }
                const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
                std::printf ("  %-16s 6 notes: %5.1f %% of one core\n", e.name.toRawUTF8(), ms / 30.0);
            }
            return 0;
        }
        if (args.contains ("--u1")) { for (int i = 0; i < 4; ++i) benchmark (1, false, false); return 0; }
        benchmark (4); benchmark (1); benchmark (1, false, false); benchmark (4, false, false); benchmark (16, false, false);
        return 0;
    }
    if (args.contains ("--diag"))
    {
        diagnose (args[args.indexOf ("--diag") + 1]);
        return 0;
    }
    if (args.contains ("--snapshot"))
    {
        snapshot (juce::File (args[args.indexOf ("--snapshot") + 1]));
        return 0;
    }

    const int maxFiles = args.contains ("--max") ? args[args.indexOf ("--max") + 1].getIntValue() : 200;

    testFft();
    testRegistry();
    testFactoryWavetables();
    testBasicSound();
    testModes();
    testEffects();
    testModulation();
    testPresetRoundTrip();
    testFactoryPresets();

    if (args.contains ("--vital"))
        testImports (juce::File (args[args.indexOf ("--vital") + 1]), ".vital", maxFiles);
    if (args.contains ("--serum"))
        testImports (juce::File (args[args.indexOf ("--serum") + 1]), ".fxp", maxFiles);
    if (args.contains ("--bench"))
        benchmark();

    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
