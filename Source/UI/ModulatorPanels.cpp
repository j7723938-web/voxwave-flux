#include "ModulatorPanels.h"
#include "../DSP/EnvelopeGenerator.h"

namespace flux::ui
{
namespace
{
    juce::String envId (int e, const char* field) { return "env_" + juce::String (e + 1) + "_" + field; }
    juce::String lfoId (int l, const char* field) { return "lfo_" + juce::String (l + 1) + "_" + field; }
    juce::String rndId (int r, const char* field) { return "rnd_" + juce::String (r + 1) + "_" + field; }

    void setParamValue (juce::RangedAudioParameter* p, float value, bool gesture = true)
    {
        if (p == nullptr) return;
        if (gesture) p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        if (gesture) p->endChangeGesture();
    }

    void drawPlotBackground (juce::Graphics& g, const VoxWaveTheme& t, juce::Rectangle<float> b)
    {
        g.setColour (t.meterBackground);
        g.fillRoundedRectangle (b, 7.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (b.reduced (0.5f), 7.0f, 1.0f);
    }
}

//==============================================================================
EnvelopeDisplay::EnvelopeDisplay (EditorContext& c, int e) : ctx (c), env (e)
{
    setTooltip ("Drag a segment up or down to bend its curve. Double-click resets the curve.");
}

float EnvelopeDisplay::value (EnvField f) const
{
    return paramValue (ctx.apvts, reg()[reg().env (env, f)].id);
}

EnvelopeDisplay::Geometry EnvelopeDisplay::geometry (juce::Rectangle<float> a) const
{
    // Square-root time axis keeps short attacks readable next to long releases.
    const float w[] = { std::sqrt (value (envDelay)), std::sqrt (value (envAttack)), std::sqrt (value (envHold)),
                        std::sqrt (value (envDecay)), 0.0f, std::sqrt (value (envRelease)) };
    float sum = 0;
    for (auto v : w) sum += v;
    const float sustainWidth = a.getWidth() * 0.16f;
    const float scale = (a.getWidth() - sustainWidth) / juce::jmax (sum, 3.2f);

    Geometry geo;
    float x = a.getX();
    for (int i = 0; i < 6; ++i)
    {
        geo.x[i] = x;
        x += i == 4 ? sustainWidth : w[i] * scale;
    }
    geo.end = x;
    return geo;
}

int EnvelopeDisplay::segmentAt (float x) const
{
    const auto geo = geometry (plotArea());
    for (int i = 5; i >= 0; --i)
        if (x >= geo.x[i])
            return x <= (i == 5 ? geo.end : geo.x[i + 1]) + 2.0f ? i : -1;
    return -1;
}

juce::RangedAudioParameter* EnvelopeDisplay::curveParam (int segment) const
{
    const char* field = segment == 1 ? "attack_curve" : segment == 3 ? "decay_curve" : segment == 5 ? "release_curve" : nullptr;
    return field != nullptr ? ctx.apvts.getParameter (envId (env, field)) : nullptr;
}

void EnvelopeDisplay::update()
{
    std::array<float, envFieldCount> now {};
    for (int f = 0; f < envFieldCount; ++f)
        now[(size_t) f] = value ((EnvField) f);

    const bool active = ctx.proc.ui.voiceActive.load();
    const float lv = active ? ctx.proc.ui.envValue[env].load() : -1.0f;
    const int ls = ctx.proc.ui.envStage[env].load();

    if (now != shown || std::abs (lv - liveValue) > 0.003f || ls != liveStage)
    {
        shown = now;
        liveValue = lv;
        liveStage = ls;
        repaint();
    }
}

void EnvelopeDisplay::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    drawPlotBackground (g, t, getLocalBounds().toFloat());

    const auto a = plotArea();
    const auto geo = geometry (a);
    const float sus = value (envSustain);
    const float bA = EnvelopeGenerator::curveToB (value (envAttackCurve));
    const float bD = EnvelopeGenerator::curveToB (value (envDecayCurve));
    const float bR = EnvelopeGenerator::curveToB (value (envReleaseCurve));
    auto yOf = [&a] (float v) { return a.getBottom() - v * a.getHeight(); };

    // grid
    g.setColour (t.panelBorder.withMultipliedAlpha (0.6f));
    for (int i = 1; i < 6; ++i)
        g.drawVerticalLine (roundToInt (geo.x[i]), a.getY(), a.getBottom());

    // segment value at local t in [0,1]
    auto segValue = [&] (int seg, float u) -> float
    {
        switch (seg)
        {
            case 0: return 0.0f;
            case 1: return EnvelopeGenerator::shape (u, bA);
            case 2: return 1.0f;
            case 3: return 1.0f - (1.0f - sus) * EnvelopeGenerator::shape (u, bD);
            case 4: return sus;
            default: return sus * (1.0f - EnvelopeGenerator::shape (u, bR));
        }
    };

    Path p;
    p.startNewSubPath (geo.x[0], yOf (0.0f));
    for (int seg = 0; seg < 6; ++seg)
    {
        const float x0 = geo.x[seg], x1 = seg == 5 ? geo.end : geo.x[seg + 1];
        const int steps = (seg == 1 || seg == 3 || seg == 5) ? juce::jmax (2, (int) ((x1 - x0) / 2.0f)) : 1;
        for (int i = 0; i <= steps; ++i)
        {
            const float u = (float) i / (float) steps;
            p.lineTo (x0 + u * (x1 - x0), yOf (segValue (seg, u)));
        }
    }

    Path fill (p);
    fill.lineTo (geo.end, a.getBottom());
    fill.closeSubPath();
    g.setGradientFill (ColourGradient (t.accent.withAlpha (0.28f), 0, a.getY(), t.accent.withAlpha (0.02f), 0, a.getBottom(), false));
    g.fillPath (fill);

    if (hoverSegment == 1 || hoverSegment == 3 || hoverSegment == 5 || dragSegment >= 0)
    {
        const int s = dragSegment >= 0 ? dragSegment : hoverSegment;
        g.setColour (t.textPrimary.withAlpha (0.06f));
        g.fillRect (Rectangle<float>::leftTopRightBottom (geo.x[s], a.getY(), s == 5 ? geo.end : geo.x[s + 1], a.getBottom()));
    }

    g.setColour (t.accent);
    g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));

    // nodes
    g.setColour (t.textPrimary);
    for (const auto& pt : { Point<float> (geo.x[1], yOf (0)), Point<float> (geo.x[2], yOf (1)), Point<float> (geo.x[3], yOf (1)),
                            Point<float> (geo.x[4], yOf (sus)), Point<float> (geo.x[5], yOf (sus)), Point<float> (geo.end, yOf (0)) })
        g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre (pt));

    // live position of the newest voice
    if (liveValue >= 0.0f && liveStage > 0)
    {
        const int seg = liveStage - 1;   // Stage enum: Idle, Delay, Attack, Hold, Decay, Sustain, Release
        float x = geo.x[seg];
        const float x1 = seg == 5 ? geo.end : geo.x[seg + 1];
        if (seg == 1 || seg == 3 || seg == 5)
        {
            float best = 1.0e9f;
            for (int i = 0; i <= 48; ++i)
            {
                const float u = (float) i / 48.0f;
                const float d = std::abs (segValue (seg, u) - liveValue);
                if (d < best) { best = d; x = geo.x[seg] + u * (x1 - geo.x[seg]); }
            }
        }
        else if (seg == 4)
            x = (geo.x[4] + x1) * 0.5f;

        const Point<float> c (x, yOf (liveValue));
        g.setColour (t.accent.withAlpha (0.35f));
        g.fillEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (c));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (c));
    }
}

void EnvelopeDisplay::mouseMove (const juce::MouseEvent& e)
{
    const int s = segmentAt ((float) e.x);
    const int h = (s == 1 || s == 3 || s == 5) ? s : -1;
    if (h != hoverSegment) { hoverSegment = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void EnvelopeDisplay::mouseDown (const juce::MouseEvent& e)
{
    dragSegment = -1;
    const int s = segmentAt ((float) e.x);
    if (auto* p = curveParam (s))
    {
        dragSegment = s;
        dragStart = p->convertFrom0to1 (p->getValue());
        p->beginChangeGesture();
    }
}

void EnvelopeDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (auto* p = curveParam (dragSegment))
    {
        // Upward drag bulges the segment upwards: positive for attack, negative for decay / release.
        const float sign = dragSegment == 1 ? 1.0f : -1.0f;
        const float v = juce::jlimit (-1.0f, 1.0f, dragStart + sign * (float) -e.getDistanceFromDragStartY() / 90.0f);
        p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
}

void EnvelopeDisplay::mouseUp (const juce::MouseEvent&)
{
    if (auto* p = curveParam (dragSegment))
        p->endChangeGesture();
    dragSegment = -1;
    repaint();
}

void EnvelopeDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int s = segmentAt ((float) e.x);
    if (auto* p = curveParam (s))
        setParamValue (p, s == 1 ? 0.0f : 0.5f);
}

//==============================================================================
LfoShapeEditor::LfoShapeEditor (EditorContext& c, int l) : ctx (c), lfo (l)
{
    setTooltip ("Double-click: add point.  Drag: move.  Right-click / double-click a point: delete.  "
                "Alt-drag a segment: bend.  Shift: snap to grid.");
    reload();
}

int LfoShapeEditor::currentShape() const
{
    return (int) paramValue (ctx.apvts, lfoId (lfo, "shape"));
}

void LfoShapeEditor::reload()
{
    data = ctx.proc.getLfoShape (lfo);
    shape = currentShape();
    repaint();
}

juce::Point<float> LfoShapeEditor::toScreen (float x, float y) const
{
    const auto a = plotArea();
    return { a.getX() + x * a.getWidth(), a.getBottom() - y * a.getHeight() };
}

juce::Point<float> LfoShapeEditor::fromScreen (juce::Point<float> p) const
{
    const auto a = plotArea();
    return { juce::jlimit (0.0f, 1.0f, (p.x - a.getX()) / a.getWidth()), juce::jlimit (0.0f, 1.0f, (a.getBottom() - p.y) / a.getHeight()) };
}

int LfoShapeEditor::pointAt (juce::Point<float> p) const
{
    if (shape != shapeCustom)
        return -1;
    for (int i = 0; i < (int) data.points.size(); ++i)
        if (toScreen (data.points[(size_t) i].x, data.points[(size_t) i].y).getDistanceFrom (p) < 7.0f)
            return i;
    return -1;
}

int LfoShapeEditor::segmentAt (float sx) const
{
    const float x = fromScreen ({ sx, 0.0f }).x;
    for (int i = 0; i + 1 < (int) data.points.size(); ++i)
        if (x <= data.points[(size_t) i + 1].x)
            return i;
    return (int) data.points.size() - 2;
}

float LfoShapeEditor::shapeAt (float x) const
{
    if (shape == shapeCustom)
        return data.evaluate (x);
    if (shape == shapeSampleHold || shape == shapeRandom)
    {
        // Illustration only: the real values are random per cycle.
        static const float steps[] = { 0.62f, 0.18f, 0.84f, 0.41f, 0.95f, 0.27f, 0.55f, 0.08f };
        const float pos = x * 8.0f;
        const int i = juce::jmin (7, (int) pos);
        if (shape == shapeSampleHold)
            return steps[i];
        const float f = pos - (float) i;
        const float s = f * f * (3.0f - 2.0f * f);
        return steps[i] + (steps[(i + 1) % 8] - steps[i]) * s;
    }
    return LfoEngine::shapeValue (shape, juce::jmin (x, 0.99999f), nullptr);
}

void LfoShapeEditor::update()
{
    const int s = currentShape();
    const float ph = ctx.proc.ui.voiceActive.load() || paramValue (ctx.apvts, lfoId (lfo, "mode")) == 1.0f
                         ? ctx.proc.ui.lfoPhase[lfo].load() : -1.0f;
    const float v = ctx.proc.ui.lfoValue[lfo].load();

    if (s != shape)
    {
        shape = s;
        repaint();
    }
    if (dragPoint < 0 && curveSegment < 0 && ! (data == ctx.proc.getLfoShape (lfo)))
        reload();
    if (std::abs (ph - livePhase) > 0.002f || std::abs (v - liveValue) > 0.002f)
    {
        livePhase = ph;
        liveValue = v;
        repaint();
    }
}

void LfoShapeEditor::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    drawPlotBackground (g, t, getLocalBounds().toFloat());
    const auto a = plotArea();

    g.setColour (t.panelBorder.withMultipliedAlpha (0.6f));
    for (int i = 1; i < 4; ++i)
        g.drawVerticalLine (roundToInt (a.getX() + a.getWidth() * (float) i / 4.0f), a.getY(), a.getBottom());
    g.drawHorizontalLine (roundToInt (a.getCentreY()), a.getX(), a.getRight());

    Path p;
    const int n = juce::jmax (32, (int) a.getWidth());
    for (int i = 0; i <= n; ++i)
    {
        const float x = (float) i / (float) n;
        const auto pt = toScreen (x, shapeAt (x));
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    Path fill (p);
    fill.lineTo (a.getRight(), a.getBottom());
    fill.lineTo (a.getX(), a.getBottom());
    fill.closeSubPath();
    g.setGradientFill (ColourGradient (t.accent.withAlpha (0.25f), 0, a.getY(), t.accent.withAlpha (0.02f), 0, a.getBottom(), false));
    g.fillPath (fill);
    g.setColour (t.accent);
    g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));

    if (shape == shapeCustom)
    {
        for (int i = 0; i < (int) data.points.size(); ++i)
        {
            const auto pt = toScreen (data.points[(size_t) i].x, data.points[(size_t) i].y);
            const bool hot = i == hoverPoint || i == dragPoint;
            g.setColour (hot ? t.accent : t.textPrimary);
            g.fillEllipse (Rectangle<float> (hot ? 9.0f : 6.0f, hot ? 9.0f : 6.0f).withCentre (pt));
        }
    }
    else
    {
        g.setColour (t.textSecondary);
        g.setFont (Font::font (9.0f, true, 0.5f));
        g.drawText ("EDIT TO MAKE CUSTOM", a.withTop (a.getBottom() - 12.0f).toNearestInt(), Justification::centredRight);
    }

    if (livePhase >= 0.0f)
    {
        const float x = a.getX() + livePhase * a.getWidth();
        g.setColour (t.textPrimary.withAlpha (0.25f));
        g.drawVerticalLine (roundToInt (x), a.getY(), a.getBottom());
        const auto c = toScreen (livePhase, liveValue);
        g.setColour (t.accent.withAlpha (0.35f));
        g.fillEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (c));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (c));
    }
}

void LfoShapeEditor::ensureCustom()
{
    if (shape == shapeCustom)
        return;
    data = LfoShapeData::forShape (shape <= shapeSquare ? shape : shapeTriangle);
    shape = shapeCustom;
    setParamValue (ctx.apvts.getParameter (lfoId (lfo, "shape")), (float) shapeCustom);
}

void LfoShapeEditor::commit()
{
    data.sanitise();
    ctx.proc.setLfoShape (lfo, data);
    repaint();
}

void LfoShapeEditor::mouseMove (const juce::MouseEvent& e)
{
    const int h = pointAt (e.position);
    if (h != hoverPoint) { hoverPoint = h; repaint(); }
}

void LfoShapeEditor::mouseDown (const juce::MouseEvent& e)
{
    dragPoint = curveSegment = -1;

    if (e.mods.isPopupMenu())
    {
        const int i = pointAt (e.position);
        if (i > 0 && i < (int) data.points.size() - 1)
        {
            data.points.erase (data.points.begin() + i);
            hoverPoint = -1;
            commit();
        }
        return;
    }

    if (e.mods.isAltDown() || e.mods.isCommandDown())
    {
        ensureCustom();
        curveSegment = segmentAt (e.position.x);
        curveStart = data.points[(size_t) curveSegment].curve;
        curveStartY = e.position.y;
        return;
    }

    ensureCustom();
    dragPoint = pointAt (e.position);
}

void LfoShapeEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (curveSegment >= 0)
    {
        const auto& a = data.points[(size_t) curveSegment];
        const auto& b = data.points[(size_t) curveSegment + 1];
        const float sign = b.y >= a.y ? 1.0f : -1.0f;
        data.points[(size_t) curveSegment].curve = juce::jlimit (-1.0f, 1.0f, curveStart + sign * (curveStartY - e.position.y) / 90.0f);
        commit();
        return;
    }

    if (dragPoint < 0)
        return;

    auto v = fromScreen (e.position);
    if (e.mods.isShiftDown())
    {
        v.x = std::round (v.x * 16.0f) / 16.0f;
        v.y = std::round (v.y * 8.0f) / 8.0f;
    }

    auto& pts = data.points;
    const int last = (int) pts.size() - 1;
    if (dragPoint == 0 || dragPoint == last)
        v.x = dragPoint == 0 ? 0.0f : 1.0f;
    else
        v.x = juce::jlimit (pts[(size_t) dragPoint - 1].x, pts[(size_t) dragPoint + 1].x, v.x);

    pts[(size_t) dragPoint].x = v.x;
    pts[(size_t) dragPoint].y = v.y;
    ctx.proc.setLfoShape (lfo, data);
    repaint();
}

void LfoShapeEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragPoint >= 0 || curveSegment >= 0)
        commit();
    dragPoint = curveSegment = -1;
}

void LfoShapeEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    ensureCustom();
    const int i = pointAt (e.position);
    if (i > 0 && i < (int) data.points.size() - 1)
    {
        data.points.erase (data.points.begin() + i);
    }
    else if (i < 0 && data.points.size() < 64)
    {
        const auto v = fromScreen (e.position);
        data.points.push_back ({ v.x, v.y, 0.0f });
    }
    hoverPoint = -1;
    commit();
}

//==============================================================================
RandomScope::RandomScope (EditorContext& c, int r) : ctx (c), rnd (r)
{
    history.fill (0.5f);
}

void RandomScope::update()
{
    history[(size_t) write] = ctx.proc.ui.rndValue[rnd].load();
    write = (write + 1) % (int) history.size();
    repaint();
}

void RandomScope::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    drawPlotBackground (g, t, getLocalBounds().toFloat());
    const auto a = getLocalBounds().toFloat().reduced (8.0f);

    Path p;
    const int n = (int) history.size();
    for (int i = 0; i < n; ++i)
    {
        const float v = history[(size_t) ((write + i) % n)];
        const Point<float> pt (a.getX() + a.getWidth() * (float) i / (float) (n - 1), a.getBottom() - v * a.getHeight());
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (modSourceColour (srcRnd1 + rnd));
    g.strokePath (p, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setColour (t.textSecondary);
    g.setFont (Font::font (9.0f, true, 0.5f));
    g.drawText ("RANDOM " + String (rnd + 1) + " (NEWEST VOICE)", a.toNearestInt(), Justification::topLeft);
}

//==============================================================================
EnvelopePanel::EnvelopePanel (EditorContext& c) : GlassPanel (""), ctx (c), display (c, 0)
{
    for (int e = 0; e < numEnvs; ++e)
    {
        auto* chip = tabs.add (new ModSourceChip (srcEnv1 + e, "ENV " + juce::String (e + 1)));
        chip->setTooltip (e == 0 ? "Envelope 1 shapes the volume of every voice. Drag onto a knob to modulate it."
                                 : "Click to edit, drag onto a knob to modulate it.");
        chip->onClick = [this, e] { select (e); };
        addAndMakeVisible (chip);

        for (const char* f : { "delay", "attack", "hold", "decay", "sustain", "release" })
            addChildComponent (knobs[(size_t) e].add (new FluxKnob (c, envId (e, f))));
    }
    addAndMakeVisible (display);
    select (0);
}

void EnvelopePanel::select (int env)
{
    current = env;
    for (int i = 0; i < numEnvs; ++i)
    {
        tabs[i]->setSelected (i == env);
        for (auto* k : knobs[(size_t) i])
            k->setVisible (i == env);
    }
    display.setEnvelope (env);
}

void EnvelopePanel::resized()
{
    auto header = getHeaderArea().withTrimmedLeft (6);
    for (auto* t : tabs)
    {
        t->setBounds (header.removeFromLeft (56).reduced (2, 2));
    }

    auto content = getContentArea();
    display.setBounds (content.removeFromLeft (juce::jmax (150, content.getWidth() - 6 * 42 - 6)).withTrimmedBottom (2));
    content.removeFromLeft (6);
    for (auto& set : knobs)
    {
        auto c = content;
        auto top = c.removeFromTop (c.getHeight() / 2);
        layoutRow (top, { set[0], set[1], set[2] }, 42);
        layoutRow (c, { set[3], set[4], set[5] }, 42);
    }
}

void EnvelopePanel::update()
{
    display.update();
    const bool active = ctx.proc.ui.voiceActive.load();
    for (int e = 0; e < numEnvs; ++e)
        tabs[e]->setActivity (active ? ctx.proc.ui.envValue[e].load() : -1.0f);
}

//==============================================================================
LfoPanel::LfoPage::LfoPage (EditorContext& c, int l)
    : ctx (c), lfo (l), shape (c, lfoId (l, "shape")), sync (c, lfoId (l, "sync")), division (c, lfoId (l, "division")),
      mode (c, lfoId (l, "mode")), rate (c, lfoId (l, "rate")), phase (c, lfoId (l, "phase")), fade (c, lfoId (l, "fade")),
      delay (c, lfoId (l, "delay")), stereo (c, lfoId (l, "stereo")), smooth (c, lfoId (l, "smooth")),
      listener (c.apvts, { lfoId (l, "sync") }, [this] { updateSyncVisibility(); })
{
    for (auto* comp : std::initializer_list<juce::Component*> { &shape, &sync, &division, &mode, &rate, &phase, &fade, &delay, &stereo, &smooth })
        addAndMakeVisible (comp);
    mode.setTooltip ("Retrigger: restarts per note.  Free Run: locked to the host / free clock.  Envelope: runs once.");
    updateSyncVisibility();
}

void LfoPanel::LfoPage::updateSyncVisibility()
{
    const bool synced = paramValue (ctx.apvts, lfoId (lfo, "sync")) >= 1.0f;
    division.setVisible (synced);
    rate.setVisible (! synced);
    resized();
}

void LfoPanel::LfoPage::resized()
{
    auto r = getLocalBounds();
    auto row = r.removeFromTop (22);
    const int w = (row.getWidth() - 12) / 4;
    shape.setBounds (row.removeFromLeft (w));
    row.removeFromLeft (4);
    sync.setBounds (row.removeFromLeft (w));
    row.removeFromLeft (4);
    division.setBounds (row.removeFromLeft (w));
    row.removeFromLeft (4);
    mode.setBounds (row);
    r.removeFromTop (4);

    if (rate.isVisible())
        layoutRow (r, { &rate, &phase, &fade, &delay, &stereo, &smooth });
    else
        layoutRow (r, { &phase, &fade, &delay, &stereo, &smooth });
}

LfoPanel::RandomPage::RandomPage (EditorContext& c, int r)
    : ctx (c), rnd (r), style (c, rndId (r, "style")), sync (c, rndId (r, "sync")), division (c, rndId (r, "division")),
      stereo (c, rndId (r, "stereo"), "STEREO"), rate (c, rndId (r, "rate")),
      listener (c.apvts, { rndId (r, "sync") }, [this] { updateSyncVisibility(); })
{
    for (auto* comp : std::initializer_list<juce::Component*> { &style, &sync, &division, &stereo, &rate })
        addAndMakeVisible (comp);
    stereo.setTooltip ("Independent random values for the left and right channel.");
    updateSyncVisibility();
}

void LfoPanel::RandomPage::updateSyncVisibility()
{
    const bool synced = paramValue (ctx.apvts, rndId (rnd, "sync")) >= 1.0f;
    division.setVisible (synced);
    rate.setVisible (! synced);
}

void LfoPanel::RandomPage::resized()
{
    auto r = getLocalBounds();
    auto row = r.removeFromTop (22);
    const int w = (row.getWidth() - 8) / 3;
    style.setBounds (row.removeFromLeft (w));
    row.removeFromLeft (4);
    sync.setBounds (row.removeFromLeft (w));
    row.removeFromLeft (4);
    stereo.setBounds (row);
    r.removeFromTop (4);
    auto left = r.removeFromLeft (r.getWidth() / 2);
    division.setBounds (left.withSizeKeepingCentre (left.getWidth() - 8, 22));
    rate.setBounds (left.withSizeKeepingCentre (54, left.getHeight()));
}

LfoPanel::LfoPanel (EditorContext& c) : GlassPanel (""), ctx (c), editor (c, 0), scope (c, 0)
{
    for (int i = 0; i < numLfos + numRandoms; ++i)
    {
        const bool isLfo = i < numLfos;
        auto* chip = tabs.add (new ModSourceChip (isLfo ? srcLfo1 + i : srcRnd1 + i - numLfos,
                                                  isLfo ? "LFO " + juce::String (i + 1) : "RND " + juce::String (i - numLfos + 1)));
        chip->setTooltip ("Click to edit, drag onto a knob to modulate it.");
        chip->onClick = [this, i] { select (i); };
        addAndMakeVisible (chip);
    }
    for (int l = 0; l < numLfos; ++l) addChildComponent (lfoPages.add (new LfoPage (c, l)));
    for (int r = 0; r < numRandoms; ++r) addChildComponent (rndPages.add (new RandomPage (c, r)));
    addAndMakeVisible (editor);
    addChildComponent (scope);
    addAndMakeVisible (presetsButton);
    presetsButton.setTooltip ("Load a starting shape into the editor");

    presetsButton.onClick = [this]
    {
        if (current >= numLfos)
            return;
        juce::PopupMenu menu;
        const auto& names = lfoShapeNames();
        for (int s = 0; s <= shapeSquare; ++s)
            menu.addItem (1 + s, names[s]);
        menu.addSeparator();
        menu.addItem (20, "Stairs 4");
        menu.addItem (21, "Stairs 8");
        menu.addItem (22, "Exponential Ramp");
        menu.addItem (23, "Pulse 25%");
        menu.addItem (24, "Trance Gate");
        menu.addSeparator();
        menu.addItem (30, "Flip Vertical");
        menu.addItem (31, "Flip Horizontal");
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetsButton), [this, lfo = current] (int r)
        {
            if (r == 0)
                return;
            LfoShapeData d = ctx.proc.getLfoShape (lfo);
            auto stairs = [] (int n)
            {
                LfoShapeData s; s.points.clear();
                for (int i = 0; i < n; ++i)
                {
                    const float y = (float) i / (float) (n - 1);
                    s.points.push_back ({ (float) i / (float) n, y, 0 });
                    s.points.push_back ({ (float) (i + 1) / (float) n - 0.001f, y, 0 });
                }
                return s;
            };
            if (r >= 1 && r <= 5) d = LfoShapeData::forShape (r - 1);
            else if (r == 20) d = stairs (4);
            else if (r == 21) d = stairs (8);
            else if (r == 22) d.points = { { 0, 0, 0.8f }, { 1, 1, 0 } };
            else if (r == 23) d.points = { { 0, 1, 0 }, { 0.249f, 1, 0 }, { 0.25f, 0, 0 }, { 1, 0, 0 } };
            else if (r == 24)
            {
                d.points.clear();
                const float on[] = { 1, 1, 0, 1, 1, 0, 1, 0 };
                for (int i = 0; i < 8; ++i)
                {
                    d.points.push_back ({ i / 8.0f, on[i], 0 });
                    d.points.push_back ({ i / 8.0f + 0.09f, on[i], 0 });
                    d.points.push_back ({ i / 8.0f + 0.1f, 0, 0 });
                }
                d.points.push_back ({ 1, 0, 0 });
            }
            else if (r == 30) for (auto& p : d.points) p.y = 1.0f - p.y;
            else if (r == 31)
            {
                std::vector<LfoShapeData::Point> flipped;
                for (size_t i = d.points.size(); i-- > 0;)
                {
                    const float curve = i > 0 ? -d.points[i - 1].curve : 0.0f;
                    flipped.push_back ({ 1.0f - d.points[i].x, d.points[i].y, curve });
                }
                d.points = flipped;
            }
            d.sanitise();
            ctx.proc.setLfoShape (lfo, d);
            setParamValue (ctx.apvts.getParameter (lfoId (lfo, "shape")), (float) shapeCustom);
            editor.reload();
        });
    };

    select (0);
}

void LfoPanel::select (int page)
{
    current = page;
    for (int i = 0; i < tabs.size(); ++i)
        tabs[i]->setSelected (i == page);
    for (int l = 0; l < numLfos; ++l)
        lfoPages[l]->setVisible (l == page);
    for (int r = 0; r < numRandoms; ++r)
        rndPages[r]->setVisible (r + numLfos == page);

    const bool isLfo = page < numLfos;
    editor.setVisible (isLfo);
    scope.setVisible (! isLfo);
    presetsButton.setVisible (isLfo);
    if (isLfo) editor.setLfo (page);
    else scope.setRandom (page - numLfos);
}

void LfoPanel::resized()
{
    auto header = getHeaderArea().withTrimmedLeft (6);
    presetsButton.setBounds (header.removeFromRight (56).reduced (2, 3));
    for (auto* t : tabs)
        t->setBounds (header.removeFromLeft (56).reduced (2, 2));

    auto content = getContentArea();
    auto left = content.removeFromLeft (juce::jmax (150, content.getWidth() * 2 / 5)).withTrimmedBottom (2);
    editor.setBounds (left);
    scope.setBounds (left);
    content.removeFromLeft (8);
    for (auto* p : lfoPages) p->setBounds (content);
    for (auto* p : rndPages) p->setBounds (content);
}

void LfoPanel::update()
{
    if (current < numLfos) editor.update();
    else scope.update();

    const bool active = ctx.proc.ui.voiceActive.load();
    for (int l = 0; l < numLfos; ++l)
        tabs[l]->setActivity (active || paramValue (ctx.apvts, lfoId (l, "mode")) == 1.0f ? ctx.proc.ui.lfoValue[l].load() : -1.0f);
    for (int r = 0; r < numRandoms; ++r)
        tabs[numLfos + r]->setActivity (active ? ctx.proc.ui.rndValue[r].load() : -1.0f);
}
}
