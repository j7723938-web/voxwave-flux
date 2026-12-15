#pragma once

#include "../PluginProcessor.h"
#include "LookAndFeel/LookAndFeel.h"

namespace flux::ui
{
using Font = VoxWaveLookAndFeel;

/** Shared by all panels of one editor. */
struct EditorContext
{
    FluxProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    std::function<void (const juce::String&)> toast;
    std::function<void (int paramIndex)> showInMatrix;
};

//==============================================================================
/** Glass panel with a title. The background (shadow, glass, title) is cached in an
    image and only re-rendered on resize / theme change. */
class GlassPanel : public juce::Component
{
public:
    explicit GlassPanel (juce::String title = {});

    void setTitle (const juce::String& t) { title = t; invalidateBackground(); }
    void setAccentTitle (bool a)          { accentTitle = a; invalidateBackground(); }
    void invalidateBackground()           { background = {}; repaint(); }

    void paint (juce::Graphics&) override;
    void resized() override               { invalidateBackground(); }
    void lookAndFeelChanged() override    { invalidateBackground(); }

    static constexpr int headerHeight = 26;

    /** Header area (title on the left) in local coordinates, for header controls. */
    juce::Rectangle<int> getHeaderArea() const { return getLocalBounds().reduced (4, 0).removeFromTop (headerHeight).withTrimmedTop (3); }
    juce::Rectangle<int> getContentArea() const { return getLocalBounds().reduced (10, 0).withTrimmedTop (headerHeight + 2).withTrimmedBottom (8); }

protected:
    juce::String title;
    int titleIndent = 12;
    bool accentTitle = false;

private:
    juce::Image background;
    float backgroundScale = 0;
};

//==============================================================================
/** Rotary knob attached to a parameter. Shows the parameter's modulations as coloured
    rings and the live modulated value as a dot; accepts modulation sources dropped
    onto it; Alt-drag edits the amount of its newest modulation. */
class FluxKnob final : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    FluxKnob (EditorContext&, const juce::String& paramId, const juce::String& label = {});
    ~FluxKnob() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override  { dragOver = true; repaint(); }
    void itemDragExit (const SourceDetails&) override   { dragOver = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

    int getParamIndex() const noexcept { return paramIndex; }

    /** Called by the editor timer: live modulated value (-1 = none). */
    void setLiveModulation (float norm);
    /** Called when routings change. */
    void refreshModulation();

    static void forEach (const std::function<void (FluxKnob&)>&);

    void setLabel (const juce::String& l) { label = l; repaint(); }
    /** No label row (knob fills the component); the value shows as a tooltip-like overlay on hover. */
    void setCompact (bool c) { compact = c; resized(); repaint(); }

private:
    struct KnobSlider : public juce::Slider
    {
        FluxKnob& owner;
        explicit KnobSlider (FluxKnob& o) : owner (o) {}
        void paint (juce::Graphics&) override {}   // FluxKnob draws the knob
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        bool altDragging = false;
        float altStartAmount = 0;
        int altRouting = -1;
    };

    juce::Rectangle<float> knobBounds() const;
    void showMenu();

    EditorContext& ctx;
    int paramIndex;
    juce::String label;
    KnobSlider slider { *this };
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    float liveNorm = -1.0f;
    bool dragOver = false, compact = false;
    std::vector<ModRouting> mods;

    friend struct KnobSlider;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluxKnob)
};

//==============================================================================
/** Pill showing a modulation source; drag it onto a knob to create a routing.
    Optionally works as a tab (selected state, click callback). */
class ModSourceChip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModSourceChip (int source, juce::String text = {});

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    void setSelected (bool s)     { selected = s; repaint(); }
    void setText (juce::String t) { text = std::move (t); repaint(); }
    void setActivity (float a)    { if (std::abs (a - activity) > 0.01f) { activity = a; repaint(); } }
    int getSource() const         { return source; }

    std::function<void()> onClick;

private:
    int source;
    juce::String text;
    bool selected = false, dragging = false;
    float activity = -1.0f;
};

//==============================================================================
/** Combo box for a choice parameter. */
class ParamCombo final : public juce::ComboBox
{
public:
    ParamCombo (EditorContext&, const juce::String& paramId, const juce::StringArray& shortNames = {});

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

/** Small on/off button (power symbol or text) for a bool parameter. */
class ParamToggle final : public juce::Button
{
public:
    ParamToggle (EditorContext&, const juce::String& paramId, juce::String text = {});
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    juce::String text;
};

/** Text button styled like the rest (for menus / actions). */
class PillButton final : public juce::Button
{
public:
    explicit PillButton (juce::String text, bool accent = false);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void setText (const juce::String& t) { text = t; repaint(); }

private:
    juce::String text;
    bool accent;
};

/** Places knobs evenly in a row. */
void layoutRow (juce::Rectangle<int> area, std::initializer_list<juce::Component*> items, int itemWidth = -1);

/** Attachment keeping a callback informed about a parameter (message thread). */
class ParamListener final : private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    ParamListener (juce::AudioProcessorValueTreeState&, juce::StringArray ids, std::function<void()> callback);
    ~ParamListener() override;

private:
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { if (callback) callback(); }

    juce::AudioProcessorValueTreeState& state;
    juce::StringArray ids;
    std::function<void()> callback;
};

float paramValue (const juce::AudioProcessorValueTreeState&, const juce::String& id);
}
