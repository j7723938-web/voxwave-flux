#pragma once

#include "Widgets.h"

namespace flux::ui
{
/** FX rack: the ten effects as rows in processing order. Drag a row by its handle
    to reorder the chain. */
class EffectsPanel final : public GlassPanel
{
public:
    explicit EffectsPanel (EditorContext&);
    void resized() override;
    void update();

private:
    struct FxRow final : public juce::Component
    {
        FxRow (EffectsPanel&, EditorContext&, FxType);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        juce::Rectangle<int> handleArea() const { return getLocalBounds().removeFromLeft (22); }
        bool isOn() const;

        EffectsPanel& owner;
        EditorContext& ctx;
        FxType type;
        ParamToggle power;
        juce::OwnedArray<juce::Component> controls;
        juce::Array<int> controlWidths;
        bool dragging = false;
        ParamListener listener;
    };

    void layoutRows (int draggedType = -1, int dragY = 0);
    void dragMoved (FxRow&, int yInPanel);
    void dragEnded (FxRow&, int yInPanel);
    int slotForY (int y) const;

    EditorContext& ctx;
    juce::OwnedArray<FxRow> rows;   // indexed by FxType
    EffectsChain::Order order {};
    PillButton resetOrder { "DEFAULT ORDER" };
    juce::Rectangle<int> listArea;
    int rowHeight = 60;
};
}
