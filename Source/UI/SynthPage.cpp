#include "SynthPage.h"
#include "sample_source.h"

namespace flux::ui
{
namespace
{
    std::string oscControl (int osc, const char* field) { return "osc_" + std::to_string (osc + 1) + "_" + field; }
    std::string filterControl (int f, const char* field) { return "filter_" + std::to_string (f + 1) + "_" + field; }

    constexpr int bigKnob = 80, smallKnob = 64;
    constexpr float dimmedAlpha = 0.4f;

    void dim (std::initializer_list<juce::Component*> comps, bool off)
    {
        for (auto* c : comps)
            c->setAlpha (off ? dimmedAlpha : 1.0f);
    }

    float physicalScale (juce::Graphics& g) { return juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); }

    juce::String downArrow() { return juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe")); }
}

//==============================================================================
WavetableDisplay::WavetableDisplay (UiContext& c) : ctx (c)
{
    setTooltip ("Drag to sweep the wave position. Double-click to edit the wave.");
    setRepaintsOnMouseActivity (false);
}

void WavetableDisplay::setOscillator (int index)
{
    osc = index;
    cache = {};
    shownVersion = -1;
    repaint();
}

juce::Rectangle<float> WavetableDisplay::frameArea (float position) const
{
    const auto r = getLocalBounds().toFloat().reduced (12.0f, 22.0f);
    const float w = r.getWidth() * 0.66f, h = r.getHeight() * 0.62f;
    return { r.getX() + position * (r.getWidth() - w), r.getY() + (1.0f - position) * (r.getHeight() - h), w, h };
}

juce::Path WavetableDisplay::framePath (int frame, juce::Rectangle<float> area) const
{
    juce::Path p;
    auto* table = ctx.proc.getWavetable (osc);
    if (table == nullptr)
        return p;
    const auto* data = table->getBuffer (frame);
    if (data == nullptr)
        return p;
    constexpr int size = vital::Wavetable::kWaveformSize, step = 16;
    for (int i = 0; i <= size; i += step)
    {
        const float v = data[juce::jmin (i, size - 1)];
        const float x = area.getX() + area.getWidth() * (float) i / (float) size;
        const float y = area.getCentreY() - juce::jlimit (-1.2f, 1.2f, v) * area.getHeight() * 0.45f;
        if (i == 0) p.startNewSubPath (x, y);
        else        p.lineTo (x, y);
    }
    return p;
}

void WavetableDisplay::renderCache()
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    cache = Image (Image::ARGB, jmax (1, roundToInt ((float) getWidth() * cacheScale)), jmax (1, roundToInt ((float) getHeight() * cacheScale)), true);
    Graphics g (cache);
    g.addTransform (AffineTransform::scale (cacheScale));

    auto* table = ctx.proc.getWavetable (osc);
    if (table == nullptr)
        return;
    const int frames = jmax (1, table->numFrames());
    constexpr int stack = 28;
    const int count = jmin (stack, frames);
    for (int i = count - 1; i >= 0; --i)
    {
        const float pos = count > 1 ? (float) i / (float) (count - 1) : 0.0f;
        const int frame = roundToInt (pos * (float) (frames - 1));
        g.setColour (t.textSecondary.withAlpha (0.16f + 0.18f * (1.0f - pos)));
        g.strokePath (framePath (frame, frameArea (pos)), PathStrokeType (1.0f));
    }
}

void WavetableDisplay::tick()
{
    auto* table = ctx.proc.getWavetable (osc);
    if (table == nullptr)
        return;
    if (table->getVersion() != shownVersion || table->numFrames() != shownFrames)
    {
        shownVersion = table->getVersion();
        shownFrames = table->numFrames();
        cache = {};
        repaint();
    }
    const float position = ctx.proc.getControlValue (oscControl (osc, "wave_frame"));
    if (std::abs (position - shownPosition) > 0.25f)
    {
        // Only the old and the new active frame (plus its glow) need repainting
        auto areaFor = [this, table] (float pos)
        {
            const int frames = juce::jmax (1, table->numFrames());
            const float p = juce::jlimit (0.0f, 1.0f, pos / (float) (vital::kNumOscillatorWaveFrames - 1));
            const int frame = juce::roundToInt (p * (float) (frames - 1));
            return frameArea (frames > 1 ? (float) frame / (float) (frames - 1) : 0.0f);
        };
        const auto dirty = areaFor (shownPosition).getUnion (areaFor (position)).expanded (6.0f, 0.0f)
                               .withTrimmedTop (-0.15f * getHeight()).withTrimmedBottom (-0.15f * getHeight());
        shownPosition = position;
        repaint (dirty.getSmallestIntegerContainer().getIntersection (getLocalBounds()).expanded (0, 0));
        repaint (getLocalBounds().removeFromBottom (18));   // frame number label
        repaint (getLocalBounds().removeFromTop (18));
    }
}

void WavetableDisplay::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    const float scale = physicalScale (g);
    if (cache.isNull() || ! exactlyEqual (scale, cacheScale))
    {
        cacheScale = scale;
        renderCache();
    }
    g.drawImageTransformed (cache, AffineTransform::scale (1.0f / cacheScale));

    auto* table = ctx.proc.getWavetable (osc);
    if (table == nullptr)
        return;
    const int frames = jmax (1, table->numFrames());
    const float position = jlimit (0.0f, 1.0f, ctx.proc.getControlValue (oscControl (osc, "wave_frame")) / (float) (vital::kNumOscillatorWaveFrames - 1));
    const int frame = roundToInt (position * (float) (frames - 1));
    const auto area = frameArea (frames > 1 ? (float) frame / (float) (frames - 1) : 0.0f);
    const auto path = framePath (frame, area);

    g.setColour (t.accent.withAlpha (0.25f));
    g.strokePath (path, PathStrokeType (6.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (t.accent);
    g.strokePath (path, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));

    // Labels in the two empty corners (top-left / bottom-right), clear of the waves
    g.setFont (LookAndFeel::labelFont (10.0f));
    g.setColour (t.textSecondary);
    const auto name = String (table->getName()).toUpperCase();
    g.drawText (name.isNotEmpty() ? name : String ("WAVETABLE"), 12, 2, getWidth() / 2, 18, Justification::centredLeft);
    g.drawText ("FRAME " + String (frame + 1) + " / " + String (frames), getWidth() / 2, getHeight() - 20, getWidth() / 2 - 12, 18,
                Justification::centredRight);
}

void WavetableDisplay::mouseDown (const juce::MouseEvent&)
{
    dragStartFrame = ctx.proc.getControlValue (oscControl (osc, "wave_frame"));
    ctx.proc.beginChangeGesture (oscControl (osc, "wave_frame"));
}

void WavetableDisplay::mouseDrag (const juce::MouseEvent& e)
{
    const float delta = ((float) e.getDistanceFromDragStartX() - (float) e.getDistanceFromDragStartY()) * (e.mods.isShiftDown() ? 0.2f : 1.0f);
    const float v = juce::jlimit (0.0f, (float) (vital::kNumOscillatorWaveFrames - 1), dragStartFrame + delta);
    ctx.proc.setControlFromUi (oscControl (osc, "wave_frame"), v);
    repaint();
}

void WavetableDisplay::mouseUp (const juce::MouseEvent&)
{
    ctx.proc.endChangeGesture (oscControl (osc, "wave_frame"));
}

void WavetableDisplay::mouseDoubleClick (const juce::MouseEvent&)
{
    if (onEdit)
        onEdit();
}

//==============================================================================
OscPanel::OscPanel (UiContext& c)
    : ctx (c),
      power (c, oscControl (0, "on"), "ON"),
      level (c, oscControl (0, "level"), "Level"),
      frame (c, oscControl (0, "wave_frame"), "Wave"),
      transpose (c, oscControl (0, "transpose"), "Pitch"),
      tune (c, oscControl (0, "tune"), "Fine"),
      pan (c, oscControl (0, "pan"), "Pan"),
      unison (c, oscControl (0, "unison_voices"), "Unison"),
      detune (c, oscControl (0, "unison_detune"), "Detune")
{
    tabs.isLit = [this] (int i) { return ctx.proc.getControlValue (oscControl (i, "on")) >= 0.5f; };
    tabs.onSelect = [this] (int i) { select (i); if (onSelect) onSelect (i); };
    tableButton.setTooltip ("Choose a wavetable, or load a .wav file as a wavetable");
    tableButton.onClick = [this] { if (onWavetableMenu) onWavetableMenu (osc); };

    for (auto* comp : std::initializer_list<juce::Component*> { &tabs, &power, &tableButton, &level, &frame, &transpose, &tune, &pan, &unison, &detune })
        addAndMakeVisible (comp);
}

void OscPanel::select (int index)
{
    osc = index;
    tabs.setSelected (index);
    power.setControl (oscControl (index, "on"));
    level.setControl (oscControl (index, "level"));
    frame.setControl (oscControl (index, "wave_frame"));
    transpose.setControl (oscControl (index, "transpose"));
    tune.setControl (oscControl (index, "tune"));
    pan.setControl (oscControl (index, "pan"));
    unison.setControl (oscControl (index, "unison_voices"));
    detune.setControl (oscControl (index, "unison_detune"));
    tableName = {};
    tick();
}

void OscPanel::tick()
{
    if (auto* table = ctx.proc.getWavetable (osc))
    {
        const auto name = juce::String (table->getName());
        if (name != tableName)
        {
            tableName = name;
            tableButton.setButtonText ((name.isEmpty() ? juce::String ("Wavetable") : name) + downArrow());
        }
    }
    const bool on = ctx.proc.getControlValue (oscControl (osc, "on")) >= 0.5f;
    if (on != shownOn)
    {
        shownOn = on;
        dim ({ &tableButton, &level, &frame, &transpose, &tune, &pan, &unison, &detune }, ! on);
        tabs.repaint();
    }
}

void OscPanel::resized()
{
    tabs.setBounds (12, 12, 168, 28);
    power.setBounds (186, 12, 44, 28);
    tableButton.setBounds (236, 12, getWidth() - 248, 28);
    layoutKnobRow ({ 12, 48, getWidth() - 24, bigKnob }, { &level, &frame, &transpose }, bigKnob);
    layoutKnobRow ({ 12, 150, getWidth() - 24, smallKnob }, { &tune, &pan, &unison, &detune }, smallKnob);
}

//==============================================================================
WavetablePanel::WavetablePanel (UiContext& c)
    : ctx (c), display (c),
      warpType (c, oscControl (0, "distortion_type")),
      morphType (c, oscControl (0, "spectral_morph_type")),
      warpAmount (c, oscControl (0, "distortion_amount"), "Warp"),
      morphAmount (c, oscControl (0, "spectral_morph_amount"), "Morph")
{
    editButton.getProperties().set ("vwOutline", true);
    editButton.setTooltip ("Open the wave editor: draw the waveform with points");
    editButton.onClick = [this] { if (onEdit) onEdit(); };
    display.onEdit = [this] { if (onEdit) onEdit(); };
    warpType.setTooltip ("Warp: bends the waveform in time (sync, bend, squeeze, FM ...)");
    morphType.setTooltip ("Morph: reshapes the harmonics of the wave (formant, harmonic stretch, shepard ...)");
    warpAmount.showTitle (false);
    morphAmount.showTitle (false);

    for (auto* comp : std::initializer_list<juce::Component*> { &display, &editButton, &warpType, &morphType, &warpAmount, &morphAmount })
        addAndMakeVisible (comp);
}

void WavetablePanel::setOscillator (int index)
{
    osc = index;
    display.setOscillator (index);
    warpType.setControl (oscControl (index, "distortion_type"));
    morphType.setControl (oscControl (index, "spectral_morph_type"));
    warpAmount.setControl (oscControl (index, "distortion_amount"));
    morphAmount.setControl (oscControl (index, "spectral_morph_amount"));
    repaint();
}

void WavetablePanel::resized()
{
    editButton.setBounds (getWidth() - 12 - 64, 12, 64, 28);
    display.setBounds (8, 42, getWidth() - 16, 112);

    const int y = 160;
    const int half = (getWidth() - 24) / 2;
    auto area = juce::Rectangle<int> (12, y, half, 72);
    warpType.setBounds (area.getX(), y + 22, half - 72, 26);
    warpAmount.place ({ area.getRight() - 34, y }, smallKnob);
    area.translate (half, 0);
    morphType.setBounds (area.getX() + 8, y + 22, half - 80, 26);
    morphAmount.place ({ area.getRight() - 34, y }, smallKnob);
}

void WavetablePanel::paint (juce::Graphics& g)
{
    const auto& t = LookAndFeel::theme (*this);
    drawPanelTitle (g, t, "WAVETABLE  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  OSC " + juce::String (osc + 1), { 16, 12, 200, 28 });
    g.setFont (LookAndFeel::labelFont (9.0f));
    g.setColour (t.textSecondary);
    g.drawText ("WARP", warpType.getX(), warpType.getY() - 16, warpType.getWidth(), 14, juce::Justification::centredLeft);
    g.drawText ("MORPH", morphType.getX(), morphType.getY() - 16, morphType.getWidth(), 14, juce::Justification::centredLeft);
}

//==============================================================================
void FilterResponse::tick()
{
    const float values[4] { ctx.proc.getControlValue (prefix + "cutoff"), ctx.proc.getControlValue (prefix + "resonance"),
                            ctx.proc.getControlValue (prefix + "blend"), ctx.proc.getControlValue (prefix + "on") };
    for (int i = 0; i < 4; ++i)
        if (std::abs (values[i] - shown[i]) > 0.001f)
        {
            std::copy (values, values + 4, shown);
            repaint();
            return;
        }
}

void FilterResponse::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    const float fc = 440.0f * std::pow (2.0f, (shown[0] - 69.0f) / 12.0f);
    const float q = 0.5f + shown[1] * shown[1] * 12.0f;
    const float b = shown[2];
    const bool on = shown[3] >= 0.5f;

    g.setColour (t.knobBody);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (t.panelBorder);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    Path p;
    constexpr int points = 48;
    for (int i = 0; i <= points; ++i)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) i / points);
        const std::complex<float> s (0.0f, f / fc);
        const auto denominator = s * s + s / q + 1.0f;
        const auto lp = 1.0f / denominator, bp = (s / q) / denominator, hp = (s * s) / denominator;
        const auto h = b <= 1.0f ? lp * (1.0f - b) + bp * b : bp * (2.0f - b) + hp * (b - 1.0f);
        const float db = jlimit (-36.0f, 18.0f, 20.0f * std::log10 (std::abs (h) + 1.0e-6f));
        const float x = r.getX() + 4.0f + (r.getWidth() - 8.0f) * (float) i / points;
        const float y = r.getY() + 3.0f + (r.getHeight() - 6.0f) * (18.0f - db) / 54.0f;
        if (i == 0) p.startNewSubPath (x, y);
        else        p.lineTo (x, y);
    }
    Path fill (p);
    fill.lineTo (r.getRight() - 4.0f, r.getBottom() - 2.0f);
    fill.lineTo (r.getX() + 4.0f, r.getBottom() - 2.0f);
    fill.closeSubPath();
    const auto colour = on ? t.accent : t.textSecondary;
    g.setGradientFill (ColourGradient (colour.withAlpha (0.25f), 0.0f, r.getY(), colour.withAlpha (0.0f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (colour.withAlpha (on ? 1.0f : 0.5f));
    g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
}

FilterPanel::FilterPanel (UiContext& c)
    : ctx (c),
      power (c, filterControl (0, "on"), "ON"),
      serial (c, filterControl (0, "filter_input"), "SERIAL"),
      model (c, filterControl (0, "model")),
      style (c, filterControl (0, "style")),
      response (c),
      cutoff (c, filterControl (0, "cutoff"), "Cutoff"),
      resonance (c, filterControl (0, "resonance"), "Reso"),
      drive (c, filterControl (0, "drive"), "Drive"),
      blend (c, filterControl (0, "blend"), "Blend"),
      mix (c, filterControl (0, "mix"), "Mix"),
      keytrack (c, filterControl (0, "keytrack"), "Key")
{
    tabs.isLit = [this] (int i) { return ctx.proc.getControlValue (filterControl (i, "on")) >= 0.5f; };
    tabs.onSelect = [this] (int i) { select (i); };
    serial.setTooltip ("Serial: the other filter feeds into this one");
    model.setTooltip ("Filter type");
    style.setTooltip ("Filter curve / slope");

    for (auto* comp : std::initializer_list<juce::Component*> { &tabs, &power, &serial, &model, &style, &response,
                                                                 &cutoff, &resonance, &drive, &blend, &mix, &keytrack })
        addAndMakeVisible (comp);
}

void FilterPanel::select (int index)
{
    filter = index;
    tabs.setSelected (index);
    power.setControl (filterControl (index, "on"));
    serial.setControl (filterControl (index, "filter_input"));
    model.setControl (filterControl (index, "model"));
    style.setControl (filterControl (index, "style"));
    response.setPrefix ("filter_" + std::to_string (index + 1) + "_");
    cutoff.setControl (filterControl (index, "cutoff"));
    resonance.setControl (filterControl (index, "resonance"));
    drive.setControl (filterControl (index, "drive"));
    blend.setControl (filterControl (index, "blend"));
    mix.setControl (filterControl (index, "mix"));
    keytrack.setControl (filterControl (index, "keytrack"));
    tick();
}

void FilterPanel::tick()
{
    static const juce::StringArray basic { "12 dB", "24 dB", "Notch Blend", "Notch Spread", "B/P/N" };
    static const juce::StringArray diode { "Low Shelf", "Low Cut" };
    static const juce::StringArray comb { "Low High Comb", "Low High Flange+", "Low High Flange-", "Band Spread Comb",
                                          "Band Spread Flange+", "Band Spread Flange-" };
    static const juce::StringArray formant { "AOIE", "AIUO" };
    static const juce::StringArray phaser { "Positive", "Negative" };
    const int m = juce::roundToInt (ctx.proc.getControlValue (filterControl (filter, "model")));
    style.setNames (m == 4 ? diode : m == 5 ? formant : m == 6 ? comb : m == 7 ? phaser : basic);
    response.tick();

    const bool on = ctx.proc.getControlValue (filterControl (filter, "on")) >= 0.5f;
    if (on != shownOn)
    {
        shownOn = on;
        dim ({ &serial, &model, &style, &response, &cutoff, &resonance, &drive, &blend, &mix, &keytrack }, ! on);
        tabs.repaint();
    }
}

void FilterPanel::resized()
{
    tabs.setBounds (12, 12, 156, 28);
    power.setBounds (174, 12, 44, 28);
    serial.setBounds (224, 12, 72, 28);

    model.setBounds (12, 48, 124, 26);
    style.setBounds (12, 80, 124, 26);
    response.setBounds (12, 112, 124, 34);
    layoutKnobRow ({ 140, 48, getWidth() - 152, bigKnob }, { &cutoff, &resonance }, bigKnob);
    layoutKnobRow ({ 12, 150, getWidth() - 24, smallKnob }, { &drive, &blend, &mix, &keytrack }, smallKnob);
}

//==============================================================================
EnvelopePanel::EnvelopePanel (UiContext& c)
    : ctx (c), view (c),
      attack (c, "env_1_attack", "Attack"),
      decay (c, "env_1_decay", "Decay"),
      sustain (c, "env_1_sustain", "Sustain"),
      release (c, "env_1_release", "Release")
{
    tabs.context = &ctx;
    tabs.sourceFor = [] (int i) { return juce::String ("env_") + juce::String (i + 1); };
    tabs.onSelect = [this] (int i) { select (i); };
    tabs.setTooltip ("Envelopes 1-6. Drag a number onto a knob to modulate it (ENV 1 is the amp envelope).");
    for (auto* comp : std::initializer_list<juce::Component*> { &tabs, &view, &attack, &decay, &sustain, &release })
        addAndMakeVisible (comp);
}

void EnvelopePanel::select (int env)
{
    const auto p = "env_" + std::to_string (env + 1) + "_";
    tabs.setSelected (env);
    attack.setControl (p + "attack");
    decay.setControl (p + "decay");
    sustain.setControl (p + "sustain");
    release.setControl (p + "release");
    view.setEnvelope (env);
    repaint();
}

void EnvelopePanel::resized()
{
    tabs.setBounds (120, 12, getWidth() - 132, 28);
    view.setBounds (8, 44, getWidth() - 16, 92);
    layoutKnobRow ({ 12, 140, getWidth() - 24, bigKnob }, { &attack, &decay, &sustain, &release }, bigKnob);
}

void EnvelopePanel::paint (juce::Graphics& g)
{
    const auto& t = LookAndFeel::theme (*this);
    drawPanelTitle (g, t, tabs.getSelected() == 0 ? "ENV  (AMP)" : "ENVELOPE", { 16, 12, 104, 28 });
}

//==============================================================================
LfoPanel::LfoPanel (UiContext& c)
    : ctx (c),
      sync (c, "lfo_1_sync"),
      mode (c, "lfo_1_sync_type"),
      rate (c, "lfo_1_frequency", "Rate"),
      phase (c, "lfo_1_phase", "Phase"),
      fade (c, "lfo_1_fade_time", "Fade"),
      delay (c, "lfo_1_delay_time", "Delay"),
      stereo (c, "lfo_1_stereo", "Stereo")
{
    tabs.context = &ctx;
    tabs.sourceFor = [] (int i) { return juce::String ("lfo_") + juce::String (i + 1); };
    tabs.onSelect = [this] (int i) { select (i); };
    tabs.setTooltip ("LFOs 1-8. Drag a number onto a knob to modulate it.");
    shapeButton.setButtonText ("SHAPE" + downArrow());
    shapeButton.setTooltip ("Start shapes, grid and smoothing");
    shapeButton.onClick = [this] { showShapeMenu(); };
    sync.setTooltip ("Rate in Hz, tempo-synced or keytracked");
    mode.setTooltip ("Trigger restarts with each note, Sync follows the song, Envelope runs once");
    editor.setCompact (true);
    editor.setModel (this, &ctx.undo);
    editor.setTooltip ("Drag points, drag a line to bend it, double-click adds or removes a point");

    for (auto* comp : std::initializer_list<juce::Component*> { &tabs, &shapeButton, &sync, &mode, &editor, &rate, &phase, &fade, &delay, &stereo })
        addAndMakeVisible (comp);
}

void LfoPanel::select (int index)
{
    lfo = index;
    tabs.setSelected (index);
    const auto p = "lfo_" + std::to_string (index + 1) + "_";
    sync.setControl (p + "sync");
    mode.setControl (p + "sync_type");
    phase.setControl (p + "phase");
    fade.setControl (p + "fade_time");
    delay.setControl (p + "delay_time");
    stereo.setControl (p + "stereo");
    editor.setModel (this, &ctx.undo);
    shownRenderCount = -1;
    tick();
}

void LfoPanel::tick()
{
    const auto p = "lfo_" + std::to_string (lfo + 1) + "_";
    const int s = juce::roundToInt (ctx.proc.getControlValue (p + "sync"));
    rate.setControl (s == 0 ? p + "frequency" : s == 4 ? p + "keytrack_transpose" : p + "tempo");

    if (auto* g = line())
        if (g->getRenderCount() != shownRenderCount)
        {
            shownRenderCount = g->getRenderCount();
            editor.modelChanged();
        }

    float newPhase = -1.0f;
    if (ctx.activeVoices() > 0 || s == 1)
        if (const auto* status = ctx.proc.getStatusOutput (p + "phase"))
        {
            const float v = status->value()[0];
            if (! status->isClearValue (v) && std::isfinite (v))
                newPhase = v - std::floor (v);
        }
    editor.setPhase (newPhase);
}

void LfoPanel::showShapeMenu()
{
    juce::PopupMenu menu;
    const char* shapes[] { "Sine", "Triangle", "Saw Up", "Saw Down", "Square" };
    for (int i = 0; i < 5; ++i)
        menu.addItem (i + 1, shapes[i]);
    menu.addSeparator();
    juce::PopupMenu grid;
    for (int n : { 2, 4, 8, 16, 32 })
        grid.addItem (100 + n, juce::String (n) + " steps", true, editor.getGridX() == n);
    menu.addSubMenu ("Grid", grid);
    auto* l = line();
    menu.addItem (50, "Smooth", l != nullptr, l != nullptr && l->smooth());

    juce::Component::SafePointer<LfoPanel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&shapeButton), [safe] (int result)
    {
        if (safe == nullptr || result == 0)
            return;
        auto* g = safe->line();
        if (g == nullptr)
            return;
        const auto before = safe->snapshot();
        if (result >= 100)
        {
            safe->editor.setGrid (result - 100, result - 100);
            return;
        }
        switch (result)
        {
            case 1: g->initSin(); break;
            case 2: g->initTriangle(); break;
            case 3: g->initSawUp(); break;
            case 4: g->initSawDown(); break;
            case 5: g->initSquare(); break;
            case 50: g->setSmooth (! g->smooth()); break;
            default: break;
        }
        g->render();
        safe->ctx.undo.beginNewTransaction ("LFO shape");
        safe->ctx.undo.perform (new CurveEdit (*safe, before, safe->snapshot()));
        safe->editor.modelChanged();
    });
}

void LfoPanel::resized()
{
    tabs.setBounds (60, 12, getWidth() - 72, 28);
    const int w = (getWidth() - 24 - 12) / 3;
    shapeButton.setBounds (12, 46, w, 24);
    sync.setBounds (18 + w, 46, w, 24);
    mode.setBounds (24 + 2 * w, 46, w, 24);
    editor.setBounds (8, 72, getWidth() - 16, 76);
    layoutKnobRow ({ 8, 150, getWidth() - 16, smallKnob }, { &rate, &phase, &fade, &delay, &stereo }, smallKnob);
}

void LfoPanel::paint (juce::Graphics& g)
{
    drawPanelTitle (g, LookAndFeel::theme (*this), "LFO", { 16, 12, 40, 28 });
}

//==============================================================================
NoisePanel::NoisePanel (UiContext& c)
    : ctx (c),
      power (c, "sample_on", "ON"),
      loop (c, "sample_loop", "LOOP"),
      keytrack (c, "sample_keytrack", "KEYTRACK"),
      destination (c, "sample_destination"),
      transpose (c, "sample_transpose", "Pitch"),
      pan (c, "sample_pan", "Pan"),
      level (c, "sample_level", "Level")
{
    loadButton.setTooltip ("Load a .wav / .aif sample into the noise oscillator");
    loadButton.onClick = [this] { loadSample(); };
    loop.setTooltip ("Loop the sample");
    keytrack.setTooltip ("Sample pitch follows the played note");
    destination.setTooltip ("Where the noise goes: filter 1, filter 2, both or straight to the effects");

    for (auto* comp : std::initializer_list<juce::Component*> { &power, &loop, &keytrack, &loadButton, &destination, &transpose, &pan, &level })
        addAndMakeVisible (comp);

    const std::pair<const char*, const char*> sources[] {
        { "random_1", "Random 1" }, { "random_2", "Random 2" }, { "random_3", "Random 3" }, { "random_4", "Random 4" },
        { "velocity", "Velocity" }, { "note", "Note" }, { "mod_wheel", "Mod Wheel" }, { "aftertouch", "Aftertouch" } };
    for (const auto& [source, label] : sources)
        addAndMakeVisible (chips.add (new SourceChip (ctx, source, label)));
}

void NoisePanel::loadSample()
{
    chooser = std::make_unique<juce::FileChooser> ("Load sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
    juce::Component::SafePointer<NoisePanel> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File())
            return;
        juce::String error;
        if (! safe->ctx.proc.loadSampleFile (fc.getResult(), error))
        {
            if (safe->ctx.toast) safe->ctx.toast (error);
            return;
        }
        safe->ctx.proc.setControlFromUi ("sample_on", 1.0f);
        if (safe->ctx.toast) safe->ctx.toast ("Loaded " + fc.getResult().getFileName() + " into NOISE");
    });
}

void NoisePanel::tick()
{
    if (auto* sample = ctx.proc.getSample())
    {
        const auto name = juce::String (sample->getName());
        if (name != sampleName)
        {
            sampleName = name;
            repaint (0, 0, getWidth(), 44);
        }
    }
    const bool on = ctx.proc.getControlValue ("sample_on") >= 0.5f;
    if (on != shownOn)
    {
        shownOn = on;
        dim ({ &loop, &keytrack, &destination, &transpose, &pan, &level }, ! on);
    }
}

void NoisePanel::resized()
{
    power.setBounds (76, 12, 44, 28);
    loadButton.setBounds (getWidth() - 12 - 60, 12, 60, 28);
    layoutKnobRow ({ 4, 46, 220, smallKnob }, { &transpose, &pan, &level }, smallKnob);
    const int x = 232, w = getWidth() - x - 12;
    loop.setBounds (x, 48, w, 24);
    keytrack.setBounds (x, 76, w, 24);
    destination.setBounds (x, 104, w, 24);

    const int chipW = (getWidth() - 24 - 3 * 6) / 4;
    for (int i = 0; i < chips.size(); ++i)
        chips[i]->setBounds (12 + (i % 4) * (chipW + 6), 160 + (i / 4) * 32, chipW, 26);
}

void NoisePanel::paint (juce::Graphics& g)
{
    const auto& t = LookAndFeel::theme (*this);
    drawPanelTitle (g, t, "NOISE", { 16, 12, 60, 28 });
    g.setColour (t.textPrimary.withAlpha (shownOn ? 0.85f : 0.4f));
    g.setFont (LookAndFeel::font (11.0f, true));
    g.drawFittedText (sampleName.isNotEmpty() ? sampleName : juce::String ("White Noise"),
                      juce::Rectangle<int> (128, 12, getWidth() - 128 - 80, 28), juce::Justification::centredLeft, 1, 0.7f);
    drawPanelTitle (g, t, "SOURCES  (DRAG ONTO A KNOB)", { 16, 136, getWidth() - 32, 18 });
}

//==============================================================================
SynthPage::SynthPage (UiContext& c) : osc (c), wavetable (c), filter (c), envelope (c), lfo (c), noise (c)
{
    for (auto* comp : std::initializer_list<juce::Component*> { &osc, &wavetable, &filter, &envelope, &lfo, &noise })
        addAndMakeVisible (comp);
    osc.onSelect = [this] (int i) { wavetable.setOscillator (i); };
    osc.select (0);
    wavetable.setOscillator (0);
    filter.select (0);
    envelope.select (0);
    lfo.select (0);
}

void SynthPage::tick()
{
    osc.tick();
    wavetable.tick();
    filter.tick();
    envelope.tick();
    lfo.tick();
    noise.tick();
}

void SynthPage::resized()
{
    // Two rows of three panels (352 x 244), 16 px gaps
    const int w = (getWidth() - 32) / 3, h = (getHeight() - 16) / 2;
    osc.setBounds (0, 0, w, h);
    wavetable.setBounds (w + 16, 0, w, h);
    filter.setBounds (2 * (w + 16), 0, getWidth() - 2 * (w + 16), h);
    envelope.setBounds (0, h + 16, w, getHeight() - h - 16);
    lfo.setBounds (w + 16, h + 16, w, getHeight() - h - 16);
    noise.setBounds (2 * (w + 16), h + 16, getWidth() - 2 * (w + 16), getHeight() - h - 16);
}

std::vector<juce::Rectangle<float>> SynthPage::panels() const
{
    std::vector<juce::Rectangle<float>> out;
    for (auto* c : std::initializer_list<const juce::Component*> { &osc, &wavetable, &filter, &envelope, &lfo, &noise })
        out.push_back (c->getBounds().translated (getX(), getY()).toFloat());
    return out;
}
}
