#include "ModMatrixPanel.h"

namespace flux::ui
{
namespace
{
    constexpr int rowHeight = 30;
}

juce::String ModMatrixPanel::sectionOf (int paramIndex)
{
    const auto& id = reg()[paramIndex].id;
    static const std::pair<const char*, const char*> prefixes[] = {
        { "osc_a_", "OSC A" }, { "osc_b_", "OSC B" }, { "osc_c_", "OSC C" }, { "sub_", "Sub" }, { "noise_", "Noise" },
        { "filter_a_", "Filter A" }, { "filter_b_", "Filter B" }, { "env_", "Envelopes" }, { "lfo_", "LFOs" },
        { "rnd_", "Random" }, { "macro_", "Macros" }, { "fx_", "Effects" } };
    for (const auto& [p, name] : prefixes)
        if (id.startsWith (p))
            return name;
    return "Voice / Master";
}

void ModMatrixPanel::showTargetMenu (juce::Component& targetComp, int current, std::function<void (int)> onChosen)
{
    juce::PopupMenu menu;
    juce::StringArray sections;
    std::map<juce::String, juce::PopupMenu> subs;
    const auto& R = reg();
    for (int i = 0; i < R.size(); ++i)
    {
        if (! R[i].modulatable)
            continue;
        const auto s = sectionOf (i);
        if (! sections.contains (s))
            sections.add (s);
        subs[s].addItem (1 + i, R[i].name, true, i == current);
    }
    for (const auto& s : sections)
        menu.addSubMenu (s, subs[s]);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (targetComp), [cb = std::move (onChosen)] (int r)
    {
        if (r > 0) cb (r - 1);
    });
}

//==============================================================================
ModMatrixPanel::Row::Row (ModMatrixPanel& o, int i) : owner (o), index (i)
{
    source.addItemList (modSourceNames(), 1);
    source.onChange = [this]
    {
        const int s = source.getSelectedItemIndex();
        if (s >= 0 && s != routing.source)
            owner.edit (index, [s] (ModRouting& r) { r.source = s; });
    };

    target.onClick = [this]
    {
        showTargetMenu (target, routing.target, [this] (int t)
        {
            owner.edit (index, [t] (ModRouting& r) { r.target = t; });
        });
    };

    amount.setSliderStyle (juce::Slider::LinearBar);
    amount.setRange (-100.0, 100.0, 0.1);
    amount.setTextValueSuffix (" %");
    amount.setDoubleClickReturnValue (true, 0.0);
    amount.setPopupMenuEnabled (false);
    amount.onValueChange = [this]
    {
        const float v = (float) amount.getValue() / 100.0f;
        if (std::abs (v - routing.amount) > 1.0e-5f)
            owner.edit (index, [v] (ModRouting& r) { r.amount = v; });
    };

    polarity.setTooltip ("Unipolar: adds 0..amount.  Bipolar: swings -amount..+amount around the knob value.");
    polarity.onClick = [this] { owner.edit (index, [] (ModRouting& r) { r.bipolar = ! r.bipolar; }); };

    remove.setTooltip ("Delete this routing");
    remove.onClick = [this]
    {
        auto& m = owner.ctx.proc.modMatrix;
        juce::MessageManager::callAsync ([&m, i = index] { if (i < (int) m.getRoutings().size()) m.remove (i); });
    };

    for (auto* c : std::initializer_list<juce::Component*> { &source, &target, &amount, &polarity, &remove })
        addAndMakeVisible (c);
}

void ModMatrixPanel::Row::refresh (const ModRouting& r)
{
    routing = r;
    source.setSelectedItemIndex (r.source, juce::dontSendNotification);
    const auto& R = reg();
    target.setText (r.target >= 0 && r.target < R.size() ? R[r.target].name : juce::String ("(choose target)"));
    amount.setValue (r.amount * 100.0, juce::dontSendNotification);
    amount.setColour (juce::Slider::trackColourId, modSourceColour (r.source).withAlpha (0.55f));
    polarity.setText (r.bipolar ? "BI" : "UNI");
    repaint();
}

void ModMatrixPanel::Row::resized()
{
    auto r = getLocalBounds().reduced (6, 4);
    remove.setBounds (r.removeFromRight (26));
    r.removeFromRight (6);
    polarity.setBounds (r.removeFromRight (40));
    r.removeFromRight (8);
    source.setBounds (r.removeFromLeft (130));
    r.removeFromLeft (24);   // arrow
    target.setBounds (r.removeFromLeft (juce::jmin (260, r.getWidth() / 2)));
    r.removeFromLeft (10);
    amount.setBounds (r);
}

void ModMatrixPanel::Row::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto b = getLocalBounds().toFloat().reduced (1.0f, 1.0f);
    g.setColour (highlighted ? t.accent.withAlpha (0.16f) : t.knobBody.withMultipliedAlpha (0.5f));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (modSourceColour (routing.source));
    g.fillRoundedRectangle (b.withWidth (3.0f), 1.5f);

    g.setColour (t.textSecondary);
    g.setFont (Font::font (13.0f, true));
    g.drawText (juce::CharPointer_UTF8 ("\xe2\x86\x92"), juce::Rectangle<int> (6 + 130, 0, 24, getHeight()), juce::Justification::centred);
}

//==============================================================================
ModMatrixPanel::ModMatrixPanel (EditorContext& c) : GlassPanel ("MODULATION MATRIX"), ctx (c)
{
    for (int s = 0; s < numModSources; ++s)
    {
        auto* chip = chips.add (new ModSourceChip (s));
        chip->setTooltip ("Click: add a routing from " + modSourceNames()[s] + ".  Drag onto a knob on the SYNTH page to modulate it.");
        chip->onClick = [this, s]
        {
            ctx.proc.modMatrix.add (s, -1, 0.5f, defaultBipolar (s));
            juce::Component::SafePointer<ModMatrixPanel> sp (this);   // named first: MSVC rejects it in a nested init-capture
            juce::MessageManager::callAsync ([sp]
            {
                if (sp != nullptr)
                {
                    sp->update();
                    sp->viewport.setViewPosition (0, juce::jmax (0, sp->rowHolder.getHeight() - sp->viewport.getHeight()));
                }
            });
        };
        addAndMakeVisible (chip);
    }

    addButton.setTooltip ("Add a routing (Envelope 2 to nothing yet)");
    addButton.onClick = [this] { ctx.proc.modMatrix.add (srcEnv2, -1, 0.5f, false); update(); };
    clearButton.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Clear modulation",
                                            "Remove all modulation routings?", "Remove", "Cancel", this,
                                            juce::ModalCallbackFunction::create ([this] (int r) { if (r == 1) ctx.proc.modMatrix.clear(); }));
    };
    addAndMakeVisible (addButton);
    addAndMakeVisible (clearButton);

    viewport.setViewedComponent (&rowHolder, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);
    rebuild();
}

void ModMatrixPanel::resized()
{
    auto header = getHeaderArea();
    clearButton.setBounds (header.removeFromRight (78).reduced (2, 3));
    addButton.setBounds (header.removeFromRight (64).reduced (2, 3));

    auto content = getContentArea();
    // chips: wrap in rows
    auto chipArea = content.removeFromTop (54);
    const int perRow = (numModSources + 1) / 2;
    const int w = chipArea.getWidth() / perRow;
    for (int i = 0; i < chips.size(); ++i)
        chips[i]->setBounds (chipArea.getX() + (i % perRow) * w, chipArea.getY() + (i / perRow) * 26, w - 4, 22);
    content.removeFromTop (8);
    viewport.setBounds (content);
    rowHolder.setSize (content.getWidth() - 10, juce::jmax (content.getHeight(), rows.size() * rowHeight));
    for (int i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, i * rowHeight, rowHolder.getWidth(), rowHeight);
}

void ModMatrixPanel::paintOverChildren (juce::Graphics& g)
{
    if (! rows.isEmpty())
        return;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    g.setColour (t.textSecondary);
    g.setFont (Font::font (12.0f));
    g.drawFittedText ("No modulation yet.\nDrag a source (ENV, LFO, RND, MIDI, macro) onto any knob, or click a source above.",
                      viewport.getBounds(), juce::Justification::centred, 3);
}

void ModMatrixPanel::edit (int index, const std::function<void (ModRouting&)>& change)
{
    auto& m = ctx.proc.modMatrix;
    if (index < 0 || index >= (int) m.getRoutings().size())
        return;
    auto r = m.getRoutings()[(size_t) index];
    change (r);
    shown[(size_t) index] = r;   // prevents a rebuild while the user drags
    m.set (index, r);
    rows[index]->refresh (r);
}

void ModMatrixPanel::rebuild()
{
    shown = ctx.proc.modMatrix.getRoutings();
    rows.clear();
    for (int i = 0; i < (int) shown.size(); ++i)
    {
        auto* row = rows.add (new Row (*this, i));
        row->refresh (shown[(size_t) i]);
        row->highlighted = shown[(size_t) i].target == highlight && highlight >= 0;
        rowHolder.addAndMakeVisible (row);
    }
    resized();
    repaint();
}

void ModMatrixPanel::update()
{
    const auto& now = ctx.proc.modMatrix.getRoutings();
    if (now.size() != shown.size())
    {
        rebuild();
        return;
    }
    for (size_t i = 0; i < now.size(); ++i)
    {
        if (! (now[i] == shown[i]))
        {
            if (now[i].source != shown[i].source || now[i].target != shown[i].target)
            {
                rebuild();
                return;
            }
            shown[i] = now[i];
            rows[(int) i]->refresh (now[i]);
        }
    }
}

void ModMatrixPanel::highlightTarget (int paramIndex)
{
    highlight = paramIndex;
    update();
    int first = -1;
    for (int i = 0; i < rows.size(); ++i)
    {
        rows[i]->highlighted = shown[(size_t) i].target == paramIndex;
        rows[i]->repaint();
        if (rows[i]->highlighted && first < 0)
            first = i;
    }
    if (first >= 0)
        viewport.setViewPosition (0, first * rowHeight);
}
}
