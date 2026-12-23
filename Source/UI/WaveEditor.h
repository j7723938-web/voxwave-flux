#pragma once

#include "SynthPage.h"

class WavetableCreator;
class WaveLineSource;

namespace flux::ui
{
/** Point editor for an oscillator's wavetable, Vital style, shown over the
    page area. The table is a line source: keyframes along the 256 frame
    positions, each a LineGenerator; all keyframes keep the same point count
    (a point added in one is added to every keyframe). Edits render into the
    engine live; only a change of the frame count pauses the audio briefly.

    Tables made of samples are shown as they are; CONVERT TO POINTS turns them
    into keyframes of points (the original stays behind them in grey). */
class WaveEditor final : public juce::Component, private CurveModel
{
public:
    WaveEditor (UiContext&, int osc);
    ~WaveEditor() override;

    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void()> onClose;
    int getOscillator() const noexcept { return osc; }

    // Used by the tests
    bool isEditable();
    int numKeyframes();
    int selectedKeyframe() const noexcept { return selected; }
    void selectKeyframe (int index);
    void convertToPoints();
    void applyShape (int shape);          // 0 sine, 1 triangle, 2 saw, 3 square, 4 pulse
    void addKeyframe (bool duplicate);
    void deleteKeyframe();
    void moveKeyframe (int index, int position);
    void cancel();
    juce::UndoManager& getUndoManager() noexcept { return undo; }
    CurveEditor& getCurveEditor() noexcept { return curve; }

private:
    class KeyframeBar;

    WavetableCreator* creator();
    WaveLineSource* source();

    // CurveModel
    LineGenerator* line() override;
    void insertPoint (int index, std::pair<float, float> position) override;
    void deletePoint (int index) override;
    void setSmooth (bool smooth) override;
    void changed (bool final) override;
    json snapshot() override;
    void restore (const json&) override;
    bool tiedEnds() const override { return false; }

    void edit (const juce::String& name, const std::function<void()>& change);
    void render();
    void refreshAll();
    void updateBackground();
    void showShapeMenu();
    void flip (bool horizontal);
    void normalize();
    void randomize();

    UiContext& ctx;
    int osc;
    int selected = 0;
    json original;                     // state when the editor opened (CANCEL)
    juce::UndoManager undo { 30000, 100 };

    CurveEditor curve;
    WavetableDisplay preview;
    Knob position;
    std::unique_ptr<KeyframeBar> keyframes;

    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" }, cancelButton { "CANCEL" }, doneButton { "DONE" };
    juce::TextButton shapeButton { "SHAPE" }, flipH { "FLIP H" }, flipV { "FLIP V" }, normalizeButton { "NORMALIZE" },
                     randomButton { "RANDOM" }, smoothButton { "SMOOTH" }, pencilButton { "PENCIL" };
    juce::ComboBox gridX, gridY;
    juce::TextButton addButton { "+ KEYFRAME" }, duplicateButton { "DUPLICATE" }, deleteButton { "DELETE" };
    juce::TextButton convertButton { "CONVERT TO POINTS" };

    juce::Rectangle<int> editorArea, sideArea, barArea;
    bool shownEditable = false;
    int shownVersion = -1;
    std::vector<float> samplePreview;  // frame shown while the table is not editable

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveEditor)
};
}
