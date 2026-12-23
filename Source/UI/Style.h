#pragma once

#include <map>

#include <juce_gui_basics/juce_gui_basics.h>

/*  VoxWave look, taken from the VoxWave 808 Enhancer (Source/UI/Theme.h and
    Source/UI/CustomLookAndFeel.h there): violet-tinted background, translucent
    glass panels, large domed knobs with the value inside, accent #FF2D55.
    Everything is drawn with gradients and shadows; no OpenGL. */

namespace flux::ui
{
//==============================================================================
struct Theme
{
    using Colour = juce::Colour;

    Colour backgroundTop, backgroundBottom, panelFill, panelBorder;
    Colour textPrimary, textSecondary, textInactive, textOnAccent;
    Colour knobBody, knobBorder, knobArcBg, knobIndicator;
    Colour glassHighlight, glassHighlightStrong;
    Colour shadow;
    float shadowRadius = 6.0f;
    Colour popupBackground, meterBackground;

    Colour accent      { 0xffff2d55 };
    Colour meterGreen  { 0xff30d158 };
    Colour meterYellow { 0xffffd60a };
    Colour meterRed    { 0xffff3b30 };
    bool isDark = true;

    static Theme dark()
    {
        Theme t;
        t.backgroundTop        = Colour (0xff1e1b24);
        t.backgroundBottom     = Colour (0xff14111a);
        t.panelFill            = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.08f);
        t.panelBorder          = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.07f);
        t.textPrimary          = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.88f);
        t.textSecondary        = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.50f);
        t.textInactive         = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.15f);
        t.textOnAccent         = Colour (0xffffffff);
        t.knobBody             = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.06f);
        t.knobBorder           = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.10f);
        t.knobArcBg            = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.10f);
        t.knobIndicator        = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.70f);
        t.glassHighlight       = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.12f);
        t.glassHighlightStrong = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.20f);
        t.shadow               = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.25f);
        t.shadowRadius         = 6.0f;
        t.popupBackground      = Colour (0xff25212c);
        t.meterBackground      = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.04f);
        t.isDark = true;
        return t;
    }

    static Theme light()
    {
        Theme t;
        t.backgroundTop        = Colour (0xfff2f0f5);
        t.backgroundBottom     = Colour (0xffe8e5ed);
        t.panelFill            = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.04f);
        t.panelBorder          = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.08f);
        t.textPrimary          = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.85f);
        t.textSecondary        = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.45f);
        t.textInactive         = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.20f);
        t.textOnAccent         = Colour (0xffffffff);
        t.knobBody             = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.04f);
        t.knobBorder           = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.10f);
        t.knobArcBg            = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.08f);
        t.knobIndicator        = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.60f);
        t.glassHighlight       = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.40f);
        t.glassHighlightStrong = Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.60f);
        t.shadow               = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.08f);
        t.shadowRadius         = 8.0f;
        t.popupBackground      = Colour (0xfffbfafc);
        t.meterBackground      = Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.03f);
        t.isDark = false;
        return t;
    }

    /** Colour-by-colour blend for the 200 ms dark <-> light cross-fade. */
    static Theme lerp (const Theme& a, const Theme& b, float t)
    {
        if (t <= 0.0f) return a;
        if (t >= 1.0f) return b;

        auto mix = [t] (Colour x, Colour y)
        {
            // Premultiplied, so white @ 8 % -> black @ 4 % doesn't flash grey
            auto pa = x.getPixelARGB(), pb = y.getPixelARGB();
            pa.premultiply(); pb.premultiply();
            auto ch = [t] (juce::uint8 u, juce::uint8 v) { return (juce::uint8) juce::roundToInt ((float) u + t * ((float) v - (float) u)); };
            juce::PixelARGB r (ch (pa.getAlpha(), pb.getAlpha()), ch (pa.getRed(), pb.getRed()),
                               ch (pa.getGreen(), pb.getGreen()), ch (pa.getBlue(), pb.getBlue()));
            r.unpremultiply();
            return Colour (r.getNativeARGB());
        };

        Theme r;
        r.backgroundTop        = mix (a.backgroundTop,        b.backgroundTop);
        r.backgroundBottom     = mix (a.backgroundBottom,     b.backgroundBottom);
        r.panelFill            = mix (a.panelFill,            b.panelFill);
        r.panelBorder          = mix (a.panelBorder,          b.panelBorder);
        r.textPrimary          = mix (a.textPrimary,          b.textPrimary);
        r.textSecondary        = mix (a.textSecondary,        b.textSecondary);
        r.textInactive         = mix (a.textInactive,         b.textInactive);
        r.textOnAccent         = mix (a.textOnAccent,         b.textOnAccent);
        r.knobBody             = mix (a.knobBody,             b.knobBody);
        r.knobBorder           = mix (a.knobBorder,           b.knobBorder);
        r.knobArcBg            = mix (a.knobArcBg,            b.knobArcBg);
        r.knobIndicator        = mix (a.knobIndicator,        b.knobIndicator);
        r.glassHighlight       = mix (a.glassHighlight,       b.glassHighlight);
        r.glassHighlightStrong = mix (a.glassHighlightStrong, b.glassHighlightStrong);
        r.shadow               = mix (a.shadow,               b.shadow);
        r.shadowRadius         = a.shadowRadius + t * (b.shadowRadius - a.shadowRadius);
        r.popupBackground      = mix (a.popupBackground,      b.popupBackground);
        r.meterBackground      = mix (a.meterBackground,      b.meterBackground);
        r.accent      = mix (a.accent,      b.accent);
        r.meterGreen  = mix (a.meterGreen,  b.meterGreen);
        r.meterYellow = mix (a.meterYellow, b.meterYellow);
        r.meterRed    = mix (a.meterRed,    b.meterRed);
        r.isDark = t < 0.5f;
        return r;
    }
};

//==============================================================================
/** Time-based linear animation; tick() from a timer or VBlank callback. */
class LinearAnimation
{
public:
    explicit LinearAnimation (double durationMs = 150.0, float initial = 0.0f) noexcept
        : duration (durationMs), value (initial), target (initial) {}

    void setTarget (float newTarget) noexcept   { if (! juce::exactlyEqual (target, newTarget)) { target = newTarget; lastTime = now(); } }
    void jumpTo (float v) noexcept              { value = target = v; }
    float getValue() const noexcept             { return value; }
    bool isMoving() const noexcept              { return ! juce::exactlyEqual (value, target); }

    bool tick() noexcept
    {
        if (! isMoving())
            return false;
        const double t = now();
        const float step = (float) ((t - lastTime) / duration);
        lastTime = t;
        value = value < target ? juce::jmin (target, value + step) : juce::jmax (target, value - step);
        return true;
    }

    float eased() const noexcept { return value * value * (3.0f - 2.0f * value); }

private:
    static double now() noexcept { return juce::Time::getMillisecondCounterHiRes(); }
    double duration;
    float value, target;
    double lastTime = now();
};

//==============================================================================
class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel() { setTheme (Theme::dark()); }

    void setTheme (const Theme& t)
    {
        currentTheme = t;

        setColour (juce::ResizableWindow::backgroundColourId, t.backgroundBottom);
        setColour (juce::Label::textColourId, t.textPrimary);
        setColour (juce::TextButton::buttonColourId,   t.knobBody);
        setColour (juce::TextButton::buttonOnColourId, t.accent);
        setColour (juce::TextButton::textColourOffId,  t.textSecondary);
        setColour (juce::TextButton::textColourOnId,   t.textOnAccent);
        setColour (juce::ComboBox::backgroundColourId,     t.knobBody);
        setColour (juce::ComboBox::outlineColourId,        t.panelBorder);
        setColour (juce::ComboBox::textColourId,           t.textPrimary);
        setColour (juce::ComboBox::arrowColourId,          t.textSecondary);
        setColour (juce::ComboBox::focusedOutlineColourId, t.accent);
        setColour (juce::PopupMenu::backgroundColourId,            t.popupBackground);
        setColour (juce::PopupMenu::textColourId,                  t.textPrimary);
        setColour (juce::PopupMenu::headerTextColourId,            t.textSecondary);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, t.accent);
        setColour (juce::PopupMenu::highlightedTextColourId,       t.textOnAccent);
        setColour (juce::Slider::rotarySliderFillColourId,    t.accent);
        setColour (juce::Slider::rotarySliderOutlineColourId, t.knobArcBg);
        setColour (juce::TooltipWindow::backgroundColourId, t.popupBackground);
        setColour (juce::TooltipWindow::textColourId,       t.textPrimary);
        setColour (juce::TooltipWindow::outlineColourId,    t.panelBorder);
        setColour (juce::AlertWindow::backgroundColourId, t.popupBackground);
        setColour (juce::AlertWindow::textColourId,       t.textPrimary);
        setColour (juce::AlertWindow::outlineColourId,    t.panelBorder);
        setColour (juce::TextEditor::backgroundColourId,      t.knobBody);
        setColour (juce::TextEditor::textColourId,            t.textPrimary);
        setColour (juce::TextEditor::highlightColourId,       t.accent.withAlpha (0.4f));
        setColour (juce::TextEditor::highlightedTextColourId, t.textPrimary);
        setColour (juce::TextEditor::outlineColourId,         t.panelBorder);
        setColour (juce::TextEditor::focusedOutlineColourId,  t.accent.withAlpha (0.6f));
        setColour (juce::CaretComponent::caretColourId,       t.accent);
        setColour (juce::ScrollBar::thumbColourId, t.textSecondary.withAlpha (0.35f));
    }

    const Theme& getTheme() const noexcept { return currentTheme; }
    mutable std::map<juce::int64, juce::Image> knobShadows;

    static const Theme& theme (const juce::Component& c)
    {
        if (auto* lf = dynamic_cast<const LookAndFeel*> (&c.getLookAndFeel()))
            return lf->currentTheme;
        static const Theme fallback = Theme::dark();
        return fallback;
    }

    //==========================================================================
    static const juce::String& uiFontFamily()
    {
        static const juce::String family = []
        {
            const auto available = juce::Font::findAllTypefaceNames();
            for (const auto* candidate : { "SF Pro Display", "SF Pro", "SF Pro Text", "Helvetica Neue", "Segoe UI" })
                if (available.contains (candidate))
                    return juce::String (candidate);
            return juce::Font::getDefaultSansSerifFontName();
        }();
        return family;
    }

    /** Font sized like CSS `font-size` in px. */
    static juce::Font font (float cssPx, bool bold = false, float letterSpacingPx = 0.0f)
    {
        const float height = cssPx * 1.2f;
        juce::Font f (juce::FontOptions (uiFontFamily(), height, bold ? juce::Font::bold : juce::Font::plain)
                          .withMetricsKind (juce::TypefaceMetricsKind::legacy));
        if (letterSpacingPx != 0.0f)
            f.setExtraKerningFactor (letterSpacingPx / height);
        return f;
    }

    /** Small caps-style label (panel titles, knob names). */
    static juce::Font labelFont (float px = 10.0f) { return font (px, true, 2.0f); }

    //==========================================================================
    static constexpr float panelRadius = 12.0f;

    static void drawShadowOutside (juce::Graphics& g, const juce::Path& shape, const juce::DropShadow& shadow)
    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addRectangle (shape.getBounds().expanded ((float) shadow.radius * 2.0f + 16.0f));
        clip.addPath (shape);
        clip.setUsingNonZeroWinding (false);
        g.reduceClipRegion (clip);
        shadow.drawForPath (g, shape);
    }

    static void drawPanelShadow (juce::Graphics& g, const Theme& t, juce::Rectangle<float> r, float radius, float strength = 1.0f)
    {
        juce::Path p;
        p.addRoundedRectangle (r, radius);
        drawShadowOutside (g, p, juce::DropShadow (t.shadow.withMultipliedAlpha (strength),
                                                   juce::roundToInt (t.shadowRadius * (strength > 1.0f ? 1.6f : 1.0f)),
                                                   { 0, juce::roundToInt (2.0f * strength) }));
    }

    static void drawGlassPanel (juce::Graphics& g, const Theme& t, juce::Rectangle<float> r, float hover = 0.0f, float radius = panelRadius)
    {
        using namespace juce;
        g.setColour (t.panelFill);
        g.fillRoundedRectangle (r, radius);

        const auto hl = t.glassHighlight.interpolatedWith (t.glassHighlightStrong, hover);
        g.setGradientFill (ColourGradient (hl.withMultipliedAlpha (0.55f), r.getX(), r.getY(),
                                           hl.withAlpha (0.0f), r.getX(), r.getY() + r.getHeight() * 0.35f, false));
        g.fillRoundedRectangle (r, radius);

        {
            const float y = r.getY() + 1.0f;
            ColourGradient edge (hl.withAlpha (0.0f), r.getX() + radius * 0.5f, y, hl.withAlpha (0.0f), r.getRight() - radius * 0.5f, y, false);
            edge.addColour (0.2, hl);
            edge.addColour (0.8, hl);
            g.setGradientFill (edge);
            g.fillRect (Rectangle<float> (r.getX() + radius * 0.5f, y, r.getWidth() - radius, 1.0f));
        }

        g.setColour (t.panelBorder.interpolatedWith (hl, hover * 0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    //==========================================================================
    struct KnobGeometry
    {
        juce::Point<float> centre;
        float arcWidth = 3.0f, arcRadius = 0.0f, bodyRadius = 0.0f, modRadius = 0.0f;
        juce::Rectangle<float> body() const { return juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre); }
    };

    /** Knob geometry for a square slider area. The cap fills about 86 % of the
        ring at every size (the 808's proportions), and a thin modulation ring
        has room just outside the arc. */
    static KnobGeometry knobGeometry (juce::Rectangle<float> bounds)
    {
        const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
        const float radius = size * 0.5f - 5.0f;
        KnobGeometry k;
        k.centre     = bounds.getCentre();
        k.arcWidth   = size >= 76.0f ? 3.0f : 2.5f;
        k.arcRadius  = radius - k.arcWidth;
        k.bodyRadius = k.arcRadius - juce::jmax (4.0f, k.arcRadius * 0.14f);
        k.modRadius  = k.arcRadius + k.arcWidth * 0.5f + 3.0f;
        return k;
    }

    static void drawGlassKnobBody (juce::Graphics& g, const Theme& t, const KnobGeometry& k, bool hover)
    {
        using namespace juce;
        const float cx = k.centre.x, cy = k.centre.y, r = k.bodyRadius;
        const auto body = k.body();

        g.setColour (t.knobBody);
        g.fillEllipse (body);
        g.setGradientFill (ColourGradient (t.glassHighlight.withMultipliedAlpha (0.45f), cx, cy - r * 0.3f,
                                           t.glassHighlight.withAlpha (0.0f), cx, cy + r, true));
        g.fillEllipse (body);

        const float hr = r * 0.35f, hx = cx - r * 0.25f, hy = cy - r * 0.3f;
        g.setGradientFill (ColourGradient (t.glassHighlightStrong.withMultipliedAlpha (hover ? 0.9f : 0.6f), hx, hy,
                                           t.glassHighlightStrong.withAlpha (0.0f), hx + hr, hy + hr, true));
        g.fillEllipse (hx - hr * 1.45f, hy - hr * 1.45f, hr * 2.9f, hr * 2.9f);

        Path rim;
        rim.addCentredArc (cx, cy, r - 1.5f, r - 1.5f, 0.0f, -MathConstants<float>::pi * 0.38f, MathConstants<float>::pi * 0.38f, true);
        g.setColour (t.glassHighlight);
        g.strokePath (rim, PathStrokeType (1.0f, PathStrokeType::curved, PathStrokeType::rounded));

        g.setColour (hover ? t.accent.withAlpha (0.45f) : t.knobBorder);
        g.drawEllipse (body.reduced (0.5f), 1.0f);
    }


    /** The cap's drop shadow from a cache (a blur per repaint was the most
        expensive part of drawing a knob). */
    void drawCachedKnobShadow (juce::Graphics& g, const Theme& t, const KnobGeometry& k) const
    {
        using namespace juce;
        const float scale = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int radius = roundToInt (t.shadowRadius * 1.4f);
        const float margin = (float) radius + 4.0f;
        const auto colour = t.shadow.withMultipliedAlpha (1.2f);
        const int64 key = ((int64) roundToInt (k.bodyRadius * 8.0f) << 40) ^ ((int64) roundToInt (scale * 100.0f) << 28)
                        ^ ((int64) colour.getARGB() << 1) ^ (int64) radius;
        auto it = knobShadows.find (key);
        if (it == knobShadows.end())
        {
            if (knobShadows.size() > 64)
                knobShadows.clear();
            const float size = 2.0f * (k.bodyRadius + margin);
            Image image (Image::ARGB, jmax (1, roundToInt (size * scale)), jmax (1, roundToInt ((size + 3.0f) * scale)), true);
            {
                Graphics ig (image);
                ig.addTransform (AffineTransform::scale (scale));
                Path body;
                body.addEllipse (margin, margin, 2.0f * k.bodyRadius, 2.0f * k.bodyRadius);
                drawShadowOutside (ig, body, DropShadow (colour, radius, { 0, 3 }));
            }
            it = knobShadows.emplace (key, image).first;
        }
        g.drawImageTransformed (it->second, AffineTransform::scale (1.0f / scale)
                                                .translated (k.centre.x - k.bodyRadius - margin, k.centre.y - k.bodyRadius - margin));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        using namespace juce;
        const auto& t = currentTheme;
        const bool hover = slider.isMouseOverOrDragging() && slider.isEnabled();
        const auto k = knobGeometry (Rectangle<float> ((float) x, (float) y, (float) width, (float) height));

        if (const auto* v = slider.getProperties().getVarPointer ("vwDisplayPos"))
            sliderPos = (float) static_cast<double> (*v);
        const bool bipolar = slider.getProperties().contains ("vwBipolar");

        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const auto& c = k.centre;

        // Soft shadow under the cap: blurred once per size / scale / theme, then reused
        drawCachedKnobShadow (g, t, k);

        Path track;
        track.addCentredArc (c.x, c.y, k.arcRadius, k.arcRadius, 0.0f, startAngle, endAngle, true);
        g.setColour (t.knobArcBg);
        g.strokePath (track, PathStrokeType (k.arcWidth, PathStrokeType::curved, PathStrokeType::rounded));

        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        if (std::abs (angle - from) > 0.001f)
        {
            Path value;
            value.addCentredArc (c.x, c.y, k.arcRadius, k.arcRadius, 0.0f, jmin (from, angle), jmax (from, angle), true);
            g.setColour (t.accent.withAlpha (hover ? 0.28f : 0.18f));
            g.strokePath (value, PathStrokeType (k.arcWidth + 5.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (t.accent);
            g.strokePath (value, PathStrokeType (k.arcWidth, PathStrokeType::curved, PathStrokeType::rounded));
        }

        drawGlassKnobBody (g, t, k, hover);

        const float dotRadius = k.bodyRadius > 30.0f ? 2.8f : 2.2f;
        const float dotDist   = k.bodyRadius - jmax (5.0f, k.bodyRadius * 0.2f);
        const Point<float> dot (c.x + dotDist * std::sin (angle), c.y - dotDist * std::cos (angle));
        g.setColour (t.knobIndicator);
        g.fillEllipse (Rectangle<float> (dotRadius * 2.0f, dotRadius * 2.0f).withCentre (dot));

        // Value inside the cap. "45.0 %  (+13.5 dB)" is split into two lines.
        const auto valueText = slider.getTextFromValue (slider.getValue());
        const auto main = valueText.upToFirstOccurrenceOf ("(", false, false).trim();
        const auto sub  = valueText.fromFirstOccurrenceOf ("(", false, false).upToLastOccurrenceOf (")", false, false).trim();
        const float px = jlimit (9.0f, 15.0f, k.bodyRadius * 0.36f);
        auto textArea = k.body().reduced (k.bodyRadius * 0.18f, k.bodyRadius * 0.25f);
        g.setColour (t.textPrimary);
        if (sub.isEmpty())
        {
            g.setFont (font (px, true));
            g.drawFittedText (main, textArea.toNearestInt(), Justification::centred, 1, 0.7f);
        }
        else
        {
            g.setFont (font (px, true));
            g.drawFittedText (main, textArea.withBottom (c.y + 1.0f).toNearestInt(), Justification::centredBottom, 1, 0.7f);
            g.setColour (t.textSecondary);
            g.setFont (font (px - 2.0f));
            g.drawFittedText (sub, textArea.withTop (c.y + 3.0f).toNearestInt(), Justification::centredTop, 1, 0.7f);
        }
    }

    //==========================================================================
    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&, bool isMouseOver, bool isButtonDown) override
    {
        using namespace juce;
        const auto& t = currentTheme;
        if (button.getProperties().contains ("vwSegment"))
            return;

        const auto r  = button.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = button.getToggleState();
        const bool outline = button.getProperties().contains ("vwOutline");   // accent outline (EDIT)
        const float corner = 6.0f;

        auto fill = on ? t.accent : t.knobBody;
        if (isButtonDown)      fill = on ? fill.darker (0.15f) : fill.withMultipliedAlpha (1.6f);
        else if (isMouseOver)  fill = on ? fill.brighter (0.1f) : fill.withMultipliedAlpha (1.4f);

        Path p;
        const bool flatL = button.isConnectedOnLeft(), flatR = button.isConnectedOnRight();
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner, ! flatL, ! flatR, ! flatL, ! flatR);

        if (on)
            DropShadow (t.accent.withAlpha (0.35f), 8, {}).drawForPath (g, p);

        g.setColour (fill);
        g.fillPath (p);
        g.setGradientFill (ColourGradient (t.glassHighlight.withMultipliedAlpha (on ? 0.6f : 0.5f), r.getX(), r.getY(),
                                           t.glassHighlight.withAlpha (0.0f), r.getX(), r.getCentreY(), false));
        g.fillPath (p);

        g.setColour (on ? t.accent.brighter (0.2f) : (outline ? t.accent.withAlpha (isMouseOver ? 1.0f : 0.75f)
                                                              : (isMouseOver ? t.accent.withAlpha (0.6f) : t.panelBorder)));
        g.strokePath (p, PathStrokeType (outline && ! on ? 1.5f : 1.0f));
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool isMouseOver, bool) override
    {
        if (button.getProperties().contains ("vwSegment"))
            return;
        const auto& t = currentTheme;
        const bool on = button.getToggleState();
        const bool outline = button.getProperties().contains ("vwOutline");
        g.setFont (getTextButtonFont (button, button.getHeight()));
        g.setColour (on ? t.textOnAccent : (outline ? t.accent : (isMouseOver ? t.textPrimary : t.textSecondary)));
        g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.7f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return font (juce::jmin (11.0f, (float) buttonHeight * 0.4f), true, 1.0f);
    }

    //==========================================================================
    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace juce;
        const auto& t = currentTheme;
        const auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
        const bool hover = box.isMouseOver (true);

        g.setColour (hover ? t.knobBody.withMultipliedAlpha (1.4f) : t.knobBody);
        g.fillRoundedRectangle (r, 6.0f);
        g.setGradientFill (ColourGradient (t.glassHighlight.withMultipliedAlpha (0.5f), r.getX(), r.getY(),
                                           t.glassHighlight.withAlpha (0.0f), r.getX(), r.getCentreY(), false));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (hover || box.hasKeyboardFocus (true) ? t.accent.withAlpha (0.6f) : t.panelBorder);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        Path arrow;
        const float ax = (float) width - 12.0f, ay = (float) height * 0.5f;
        arrow.startNewSubPath (ax - 3.5f, ay - 1.75f);
        arrow.lineTo (ax, ay + 1.75f);
        arrow.lineTo (ax + 3.5f, ay - 1.75f);
        g.setColour (t.textSecondary);
        g.strokePath (arrow, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 22, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setMinimumHorizontalScale (0.7f);
    }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        g.fillAll (currentTheme.popupBackground);
        g.setColour (currentTheme.panelBorder);
        g.drawRect (0, 0, width, height, 1);
    }

    juce::Font getComboBoxFont (juce::ComboBox& box) override   { return font (juce::jmin (12.0f, (float) box.getHeight() * 0.48f), true); }
    juce::Font getPopupMenuFont() override                      { return font (13.0f); }
    juce::Font getLabelFont (juce::Label& l) override           { return l.getFont(); }

    //==========================================================================
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override
    {
        const auto f = font (12.0f);
        const int w = juce::jmin (300, juce::GlyphArrangement::getStringWidthInt (f, text) + 24);
        juce::AttributedString s;
        s.append (text, f);
        juce::TextLayout layout;
        layout.createLayout (s, (float) w - 20.0f);
        const int h = (int) layout.getHeight() + 14;
        return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                     screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
                   .constrainedWithin (parentArea);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
    {
        const auto& t = currentTheme;
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
        g.setColour (t.popupBackground);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (t.panelBorder.withMultipliedAlpha (2.0f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        juce::AttributedString s;
        s.append (text, font (12.0f), t.textPrimary);
        juce::TextLayout layout;
        layout.createLayout (s, (float) width - 20.0f);
        layout.draw (g, r.reduced (10.0f, 7.0f));
    }

private:
    Theme currentTheme;
};
}
