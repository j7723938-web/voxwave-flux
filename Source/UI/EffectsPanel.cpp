#include "EffectsPanel.h"

namespace flux::ui
{
EffectsPanel::FxRow::FxRow (EffectsPanel& o, EditorContext& c, FxType t)
    : owner (o), ctx (c), type (t), power (c, reg()[reg().fx (t, 0)].id),
      listener (c.apvts, { reg()[reg().fx (t, 0)].id }, [this] { repaint(); })
{
    addAndMakeVisible (power);
    const auto& R = reg();
    for (int f = 1; f < R.fxFieldCount (t); ++f)
    {
        const auto& def = R[R.fx (t, f)];
        juce::Component* comp = nullptr;
        int width = 54;
        if (def.kind == Kind::Choice)
        {
            comp = new ParamCombo (c, def.id);
            width = 96;
        }
        else if (def.kind == Kind::Bool)
        {
            comp = new ParamToggle (c, def.id, def.name.fromLastOccurrenceOf (" ", false, false).toUpperCase());
            width = 58;
        }
        else
            comp = new FluxKnob (c, def.id);

        controls.add (comp);
        controlWidths.add (width);
        addAndMakeVisible (comp);
    }
}

bool EffectsPanel::FxRow::isOn() const
{
    return paramValue (ctx.apvts, reg()[reg().fx (type, 0)].id) >= 0.5f;
}

void EffectsPanel::FxRow::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto b = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
    g.setColour (dragging ? t.accent.withAlpha (0.18f) : t.knobBody.withMultipliedAlpha (isOn() ? 0.7f : 0.35f));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (dragging ? t.accent : t.panelBorder);
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    // handle: six dots
    const auto h = handleArea().toFloat();
    g.setColour (isMouseOver() ? t.textPrimary : t.textInactive);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 2; ++j)
            g.fillEllipse (h.getCentreX() - 4.0f + 6.0f * (float) j, h.getCentreY() - 7.0f + 6.0f * (float) i, 2.5f, 2.5f);

    g.setColour (isOn() ? t.textPrimary : t.textSecondary);
    g.setFont (Font::font (11.5f, true, 0.8f));
    g.drawText (fxTypeNames()[type].toUpperCase(), juce::Rectangle<int> (52, 0, 110, getHeight()), juce::Justification::centredLeft);
}

void EffectsPanel::FxRow::resized()
{
    auto r = getLocalBounds().reduced (0, 4);
    r.removeFromLeft (22);
    power.setBounds (r.removeFromLeft (26).withSizeKeepingCentre (18, 18));
    r.removeFromLeft (118);
    for (int i = 0; i < controls.size(); ++i)
    {
        auto cell = r.removeFromLeft (controlWidths[i]);
        r.removeFromLeft (8);
        if (dynamic_cast<FluxKnob*> (controls[i]) != nullptr)
            controls[i]->setBounds (cell);
        else
            controls[i]->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), 20));
    }
}

void EffectsPanel::FxRow::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (handleArea().contains (e.getPosition()) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint (handleArea());
}

void EffectsPanel::FxRow::mouseDown (const juce::MouseEvent& e)
{
    dragging = handleArea().contains (e.getPosition()) || e.x < 160;
    if (dragging)
    {
        toFront (false);
        repaint();
    }
}

void EffectsPanel::FxRow::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        owner.dragMoved (*this, e.getEventRelativeTo (&owner).y);
}

void EffectsPanel::FxRow::mouseUp (const juce::MouseEvent& e)
{
    if (dragging)
    {
        dragging = false;
        owner.dragEnded (*this, e.getEventRelativeTo (&owner).y);
        repaint();
    }
}

//==============================================================================
EffectsPanel::EffectsPanel (EditorContext& c) : GlassPanel ("EFFECTS"), ctx (c)
{
    for (int t = 0; t < numFxTypes; ++t)
        addAndMakeVisible (rows.add (new FxRow (*this, c, (FxType) t)));

    resetOrder.setTooltip ("Restore the default effect order");
    resetOrder.onClick = [this] { ctx.proc.setFxOrder (EffectsChain::defaultOrder()); update(); };
    addAndMakeVisible (resetOrder);
    order = ctx.proc.getFxOrder();
}

void EffectsPanel::resized()
{
    auto header = getHeaderArea();
    resetOrder.setBounds (header.removeFromRight (104).reduced (2, 3));
    listArea = getContentArea();
    rowHeight = juce::jmax (44, listArea.getHeight() / numFxTypes);
    layoutRows();
}

void EffectsPanel::layoutRows (int draggedType, int dragY)
{
    for (int slot = 0; slot < numFxTypes; ++slot)
    {
        auto* row = rows[order[(size_t) slot]];
        if (row->type == draggedType)
            row->setBounds (listArea.getX(), juce::jlimit (listArea.getY(), listArea.getBottom() - rowHeight, dragY - rowHeight / 2),
                            listArea.getWidth(), rowHeight);
        else
            row->setBounds (listArea.getX(), listArea.getY() + slot * rowHeight, listArea.getWidth(), rowHeight);
    }
}

int EffectsPanel::slotForY (int y) const
{
    return juce::jlimit (0, numFxTypes - 1, (y - listArea.getY()) / juce::jmax (1, rowHeight));
}

void EffectsPanel::dragMoved (FxRow& row, int y)
{
    // Reorder live: move the dragged effect to the slot under the mouse.
    const int slot = slotForY (y);
    auto it = std::find (order.begin(), order.end(), (int) row.type);
    const int from = (int) std::distance (order.begin(), it);
    if (from != slot)
    {
        std::vector<int> v (order.begin(), order.end());
        v.erase (v.begin() + from);
        v.insert (v.begin() + slot, (int) row.type);
        std::copy (v.begin(), v.end(), order.begin());
    }
    layoutRows (row.type, y);
}

void EffectsPanel::dragEnded (FxRow&, int)
{
    ctx.proc.setFxOrder (order);
    layoutRows();
}

void EffectsPanel::update()
{
    const auto now = ctx.proc.getFxOrder();
    if (now != order)
    {
        bool dragging = false;
        for (auto* r : rows) dragging |= r->dragging;
        if (! dragging)
        {
            order = now;
            layoutRows();
        }
    }
}
}
