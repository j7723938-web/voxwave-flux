#pragma once

#include "SynthPage.h"
#include "synth_constants.h"

namespace flux::ui
{
/** EFFECTS tab: the effect chain on the left (on/off, drag to reorder), the
    selected effect's controls on the right with a matching display, and a row
    of modulation sources at the bottom. */
class EffectsPage final : public juce::Component
{
public:
    explicit EffectsPage (UiContext&);
    ~EffectsPage() override;

    void tick();
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::vector<juce::Rectangle<float>> panels() const;

private:
    struct Effect;
    class Display;

    void select (int effect);
    std::array<int, vital::constants::kNumEffects> readOrder() const;
    void writeOrder (const std::array<int, vital::constants::kNumEffects>&);
    juce::Rectangle<int> rowBounds (int position) const;
    void layoutRows();
    void updateRates();

    UiContext& ctx;
    std::vector<std::unique_ptr<Effect>> effects;
    std::unique_ptr<Display> display;
    juce::OwnedArray<SourceChip> chips;
    juce::Rectangle<int> chainArea, detailArea, sourceArea;
    int selected = 0;
    std::array<int, vital::constants::kNumEffects> order {};
    int dragEffect = -1, dragOffset = 0, dragY = 0;
    float shownOrderCode = -1.0f;
};

//==============================================================================
/** MATRIX tab: every modulation as a row (source, destination, amount,
    bipolar, bypass, remove), scrollable; destinations sorted into sub menus. */
class MatrixPage final : public juce::Component
{
public:
    explicit MatrixPage (UiContext&);
    ~MatrixPage() override;

    void rebuild();
    void tick();
    void resized() override;
    void paint (juce::Graphics&) override;
    std::vector<juce::Rectangle<float>> panels() const;

private:
    class Row;
    void addModulation();
    juce::PopupMenu destinationMenu (int idOffset, std::vector<std::string>& ids) const;

    UiContext& ctx;
    juce::Viewport viewport;
    juce::Component rowsHolder;
    juce::OwnedArray<Row> rows;
    juce::TextButton addButton { "+ ADD" }, undoButton { "UNDO" }, redoButton { "REDO" };
    int shownVersion = -1;
    friend class Row;
};
}
