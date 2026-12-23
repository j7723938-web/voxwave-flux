#include "WaveEditor.h"
#include "wavetable_creator.h"
#include "wavetable_group.h"
#include "wave_line_source.h"
#include "wavetable.h"

namespace flux::ui
{
namespace
{
    constexpr int maxPosition = vital::kNumOscillatorWaveFrames - 1;
    constexpr int convertPoints = 48;

    std::string oscControlName (int osc, const char* field) { return "osc_" + std::to_string (osc + 1) + "_" + field; }

    /** y of a line at x, straight segments (used to give the other keyframes a
        new point on their own curve). */
    float lineValueAt (const LineGenerator& g, float x)
    {
        const int n = g.getNumPoints();
        if (n == 0)
            return 0.5f;
        if (x <= g.getPoint (0).first)
            return g.getPoint (0).second;
        for (int i = 1; i < n; ++i)
        {
            const auto a = g.getPoint (i - 1), b = g.getPoint (i);
            if (x <= b.first)
            {
                const float span = b.first - a.first;
                return span <= 1.0e-6f ? b.second : a.second + (b.second - a.second) * (x - a.first) / span;
            }
        }
        return g.getPoint (n - 1).second;
    }

    void setLine (LineGenerator& g, const std::vector<std::pair<float, float>>& points, bool smooth)
    {
        g.setNumPoints ((int) points.size());
        for (int i = 0; i < (int) points.size(); ++i)
        {
            g.setPoint (i, points[(size_t) i]);
            g.setPower (i, 0.0f);
        }
        g.setSmooth (smooth);
    }

    /** Adds points (on the longest segments, straight) until there are `target`. */
    void padPoints (std::vector<std::pair<float, float>>& pts, int target)
    {
        target = std::min (target, LineGenerator::kMaxPoints);
        while ((int) pts.size() < target && pts.size() >= 2)
        {
            size_t longest = 0;
            for (size_t i = 1; i + 1 < pts.size(); ++i)
                if (pts[i + 1].first - pts[i].first > pts[longest + 1].first - pts[longest].first)
                    longest = i;
            const auto a = pts[longest], b = pts[longest + 1];
            pts.insert (pts.begin() + (long) longest + 1, { 0.5f * (a.first + b.first), 0.5f * (a.second + b.second) });
        }
    }

    void padLine (LineGenerator& g, int target)
    {
        std::vector<std::pair<float, float>> pts;
        for (int i = 0; i < g.getNumPoints(); ++i)
            pts.push_back (g.getPoint (i));
        padPoints (pts, target);
        setLine (g, pts, g.smooth());
    }
}

//==============================================================================
/** Keyframe positions along the table (0..255): click selects, drag moves. */
class WaveEditor::KeyframeBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit KeyframeBar (WaveEditor& e) : editor (e)
    {
        setTooltip ("Keyframes along the table. Click to edit one, drag to move it.");
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto& t = LookAndFeel::theme (*this);
        const auto track = trackArea();
        g.setColour (t.knobArcBg);
        g.fillRoundedRectangle (track.withSizeKeepingCentre (track.getWidth(), 4.0f), 2.0f);

        g.setFont (LookAndFeel::font (9.0f));
        g.setColour (t.textSecondary);
        g.drawText ("1", Rectangle<float> (track.getX() - 4.0f, track.getBottom() + 2.0f, 20.0f, 12.0f), Justification::centredLeft);
        g.drawText ("256", Rectangle<float> (track.getRight() - 30.0f, track.getBottom() + 2.0f, 34.0f, 12.0f), Justification::centredRight);

        auto* src = editor.source();
        if (src == nullptr)
            return;
        for (int i = 0; i < src->numFrames(); ++i)
        {
            int pos = src->getFrameAt (i)->position();
            if (i == dragIndex)
                pos = dragPosition;
            const float x = xFor (pos);
            const bool isSelected = i == editor.selected;
            const auto marker = Rectangle<float> (x - 6.0f, track.getCentreY() - 9.0f, 12.0f, 18.0f);
            g.setColour (isSelected ? t.accent : t.knobBody);
            g.fillRoundedRectangle (marker, 3.0f);
            g.setColour (isSelected ? t.accent : t.textSecondary);
            g.drawRoundedRectangle (marker, 3.0f, 1.0f);
            if (isSelected)
            {
                g.setColour (t.textPrimary);
                g.drawText (String (pos + 1), Rectangle<float> (x - 20.0f, marker.getY() - 14.0f, 40.0f, 12.0f), Justification::centred);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragIndex = -1;
        auto* src = editor.source();
        if (src == nullptr)
            return;
        int best = -1;
        float bestDistance = 10.0f;
        for (int i = 0; i < src->numFrames(); ++i)
        {
            const float d = std::abs (xFor (src->getFrameAt (i)->position()) - e.position.x);
            if (d < bestDistance) { bestDistance = d; best = i; }
        }
        if (best >= 0)
        {
            editor.selectKeyframe (best);
            dragIndex = best;
            dragPosition = src->getFrameAt (best)->position();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragIndex < 0 || e.getDistanceFromDragStart() < 3)
            return;
        dragPosition = positionFor (e.position.x);
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragIndex >= 0)
        {
            const int index = dragIndex;
            dragIndex = -1;
            auto* src = editor.source();
            if (src != nullptr && index < src->numFrames() && src->getFrameAt (index)->position() != dragPosition)
                editor.moveKeyframe (index, dragPosition);
            repaint();
        }
    }

private:
    juce::Rectangle<float> trackArea() const { return getLocalBounds().toFloat().reduced (16.0f, 14.0f).withTrimmedBottom (6.0f); }
    float xFor (int position) const
    {
        const auto r = trackArea();
        return r.getX() + r.getWidth() * (float) position / (float) maxPosition;
    }
    int positionFor (float x) const
    {
        const auto r = trackArea();
        return juce::jlimit (0, maxPosition, juce::roundToInt ((x - r.getX()) / r.getWidth() * (float) maxPosition));
    }

    WaveEditor& editor;
    int dragIndex = -1, dragPosition = 0;
};

//==============================================================================
WaveEditor::WaveEditor (UiContext& c, int o)
    : ctx (c), osc (o), preview (c), position (c, oscControlName (o, "wave_frame"), "Position"),
      keyframes (std::make_unique<KeyframeBar> (*this))
{
    if (auto* cr = creator())
        original = cr->stateToJson();

    curve.setBipolar (true);
    curve.setModel (this, &undo);
    curve.setTooltip ("Drag points; drag a line to bend it; double-click adds or removes a point; drag on empty space selects. Alt: no snapping.");
    curve.onEdited = [this] { keyframes->repaint(); };
    addAndMakeVisible (curve);

    preview.setOscillator (osc);
    preview.setTooltip ("All frames of the table; drag to scrub the position");
    addAndMakeVisible (preview);
    addAndMakeVisible (position);
    addAndMakeVisible (*keyframes);

    undoButton.onClick = [this] { undo.undo(); refreshAll(); };
    redoButton.onClick = [this] { undo.redo(); refreshAll(); };
    cancelButton.setTooltip ("Discard every change made since the editor opened");
    cancelButton.onClick = [this] { cancel(); if (onClose) onClose(); };
    doneButton.setTooltip ("Keep the changes and close the editor");
    doneButton.onClick = [this] { if (onClose) onClose(); };
    doneButton.getProperties().set ("vwOutline", true);

    shapeButton.setTooltip ("Replace the selected keyframe with a start shape");
    shapeButton.onClick = [this] { showShapeMenu(); };
    flipH.setTooltip ("Mirror the keyframe left to right");
    flipV.setTooltip ("Turn the keyframe upside down");
    normalizeButton.setTooltip ("Scale the keyframe to full height");
    randomButton.setTooltip ("Random heights for the points of this keyframe");
    flipH.onClick = [this] { flip (true); };
    flipV.onClick = [this] { flip (false); };
    normalizeButton.onClick = [this] { normalize(); };
    randomButton.onClick = [this] { randomize(); };

    smoothButton.setClickingTogglesState (true);
    smoothButton.setTooltip ("Smooth curves through the points (all keyframes)");
    smoothButton.onClick = [this]
    {
        const bool on = smoothButton.getToggleState();
        edit ("Smooth", [this, on] { setSmooth (on); });
    };
    pencilButton.setClickingTogglesState (true);
    pencilButton.setTooltip ("Draw freely; the stroke becomes points");
    pencilButton.onClick = [this] { curve.setPencil (pencilButton.getToggleState()); };

    for (auto* box : { &gridX, &gridY })
    {
        for (int n : { 1, 2, 4, 8, 16, 32 })
            box->addItem ((box == &gridX ? "X grid " : "Y grid ") + juce::String (n), n);
        box->onChange = [this] { curve.setGrid (gridX.getSelectedId(), gridY.getSelectedId()); };
    }
    gridX.setSelectedId (8, juce::dontSendNotification);
    gridY.setSelectedId (4, juce::dontSendNotification);
    curve.setGrid (8, 4);
    gridX.setTooltip ("Vertical grid lines (points snap to them; hold Alt for free movement)");
    gridY.setTooltip ("Horizontal grid lines");

    addButton.setTooltip ("Add a keyframe (interpolated between its neighbours)");
    duplicateButton.setTooltip ("Copy the selected keyframe to a new position");
    deleteButton.setTooltip ("Remove the selected keyframe");
    addButton.onClick = [this] { addKeyframe (false); };
    duplicateButton.onClick = [this] { addKeyframe (true); };
    deleteButton.onClick = [this] { deleteKeyframe(); };

    convertButton.setTooltip ("Turn this sample wavetable into editable points; the original stays in grey behind them. Undoable.");
    convertButton.getProperties().set ("vwOutline", true);
    convertButton.onClick = [this] { convertToPoints(); };

    for (auto* b : std::initializer_list<juce::Component*> { &undoButton, &redoButton, &cancelButton, &doneButton, &shapeButton, &flipH, &flipV,
                                                             &normalizeButton, &randomButton, &smoothButton, &pencilButton, &gridX, &gridY,
                                                             &addButton, &duplicateButton, &deleteButton })
        addAndMakeVisible (b);
    addChildComponent (convertButton);

    refreshAll();
}

WaveEditor::~WaveEditor()
{
    curve.setModel (nullptr, nullptr);
}

//==============================================================================
WavetableCreator* WaveEditor::creator()
{
    return ctx.proc.getWavetableCreator (osc);
}

WaveLineSource* WaveEditor::source()
{
    auto* cr = creator();
    if (cr == nullptr || cr->numGroups() != 1)
        return nullptr;
    auto* group = cr->getGroup (0);
    if (group->numComponents() != 1)
        return nullptr;
    auto* src = dynamic_cast<WaveLineSource*> (group->getComponent (0));
    return src != nullptr && src->numFrames() > 0 ? src : nullptr;
}

bool WaveEditor::isEditable()
{
    return source() != nullptr;
}

int WaveEditor::numKeyframes()
{
    auto* src = source();
    return src != nullptr ? src->numFrames() : 0;
}

LineGenerator* WaveEditor::line()
{
    auto* src = source();
    if (src == nullptr)
        return nullptr;
    selected = juce::jlimit (0, src->numFrames() - 1, selected);
    return src->getKeyframe (selected)->getLineGenerator();
}

void WaveEditor::insertPoint (int index, std::pair<float, float> p)
{
    auto* src = source();
    if (src == nullptr || src->getKeyframe (0)->getNumPoints() >= LineGenerator::kMaxPoints)
        return;
    for (int k = 0; k < src->numFrames(); ++k)
    {
        auto* g = src->getKeyframe (k)->getLineGenerator();
        if (k == selected)
            g->addPoint (index, p);
        else
            g->addPoint (index, { p.first, lineValueAt (*g, p.first) });
        g->render();
    }
    src->setNumPoints (src->getKeyframe (0)->getNumPoints());
}

void WaveEditor::deletePoint (int index)
{
    auto* src = source();
    if (src == nullptr || src->getKeyframe (0)->getNumPoints() <= 2)
        return;
    for (int k = 0; k < src->numFrames(); ++k)
    {
        auto* g = src->getKeyframe (k)->getLineGenerator();
        g->removePoint (index);
        g->render();
    }
    src->setNumPoints (src->getKeyframe (0)->getNumPoints());
}

void WaveEditor::setSmooth (bool smooth)
{
    if (auto* src = source())
        for (int k = 0; k < src->numFrames(); ++k)
            src->getKeyframe (k)->getLineGenerator()->setSmooth (smooth);
}

void WaveEditor::changed (bool)
{
    // Live, also while a point is dragged (the engine reads the new frames
    // on its next block, as in Vital; no pause unless the frame count changes)
    render();
    keyframes->repaint();
}

json WaveEditor::snapshot()
{
    json data;
    if (auto* cr = creator())
        data["creator"] = cr->stateToJson();
    data["selected"] = selected;
    return data;
}

void WaveEditor::restore (const json& data)
{
    auto* cr = creator();
    if (cr == nullptr || ! data.count ("creator"))
        return;
    cr->jsonToState (data["creator"]);
    selected = data.value ("selected", 0);
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<WaveEditor> (this)]
                                     { if (safe != nullptr) safe->refreshAll(); });
}

void WaveEditor::render()
{
    ctx.proc.renderOscillatorWavetable (osc);
}

void WaveEditor::edit (const juce::String& name, const std::function<void()>& change)
{
    auto before = snapshot();
    change();
    auto after = snapshot();
    undo.beginNewTransaction (name);
    undo.perform (new CurveEdit (*this, std::move (before), std::move (after)));
    refreshAll();
}

void WaveEditor::refreshAll()
{
    const bool editable = isEditable();
    if (auto* l = line())
        smoothButton.setToggleState (l->smooth(), juce::dontSendNotification);
    for (auto* b : std::initializer_list<juce::Component*> { &shapeButton, &flipH, &flipV, &normalizeButton, &randomButton, &smoothButton,
                                                             &pencilButton, &gridX, &gridY, &addButton, &duplicateButton, &deleteButton })
        b->setEnabled (editable);
    deleteButton.setEnabled (editable && numKeyframes() > 1);
    curve.setVisible (editable);
    convertButton.setVisible (! editable);
    keyframes->setVisible (editable);
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());
    shownEditable = editable;

    if (! editable)
    {
        // Frame at the current position, unchanged
        samplePreview.clear();
        if (auto* table = ctx.proc.getWavetable (osc))
        {
            const int frames = juce::jmax (1, table->numFrames());
            const int frame = juce::jlimit (0, frames - 1, juce::roundToInt (ctx.proc.getControlValue (oscControlName (osc, "wave_frame"))));
            if (const auto* data = table->getBuffer (frame))
                samplePreview.assign (data, data + vital::WaveFrame::kWaveformSize);
        }
    }
    updateBackground();
    curve.modelChanged();
    keyframes->repaint();
    repaint();
}

void WaveEditor::updateBackground()
{
    // After CONVERT TO POINTS the original table stays behind in grey
    std::vector<float> bg;
    auto* src = source();
    if (src != nullptr && original.count ("groups"))
    {
        static thread_local std::unique_ptr<WavetableCreator> scratch;
        static thread_local std::unique_ptr<vital::Wavetable> scratchTable;
        const bool wasLines = [&]
        {
            const auto& groups = original["groups"];
            if (groups.size() != 1 || ! groups[0].count ("components") || groups[0]["components"].size() != 1)
                return false;
            return groups[0]["components"][0].value ("type", std::string()) == "Line Source";
        }();
        if (! wasLines)
        {
            if (scratchTable == nullptr)
            {
                scratchTable = std::make_unique<vital::Wavetable> (vital::kNumOscillatorWaveFrames);
                scratch = std::make_unique<WavetableCreator> (scratchTable.get());
            }
            static json shownOriginal;
            if (shownOriginal != original)
            {
                scratch->jsonToState (original);
                scratch->render();
                shownOriginal = original;
            }
            const int frames = juce::jmax (1, scratchTable->numFrames());
            const int pos = juce::jlimit (0, frames - 1, src->getFrameAt (selected)->position());
            if (const auto* data = scratchTable->getBuffer (pos))
                bg.assign (data, data + vital::WaveFrame::kWaveformSize);
        }
    }
    curve.setBackgroundCurve (std::move (bg));
}

void WaveEditor::selectKeyframe (int index)
{
    if (auto* src = source())
    {
        selected = juce::jlimit (0, src->numFrames() - 1, index);
        updateBackground();
        curve.modelChanged();
        keyframes->repaint();
    }
}

//==============================================================================
void WaveEditor::convertToPoints()
{
    auto* cr = creator();
    auto* table = ctx.proc.getWavetable (osc);
    if (cr == nullptr || table == nullptr || isEditable())
        return;

    edit ("Convert to points", [this, cr, table]
    {
        const int frames = juce::jlimit (1, vital::kNumOscillatorWaveFrames, table->numFrames());
        const int keys = juce::jmin (frames, 5);
        const auto name = cr->getName();

        std::vector<std::vector<std::pair<float, float>>> shapes;
        std::vector<int> positions;
        for (int k = 0; k < keys; ++k)
        {
            const int pos = keys > 1 ? juce::roundToInt ((float) k * (float) (frames - 1) / (float) (keys - 1)) : 0;
            const auto* data = table->getBuffer (pos);
            std::vector<std::pair<float, float>> points;
            for (int i = 0; i < convertPoints; ++i)
            {
                const float x = (float) i / (float) (convertPoints - 1);
                const int sample = juce::jmin (vital::WaveFrame::kWaveformSize - 1, juce::roundToInt (x * (float) vital::WaveFrame::kWaveformSize)) ;
                const float v = data != nullptr ? data[i == convertPoints - 1 ? 0 : sample] : 0.0f;
                points.push_back ({ x, juce::jlimit (0.0f, 1.0f, 0.5f - 0.5f * v) });
            }
            shapes.push_back (std::move (points));
            positions.push_back (pos);
        }

        cr->clear();
        auto* group = new WavetableGroup();
        auto* src = new WaveLineSource();
        for (int k = 0; k < keys; ++k)
        {
            auto* kf = dynamic_cast<WaveLineSource::WaveLineSourceKeyframe*> (src->insertNewKeyframe (positions[(size_t) k]));
            setLine (*kf->getLineGenerator(), shapes[(size_t) k], false);
        }
        src->setNumPoints (convertPoints);
        group->addComponent (src);
        cr->addGroup (group);
        cr->setName (name);
        selected = 0;
        render();
    });
}

void WaveEditor::applyShape (int shape)
{
    auto* src = source();
    if (src == nullptr)
        return;
    edit ("Shape", [this, src, shape]
    {
        std::vector<std::pair<float, float>> pts;
        bool smooth = false;
        switch (shape)
        {
            case 0:  pts = { { 0.0f, 0.5f }, { 0.25f, 0.0f }, { 0.75f, 1.0f }, { 1.0f, 0.5f } }; smooth = true; break;   // sine
            case 1:  pts = { { 0.0f, 0.5f }, { 0.25f, 0.0f }, { 0.75f, 1.0f }, { 1.0f, 0.5f } }; break;                  // triangle
            case 2:  pts = { { 0.0f, 0.5f }, { 0.5f, 0.0f }, { 0.5f, 1.0f }, { 1.0f, 0.5f } }; break;                    // saw
            case 3:  pts = { { 0.0f, 0.0f }, { 0.5f, 0.0f }, { 0.5f, 1.0f }, { 1.0f, 1.0f } }; break;                    // square
            default: pts = { { 0.0f, 0.0f }, { 0.25f, 0.0f }, { 0.25f, 1.0f }, { 1.0f, 1.0f } }; break;                  // pulse 25 %
        }

        // All keyframes must keep one point count, and nothing may be thrown
        // away: the side with fewer points gets extra points on its own
        // segments (the shape stays as it is), so the others keep their waves.
        const int current = src->getKeyframe (selected)->getNumPoints();
        if (shape == 0 && (int) pts.size() < current)
        {
            pts.clear();
            for (int i = 0; i < current; ++i)
            {
                const float x = (float) i / (float) (current - 1);
                pts.push_back ({ x, 0.5f - 0.5f * std::sin (juce::MathConstants<float>::twoPi * x) });
            }
            smooth = false;
        }
        else
        {
            padPoints (pts, current);
        }
        const int count = (int) pts.size();
        for (int k = 0; k < src->numFrames(); ++k)
        {
            auto* g = src->getKeyframe (k)->getLineGenerator();
            if (k == selected)
                setLine (*g, pts, smooth);
            else if (g->getNumPoints() < count)
                padLine (*g, count);
            g->render();
        }
        src->setNumPoints (count);
        render();
    });
}

void WaveEditor::flip (bool horizontal)
{
    auto* l = line();
    if (l == nullptr)
        return;
    edit (horizontal ? "Flip horizontal" : "Flip vertical", [this, l, horizontal]
    {
        const int n = l->getNumPoints();
        std::vector<std::pair<float, float>> pts ((size_t) n);
        std::vector<float> powers ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            pts[(size_t) i] = l->getPoint (i);
            powers[(size_t) i] = l->getPower (i);
        }
        for (int i = 0; i < n; ++i)
        {
            if (horizontal)
            {
                const auto p = pts[(size_t) (n - 1 - i)];
                l->setPoint (i, { 1.0f - p.first, p.second });
                // segment i (i -> i+1) is the old segment n-2-i, walked backwards
                l->setPower (i, i < n - 1 ? -powers[(size_t) (n - 2 - i)] : 0.0f);
            }
            else
            {
                l->setPoint (i, { pts[(size_t) i].first, 1.0f - pts[(size_t) i].second });
                l->setPower (i, -powers[(size_t) i]);
            }
        }
        l->render();
        render();
    });
}

void WaveEditor::normalize()
{
    auto* l = line();
    if (l == nullptr)
        return;
    edit ("Normalize", [this, l]
    {
        float peak = 0.0f;
        for (int i = 0; i < l->getNumPoints(); ++i)
            peak = juce::jmax (peak, std::abs (1.0f - 2.0f * l->getPoint (i).second));
        if (peak > 1.0e-4f)
            for (int i = 0; i < l->getNumPoints(); ++i)
            {
                const auto p = l->getPoint (i);
                const float v = (1.0f - 2.0f * p.second) / peak;
                l->setPoint (i, { p.first, juce::jlimit (0.0f, 1.0f, 0.5f - 0.5f * v) });
            }
        l->render();
        render();
    });
}

void WaveEditor::randomize()
{
    auto* l = line();
    if (l == nullptr)
        return;
    edit ("Randomize", [this, l]
    {
        auto& random = juce::Random::getSystemRandom();
        for (int i = 0; i < l->getNumPoints(); ++i)
        {
            l->setPoint (i, { l->getPoint (i).first, random.nextFloat() });
            l->setPower (i, 0.0f);
        }
        l->render();
        render();
    });
}

void WaveEditor::showShapeMenu()
{
    juce::PopupMenu menu;
    const char* names[] { "Sine", "Triangle", "Saw", "Square", "Pulse" };
    for (int i = 0; i < 5; ++i)
        menu.addItem (i + 1, names[i]);
    juce::Component::SafePointer<WaveEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&shapeButton), [safe] (int r)
    {
        if (safe != nullptr && r > 0)
            safe->applyShape (r - 1);
    });
}

//==============================================================================
void WaveEditor::addKeyframe (bool duplicate)
{
    auto* src = source();
    if (src == nullptr)
        return;

    // Free position: middle of the gap after the selected keyframe (or of
    // the largest gap if that one is full)
    std::vector<int> used;
    for (int i = 0; i < src->numFrames(); ++i)
        used.push_back (src->getFrameAt (i)->position());
    auto gapAfter = [&] (int index)
    {
        const int from = used[(size_t) index];
        const int to = index + 1 < (int) used.size() ? used[(size_t) index + 1] : maxPosition + 1;
        return std::pair<int, int> { from, to };
    };
    int target = -1;
    auto [from, to] = gapAfter (selected);
    if (to - from >= 2)
        target = (from + to) / 2;
    else
    {
        int bestSpan = 1;
        for (int i = 0; i < (int) used.size(); ++i)
        {
            const auto [a, b] = gapAfter (i);
            if (b - a > bestSpan) { bestSpan = b - a; target = (a + b) / 2; }
        }
    }
    if (target < 0 || target > maxPosition)
    {
        if (ctx.toast) ctx.toast ("No free position for another keyframe");
        return;
    }

    edit (duplicate ? "Duplicate keyframe" : "Add keyframe", [this, src, duplicate, target]
    {
        auto* copyFrom = src->getKeyframe (selected);
        auto* kf = src->insertNewKeyframe (target);
        if (duplicate)
            kf->copy (copyFrom);
        selected = src->indexOf (kf);
        render();
    });
}

void WaveEditor::deleteKeyframe()
{
    auto* src = source();
    if (src == nullptr || src->numFrames() <= 1)
        return;
    edit ("Delete keyframe", [this, src]
    {
        src->remove (src->getFrameAt (selected));
        selected = juce::jmax (0, selected - 1);
        render();
    });
}

void WaveEditor::moveKeyframe (int index, int newPosition)
{
    auto* src = source();
    if (src == nullptr || index < 0 || index >= src->numFrames())
        return;
    for (int i = 0; i < src->numFrames(); ++i)
        if (i != index && src->getFrameAt (i)->position() == newPosition)
            return;   // occupied
    edit ("Move keyframe", [this, src, index, newPosition]
    {
        auto* kf = src->getFrameAt (index);
        kf->setPosition (newPosition);
        src->reposition (kf);
        selected = src->indexOf (kf);
        render();
    });
}

void WaveEditor::cancel()
{
    auto* cr = creator();
    if (cr == nullptr || ! original.count ("groups"))
        return;
    if (cr->stateToJson() == original)
        return;   // nothing changed: nothing renders
    cr->jsonToState (original);
    render();
}

//==============================================================================
void WaveEditor::tick()
{
    preview.tick();
    if (! shownEditable)
    {
        auto* table = ctx.proc.getWavetable (osc);
        if (table != nullptr && table->getVersion() != shownVersion)
        {
            shownVersion = table->getVersion();
            refreshAll();
        }
    }
}

void WaveEditor::resized()
{
    auto r = getLocalBounds().reduced (16, 12);

    auto top = r.removeFromTop (28);
    doneButton.setBounds (top.removeFromRight (72));
    top.removeFromRight (6);
    cancelButton.setBounds (top.removeFromRight (80));
    top.removeFromRight (16);
    redoButton.setBounds (top.removeFromRight (60));
    top.removeFromRight (4);
    undoButton.setBounds (top.removeFromRight (60));

    r.removeFromTop (10);
    auto tools = r.removeFromTop (28);
    for (auto* b : { &shapeButton, &flipH, &flipV, &normalizeButton, &randomButton })
    {
        b->setBounds (tools.removeFromLeft (b == &normalizeButton ? 92 : 72));
        tools.removeFromLeft (6);
    }
    tools.removeFromLeft (12);
    smoothButton.setBounds (tools.removeFromLeft (76));
    tools.removeFromLeft (6);
    pencilButton.setBounds (tools.removeFromLeft (76));
    gridY.setBounds (tools.removeFromRight (100));
    tools.removeFromRight (6);
    gridX.setBounds (tools.removeFromRight (100));

    r.removeFromTop (12);
    barArea = r.removeFromBottom (64);
    r.removeFromBottom (8);
    sideArea = r.removeFromRight (240);
    r.removeFromRight (16);
    editorArea = r;

    curve.setBounds (editorArea);
    convertButton.setBounds (editorArea.getCentreX() - 100, editorArea.getY() + 70, 200, 32);
    preview.setBounds (sideArea.removeFromTop (sideArea.getHeight() - 110).reduced (0, 4));
    position.place ({ sideArea.getCentreX(), sideArea.getY() + 8 }, 80);

    auto bar = barArea;
    deleteButton.setBounds (bar.removeFromRight (80).withSizeKeepingCentre (80, 28));
    bar.removeFromRight (6);
    duplicateButton.setBounds (bar.removeFromRight (92).withSizeKeepingCentre (92, 28));
    bar.removeFromRight (6);
    addButton.setBounds (bar.removeFromRight (100).withSizeKeepingCentre (100, 28));
    bar.removeFromRight (16);
    keyframes->setBounds (bar);
}

void WaveEditor::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    // The panel itself is part of the editor's cached background layer

    String title = "WAVE EDITOR   OSC " + String (osc + 1);
    if (auto* cr = creator())
        title << "   " << String (cr->getName()).toUpperCase();
    drawPanelTitle (g, t, title, getLocalBounds().reduced (16, 12).removeFromTop (28), true);

    if (! shownEditable)
    {
        const auto r = editorArea.toFloat();
        g.setColour (t.knobBody);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        if (! samplePreview.empty())
        {
            Path p;
            const auto plot = r.reduced (12.0f, 24.0f);
            const int n = (int) samplePreview.size();
            for (int i = 0; i < n; i += 4)
            {
                const float x = plot.getX() + plot.getWidth() * (float) i / (float) (n - 1);
                const float y = plot.getCentreY() - samplePreview[(size_t) i] * plot.getHeight() * 0.5f;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (t.textSecondary);
            g.strokePath (p, PathStrokeType (1.5f));
        }
        g.setColour (t.textPrimary);
        g.setFont (LookAndFeel::font (12.0f));
        g.drawFittedText ("This wavetable is made of samples and is shown unchanged.\nConvert it to points to edit it.",
                          editorArea.withHeight (60).reduced (20, 8), Justification::centred, 2);
    }

    g.setFont (LookAndFeel::labelFont (9.0f));
    g.setColour (t.textSecondary);
    g.drawText ("KEYFRAMES", barArea.withWidth (100).translated (0, -10), Justification::centredLeft);
}
}
