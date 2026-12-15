#pragma once

#include "WavetableDisplay.h"

namespace flux::ui
{
/** Button showing the current wavetable's name; opens the factory browser menu
    plus import / export. */
class WavetableSelector final : public juce::Component
{
public:
    WavetableSelector (EditorContext&, int osc);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void update();

private:
    void step (int delta);

    EditorContext& ctx;
    int osc;
    juce::String name;
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
/** OSC A / OSC B: display, wavetable selector, warps, unison. */
class OscillatorPanel final : public GlassPanel
{
public:
    OscillatorPanel (EditorContext&, int osc);
    void resized() override;
    void update();   // 30 Hz

private:
    EditorContext& ctx;
    int osc;
    ParamToggle power;
    WavetableSelector selector;
    WavetableDisplay display;
    ParamCombo specMode, warpMode, warpSource, destination;
    FluxKnob wtPos, level, pan, octave, semi, fine, phase;
    FluxKnob unison, detune, blend, spread, randPhase, specAmt, warpAmt;
};

/** OSC C: the same engine in a compact panel. */
class CompactOscillatorPanel final : public GlassPanel
{
public:
    CompactOscillatorPanel (EditorContext&, int osc);
    void resized() override;
    void update();

private:
    EditorContext& ctx;
    int osc;
    ParamToggle power;
    WavetableSelector selector;
    ParamCombo destination;
    WavetableDisplay display;
    FluxKnob wtPos, level, pan, octave, semi, fine, unison, detune, blend, warpAmt;
    ParamCombo warpMode;
};

class SubPanel final : public GlassPanel
{
public:
    explicit SubPanel (EditorContext&);
    void resized() override;

private:
    ParamToggle power;
    ParamCombo shape, destination;
    FluxKnob octave, level, pan;
};

class NoisePanel final : public GlassPanel, public juce::FileDragAndDropTarget
{
public:
    explicit NoisePanel (EditorContext&);
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void showMenu();
    void loadSample (const juce::File&);

    EditorContext& ctx;
    ParamToggle power;
    ParamCombo type;
    PillButton more { "..." };
    FluxKnob level, color, pitch, pan, width, lowpass, highpass;
    ParamCombo destination;
    std::unique_ptr<juce::FileChooser> chooser;
};
}
