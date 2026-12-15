#include "FilterPanel.h"

namespace flux::ui
{
namespace
{
    juce::String filterId (int f, const juce::String& field) { return juce::String ("filter_") + (f == 0 ? "a_" : "b_") + field; }
    constexpr int numPoints = 96;
    constexpr double measureRate = 48000.0;
}

FilterResponse::FilterResponse (EditorContext& c, int f) : ctx (c), filter (f)
{
    engine.prepare (measureRate);
    magnitudes.assign (numPoints, 0.0f);
    setInterceptsMouseClicks (false, false);
}

void FilterResponse::update()
{
    const auto& R = reg();
    const std::array<float, 6> k {
        paramValue (ctx.apvts, R[R.filter (filter, filtType)].id), paramValue (ctx.apvts, R[R.filter (filter, filtCutoff)].id),
        paramValue (ctx.apvts, R[R.filter (filter, filtResonance)].id), paramValue (ctx.apvts, R[R.filter (filter, filtMorph)].id),
        paramValue (ctx.apvts, R[R.filter (filter, filtMix)].id), paramValue (ctx.apvts, R[R.filter (filter, filtOn)].id) };

    if (k != key)
    {
        key = k;
        compute();
        repaint();
    }

    const float live = ctx.proc.ui.modulatedNorm[(size_t) R.filter (filter, filtCutoff)].load();
    if (std::abs (live - liveCutoff) > 0.002f)
    {
        liveCutoff = live;
        repaint();
    }
}

void FilterResponse::compute()
{
    const int size = 1 << 12;
    std::vector<float> data ((size_t) size * 2, 0.0f);
    engine.reset();
    engine.setParams ((int) key[0], key[1], key[1], key[2], 0.0f, key[3]);

    const float impulse = 0.05f;   // small: keeps the non-linear modes in their linear range
    for (int i = 0; i < size; ++i)
    {
        float l = i == 0 ? impulse : 0.0f, r = l;
        if (i % 32 == 0) engine.setParams ((int) key[0], key[1], key[1], key[2], 0.0f, key[3]);
        engine.process (l, r);
        const float dry = i == 0 ? impulse : 0.0f;
        data[(size_t) i] = (dry + key[4] * (l - dry)) / impulse;
    }
    fft.performFrequencyOnlyForwardTransform (data.data(), true);

    for (int p = 0; p < numPoints; ++p)
    {
        const double hz = 20.0 * std::pow (1000.0, (double) p / (numPoints - 1));
        const double bin = hz / measureRate * size;
        const int b0 = juce::jlimit (0, size / 2 - 1, (int) bin);
        const float f = (float) (bin - b0);
        const float m = data[(size_t) b0] + f * (data[(size_t) b0 + 1] - data[(size_t) b0]);
        magnitudes[(size_t) p] = juce::Decibels::gainToDecibels (m, -60.0f);
    }
}

void FilterResponse::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto b = getLocalBounds().toFloat();
    g.setColour (t.meterBackground);
    g.fillRoundedRectangle (b, 7.0f);
    g.setColour (t.panelBorder);
    g.drawRoundedRectangle (b.reduced (0.5f), 7.0f, 1.0f);

    const auto area = b.reduced (3.0f, 5.0f);
    auto yFor = [&area] (float db) { return area.getY() + area.getHeight() * (1.0f - (jlimit (-36.0f, 18.0f, db) + 36.0f) / 54.0f); };

    g.setColour (t.textInactive);
    g.drawHorizontalLine (roundToInt (yFor (0.0f)), area.getX(), area.getRight());

    Path p;
    for (int i = 0; i < numPoints; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / (float) (numPoints - 1);
        const float y = yFor (magnitudes[(size_t) i]);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    const bool on = key[5] >= 0.5f;
    Path fill (p);
    fill.lineTo (area.getRight(), area.getBottom());
    fill.lineTo (area.getX(), area.getBottom());
    fill.closeSubPath();
    g.setColour ((on ? t.accent : t.textInactive).withAlpha (0.14f));
    g.fillPath (fill);
    g.setColour (on ? t.accent : t.textInactive);
    g.strokePath (p, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));

    // Live (modulated) cutoff
    if (liveCutoff >= 0.0f && on)
    {
        const auto& def = reg()[reg().filter (filter, filtCutoff)];
        const float hz = def.denormalise (liveCutoff);
        const float x = area.getX() + area.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f);
        g.setColour (t.textPrimary.withAlpha (0.5f));
        g.drawVerticalLine (roundToInt (x), area.getY(), area.getBottom());
    }
}

//==============================================================================
FilterPanel::FilterPanel (EditorContext& c, int f)
    : GlassPanel (f == 0 ? "FILTER A" : "FILTER B"), ctx (c), filter (f),
      power (c, filterId (f, "on")), type (c, filterId (f, "type")), response (c, f),
      cutoff (c, filterId (f, "cutoff")), resonance (c, filterId (f, "resonance")), drive (c, filterId (f, "drive")),
      morph (c, filterId (f, "morph")), mix (c, filterId (f, "mix")), keytrack (c, filterId (f, "keytrack")),
      typeListener (c.apvts, { filterId (f, "type") }, [this]
      {
          morph.setTooltip (FilterEngine::describeMorph ((int) paramValue (ctx.apvts, filterId (filter, "type"))));
      })
{
    titleIndent = 34;
    for (auto* comp : std::initializer_list<juce::Component*> { &power, &type, &response, &cutoff, &resonance, &drive, &morph, &mix, &keytrack })
        addAndMakeVisible (comp);

    if (f == 0)
    {
        routing = std::make_unique<ParamCombo> (c, "filter_routing");
        routing->setTooltip ("Serial: A into B.  Parallel: A and B side by side.  Split: OSC A > Filter A, OSC B > Filter B.");
        addAndMakeVisible (*routing);
    }
    morph.setTooltip (FilterEngine::describeMorph ((int) paramValue (ctx.apvts, filterId (filter, "type"))));
}

void FilterPanel::resized()
{
    auto header = getHeaderArea();
    power.setBounds (header.removeFromLeft (26).withSizeKeepingCentre (18, 18).translated (6, 0));
    header.removeFromLeft (68);
    if (routing != nullptr)
    {
        routing->setBounds (header.removeFromRight (72).reduced (0, 2));
        header.removeFromRight (4);
    }
    type.setBounds (header.removeFromLeft (124).reduced (0, 2));

    auto content = getContentArea();
    response.setBounds (content.removeFromLeft (92).withTrimmedBottom (2));
    content.removeFromLeft (4);
    layoutRow (content, { &cutoff, &resonance, &drive, &morph, &mix, &keytrack }, 40);
}

//==============================================================================
VoicePanel::VoicePanel (EditorContext& c)
    : GlassPanel ("VOICE"), ctx (c), mode (c, "voice_mode"), glideMode (c, "glide_mode", { "Glide: Always", "Glide: Legato" }),
      polyphony (c, "polyphony"), glide (c, "glide"), bend (c, "pitch_bend_range"), velocity (c, "velocity"), tune (c, "tune")
{
    for (auto* comp : std::initializer_list<juce::Component*> { &mode, &glideMode, &polyphony, &glide, &bend, &velocity, &tune })
        addAndMakeVisible (comp);
}

void VoicePanel::resized()
{
    auto header = getHeaderArea();
    header.removeFromLeft (60);
    glideMode.setBounds (header.removeFromRight (100).reduced (0, 2));
    header.removeFromRight (4);
    mode.setBounds (header.removeFromRight (70).reduced (0, 2));

    auto content = getContentArea().withTrimmedTop (4);
    content.removeFromRight (56);   // voice activity
    layoutRow (content, { &polyphony, &glide, &bend, &velocity, &tune }, 44);
}

void VoicePanel::update()
{
    const int v = ctx.proc.ui.activeVoices.load();
    if (v != shownVoices)
    {
        shownVoices = v;
        repaint (getLocalBounds().removeFromRight (64));
    }
}

void VoicePanel::paintOverChildren (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    auto area = getContentArea().removeFromRight (52).withTrimmedTop (6).toFloat();
    const int maxVoices = juce::jmax (1, (int) paramValue (ctx.apvts, "polyphony"));
    const int v = juce::jmax (0, shownVoices);

    g.setFont (Font::font (9.0f, true, 0.6f));
    g.setColour (t.textSecondary);
    g.drawText ("ACTIVE", area.removeFromTop (12.0f), juce::Justification::centred);
    g.setColour (v > 0 ? t.accent : t.textSecondary);
    g.setFont (Font::font (20.0f, true));
    g.drawText (juce::String (v), area.removeFromTop (28.0f), juce::Justification::centred);
    g.setColour (t.textInactive);
    g.setFont (Font::font (9.0f, true));
    g.drawText ("of " + juce::String (maxVoices), area.removeFromTop (12.0f), juce::Justification::centred);
}
}
