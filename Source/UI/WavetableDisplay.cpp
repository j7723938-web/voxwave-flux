#include "WavetableDisplay.h"

namespace flux::ui
{
namespace
{
    constexpr int previewPoints = 256;
}

WavetableDisplay::WavetableDisplay (EditorContext& c, int o, bool isCompact)
    : ctx (c), osc (o), compact (isCompact), threeD (! isCompact)
{
    preview.assign (previewPoints, 0.0f);
    update();
}

void WavetableDisplay::update()
{
    const auto& R = reg();
    const auto& s = ctx.apvts;
    const auto t = ctx.proc.getWavetable (osc);

    const float pos = paramValue (s, R[R.osc (osc, oscWtPos)].id);
    const int sm = (int) paramValue (s, R[R.osc (osc, oscSpecMode)].id);
    const float sa = paramValue (s, R[R.osc (osc, oscSpecAmt)].id);
    const int wm = (int) paramValue (s, R[R.osc (osc, oscWarpMode)].id);
    const float wa = paramValue (s, R[R.osc (osc, oscWarpAmt)].id);
    float live = ctx.proc.ui.wtPos[osc].load();
    if (! ctx.proc.ui.voiceActive.load()) live = -1.0f;

    bool changed = false;
    if (t != table) { table = t; stack = {}; changed = true; }
    if (pos != position || sm != specMode || sa != specAmt || wm != warpMode || wa != warpAmt)
    {
        position = pos; specMode = sm; specAmt = sa; warpMode = wm; warpAmt = wa;
        changed = true;
    }
    if (std::abs (live - livePosition) > 0.001f)
    {
        livePosition = live;
        changed = true;
    }

    if (changed)
    {
        previewDirty = true;
        repaint();
    }
}

juce::Rectangle<float> WavetableDisplay::frameArea (int frame, int numFrames, juce::Rectangle<float> b) const
{
    if (! threeD || numFrames <= 1)
        return b.reduced (6.0f, 8.0f);

    // Oblique projection: back frames up and to the right, slightly smaller
    const float depth = numFrames > 1 ? (float) frame / (float) (numFrames - 1) : 0.0f;
    const float w = b.getWidth() * 0.72f, h = b.getHeight() * 0.48f;
    const float x = b.getX() + 6.0f + depth * (b.getWidth() - w - 12.0f);
    const float y = b.getBottom() - h - 6.0f - depth * (b.getHeight() - h - 12.0f);
    return { x, y, w, h };
}

juce::Path WavetableDisplay::framePath (const float* data, int n, juce::Rectangle<float> area) const
{
    juce::Path p;
    for (int i = 0; i < n; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / (float) (n - 1);
        const float y = area.getCentreY() - juce::jlimit (-1.2f, 1.2f, data[i]) * area.getHeight() * 0.45f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    return p;
}

void WavetableDisplay::renderStack()
{
    const auto scale = juce::Component::getApproximateScaleFactorForComponent (this);
    const int w = juce::jmax (1, juce::roundToInt ((float) getWidth() * scale));
    const int h = juce::jmax (1, juce::roundToInt ((float) getHeight() * scale));
    stack = juce::Image (juce::Image::ARGB, w, h, true);
    if (table == nullptr || ! threeD)
        return;

    juce::Graphics g (stack);
    g.addTransform (juce::AffineTransform::scale (scale));
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto b = getLocalBounds().toFloat();
    const int frames = table->getNumFrames();
    const int shown = juce::jmin (frames, compact ? 16 : 40);

    std::vector<float> pts (128);
    for (int k = shown - 1; k >= 0; --k)
    {
        const int f = shown > 1 ? juce::roundToInt ((float) k * (float) (frames - 1) / (float) (shown - 1)) : 0;
        const float* data = table->getFrame (f);
        for (int i = 0; i < 128; ++i)
            pts[(size_t) i] = data[i * WavetableData::frameSize / 128];
        const auto area = frameArea (k, shown, b);
        const float depth = shown > 1 ? (float) k / (float) (shown - 1) : 0.0f;
        g.setColour (t.textPrimary.withAlpha (0.10f + 0.32f * (1.0f - depth)));
        g.strokePath (framePath (pts.data(), 128, area), juce::PathStrokeType (1.0f));
    }
}

void WavetableDisplay::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto b = getLocalBounds().toFloat();

    // Inset screen
    g.setColour (t.meterBackground);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (t.panelBorder);
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    if (table == nullptr)
        return;

    if (stack.isNull())
        renderStack();
    if (threeD)
        g.drawImage (stack, b, RectanglePlacement::stretchToFit);

    const int frames = table->getNumFrames();
    const float shownPos = livePosition >= 0.0f ? livePosition : position;

    if (previewDirty)
    {
        WavetableOscillator::renderPreview (*table, shownPos, specMode, specAmt, warpMode, warpAmt, fft, preview.data(), previewPoints);
        previewDirty = false;
    }

    // Current frame
    Rectangle<float> area;
    if (threeD && frames > 1)
    {
        const int shown = jmin (frames, compact ? 16 : 40);
        const float k = shownPos * (float) (shown - 1);
        const auto a0 = frameArea ((int) k, shown, b), a1 = frameArea (jmin (shown - 1, (int) k + 1), shown, b);
        const float f = k - std::floor (k);
        area = { a0.getX() + f * (a1.getX() - a0.getX()), a0.getY() + f * (a1.getY() - a0.getY()), a0.getWidth(), a0.getHeight() };
    }
    else
    {
        area = frameArea (0, 1, b);
        // 2D ghosts of the neighbouring frames
        if (frames > 1 && ! compact)
            for (const float offset : { -0.08f, 0.08f })
            {
                const float p = jlimit (0.0f, 1.0f, shownPos + offset);
                std::vector<float> pts (128);
                const float* data = table->getFrame (roundToInt (p * (float) (frames - 1)));
                for (int i = 0; i < 128; ++i) pts[(size_t) i] = data[i * WavetableData::frameSize / 128];
                g.setColour (t.textSecondary.withMultipliedAlpha (0.35f));
                g.strokePath (framePath (pts.data(), 128, area), PathStrokeType (0.8f));
            }
        g.setColour (t.textInactive);
        g.drawHorizontalLine (roundToInt (area.getCentreY()), area.getX(), area.getRight());
    }

    auto path = framePath (preview.data(), previewPoints, area);
    // Soft fill towards the centre line
    {
        Path fill (path);
        fill.lineTo (area.getRight(), area.getCentreY());
        fill.lineTo (area.getX(), area.getCentreY());
        fill.closeSubPath();
        g.setColour (t.accent.withAlpha (0.12f));
        g.fillPath (fill);
    }
    g.setColour (t.accent.withAlpha (0.35f));
    g.strokePath (path, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (t.accent);
    g.strokePath (path, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));

    // Info
    g.setFont (Font::font (9.0f, true, 0.6f));
    g.setColour (t.textSecondary);
    const int frameNumber = roundToInt (shownPos * (float) (frames - 1)) + 1;
    if (! compact)
        g.drawText (String (frameNumber) + " / " + String (frames), b.reduced (8.0f, 5.0f), Justification::topLeft);
    g.drawText (threeD ? "3D" : "2D", b.reduced (8.0f, 5.0f), Justification::bottomRight);

    if (fileOver)
    {
        g.setColour (t.accent.withAlpha (0.25f));
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (t.textPrimary);
        g.setFont (Font::font (12.0f, true));
        g.drawText ("Drop to load as wavetable", b, Justification::centred);
    }
}

void WavetableDisplay::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && ! e.mods.isPopupMenu())
        set3D (! threeD);
}

bool WavetableDisplay::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac"))
            return true;
    return false;
}

void WavetableDisplay::filesDropped (const juce::StringArray& files, int, int)
{
    fileOver = false;
    for (const auto& f : files)
    {
        juce::String error;
        if (auto t = WavetableData::fromFile (juce::File (f), error))
        {
            ctx.proc.setWavetable (osc, t);
            if (ctx.toast) ctx.toast ("Loaded wavetable \"" + t->getName() + "\" (" + juce::String (t->getNumFrames()) + " frames)");
        }
        else if (ctx.toast)
            ctx.toast (error);
        break;
    }
    repaint();
}
}
