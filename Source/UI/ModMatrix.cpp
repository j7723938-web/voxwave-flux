#include "ModMatrix.h"

namespace flux::ui
{
namespace
{
    std::string slotControl (int slot, const char* field)
    {
        return "modulation_" + std::to_string (slot + 1) + "_" + field;
    }

    /** Groups destination names by section for the dropdown. */
    juce::String sectionOf (const std::string& name)
    {
        const juce::String n (name);
        for (auto prefix : { "osc_1", "osc_2", "osc_3", "filter_1", "filter_2", "filter_fx", "env_", "lfo_", "random_",
                             "sample", "chorus", "compressor", "delay", "distortion", "eq", "flanger", "phaser", "reverb",
                             "macro" })
            if (n.startsWith (prefix))
            {
                const juce::String p (prefix);
                if (p == "env_") return "Envelopes";
                if (p == "lfo_") return "LFOs";
                if (p == "random_") return "Random";
                if (p == "macro") return "Macros";
                return p.replace ("_", " ").toUpperCase();
            }
        return "Voice";
    }
}

//==============================================================================
void AmountBar::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    auto r = getLocalBounds().toFloat().reduced (2.0f, 6.0f);
    g.setColour (t.textSecondary.withAlpha (0.18f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);

    const float centre = r.getCentreX();
    const float x = centre + value * r.getWidth() * 0.5f;
    auto bar = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (centre, x), r.getY(), juce::jmax (centre, x), r.getBottom());
    g.setColour (t.accent);
    g.fillRoundedRectangle (bar, r.getHeight() * 0.5f);

    g.setColour (t.textPrimary);
    g.setFont (VoxWaveLookAndFeel::font (10.0f, true));
    g.drawText ((value > 0.0f ? "+" : "") + juce::String (juce::roundToInt (value * 100.0f)) + " %",
                getLocalBounds(), juce::Justification::centred);
}

void AmountBar::mouseDown (const juce::MouseEvent&)
{
    dragStartValue = value;
    if (onDragStart) onDragStart();
}

void AmountBar::mouseDrag (const juce::MouseEvent& e)
{
    const float scale = e.mods.isShiftDown() ? 0.25f : 1.0f;
    value = juce::jlimit (-1.0f, 1.0f, dragStartValue + scale * 2.0f * (float) e.getDistanceFromDragStartX() / (float) juce::jmax (1, getWidth()));
    repaint();
    if (onChange) onChange (value);
}

void AmountBar::mouseUp (const juce::MouseEvent&)
{
    if (onDragEnd) onDragEnd();
}

void AmountBar::mouseDoubleClick (const juce::MouseEvent&)
{
    value = 0.0f;
    repaint();
    if (onChange) onChange (value);
}

//==============================================================================
ModMatrix::ModMatrix (UiContext& c) : ctx (c)
{
    sources = ctx.proc.getModulationSourceNames();
    destinations = ctx.proc.getModulationDestinationNames();

    // Only real engine controls (not internal routing inputs)
    destinations.erase (std::remove_if (destinations.begin(), destinations.end(),
                                        [] (const std::string& d) { return ! vital::Parameters::isParameter (d); }),
                        destinations.end());

    for (auto& row : rows)
    {
        row = std::make_unique<Row>();
        auto* r = row.get();

        for (int i = 0; i < (int) sources.size(); ++i)
            r->source.addItem (prettyName (sources[(size_t) i]), i + 1);

        juce::String section;
        juce::PopupMenu* unused = nullptr;
        juce::ignoreUnused (unused);
        for (int i = 0; i < (int) destinations.size(); ++i)
        {
            const auto s = sectionOf (destinations[(size_t) i]);
            if (s != section)
            {
                section = s;
                r->destination.addSectionHeading (section);
            }
            r->destination.addItem (prettyName (destinations[(size_t) i]), i + 1);
        }

        r->source.onChange = [this, r]
        {
            const int i = r->source.getSelectedId() - 1;
            if (i >= 0 && r->slot >= 0)
                changeConnection (*r, sources[(size_t) i], ctx.proc.getModulationBank().atIndex (r->slot)->destination_name);
        };
        r->destination.onChange = [this, r]
        {
            const int i = r->destination.getSelectedId() - 1;
            if (i >= 0 && r->slot >= 0)
                changeConnection (*r, ctx.proc.getModulationBank().atIndex (r->slot)->source_name, destinations[(size_t) i]);
        };
        r->amount.onChange = [this, r] (float v)
        {
            if (r->slot >= 0)
                ctx.proc.setControlFromUi (slotControl (r->slot, "amount"), v);
        };
        r->amount.onDragStart = [this, r] { if (r->slot >= 0) ctx.proc.beginChangeGesture (slotControl (r->slot, "amount")); };
        r->amount.onDragEnd   = [this, r] { if (r->slot >= 0) ctx.proc.endChangeGesture (slotControl (r->slot, "amount")); };

        r->bipolar.setTooltip ("Bipolar: the source swings the destination both ways");
        r->bipolar.onClick = [this, r]
        {
            if (r->slot < 0)
                return;
            const bool on = ctx.proc.getControlValue (slotControl (r->slot, "bipolar")) < 0.5f;
            ctx.proc.setControlFromUi (slotControl (r->slot, "bipolar"), on ? 1.0f : 0.0f);
            r->bipolar.setToggleState (on, juce::dontSendNotification);
        };
        r->remove.setTooltip ("Remove this modulation");
        r->remove.onClick = [this, r]
        {
            if (r->slot < 0)
                return;
            auto* connection = ctx.proc.getModulationBank().atIndex (r->slot);
            ctx.proc.disconnectModulation (connection->source_name, connection->destination_name);
            rebuild();
            if (ctx.onModulationsChanged) ctx.onModulationsChanged();
        };

        for (auto* comp : std::initializer_list<juce::Component*> { &r->source, &r->destination, &r->amount, &r->bipolar, &r->remove })
            addChildComponent (comp);
    }

    addButton.setTooltip ("Add a modulation (LFO 1 to Filter 1 cutoff; change source and destination in the row)");
    addButton.onClick = [this]
    {
        // First pair that is not connected yet
        for (const auto& source : { std::string ("lfo_1"), std::string ("env_2"), std::string ("lfo_2"), std::string ("macro_control_1") })
            for (const auto& dest : { std::string ("filter_1_cutoff"), std::string ("osc_1_wave_frame"), std::string ("osc_1_level") })
                if (ctx.proc.getConnectionIndex (source, dest) < 0)
                {
                    if (ctx.proc.connectModulation (source, dest))
                    {
                        const int slot = ctx.proc.getConnectionIndex (source, dest);
                        if (slot >= 0)
                            ctx.proc.setControlFromUi (slotControl (slot, "amount"), 0.3f);
                        rebuild();
                        page = juce::jmax (0, ((int) activeSlots().size() - 1) / rowsPerPage);
                        rebuild();
                        if (ctx.onModulationsChanged) ctx.onModulationsChanged();
                    }
                    return;
                }
    };
    previousPage.onClick = [this] { page = juce::jmax (0, page - 1); rebuild(); };
    nextPage.onClick = [this] { ++page; rebuild(); };

    addAndMakeVisible (addButton);
    addAndMakeVisible (previousPage);
    addAndMakeVisible (nextPage);
    rebuild();
}

ModMatrix::~ModMatrix() = default;

juce::String ModMatrix::prettyName (const std::string& name)
{
    if (vital::Parameters::isParameter (name))
    {
        const auto display = juce::String (vital::Parameters::getDetails (name).display_name);
        if (display.isNotEmpty())
            return display;
    }
    auto s = juce::String (name).replace ("_", " ");
    s = s.replace ("macro control", "macro").replace ("env", "ENV").replace ("lfo", "LFO");
    return s.substring (0, 1).toUpperCase() + s.substring (1);
}

std::vector<int> ModMatrix::activeSlots() const
{
    std::vector<int> slots;
    auto& bank = ctx.proc.getModulationBank();
    for (int i = 0; i < vital::kMaxModulationConnections; ++i)
    {
        auto* c = bank.atIndex (i);
        if (c != nullptr && ! c->source_name.empty() && ! c->destination_name.empty())
            slots.push_back (i);
    }
    return slots;
}

void ModMatrix::fillRow (Row& r, int slot)
{
    r.slot = slot;
    auto* c = ctx.proc.getModulationBank().atIndex (slot);

    const auto s = std::find (sources.begin(), sources.end(), c->source_name);
    r.source.setSelectedId (s != sources.end() ? (int) (s - sources.begin()) + 1 : 0, juce::dontSendNotification);
    if (s == sources.end())
        r.source.setText (prettyName (c->source_name), juce::dontSendNotification);

    const auto d = std::find (destinations.begin(), destinations.end(), c->destination_name);
    r.destination.setSelectedId (d != destinations.end() ? (int) (d - destinations.begin()) + 1 : 0, juce::dontSendNotification);
    if (d == destinations.end())
        r.destination.setText (prettyName (c->destination_name), juce::dontSendNotification);

    r.amount.setValue (ctx.proc.getControlValue (slotControl (slot, "amount")));
    r.bipolar.setToggleState (ctx.proc.getControlValue (slotControl (slot, "bipolar")) >= 0.5f, juce::dontSendNotification);
}

void ModMatrix::changeConnection (Row& r, const std::string& source, const std::string& destination)
{
    auto* old = ctx.proc.getModulationBank().atIndex (r.slot);
    if (old->source_name == source && old->destination_name == destination)
        return;
    if (ctx.proc.getConnectionIndex (source, destination) >= 0)
    {
        if (ctx.toast) ctx.toast ("That modulation exists already");
        fillRow (r, r.slot);
        return;
    }

    const float amount = ctx.proc.getControlValue (slotControl (r.slot, "amount"));
    const float bipolar = ctx.proc.getControlValue (slotControl (r.slot, "bipolar"));
    ctx.proc.disconnectModulation (old->source_name, old->destination_name);

    if (ctx.proc.connectModulation (source, destination))
    {
        const int slot = ctx.proc.getConnectionIndex (source, destination);
        if (slot >= 0)
        {
            ctx.proc.setControlFromUi (slotControl (slot, "amount"), amount);
            ctx.proc.setControlFromUi (slotControl (slot, "bipolar"), bipolar);
        }
    }
    rebuild();
    if (ctx.onModulationsChanged) ctx.onModulationsChanged();
}

void ModMatrix::rebuild()
{
    const auto slots = activeSlots();
    const int pages = juce::jmax (1, ((int) slots.size() + rowsPerPage - 1) / rowsPerPage);
    page = juce::jlimit (0, pages - 1, page);
    shownCount = (int) slots.size();

    for (int i = 0; i < rowsPerPage; ++i)
    {
        auto& r = *rows[(size_t) i];
        const int index = page * rowsPerPage + i;
        const bool visible = index < (int) slots.size();
        for (auto* comp : std::initializer_list<juce::Component*> { &r.source, &r.destination, &r.amount, &r.bipolar, &r.remove })
            comp->setVisible (visible);
        if (visible)
            fillRow (r, slots[(size_t) index]);
        else
            r.slot = -1;
    }

    previousPage.setEnabled (page > 0);
    nextPage.setEnabled (page < pages - 1);
    previousPage.setVisible (pages > 1);
    nextPage.setVisible (pages > 1);
    repaint();
}

void ModMatrix::tick()
{
    // Preset loads and host state changes alter the bank behind our back
    if ((int) activeSlots().size() != shownCount)
    {
        rebuild();
        return;
    }
    for (auto& r : rows)
        if (r->slot >= 0 && ! r->amount.isMouseButtonDown())
            r->amount.setValue (ctx.proc.getControlValue (slotControl (r->slot, "amount")));
}

void ModMatrix::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (16);
    juce::ignoreUnused (header);
    area.removeFromTop (4);

    auto footer = area.removeFromBottom (32);
    addButton.setBounds (footer.removeFromLeft (88));
    nextPage.setBounds (footer.removeFromRight (32));
    footer.removeFromRight (4);
    previousPage.setBounds (footer.removeFromRight (32));
    area.removeFromBottom (8);

    const int rowHeight = juce::jmin (32, area.getHeight() / rowsPerPage);
    for (auto& row : rows)
    {
        auto r = area.removeFromTop (rowHeight).reduced (0, 2);
        row->remove.setBounds (r.removeFromRight (28));
        r.removeFromRight (4);
        row->bipolar.setBounds (r.removeFromRight (36));
        r.removeFromRight (6);
        row->amount.setBounds (r.removeFromRight (r.getWidth() / 4));
        r.removeFromRight (6);
        const int w = (r.getWidth() - 6) / 2;
        row->source.setBounds (r.removeFromLeft (w * 4 / 5));
        r.removeFromLeft (6);
        row->destination.setBounds (r);
    }
}

void ModMatrix::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    g.setFont (VoxWaveLookAndFeel::font (9.0f, true, 1.5f));
    g.setColour (t.textSecondary);

    if (! rows.empty() && rows[0]->source.isVisible())
    {
        auto& r = *rows[0];
        auto label = [&] (const juce::Component& c, const char* text)
        {
            g.drawText (text, c.getX(), 0, c.getWidth(), 16, juce::Justification::centred);
        };
        label (r.source, "SOURCE");
        label (r.destination, "DESTINATION");
        label (r.amount, "AMOUNT");
        label (r.bipolar, "BIPOLAR");
    }
    else
    {
        g.setFont (VoxWaveLookAndFeel::font (11.0f));
        g.drawText ("No modulations yet. Press + ADD.", getLocalBounds().withTrimmedBottom (40), juce::Justification::centred);
    }

    if (previousPage.isVisible())
    {
        g.setFont (VoxWaveLookAndFeel::font (10.0f, true));
        const int pages = juce::jmax (1, (shownCount + rowsPerPage - 1) / rowsPerPage);
        g.drawText (juce::String (page + 1) + " / " + juce::String (pages),
                    previousPage.getX() - 60, previousPage.getY(), 56, previousPage.getHeight(), juce::Justification::centredRight);
    }
}
}
