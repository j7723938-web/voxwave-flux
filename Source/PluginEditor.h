#pragma once

#include "PluginProcessor.h"
#include "Presets/PresetLibrary.h"
#include "UI/SynthPage.h"
#include "UI/EffectsPage.h"

/** Preferences shared by all instances (theme, window size). */
struct FluxUserSettings
{
    FluxUserSettings();
    juce::PropertiesFile file;
};

//==============================================================================
/** Paint statistics of the editor (message thread only; read by --ui-bench). */
struct FluxPaintStats
{
    int frames = 0;
    double totalMs = 0.0, maxMs = 0.0;
    void reset() { frames = 0; totalMs = maxMs = 0.0; }
};
FluxPaintStats& fluxPaintStats();

namespace flux::ui
{
class WaveEditor;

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

/** Sun / moon button, cross-fades with the theme (as in the 808 Enhancer). */
class ThemeToggle final : public juce::Button
{
public:
    ThemeToggle() : juce::Button ("Theme") {}
    void setBlend (float b) { if (! juce::exactlyEqual (blend, b)) { blend = b; repaint(); } }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    float blend = 0.0f;
};

/** OUT level meter (L/R bars, green -> yellow -> red, peak hold). */
class OutMeter final : public juce::Component
{
public:
    void push (float left, float right);    // linear peaks since the last call
    void paint (juce::Graphics&) override;

private:
    static constexpr float minDb = -48.0f;
    static float proportion (float db) noexcept { return juce::jlimit (0.0f, 1.0f, (db - minDb) / -minDb); }
    std::array<float, 2> level { minDb, minDb }, hold { minDb, minDb };
    std::array<int, 2> holdAge { 0, 0 };
};

//==============================================================================
/** The whole interface at its design size; the editor scales it.

      header:  SYNTH | EFFECTS | MATRIX     VOXWAVE FLUX     < preset >  SAVE LOAD  theme
      content: the selected page (or the wave editor on top of it)
      footer:  macros 1-4, voices / CPU, glide, voices, volume, OUT meter

    Background, panels and shadows are drawn once into a cached image; the
    controls repaint only when their value changes. */
class FluxView final : public juce::Component,
                       public juce::DragAndDropContainer,
                       public juce::FileDragAndDropTarget
{
public:
    static constexpr int designWidth = 1120, designHeight = 720;

    explicit FluxView (FluxProcessor&);
    ~FluxView() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    void dragOperationStarted (const juce::DragAndDropTarget::SourceDetails&) override;
    void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override;

    void showPage (int page);
    int currentPage() const noexcept { return page; }
    void openWaveEditor (int osc);
    void closeWaveEditor();
    bool isWaveEditorOpen() const noexcept { return waveEditor != nullptr; }
    WaveEditor* getWaveEditor() const noexcept { return waveEditor.get(); }

    /** One UI frame (called on vertical blank; public for the benchmark). */
    void tick();

    UiContext ctx;

private:
    bool isLightMode() const;
    void applyTheme();
    void renderStaticLayer (float scale);
    void paintLogo (juce::Graphics&) const;
    std::vector<juce::Rectangle<float>> panelRects() const;

    void showWavetableMenu (int osc);
    void loadWavetableFile (int osc, const juce::File&);
    void loadSampleFile (const juce::File&);

    void scanPresets();
    void showPresetMenu();
    int currentPresetIndex() const;
    void loadPresetEntry (int index);
    void stepPreset (int delta);
    void loadFromFile();
    void loadFile (const juce::File&);
    void savePreset();
    void afterLoad (const juce::String& source);
    void updateStatus();

    FluxProcessor& proc;
    juce::SharedResourcePointer<FluxUserSettings> settings;
    LookAndFeel lookAndFeel;

    SegmentBar tabs { { "SYNTH", "EFFECTS", "MATRIX" } };
    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetButton, saveButton { "SAVE" }, loadButton { "LOAD" },
                     notesButton { "!" };
    ThemeToggle themeButton;

    SynthPage synth;
    EffectsPage effects;
    MatrixPage matrix;
    std::unique_ptr<WaveEditor> waveEditor;

    std::array<std::unique_ptr<Knob>, vital::kNumMacros> macros;
    juce::OwnedArray<SourceChip> macroHandles;
    Knob glide, polyphony, volume;
    OutMeter meter;

    Toast toast;
    juce::TooltipWindow tooltipWindow { this, 700 };
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::VBlankAttachment> vblank;

    juce::Rectangle<int> headerArea, contentArea, footerArea, statusArea;
    juce::Image staticLayer;
    float staticLayerScale = 0.0f;
    float staticLayerBlend = -1.0f;

    std::vector<PresetEntry> presets;
    bool scanning = false, rescanWanted = false;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    int page = 0, selectedOsc = 0, shownStateVersion = -1, frameCounter = 0;
    juce::String statusLine, shownPresetName;
    LinearAnimation themeBlend { 200.0 };
    double paintStarted = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluxView)
};
}

//==============================================================================
class FluxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit FluxEditor (FluxProcessor&);
    ~FluxEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;
    flux::ui::FluxView& getView() noexcept { return view; }

private:
    juce::SharedResourcePointer<FluxUserSettings> settings;
    flux::ui::FluxView view;
    bool rememberSize = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluxEditor)
};
