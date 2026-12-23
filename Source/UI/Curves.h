#pragma once

#include "Controls.h"

namespace flux::ui
{
//==============================================================================
/** What a CurveEditor edits: a LineGenerator (LFO shape, or one keyframe of a
    wavetable). Structural edits go through the model, so a wavetable can apply
    them to every keyframe (all keyframes must keep the same point count). */
struct CurveModel
{
    virtual ~CurveModel() = default;
    virtual LineGenerator* line() = 0;
    virtual void insertPoint (int index, std::pair<float, float> position) { line()->addPoint (index, position); line()->render(); }
    virtual void deletePoint (int index) { line()->removePoint (index); line()->render(); }
    virtual void setSmooth (bool smooth) { line()->setSmooth (smooth); }
    /** After any edit. `final` is false while a drag is still going on. */
    virtual void changed (bool final) = 0;
    /** Whole state for undo (and restore). */
    virtual json snapshot() = 0;
    virtual void restore (const json&) = 0;
    /** First and last point share their value (seamless loop). */
    virtual bool tiedEnds() const { return true; }
};

/** Undo step: whole model state before / after one edit. */
struct CurveEdit final : juce::UndoableAction
{
    CurveEdit (CurveModel& m, json b, json a) : model (m), before (std::move (b)), after (std::move (a)) {}
    bool perform() override { model.restore (after); model.changed (true); return true; }
    bool undo() override    { model.restore (before); model.changed (true); return true; }
    CurveModel& model;
    json before, after;
};

//==============================================================================
/** Point editor, Vital style:
      drag a point                 move it (snaps to the grid; Alt = free)
      drag a line up / down        bends the segment
      double-click empty / point   add / remove a point
      drag on empty space          selection rectangle, then drag the selection
      pencil mode                  draw freely; the stroke becomes points
    The curve is cached as an image; only the play-position dot repaints live. */
class CurveEditor final : public juce::Component, public juce::SettableTooltipClient
{
public:
    CurveEditor();

    void setModel (CurveModel* m, juce::UndoManager* undoManager);
    void modelChanged();                   // redraw from the model

    void setGrid (int xDivisions, int yDivisions) { gridX = juce::jmax (1, xDivisions); gridY = juce::jmax (1, yDivisions); modelChanged(); }
    int getGridX() const noexcept { return gridX; }
    int getGridY() const noexcept { return gridY; }
    void setSnap (bool s) { snap = s; }
    void setPencil (bool p) { pencil = p; selected.clear(); repaint(); }
    bool isPencil() const noexcept { return pencil; }

    /** Grey curve behind (e.g. the original wave before CONVERT TO POINTS). */
    void setBackgroundCurve (std::vector<float> samples) { background = std::move (samples); modelChanged(); }
    /** Bipolar display (wave: -1..1 with a centre line) instead of 0..1 (LFO). */
    void setBipolar (bool b) { bipolar = b; modelChanged(); }
    void setCompact (bool c) { compact = c; modelChanged(); }

    /** Play position 0..1 (or < 0 for none); repaints only around the dot. */
    void setPhase (float phase);

    void paint (juce::Graphics&) override;
    void resized() override { cache = {}; }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    std::function<void()> onEdited;

private:
    juce::Rectangle<float> plot() const;
    juce::Point<float> toScreen (std::pair<float, float>) const;
    std::pair<float, float> fromScreen (juce::Point<float>, bool snapIt) const;
    int hitPoint (juce::Point<float>) const;
    int hitSegment (juce::Point<float>) const;
    float valueAt (float x) const;
    void renderCache();
    void beginEdit();
    void endEdit();
    void finishPencil();
    juce::Rectangle<float> dotArea (float phase) const;

    CurveModel* model = nullptr;
    juce::UndoManager* undo = nullptr;
    juce::Image cache;
    float cacheScale = 0.0f;
    std::vector<float> background;
    int gridX = 4, gridY = 4;
    bool snap = true, pencil = false, bipolar = false, compact = false;
    int hovered = -1, hoveredSegment = -1, dragPoint = -1, dragSegment = -1;
    std::vector<int> selected;
    std::vector<std::pair<float, float>> selectionStart;
    juce::Rectangle<float> lasso;
    bool lassoActive = false, movingSelection = false;
    float segmentStartPower = 0.0f;
    std::vector<juce::Point<float>> stroke;
    json editStart;
    bool editing = false;
    float phase = -1.0f;
};

//==============================================================================
/** DAHDSR envelope with draggable nodes (cached curve). */
class EnvelopeView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit EnvelopeView (UiContext&);

    void setEnvelope (int index);
    void tick();
    void paint (juce::Graphics&) override;
    void resized() override { cache = {}; }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    enum Node { delayNode, attackNode, holdNode, decayNode, releaseNode, numNodes, none = -1 };
    struct Values { float delay, attack, hold, decay, sustain, release, attackPower, decayPower, releasePower; };

    std::string control (const char* field) const;
    Values read() const;
    juce::Rectangle<float> plotArea() const;
    float xScale (const Values&) const;
    std::array<juce::Point<float>, numNodes + 1> nodePositions (const Values&) const;
    juce::Path curvePath (const Values&) const;
    int hitNode (juce::Point<float>) const;
    void renderCache();

    UiContext& ctx;
    int env = 0;
    Values shown {}, dragStart {};
    int hovered = none, dragged = none;
    float dragScale = 1.0f;
    juce::Image cache;
    float cacheScale = 0.0f;
};
}
