#pragma once

#include "Widgets.h"

namespace flux::ui
{
/** Magnitude response of one filter, measured by running an impulse through a
    FilterEngine (so every one of the 38 modes is drawn exactly as it sounds). */
class FilterResponse final : public juce::Component
{
public:
    FilterResponse (EditorContext&, int filter);
    void paint (juce::Graphics&) override;
    void update();

private:
    void compute();

    EditorContext& ctx;
    int filter;
    std::array<float, 6> key { -1, -1, -1, -1, -1, -1 };
    std::vector<float> magnitudes;   // dB, log-spaced 20 Hz .. 20 kHz
    float liveCutoff = -1.0f;
    FilterEngine engine;
    juce::dsp::FFT fft { 12 };
};

class FilterPanel final : public GlassPanel
{
public:
    FilterPanel (EditorContext&, int filter);
    void resized() override;
    void update() { response.update(); }

private:
    EditorContext& ctx;
    int filter;
    ParamToggle power;
    ParamCombo type;
    std::unique_ptr<ParamCombo> routing;
    FilterResponse response;
    FluxKnob cutoff, resonance, drive, morph, mix, keytrack;
    ParamListener typeListener;
};

class VoicePanel final : public GlassPanel
{
public:
    explicit VoicePanel (EditorContext&);
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void update();

private:
    EditorContext& ctx;
    ParamCombo mode, glideMode;
    FluxKnob polyphony, glide, bend, velocity, tune;
    int shownVoices = -1;
};
}
