#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DSP/FactoryWavetables.h"

using namespace flux;

namespace
{
    constexpr auto stateMagic = "FLUXz1";
}

//==============================================================================
FluxProcessor::FluxProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FLUX", reg().createLayout())
{
    const auto& R = reg();
    for (const auto& d : R.defs())
        rawParams.push_back (apvts.getRawParameterValue (d.id));

    const auto n = (size_t) R.size();
    paramValues.assign (n, 0.0f);
    paramNorm.assign (n, 0.0f);
    fxValues.assign (n, 0.0f);
    fxValuesR.assign (n, 0.0f);
    fxNorm.assign (n, 0.0f);

    ui.modulatedNorm = std::make_unique<std::atomic<float>[]> (n);
    for (size_t i = 0; i < n; ++i)
        ui.modulatedNorm[i] = -1.0f;

    for (auto& t : tables)
        t = defaultWavetable();
    pendingTables = tables;

    for (int l = 0; l < numLfos; ++l)
    {
        lfoShapes[(size_t) l] = LfoShapeData::forShape (1);
        lfoShapes[(size_t) l].render (pendingLuts[(size_t) l]);
    }

    const auto order = EffectsChain::defaultOrder();
    for (int i = 0; i < numFxTypes; ++i)
        fxOrder[(size_t) i] = order[(size_t) i];

    modMatrix.onChange = [this]
    {
        rebuildModTable();
        ++structureVersion;
    };
    rebuildModTable();

    startTimerHz (2);
}

FluxProcessor::~FluxProcessor()
{
    stopTimer();
}

bool FluxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void FluxProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    voices.prepare (sampleRate, reg().size());
    effects.prepare (sampleRate, samplesPerBlock);
    synthBuffer.setSize (2, juce::jmax (1, samplesPerBlock), false, true, true);
    masterGain.reset (sampleRate, 0.03);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (rawParams[(size_t) reg().voice (vMasterVolume)]->load(), -60.0f));
    uiNotes.reset (sampleRate);
    ctx.sampleRate = sampleRate;
    ctx.fft = &fft;
}

//==============================================================================
void FluxProcessor::rebuildModTable()
{
    ModTable table;
    table.build (modMatrix.getRoutings());
    const juce::SpinLock::ScopedLockType lock (exchangeLock);
    pendingModTable = table;
    modTableDirty = true;
}

void FluxProcessor::updateLut (int lfo)
{
    LfoShapeData::Lut lut;
    lfoShapes[(size_t) lfo].render (lut);
    const juce::SpinLock::ScopedLockType lock (exchangeLock);
    pendingLuts[(size_t) lfo] = lut;
    lutsDirty = true;
}

void FluxProcessor::setLfoShape (int lfo, const LfoShapeData& shape)
{
    lfoShapes[(size_t) lfo] = shape;
    lfoShapes[(size_t) lfo].sanitise();
    updateLut (lfo);
    ++structureVersion;
}

void FluxProcessor::setWavetable (int osc, WavetableData::Ptr table)
{
    if (table == nullptr)
        return;
    {
        const juce::SpinLock::ScopedLockType lock (exchangeLock);
        retiredTables.push_back (tables[(size_t) osc]);
        tables[(size_t) osc] = table;
        pendingTables = tables;
        tablesDirty = true;
    }
    ++structureVersion;
}

WavetableData::Ptr FluxProcessor::getWavetable (int osc) const { return tables[(size_t) osc]; }

void FluxProcessor::setSample (SampleData::Ptr s)
{
    {
        const juce::SpinLock::ScopedLockType lock (exchangeLock);
        retiredSamples.push_back (sample);
        sample = s;
        pendingSample = s;
        tablesDirty = true;
    }
    ++structureVersion;
}

SampleData::Ptr FluxProcessor::getSample() const { return sample; }

EffectsChain::Order FluxProcessor::getFxOrder() const
{
    EffectsChain::Order o;
    for (int i = 0; i < numFxTypes; ++i)
        o[(size_t) i] = fxOrder[(size_t) i].load();
    return o;
}

void FluxProcessor::setFxOrder (const EffectsChain::Order& o)
{
    for (int i = 0; i < numFxTypes; ++i)
        fxOrder[(size_t) i] = o[(size_t) i];
    ++structureVersion;
}

void FluxProcessor::timerCallback()
{
    // Free tables / samples the audio thread no longer holds
    const juce::SpinLock::ScopedLockType lock (exchangeLock);
    retiredTables.erase (std::remove_if (retiredTables.begin(), retiredTables.end(),
                                         [] (const WavetableData::Ptr& p) { return p == nullptr || p.use_count() == 1; }),
                         retiredTables.end());
    retiredSamples.erase (std::remove_if (retiredSamples.begin(), retiredSamples.end(),
                                          [] (const SampleData::Ptr& p) { return p == nullptr || p.use_count() == 1; }),
                          retiredSamples.end());
}

void FluxProcessor::addUiNote (int note, bool on)
{
    auto m = on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note);
    m.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
    uiNotes.addMessageToQueue (m);
}

//==============================================================================
void FluxProcessor::updateClock (int numSamples)
{
    const auto& R = reg();
    double bpm = 120.0;
    hostPlaying = false;

    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            if (const auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 999.0, *b);
            if (const auto ppq = pos->getPpqPosition()) ppqPosition = *ppq;
            hostPlaying = pos->getIsPlaying();
        }
    hostBpm = bpm;

    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    for (int l = 0; l < numLfos; ++l)
    {
        const int sync = (int) std::lround (paramValues[(size_t) R.lfo (l, lfoSync)]);
        const int div = (int) std::lround (paramValues[(size_t) R.lfo (l, lfoDivision)]);
        const double beats = divisionBeats (div, juce::jmax (1, sync));
        const double cycle = sync == 0 ? 1.0 / juce::jmax (0.001f, paramValues[(size_t) R.lfo (l, lfoRate)]) : beats * 60.0 / bpm;
        ctx.lfoCycleSeconds[l] = beats * 60.0 / bpm;

        if (hostPlaying && sync != 0)
            freeLfoPhase[l] = ppqPosition / beats;
        else
            freeLfoPhase[l] += numSamples / (sr * juce::jmax (0.0005, cycle));
        if (freeLfoPhase[l] > 1.0e6) freeLfoPhase[l] = std::fmod (freeLfoPhase[l], 1.0);
        ctx.lfoGlobalPhase[l] = freeLfoPhase[l];
    }

    for (int r = 0; r < numRandoms; ++r)
    {
        const int sync = (int) std::lround (paramValues[(size_t) R.rnd (r, rndSync)]);
        const int div = (int) std::lround (paramValues[(size_t) R.rnd (r, rndDivision)]);
        ctx.rndCycleSeconds[r] = divisionBeats (div, juce::jmax (1, sync)) * 60.0 / bpm;
    }
}

void FluxProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        voices.noteOn (m.getNoteNumber(), m.getFloatVelocity(), ctx);
    else if (m.isNoteOff())
        voices.noteOff (m.getNoteNumber(), ctx);
    else if (m.isController())
    {
        switch (m.getControllerNumber())
        {
            case 1:   modWheel = (float) m.getControllerValue() / 127.0f; break;
            case 64:  voices.setSustain (m.getControllerValue() >= 64); break;
            case 120: voices.killAll(); break;
            case 123: voices.allNotesOff(); break;
            default: break;
        }
    }
    else if (m.isPitchWheel())
        pitchWheel = juce::jlimit (-1.0f, 1.0f, (float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure())
        channelPressure = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())
        voices.polyPressure (m.getNoteNumber(), (float) m.getAfterTouchValue() / 127.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        voices.allNotesOff();

    ctx.modWheel = modWheel;
    ctx.pitchWheel = pitchWheel;
    ctx.channelPressure = channelPressure;
}

void FluxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const auto& R = reg();
    const int numSamples = buffer.getNumSamples();
    const int numParams = R.size();

    // 1. Pick up changes from the message thread (never blocks)
    {
        const juce::SpinLock::ScopedTryLockType lock (exchangeLock);
        if (lock.isLocked())
        {
            if (modTableDirty) { audioModTable = pendingModTable; modTableDirty = false; }
            if (lutsDirty)     { audioLuts = pendingLuts; lutsDirty = false; }
            if (tablesDirty)   { audioTables = pendingTables; audioSample = pendingSample; tablesDirty = false; }
        }
    }

    // 2. Parameter snapshot
    for (int i = 0; i < numParams; ++i)
    {
        const float v = rawParams[(size_t) i]->load (std::memory_order_relaxed);
        paramValues[(size_t) i] = v;
        paramNorm[(size_t) i] = R[i].normalise (v);
    }

    updateClock (numSamples);

    ctx.params = paramValues.data();
    ctx.paramsNorm = paramNorm.data();
    ctx.modTable = &audioModTable;
    for (int o = 0; o < numOscs; ++o) ctx.tables[o] = audioTables[(size_t) o].get();
    ctx.sample = audioSample.get();
    for (int l = 0; l < numLfos; ++l) ctx.luts[l] = &audioLuts[(size_t) l];
    ctx.modWheel = modWheel;
    ctx.pitchWheel = pitchWheel;
    ctx.channelPressure = channelPressure;

    // 3. MIDI (host + on-screen keyboard), sample-accurate
    uiNotes.removeNextBlockOfMessages (midi, numSamples);

    if (synthBuffer.getNumSamples() < numSamples)
        synthBuffer.setSize (2, numSamples, false, true, true);
    synthBuffer.clear (0, numSamples);
    float* L = synthBuffer.getWritePointer (0);
    float* Rr = synthBuffer.getWritePointer (1);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, numSamples, meta.samplePosition);
        if (t > pos)
        {
            voices.render (L + pos, Rr + pos, t - pos, ctx);
            pos = t;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        voices.render (L + pos, Rr + pos, numSamples - pos, ctx);
    midi.clear();

    // 4. Global modulation of FX parameters and master volume (newest voice's sources)
    const auto* newest = voices.getNewestVoice();
    float gl[numModSources] {}, gr[numModSources] {};
    if (newest != nullptr)
    {
        std::copy (newest->getSourcesL(), newest->getSourcesL() + numModSources, gl);
        std::copy (newest->getSourcesR(), newest->getSourcesR() + numModSources, gr);
    }
    for (int m = 0; m < numMacros; ++m)
        gl[srcMacro1 + m] = gr[srcMacro1 + m] = paramValues[(size_t) R.macro (m)];
    gl[srcModWheel] = gr[srcModWheel] = modWheel;
    gl[srcPitchWheel] = gr[srcPitchWheel] = pitchWheel;

    std::copy (paramValues.begin(), paramValues.end(), fxValues.begin());
    std::copy (paramNorm.begin(), paramNorm.end(), fxNorm.begin());
    const int mv = R.voice (vMasterVolume);
    if (audioModTable.numTargets > 0)
    {
        audioModTable.apply (paramNorm.data(), gl, gr, fxValues.data(), fxValuesR.data(), fxNorm.data(), R.fxFirst(), numParams);
        audioModTable.apply (paramNorm.data(), gl, gr, fxValues.data(), fxValuesR.data(), fxNorm.data(), mv, mv + 1);
    }

    // 5. Effects
    effects.process (L, Rr, numSamples, fxValues.data(), getFxOrder(), hostBpm.load());

    // 6. Output
    masterGain.setTargetValue (juce::Decibels::decibelsToGain (fxValues[(size_t) mv], -59.9f));
    float peak = 0.0f, guard = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = masterGain.getNextValue();
        L[i] *= g;
        Rr[i] *= g;
        peak = juce::jmax (peak, std::abs (L[i]), std::abs (Rr[i]));
        guard += L[i] + Rr[i];
    }

    // Safety net: never let NaN / Inf reach the host, and never let it stick in the
    // effect or voice state.
    if (! std::isfinite (guard) || peak > 64.0f)
    {
        juce::FloatVectorOperations::clear (L, numSamples);
        juce::FloatVectorOperations::clear (Rr, numSamples);
        effects.reset();
        voices.killAll();
        peak = 0.0f;
    }

    const int outChannels = buffer.getNumChannels();
    if (outChannels >= 2)
    {
        buffer.copyFrom (0, 0, L, numSamples);
        buffer.copyFrom (1, 0, Rr, numSamples);
        for (int c = 2; c < outChannels; ++c)
            buffer.clear (c, 0, numSamples);
    }
    else if (outChannels == 1)
    {
        buffer.copyFrom (0, 0, L, numSamples, 0.5f);
        buffer.addFrom (0, 0, Rr, numSamples, 0.5f);
    }

    // 7. UI feedback
    ui.outputPeak = juce::jmax (peak, ui.outputPeak.load() * 0.9f);
    ui.activeVoices = voices.getNumActiveVoices();
    ui.voiceActive = newest != nullptr;
    for (int i = 0; i < numParams; ++i)
        ui.modulatedNorm[(size_t) i].store (-1.0f, std::memory_order_relaxed);
    for (int t = 0; t < audioModTable.numTargets; ++t)
    {
        const int p = audioModTable.targets[(size_t) t];
        const float v = (p >= R.fxFirst() || p == mv) ? fxNorm[(size_t) p]
                                                       : (newest != nullptr ? newest->getModulatedNorm()[p] : paramNorm[(size_t) p]);
        ui.modulatedNorm[(size_t) p].store (v, std::memory_order_relaxed);
    }
    for (int o = 0; o < numOscs; ++o)
        ui.wtPos[o] = newest != nullptr ? newest->getWtPosition (o) : -1.0f;
    for (int e = 0; e < numEnvs; ++e)
    {
        ui.envValue[e] = newest != nullptr ? newest->getEnvelope (e).getValue() : 0.0f;
        ui.envStage[e] = newest != nullptr ? (int) newest->getEnvelope (e).getStage() : 0;
    }
    for (int l = 0; l < numLfos; ++l)
    {
        ui.lfoValue[l] = newest != nullptr ? gl[srcLfo1 + l] : -1.0f;
        ui.lfoPhase[l] = newest != nullptr ? (float) (newest->getLfoPhase (l) - std::floor (newest->getLfoPhase (l))) : -1.0f;
    }
    for (int r = 0; r < numRandoms; ++r)
        ui.rndValue[r] = newest != nullptr ? gl[srcRnd1 + r] : -1.0f;
}

//==============================================================================
Patch FluxProcessor::capturePatch() const
{
    auto p = Patch::init();
    const auto& R = reg();
    for (int i = 0; i < R.size(); ++i)
        p.values[(size_t) i] = rawParams[(size_t) i]->load();
    p.tables = tables;
    p.sample = sample;
    p.mods = modMatrix.getRoutings();
    p.lfoShapes = lfoShapes;
    p.fxOrder = getFxOrder();
    p.name = presetName;
    p.author = presetAuthor;
    p.category = presetCategory;
    p.description = presetDescription;
    p.tags = presetTags;
    p.macroNames = macroNames;
    return p;
}

void FluxProcessor::applyPatch (const Patch& p)
{
    const auto& R = reg();
    for (int i = 0; i < R.size(); ++i)
        if (auto* param = apvts.getParameter (R[i].id))
            param->setValueNotifyingHost (R[i].normalise (p.values[(size_t) i]));

    for (int o = 0; o < numOscs; ++o)
        setWavetable (o, p.tables[(size_t) o] != nullptr ? p.tables[(size_t) o] : defaultWavetable());
    setSample (p.sample);
    modMatrix.setRoutings (p.mods);
    for (int l = 0; l < numLfos; ++l)
        setLfoShape (l, p.lfoShapes[(size_t) l]);
    setFxOrder (p.fxOrder);

    presetName = p.name;
    presetAuthor = p.author;
    presetCategory = p.category;
    presetDescription = p.description;
    presetTags = p.tags;
    macroNames = p.macroNames;
    ++patchVersion;
}

void FluxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto patch = capturePatch();
    auto json = FluxPreset::toString (patch);

    juce::MemoryOutputStream out (destData, false);
    out.writeString (stateMagic);
    out.writeString (presetFile.getFullPathName());
    {
        juce::GZIPCompressorOutputStream zip (out, 6);
        zip.writeString (json);
    }
}

void FluxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::MemoryInputStream in (data, (size_t) sizeInBytes, false);
    if (in.readString() != stateMagic)
        return;

    const auto file = in.readString();
    juce::GZIPDecompressorInputStream zip (in);
    const auto json = zip.readString();

    Patch patch;
    juce::String error;
    if (FluxPreset::fromString (json, patch, error))
    {
        applyPatch (patch);
        presetFile = juce::File::isAbsolutePath (file) ? juce::File (file) : juce::File();
    }
}

juce::AudioProcessorEditor* FluxProcessor::createEditor()
{
    return new FluxEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FluxProcessor();
}
