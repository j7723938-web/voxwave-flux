#include "LfoView.h"

namespace flux::ui
{
LfoView::LfoView (UiContext& c) : ctx (c)
{
    setTooltip ("Drag points to shape the LFO. Double-click adds or removes a point.");
}

LineGenerator* LfoView::generator() const
{
    return ctx.proc.getLfoSource (lfo);
}

void LfoView::setLfo (int index)
{
    lfo = juce::jlimit (0, vital::kNumLfos - 1, index);
    renderCount = -1;
    repaint();
}

juce::StringArray LfoView::shapeNames()
{
    return { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Steps" };
}

void LfoView::loadShape (int shape)
{
    auto* g = generator();
    if (g == nullptr)
        return;

    switch (shape)
    {
        case 0: g->initSin(); break;
        case 1: g->initTriangle(); break;
        case 2: g->initSawUp(); break;
        case 3: g->initSawDown(); break;
        case 4: g->initSquare(); break;
        case 5:
        {
            g->initSquare();
            static const float steps[][2] { { 0.0f, 0.3f }, { 0.25f, 0.3f }, { 0.25f, 0.8f }, { 0.5f, 0.8f },
                                            { 0.5f, 0.1f }, { 0.75f, 0.1f }, { 0.75f, 0.6f }, { 1.0f, 0.6f } };
            while (g->getNumPoints() > 2)
                g->removePoint (g->getNumPoints() - 1);
            g->setPoint (0, { steps[0][0], steps[0][1] });
            g->setPoint (1, { steps[1][0], steps[1][1] });
            for (int i = 2; i < 8; ++i)
                g->addPoint (i, { steps[i][0], steps[i][1] });
            for (int i = 0; i < g->getNumPoints(); ++i)
                g->setPower (i, 0.0f);
            g->setSmooth (false);
            g->setName ("Steps");
            g->render();
            break;
        }
        default: break;
    }
    renderCount = -1;
    repaint();
}

juce::Rectangle<float> LfoView::plotArea() const
{
    return getLocalBounds().toFloat().reduced (10.0f, 10.0f);
}

juce::Point<float> LfoView::toScreen (std::pair<float, float> p) const
{
    const auto r = plotArea();
    return { r.getX() + p.first * r.getWidth(), r.getY() + p.second * r.getHeight() };   // y = 0 is the top
}

int LfoView::hitPoint (juce::Point<float> pos) const
{
    auto* g = generator();
    if (g == nullptr)
        return -1;
    for (int i = g->getNumPoints() - 1; i >= 0; --i)
        if (toScreen (g->getPoint (i)).getDistanceFrom (pos) < 9.0f)
            return i;
    return -1;
}

void LfoView::tick()
{
    auto* g = generator();
    if (g == nullptr)
        return;

    bool changed = g->getRenderCount() != renderCount;
    renderCount = g->getRenderCount();

    if (const auto* status = ctx.proc.getStatusOutput ("lfo_" + std::to_string (lfo + 1) + "_phase"))
    {
        const float p = status->value()[0];
        const float newPhase = status->isClearValue (p) ? -1.0f : p - std::floor (p);
        if (std::abs (newPhase - phase) > 0.002f)
        {
            phase = newPhase;
            changed = true;
        }
    }

    if (changed)
        repaint();
}

void LfoView::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto r = plotArea();
    auto* line = generator();
    if (line == nullptr)
        return;

    g.setColour (t.textSecondary.withAlpha (0.12f));
    g.drawHorizontalLine (juce::roundToInt (r.getCentreY()), r.getX(), r.getRight());
    for (int i = 1; i < 4; ++i)
        g.drawVerticalLine (juce::roundToInt (r.getX() + r.getWidth() * (float) i / 4.0f), r.getY(), r.getBottom());

    const int resolution = line->resolution();
    const auto* buffer = line->getBuffer();
    juce::Path path;
    for (int i = 0; i < resolution; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) (resolution - 1);
        const float y = r.getBottom() - juce::jlimit (0.0f, 1.0f, buffer[i]) * r.getHeight();
        if (i == 0) path.startNewSubPath (x, y);
        else        path.lineTo (x, y);
    }

    juce::Path fill (path);
    fill.lineTo (r.getRight(), r.getBottom());
    fill.lineTo (r.getX(), r.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (t.accent.withAlpha (0.25f), 0.0f, r.getY(),
                                             t.accent.withAlpha (0.02f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (t.accent);
    g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    for (int i = 0; i < line->getNumPoints(); ++i)
    {
        const auto c = toScreen (line->getPoint (i));
        const bool active = i == hovered || i == dragged;
        const float radius = active ? 5.5f : 4.0f;
        g.setColour (active ? t.accent : t.textPrimary.withAlpha (0.85f));
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f);
    }

    if (phase >= 0.0f)
    {
        const float x = r.getX() + phase * r.getWidth();
        const int index = juce::jlimit (0, resolution - 1, juce::roundToInt (phase * (float) (resolution - 1)));
        const float y = r.getBottom() - juce::jlimit (0.0f, 1.0f, buffer[index]) * r.getHeight();
        g.setColour (t.textPrimary.withAlpha (0.25f));
        g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
        g.setColour (t.accent.withAlpha (0.4f));
        g.fillEllipse (x - 7.0f, y - 7.0f, 14.0f, 14.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
    }
}

void LfoView::mouseMove (const juce::MouseEvent& e)
{
    const auto h = hitPoint (e.position);
    if (h != hovered)
    {
        hovered = h;
        setMouseCursor (h < 0 ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor);
        repaint();
    }
}

void LfoView::mouseDown (const juce::MouseEvent& e)
{
    dragged = hitPoint (e.position);
}

void LfoView::mouseDrag (const juce::MouseEvent& e)
{
    auto* g = generator();
    if (g == nullptr || dragged < 0)
        return;

    const auto r = plotArea();
    float x = (e.position.x - r.getX()) / r.getWidth();
    const float y = juce::jlimit (0.0f, 1.0f, (e.position.y - r.getY()) / r.getHeight());
    const int last = g->getNumPoints() - 1;

    if (dragged == 0)            x = 0.0f;
    else if (dragged == last)    x = 1.0f;
    else                         x = juce::jlimit (g->getPoint (dragged - 1).first, g->getPoint (dragged + 1).first, x);

    g->setPoint (dragged, { x, y });
    if (dragged == 0 && ! e.mods.isShiftDown())
        g->setPoint (last, { 1.0f, y });        // keep the loop seamless
    else if (dragged == last && ! e.mods.isShiftDown())
        g->setPoint (0, { 0.0f, y });
    g->render();
    repaint();
}

void LfoView::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto* g = generator();
    if (g == nullptr)
        return;

    const int hit = hitPoint (e.position);
    if (hit > 0 && hit < g->getNumPoints() - 1)
    {
        g->removePoint (hit);
    }
    else if (hit < 0 && g->getNumPoints() < LineGenerator::kMaxPoints)
    {
        const auto r = plotArea();
        const float x = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, (e.position.y - r.getY()) / r.getHeight());
        int index = 1;
        while (index < g->getNumPoints() && g->getPoint (index).first < x)
            ++index;
        g->addPoint (index, { x, y });
    }
    g->render();
    hovered = -1;
    repaint();
}
}
