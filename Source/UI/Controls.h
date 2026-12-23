#pragma once

#include "../PluginProcessor.h"
#include "Style.h"
#include "synth_module.h"
#include "line_generator.h"

namespace flux::ui
{
class EngineControl;

//==============================================================================
/** One modulation routing, as the UI shows it. */
struct ModInfo
{
    int slot = -1;               // engine slot (modulation_<slot+1>_*)
    std::string source, destination;
};

/** Shared by all parts of one editor: the processor, the bound controls, the
    modulation cache, drag / hover highlight state and the undo history of
    modulation edits. Message thread only. */
struct UiContext
{
    explicit UiContext (FluxProcessor& p) : proc (p) {}

    FluxProcessor& proc;
    std::vector<EngineControl*> controls;

    std::function<void (const juce::String&)> toast;
    std::function<void (int)> showTab;            // 0 synth, 1 effects, 2 matrix
    std::function<void()> modulationsChanged;     // matrix and rings rebuild

    //==========================================================================
    // Modulation cache (rebuilt after every routing change and preset load)
    std::vector<ModInfo> modulations;
    int modVersion = 0;                           // bumped by refreshModulations()
    void refreshModulations();
    std::vector<ModInfo> modulationsTo (const std::string& destination) const;
    bool isConnected (const std::string& source, const std::string& destination) const;

    float amountOf (int slot);
    bool isBipolar (int slot);

    /** Undoable edits (also used by the matrix and the knob menus). */
    bool connect (const std::string& source, const std::string& destination, float amount, bool bipolar = false);
    void disconnect (const std::string& source, const std::string& destination);
    void setAmount (const std::string& source, const std::string& destination, float amount, bool undoable = true);
    void setSlotFlag (int slot, const char* field, bool on);
    juce::UndoManager undo { 30000, 60 };

    /** Default amount for a new connection: clearly audible but not extreme. */
    static float defaultAmount (const std::string& destination);

    //==========================================================================
    // Drag and hover highlights
    juce::String dragSource;          // source being dragged ("" if none)
    juce::String hoverSource;         // source under the mouse
    juce::String hoverDestination;    // knob under the mouse
    std::function<void()> highlightsChanged;
    void setHover (const juce::String& source, const juce::String& destination);

    //==========================================================================
    vital::Value* findValue (const std::string& name);
    vital::output_map* monoReadouts = nullptr;
    vital::output_map* polyReadouts = nullptr;
    const vital::Output* monoReadout (const std::string& name);
    const vital::Output* polyReadout (const std::string& name);
    int activeVoices();
};

//==============================================================================
juce::String formatValue (const std::string& control, float value);
juce::StringArray choiceNames (const std::string& control);
const vital::ValueDetails& details (const std::string& control);
juce::String prettyName (const std::string& name);
juce::String sourceName (const std::string& source);
/** Short sentence about what a control does to the sound (tooltips). */
juce::String describe (const std::string& control);

//==============================================================================
/** Base of everything bound to one engine control by name. The binding can be
    retargeted (ENV 1 -> ENV 2). The engine value is read through a resolved
    pointer, not by name. */
class EngineControl
{
public:
    EngineControl (UiContext&, std::string control);
    virtual ~EngineControl();

    void setControl (std::string control);
    const std::string& getControl() const noexcept { return name; }

    /** Engine value (lock-free read through the resolved pointer). */
    float engineValue() const;
    void setEngineValue (float v);

    /** Pull the engine value; called only for controls that are showing. */
    virtual void refresh() = 0;
    virtual juce::Component* asComponent() = 0;

protected:
    virtual void controlChanged() {}

    UiContext& ctx;
    std::string name;
    vital::Value* value = nullptr;
};

//==============================================================================
/** Rotary knob, 808 style: large domed cap with the value inside, name below.
    Modulation: a thin ring outside the pink arc shows the range of every
    modulation of this control and a dot follows the modulated value live.
    Drag the ring to change the amount. Drop a source on the knob to connect
    it. Right-click for the menu, double-click resets, shift drags finely. */
class Knob final : public juce::Component, public EngineControl, public juce::DragAndDropTarget,
                   public juce::SettableTooltipClient
{
public:
    Knob (UiContext&, std::string control, const juce::String& title, bool bipolarArc = false);
    ~Knob() override;

    /** Knob of `size` px at top-centre, name underneath. */
    void place (juce::Point<int> topCentre, int size);
    static constexpr int labelHeight = 16;

    void setTitle (const juce::String& t) { title = t.toUpperCase(); repaint(); }
    void showTitle (bool show) { titleVisible = show; repaint(); }

    void refresh() override;
    juce::Component* asComponent() override { return this; }
    /** Live modulation dot (cheap; the editor calls it at frame rate when voices play). */
    void tickModulation();

    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    juce::Slider& getSlider();
    LookAndFeel::KnobGeometry geometry() const;

private:
    class KnobSlider;
    void controlChanged() override;
    void showMenu();
    float toProportion (float engine) const;

    std::unique_ptr<KnobSlider> slider;
    juce::String title;
    bool titleVisible = true, dropHover = false, ringDrag = false;
    std::vector<ModInfo> mods;
    int shownModVersion = -1;
    void updateMods();
    float liveValue = 0.0f;
    bool liveValid = false;
    juce::String ringSource, ringDestination;
    float ringStartAmount = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

//==============================================================================
/** On/off button for a 0/1 control. */
class Toggle final : public juce::TextButton, public EngineControl
{
public:
    Toggle (UiContext&, std::string control, const juce::String& text);
    void refresh() override;
    juce::Component* asComponent() override { return this; }

private:
    void clicked() override;
};

//==============================================================================
/** Dropdown for an indexed control. */
class Choice final : public juce::ComboBox, public EngineControl
{
public:
    Choice (UiContext&, std::string control, juce::StringArray names = {});
    void refresh() override;
    juce::Component* asComponent() override { return this; }
    void setNames (const juce::StringArray& n) { if (n != names) { names = n; rebuild(); refresh(); } }

private:
    void controlChanged() override;
    void rebuild();
    juce::StringArray names;
    float minValue = 0.0f;
};

//==============================================================================
/** 808-style segmented switch: equal segments, the active one is a pink pill
    that glides over in 150 ms. Segments can carry a small "on" dot (OSC 1-3)
    and can be modulation sources (ENV / LFO numbers): drag one onto a knob. */
class SegmentBar final : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit SegmentBar (juce::StringArray labels);

    void setSelected (int index, bool animate = true);
    int getSelected() const noexcept { return selected; }
    std::function<void (int)> onSelect;

    /** Optional: indicator dot per segment (e.g. oscillator on). */
    std::function<bool (int)> isLit;
    /** Optional: modulation source name per segment ("" = not a source). */
    std::function<juce::String (int)> sourceFor;
    /** Optional: tab switching while a source is dragged over a segment. */
    bool switchOnDragHover = false;

    UiContext* context = nullptr;   // for source highlights
    void setLabels (juce::StringArray l) { labels = std::move (l); repaint(); }

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override {}

private:
    void timerCallback() override;
    juce::Rectangle<float> segmentBounds (int) const;
    int segmentAt (juce::Point<float>) const;

    juce::StringArray labels;
    int selected = 0, hovered = -1, pressed = -1, dragHoverSegment = -1;
    bool dragStarted = false;
    double dragHoverSince = 0.0;
    float pillFrom = 0.0f, pillTo = 0.0f;
    LinearAnimation pillAnim { 150.0, 1.0f };
};

//==============================================================================
/** A small chip that is only a modulation source (Random, Velocity, Macro ...). */
class SourceChip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SourceChip (UiContext&, juce::String source, juce::String label);
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    UiContext& ctx;
    juce::String source, label;
};

/** Starts a modulation drag of `source` from `from`. */
void startSourceDrag (juce::Component& from, const juce::String& source);

/** Lays knobs out in a row, evenly spaced, centred in `area`. */
void layoutKnobRow (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs, int knobSize);

/** Panel title text (left) used inside panels. */
void drawPanelTitle (juce::Graphics&, const Theme&, const juce::String&, juce::Rectangle<int>, bool accent = false);
}
