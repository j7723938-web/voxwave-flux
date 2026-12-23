#include "Curves.h"

namespace flux::ui
{
namespace
{
    constexpr float pointRadius = 4.5f, hitRadius = 9.0f;

    float physicalScale (juce::Graphics& g)
    {
        return juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    }

    /** Ramer-Douglas-Peucker on normalised points. */
    void simplify (const std::vector<std::pair<float, float>>& in, size_t a, size_t b, float epsilon, std::vector<bool>& keep)
    {
        if (b <= a + 1)
            return;
        float maxDistance = 0.0f;
        size_t index = a;
        const auto [x0, y0] = in[a];
        const auto [x1, y1] = in[b];
        const float dx = x1 - x0, dy = y1 - y0;
        const float length = std::sqrt (dx * dx + dy * dy) + 1.0e-9f;
        for (size_t i = a + 1; i < b; ++i)
        {
            const float d = std::abs (dy * in[i].first - dx * in[i].second + x1 * y0 - y1 * x0) / length;
            if (d > maxDistance)
            {
                maxDistance = d;
                index = i;
            }
        }
        if (maxDistance > epsilon)
        {
            keep[index] = true;
            simplify (in, a, index, epsilon, keep);
            simplify (in, index, b, epsilon, keep);
        }
    }
}

//==============================================================================
CurveEditor::CurveEditor()
{
    setRepaintsOnMouseActivity (false);
}

void CurveEditor::setModel (CurveModel* m, juce::UndoManager* undoManager)
{
    model = m;
    undo = undoManager;
    selected.clear();
    hovered = hoveredSegment = dragPoint = dragSegment = -1;
    modelChanged();
}

void CurveEditor::modelChanged()
{
    cache = {};
    repaint();
}

juce::Rectangle<float> CurveEditor::plot() const
{
    return getLocalBounds().toFloat().reduced (compact ? 8.0f : 12.0f, compact ? 8.0f : 12.0f);
}

juce::Point<float> CurveEditor::toScreen (std::pair<float, float> p) const
{
    const auto r = plot();
    return { r.getX() + p.first * r.getWidth(), r.getY() + p.second * r.getHeight() };
}

std::pair<float, float> CurveEditor::fromScreen (juce::Point<float> pos, bool snapIt) const
{
    const auto r = plot();
    float x = juce::jlimit (0.0f, 1.0f, (pos.x - r.getX()) / r.getWidth());
    float y = juce::jlimit (0.0f, 1.0f, (pos.y - r.getY()) / r.getHeight());
    if (snapIt)
    {
        x = std::round (x * (float) gridX) / (float) gridX;
        y = std::round (y * (float) gridY) / (float) gridY;
    }
    return { x, y };
}

int CurveEditor::hitPoint (juce::Point<float> pos) const
{
    if (model == nullptr || model->line() == nullptr)
        return -1;
    auto* line = model->line();
    int best = -1;
    float bestDistance = hitRadius;
    for (int i = line->getNumPoints() - 1; i >= 0; --i)
    {
        const float d = toScreen (line->getPoint (i)).getDistanceFrom (pos);
        if (d < bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

float CurveEditor::valueAt (float x) const
{
    auto* line = model != nullptr ? model->line() : nullptr;
    if (line == nullptr)
        return 0.5f;
    const int resolution = line->resolution();
    const auto* buffer = line->getBuffer();
    const float position = juce::jlimit (0.0f, 1.0f, x) * (float) (resolution - 1);
    const int i = juce::jlimit (0, resolution - 2, (int) position);
    const float frac = position - (float) i;
    return buffer[i] + frac * (buffer[i + 1] - buffer[i]);
}

int CurveEditor::hitSegment (juce::Point<float> pos) const
{
    if (model == nullptr || model->line() == nullptr)
        return -1;
    auto* line = model->line();
    const auto r = plot();
    const float x = (pos.x - r.getX()) / r.getWidth();
    if (x < 0.0f || x > 1.0f)
        return -1;
    const float curveY = r.getBottom() - valueAt (x) * r.getHeight();
    if (std::abs (curveY - pos.y) > 8.0f)
        return -1;
    for (int i = 0; i < line->getNumPoints() - 1; ++i)
        if (x >= line->getPoint (i).first && x <= line->getPoint (i + 1).first)
            return i;
    return -1;
}

void CurveEditor::renderCache()
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    const float scale = cacheScale;
    cache = Image (Image::ARGB, jmax (1, roundToInt ((float) getWidth() * scale)), jmax (1, roundToInt ((float) getHeight() * scale)), true);
    Graphics g (cache);
    g.addTransform (AffineTransform::scale (scale));

    const auto r = plot();

    // Grid
    g.setColour (t.textSecondary.withAlpha (0.10f));
    for (int i = 1; i < gridX; ++i)
        g.drawVerticalLine (roundToInt (r.getX() + r.getWidth() * (float) i / (float) gridX), r.getY(), r.getBottom());
    for (int i = 1; i < gridY; ++i)
        g.drawHorizontalLine (roundToInt (r.getY() + r.getHeight() * (float) i / (float) gridY), r.getX(), r.getRight());
    g.setColour (t.textSecondary.withAlpha (0.18f));
    g.drawRect (r, 1.0f);
    if (bipolar)
    {
        g.setColour (t.textSecondary.withAlpha (0.28f));
        g.drawHorizontalLine (roundToInt (r.getCentreY()), r.getX(), r.getRight());
    }

    // Original curve behind (grey)
    if (! background.empty())
    {
        Path p;
        const int n = (int) background.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1);
            const float y = r.getBottom() - jlimit (0.0f, 1.0f, (background[(size_t) i] + 1.0f) * 0.5f) * r.getHeight();
            if (i == 0) p.startNewSubPath (x, y);
            else        p.lineTo (x, y);
        }
        g.setColour (t.textSecondary.withAlpha (0.45f));
        g.strokePath (p, PathStrokeType (1.5f));
    }

    auto* line = model != nullptr ? model->line() : nullptr;
    if (line == nullptr)
        return;

    const int resolution = line->resolution();
    const auto* buffer = line->getBuffer();
    const int step = jmax (1, resolution / jmax (64, roundToInt (r.getWidth() * 1.5f)));
    Path path;
    for (int i = 0; i < resolution; i += step)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) (resolution - 1);
        const float y = r.getBottom() - jlimit (0.0f, 1.0f, buffer[i]) * r.getHeight();
        if (i == 0) path.startNewSubPath (x, y);
        else        path.lineTo (x, y);
    }
    path.lineTo (r.getRight(), r.getBottom() - jlimit (0.0f, 1.0f, buffer[resolution - 1]) * r.getHeight());

    Path fill (path);
    const float base = bipolar ? r.getCentreY() : r.getBottom();
    fill.lineTo (r.getRight(), base);
    fill.lineTo (r.getX(), base);
    fill.closeSubPath();
    g.setGradientFill (ColourGradient (t.accent.withAlpha (0.25f), 0.0f, r.getY(), t.accent.withAlpha (0.02f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (t.accent);
    g.strokePath (path, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
}

juce::Rectangle<float> CurveEditor::dotArea (float p) const
{
    const auto r = plot();
    const float x = r.getX() + juce::jlimit (0.0f, 1.0f, p) * r.getWidth();
    return { x - 9.0f, 0.0f, 18.0f, (float) getHeight() };
}

void CurveEditor::setPhase (float p)
{
    if (std::abs (p - phase) < 0.002f || (p < 0.0f && phase < 0.0f))
        return;
    if (phase >= 0.0f)
        repaint (dotArea (phase).getSmallestIntegerContainer());
    phase = p;
    if (phase >= 0.0f)
        repaint (dotArea (phase).getSmallestIntegerContainer());
}

void CurveEditor::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    const float scale = physicalScale (g);
    if (cache.isNull() || ! exactlyEqual (scale, cacheScale))
    {
        cacheScale = scale;
        renderCache();
    }
    g.drawImageTransformed (cache, AffineTransform::scale (1.0f / cacheScale));

    auto* line = model != nullptr ? model->line() : nullptr;
    if (line == nullptr)
        return;

    if (! pencil)
        for (int i = 0; i < line->getNumPoints(); ++i)
        {
            const auto c = toScreen (line->getPoint (i));
            const bool isSelected = std::find (selected.begin(), selected.end(), i) != selected.end();
            const bool active = i == hovered || i == dragPoint || isSelected;
            const float radius = active ? pointRadius + 1.5f : pointRadius;
            if (active)
            {
                g.setColour (t.accent.withAlpha (0.3f));
                g.fillEllipse (Rectangle<float> (radius * 3.2f, radius * 3.2f).withCentre (c));
            }
            g.setColour (active ? t.accent : t.textPrimary.withAlpha (0.9f));
            g.fillEllipse (Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c));
        }

    if (hoveredSegment >= 0 && dragPoint < 0 && ! pencil)
    {
        const auto a = toScreen (line->getPoint (hoveredSegment)), b = toScreen (line->getPoint (hoveredSegment + 1));
        const float mx = (a.x + b.x) * 0.5f;
        const auto r = plot();
        const float my = r.getBottom() - valueAt ((mx - r.getX()) / r.getWidth()) * r.getHeight();
        g.setColour (t.accent.withAlpha (0.6f));
        g.drawEllipse (Rectangle<float> (9.0f, 9.0f).withCentre ({ mx, my }), 1.5f);
    }

    if (lassoActive)
    {
        g.setColour (t.accent.withAlpha (0.12f));
        g.fillRect (lasso);
        g.setColour (t.accent.withAlpha (0.7f));
        g.drawRect (lasso, 1.0f);
    }

    if (stroke.size() > 1)
    {
        Path p;
        p.startNewSubPath (stroke.front());
        for (size_t i = 1; i < stroke.size(); ++i)
            p.lineTo (stroke[i]);
        g.setColour (t.textPrimary);
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    if (phase >= 0.0f)
    {
        const auto r = plot();
        const float x = r.getX() + phase * r.getWidth();
        const float y = r.getBottom() - jlimit (0.0f, 1.0f, valueAt (phase)) * r.getHeight();
        g.setColour (t.textPrimary.withAlpha (0.25f));
        g.drawVerticalLine (roundToInt (x), r.getY(), r.getBottom());
        g.setColour (t.accent.withAlpha (0.4f));
        g.fillEllipse (x - 7.0f, y - 7.0f, 14.0f, 14.0f);
        g.setColour (Colours::white);
        g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
    }
}

//==============================================================================
void CurveEditor::beginEdit()
{
    if (editing || model == nullptr)
        return;
    editStart = model->snapshot();
    editing = true;
}

void CurveEditor::endEdit()
{
    if (! editing || model == nullptr)
        return;
    editing = false;
    auto after = model->snapshot();
    model->changed (true);
    if (undo != nullptr && after != editStart)
    {
        undo->beginNewTransaction ("Edit curve");
        undo->perform (new CurveEdit (*model, editStart, after));
    }
    if (onEdited)
        onEdited();
}

void CurveEditor::mouseMove (const juce::MouseEvent& e)
{
    const int h = pencil ? -1 : hitPoint (e.position);
    const int s = (h < 0 && ! pencil) ? hitSegment (e.position) : -1;
    if (h != hovered || s != hoveredSegment)
    {
        hovered = h;
        hoveredSegment = s;
        setMouseCursor (pencil ? juce::MouseCursor::CrosshairCursor
                               : h >= 0 ? juce::MouseCursor::DraggingHandCursor
                               : s >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void CurveEditor::mouseExit (const juce::MouseEvent&)
{
    hovered = hoveredSegment = -1;
    repaint();
}

void CurveEditor::mouseDown (const juce::MouseEvent& e)
{
    if (model == nullptr || model->line() == nullptr || e.mods.isPopupMenu())
        return;
    auto* line = model->line();

    if (pencil)
    {
        beginEdit();
        stroke = { e.position };
        return;
    }

    dragPoint = hitPoint (e.position);
    if (dragPoint >= 0)
    {
        const bool inSelection = std::find (selected.begin(), selected.end(), dragPoint) != selected.end();
        if (! inSelection)
            selected = { dragPoint };
        movingSelection = selected.size() > 1;
        selectionStart.clear();
        for (int i : selected)
            selectionStart.push_back (line->getPoint (i));
        beginEdit();
        return;
    }

    dragSegment = hitSegment (e.position);
    if (dragSegment >= 0)
    {
        segmentStartPower = line->getPower (dragSegment);
        beginEdit();
        return;
    }

    selected.clear();
    lassoActive = true;
    lasso = juce::Rectangle<float> (e.position, e.position);
    repaint();
}

void CurveEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (model == nullptr || model->line() == nullptr)
        return;
    auto* line = model->line();
    const int last = line->getNumPoints() - 1;
    const bool snapIt = snap && ! e.mods.isAltDown();

    if (pencil)
    {
        if (stroke.empty() || stroke.back().getDistanceFrom (e.position) > 2.0f)
            stroke.push_back (e.position);
        repaint();
        return;
    }

    if (lassoActive)
    {
        lasso = juce::Rectangle<float> (e.getMouseDownPosition().toFloat(), e.position);
        selected.clear();
        for (int i = 0; i <= last; ++i)
            if (lasso.contains (toScreen (line->getPoint (i))))
                selected.push_back (i);
        repaint();
        return;
    }

    if (dragSegment >= 0)
    {
        const float power = juce::jlimit (-20.0f, 20.0f, segmentStartPower + (float) e.getDistanceFromDragStartY() * 0.08f);
        line->setPower (dragSegment, power);
    }
    else if (dragPoint >= 0)
    {
        const auto r = plot();
        auto target = fromScreen (e.position, false);
        const auto origin = selectionStart.empty() ? line->getPoint (dragPoint) : selectionStart[(size_t) std::distance (selected.begin(), std::find (selected.begin(), selected.end(), dragPoint))];
        float dx = target.first - origin.first, dy = target.second - origin.second;
        if (snapIt)
        {
            // snap the dragged point; the rest of the selection follows by the same offset
            const auto snapped = fromScreen (e.position, true);
            dx = snapped.first - origin.first;
            dy = snapped.second - origin.second;
        }
        juce::ignoreUnused (r);

        for (size_t s = 0; s < selected.size(); ++s)
        {
            const int i = selected[s];
            auto p = selectionStart[s];
            float x = p.first + dx, y = juce::jlimit (0.0f, 1.0f, p.second + dy);
            if (i == 0)          x = 0.0f;
            else if (i == last)  x = 1.0f;
            else
            {
                const float lo = line->getPoint (i - 1).first, hi = line->getPoint (i + 1).first;
                x = juce::jlimit (lo, hi, x);
            }
            line->setPoint (i, { x, y });
            if (model->tiedEnds() && ! e.mods.isShiftDown())
            {
                if (i == 0)          line->setPoint (last, { 1.0f, y });
                else if (i == last)  line->setPoint (0, { 0.0f, y });
            }
        }
    }
    else
    {
        return;
    }

    line->render();
    model->changed (false);
    cache = {};
    repaint();
}

void CurveEditor::mouseUp (const juce::MouseEvent&)
{
    if (pencil && ! stroke.empty())
        finishPencil();
    if (lassoActive)
    {
        lassoActive = false;
        repaint();
    }
    dragPoint = dragSegment = -1;
    movingSelection = false;
    endEdit();
    cache = {};
    repaint();
}

void CurveEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (model == nullptr || model->line() == nullptr || pencil)
        return;
    auto* line = model->line();
    const int hit = hitPoint (e.position);
    beginEdit();
    if (hit > 0 && hit < line->getNumPoints() - 1)
    {
        model->deletePoint (hit);
    }
    else if (hit < 0 && line->getNumPoints() < LineGenerator::kMaxPoints)
    {
        const auto p = fromScreen (e.position, snap && ! e.mods.isAltDown());
        int index = 1;
        while (index < line->getNumPoints() && line->getPoint (index).first < p.first)
            ++index;
        model->insertPoint (index, p);
    }
    selected.clear();
    hovered = -1;
    endEdit();
    cache = {};
    repaint();
}

void CurveEditor::finishPencil()
{
    auto* line = model->line();
    // Stroke -> normalised, sorted by x, one point per x step
    std::vector<std::pair<float, float>> points;
    for (const auto& s : stroke)
        points.push_back (fromScreen (s, false));
    stroke.clear();
    std::sort (points.begin(), points.end());
    points.erase (std::unique (points.begin(), points.end(), [] (auto& a, auto& b) { return std::abs (a.first - b.first) < 0.004f; }), points.end());
    if (points.size() < 2)
        return;

    std::vector<bool> keep (points.size(), false);
    keep.front() = keep.back() = true;
    simplify (points, 0, points.size() - 1, 0.012f, keep);
    std::vector<std::pair<float, float>> simplified;
    for (size_t i = 0; i < points.size(); ++i)
        if (keep[i])
            simplified.push_back (points[i]);

    const float from = simplified.front().first, to = simplified.back().first;

    // Remove the old points inside the stroke (the end points stay, they move)
    for (int i = line->getNumPoints() - 2; i >= 1; --i)
        if (line->getPoint (i).first >= from && line->getPoint (i).first <= to)
            model->deletePoint (i);

    for (const auto& p : simplified)
    {
        if (line->getNumPoints() >= LineGenerator::kMaxPoints)
            break;
        if (p.first <= 0.0005f)
        {
            line->setPoint (0, { 0.0f, p.second });
            if (model->tiedEnds()) line->setPoint (line->getNumPoints() - 1, { 1.0f, p.second });
            continue;
        }
        if (p.first >= 0.9995f)
        {
            line->setPoint (line->getNumPoints() - 1, { 1.0f, p.second });
            if (model->tiedEnds()) line->setPoint (0, { 0.0f, p.second });
            continue;
        }
        int index = 1;
        while (index < line->getNumPoints() && line->getPoint (index).first < p.first)
            ++index;
        model->insertPoint (index, p);
        line->setPower (index, 0.0f);
    }
    line->render();
}

//==============================================================================
namespace
{
    constexpr float sustainWidth = 0.6f;
    constexpr float maxTime = 2.37842f;
    constexpr float maxShortTime = 1.4142135624f;

    float powerScale (float x, float power)
    {
        if (std::abs (power) < 0.01f)
            return x;
        return (std::exp (power * x) - 1.0f) / (std::exp (power) - 1.0f);
    }

    bool differs (float a, float b) { return std::abs (a - b) > 0.0001f; }
}

EnvelopeView::EnvelopeView (UiContext& c) : ctx (c)
{
    setTooltip ("Drag the points to shape the envelope. Alt-drag bends the curve, double-click resets.");
    setRepaintsOnMouseActivity (false);
    shown = read();
}

void EnvelopeView::setEnvelope (int index)
{
    env = juce::jlimit (0, vital::kNumEnvelopes - 1, index);
    shown = read();
    cache = {};
    repaint();
}

std::string EnvelopeView::control (const char* field) const
{
    return "env_" + std::to_string (env + 1) + "_" + field;
}

EnvelopeView::Values EnvelopeView::read() const
{
    auto& p = ctx.proc;
    return { p.getControlValue (control ("delay")),   p.getControlValue (control ("attack")),
             p.getControlValue (control ("hold")),    p.getControlValue (control ("decay")),
             p.getControlValue (control ("sustain")), p.getControlValue (control ("release")),
             p.getControlValue (control ("attack_power")), p.getControlValue (control ("decay_power")),
             p.getControlValue (control ("release_power")) };
}

void EnvelopeView::tick()
{
    const auto v = read();
    if (differs (v.delay, shown.delay) || differs (v.attack, shown.attack) || differs (v.hold, shown.hold)
        || differs (v.decay, shown.decay) || differs (v.sustain, shown.sustain) || differs (v.release, shown.release)
        || differs (v.attackPower, shown.attackPower) || differs (v.decayPower, shown.decayPower)
        || differs (v.releasePower, shown.releasePower))
    {
        shown = v;
        cache = {};
        repaint();
    }
}

juce::Rectangle<float> EnvelopeView::plotArea() const
{
    return getLocalBounds().toFloat().reduced (10.0f, 10.0f);
}

float EnvelopeView::xScale (const Values& v) const
{
    const float total = v.delay + v.attack + v.hold + v.decay + sustainWidth + v.release;
    return plotArea().getWidth() / juce::jmax (2.4f, total * 1.08f);
}

std::array<juce::Point<float>, EnvelopeView::numNodes + 1> EnvelopeView::nodePositions (const Values& v) const
{
    const auto r = plotArea();
    const float s = dragged != none ? dragScale : xScale (v);
    const float top = r.getY(), bottom = r.getBottom();
    const float sustainY = bottom - v.sustain * r.getHeight();

    float x = r.getX();
    std::array<juce::Point<float>, numNodes + 1> p;
    p[0] = { x, bottom };
    x += v.delay * s;    p[1 + delayNode]   = { x, bottom };
    x += v.attack * s;   p[1 + attackNode]  = { x, top };
    x += v.hold * s;     p[1 + holdNode]    = { x, top };
    x += v.decay * s;    p[1 + decayNode]   = { x, sustainY };
    x += sustainWidth * s + v.release * s;
    p[1 + releaseNode] = { x, bottom };
    return p;
}

juce::Path EnvelopeView::curvePath (const Values& v) const
{
    const auto p = nodePositions (v);
    const float s = dragged != none ? dragScale : xScale (v);
    juce::Path path;
    path.startNewSubPath (p[0]);
    path.lineTo (p[1 + delayNode]);

    auto segment = [&path] (juce::Point<float> a, juce::Point<float> b, float power, bool rising)
    {
        constexpr int steps = 24;
        for (int i = 1; i <= steps; ++i)
        {
            const float t = (float) i / steps;
            const float shaped = rising ? powerScale (t, power) : 1.0f - powerScale (1.0f - t, -power);
            path.lineTo (a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * shaped);
        }
    };

    segment (p[1 + delayNode], p[1 + attackNode], v.attackPower, true);
    path.lineTo (p[1 + holdNode]);
    segment (p[1 + holdNode], p[1 + decayNode], v.decayPower, false);
    const juce::Point<float> sustainEnd { p[1 + releaseNode].x - v.release * s, p[1 + decayNode].y };
    path.lineTo (sustainEnd);
    segment (sustainEnd, p[1 + releaseNode], v.releasePower, false);
    return path;
}

int EnvelopeView::hitNode (juce::Point<float> pos) const
{
    const auto p = nodePositions (shown);
    int best = none;
    float bestDistance = 12.0f;
    for (int n = numNodes - 1; n >= 0; --n)
    {
        const auto d = p[(size_t) n + 1].getDistanceFrom (pos);
        if (d < bestDistance)
        {
            bestDistance = d;
            best = n;
        }
    }
    return best;
}

void EnvelopeView::renderCache()
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    cache = Image (Image::ARGB, jmax (1, roundToInt ((float) getWidth() * cacheScale)), jmax (1, roundToInt ((float) getHeight() * cacheScale)), true);
    Graphics g (cache);
    g.addTransform (AffineTransform::scale (cacheScale));
    const auto r = plotArea();

    g.setColour (t.textSecondary.withAlpha (0.10f));
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine (roundToInt (r.getY() + r.getHeight() * (float) i / 4.0f), r.getX(), r.getRight());

    const auto path = curvePath (shown);
    Path fill (path);
    const auto p = nodePositions (shown);
    fill.lineTo (p[1 + releaseNode].x, r.getBottom());
    fill.lineTo (r.getX(), r.getBottom());
    fill.closeSubPath();
    g.setGradientFill (ColourGradient (t.accent.withAlpha (0.28f), 0.0f, r.getY(), t.accent.withAlpha (0.02f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (t.accent);
    g.strokePath (path, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
}

void EnvelopeView::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    const float scale = physicalScale (g);
    if (cache.isNull() || ! exactlyEqual (scale, cacheScale))
    {
        cacheScale = scale;
        renderCache();
    }
    g.drawImageTransformed (cache, AffineTransform::scale (1.0f / cacheScale));

    const auto p = nodePositions (shown);
    for (int n = 0; n < numNodes; ++n)
    {
        const auto c = p[(size_t) n + 1];
        const bool active = n == hovered || n == dragged;
        const float radius = active ? 6.0f : 4.5f;
        if (active)
        {
            g.setColour (t.accent.withAlpha (0.35f));
            g.fillEllipse (c.x - radius * 1.8f, c.y - radius * 1.8f, radius * 3.6f, radius * 3.6f);
        }
        g.setColour (active ? t.accent : t.textPrimary);
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f);
    }

    if (hovered != none || dragged != none)
    {
        static const char* labels[] { "DELAY", "ATTACK", "HOLD", "DECAY", "RELEASE" };
        static const char* fields[] { "delay", "attack", "hold", "decay", "release" };
        const int n = dragged != none ? dragged : hovered;
        String text = String (labels[n]) + "  " + formatValue (control (fields[n]), ctx.proc.getControlValue (control (fields[n])));
        if (n == decayNode)
            text << "   SUSTAIN  " << formatValue (control ("sustain"), shown.sustain);
        g.setFont (LookAndFeel::font (10.0f, true, 1.0f));
        g.setColour (t.textPrimary);
        g.drawText (text, getLocalBounds().reduced (12, 4).removeFromTop (14), Justification::centredRight);
    }
}

void EnvelopeView::mouseMove (const juce::MouseEvent& e)
{
    const auto n = hitNode (e.position);
    if (n != hovered)
    {
        hovered = n;
        setMouseCursor (n == none ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor);
        repaint();
    }
}

void EnvelopeView::mouseExit (const juce::MouseEvent&)
{
    hovered = none;
    repaint();
}

void EnvelopeView::mouseDown (const juce::MouseEvent& e)
{
    dragged = hitNode (e.position);
    if (dragged == none)
        return;
    dragStart = shown;
    dragScale = xScale (shown);
    for (auto* f : { "delay", "attack", "hold", "decay", "sustain", "release", "attack_power", "decay_power", "release_power" })
        ctx.proc.beginChangeGesture (control (f));
}

void EnvelopeView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged == none)
        return;
    const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
    const float dx = fine * (float) e.getDistanceFromDragStartX() / dragScale;
    const float dy = fine * (float) e.getDistanceFromDragStartY() / plotArea().getHeight();
    auto& p = ctx.proc;

    if (e.mods.isAltDown())
    {
        const float bend = -dy * 20.0f;
        if (dragged == attackNode)       p.setControlFromUi (control ("attack_power"), dragStart.attackPower + bend);
        else if (dragged == decayNode)   p.setControlFromUi (control ("decay_power"), dragStart.decayPower + bend);
        else if (dragged == releaseNode) p.setControlFromUi (control ("release_power"), dragStart.releasePower + bend);
    }
    else
    {
        switch (dragged)
        {
            case delayNode:   p.setControlFromUi (control ("delay"), juce::jlimit (0.0f, maxShortTime, dragStart.delay + dx)); break;
            case attackNode:  p.setControlFromUi (control ("attack"), juce::jlimit (0.0f, maxTime, dragStart.attack + dx)); break;
            case holdNode:    p.setControlFromUi (control ("hold"), juce::jlimit (0.0f, maxShortTime, dragStart.hold + dx)); break;
            case decayNode:
                p.setControlFromUi (control ("decay"), juce::jlimit (0.0f, maxTime, dragStart.decay + dx));
                p.setControlFromUi (control ("sustain"), juce::jlimit (0.0f, 1.0f, dragStart.sustain - dy));
                break;
            case releaseNode: p.setControlFromUi (control ("release"), juce::jlimit (0.0f, maxTime, dragStart.release + dx)); break;
            default: break;
        }
    }
    shown = read();
    cache = {};
    repaint();
}

void EnvelopeView::mouseUp (const juce::MouseEvent&)
{
    if (dragged == none)
        return;
    for (auto* f : { "delay", "attack", "hold", "decay", "sustain", "release", "attack_power", "decay_power", "release_power" })
        ctx.proc.endChangeGesture (control (f));
    dragged = none;
    cache = {};
    repaint();
}

void EnvelopeView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto n = hitNode (e.position);
    if (n == none)
        return;
    static const char* fields[] { "delay", "attack", "hold", "decay", "release" };
    const auto c = control (fields[n]);
    ctx.proc.setControlFromUi (c, details (c).default_value);
    if (n == decayNode)
        ctx.proc.setControlFromUi (control ("sustain"), details (control ("sustain")).default_value);
    shown = read();
    cache = {};
    repaint();
}
}
