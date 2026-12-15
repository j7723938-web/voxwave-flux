#pragma once

#include "Widgets.h"

namespace flux::ui
{
/** Wavetable view of one oscillator. 3D: all frames stacked in perspective, the
    current frame highlighted (with spectral and waveform warp applied). 2D: the
    current frame large, neighbours as ghosts. Click toggles 2D / 3D; .wav files can
    be dropped onto it. The frame stack is cached in an image. */
class WavetableDisplay final : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    WavetableDisplay (EditorContext&, int oscIndex, bool compact = false);

    void paint (juce::Graphics&) override;
    void resized() override { stack = {}; }
    void mouseUp (const juce::MouseEvent&) override;
    void lookAndFeelChanged() override { stack = {}; }

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { fileOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { fileOver = false; repaint(); }

    /** Polled by the editor (30 Hz). */
    void update();

    bool is3D() const { return threeD; }
    void set3D (bool b) { threeD = b; stack = {}; repaint(); }

private:
    juce::Rectangle<float> frameArea (int frame, int numFrames, juce::Rectangle<float> bounds) const;
    juce::Path framePath (const float* data, int numPoints, juce::Rectangle<float> area) const;
    void renderStack();

    EditorContext& ctx;
    int osc;
    bool compact, threeD, fileOver = false;
    WavetableData::Ptr table;
    juce::Image stack;
    CycleFFT fft;

    float position = 0, livePosition = -1;
    int specMode = 0, warpMode = 0;
    float specAmt = 0, warpAmt = 0;
    std::vector<float> preview;
    bool previewDirty = true;
};
}
