#pragma once

#include "PluginProcessor.h"
#include "Presets/PresetLibrary.h"
#include "UI/EngineControls.h"
#include "UI/Panels.h"
#include "UI/WavetableView.h"
#include "UI/ModMatrix.h"
#include "UI/EffectsRack.h"

/** Preferences shared by all instances (theme, window size). */
struct FluxUserSettings
{
    FluxUserSettings();
    juce::PropertiesFile file;
};

namespace flux::ui
{
/** Short message at the bottom of the window that fades out. */
class Toast final : public juce::Component, private juce::Timer
{
public:
    Toast() { setInterceptsMouseClicks (false, false); }
    void show (const juce::String&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    juce::String text;
    double shownAt = 0.0;
    float alpha = 0.0f;
};

//==============================================================================
/** The whole interface at its design size (8 px grid); the editor scales it.

      header:  preset bar | VOXWAVE FLUX logo | theme
      row 1:   OSC 1-3 | wavetable display | FILTER 1-2
      row 2:   ENVELOPE | LFO | MATRIX / EFFECTS
      status:  macros, voices, CPU, glide, polyphony, volume */
class FluxView final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    static constexpr int designWidth = 1120, designHeight = 720;

    explicit FluxView (FluxProcessor&);
    ~FluxView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    std::function<void (const VoxWaveTheme&)> onThemeChanged;
    void applyTheme();

private:
    void timerCallback() override;

    bool isLightMode() const;
    void selectOscillator (int);
    void showWavetableMenu (int osc);
    void loadWavetableFile (int osc, const juce::File&);
    void showRightPage (int page);

    void refreshPresetList();
    void presetSelected();
    void stepPreset (int delta);
    void loadFromFile();
    void loadFile (const juce::File&);
    void savePreset();
    void afterLoad (const juce::String& source);

    FluxProcessor& proc;
    juce::SharedResourcePointer<FluxUserSettings> settings;
    VoxWaveLookAndFeel lookAndFeel;
    UiContext ctx;

    voxwave::GlassLogo logo { "Flux" };
    voxwave::GlassPresetBar presetBar;
    juce::ComboBox& presetBox = presetBar.presetBox;
    ThemeToggle themeButton;
    voxwave::GlassButton logButton { "!", 8.0f };

    std::array<std::unique_ptr<OscillatorPanel>, vital::kNumOscillators> oscPanels;
    voxwave::GlassPanel tablePanel;
    TabStrip oscTabs { "OSC", vital::kNumOscillators };
    WavetableView wavetable;
    std::array<std::unique_ptr<FilterPanel>, 2> filterPanels;

    EnvelopePanel envelopes;
    LfoPanel lfos;
    voxwave::GlassPanel rightPanel;
    voxwave::GlassButton matrixTab { "MATRIX", 6.0f }, effectsTab { "EFFECTS", 6.0f };
    ModMatrix matrix;
    EffectsRack effects;

    voxwave::GlassPanel statusPanel;
    std::array<std::unique_ptr<EngineKnob>, vital::kNumMacros> macros;
    EngineKnob glide, polyphony, volume;
    juce::Rectangle<int> statusText;

    Toast toast;
    juce::TooltipWindow tooltipWindow { this, 700 };
    std::unique_ptr<juce::FileChooser> chooser;

    std::vector<PresetEntry> presets;
    int shownStateVersion = -1, statusCounter = 0, selectedOsc = 0, rightPage = 0;
    juce::String statusLine;
    LinearAnimation themeBlend { 200.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluxView)
};
}

//==============================================================================
class FluxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit FluxEditor (FluxProcessor&);
    ~FluxEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::SharedResourcePointer<FluxUserSettings> settings;
    voxwave::LiquidGlass glass;
    flux::ui::FluxView view;
    bool rememberSize = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluxEditor)
};
