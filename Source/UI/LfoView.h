#pragma once

#include "EngineControls.h"

namespace flux::ui
{
/** LFO shape display and editor for one of the engine's LFO line generators.
    Drag points; double-click empty space adds a point, double-click a point
    removes it. A moving dot shows the LFO's current phase. */
class LfoView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LfoView (UiContext&);

    void setLfo (int index);
    void tick();

    /** Replaces the shape: 0 sine, 1 triangle, 2 saw up, 3 saw down, 4 square, 5 steps. */
    void loadShape (int shape);
    static juce::StringArray shapeNames();

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    LineGenerator* generator() const;
    juce::Rectangle<float> plotArea() const;
    juce::Point<float> toScreen (std::pair<float, float> p) const;
    int hitPoint (juce::Point<float>) const;

    UiContext& ctx;
    int lfo = 0;
    int hovered = -1, dragged = -1;
    float phase = -1.0f;
    int renderCount = -1;
};
}
