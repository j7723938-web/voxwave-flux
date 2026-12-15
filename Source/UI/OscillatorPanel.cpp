#include "OscillatorPanel.h"
#include "../DSP/FactoryWavetables.h"

namespace flux::ui
{
namespace
{
    juce::String oscName (int o) { return "OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + o)); }
    juce::String oscId (int o, const juce::String& field) { return "osc_" + juce::String::charToString ((juce::juce_wchar) ('a' + o)) + "_" + field; }

    const juce::StringArray destShort { "Filter A", "Filter B", "A + B", "Direct" };
}

//==============================================================================
WavetableSelector::WavetableSelector (EditorContext& c, int o) : ctx (c), osc (o)
{
    update();
}

void WavetableSelector::update()
{
    const auto t = ctx.proc.getWavetable (osc);
    const auto n = t != nullptr ? t->getName() : juce::String ("-");
    if (n != name)
    {
        name = n;
        repaint();
    }
}

void WavetableSelector::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool hover = isMouseOver();
    g.setColour (hover ? t.knobBody.withMultipliedAlpha (1.5f) : t.knobBody);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (hover ? t.accent.withAlpha (0.6f) : t.panelBorder);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    // < > arrows on the sides
    g.setColour (t.textSecondary);
    g.setFont (Font::font (11.0f, true));
    g.drawText ("<", r.removeFromLeft (16.0f), juce::Justification::centred);
    g.drawText (">", r.removeFromRight (16.0f), juce::Justification::centred);
    g.setColour (t.textPrimary);
    g.setFont (Font::font (10.5f, true));
    g.drawFittedText (name, r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void WavetableSelector::step (int delta)
{
    const auto& list = factoryWavetables();
    int index = findFactoryWavetableIndex (name);
    index = index < 0 ? 0 : (index + delta + (int) list.size()) % (int) list.size();
    ctx.proc.setWavetable (osc, createFactoryWavetable (index));
    update();
}

void WavetableSelector::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasClicked())
        return;
    if (e.x < 16) { step (-1); return; }
    if (e.x > getWidth() - 16) { step (1); return; }

    juce::PopupMenu menu;
    const auto& list = factoryWavetables();
    for (const auto& cat : factoryWavetableCategories())
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].category == cat)
                sub.addItem (1 + (int) i, list[i].name, true, list[i].name == name);
        menu.addSubMenu (cat, sub);
    }
    menu.addSeparator();
    menu.addItem (1000, "Import .wav as wavetable...");
    menu.addItem (1001, "Export wavetable as .wav...");

    juce::Component::SafePointer<WavetableSelector> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int result)
    {
        if (safe == nullptr || result == 0) return;
        auto& self = *safe;
        if (result >= 1 && result < 1000)
        {
            self.ctx.proc.setWavetable (self.osc, createFactoryWavetable (result - 1));
            self.update();
        }
        else if (result == 1000)
        {
            self.chooser = std::make_unique<juce::FileChooser> ("Import wavetable", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
            self.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                       [safe] (const juce::FileChooser& fc)
            {
                if (safe == nullptr || fc.getResult() == juce::File()) return;
                juce::String error;
                if (auto t = WavetableData::fromFile (fc.getResult(), error))
                {
                    safe->ctx.proc.setWavetable (safe->osc, t);
                    if (safe->ctx.toast) safe->ctx.toast ("Imported \"" + t->getName() + "\" (" + juce::String (t->getNumFrames()) + " frames)");
                    safe->update();
                }
                else if (safe->ctx.toast)
                    safe->ctx.toast (error);
            });
        }
        else if (result == 1001)
        {
            const auto table = self.ctx.proc.getWavetable (self.osc);
            if (table == nullptr) return;
            self.chooser = std::make_unique<juce::FileChooser> ("Export wavetable",
                juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (table->getName() + ".wav"), "*.wav");
            self.chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                       [safe, table] (const juce::FileChooser& fc)
            {
                if (safe == nullptr || fc.getResult() == juce::File()) return;
                const auto wav = table->toWav();
                const bool ok = fc.getResult().replaceWithData (wav.getData(), wav.getSize());
                if (safe->ctx.toast) safe->ctx.toast (ok ? "Wavetable exported." : "Could not write the file.");
            });
        }
    });
}

//==============================================================================
OscillatorPanel::OscillatorPanel (EditorContext& c, int o)
    : GlassPanel (oscName (o)), ctx (c), osc (o),
      power (c, oscId (o, "on")), selector (c, o), display (c, o),
      specMode (c, oscId (o, "spectral_mode")), warpMode (c, oscId (o, "warp_mode")),
      warpSource (c, oscId (o, "warp_source")), destination (c, oscId (o, "destination"), destShort),
      wtPos (c, oscId (o, "wt_position")), level (c, oscId (o, "level")), pan (c, oscId (o, "pan")),
      octave (c, oscId (o, "octave")), semi (c, oscId (o, "semi")), fine (c, oscId (o, "fine")), phase (c, oscId (o, "phase")),
      unison (c, oscId (o, "unison_voices")), detune (c, oscId (o, "unison_detune")), blend (c, oscId (o, "unison_blend")),
      spread (c, oscId (o, "unison_spread")), randPhase (c, oscId (o, "random_phase"), "RAND"),
      specAmt (c, oscId (o, "spectral_amount")), warpAmt (c, oscId (o, "warp_amount"))
{
    titleIndent = 34;
    setInterceptsMouseClicks (false, true);
    for (auto* comp : std::initializer_list<juce::Component*> { &power, &selector, &display, &specMode, &warpMode, &warpSource, &destination,
                                                                &wtPos, &level, &pan, &octave, &semi, &fine, &phase,
                                                                &unison, &detune, &blend, &spread, &randPhase, &specAmt, &warpAmt })
        addAndMakeVisible (comp);
    specMode.setTooltip ("Spectral warp: reshapes the harmonics of the wavetable");
    warpMode.setTooltip ("Waveform warp: bends the phase / shape of the cycle");
    warpSource.setTooltip ("Modulator for the FM / AM / RM warp modes");
    destination.setTooltip ("Where this oscillator goes: filters or straight to the effects");
}

void OscillatorPanel::resized()
{
    auto header = getHeaderArea();
    power.setBounds (header.removeFromLeft (26).withSizeKeepingCentre (18, 18).translated (6, 0));
    header.removeFromLeft (52);
    destination.setBounds (header.removeFromRight (78).reduced (0, 2));
    header.removeFromRight (6);
    selector.setBounds (header.reduced (2, 2));

    auto content = getContentArea();
    display.setBounds (content.removeFromTop (78));
    content.removeFromTop (5);
    auto combos = content.removeFromTop (19);
    const int cw = (combos.getWidth() - 12) / 4;
    specMode.setBounds (combos.removeFromLeft (cw + 10));
    combos.removeFromLeft (4);
    warpMode.setBounds (combos.removeFromLeft (cw - 2));
    combos.removeFromLeft (4);
    warpSource.setBounds (combos.removeFromLeft (cw - 8));
    combos.removeFromLeft (4);
    content.removeFromTop (3);

    const int rowH = content.getHeight() / 2;
    layoutRow (content.removeFromTop (rowH), { &wtPos, &level, &pan, &octave, &semi, &fine, &phase }, 44);
    layoutRow (content, { &unison, &detune, &blend, &spread, &randPhase, &specAmt, &warpAmt }, 44);
}

void OscillatorPanel::update()
{
    selector.update();
    display.update();
}

//==============================================================================
CompactOscillatorPanel::CompactOscillatorPanel (EditorContext& c, int o)
    : GlassPanel (oscName (o)), ctx (c), osc (o), power (c, oscId (o, "on")), selector (c, o),
      destination (c, oscId (o, "destination"), destShort), display (c, o, true),
      wtPos (c, oscId (o, "wt_position")), level (c, oscId (o, "level")), pan (c, oscId (o, "pan")),
      octave (c, oscId (o, "octave")), semi (c, oscId (o, "semi")), fine (c, oscId (o, "fine")),
      unison (c, oscId (o, "unison_voices"), "UNI"), detune (c, oscId (o, "unison_detune")),
      blend (c, oscId (o, "unison_blend")), warpAmt (c, oscId (o, "warp_amount")),
      warpMode (c, oscId (o, "warp_mode"))
{
    titleIndent = 34;
    for (auto* comp : std::initializer_list<juce::Component*> { &power, &selector, &destination, &display, &wtPos, &level, &pan,
                                                                &octave, &semi, &fine, &unison, &detune, &blend, &warpAmt, &warpMode })
        addAndMakeVisible (comp);
}

void CompactOscillatorPanel::resized()
{
    auto header = getHeaderArea();
    power.setBounds (header.removeFromLeft (26).withSizeKeepingCentre (18, 18).translated (6, 0));
    header.removeFromLeft (52);
    destination.setBounds (header.removeFromRight (70).reduced (0, 2));
    header.removeFromRight (4);
    warpMode.setBounds (header.removeFromRight (72).reduced (0, 2));
    header.removeFromRight (4);
    selector.setBounds (header.reduced (2, 2));

    auto content = getContentArea();
    display.setBounds (content.removeFromLeft (76).withTrimmedBottom (2));
    content.removeFromLeft (4);
    const int rowH = content.getHeight() / 2;
    layoutRow (content.removeFromTop (rowH), { &wtPos, &level, &pan, &octave, &semi }, 44);
    layoutRow (content, { &fine, &unison, &detune, &blend, &warpAmt }, 44);
}

void CompactOscillatorPanel::update()
{
    selector.update();
    display.update();
}

//==============================================================================
SubPanel::SubPanel (EditorContext& c)
    : GlassPanel ("SUB"), power (c, "sub_on"), shape (c, "sub_shape"), destination (c, "sub_destination", destShort),
      octave (c, "sub_octave"), level (c, "sub_level"), pan (c, "sub_pan")
{
    titleIndent = 34;
    for (auto* comp : std::initializer_list<juce::Component*> { &power, &shape, &destination, &octave, &level, &pan })
        addAndMakeVisible (comp);
}

void SubPanel::resized()
{
    auto header = getHeaderArea();
    power.setBounds (header.removeFromLeft (26).withSizeKeepingCentre (18, 18).translated (6, 0));
    header.removeFromLeft (40);
    shape.setBounds (header.removeFromRight (74).reduced (0, 2));

    auto content = getContentArea();
    destination.setBounds (content.removeFromBottom (19));
    content.removeFromBottom (3);
    layoutRow (content, { &octave, &level, &pan }, 44);
}

//==============================================================================
NoisePanel::NoisePanel (EditorContext& c)
    : GlassPanel ("NOISE"), ctx (c), power (c, "noise_on"), type (c, "noise_type"),
      level (c, "noise_level"), color (c, "noise_color"), pitch (c, "noise_pitch"), pan (c, "noise_pan"),
      width (c, "noise_width"), lowpass (c, "noise_lowpass"), highpass (c, "noise_highpass"),
      destination (c, "noise_destination", destShort)
{
    titleIndent = 34;
    for (auto* comp : std::initializer_list<juce::Component*> { &power, &type, &more, &level, &color, &pitch, &pan, &width, &lowpass, &highpass, &destination })
        addAndMakeVisible (comp);
    color.setTooltip ("Colour: crackle density, static rate, digital rate; for samples the start position");
    more.setTooltip ("Load a sample (.wav / .aiff), loop, key tracking");
    more.onClick = [this] { showMenu(); };
}

void NoisePanel::resized()
{
    auto header = getHeaderArea();
    power.setBounds (header.removeFromLeft (26).withSizeKeepingCentre (18, 18).translated (6, 0));
    header.removeFromLeft (46);
    more.setBounds (header.removeFromRight (24).reduced (0, 2));
    header.removeFromRight (4);
    type.setBounds (header.reduced (0, 2));

    auto content = getContentArea();
    auto bottom = content.removeFromBottom (content.getHeight() / 2);
    layoutRow (content, { &level, &color, &pitch, &pan }, 40);
    destination.setBounds (bottom.removeFromRight (62).withSizeKeepingCentre (62, 19).translated (0, -4));
    layoutRow (bottom, { &width, &lowpass, &highpass }, 40);
}

void NoisePanel::paintOverChildren (juce::Graphics& g)
{
    if ((int) paramValue (ctx.apvts, "noise_type") != noiseSample)
        return;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto s = ctx.proc.getSample();
    g.setColour (s != nullptr ? t.textSecondary : t.accent);
    g.setFont (Font::font (9.0f, true));
    g.drawText (s != nullptr ? s->name : juce::String ("drop a sample here"), getLocalBounds().withTrimmedLeft (90).removeFromTop (GlassPanel::headerHeight + 18).removeFromBottom (14),
                juce::Justification::centredLeft, true);
}

void NoisePanel::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Load sample...");
    menu.addItem (2, "Clear sample", ctx.proc.getSample() != nullptr);
    menu.addSeparator();
    menu.addItem (3, "Loop sample", true, paramValue (ctx.apvts, "noise_loop") >= 0.5f);
    menu.addItem (4, "Key tracking", true, paramValue (ctx.apvts, "noise_keytrack") >= 0.5f);

    juce::Component::SafePointer<NoisePanel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&more), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        auto toggle = [&self] (const char* id)
        {
            if (auto* p = self.ctx.apvts.getParameter (id))
                p->setValueNotifyingHost (p->getValue() >= 0.5f ? 0.0f : 1.0f);
        };
        if (r == 1)
        {
            self.chooser = std::make_unique<juce::FileChooser> ("Load sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
            self.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                       [safe] (const juce::FileChooser& fc)
            {
                if (safe != nullptr && fc.getResult() != juce::File())
                    safe->loadSample (fc.getResult());
            });
        }
        else if (r == 2) { self.ctx.proc.setSample (nullptr); self.repaint(); }
        else if (r == 3) toggle ("noise_loop");
        else if (r == 4) toggle ("noise_keytrack");
    });
}

void NoisePanel::loadSample (const juce::File& file)
{
    juce::String error;
    if (auto s = SampleData::fromFile (file, error))
    {
        ctx.proc.setSample (s);
        if (auto* p = ctx.apvts.getParameter ("noise_type"))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) noiseSample));
        if (auto* p = ctx.apvts.getParameter ("noise_on"))
            p->setValueNotifyingHost (1.0f);
        if (ctx.toast) ctx.toast ("Loaded sample \"" + s->name + "\"");
    }
    else if (ctx.toast)
        ctx.toast (error);
    repaint();
}

bool NoisePanel::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac"))
            return true;
    return false;
}

void NoisePanel::filesDropped (const juce::StringArray& files, int, int)
{
    if (! files.isEmpty())
        loadSample (juce::File (files[0]));
}
}
