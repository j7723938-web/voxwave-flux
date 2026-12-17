#include "Panels.h"

namespace flux::ui
{
namespace
{
    std::string oscControl (int osc, const char* field) { return "osc_" + std::to_string (osc + 1) + "_" + field; }
    std::string filterControl (int f, const char* field) { return "filter_" + std::to_string (f + 1) + "_" + field; }

    constexpr int headerHeight = 30;

    void paintHeaderTitle (juce::Graphics& g, juce::Component& c, const juce::String& text, int x, bool accent = false)
    {
        const auto& t = VoxWaveLookAndFeel::theme (c);
        g.setColour (accent ? t.accent : t.textSecondary);
        g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
        g.drawText (text, x, 4, 120, headerHeight - 4, juce::Justification::centredLeft);
    }
}

//==============================================================================
TabStrip::TabStrip (const juce::String&, int count)
{
    for (int i = 0; i < count; ++i)
    {
        auto* b = tabs.add (new voxwave::GlassButton (juce::String (i + 1), 6.0f));
        b->onClick = [this, i] { setSelected (i); if (onSelect) onSelect (i); };
        addAndMakeVisible (b);
    }
    setSelected (0);
}

void TabStrip::setSelected (int index)
{
    selected = juce::jlimit (0, tabs.size() - 1, index);
    for (int i = 0; i < tabs.size(); ++i)
        tabs[i]->setToggleState (i == selected, juce::dontSendNotification);
}

void TabStrip::resized()
{
    auto r = getLocalBounds();
    const int gap = 4;
    const int w = juce::jmin (28, (r.getWidth() - gap * (tabs.size() - 1)) / juce::jmax (1, tabs.size()));
    r = r.withLeft (r.getRight() - (w * tabs.size() + gap * (tabs.size() - 1)));
    for (auto* b : tabs)
    {
        b->setBounds (r.removeFromLeft (w));
        r.removeFromLeft (gap);
    }
}

//==============================================================================
OscillatorPanel::OscillatorPanel (UiContext& c, int i)
    : ctx (c), index (i),
      power (c, oscControl (i, "on"), "ON"),
      transpose (c, oscControl (i, "transpose"), "Pitch"),
      tune (c, oscControl (i, "tune"), "Fine"),
      frame (c, oscControl (i, "wave_frame"), "Wave"),
      unison (c, oscControl (i, "unison_voices"), "Unison"),
      detune (c, oscControl (i, "unison_detune"), "Detune"),
      pan (c, oscControl (i, "pan"), "Pan"),
      level (c, oscControl (i, "level"), "Level")
{
    setInterceptsMouseClicks (true, true);   // click the panel to show it in the big display

    tableButton.setTooltip ("Choose a wavetable or load a .wav file");
    tableButton.onClick = [this] { if (onWavetableMenu) onWavetableMenu (index); };

    for (auto* comp : std::initializer_list<juce::Component*> { &power, &tableButton, &transpose, &tune, &frame, &unison, &detune, &pan, &level })
        addAndMakeVisible (comp);
}

void OscillatorPanel::resized()
{
    power.setBounds (12, 6, 36, 22);
    tableButton.setBounds (getWidth() - 12 - 152, 6, 152, 22);
    layoutKnobRow ({ 8, headerHeight + 2, getWidth() - 16, 56 },
                   { &transpose, &tune, &frame, &unison, &detune, &pan, &level }, 46);
}

void OscillatorPanel::paint (juce::Graphics& g)
{
    paintHeaderTitle (g, *this, "OSC " + juce::String (index + 1), 56, selected);
    if (selected)
    {
        const auto& t = VoxWaveLookAndFeel::theme (*this);
        g.setColour (t.accent);
        g.fillRoundedRectangle (56.0f, (float) headerHeight - 4.0f, 24.0f, 2.0f, 1.0f);
    }
}

void OscillatorPanel::mouseDown (const juce::MouseEvent&)
{
    if (onSelect)
        onSelect (index);
}

void OscillatorPanel::tick()
{
    if (auto* table = ctx.proc.getWavetable (index))
    {
        const auto name = juce::String (table->getName());
        if (name != tableName)
        {
            tableName = name;
            tableButton.setButtonText ((name.isEmpty() ? juce::String ("Wavetable") : name) + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe")));
        }
    }
}

//==============================================================================
FilterPanel::FilterPanel (UiContext& c, int i)
    : ctx (c), index (i),
      power (c, filterControl (i, "on"), "ON"),
      model (c, filterControl (i, "model")),
      style (c, filterControl (i, "style")),
      cutoff (c, filterControl (i, "cutoff"), "Cutoff"),
      resonance (c, filterControl (i, "resonance"), "Reso"),
      drive (c, filterControl (i, "drive"), "Drive"),
      blend (c, filterControl (i, "blend"), "Blend"),
      mix (c, filterControl (i, "mix"), "Mix"),
      keytrack (c, filterControl (i, "keytrack"), "Key")
{
    if (index == 1)
    {
        serial = std::make_unique<EngineToggle> (c, "filter_2_filter_input", "SERIAL");
        serial->setTooltip ("Filter 1 feeds filter 2");
        addAndMakeVisible (*serial);
    }

    for (auto* comp : std::initializer_list<juce::Component*> { &power, &model, &style, &cutoff, &resonance, &drive, &blend, &mix, &keytrack })
        addAndMakeVisible (comp);
}

void FilterPanel::resized()
{
    power.setBounds (12, 6, 36, 22);
    auto header = juce::Rectangle<int> (0, 6, getWidth() - 12, 22);
    style.setBounds (header.removeFromRight (84));
    header.removeFromRight (6);
    model.setBounds (header.removeFromRight (84));

    auto body = juce::Rectangle<int> (12, headerHeight + 4, getWidth() - 24, getHeight() - headerHeight - 10);
    auto knobs = body.removeFromRight (156);
    body.removeFromRight (8);
    if (serial != nullptr)   // the header has no room left for it: below the response curve
        serial->setBounds (body.removeFromBottom (22).withWidth (64));
    responseArea = body;

    const int rowHeight = knobs.getHeight() / 2;
    layoutKnobRow (knobs.removeFromTop (rowHeight), { &cutoff, &resonance, &drive }, 42);
    layoutKnobRow (knobs, { &blend, &mix, &keytrack }, 42);
}

juce::Path FilterPanel::responsePath (juce::Rectangle<float> r) const
{
    const float note = ctx.proc.getControlValue (filterControl (index, "cutoff"));
    const float fc = 440.0f * std::pow (2.0f, (note - 69.0f) / 12.0f);
    const float res = ctx.proc.getControlValue (filterControl (index, "resonance"));
    const float b = ctx.proc.getControlValue (filterControl (index, "blend"));
    const float q = 0.5f + res * res * 12.0f;

    juce::Path p;
    constexpr int points = 64;
    for (int i = 0; i <= points; ++i)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) i / points);
        const std::complex<float> s (0.0f, f / fc);
        const auto denominator = s * s + s / q + 1.0f;
        const auto lp = 1.0f / denominator, bp = (s / q) / denominator, hp = (s * s) / denominator;
        const auto h = b <= 1.0f ? lp * (1.0f - b) + bp * b : bp * (2.0f - b) + hp * (b - 1.0f);
        const float db = juce::jlimit (-36.0f, 18.0f, 20.0f * std::log10 (std::abs (h) + 1.0e-6f));
        const float x = r.getX() + r.getWidth() * (float) i / points;
        const float y = r.getY() + r.getHeight() * (18.0f - db) / 54.0f;
        if (i == 0) p.startNewSubPath (x, y);
        else        p.lineTo (x, y);
    }
    return p;
}

void FilterPanel::paint (juce::Graphics& g)
{
    const bool on = ctx.proc.getControlValue (filterControl (index, "on")) >= 0.5f;
    paintHeaderTitle (g, *this, "FILTER " + juce::String (index + 1), 56);

    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto r = responseArea.toFloat();
    g.setColour (t.textSecondary.withAlpha (0.12f));
    g.drawHorizontalLine (juce::roundToInt (r.getY() + r.getHeight() * 18.0f / 54.0f), r.getX(), r.getRight());

    const auto path = responsePath (r);
    juce::Path fill (path);
    fill.lineTo (r.getRight(), r.getBottom());
    fill.lineTo (r.getX(), r.getBottom());
    fill.closeSubPath();
    const auto colour = on ? t.accent : t.textSecondary;
    g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.25f), 0.0f, r.getY(), colour.withAlpha (0.0f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (colour.withAlpha (on ? 1.0f : 0.5f));
    g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void FilterPanel::tick()
{
    // Style names depend on the model
    static const juce::StringArray basic { "12 dB", "24 dB", "Notch Blend", "Notch Spread", "B/P/N" };
    static const juce::StringArray diode { "Low Shelf", "Low Cut" };
    static const juce::StringArray comb { "Low High Comb", "Low High Flange+", "Low High Flange-", "Band Spread Comb",
                                          "Band Spread Flange+", "Band Spread Flange-" };
    static const juce::StringArray formant { "AOIE", "AIUO" };
    static const juce::StringArray phaser { "Positive", "Negative" };
    const int m = juce::roundToInt (ctx.proc.getControlValue (filterControl (index, "model")));
    const auto& names = m == 4 ? diode : m == 5 ? formant : m == 6 ? comb : m == 7 ? phaser : basic;
    style.setNames (names);

    const float c = ctx.proc.getControlValue (filterControl (index, "cutoff"));
    const float res = ctx.proc.getControlValue (filterControl (index, "resonance"));
    const float b = ctx.proc.getControlValue (filterControl (index, "blend"));
    if (std::abs (c - shownCutoff) > 0.01f || std::abs (res - shownResonance) > 0.001f || std::abs (b - shownBlend) > 0.001f)
    {
        shownCutoff = c;
        shownResonance = res;
        shownBlend = b;
        repaint (responseArea.expanded (2));
    }
}

//==============================================================================
EnvelopePanel::EnvelopePanel (UiContext& c)
    : voxwave::GlassPanel ("Envelope"),
      ctx (c), view (c),
      attack (c, "env_1_attack", "Attack"),
      hold (c, "env_1_hold", "Hold"),
      decay (c, "env_1_decay", "Decay"),
      sustain (c, "env_1_sustain", "Sustain"),
      release (c, "env_1_release", "Release")
{
    tabs.onSelect = [this] (int i) { select (i); };
    for (auto* comp : std::initializer_list<juce::Component*> { &tabs, &view, &attack, &hold, &decay, &sustain, &release })
        addAndMakeVisible (comp);
}

void EnvelopePanel::select (int env)
{
    const auto p = "env_" + std::to_string (env + 1) + "_";
    attack.setControl (p + "attack");
    hold.setControl (p + "hold");
    decay.setControl (p + "decay");
    sustain.setControl (p + "sustain");
    release.setControl (p + "release");
    view.setEnvelope (env);
    setTitle (env == 0 ? "Envelope 1  -  Amp" : "Envelope " + juce::String (env + 1));
}

void EnvelopePanel::resized()
{
    tabs.setBounds (getWidth() - 12 - 200, 6, 200, 22);
    auto body = getLocalBounds().reduced (12, 0).withTrimmedTop (headerHeight + 4).withTrimmedBottom (8);
    auto knobs = body.removeFromBottom (62);
    body.removeFromBottom (6);
    view.setBounds (body);
    layoutKnobRow (knobs, { &attack, &hold, &decay, &sustain, &release }, 48);
}

//==============================================================================
LfoPanel::LfoPanel (UiContext& c)
    : voxwave::GlassPanel ("LFO 1"),
      ctx (c), view (c),
      sync (c, "lfo_1_sync"),
      mode (c, "lfo_1_sync_type"),
      rate (c, "lfo_1_frequency", "Rate"),
      phase (c, "lfo_1_phase", "Phase"),
      fade (c, "lfo_1_fade_time", "Fade"),
      delay (c, "lfo_1_delay_time", "Delay"),
      stereo (c, "lfo_1_stereo", "Stereo")
{
    tabs.onSelect = [this] (int i) { select (i); };

    shape.setTextWhenNothingSelected ("Shape");
    shape.setJustificationType (juce::Justification::centred);
    shape.addItemList (LfoView::shapeNames(), 1);
    shape.onChange = [this]
    {
        if (shape.getSelectedId() > 0)
            view.loadShape (shape.getSelectedId() - 1);
        shape.setSelectedId (0, juce::dontSendNotification);
    };
    sync.setTooltip ("Rate in seconds, tempo-synced or keytracked");
    mode.setTooltip ("Trigger: restarts with each note. Sync: follows the song position. Envelope: runs once.");

    for (auto* comp : std::initializer_list<juce::Component*> { &tabs, &view, &shape, &sync, &mode, &rate, &phase, &fade, &delay, &stereo })
        addAndMakeVisible (comp);
}

void LfoPanel::select (int index)
{
    lfo = index;
    const auto p = "lfo_" + std::to_string (index + 1) + "_";
    sync.setControl (p + "sync");
    mode.setControl (p + "sync_type");
    phase.setControl (p + "phase");
    fade.setControl (p + "fade_time");
    delay.setControl (p + "delay_time");
    stereo.setControl (p + "stereo");
    view.setLfo (index);
    setTitle ("LFO " + juce::String (index + 1));
    tick();
}

void LfoPanel::tick()
{
    view.tick();

    const auto p = "lfo_" + std::to_string (lfo + 1) + "_";
    const int s = juce::roundToInt (ctx.proc.getControlValue (p + "sync"));
    rate.setControl (s == 0 ? p + "frequency" : s == 4 ? p + "keytrack_transpose" : p + "tempo");
}

void LfoPanel::resized()
{
    tabs.setBounds (getWidth() - 12 - 250, 6, 250, 22);
    auto body = getLocalBounds().reduced (12, 0).withTrimmedTop (headerHeight + 4).withTrimmedBottom (8);

    auto controls = body.removeFromTop (24);
    const int w = (controls.getWidth() - 12) / 3;
    shape.setBounds (controls.removeFromLeft (w));
    controls.removeFromLeft (6);
    sync.setBounds (controls.removeFromLeft (w));
    controls.removeFromLeft (6);
    mode.setBounds (controls);
    body.removeFromTop (6);

    auto knobs = body.removeFromBottom (62);
    body.removeFromBottom (6);
    view.setBounds (body);
    layoutKnobRow (knobs, { &rate, &phase, &fade, &delay, &stereo }, 48);
}
}
