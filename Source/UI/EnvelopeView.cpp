#include "EnvelopeView.h"

namespace flux::ui
{
namespace
{
    constexpr float sustainWidth = 0.6f;        // in engine-time units
    constexpr float maxTime = 2.37842f;         // engine max of attack / decay / release
    constexpr float maxShortTime = 1.4142135624f;   // delay / hold

    /** Engine power curve (same shape the envelope uses). */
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
    setTooltip ("Drag the points. Alt-drag a point to bend the curve before it. Double-click resets.");
    shown = read();
}

void EnvelopeView::setEnvelope (int index)
{
    env = juce::jlimit (0, vital::kNumEnvelopes - 1, index);
    shown = read();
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
    p[0] = { x, bottom };                         // start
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
    const juce::Point<float> sustainEnd { p[1 + releaseNode].x - v.release * xScale (v), p[1 + decayNode].y };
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

void EnvelopeView::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto r = plotArea();

    // Grid
    g.setColour (t.textSecondary.withAlpha (0.12f));
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine (juce::roundToInt (r.getY() + r.getHeight() * (float) i / 4.0f), r.getX(), r.getRight());

    const auto path = curvePath (shown);
    juce::Path fill (path);
    const auto p = nodePositions (shown);
    fill.lineTo (p[1 + releaseNode].x, r.getBottom());
    fill.lineTo (r.getX(), r.getBottom());
    fill.closeSubPath();

    g.setGradientFill (juce::ColourGradient (t.accent.withAlpha (0.28f), 0.0f, r.getY(),
                                             t.accent.withAlpha (0.02f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (t.accent);
    g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    for (int n = 0; n < numNodes; ++n)
    {
        const auto c = p[(size_t) n + 1];
        const bool active = n == hovered || n == dragged;
        const float radius = active ? 6.0f : 4.5f;
        g.setColour (t.accent.withAlpha (active ? 0.35f : 0.0f));
        g.fillEllipse (c.x - radius * 1.8f, c.y - radius * 1.8f, radius * 3.6f, radius * 3.6f);
        g.setColour (active ? t.accent : t.textPrimary);
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f);
    }

    if (hovered != none || dragged != none)
    {
        static const char* labels[] { "DELAY", "ATTACK", "HOLD", "DECAY", "RELEASE" };
        static const char* fields[] { "delay", "attack", "hold", "decay", "release" };
        const int n = dragged != none ? dragged : hovered;
        juce::String text = juce::String (labels[n]) + "  " + formatValue (control (fields[n]), ctx.proc.getControlValue (control (fields[n])));
        if (n == decayNode)
            text << "   SUSTAIN  " << formatValue (control ("sustain"), shown.sustain);
        g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 1.0f));
        g.setColour (t.textPrimary);
        g.drawText (text, getLocalBounds().reduced (12, 6).removeFromTop (14), juce::Justification::centredRight);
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
    dragScale = xScale (shown);   // keep the scale fixed while dragging
    for (auto* f : { "delay", "attack", "hold", "decay", "sustain", "release", "attack_power", "decay_power", "release_power" })
        ctx.proc.beginChangeGesture (control (f));
}

void EnvelopeView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged == none)
        return;

    const float dx = (float) e.getDistanceFromDragStartX() / dragScale;
    const float dy = (float) e.getDistanceFromDragStartY() / plotArea().getHeight();
    auto& p = ctx.proc;

    if (e.mods.isAltDown())
    {
        // Bend the curve leading into the node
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
    repaint();
}

void EnvelopeView::mouseUp (const juce::MouseEvent&)
{
    if (dragged == none)
        return;
    for (auto* f : { "delay", "attack", "hold", "decay", "sustain", "release", "attack_power", "decay_power", "release_power" })
        ctx.proc.endChangeGesture (control (f));
    dragged = none;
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
    repaint();
}
}
