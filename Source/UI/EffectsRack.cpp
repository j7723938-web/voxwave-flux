#include "EffectsRack.h"

namespace flux::ui
{
namespace
{
    struct KnobDef { const char* control; const char* title; };
    struct ChoiceDef { const char* control; };
    struct EffectDef
    {
        const char* title;
        const char* prefix;
        std::vector<KnobDef> knobs;
        std::vector<ChoiceDef> choices;
    };

    const std::vector<EffectDef>& definitions()
    {
        // Engine order of the effect chain (chorus .. reverb)
        static const std::vector<EffectDef> defs {
            { "Chorus", "chorus", { { "chorus_frequency", "Rate" }, { "chorus_mod_depth", "Depth" }, { "chorus_feedback", "Feedback" },
                                    { "chorus_cutoff", "Cutoff" }, { "chorus_dry_wet", "Mix" } }, { { "chorus_voices" } } },
            { "Compressor", "compressor", { { "compressor_attack", "Attack" }, { "compressor_release", "Release" },
                                            { "compressor_low_gain", "Low" }, { "compressor_band_gain", "Band" },
                                            { "compressor_high_gain", "High" }, { "compressor_mix", "Mix" } }, { { "compressor_enabled_bands" } } },
            { "Delay", "delay", { { "delay_frequency", "Time" }, { "delay_feedback", "Feedback" }, { "delay_filter_cutoff", "Filter" },
                                  { "delay_filter_spread", "Spread" }, { "delay_dry_wet", "Mix" } }, { { "delay_sync" }, { "delay_style" } } },
            { "Distortion", "distortion", { { "distortion_drive", "Drive" }, { "distortion_filter_cutoff", "Filter" },
                                            { "distortion_filter_resonance", "Reso" }, { "distortion_mix", "Mix" } },
                                            { { "distortion_type" }, { "distortion_filter_order" } } },
            { "EQ", "eq", { { "eq_low_cutoff", "Low F" }, { "eq_low_gain", "Low" }, { "eq_band_cutoff", "Mid F" },
                            { "eq_band_gain", "Mid" }, { "eq_high_cutoff", "High F" }, { "eq_high_gain", "High" } }, {} },
            { "Filter", "filter_fx", { { "filter_fx_cutoff", "Cutoff" }, { "filter_fx_resonance", "Reso" }, { "filter_fx_drive", "Drive" },
                                       { "filter_fx_blend", "Blend" }, { "filter_fx_mix", "Mix" } }, { { "filter_fx_model" }, { "filter_fx_style" } } },
            { "Flanger", "flanger", { { "flanger_frequency", "Rate" }, { "flanger_mod_depth", "Depth" }, { "flanger_center", "Center" },
                                      { "flanger_feedback", "Feedback" }, { "flanger_dry_wet", "Mix" } }, {} },
            { "Phaser", "phaser", { { "phaser_frequency", "Rate" }, { "phaser_mod_depth", "Depth" }, { "phaser_center", "Center" },
                                    { "phaser_feedback", "Feedback" }, { "phaser_dry_wet", "Mix" } }, {} },
            { "Reverb", "reverb", { { "reverb_size", "Size" }, { "reverb_decay_time", "Decay" }, { "reverb_delay", "Pre-Delay" },
                                    { "reverb_high_shelf_gain", "Damping" }, { "reverb_chorus_amount", "Chorus" }, { "reverb_dry_wet", "Mix" } }, {} },
        };
        return defs;
    }

    constexpr int chipHeight = 28, chipGap = 6, knobSize = 56;
}

EffectsRack::EffectsRack (UiContext& c) : ctx (c)
{
    const auto& defs = definitions();
    for (int i = 0; i < (int) defs.size(); ++i)
    {
        const auto& d = defs[(size_t) i];
        auto e = std::make_unique<Effect>();
        e->title = d.title;
        e->prefix = d.prefix;

        e->chip = std::make_unique<voxwave::GlassButton> (juce::String (d.title).toUpperCase(), 8.0f);
        e->chip->onClick = [this, i] { select (i); };
        addAndMakeVisible (*e->chip);

        e->power = std::make_unique<EngineToggle> (ctx, std::string (d.prefix) + "_on", "ON");
        addChildComponent (*e->power);

        for (const auto& k : d.knobs)
            addChildComponent (e->knobs.add (new EngineKnob (ctx, k.control, k.title)));
        for (const auto& ch : d.choices)
            addChildComponent (e->choices.add (new EngineChoice (ctx, ch.control)));

        effects.push_back (std::move (e));
    }
    select (0);
}

EffectsRack::~EffectsRack() = default;

void EffectsRack::select (int effect)
{
    selected = juce::jlimit (0, (int) effects.size() - 1, effect);
    for (int i = 0; i < (int) effects.size(); ++i)
    {
        auto& e = *effects[(size_t) i];
        const bool show = i == selected;
        e.power->setVisible (show);
        for (auto* k : e.knobs)   k->setVisible (show);
        for (auto* ch : e.choices) ch->setVisible (show);
    }
    resized();
    repaint();
}

void EffectsRack::updateSyncedRates()
{
    // Delay TIME follows the sync mode: seconds -> delay_frequency, tempo -> delay_tempo
    auto& delay = *effects[2];
    if (delay.knobs.size() > 0)
    {
        const bool synced = ctx.proc.getControlValue ("delay_sync") >= 0.5f;
        delay.knobs[0]->setControl (synced ? "delay_tempo" : "delay_frequency");
    }
}

void EffectsRack::tick()
{
    updateSyncedRates();
    for (auto& e : effects)
    {
        const bool on = ctx.proc.getControlValue (e->prefix + "_on") >= 0.5f;
        if (e->chip->getToggleState() != on)
            e->chip->setToggleState (on, juce::dontSendNotification);
    }
}

void EffectsRack::resized()
{
    auto area = getLocalBounds();

    // 3 x 3 chips
    auto grid = area.removeFromTop (3 * chipHeight + 2 * chipGap);
    const int w = (grid.getWidth() - 2 * chipGap) / 3;
    for (int i = 0; i < (int) effects.size(); ++i)
    {
        const int col = i % 3, row = i / 3;
        effects[(size_t) i]->chip->setBounds (grid.getX() + col * (w + chipGap), grid.getY() + row * (chipHeight + chipGap), w, chipHeight);
    }

    area.removeFromTop (12);
    auto& e = *effects[(size_t) selected];

    auto header = area.removeFromTop (28);
    e.power->setBounds (header.removeFromLeft (40).reduced (0, 2));
    header.removeFromLeft (8);
    header.removeFromLeft (100);   // title (painted)
    for (int i = e.choices.size() - 1; i >= 0; --i)
    {
        e.choices[i]->setBounds (header.removeFromRight (juce::jmin (112, header.getWidth() / 2)).reduced (0, 2));
        header.removeFromRight (6);
    }

    area.removeFromTop (8);
    const int n = e.knobs.size();
    if (n > 0)
    {
        const float step = (float) area.getWidth() / (float) n;
        const int size = juce::jmin (knobSize, juce::roundToInt (step) - 4);
        for (int i = 0; i < n; ++i)
            e.knobs[i]->place ({ area.getX() + juce::roundToInt (step * ((float) i + 0.5f)), area.getY() }, size);
    }
}

void EffectsRack::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto& e = *effects[(size_t) selected];

    // Selection marker under the chip
    const auto chip = e.chip->getBounds().toFloat();
    g.setColour (t.accent);
    g.fillRoundedRectangle (chip.getCentreX() - 12.0f, chip.getBottom() + 2.0f, 24.0f, 2.0f, 1.0f);

    g.setColour (t.textPrimary);
    g.setFont (VoxWaveLookAndFeel::font (12.0f, true, 2.0f));
    g.drawText (e.title.toUpperCase(), e.power->getRight() + 8, e.power->getY(), 100, e.power->getHeight(),
                juce::Justification::centredLeft);
}
}
