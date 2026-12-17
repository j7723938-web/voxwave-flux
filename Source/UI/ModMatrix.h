#pragma once

#include "EngineControls.h"

namespace flux::ui
{
/** Bipolar amount bar (-100 % .. +100 %), drag horizontally, double-click = 0. */
class AmountBar final : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    void setValue (float v) { if (std::abs (v - value) > 0.0005f) { value = v; repaint(); } }
    float getValue() const noexcept { return value; }

    std::function<void (float)> onChange;
    std::function<void()> onDragStart, onDragEnd;

private:
    float value = 0.0f, dragStartValue = 0.0f;
};

//==============================================================================
/** Tabular modulation matrix over the engine's 64 modulation slots:
      SOURCE | DESTINATION | AMOUNT | BIPOLAR | remove
    Shows the connected slots, a page at a time. */
class ModMatrix final : public juce::Component
{
public:
    explicit ModMatrix (UiContext&);
    ~ModMatrix() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    /** Re-reads the modulation bank (after preset loads / edits). */
    void rebuild();
    void tick();

    static constexpr int rowsPerPage = 5;

private:
    struct Row
    {
        voxwave::GlassDropdown source, destination;
        AmountBar amount;
        voxwave::GlassButton bipolar { "+/-", 6.0f }, remove { "X", 6.0f };
        int slot = -1;   // engine modulation index
    };

    std::vector<int> activeSlots() const;
    void fillRow (Row&, int slot);
    void changeConnection (Row&, const std::string& source, const std::string& destination);
    static juce::String prettyName (const std::string& name);

    UiContext& ctx;
    std::vector<std::string> sources, destinations;
    std::array<std::unique_ptr<Row>, rowsPerPage> rows;
    voxwave::GlassButton addButton { "+ ADD" }, previousPage { "<" }, nextPage { ">" };
    int page = 0, shownCount = -1;
};
}
