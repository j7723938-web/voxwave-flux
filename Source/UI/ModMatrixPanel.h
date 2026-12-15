#pragma once

#include "Widgets.h"

namespace flux::ui
{
/** Table of all modulation routings: source, target, amount, polarity. Sources can
    also be dragged from the chip row onto any knob of the synth page. */
class ModMatrixPanel final : public GlassPanel
{
public:
    explicit ModMatrixPanel (EditorContext&);
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void update();

    /** Scrolls to / highlights the routings of a parameter (from a knob's menu). */
    void highlightTarget (int paramIndex);

    static juce::String sectionOf (int paramIndex);
    static void showTargetMenu (juce::Component& target, int current, std::function<void (int)> onChosen);

private:
    struct Row final : public juce::Component
    {
        Row (ModMatrixPanel&, int index);
        void resized() override;
        void paint (juce::Graphics&) override;
        void refresh (const ModRouting&);

        ModMatrixPanel& owner;
        int index;
        juce::ComboBox source;
        PillButton target { "-" };
        juce::Slider amount;
        PillButton polarity { "UNI" }, remove { "X" };
        bool highlighted = false;
        ModRouting routing;
    };

    void rebuild();
    void edit (int index, const std::function<void (ModRouting&)>& change);

    EditorContext& ctx;
    juce::OwnedArray<ModSourceChip> chips;
    PillButton addButton { "+ ADD", true }, clearButton { "CLEAR ALL" };
    juce::Viewport viewport;
    juce::Component rowHolder;
    juce::OwnedArray<Row> rows;
    std::vector<ModRouting> shown;
    int highlight = -1;
};
}
