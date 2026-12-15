#include "VoiceManager.h"

namespace flux
{
//==============================================================================
void Voice::prepare (double sampleRate, int numParams, int voiceIndex)
{
    sr = sampleRate;
    index = voiceIndex;
    rng.setSeed ((juce::int64) (voiceIndex * 7919 + 17));

    for (auto& o : oscs) o.prepare (sampleRate);
    sub.prepare (sampleRate);
    noise.prepare (sampleRate);
    for (auto& f : filters) f.prepare (sampleRate);
    for (auto& e : envs) e.prepare (sampleRate);
    for (auto& l : lfos) l.prepare (sampleRate);
    for (auto& r : rnds) r.prepare (sampleRate);

    vals.assign ((size_t) numParams, 0.0f);
    valsR.assign ((size_t) numParams, 0.0f);
    valsNorm.assign ((size_t) numParams, 0.0f);
    active = false;
}

void Voice::start (int newNote, float vel, float glideFrom, bool retrigger, uint64_t newOrder, const SynthContext& ctx)
{
    const auto& R = reg();
    const bool wasActive = active && ! stealing;

    note = newNote;
    velocity = vel;
    order = newOrder;
    keyDown = true;
    stealing = false;
    stealGain = 1.0f;
    sustainedByPedal = false;
    noteRandom = rng.nextFloat();

    const float sens = ctx.params[R.voice (vVelocity)];
    ampGain = 1.0f - sens + sens * vel;

    std::copy (ctx.params, ctx.params + vals.size(), vals.begin());
    std::copy (ctx.params, ctx.params + valsR.size(), valsR.begin());
    std::copy (ctx.paramsNorm, ctx.paramsNorm + valsNorm.size(), valsNorm.begin());

    const float glideTime = ctx.params[R.voice (vGlide)];
    glideTarget = (float) newNote;
    if (glideFrom >= 0.0f && glideTime > 0.0005f)
    {
        glideStart = wasActive ? pitch : glideFrom;
        glideTotal = glideRemaining = juce::jmax (1, (int) (glideTime * sr));
        pitch = glideStart;
    }
    else
    {
        pitch = glideTarget;
        glideRemaining = 0;
    }

    if (retrigger || ! wasActive)
    {
        if (! wasActive)
        {
            polyPressure = 0.0f;
            for (auto& f : filters) f.reset();
            for (auto& e : envs) e.kill();
        }

        for (int o = 0; o < numOscs; ++o)
            oscs[(size_t) o].noteOn (ctx.params[R.osc (o, oscPhase)], ctx.params[R.osc (o, oscRandPhase)], rng);
        sub.noteOn();
        const bool isSample = (int) std::lround (ctx.params[R.noise (noiseType)]) == noiseSample;
        noise.noteOn (rng, ctx.sample, isSample ? ctx.params[R.noise (noiseColor)] : 0.0f);

        // Prime the modulators so the first block already sees correct values
        updateModulation (ctx);
        configure (ctx, controlBlock);

        for (int i = 0; i < numLfos; ++i)
            lfos[(size_t) i].noteOn (lfoSettings[(size_t) i], rng);
        for (auto& r : rnds)
            r.noteOn (rng);
        for (auto& e : envs)
            e.noteOn();
    }

    active = true;
}

void Voice::changeNote (int newNote, float vel, bool glide, bool retrigger, uint64_t newOrder, const SynthContext& ctx)
{
    start (newNote, vel, glide ? pitch : -1.0f, retrigger, newOrder, ctx);
}

void Voice::release()
{
    keyDown = false;
    for (auto& e : envs)
        e.noteOff();
}

void Voice::steal()
{
    if (! active) return;
    stealing = true;
    keyDown = false;
    stealStep = 1.0f / (float) juce::jmax (1.0, 0.004 * sr);   // 4 ms fade
}

void Voice::killNow()
{
    active = false;
    keyDown = false;
    stealing = false;
    for (auto& e : envs) e.kill();
}

//==============================================================================
void Voice::updateModulation (const SynthContext& ctx)
{
    const auto& R = reg();

    for (int i = 0; i < numEnvs; ++i)
        srcL[(size_t) (srcEnv1 + i)] = srcR[(size_t) (srcEnv1 + i)] = envs[(size_t) i].getValue();
    for (int i = 0; i < numLfos; ++i)
    {
        srcL[(size_t) (srcLfo1 + i)] = lfos[(size_t) i].getL();
        srcR[(size_t) (srcLfo1 + i)] = lfos[(size_t) i].getR();
    }
    for (int i = 0; i < numRandoms; ++i)
    {
        srcL[(size_t) (srcRnd1 + i)] = rnds[(size_t) i].getL();
        srcR[(size_t) (srcRnd1 + i)] = rnds[(size_t) i].getR();
    }

    auto setBoth = [this] (int s, float value) { srcL[(size_t) s] = srcR[(size_t) s] = value; };
    setBoth (srcVelocity, velocity);
    setBoth (srcNote, (float) note / 127.0f);
    setBoth (srcAftertouch, juce::jmax (polyPressure, ctx.channelPressure));
    setBoth (srcModWheel, ctx.modWheel);
    setBoth (srcPitchWheel, ctx.pitchWheel);
    for (int m = 0; m < numMacros; ++m)
        setBoth (srcMacro1 + m, ctx.params[R.macro (m)]);
    setBoth (srcNoteRandom, noteRandom);

    if (ctx.modTable != nullptr && ctx.modTable->numTargets > 0)
        ctx.modTable->apply (ctx.paramsNorm, srcL.data(), srcR.data(), vals.data(), valsR.data(), valsNorm.data(), 0, R.fxFirst());
}

void Voice::configure (const SynthContext& ctx, int blockLength)
{
    const auto& R = reg();
    const float* v = vals.data();
    const float* vr = valsR.data();
    auto vi = [v] (int i) { return (int) std::lround (v[i]); };

    // Glide
    if (glideRemaining > 0)
    {
        glideRemaining = juce::jmax (0, glideRemaining - blockLength);
        pitch = glideTarget + (glideStart - glideTarget) * (float) glideRemaining / (float) glideTotal;
    }
    else
    {
        pitch = glideTarget;
    }

    const float bend = ctx.pitchWheel * v[R.voice (vBendRange)];
    const float basePitch = pitch + v[R.voice (vTune)] + bend;
    const float keyOctaves = (pitch - 60.0f) / 12.0f;

    // Envelopes
    for (int e = 0; e < numEnvs; ++e)
    {
        EnvelopeGenerator::Params p;
        p.delay = v[R.env (e, envDelay)];
        p.attack = v[R.env (e, envAttack)];
        p.hold = v[R.env (e, envHold)];
        p.decay = v[R.env (e, envDecay)];
        p.sustain = v[R.env (e, envSustain)];
        p.release = v[R.env (e, envRelease)];
        p.attackCurve = v[R.env (e, envAttackCurve)];
        p.decayCurve = v[R.env (e, envDecayCurve)];
        p.releaseCurve = v[R.env (e, envReleaseCurve)];
        envs[(size_t) e].setParams (p);
    }

    // LFO settings
    for (int l = 0; l < numLfos; ++l)
    {
        auto& s = lfoSettings[(size_t) l];
        s.shape = vi (R.lfo (l, lfoShape));
        s.mode = vi (R.lfo (l, lfoMode));
        const int sync = vi (R.lfo (l, lfoSync));
        s.cycleSeconds = sync == 0 ? 1.0 / juce::jmax (0.001f, v[R.lfo (l, lfoRate)]) : ctx.lfoCycleSeconds[l];
        s.phaseOffset = v[R.lfo (l, lfoPhase)];
        s.fade = v[R.lfo (l, lfoFade)];
        s.delay = v[R.lfo (l, lfoDelay)];
        s.stereo = v[R.lfo (l, lfoStereo)];
        s.smooth = v[R.lfo (l, lfoSmooth)];
        s.customLut = ctx.luts[l];
        s.globalPhase = ctx.lfoGlobalPhase[l];
    }

    // Oscillators
    routing = vi (R.routing());
    for (int o = 0; o < numOscs; ++o)
    {
        oscEnabled[o] = v[R.osc (o, oscOn)] >= 0.5f;
        oscDestination[o] = vi (R.osc (o, flux::oscDest));
        warpSrc[o] = vi (R.osc (o, oscWarpSrc));
        if (routing == routeSplit && o < 2)
            oscDestination[o] = o == 0 ? destFilterA : destFilterB;

        if (! oscEnabled[o])
            continue;

        WavetableOscillator::Params p;
        p.wtPos = v[R.osc (o, oscWtPos)];
        p.level = v[R.osc (o, oscLevel)];
        p.pan = v[R.osc (o, oscPan)];
        p.pitch = basePitch + 12.0f * (float) vi (R.osc (o, oscOctave)) + v[R.osc (o, oscSemi)] + v[R.osc (o, oscFine)] * 0.01f;
        p.unison = vi (R.osc (o, oscUnison));
        p.detune = v[R.osc (o, oscDetune)];
        p.blend = v[R.osc (o, oscBlend)];
        p.spread = v[R.osc (o, oscSpread)];
        p.specMode = vi (R.osc (o, oscSpecMode));
        p.specAmt = v[R.osc (o, oscSpecAmt)];
        p.warpMode = vi (R.osc (o, oscWarpMode));
        p.warpAmt = v[R.osc (o, oscWarpAmt)];
        oscs[(size_t) o].update (p, ctx.tables[o], *ctx.fft, blockLength);
    }

    // Sub
    subEnabled = v[R.sub (subOn)] >= 0.5f;
    subDestination = vi (R.sub (flux::subDest));
    if (subEnabled)
    {
        const float level = v[R.sub (subLevel)];
        sub.set (vi (R.sub (subShape)), basePitch + 12.0f * (float) vi (R.sub (subOctave)), level * level, v[R.sub (subPan)]);
    }

    // Noise
    noiseEnabled = v[R.noise (noiseOn)] >= 0.5f;
    noiseDestination = vi (R.noise (flux::noiseDest));
    if (noiseEnabled)
    {
        NoiseEngine::Params p;
        p.type = vi (R.noise (noiseType));
        p.color = v[R.noise (noiseColor)];
        p.width = v[R.noise (noiseWidth)];
        p.level = v[R.noise (noiseLevel)];
        p.pan = v[R.noise (noisePan)];
        const bool keytrack = v[R.noise (noiseKeytrack)] >= 0.5f;
        p.rate = std::exp2 ((v[R.noise (noisePitch)] + (keytrack ? basePitch - 60.0f : 0.0f)) / 12.0f);
        p.lowpass = v[R.noise (noiseLowPass)];
        p.highpass = v[R.noise (noiseHighPass)];
        p.loop = v[R.noise (noiseLoop)] >= 0.5f;
        noise.setParams (p, ctx.sample);
    }

    // Filters
    for (int f = 0; f < numFilters; ++f)
    {
        filterEnabled[f] = v[R.filter (f, filtOn)] >= 0.5f;
        if (! filterEnabled[f])
            continue;

        const int cut = R.filter (f, filtCutoff);
        const float track = std::exp2 (v[R.filter (f, filtKeytrack)] * keyOctaves);
        filters[(size_t) f].setParams (vi (R.filter (f, filtType)), v[cut] * track, vr[cut] * track,
                                       v[R.filter (f, filtResonance)], v[R.filter (f, filtDrive)], v[R.filter (f, filtMorph)]);
        filterMix[f] = v[R.filter (f, filtMix)];
    }
}

//==============================================================================
void Voice::render (float* outL, float* outR, int numSamples, const SynthContext& ctx)
{
    if (! active)
        return;

    const auto& R = reg();
    std::copy (ctx.params, ctx.params + vals.size(), vals.begin());
    std::copy (ctx.params, ctx.params + valsR.size(), valsR.begin());
    std::copy (ctx.paramsNorm, ctx.paramsNorm + valsNorm.size(), valsNorm.begin());

    int pos = 0;
    while (pos < numSamples && active)
    {
        const int m = juce::jmin (controlBlock, numSamples - pos);

        updateModulation (ctx);
        configure (ctx, m);

        // Modulators for the next block
        for (int e = 1; e < numEnvs; ++e)
            envs[(size_t) e].advance (m);
        for (int l = 0; l < numLfos; ++l)
            lfos[(size_t) l].advance (m, lfoSettings[(size_t) l]);
        for (int r = 0; r < numRandoms; ++r)
        {
            const int style = (int) std::lround (vals[(size_t) R.rnd (r, rndStyle)]);
            const bool synced = vals[(size_t) R.rnd (r, rndSync)] >= 0.5f;
            const double cycle = synced ? ctx.rndCycleSeconds[r] : 1.0 / juce::jmax (0.001f, vals[(size_t) R.rnd (r, rndRate)]);
            rnds[(size_t) r].advance (m, style, cycle, vals[(size_t) R.rnd (r, rndStereo)] >= 0.5f);
        }

        const bool serial = routing == routeSerial;
        float* dstL = outL + pos;
        float* dstR = outR + pos;

        for (int i = 0; i < m; ++i)
        {
            const float amp = envs[0].tick();

            const float monos[5] { oscs[0].getLastMono(), oscs[1].getLastMono(), oscs[2].getLastMono(),
                                   sub.getLast(), noise.getLast() };

            float aL = 0, aR = 0, bL = 0, bR = 0, dL = 0, dR = 0;
            auto route = [&] (int dest, float l, float r)
            {
                switch (dest)
                {
                    case destFilterA: aL += l; aR += r; break;
                    case destFilterB: bL += l; bR += r; break;
                    case destBoth:    aL += l; aR += r; if (! serial) { bL += l; bR += r; } break;
                    default:          dL += l; dR += r; break;
                }
            };

            for (int o = 0; o < numOscs; ++o)
            {
                if (! oscEnabled[o]) continue;
                float l, r;
                oscs[(size_t) o].tick (monos[juce::jlimit (0, 4, warpSrc[o])], l, r);
                route (oscDestination[o], l, r);
            }

            if (subEnabled)
            {
                const float s = sub.tick();
                route (subDestination, s * sub.getGainL(), s * sub.getGainR());
            }

            if (noiseEnabled)
            {
                float l, r;
                noise.tick (l, r);
                route (noiseDestination, l, r);
            }

            // Filter A
            if (filterEnabled[0])
            {
                float l = aL, r = aR;
                filters[0].process (l, r);
                aL += filterMix[0] * (l - aL);
                aR += filterMix[0] * (r - aR);
            }

            float outSL, outSR;
            if (serial)
            {
                float l = aL + bL, r = aR + bR;
                if (filterEnabled[1])
                {
                    float wl = l, wr = r;
                    filters[1].process (wl, wr);
                    l += filterMix[1] * (wl - l);
                    r += filterMix[1] * (wr - r);
                }
                outSL = l; outSR = r;
            }
            else
            {
                if (filterEnabled[1])
                {
                    float wl = bL, wr = bR;
                    filters[1].process (wl, wr);
                    bL += filterMix[1] * (wl - bL);
                    bR += filterMix[1] * (wr - bR);
                }
                outSL = aL + bL; outSR = aR + bR;
            }

            float gain = amp * ampGain;
            if (stealing)
            {
                stealGain -= stealStep;
                if (stealGain <= 0.0f)
                {
                    active = false;
                    break;
                }
                gain *= stealGain;
            }

            dstL[i] += (outSL + dL) * gain;
            dstR[i] += (outSR + dR) * gain;
        }

        pos += m;

        if (! envs[0].isActive())
            active = false;
    }
}

//==============================================================================
void VoiceManager::prepare (double sampleRate, int numParams)
{
    for (int i = 0; i < numVoiceSlots; ++i)
        voices[(size_t) i].prepare (sampleRate, numParams, i);
    heldNotes.clear();
    monoVoice = nullptr;
    lastNote = -1;
}

Voice* VoiceManager::findFreeSlot()
{
    for (auto& v : voices)
        if (! v.isActive())
            return &v;

    // Everything busy (fading voices included): take the oldest
    Voice* oldest = &voices[0];
    for (auto& v : voices)
        if (v.getOrder() < oldest->getOrder())
            oldest = &v;
    oldest->killNow();
    return oldest;
}

void VoiceManager::startPoly (int note, float velocity, const SynthContext& ctx)
{
    const auto& R = reg();
    const int polyphony = juce::jlimit (1, 32, (int) std::lround (ctx.params[R.voice (vPolyphony)]));
    const bool glideAlways = (int) std::lround (ctx.params[R.voice (vGlideMode)]) == 0;

    // Same note still sounding (e.g. in its release): fade it out
    for (auto& v : voices)
        if (v.isActive() && ! v.isStolen() && v.getNote() == note)
            v.steal();

    int playing = 0;
    for (auto& v : voices)
        if (v.isActive() && ! v.isStolen())
            ++playing;

    while (playing >= polyphony)
    {
        // Steal: released voices first (oldest), then the oldest held voice
        Voice* victim = nullptr;
        for (auto& v : voices)
            if (v.isActive() && ! v.isStolen() && v.isReleasing() && (victim == nullptr || v.getOrder() < victim->getOrder()))
                victim = &v;
        if (victim == nullptr)
            for (auto& v : voices)
                if (v.isActive() && ! v.isStolen() && (victim == nullptr || v.getOrder() < victim->getOrder()))
                    victim = &v;
        if (victim == nullptr)
            break;
        victim->steal();
        --playing;
    }

    auto* voice = findFreeSlot();
    const float glideFrom = (glideAlways && lastNote >= 0) ? (float) lastNote : -1.0f;
    voice->start (note, velocity, glideFrom, true, ++counter, ctx);
}

void VoiceManager::noteOn (int note, float velocity, const SynthContext& ctx)
{
    const auto& R = reg();
    const int mode = (int) std::lround (ctx.params[R.voice (vMode)]);
    const bool glideAlways = (int) std::lround (ctx.params[R.voice (vGlideMode)]) == 0;

    if (mode == 0)
    {
        if (monoVoice != nullptr) { monoVoice = nullptr; }
        startPoly (note, velocity, ctx);
        lastNote = note;
        return;
    }

    // Mono / Legato
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
    heldNotes.push_back (note);

    const bool legato = mode == 2;
    if (monoVoice != nullptr && monoVoice->isActive() && ! monoVoice->isStolen())
    {
        const bool overlapping = monoVoice->isKeyDown();
        const bool glide = glideAlways || overlapping;
        const bool retrigger = ! (legato && overlapping);
        monoVoice->changeNote (note, velocity, glide, retrigger, ++counter, ctx);
    }
    else
    {
        // Make sure no other voice is left from poly mode
        for (auto& v : voices)
            if (v.isActive()) v.steal();
        monoVoice = findFreeSlot();
        const float glideFrom = (glideAlways && lastNote >= 0) ? (float) lastNote : -1.0f;
        monoVoice->start (note, velocity, glideFrom, true, ++counter, ctx);
    }
    lastNote = note;
}

void VoiceManager::noteOff (int note, const SynthContext& ctx)
{
    const auto& R = reg();
    const int mode = (int) std::lround (ctx.params[R.voice (vMode)]);

    if (mode != 0 && monoVoice != nullptr)
    {
        const bool wasTop = ! heldNotes.empty() && heldNotes.back() == note;
        heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());

        if (wasTop && ! heldNotes.empty() && monoVoice->isActive())
        {
            const int previous = heldNotes.back();
            monoVoice->changeNote (previous, 1.0f, true, mode == 1, ++counter, ctx);
            lastNote = previous;
            return;
        }

        if (heldNotes.empty() && monoVoice->getNote() == note)
        {
            if (sustain) monoVoice->sustainedByPedal = true;
            else         monoVoice->release();
        }
        return;
    }

    for (auto& v : voices)
    {
        if (v.isActive() && v.isKeyDown() && v.getNote() == note)
        {
            if (sustain) v.sustainedByPedal = true;
            else         v.release();
        }
    }
}

void VoiceManager::setSustain (bool down)
{
    sustain = down;
    if (! down)
        for (auto& v : voices)
            if (v.sustainedByPedal)
            {
                v.sustainedByPedal = false;
                v.release();
            }
}

void VoiceManager::polyPressure (int note, float value)
{
    for (auto& v : voices)
        if (v.isActive() && v.getNote() == note)
            v.polyPressure = value;
}

void VoiceManager::allNotesOff()
{
    heldNotes.clear();
    for (auto& v : voices)
        if (v.isActive())
            v.release();
}

void VoiceManager::killAll()
{
    heldNotes.clear();
    monoVoice = nullptr;
    for (auto& v : voices)
        v.killNow();
}

void VoiceManager::render (float* outL, float* outR, int numSamples, const SynthContext& ctx)
{
    for (auto& v : voices)
        v.render (outL, outR, numSamples, ctx);
}

const Voice* VoiceManager::getNewestVoice() const noexcept
{
    const Voice* newest = nullptr;
    for (const auto& v : voices)
        if (v.isActive() && ! v.isStolen() && (newest == nullptr || v.getOrder() > newest->getOrder()))
            newest = &v;
    return newest;
}

int VoiceManager::getNumActiveVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices)
        if (v.isActive()) ++n;
    return n;
}
}
