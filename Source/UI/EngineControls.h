#pragma once

#include "../PluginProcessor.h"
#include "synth_module.h"
#include "line_generator.h"
#include <voxwave_liquid_glass/voxwave_liquid_glass.h>

namespace flux::ui
{
class EngineControl;

/** Shared by all parts of one editor. */
struct UiContext
{
    FluxProcessor& proc;
    std::vector<EngineControl*> controls;     // refreshed from the engine by the editor timer
    std::function<void (const juce::String&)> toast;
    std::function<void()> onModulationsChanged;
};

/** Display text for an engine control value (Hz, ms, dB, %, names). */
juce::String formatValue (const std::string& control, float value);

/** Value names of indexed controls (filter models, sync modes, ...); empty if none. */
juce::StringArray choiceNames (const std::string& control);

const vital::ValueDetails& details (const std::string& control);

//==============================================================================
/** Base of everything bound to one engine control by name. The binding can be
    retargeted (e.g. ENV 1 -> ENV 2 tabs). */
class EngineControl
{
public:
    EngineControl (UiContext&, std::string control);
    virtual ~EngineControl();

    void setControl (std::string control);
    const std::string& getControl() const noexcept { return name; }

    /** Pull the engine value (host automation, preset loads, modulation edits). */
    virtual void refresh() = 0;

protected:
    virtual void controlChanged() {}

    UiContext& ctx;
    std::string name;
};

//==============================================================================
/** Glass knob for an engine control: value text in the glass, title above. */
class EngineKnob final : public juce::Component, public EngineControl
{
public:
    EngineKnob (UiContext&, std::string control, const juce::String& title);

    /** Title at the top, knob of `size` below (same geometry as voxwave::GlassKnob). */
    void place (juce::Point<int> topCentre, int size);
    void resized() override { knob.setBounds (getLocalBounds()); }
    void refresh() override;

    void setTitle (const juce::String& t) { knob.setTitleText (t); }
    voxwave::GlassKnob& getKnob() noexcept { return knob; }

private:
    void controlChanged() override;

    voxwave::GlassKnob knob;
    bool dragging = false;
};

//==============================================================================
/** On/off glass button for a 0/1 control (accent glass while on). */
class EngineToggle final : public voxwave::GlassButton, public EngineControl
{
public:
    EngineToggle (UiContext&, std::string control, const juce::String& text);
    void refresh() override;

private:
    void clicked() override;
};

//==============================================================================
/** Glass dropdown for an indexed control. */
class EngineChoice final : public voxwave::GlassDropdown, public EngineControl
{
public:
    EngineChoice (UiContext&, std::string control, juce::StringArray names = {});
    void refresh() override;

    /** Replaces the item names (e.g. filter styles depend on the model). */
    void setNames (const juce::StringArray& n) { if (n != names) { names = n; rebuild(); refresh(); } }

private:
    void controlChanged() override;
    void rebuild();

    juce::StringArray names;
    float minValue = 0.0f;
};

/** Lays components out in a row, evenly spaced, centred in `area`. */
void layoutKnobRow (juce::Rectangle<int> area, std::initializer_list<EngineKnob*> knobs, int knobSize);
}
