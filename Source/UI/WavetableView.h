#pragma once

#include "EngineControls.h"

namespace flux::ui
{
/** The large central display: the selected oscillator's wavetable as stacked
    frames in perspective, the current frame (WAVE knob + modulation) in accent.
    Click-drag left/right scrubs the frame. Cached as a path set; only rebuilt when
    the table or the size changes. */
class WavetableView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WavetableView (UiContext&);

    void setOscillator (int index);
    int getOscillator() const noexcept { return osc; }

    /** Called by the editor timer. */
    void tick();

    void paint (juce::Graphics&) override;
    void resized() override { rebuildPaths(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    std::function<void()> onTableNameChanged;

private:
    void rebuildPaths();
    juce::Path framePath (int frame, juce::Rectangle<float> area) const;
    juce::Rectangle<float> frameArea (float position) const;

    UiContext& ctx;
    int osc = 0;
    int shownVersion = -1;
    int shownNumFrames = 0;
    float shownFrame = -1.0f;
    float dragStartFrame = 0.0f;
    juce::Path stack;               // background frames
    juce::String tableName;
};
}
