#pragma once

#include "EngineControls.h"

namespace flux::ui
{
/** Visual DAHDSR envelope with draggable nodes:
      delay end, attack peak, hold end, decay/sustain (x = decay, y = sustain),
      release end. Alt-drag on a segment bends its curve (attack/decay/release power).
    Bound to env_<n>_*; setEnvelope() switches between envelopes. */
class EnvelopeView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit EnvelopeView (UiContext&);

    void setEnvelope (int index);
    void tick();

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    enum Node { none = -1, delayNode, attackNode, holdNode, decayNode, releaseNode, numNodes };

    struct Values { float delay, attack, hold, decay, sustain, release, attackPower, decayPower, releasePower; };

    Values read() const;
    std::string control (const char* field) const;
    juce::Rectangle<float> plotArea() const;
    float xScale (const Values&) const;
    std::array<juce::Point<float>, numNodes + 1> nodePositions (const Values&) const;   // + start point
    int hitNode (juce::Point<float>) const;
    juce::Path curvePath (const Values&) const;

    UiContext& ctx;
    int env = 0;
    int hovered = none, dragged = none;
    Values dragStart {};
    float dragScale = 1.0f;
    Values shown {};
};
}
