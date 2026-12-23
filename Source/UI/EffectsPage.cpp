#include "EffectsPage.h"
#include "synth_parameters.h"
#include "utils.h"
#include <complex>

namespace flux::ui
{
namespace
{
    struct KnobDef { const char* control; const char* title; };
    struct EffectDef
    {
        const char* title;
        const char* prefix;
        std::vector<KnobDef> knobs;
        std::vector<const char*> choices;
        const char* syncControl;     // rate follows <prefix>_sync: frequency <-> tempo
        int displayKind;             // 0 none, 1 EQ, 2 filter, 3 distortion
    };

    /** Engine order of the effects (vital::constants::Effect). */
    const std::vector<EffectDef>& definitions()
    {
        static const std::vector<EffectDef> defs {
            { "Chorus", "chorus", { { "chorus_frequency", "Rate" }, { "chorus_mod_depth", "Depth" }, { "chorus_delay_1", "Delay 1" },
                                    { "chorus_delay_2", "Delay 2" }, { "chorus_feedback", "Feedback" }, { "chorus_cutoff", "Filter" },
                                    { "chorus_spread", "Spread" }, { "chorus_dry_wet", "Mix" } },
              { "chorus_voices", "chorus_sync" }, "chorus_sync", 0 },
            { "Compressor", "compressor", { { "compressor_attack", "Attack" }, { "compressor_release", "Release" },
                                            { "compressor_low_gain", "Low" }, { "compressor_band_gain", "Mid" },
                                            { "compressor_high_gain", "High" }, { "compressor_mix", "Mix" } },
              { "compressor_enabled_bands" }, nullptr, 0 },
            { "Delay", "delay", { { "delay_frequency", "Time" }, { "delay_aux_frequency", "Time 2" }, { "delay_feedback", "Feedback" },
                                  { "delay_filter_cutoff", "Filter" }, { "delay_filter_spread", "Spread" }, { "delay_dry_wet", "Mix" } },
              { "delay_style", "delay_sync" }, "delay_sync", 0 },
            { "Distortion", "distortion", { { "distortion_drive", "Drive" }, { "distortion_mix", "Mix" }, { "distortion_filter_cutoff", "Filter" },
                                            { "distortion_filter_resonance", "Reso" }, { "distortion_filter_blend", "Blend" } },
              { "distortion_type", "distortion_filter_order" }, nullptr, 3 },
            { "EQ", "eq", { { "eq_low_cutoff", "Low Freq" }, { "eq_low_gain", "Low" }, { "eq_band_cutoff", "Mid Freq" },
                            { "eq_band_gain", "Mid" }, { "eq_band_resonance", "Mid Q" }, { "eq_high_cutoff", "High Freq" },
                            { "eq_high_gain", "High" } },
              { "eq_low_mode", "eq_band_mode", "eq_high_mode" }, nullptr, 1 },
            { "Filter", "filter_fx", { { "filter_fx_cutoff", "Cutoff" }, { "filter_fx_resonance", "Reso" }, { "filter_fx_drive", "Drive" },
                                       { "filter_fx_blend", "Blend" }, { "filter_fx_keytrack", "Key" }, { "filter_fx_mix", "Mix" } },
              { "filter_fx_model", "filter_fx_style" }, nullptr, 2 },
            { "Flanger", "flanger", { { "flanger_frequency", "Rate" }, { "flanger_mod_depth", "Depth" }, { "flanger_center", "Center" },
                                      { "flanger_feedback", "Feedback" }, { "flanger_phase_offset", "Offset" }, { "flanger_dry_wet", "Mix" } },
              { "flanger_sync" }, "flanger_sync", 0 },
            { "Phaser", "phaser", { { "phaser_frequency", "Rate" }, { "phaser_mod_depth", "Depth" }, { "phaser_center", "Center" },
                                    { "phaser_feedback", "Feedback" }, { "phaser_blend", "Blend" }, { "phaser_phase_offset", "Offset" },
                                    { "phaser_dry_wet", "Mix" } },
              { "phaser_sync" }, "phaser_sync", 0 },
            { "Reverb", "reverb", { { "reverb_size", "Size" }, { "reverb_decay_time", "Decay" }, { "reverb_delay", "Pre-Delay" },
                                    { "reverb_pre_low_cutoff", "Low Cut" }, { "reverb_pre_high_cutoff", "High Cut" },
                                    { "reverb_high_shelf_gain", "Damping" }, { "reverb_chorus_amount", "Chorus" }, { "reverb_dry_wet", "Mix" } },
              {}, nullptr, 0 },
        };
        return defs;
    }

    constexpr int rowHeight = 38, rowGap = 4, bigKnob = 80;
    std::string slotControl (int slot, const char* field) { return "modulation_" + std::to_string (slot + 1) + "_" + field; }
}

//==============================================================================
struct EffectsPage::Effect
{
    const EffectDef* def = nullptr;
    std::unique_ptr<Toggle> power;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Choice> choices;
};

/** Curve for EQ / filter, transfer curve for distortion. */
class EffectsPage::Display final : public juce::Component
{
public:
    explicit Display (UiContext& c) : ctx (c) { setInterceptsMouseClicks (false, false); }
    void setKind (int k) { kind = k; repaint(); }

    void tick()
    {
        static const char* controls[] { "eq_low_cutoff", "eq_low_gain", "eq_band_cutoff", "eq_band_gain", "eq_band_resonance",
                                        "eq_high_cutoff", "eq_high_gain", "filter_fx_cutoff", "filter_fx_resonance", "filter_fx_blend",
                                        "distortion_drive", "distortion_type" };
        bool changed = false;
        for (int i = 0; i < 12; ++i)
        {
            const float v = ctx.proc.getControlValue (controls[i]);
            if (std::abs (v - values[(size_t) i]) > 0.001f)
            {
                values[(size_t) i] = v;
                changed = true;
            }
        }
        if (changed && kind > 0)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        if (kind == 0)
            return;
        const auto& t = LookAndFeel::theme (*this);
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (t.knobBody);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (r, 8.0f, 1.0f);
        const auto plot = r.reduced (12.0f, 10.0f);

        Path p;
        constexpr int n = 96;
        auto noteHz = [] (float note) { return 440.0f * std::pow (2.0f, (note - 69.0f) / 12.0f); };

        if (kind == 3)
        {
            // Transfer curve: input -1..1 -> output; drive in dB
            const float drive = std::pow (10.0f, values[10] / 20.0f);
            g.setColour (t.textSecondary.withAlpha (0.25f));
            g.drawLine (plot.getX(), plot.getCentreY(), plot.getRight(), plot.getCentreY());
            g.drawLine (plot.getCentreX(), plot.getY(), plot.getCentreX(), plot.getBottom());
            const int type = roundToInt (values[11]);
            for (int i = 0; i <= n; ++i)
            {
                const float x = -1.0f + 2.0f * (float) i / n;
                const float in = x * drive;
                float y;
                switch (type)
                {
                    case 1: y = in / std::sqrt (1.0f + in * in); break;                              // soft clip
                    case 2: y = jlimit (-1.0f, 1.0f, in); break;                                      // hard clip
                    case 3: y = std::sin (in); break;                                                 // linear fold
                    case 4: y = std::sin (in * MathConstants<float>::halfPi); break;                  // sine fold
                    case 5: y = std::round (in * 4.0f) / 4.0f; y = jlimit (-1.0f, 1.0f, y); break;    // bit crush
                    case 6: y = std::round (in * 8.0f) / 8.0f; y = jlimit (-1.0f, 1.0f, y); break;    // down sample (approx.)
                    default: y = std::tanh (in); break;
                }
                const float px = plot.getX() + plot.getWidth() * (float) i / n;
                const float py = plot.getCentreY() - y * plot.getHeight() * 0.45f;
                if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
            }
        }
        else
        {
            g.setColour (t.textSecondary.withAlpha (0.25f));
            g.drawHorizontalLine (roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());
            for (int i = 0; i <= n; ++i)
            {
                const float f = 20.0f * std::pow (1000.0f, (float) i / n);
                float db = 0.0f;
                if (kind == 1)
                {
                    auto bell = [f] (float fc, float gain, float q)
                    {
                        const float x = std::log2 (f / fc) * q;
                        return gain * std::exp (-x * x);
                    };
                    auto shelf = [f] (float fc, float gain, bool low)
                    {
                        const float x = std::log2 (f / fc) * 2.0f;
                        const float s = 1.0f / (1.0f + std::exp (low ? x * 2.0f : -x * 2.0f));
                        return gain * s;
                    };
                    db = shelf (noteHz (values[0]), values[1], true) + bell (noteHz (values[2]), values[3], 1.0f + values[4] * 3.0f)
                         + shelf (noteHz (values[5]), values[6], false);
                }
                else
                {
                    const float fc = noteHz (values[7]);
                    const float q = 0.5f + values[8] * values[8] * 12.0f;
                    const float b = values[9];
                    const std::complex<float> s (0.0f, f / fc);
                    const auto d = s * s + s / q + 1.0f;
                    const auto lp = 1.0f / d, bp = (s / q) / d, hp = (s * s) / d;
                    const auto h = b <= 1.0f ? lp * (1.0f - b) + bp * b : bp * (2.0f - b) + hp * (b - 1.0f);
                    db = 20.0f * std::log10 (std::abs (h) + 1.0e-6f);
                }
                db = jlimit (-30.0f, 24.0f, db);
                const float px = plot.getX() + plot.getWidth() * (float) i / n;
                const float py = plot.getCentreY() - db / 30.0f * plot.getHeight() * 0.5f;
                if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
            }
            Path fill (p);
            fill.lineTo (plot.getRight(), plot.getCentreY());
            fill.lineTo (plot.getX(), plot.getCentreY());
            fill.closeSubPath();
            g.setColour (t.accent.withAlpha (0.15f));
            g.fillPath (fill);
        }
        g.setColour (t.accent);
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }

private:
    UiContext& ctx;
    int kind = 0;
    std::array<float, 12> values {};
};

//==============================================================================
EffectsPage::EffectsPage (UiContext& c) : ctx (c), display (std::make_unique<Display> (c))
{
    for (const auto& d : definitions())
    {
        auto e = std::make_unique<Effect>();
        e->def = &d;
        e->power = std::make_unique<Toggle> (ctx, std::string (d.prefix) + "_on", "ON");
        e->power->setTooltip ("Switches " + juce::String (d.title) + " on or off");
        addAndMakeVisible (*e->power);
        for (const auto& k : d.knobs)
            addChildComponent (e->knobs.add (new Knob (ctx, k.control, k.title)));
        for (auto* ch : d.choices)
            addChildComponent (e->choices.add (new Choice (ctx, ch)));
        effects.push_back (std::move (e));
    }
    addAndMakeVisible (*display);

    const std::pair<juce::String, juce::String> sources[] {
        { "env_1", "ENV 1" }, { "env_2", "ENV 2" }, { "env_3", "ENV 3" }, { "lfo_1", "LFO 1" }, { "lfo_2", "LFO 2" },
        { "lfo_3", "LFO 3" }, { "lfo_4", "LFO 4" }, { "macro_control_1", "Macro 1" }, { "macro_control_2", "Macro 2" },
        { "macro_control_3", "Macro 3" }, { "macro_control_4", "Macro 4" }, { "random_1", "Random 1" }, { "velocity", "Velocity" },
        { "mod_wheel", "Mod Wheel" } };
    for (const auto& [source, label] : sources)
        addAndMakeVisible (chips.add (new SourceChip (ctx, source, label)));

    order = readOrder();
    select (0);
}

EffectsPage::~EffectsPage() = default;

std::array<int, vital::constants::kNumEffects> EffectsPage::readOrder() const
{
    std::array<int, vital::constants::kNumEffects> o {};
    vital::utils::decodeFloatToOrder (o.data(), ctx.proc.getControlValue ("effect_chain_order"), vital::constants::kNumEffects);
    return o;
}

void EffectsPage::writeOrder (const std::array<int, vital::constants::kNumEffects>& o)
{
    auto copy = o;
    const float code = vital::utils::encodeOrderToFloat (copy.data(), vital::constants::kNumEffects);
    ctx.proc.beginChangeGesture ("effect_chain_order");
    ctx.proc.setControlFromUi ("effect_chain_order", code);
    ctx.proc.endChangeGesture ("effect_chain_order");
    shownOrderCode = code;
}

void EffectsPage::select (int effect)
{
    selected = juce::jlimit (0, (int) effects.size() - 1, effect);
    for (int i = 0; i < (int) effects.size(); ++i)
    {
        auto& e = *effects[(size_t) i];
        const bool show = i == selected;
        for (auto* k : e.knobs)    k->setVisible (show);
        for (auto* ch : e.choices) ch->setVisible (show);
    }
    display->setKind (effects[(size_t) selected]->def->displayKind);
    resized();
    repaint();
}

void EffectsPage::updateRates()
{
    for (auto& e : effects)
        if (e->def->syncControl != nullptr && e->knobs.size() > 0)
        {
            const bool tempo = juce::roundToInt (ctx.proc.getControlValue (e->def->syncControl)) != 0;
            const std::string prefix = e->def->prefix;
            e->knobs[0]->setControl (tempo ? prefix + "_tempo" : prefix + "_frequency");
            if (prefix == "delay" && e->knobs.size() > 1)
            {
                const bool auxTempo = juce::roundToInt (ctx.proc.getControlValue ("delay_aux_sync")) != 0;
                e->knobs[1]->setControl (auxTempo ? "delay_aux_tempo" : "delay_aux_frequency");
            }
        }
}

void EffectsPage::tick()
{
    updateRates();
    display->tick();
    const float code = ctx.proc.getControlValue ("effect_chain_order");
    if (std::abs (code - shownOrderCode) > 1.0e-6f && dragEffect < 0)
    {
        shownOrderCode = code;
        order = readOrder();
        layoutRows();
        repaint (chainArea);
    }
    for (auto& e : effects)
    {
        const bool on = ctx.proc.getControlValue (std::string (e->def->prefix) + "_on") >= 0.5f;
        const float alpha = on ? 1.0f : 0.4f;
        if (e.get() == effects[(size_t) selected].get())
        {
            for (auto* k : e->knobs) if (! juce::approximatelyEqual (k->getAlpha(), alpha)) k->setAlpha (alpha);
            for (auto* ch : e->choices) if (! juce::approximatelyEqual (ch->getAlpha(), alpha)) ch->setAlpha (alpha);
        }
    }
}

juce::Rectangle<int> EffectsPage::rowBounds (int position) const
{
    return { chainArea.getX() + 12, chainArea.getY() + 44 + position * (rowHeight + rowGap), chainArea.getWidth() - 24, rowHeight };
}

void EffectsPage::layoutRows()
{
    for (int pos = 0; pos < (int) order.size(); ++pos)
    {
        const int effect = order[(size_t) pos];
        if (effect < 0 || effect >= (int) effects.size())
            continue;
        auto r = rowBounds (pos);
        if (effect == dragEffect)
            r.setY (dragY);
        effects[(size_t) effect]->power->setBounds (r.removeFromRight (52).reduced (6, 6));
    }
}

void EffectsPage::resized()
{
    const int sourcesHeight = 48;
    sourceArea = getLocalBounds().removeFromBottom (sourcesHeight);
    auto main = getLocalBounds().withTrimmedBottom (sourcesHeight + 16);
    chainArea = main.removeFromLeft (320);
    main.removeFromLeft (16);
    detailArea = main;

    layoutRows();

    auto& e = *effects[(size_t) selected];
    auto header = detailArea.reduced (16, 12).removeFromTop (28);
    header.removeFromLeft (180);   // title
    for (int i = e.choices.size() - 1; i >= 0; --i)
    {
        e.choices[i]->setBounds (header.removeFromRight (juce::jmin (150, header.getWidth() / 3)));
        header.removeFromRight (8);
    }

    auto body = detailArea.reduced (16, 0).withTrimmedTop (52).withTrimmedBottom (12);
    if (e.def->displayKind > 0)
    {
        display->setBounds (body.removeFromTop (150));
        body.removeFromTop (12);
    }
    else
    {
        display->setBounds ({});
    }

    const int n = e.knobs.size();
    const int perRow = n > 5 ? (n + 1) / 2 : n;
    const int rows = (n + perRow - 1) / juce::jmax (1, perRow);
    const int rowH = bigKnob + Knob::labelHeight + 16;
    auto knobs = body.withSizeKeepingCentre (body.getWidth(), juce::jmin (body.getHeight(), rows * rowH));
    for (int row = 0; row < rows; ++row)
    {
        auto line = knobs.removeFromTop (rowH);
        const int first = row * perRow, count = juce::jmin (perRow, n - first);
        const float step = (float) line.getWidth() / (float) perRow;
        const float x0 = (float) line.getX() + step * 0.5f + (float) (perRow - count) * step * 0.5f;
        for (int i = 0; i < count; ++i)
            e.knobs[first + i]->place ({ juce::roundToInt (x0 + step * (float) i), line.getY() }, bigKnob);
    }

    const int chipW = (sourceArea.getWidth() - 24 - (chips.size() - 1) * 6) / juce::jmax (1, chips.size());
    for (int i = 0; i < chips.size(); ++i)
        chips[i]->setBounds (sourceArea.getX() + 12 + i * (chipW + 6), sourceArea.getY() + 11, chipW, 26);
}

std::vector<juce::Rectangle<float>> EffectsPage::panels() const
{
    return { chainArea.translated (getX(), getY()).toFloat(), detailArea.translated (getX(), getY()).toFloat(),
             sourceArea.translated (getX(), getY()).toFloat() };
}

void EffectsPage::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    drawPanelTitle (g, t, "EFFECT CHAIN", chainArea.reduced (16, 12).removeFromTop (20));
    g.setFont (LookAndFeel::font (9.0f));
    g.setColour (t.textSecondary);
    g.drawText ("signal flows top to bottom, drag to reorder", chainArea.reduced (16, 12).removeFromTop (20).withTrimmedLeft (110),
                Justification::centredRight);

    for (int pos = 0; pos < (int) order.size(); ++pos)
    {
        const int effect = order[(size_t) pos];
        if (effect < 0 || effect >= (int) effects.size())
            continue;
        auto r = rowBounds (pos).toFloat();
        if (effect == dragEffect)
            r.setY ((float) dragY);
        const bool on = ctx.proc.getControlValue (std::string (effects[(size_t) effect]->def->prefix) + "_on") >= 0.5f;
        const bool isSelected = effect == selected;

        g.setColour (isSelected ? t.accent.withAlpha (0.16f) : t.knobBody);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (isSelected ? t.accent.withAlpha (0.8f) : t.panelBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, isSelected ? 1.5f : 1.0f);

        g.setColour (t.textSecondary);
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 2; ++j)
                g.fillEllipse (r.getX() + 12.0f + (float) j * 5.0f, r.getCentreY() - 6.0f + (float) i * 5.0f, 2.5f, 2.5f);

        g.setColour (t.textSecondary);
        g.setFont (LookAndFeel::font (10.0f, true));
        g.drawText (String (pos + 1), r.withX (r.getX() + 28.0f).withWidth (18.0f), Justification::centredLeft);
        g.setColour (on ? t.textPrimary : t.textInactive.withMultipliedAlpha (2.5f));
        g.setFont (LookAndFeel::font (12.0f, true, 1.5f));
        g.drawText (String (effects[(size_t) effect]->def->title).toUpperCase(), r.withTrimmedLeft (50.0f).withTrimmedRight (60.0f),
                    Justification::centredLeft);
    }

    auto& e = *effects[(size_t) selected];
    g.setColour (t.textPrimary);
    g.setFont (LookAndFeel::font (14.0f, true, 2.0f));
    g.drawText (String (e.def->title).toUpperCase(), detailArea.reduced (16, 12).removeFromTop (28), Justification::centredLeft);
    if (ctx.proc.getControlValue (std::string (e.def->prefix) + "_on") < 0.5f)
    {
        g.setFont (LookAndFeel::font (10.0f));
        g.setColour (t.textSecondary);
        g.drawText ("off  -  switch it on in the chain", detailArea.reduced (16, 12).removeFromTop (28).withTrimmedLeft (150),
                    Justification::centredLeft);
    }
    drawPanelTitle (g, t, "SOURCES", sourceArea.withWidth (0));
}

void EffectsPage::mouseDown (const juce::MouseEvent& e)
{
    for (int pos = 0; pos < (int) order.size(); ++pos)
        if (rowBounds (pos).contains (e.getPosition()))
        {
            const int effect = order[(size_t) pos];
            select (effect);
            dragEffect = effect;
            dragOffset = e.getPosition().y - rowBounds (pos).getY();
            dragY = rowBounds (pos).getY();
            return;
        }
}

void EffectsPage::mouseDrag (const juce::MouseEvent& e)
{
    if (dragEffect < 0 || e.getDistanceFromDragStart() < 4)
        return;
    dragY = juce::jlimit (rowBounds (0).getY(), rowBounds ((int) order.size() - 1).getY(), e.getPosition().y - dragOffset);
    const int target = juce::jlimit (0, (int) order.size() - 1, (dragY - rowBounds (0).getY() + (rowHeight + rowGap) / 2) / (rowHeight + rowGap));
    const auto current = std::find (order.begin(), order.end(), dragEffect) - order.begin();
    if (target != (int) current)
    {
        // move the dragged effect, the rest keep their relative order
        std::vector<int> list (order.begin(), order.end());
        list.erase (list.begin() + current);
        list.insert (list.begin() + target, dragEffect);
        std::copy (list.begin(), list.end(), order.begin());
    }
    layoutRows();
    repaint (chainArea);
}

void EffectsPage::mouseUp (const juce::MouseEvent&)
{
    if (dragEffect >= 0)
    {
        if (order != readOrder())
            writeOrder (order);
        dragEffect = -1;
        layoutRows();
        repaint (chainArea);
    }
}

//==============================================================================
class MatrixPage::Row final : public juce::Component
{
public:
    Row (MatrixPage& p) : page (p)
    {
        source.onClick = [this] { showSourceMenu(); };
        destination.onClick = [this] { showDestinationMenu(); };
        bipolar.setClickingTogglesState (false);
        bypass.setClickingTogglesState (false);
        bipolar.setTooltip ("Bipolar: the source swings the destination both ways around its setting");
        bypass.setTooltip ("Bypass: keeps the routing but switches it off");
        remove.setTooltip ("Remove this modulation");
        bipolar.onClick = [this] { page.ctx.setSlotFlag (info.slot, "bipolar", ! page.ctx.isBipolar (info.slot)); };
        bypass.onClick = [this]
        {
            const bool on = page.ctx.proc.getControlValue (slotControl (info.slot, "bypass")) < 0.5f;
            page.ctx.setSlotFlag (info.slot, "bypass", on);
        };
        remove.onClick = [this] { auto i = info; juce::MessageManager::callAsync ([&c = page.ctx, i] { c.disconnect (i.source, i.destination); }); };
        for (auto* c : std::initializer_list<juce::Component*> { &source, &destination, &bipolar, &bypass, &remove })
            addAndMakeVisible (c);
        setRepaintsOnMouseActivity (false);
    }

    void set (const ModInfo& m)
    {
        info = m;
        source.setButtonText (sourceName (m.source) + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe")));
        destination.setButtonText (prettyName (m.destination) + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe")));
        update();
    }

    void update()
    {
        bipolar.setToggleState (page.ctx.isBipolar (info.slot), juce::dontSendNotification);
        bypass.setToggleState (page.ctx.proc.getControlValue (slotControl (info.slot, "bypass")) >= 0.5f, juce::dontSendNotification);
        const float a = page.ctx.amountOf (info.slot);
        if (std::abs (a - amount) > 0.0005f)
        {
            amount = a;
            repaint (amountArea);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8, 6);
        remove.setBounds (r.removeFromRight (32));
        r.removeFromRight (8);
        bypass.setBounds (r.removeFromRight (72));
        r.removeFromRight (6);
        bipolar.setBounds (r.removeFromRight (80));
        r.removeFromRight (12);
        amountArea = r.removeFromRight (r.getWidth() / 3);
        r.removeFromRight (12);
        source.setBounds (r.removeFromLeft (r.getWidth() * 2 / 5));
        r.removeFromLeft (8);
        destination.setBounds (r);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = LookAndFeel::theme (*this);
        g.setColour (t.knobBody);
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f, 2.0f), 8.0f);

        auto r = amountArea.toFloat().reduced (0.0f, 9.0f);
        g.setColour (t.knobArcBg);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        const float centre = r.getCentreX();
        const float x = centre + amount * r.getWidth() * 0.5f;
        g.setColour (t.accent);
        g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (centre, x), r.getY(), juce::jmax (centre, x), r.getBottom()),
                                r.getHeight() * 0.5f);
        g.setColour (t.textPrimary);
        g.setFont (LookAndFeel::font (11.0f, true));
        g.drawText ((amount > 0.0f ? "+" : "") + juce::String (juce::roundToInt (amount * 100.0f)) + " %", amountArea, juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! amountArea.contains (e.getPosition()))
            return;
        dragStart = amount;
        page.ctx.undo.beginNewTransaction ("Modulation amount");
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! amountArea.contains (e.getMouseDownPosition()))
            return;
        const float scale = e.mods.isShiftDown() ? 0.25f : 1.0f;
        const float v = juce::jlimit (-1.0f, 1.0f, dragStart + scale * 2.0f * (float) e.getDistanceFromDragStartX() / (float) juce::jmax (1, amountArea.getWidth()));
        page.ctx.setAmount (info.source, info.destination, v);
        update();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (amountArea.contains (e.getPosition()))
        {
            page.ctx.undo.beginNewTransaction ("Modulation amount");
            page.ctx.setAmount (info.source, info.destination, 0.0f);
            update();
        }
    }

private:
    void replace (const std::string& newSource, const std::string& newDestination)
    {
        if (newSource == info.source && newDestination == info.destination)
            return;
        if (page.ctx.isConnected (newSource, newDestination))
        {
            if (page.ctx.toast) page.ctx.toast ("That modulation exists already");
            return;
        }
        const auto old = info;
        const float a = page.ctx.amountOf (old.slot);
        const bool b = page.ctx.isBipolar (old.slot);
        auto& c = page.ctx;
        juce::MessageManager::callAsync ([&c, old, newSource, newDestination, a, b]
        {
            c.undo.beginNewTransaction ("Change modulation");
            c.disconnect (old.source, old.destination);
            c.connect (newSource, newDestination, a, b);
        });
    }

    void showSourceMenu()
    {
        juce::PopupMenu menu;
        std::map<juce::String, juce::PopupMenu> groups;
        const auto names = page.ctx.proc.getModulationSourceNames();
        for (int i = 0; i < (int) names.size(); ++i)
        {
            const auto& s = names[(size_t) i];
            const juce::String group = s.rfind ("env_", 0) == 0 ? "Envelopes" : s.rfind ("lfo_", 0) == 0 ? "LFOs"
                                     : s.rfind ("macro", 0) == 0 ? "Macros" : s.rfind ("random", 0) == 0 ? "Random" : "Voice";
            groups[group].addItem (i + 1, sourceName (s), true, s == info.source);
        }
        for (auto* g : { "Envelopes", "LFOs", "Macros", "Random", "Voice" })
            if (groups.count (g))
                menu.addSubMenu (g, groups[g]);
        juce::Component::SafePointer<Row> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&source), [safe, names] (int r)
        {
            if (safe != nullptr && r > 0)
                safe->replace (names[(size_t) r - 1], safe->info.destination);
        });
    }

    void showDestinationMenu()
    {
        auto ids = std::make_shared<std::vector<std::string>>();
        auto menu = page.destinationMenu (1, *ids);
        juce::Component::SafePointer<Row> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&destination), [safe, ids] (int r)
        {
            if (safe != nullptr && r > 0 && r <= (int) ids->size())
                safe->replace (safe->info.source, (*ids)[(size_t) r - 1]);
        });
    }

    MatrixPage& page;
    ModInfo info;
    juce::TextButton source, destination, bipolar { "BIPOLAR" }, bypass { "BYPASS" }, remove { juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) };
    juce::Rectangle<int> amountArea;
    float amount = 0.0f, dragStart = 0.0f;
};

MatrixPage::MatrixPage (UiContext& c) : ctx (c)
{
    viewport.setViewedComponent (&rowsHolder, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    addButton.setTooltip ("Add a modulation. Quicker: drag a source (ENV or LFO number, macro, chip) onto a knob.");
    addButton.onClick = [this] { addModulation(); };
    undoButton.setTooltip ("Undo the last modulation change");
    redoButton.setTooltip ("Redo");
    undoButton.onClick = [this] { ctx.undo.undo(); };
    redoButton.onClick = [this] { ctx.undo.redo(); };
    for (auto* b : { &addButton, &undoButton, &redoButton })
        addAndMakeVisible (b);
    rebuild();
}

MatrixPage::~MatrixPage() = default;

juce::PopupMenu MatrixPage::destinationMenu (int idOffset, std::vector<std::string>& ids) const
{
    struct Group { const char* title; std::vector<const char*> prefixes; };
    static const std::vector<Group> groups {
        { "Osc 1", { "osc_1_" } }, { "Osc 2", { "osc_2_" } }, { "Osc 3", { "osc_3_" } }, { "Noise", { "sample_" } },
        { "Filter 1", { "filter_1_" } }, { "Filter 2", { "filter_2_" } }, { "Envelopes", { "env_" } }, { "LFOs", { "lfo_" } },
        { "Random", { "random_" } }, { "Chorus", { "chorus_" } }, { "Compressor", { "compressor_" } }, { "Delay", { "delay_" } },
        { "Distortion", { "distortion_" } }, { "EQ", { "eq_" } }, { "FX Filter", { "filter_fx_" } }, { "Flanger", { "flanger_" } },
        { "Phaser", { "phaser_" } }, { "Reverb", { "reverb_" } }, { "Macros", { "macro_" } },
    };
    std::vector<std::string> names;
    for (const auto& d : ctx.proc.getModulationDestinationNames())
        if (vital::Parameters::isParameter (d))
            names.push_back (d);

    juce::PopupMenu menu, voice;
    std::vector<bool> used (names.size(), false);
    for (const auto& group : groups)
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < names.size(); ++i)
            for (auto* prefix : group.prefixes)
                if (! used[i] && names[i].rfind (prefix, 0) == 0)
                {
                    used[i] = true;
                    ids.push_back (names[i]);
                    sub.addItem (idOffset + (int) ids.size() - 1, prettyName (names[i]));
                }
        if (sub.getNumItems() > 0)
            menu.addSubMenu (group.title, sub);
    }
    for (size_t i = 0; i < names.size(); ++i)
        if (! used[i])
        {
            ids.push_back (names[i]);
            voice.addItem (idOffset + (int) ids.size() - 1, prettyName (names[i]));
        }
    if (voice.getNumItems() > 0)
        menu.addSubMenu ("Voice / Global", voice);
    return menu;
}

void MatrixPage::addModulation()
{
    for (const auto& source : { std::string ("lfo_1"), std::string ("env_2"), std::string ("lfo_2"), std::string ("macro_control_1") })
        for (const auto& dest : { std::string ("filter_1_cutoff"), std::string ("osc_1_wave_frame"), std::string ("osc_1_level") })
            if (! ctx.isConnected (source, dest))
            {
                ctx.connect (source, dest, UiContext::defaultAmount (dest));
                return;
            }
}

void MatrixPage::rebuild()
{
    shownVersion = ctx.modVersion;
    const auto& mods = ctx.modulations;
    while (rows.size() > (int) mods.size())
        rows.removeLast();
    while (rows.size() < (int) mods.size())
        rowsHolder.addAndMakeVisible (rows.add (new Row (*this)));
    for (int i = 0; i < rows.size(); ++i)
        rows[i]->set (mods[(size_t) i]);
    undoButton.setEnabled (ctx.undo.canUndo());
    redoButton.setEnabled (ctx.undo.canRedo());
    resized();
    repaint();
}

void MatrixPage::tick()
{
    if (shownVersion != ctx.modVersion)
    {
        rebuild();
        return;
    }
    for (auto* r : rows)
        r->update();
    undoButton.setEnabled (ctx.undo.canUndo());
    redoButton.setEnabled (ctx.undo.canRedo());
}

void MatrixPage::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    auto header = r.removeFromTop (28);
    addButton.setBounds (header.removeFromRight (88));
    header.removeFromRight (8);
    redoButton.setBounds (header.removeFromRight (64));
    header.removeFromRight (4);
    undoButton.setBounds (header.removeFromRight (64));
    r.removeFromTop (32);   // column labels
    viewport.setBounds (r);
    const int rowH = 48;
    rowsHolder.setSize (r.getWidth() - 10, juce::jmax (r.getHeight(), rows.size() * rowH));
    for (int i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, i * rowH, rowsHolder.getWidth(), rowH);
}

std::vector<juce::Rectangle<float>> MatrixPage::panels() const
{
    return { getBounds().toFloat() };
}

void MatrixPage::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    auto r = getLocalBounds().reduced (16, 12);
    drawPanelTitle (g, t, "MODULATION MATRIX   " + String (ctx.modulations.size()) + " / " + String (vital::kMaxModulationConnections),
                    r.removeFromTop (28));
    if (rows.isEmpty())
    {
        g.setFont (LookAndFeel::font (13.0f));
        g.setColour (t.textSecondary);
        g.drawFittedText ("No modulations yet.\nDrag an ENV or LFO number, a macro name or a source chip onto any knob,\nor press + ADD.",
                          getLocalBounds().reduced (40), Justification::centred, 3);
        return;
    }
    auto labels = r.removeFromTop (32).reduced (8, 0);
    g.setFont (LookAndFeel::labelFont (9.0f));
    g.setColour (t.textSecondary);
    labels.removeFromRight (10 + 32 + 8 + 72 + 6 + 80 + 12);
    const auto amount = labels.removeFromRight (labels.getWidth() / 3);
    labels.removeFromRight (12);
    const auto source = labels.removeFromLeft (labels.getWidth() * 2 / 5);
    g.drawText ("SOURCE", source, Justification::centredLeft);
    g.drawText ("DESTINATION", labels.withTrimmedLeft (8), Justification::centredLeft);
    g.drawText ("AMOUNT", amount, Justification::centred);
}
}
