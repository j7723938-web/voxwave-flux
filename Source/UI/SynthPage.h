#pragma once

#include "Curves.h"

namespace flux::ui
{
//==============================================================================
/** 3D stack of the oscillator's wavetable frames. The stack is cached as an
    image (redrawn only when the table changes); the current frame is drawn live. */
class WavetableDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WavetableDisplay (UiContext&);
    void setOscillator (int osc);
    void tick();
    void paint (juce::Graphics&) override;
    void resized() override { cache = {}; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    std::function<void()> onEdit;

private:
    juce::Rectangle<float> frameArea (float position) const;
    juce::Path framePath (int frame, juce::Rectangle<float>) const;
    void renderCache();

    UiContext& ctx;
    int osc = 0, shownVersion = -1, shownFrames = -1;
    float shownPosition = -1.0f, dragStartFrame = 0.0f;
    juce::Image cache;
    float cacheScale = 0.0f;
};

//==============================================================================
class OscPanel final : public juce::Component
{
public:
    explicit OscPanel (UiContext&);
    void select (int osc);
    int selectedOsc() const noexcept { return osc; }
    void tick();
    void resized() override;
    std::function<void (int)> onSelect;
    std::function<void (int)> onWavetableMenu;

private:
    UiContext& ctx;
    int osc = 0;
    SegmentBar tabs { { "OSC 1", "OSC 2", "OSC 3" } };
    Toggle power;
    juce::TextButton tableButton;
    Knob level, frame, transpose, tune, pan, unison, detune;
    juce::String tableName;
    bool shownOn = true;
};

//==============================================================================
class WavetablePanel final : public juce::Component
{
public:
    explicit WavetablePanel (UiContext&);
    void setOscillator (int osc);
    void tick() { display.tick(); }
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void()> onEdit;

private:
    UiContext& ctx;
    int osc = 0;
    WavetableDisplay display;
    juce::TextButton editButton { "EDIT" };
    Choice warpType, morphType;
    Knob warpAmount, morphAmount;
};

//==============================================================================
class FilterResponse final : public juce::Component
{
public:
    explicit FilterResponse (UiContext& c) : ctx (c) { setInterceptsMouseClicks (false, false); }
    void setPrefix (std::string p) { prefix = std::move (p); repaint(); }
    void tick();
    void paint (juce::Graphics&) override;

private:
    UiContext& ctx;
    std::string prefix = "filter_1_";
    float shown[4] {};
};

class FilterPanel final : public juce::Component
{
public:
    explicit FilterPanel (UiContext&);
    void select (int filter);
    void tick();
    void resized() override;

private:
    UiContext& ctx;
    int filter = 0;
    SegmentBar tabs { { "FILTER 1", "FILTER 2" } };
    Toggle power, serial;
    Choice model, style;
    FilterResponse response;
    Knob cutoff, resonance, drive, blend, mix, keytrack;
    bool shownOn = true;
};

//==============================================================================
class EnvelopePanel final : public juce::Component
{
public:
    explicit EnvelopePanel (UiContext&);
    void select (int env);
    void tick() { view.tick(); }
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    UiContext& ctx;
    SegmentBar tabs { { "1", "2", "3", "4", "5", "6" } };
    EnvelopeView view;
    Knob attack, decay, sustain, release;
};

//==============================================================================
class LfoPanel final : public juce::Component, private CurveModel
{
public:
    explicit LfoPanel (UiContext&);
    void select (int lfo);
    void tick();
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    // CurveModel
    LineGenerator* line() override { return ctx.proc.getLfoSource (lfo); }
    void changed (bool) override {}
    json snapshot() override { auto* l = line(); return l != nullptr ? l->stateToJson() : json(); }
    void restore (const json& j) override { if (auto* l = line(); l != nullptr && ! j.is_null()) l->jsonToState (j); editor.modelChanged(); }

    void showShapeMenu();

    UiContext& ctx;
    int lfo = 0;
    SegmentBar tabs { { "1", "2", "3", "4", "5", "6", "7", "8" } };
    juce::TextButton shapeButton { "SHAPE" };
    Choice sync, mode;
    CurveEditor editor;
    Knob rate, phase, fade, delay, stereo;
    int shownRenderCount = -1;
};

//==============================================================================
class NoisePanel final : public juce::Component
{
public:
    explicit NoisePanel (UiContext&);
    void tick();
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void loadSample();

    UiContext& ctx;
    Toggle power, loop, keytrack;
    juce::TextButton loadButton { "LOAD" };
    Choice destination;
    Knob transpose, pan, level;
    juce::OwnedArray<SourceChip> chips;
    juce::String sampleName;
    std::unique_ptr<juce::FileChooser> chooser;
    bool shownOn = true;
};

//==============================================================================
/** SYNTH tab: OSC | WAVETABLE | FILTER over ENVELOPE | LFO | NOISE. */
class SynthPage final : public juce::Component
{
public:
    explicit SynthPage (UiContext&);
    void tick();
    void resized() override;
    std::vector<juce::Rectangle<float>> panels() const;   // in parent coordinates

    OscPanel osc;
    WavetablePanel wavetable;
    FilterPanel filter;
    EnvelopePanel envelope;
    LfoPanel lfo;
    NoisePanel noise;
};
}
