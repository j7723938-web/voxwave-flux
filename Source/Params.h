#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

/** Central parameter registry.

    Every automatable parameter of VoxWave Flux is described once here: ID, range,
    display unit, where it lives in the .flux JSON and whether it can be a
    modulation target. DSP code addresses parameters by integer index (fast), the
    host/UI by string ID. Index helpers (osc(), filter(), ...) map a field of a
    module to the flat index. */
namespace flux
{
    enum class Kind { Float, Int, Choice, Bool };

    enum class Unit
    {
        None, Percent, BipolarPercent, Hz, Seconds, Milliseconds, Decibels,
        Semitones, Cents, Pan, Ratio, Count, Choice, Toggle
    };

    struct ParamDef
    {
        juce::String id, name, shortName;
        Kind kind = Kind::Float;
        Unit unit = Unit::None;
        float min = 0.0f, max = 1.0f, def = 0.0f;
        float centre = 0.0f;               // skew so that this value sits mid-range (0 = linear)
        float step = 0.0f;
        juce::StringArray choices;
        bool modulatable = false;

        // .flux JSON location: settings.<group>[index].<key>; FX params use fxType
        juce::String group, key;
        int groupIndex = -1;
        juce::String fxType;

        juce::NormalisableRange<float> range;   // built from the fields above

        juce::String format (float value) const;
        float normalise (float v) const noexcept    { return range.convertTo0to1 (juce::jlimit (min, max, v)); }
        float denormalise (float n) const noexcept  { return range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n)); }
    };

    //==========================================================================
    enum OscField    { oscOn, oscWtPos, oscLevel, oscPan, oscOctave, oscSemi, oscFine, oscPhase, oscRandPhase,
                       oscUnison, oscDetune, oscBlend, oscSpread, oscSpecMode, oscSpecAmt, oscWarpMode,
                       oscWarpAmt, oscWarpSrc, oscDest, oscFieldCount };
    enum SubField    { subOn, subShape, subOctave, subLevel, subPan, subDest, subFieldCount };
    enum NoiseField  { noiseOn, noiseType, noiseLevel, noisePan, noiseWidth, noiseColor, noisePitch, noiseKeytrack,
                       noiseLoop, noiseLowPass, noiseHighPass, noiseDest, noiseFieldCount };
    enum FilterField { filtOn, filtType, filtCutoff, filtResonance, filtDrive, filtMorph, filtMix, filtKeytrack, filterFieldCount };
    enum EnvField    { envDelay, envAttack, envHold, envDecay, envSustain, envRelease, envAttackCurve, envDecayCurve,
                       envReleaseCurve, envFieldCount };
    enum LfoField    { lfoShape, lfoRate, lfoSync, lfoDivision, lfoMode, lfoPhase, lfoFade, lfoDelay, lfoStereo,
                       lfoSmooth, lfoFieldCount };
    enum RndField    { rndStyle, rndRate, rndSync, rndDivision, rndStereo, rndFieldCount };
    enum VoiceField  { vPolyphony, vMode, vGlide, vGlideMode, vBendRange, vVelocity, vTune, vMasterVolume, voiceFieldCount };

    enum FxType { fxEQ, fxDistortion, fxChorus, fxPhaser, fxFlanger, fxDelay, fxReverb, fxCompressor, fxFilter,
                  fxLimiter, numFxTypes };

    enum EqField      { eqOn, eqLowFreq, eqLowGain, eqMidFreq, eqMidGain, eqMidQ, eqHighFreq, eqHighGain };
    enum DistField    { distOn, distType, distDrive, distTone, distMix };
    enum ChorusField  { choOn, choRate, choDepth, choDelay, choFeedback, choVoices, choMix };
    enum PhaserField  { phsOn, phsRate, phsDepth, phsCentre, phsFeedback, phsMix };
    enum FlangerField { flgOn, flgRate, flgDepth, flgDelay, flgFeedback, flgMix };
    enum DelayField   { dlyOn, dlySync, dlyDivision, dlyTime, dlyMode, dlyFeedback, dlyTone, dlyMix };
    enum ReverbField  { revOn, revSize, revDecay, revDamping, revWidth, revPreDelay, revMix };
    enum CompField    { cmpOn, cmpThreshold, cmpRatio, cmpAttack, cmpRelease, cmpMakeup };
    enum FxFiltField  { fflOn, fflType, fflCutoff, fflResonance, fflMix };
    enum LimiterField { limOn, limMode, limInput, limCeiling, limRelease };

    constexpr int numOscs = 3, numFilters = 2, numEnvs = 4, numLfos = 4, numRandoms = 2, numMacros = 4;

    //==========================================================================
    class Registry
    {
    public:
        static const Registry& get();

        const std::vector<ParamDef>& defs() const noexcept   { return params; }
        int size() const noexcept                            { return (int) params.size(); }
        const ParamDef& operator[] (int i) const noexcept    { return params[(size_t) i]; }
        int indexOf (const juce::String& id) const;          // -1 if unknown

        int osc (int o, OscField f) const noexcept       { return oscBase[o] + f; }
        int sub (SubField f) const noexcept              { return subBase + f; }
        int noise (NoiseField f) const noexcept          { return noiseBase + f; }
        int filter (int i, FilterField f) const noexcept { return filterBase[i] + f; }
        int env (int i, EnvField f) const noexcept       { return envBase[i] + f; }
        int lfo (int i, LfoField f) const noexcept       { return lfoBase[i] + f; }
        int rnd (int i, RndField f) const noexcept       { return rndBase[i] + f; }
        int macro (int i) const noexcept                 { return macroBase + i; }
        int voice (VoiceField f) const noexcept          { return voiceBase + f; }
        int fx (FxType t, int field) const noexcept      { return fxBase[t] + field; }
        int fxFieldCount (FxType t) const noexcept       { return fxCount[t]; }
        int routing() const noexcept                     { return routingIndex; }

        /** Index range [first, end) of all FX parameters (for global modulation). */
        int fxFirst() const noexcept                     { return fxBase[0]; }
        int fxEnd() const noexcept                       { return size(); }

        juce::AudioProcessorValueTreeState::ParameterLayout createLayout() const;

    private:
        Registry();
        int add (ParamDef);

        std::vector<ParamDef> params;
        std::unordered_map<juce::String, int> byId;
        int oscBase[numOscs] {}, subBase = 0, noiseBase = 0, filterBase[numFilters] {}, routingIndex = 0,
            envBase[numEnvs] {}, lfoBase[numLfos] {}, rndBase[numRandoms] {}, macroBase = 0, voiceBase = 0,
            fxBase[numFxTypes] {}, fxCount[numFxTypes] {};
    };

    inline const Registry& reg() { return Registry::get(); }

    //==========================================================================
    // Choice lists
    const juce::StringArray& spectralModeNames();
    const juce::StringArray& warpModeNames();
    const juce::StringArray& filterTypeNames();
    const juce::StringArray& noiseTypeNames();
    const juce::StringArray& lfoShapeNames();
    const juce::StringArray& divisionNames();
    const juce::StringArray& delayDivisionNames();
    const juce::StringArray& fxTypeNames();          // display names
    const juce::StringArray& fxTypeKeys();           // JSON keys ("eq", "distortion", ...)

    /** Length in quarter notes of an LFO division (index into divisionNames) with sync style
        1 = straight, 2 = dotted, 3 = triplet. */
    double divisionBeats (int division, int syncStyle);
    double delayDivisionBeats (int division);

    /** "Lowpass 24" -> "lowpass_24" */
    juce::String toKey (const juce::String& displayName);

    enum SpectralMode { specOff, specVocode, specFormantScale, specHarmonicStretch, specInharmonicStretch, specSmear,
                        specRandomAmp, specLowpass, specHighpass, specPhaseDisperse, specShepard, specTimeSkew, numSpectralModes };
    enum WarpMode     { warpOff, warpSync, warpFormant, warpQuantize, warpBend, warpSqueeze, warpPulseWidth, warpMirror,
                        warpFM, warpAM, warpRM, numWarpModes };
    enum NoiseType    { noiseWhite, noisePink, noiseBrown, noiseBlue, noiseViolet, noiseCrackle, noiseStatic,
                        noiseDigital, noiseSample, numNoiseTypes };
    enum LfoShape     { shapeSine, shapeTriangle, shapeSawUp, shapeSawDown, shapeSquare, shapeSampleHold, shapeRandom,
                        shapeCustom };
    enum Dest         { destFilterA, destFilterB, destBoth, destDirect };
    enum Routing      { routeSerial, routeParallel, routeSplit };
}
