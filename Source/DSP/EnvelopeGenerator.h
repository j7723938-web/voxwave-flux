#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

namespace flux
{
/** DAHDSR envelope with curved attack / decay / release segments.

    Curve c in [-1, 1]: 0 = linear, > 0 = fast start (concave), < 0 = slow start.
    Uses a rational curve (one division per sample), cheap enough to run the amp
    envelope per sample on a MacBook Air. advance(n) steps n samples at once for
    the modulation envelopes, which are only read at control rate. */
class EnvelopeGenerator
{
public:
    enum Stage { Idle, Delay, Attack, Hold, Decay, Sustain, Release };

    struct Params
    {
        float delay = 0, attack = 0.002f, hold = 0, decay = 0.5f, sustain = 1, release = 0.2f;
        float attackCurve = 0, decayCurve = 0, releaseCurve = 0;
    };

    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; }

    void setParams (const Params& p) noexcept
    {
        params = p;
        attackB  = curveToB (p.attackCurve);
        decayB   = curveToB (p.decayCurve);
        releaseB = curveToB (p.releaseCurve);
        sustain  = juce::jlimit (0.0f, 1.0f, p.sustain);
        updateIncrement();
    }

    /** Starts from the current value (no click when retriggered). */
    void noteOn() noexcept
    {
        startLevel = value;
        enter (params.delay > 0.0f ? Delay : Attack);
    }

    void noteOff() noexcept
    {
        if (stage != Idle && stage != Release)
        {
            startLevel = value;
            enter (Release);
        }
    }

    /** Immediate stop (voice steal). */
    void kill() noexcept { stage = Idle; value = 0.0f; }

    bool isActive() const noexcept      { return stage != Idle; }
    bool isReleasing() const noexcept   { return stage == Release; }
    Stage getStage() const noexcept     { return stage; }
    float getValue() const noexcept     { return value; }

    /** Advances one sample and returns the new value. */
    inline float tick() noexcept { return advance (1); }

    float advance (int numSamples) noexcept
    {
        float remaining = (float) numSamples;

        while (remaining > 0.0f)
        {
            switch (stage)
            {
                case Idle:    value = 0.0f; return value;
                case Sustain: value = sustain; return value;
                default: break;
            }

            const float stepsLeft = (1.0f - t) / inc;
            if (stepsLeft > remaining)
            {
                t += inc * remaining;
                remaining = 0.0f;
            }
            else
            {
                t = 1.0f;
                remaining -= juce::jmax (stepsLeft, 0.0f);
            }

            switch (stage)
            {
                case Delay:   value = startLevel * (1.0f - t); break;
                case Attack:  value = startLevel + (1.0f - startLevel) * shape (t, attackB); break;
                case Hold:    value = 1.0f; break;
                case Decay:   value = 1.0f - (1.0f - sustain) * shape (t, decayB); break;
                case Release: value = startLevel * (1.0f - shape (t, releaseB)); break;
                default: break;
            }

            if (t >= 1.0f)
            {
                switch (stage)
                {
                    case Delay:   startLevel = 0.0f; enter (Attack); break;
                    case Attack:  enter (params.hold > 0.0f ? Hold : Decay); break;
                    case Hold:    enter (Decay); break;
                    case Decay:   enter (Sustain); value = sustain; break;
                    case Release: enter (Idle); value = 0.0f; break;
                    default: break;
                }
            }
        }

        return value;
    }

    /** Curve shape used by the envelope (also for drawing). */
    static float shape (float t, float b) noexcept { return t * (1.0f + b) / (1.0f + b * t); }
    static float curveToB (float c) noexcept      { return std::exp2 (juce::jlimit (-1.0f, 1.0f, c) * 4.4f) - 1.0f; }

private:
    void enter (Stage s) noexcept
    {
        stage = s;
        t = 0.0f;
        updateIncrement();
    }

    void updateIncrement() noexcept
    {
        float seconds = 0.0f;
        switch (stage)
        {
            case Delay:   seconds = params.delay; break;
            case Attack:  seconds = params.attack; break;
            case Hold:    seconds = params.hold; break;
            case Decay:   seconds = params.decay; break;
            case Release: seconds = params.release; break;
            default:      seconds = 1.0f; break;
        }
        // Minimum 0.3 ms per segment avoids clicks
        inc = 1.0f / juce::jmax (1.0f, juce::jmax (seconds, 0.0003f) * sr);
    }

    Params params;
    float sr = 44100.0f;
    Stage stage = Idle;
    float t = 0.0f, inc = 0.001f, value = 0.0f, startLevel = 0.0f, sustain = 1.0f;
    float attackB = 0, decayB = 0, releaseB = 0;
};
}
