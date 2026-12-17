#pragma once

#include "EngineControls.h"

namespace flux::ui
{
/** The engine's nine effects as a collapsible rack: one glass chip per effect
    (accent when the effect is on), the selected effect expands below with its
    controls. Click a chip to open it; the power button in the detail header
    switches the effect. */
class EffectsRack final : public juce::Component
{
public:
    explicit EffectsRack (UiContext&);
    ~EffectsRack() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    void tick();

    void select (int effect);

private:
    struct Effect
    {
        juce::String title;
        std::string prefix;
        std::unique_ptr<voxwave::GlassButton> chip;
        std::unique_ptr<EngineToggle> power;
        juce::OwnedArray<EngineKnob> knobs;
        juce::OwnedArray<EngineChoice> choices;
    };

    void updateSyncedRates();

    UiContext& ctx;
    std::vector<std::unique_ptr<Effect>> effects;
    int selected = 0;
};
}
