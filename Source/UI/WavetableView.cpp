#include "WavetableView.h"

namespace flux::ui
{
namespace
{
    constexpr int numStackFrames = 28;    // frames drawn behind the current one
    constexpr int pointsPerFrame = 128;
    constexpr float lastFrame = (float) (vital::kNumOscillatorWaveFrames - 1);
}

WavetableView::WavetableView (UiContext& c) : ctx (c)
{
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    setTooltip ("Drag left / right to move through the wavetable");
}

void WavetableView::setOscillator (int index)
{
    osc = juce::jlimit (0, vital::kNumOscillators - 1, index);
    shownVersion = -1;
    tick();
}

juce::Rectangle<float> WavetableView::frameArea (float position) const
{
    // Perspective: frame 0 at the front-left, the last frame at the back-right
    auto r = getLocalBounds().toFloat().reduced (20.0f, 16.0f);
    const float depthX = r.getWidth() * 0.22f, depthY = r.getHeight() * 0.30f;
    const float w = r.getWidth() - depthX, h = r.getHeight() - depthY;
    return { r.getX() + depthX * position, r.getBottom() - h - depthY * position, w, h };
}

juce::Path WavetableView::framePath (int frame, juce::Rectangle<float> area) const
{
    juce::Path p;
    auto* table = ctx.proc.getWavetable (osc);
    if (table == nullptr)
        return p;

    const auto* data = table->getBuffer (frame);
    const int size = vital::Wavetable::kWaveformSize;
    for (int i = 0; i <= pointsPerFrame; ++i)
    {
        const int s = juce::jmin (size - 1, i * size / pointsPerFrame);
        const float x = area.getX() + area.getWidth() * (float) i / (float) pointsPerFrame;
        const float y = area.getCentreY() - juce::jlimit (-1.2f, 1.2f, data[s]) * area.getHeight() * 0.42f;
        if (i == 0) p.startNewSubPath (x, y);
        else        p.lineTo (x, y);
    }
    return p;
}

void WavetableView::rebuildPaths()
{
    stack.clear();
    auto* table = ctx.proc.getWavetable (osc);
    if (table == nullptr || getWidth() <= 0)
        return;

    const int frames = juce::jmax (1, table->numFrames());
    shownNumFrames = frames;
    for (int i = numStackFrames - 1; i >= 0; --i)
    {
        const float pos = (float) i / (float) (numStackFrames - 1);
        const int frame = juce::roundToInt (pos * (float) (frames - 1));
        stack.addPath (framePath (frame, frameArea (pos)));
    }
}

void WavetableView::tick()
{
    auto* table = ctx.proc.getWavetable (osc);
    if (table == nullptr)
        return;

    if (table->getVersion() != shownVersion || table->numFrames() != shownNumFrames)
    {
        shownVersion = table->getVersion();
        rebuildPaths();
        tableName = juce::String (table->getName());
        if (onTableNameChanged)
            onTableNameChanged();
        repaint();
    }

    const auto frame = ctx.proc.getControlValue ("osc_" + std::to_string (osc + 1) + "_wave_frame");
    if (std::abs (frame - shownFrame) > 0.01f)
    {
        shownFrame = frame;
        repaint();
    }
}

void WavetableView::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);

    // Back plane outline
    {
        const auto back = frameArea (1.0f), front = frameArea (0.0f);
        g.setColour (t.textSecondary.withAlpha (0.18f));
        g.drawLine ({ front.getTopLeft(), back.getTopLeft() }, 1.0f);
        g.drawLine ({ front.getBottomLeft(), back.getBottomLeft() }, 1.0f);
        g.drawLine ({ front.getBottomRight(), back.getBottomRight() }, 1.0f);
        g.drawLine (front.getX(), front.getCentreY(), front.getRight(), front.getCentreY(), 0.6f);
    }

    g.setColour (t.textSecondary.withAlpha (0.28f));
    g.strokePath (stack, juce::PathStrokeType (1.0f));

    // Current frame
    auto* table = ctx.proc.getWavetable (osc);
    if (table != nullptr)
    {
        const int frames = juce::jmax (1, table->numFrames());
        const float pos = juce::jlimit (0.0f, 1.0f, shownFrame / lastFrame);
        const int frame = juce::roundToInt (pos * (float) (frames - 1));
        const auto area = frameArea (pos);
        const auto path = framePath (frame, area);

        juce::Path fill (path);
        fill.lineTo (area.getRight(), area.getCentreY());
        fill.lineTo (area.getX(), area.getCentreY());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (t.accent.withAlpha (0.35f), area.getX(), area.getY(),
                                                 t.accent.withAlpha (0.02f), area.getX(), area.getCentreY(), false));
        g.fillPath (fill);

        g.setColour (t.accent.withAlpha (0.35f));
        g.strokePath (path, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (t.accent);
        g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Name and frame readout
    g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
    g.setColour (t.textSecondary);
    auto text = getLocalBounds().reduced (16, 10).removeFromBottom (14);
    g.drawText (tableName.toUpperCase(), text, juce::Justification::centredLeft);
    g.drawText ("FRAME " + juce::String (juce::roundToInt (shownFrame)), text, juce::Justification::centredRight);
}

void WavetableView::mouseDown (const juce::MouseEvent&)
{
    dragStartFrame = shownFrame;
    ctx.proc.beginChangeGesture ("osc_" + std::to_string (osc + 1) + "_wave_frame");
}

void WavetableView::mouseDrag (const juce::MouseEvent& e)
{
    const float delta = (float) e.getDistanceFromDragStartX() / (float) juce::jmax (1, getWidth()) * lastFrame * 1.2f;
    ctx.proc.setControlFromUi ("osc_" + std::to_string (osc + 1) + "_wave_frame",
                               juce::jlimit (0.0f, lastFrame, dragStartFrame + delta));
}

void WavetableView::mouseUp (const juce::MouseEvent&)
{
    ctx.proc.endChangeGesture ("osc_" + std::to_string (osc + 1) + "_wave_frame");
}
}
