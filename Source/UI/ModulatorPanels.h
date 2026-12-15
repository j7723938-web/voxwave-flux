#pragma once

#include "Widgets.h"

namespace flux::ui
{
//==============================================================================
/** DAHDSR curve of one envelope. Drag a segment up / down to bend its curve,
    double-click a segment to straighten it. Shows the newest voice's position. */
class EnvelopeDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    EnvelopeDisplay (EditorContext&, int env);
    void setEnvelope (int e) { env = e; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverSegment = -1; repaint(); }
    void update();

private:
    struct Geometry
    {
        float x[6] {};   // start of delay, attack, hold, decay, sustain, release; end
        float end = 0;
        float total = 0;
    };
    Geometry geometry (juce::Rectangle<float> area) const;
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (6.0f, 8.0f); }
    int segmentAt (float x) const;
    juce::RangedAudioParameter* curveParam (int segment) const;
    float value (EnvField f) const;

    EditorContext& ctx;
    int env;
    int hoverSegment = -1, dragSegment = -1;
    float dragStart = 0;
    float liveValue = -1;
    int liveStage = 0;
    std::array<float, envFieldCount> shown {};
};

//==============================================================================
/** LFO shape editor: double-click adds a point, drag moves it, right-click (or
    double-click on a point) deletes it, Alt / Cmd-drag on a segment bends it.
    Shift snaps to a 1/16 grid. Editing a basic shape turns it into a custom one. */
class LfoShapeEditor final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LfoShapeEditor (EditorContext&, int lfo);
    void setLfo (int l) { lfo = l; reload(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void update();
    void reload();

private:
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (8.0f, 8.0f); }
    juce::Point<float> toScreen (float x, float y) const;
    juce::Point<float> fromScreen (juce::Point<float>) const;
    int pointAt (juce::Point<float>) const;
    int segmentAt (float x) const;
    float shapeAt (float x) const;
    int currentShape() const;
    void ensureCustom();
    void commit();

    EditorContext& ctx;
    int lfo;
    LfoShapeData data;
    int shape = 0;
    int hoverPoint = -1, dragPoint = -1, curveSegment = -1;
    float curveStart = 0, curveStartY = 0;
    float livePhase = -1, liveValue = 0;
};

/** Scrolling trace of a random modulator. */
class RandomScope final : public juce::Component
{
public:
    RandomScope (EditorContext&, int rnd);
    void setRandom (int r) { rnd = r; history.fill (0.5f); repaint(); }
    void paint (juce::Graphics&) override;
    void update();

private:
    EditorContext& ctx;
    int rnd;
    std::array<float, 128> history;
    int write = 0;
};

//==============================================================================
class EnvelopePanel final : public GlassPanel
{
public:
    explicit EnvelopePanel (EditorContext&);
    void resized() override;
    void update();
    void select (int env);

private:
    EditorContext& ctx;
    int current = 0;
    juce::OwnedArray<ModSourceChip> tabs;
    EnvelopeDisplay display;
    std::array<juce::OwnedArray<FluxKnob>, numEnvs> knobs;
};

class LfoPanel final : public GlassPanel
{
public:
    explicit LfoPanel (EditorContext&);
    void resized() override;
    void update();
    void select (int page);   // 0..3 LFO, 4..5 random

private:
    struct LfoPage final : public juce::Component
    {
        LfoPage (EditorContext&, int lfo);
        void resized() override;
        void updateSyncVisibility();
        EditorContext& ctx;
        int lfo;
        ParamCombo shape, sync, division, mode;
        FluxKnob rate, phase, fade, delay, stereo, smooth;
        ParamListener listener;
    };
    struct RandomPage final : public juce::Component
    {
        RandomPage (EditorContext&, int rnd);
        void resized() override;
        void updateSyncVisibility();
        EditorContext& ctx;
        int rnd;
        ParamCombo style, sync, division;
        ParamToggle stereo;
        FluxKnob rate;
        ParamListener listener;
    };

    EditorContext& ctx;
    int current = 0;
    juce::OwnedArray<ModSourceChip> tabs;
    LfoShapeEditor editor;
    RandomScope scope;
    juce::OwnedArray<LfoPage> lfoPages;
    juce::OwnedArray<RandomPage> rndPages;
    PillButton presetsButton { "Shapes" };
};
}
