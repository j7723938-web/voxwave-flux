#pragma once

#include "EngineControls.h"
#include "EnvelopeView.h"
#include "LfoView.h"

namespace flux::ui
{
/** Small tab strip (ENV 1..6, LFO 1..8, OSC 1..3): glass pill on the selected tab. */
class TabStrip final : public juce::Component
{
public:
    TabStrip (const juce::String& prefix, int count);
    void resized() override;
    void setSelected (int index);
    int getSelected() const noexcept { return selected; }
    std::function<void (int)> onSelect;

private:
    juce::OwnedArray<voxwave::GlassButton> tabs;
    int selected = 0;
};

//==============================================================================
/** One oscillator: power, name of its wavetable (click: table menu), seven knobs. */
class OscillatorPanel final : public voxwave::GlassPanel
{
public:
    OscillatorPanel (UiContext&, int index);
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    void tick();
    std::function<void (int)> onSelect;            // show this oscillator in the big display
    std::function<void (int)> onWavetableMenu;      // open the table menu
    void setSelected (bool s) { if (s != selected) { selected = s; repaint(); } }

private:
    UiContext& ctx;
    const int index;
    EngineToggle power;
    voxwave::GlassButton tableButton { "", 6.0f };
    EngineKnob transpose, tune, frame, unison, detune, pan, level;
    juce::String tableName;
    bool selected = false;
};

//==============================================================================
/** One filter: power, model / style menus, response sketch, six knobs. */
class FilterPanel final : public voxwave::GlassPanel
{
public:
    FilterPanel (UiContext&, int index);
    void resized() override;
    void paint (juce::Graphics&) override;
    void tick();

private:
    juce::Path responsePath (juce::Rectangle<float>) const;

    UiContext& ctx;
    const int index;
    EngineToggle power;
    EngineChoice model, style;
    std::unique_ptr<EngineToggle> serial;   // filter 2: fed by filter 1
    EngineKnob cutoff, resonance, drive, blend, mix, keytrack;
    juce::Rectangle<int> responseArea;
    float shownCutoff = -1.0f, shownResonance = -1.0f, shownBlend = -1.0f;
};

//==============================================================================
/** Envelopes 1..6: tabs, the draggable DAHDSR view and its knobs. */
class EnvelopePanel final : public voxwave::GlassPanel
{
public:
    explicit EnvelopePanel (UiContext&);
    void resized() override;
    void tick() { view.tick(); }

private:
    void select (int env);

    UiContext& ctx;
    TabStrip tabs { "ENV", vital::kNumEnvelopes };
    EnvelopeView view;
    EngineKnob attack, hold, decay, sustain, release;
};

//==============================================================================
/** LFOs 1..8: tabs, shape editor, shape presets, rate / sync / mode and knobs. */
class LfoPanel final : public voxwave::GlassPanel
{
public:
    explicit LfoPanel (UiContext&);
    void resized() override;
    void tick();

private:
    void select (int lfo);

    UiContext& ctx;
    TabStrip tabs { "LFO", vital::kNumLfos };
    LfoView view;
    voxwave::GlassDropdown shape;
    EngineChoice sync, mode;
    EngineKnob rate, phase, fade, delay, stereo;
    int lfo = 0;
};
}
