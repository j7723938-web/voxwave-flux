#include "Widgets.h"

namespace flux::ui
{
namespace
{
    constexpr float startAngle = -2.35f, endAngle = 2.35f;

    std::vector<FluxKnob*>& knobList()
    {
        static std::vector<FluxKnob*> list;
        return list;
    }

    juce::Path arc (juce::Point<float> c, float r, float a0, float a1)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
        return p;
    }
}

float paramValue (const juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    if (auto* v = s.getRawParameterValue (id))
        return v->load();
    return 0.0f;
}

//==============================================================================
GlassPanel::GlassPanel (juce::String t) : title (std::move (t))
{
    setInterceptsMouseClicks (false, true);
}

void GlassPanel::paint (juce::Graphics& g)
{
    if (title.isEmpty())
        return;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    g.setColour (accentTitle ? t.accent : t.textSecondary);
    g.setFont (Font::font (11.0f, true, 1.2f));
    g.drawText (title, titleIndent, 4, 200, headerHeight - 6, juce::Justification::centredLeft, false);
}

//==============================================================================
FluxKnob::FluxKnob (EditorContext& c, const juce::String& paramId, const juce::String& l)
    : ctx (c), paramIndex (reg().indexOf (paramId)),
      label (l.isNotEmpty() ? l : (paramIndex >= 0 ? reg()[paramIndex].shortName : paramId)),
      attachment (c.apvts, paramId, slider)
{
    jassert (paramIndex >= 0);
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (startAngle + juce::MathConstants<float>::twoPi, endAngle + juce::MathConstants<float>::twoPi, true);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityBasedMode (false);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    if (paramIndex >= 0)
    {
        slider.setDoubleClickReturnValue (true, reg()[paramIndex].def);
        slider.setTooltip (reg()[paramIndex].name + (reg()[paramIndex].modulatable ? "\nDrag a modulation source here. Alt-drag: modulation amount. Right-click: menu." : ""));
    }
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    knobList().push_back (this);
    refreshModulation();
}

FluxKnob::~FluxKnob()
{
    auto& l = knobList();
    l.erase (std::remove (l.begin(), l.end(), this), l.end());
}

void FluxKnob::forEach (const std::function<void (FluxKnob&)>& fn)
{
    for (auto* k : knobList())
        fn (*k);
}

void FluxKnob::resized()
{
    slider.setBounds (knobBounds().toNearestInt());
}

juce::Rectangle<float> FluxKnob::knobBounds() const
{
    const auto b = getLocalBounds().toFloat();
    const float labelH = compact ? 0.0f : 13.0f;
    const float d = juce::jmin (b.getWidth() - 2.0f, b.getHeight() - labelH - 1.0f);
    return juce::Rectangle<float> (d, d).withCentre ({ b.getCentreX(), b.getY() + d * 0.5f + 1.0f });
}

void FluxKnob::refreshModulation()
{
    mods.clear();
    for (const auto& r : ctx.proc.modMatrix.getRoutings())
        if (r.target == paramIndex)
            mods.push_back (r);
    repaint();
}

void FluxKnob::setLiveModulation (float norm)
{
    if (std::abs (norm - liveNorm) > 0.002f)
    {
        liveNorm = norm;
        repaint();
    }
}

void FluxKnob::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto kb = knobBounds();
    const auto c = kb.getCentre();
    const float r = kb.getWidth() * 0.5f;
    const bool hover = isMouseOverOrDragging (true);

    const float pos = (float) slider.valueToProportionOfLength (slider.getValue());
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto& def = reg()[paramIndex];
    const bool bipolar = def.min < 0.0f && def.max > 0.0f;

    // Track + value arc
    const float arcR = r - 3.0f, arcW = 2.5f;
    g.setColour (t.knobArcBg);
    g.strokePath (arc (c, arcR, startAngle, endAngle), PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::rounded));
    const float from = bipolar ? startAngle + def.normalise (0.0f) * (endAngle - startAngle) : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        g.setColour (t.accent.withAlpha (hover ? 0.3f : 0.18f));
        g.strokePath (arc (c, arcR, jmin (from, angle), jmax (from, angle)), PathStrokeType (arcW + 4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (t.accent);
        g.strokePath (arc (c, arcR, jmin (from, angle), jmax (from, angle)), PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // Body
    VoxWaveLookAndFeel::KnobGeometry k;
    k.centre = c;
    k.bodyRadius = jmax (4.0f, r - 7.5f);
    k.arcRadius = arcR;
    k.arcWidth = arcW;
    VoxWaveLookAndFeel::drawGlassKnobBody (g, t, k, hover, false);

    // Indicator line
    const float i0 = k.bodyRadius * 0.35f, i1 = k.bodyRadius * 0.85f;
    g.setColour (t.knobIndicator);
    g.drawLine (c.x + i0 * std::sin (angle), c.y - i0 * std::cos (angle), c.x + i1 * std::sin (angle), c.y - i1 * std::cos (angle), 1.8f);

    // Label / value
    if (compact)
    {
        if (hover)
        {
            g.setFont (Font::font (9.0f, true));
            g.setColour (t.textPrimary);
            g.drawFittedText (def.format (def.denormalise (pos)), kb.toNearestInt().expanded (8, 0), Justification::centred, 1, 0.7f);
        }
        return;
    }
    auto labelArea = getLocalBounds().toFloat().withTop (kb.getBottom()).withHeight (13.0f);
    g.setFont (Font::font (hover ? 9.5f : 9.0f, true, hover ? 0.0f : 0.6f));
    g.setColour (hover ? t.textPrimary : t.textSecondary);
    const auto text = hover ? def.format (def.denormalise (pos)) : label;
    g.drawFittedText (text, labelArea.toNearestInt().expanded (6, 0), Justification::centred, 1, 0.8f);
}

void FluxKnob::paintOverChildren (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto kb = knobBounds();
    const auto c = kb.getCentre();
    const float r = kb.getWidth() * 0.5f;
    const float pos = (float) slider.valueToProportionOfLength (slider.getValue());
    auto angleOf = [] (float n) { return startAngle + jlimit (0.0f, 1.0f, n) * (endAngle - startAngle); };

    // Modulation rings (inside the arc, so knobs can sit close together)
    float ringR = r - 0.2f;
    int shown = 0;
    for (const auto& m : mods)
    {
        if (shown++ >= 3) break;
        const auto col = modSourceColour (m.source);
        const float a0 = angleOf (m.bipolar ? pos - std::abs (m.amount) : pos);
        const float a1 = angleOf (pos + m.amount);
        g.setColour (col.withAlpha (0.9f));
        if (std::abs (a1 - a0) > 0.01f)
            g.strokePath (arc (c, ringR, jmin (a0, a1), jmax (a0, a1)), PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
        ringR += 2.2f;
    }

    if (liveNorm >= 0.0f && ! mods.empty())
    {
        const float a = angleOf (liveNorm);
        const float dr = r - 3.0f;
        g.setColour (t.textOnAccent);
        g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre ({ c.x + dr * std::sin (a), c.y - dr * std::cos (a) }));
        g.setColour (modSourceColour (mods.front().source));
        g.drawEllipse (Rectangle<float> (4.0f, 4.0f).withCentre ({ c.x + dr * std::sin (a), c.y - dr * std::cos (a) }), 1.0f);
    }

    if (dragOver)
    {
        g.setColour (t.accent.withAlpha (0.35f));
        g.fillEllipse (kb.reduced (2.0f));
        g.setColour (t.accent);
        g.drawEllipse (kb.reduced (1.0f), 1.5f);
    }
}

bool FluxKnob::isInterestedInDragSource (const SourceDetails& d)
{
    return paramIndex >= 0 && reg()[paramIndex].modulatable && d.description.toString().startsWith ("mod:");
}

void FluxKnob::itemDropped (const SourceDetails& d)
{
    dragOver = false;
    const int source = d.description.toString().fromFirstOccurrenceOf ("mod:", false, false).getIntValue();
    const bool bip = defaultBipolar (source);
    const int index = ctx.proc.modMatrix.add (source, paramIndex, bip ? 0.3f : 0.5f, bip);
    if (index < 0 && ctx.toast)
        ctx.toast ("The modulation matrix is full (64 routings).");
    else if (ctx.toast)
        ctx.toast (modSourceNames()[source] + "  >  " + reg()[paramIndex].name + "   (Alt-drag the knob to change the amount)");
    repaint();
}

void FluxKnob::showMenu()
{
    juce::PopupMenu menu;
    const auto& def = reg()[paramIndex];
    menu.addSectionHeader (def.name);
    menu.addItem (1, "Reset to default");
    const auto routes = ctx.proc.modMatrix.routingsForTarget (paramIndex);
    if (! routes.empty())
    {
        menu.addSeparator();
        for (const auto i : routes)
        {
            const auto& r = ctx.proc.modMatrix.getRoutings()[(size_t) i];
            menu.addItem (100 + i, "Remove " + modSourceNames()[r.source] + "  (" + juce::String (juce::roundToInt (r.amount * 100.0f)) + " %)");
        }
        menu.addItem (2, "Remove all modulations");
        menu.addItem (3, "Show in matrix");
    }

    juce::Component::SafePointer<FluxKnob> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int result)
    {
        if (safe == nullptr || result == 0) return;
        auto& self = *safe;
        if (result == 1)
        {
            if (auto* p = self.ctx.apvts.getParameter (reg()[self.paramIndex].id))
                p->setValueNotifyingHost (p->getDefaultValue());
        }
        else if (result == 2)
            self.ctx.proc.modMatrix.removeAllForTarget (self.paramIndex);
        else if (result == 3 && self.ctx.showInMatrix)
            self.ctx.showInMatrix (self.paramIndex);
        else if (result >= 100)
            self.ctx.proc.modMatrix.remove (result - 100);
    });
}

void FluxKnob::KnobSlider::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        owner.showMenu();
        return;
    }

    if (e.mods.isAltDown())
    {
        const auto routes = owner.ctx.proc.modMatrix.routingsForTarget (owner.paramIndex);
        if (! routes.empty())
        {
            altDragging = true;
            altRouting = routes.back();
            altStartAmount = owner.ctx.proc.modMatrix.getRoutings()[(size_t) altRouting].amount;
            return;
        }
    }
    juce::Slider::mouseDown (e);
}

void FluxKnob::KnobSlider::mouseDrag (const juce::MouseEvent& e)
{
    if (altDragging)
    {
        const auto& routings = owner.ctx.proc.modMatrix.getRoutings();
        if (juce::isPositiveAndBelow (altRouting, (int) routings.size()))
        {
            auto r = routings[(size_t) altRouting];
            r.amount = juce::jlimit (-1.0f, 1.0f, altStartAmount - (float) e.getDistanceFromDragStartY() / 150.0f);
            owner.ctx.proc.modMatrix.set (altRouting, r);
        }
        return;
    }
    juce::Slider::mouseDrag (e);
}

void FluxKnob::KnobSlider::mouseUp (const juce::MouseEvent& e)
{
    if (altDragging)
    {
        altDragging = false;
        return;
    }
    juce::Slider::mouseUp (e);
}

//==============================================================================
ModSourceChip::ModSourceChip (int s, juce::String t) : source (s), text (t.isNotEmpty() ? t : modSourceNames()[s])
{
    setTooltip ("Drag onto a knob to modulate it");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void ModSourceChip::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool hover = isMouseOver();
    const auto col = modSourceColour (source);
    const float radius = r.getHeight() * 0.5f;

    g.setColour (selected ? col.withAlpha (0.22f) : (hover ? t.knobBody.withMultipliedAlpha (1.6f) : t.knobBody));
    g.fillRoundedRectangle (r, radius);
    g.setColour (selected ? col.withAlpha (0.8f) : (hover ? col.withAlpha (0.6f) : t.panelBorder));
    g.drawRoundedRectangle (r, radius, 1.0f);

    // Source dot (brightens with activity)
    const float dotR = 3.0f;
    const auto dot = juce::Rectangle<float> (dotR * 2.0f, dotR * 2.0f).withCentre ({ r.getX() + radius + 1.0f, r.getCentreY() });
    if (activity >= 0.0f)
    {
        g.setColour (col.withAlpha (0.25f + 0.5f * activity));
        g.fillEllipse (dot.expanded (2.0f * activity));
    }
    g.setColour (col);
    g.fillEllipse (dot);

    g.setColour (selected ? t.textPrimary : t.textSecondary);
    g.setFont (Font::font (10.0f, true, 0.5f));
    g.drawFittedText (text, r.toNearestInt().withTrimmedLeft ((int) (radius + 6.0f)).withTrimmedRight (4), juce::Justification::centredLeft, 1, 0.8f);
}

void ModSourceChip::mouseDown (const juce::MouseEvent&) { dragging = false; }

void ModSourceChip::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging && e.getDistanceFromDragStart() > 4)
    {
        dragging = true;
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            juce::Image img (juce::Image::ARGB, getWidth(), getHeight(), true);
            {
                juce::Graphics g (img);
                paint (g);
            }
            container->startDragging ("mod:" + juce::String (source), this, juce::ScaledImage (img), true);
        }
    }
}

void ModSourceChip::mouseUp (const juce::MouseEvent& e)
{
    if (! dragging && e.mouseWasClicked() && onClick)
        onClick();
    dragging = false;
}

//==============================================================================
ParamCombo::ParamCombo (EditorContext& c, const juce::String& paramId, const juce::StringArray& shortNames)
{
    const auto i = reg().indexOf (paramId);
    jassert (i >= 0);
    const auto& names = shortNames.isEmpty() ? reg()[i].choices : shortNames;
    addItemList (names, 1);
    setTooltip (reg()[i].name);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (c.apvts, paramId, *this);
}

//==============================================================================
ParamToggle::ParamToggle (EditorContext& c, const juce::String& paramId, juce::String t)
    : juce::Button (paramId), text (std::move (t))
{
    setClickingTogglesState (true);
    const auto i = reg().indexOf (paramId);
    if (i >= 0) setTooltip (reg()[i].name);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (c.apvts, paramId, *this);
}

void ParamToggle::paintButton (juce::Graphics& g, bool over, bool down)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const bool on = getToggleState();
    auto r = getLocalBounds().toFloat().reduced (0.5f);

    if (text.isEmpty())
    {
        // Power symbol in a small circle
        const float d = jmin (r.getWidth(), r.getHeight());
        auto c = Rectangle<float> (d, d).withCentre (r.getCentre()).reduced (1.0f);
        g.setColour (on ? t.accent : (over ? t.knobBody.withMultipliedAlpha (1.8f) : t.knobBody));
        g.fillEllipse (c);
        if (on) DropShadow (t.accent.withAlpha (0.5f), 6, {}).drawForRectangle (g, c.toNearestInt());
        g.setColour (on ? t.accent.brighter (0.2f) : t.panelBorder.withMultipliedAlpha (2.0f));
        g.drawEllipse (c, 1.0f);
        const auto ic = c.reduced (c.getWidth() * 0.28f);
        Path p;
        p.addCentredArc (ic.getCentreX(), ic.getCentreY(), ic.getWidth() * 0.5f, ic.getHeight() * 0.5f, 0.0f, 0.6f, MathConstants<float>::twoPi - 0.6f, true);
        p.startNewSubPath (ic.getCentreX(), ic.getY() - 1.0f);
        p.lineTo (ic.getCentreX(), ic.getCentreY());
        g.setColour (on ? t.textOnAccent : t.textSecondary);
        g.strokePath (p, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
        return;
    }

    auto fill = on ? t.accent : t.knobBody;
    if (down) fill = fill.withMultipliedAlpha (1.5f);
    else if (over) fill = on ? fill.brighter (0.1f) : fill.withMultipliedAlpha (1.5f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? t.accent.brighter (0.2f) : (over ? t.accent.withAlpha (0.5f) : t.panelBorder));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    g.setColour (on ? t.textOnAccent : t.textSecondary);
    g.setFont (Font::font (9.5f, true, 0.6f));
    g.drawFittedText (text, getLocalBounds().reduced (3, 0), Justification::centred, 1, 0.8f);
}

//==============================================================================
PillButton::PillButton (juce::String t, bool a) : juce::Button (t), text (std::move (t)), accent (a) {}

void PillButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = accent || getToggleState();
    auto fill = on ? t.accent : t.knobBody;
    if (down) fill = fill.withMultipliedAlpha (1.6f);
    else if (over) fill = on ? fill.brighter (0.1f) : fill.withMultipliedAlpha (1.5f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setGradientFill (juce::ColourGradient (t.glassHighlight.withMultipliedAlpha (0.5f), r.getX(), r.getY(),
                                             t.glassHighlight.withAlpha (0.0f), r.getX(), r.getCentreY(), false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? t.accent.brighter (0.2f) : (over ? t.accent.withAlpha (0.6f) : t.panelBorder));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.setColour (on ? t.textOnAccent : (over ? t.textPrimary : t.textSecondary));
    g.setFont (Font::font (juce::jmin (11.0f, (float) getHeight() * 0.48f), true, 0.8f));
    g.drawFittedText (text, getLocalBounds().reduced (6, 0), juce::Justification::centred, 1, 0.8f);
}

//==============================================================================
void layoutRow (juce::Rectangle<int> area, std::initializer_list<juce::Component*> items, int itemWidth)
{
    const int n = (int) items.size();
    if (n == 0) return;
    const int w = itemWidth > 0 ? itemWidth : area.getWidth() / n;
    const int gap = n > 1 ? (area.getWidth() - w * n) / (n - 1) : 0;
    int x = area.getX() + (n == 1 ? (area.getWidth() - w) / 2 : 0);
    for (auto* c : items)
    {
        if (c != nullptr)
            c->setBounds (x, area.getY(), w, area.getHeight());
        x += w + gap;
    }
}

//==============================================================================
ParamListener::ParamListener (juce::AudioProcessorValueTreeState& s, juce::StringArray i, std::function<void()> cb)
    : state (s), ids (std::move (i)), callback (std::move (cb))
{
    for (const auto& id : ids)
        state.addParameterListener (id, this);
}

ParamListener::~ParamListener()
{
    for (const auto& id : ids)
        state.removeParameterListener (id, this);
    cancelPendingUpdate();
}
}
