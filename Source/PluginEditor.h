#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UI/Widgets.h"
#include "UI/OscillatorPanel.h"
#include "UI/FilterPanel.h"
#include "UI/ModulatorPanels.h"
#include "UI/ModMatrixPanel.h"
#include "UI/EffectsPanel.h"
#include "UI/PresetBrowser.h"
#include "UI/LookAndFeel/ThemeToggle.h"

/** Preferences shared by all instances (theme, glass amount, window size). */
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
    double shownAt = 0;
    float alpha = 0;
};

/** The SYNTH page: oscillators, filters, voice, envelopes, LFOs and a keyboard. */
class SynthPage final : public juce::Component, private juce::MidiKeyboardState::Listener
{
public:
    explicit SynthPage (EditorContext&);
    ~SynthPage() override;
    void resized() override;
    void update();
    juce::MidiKeyboardComponent& getKeyboard() { return keyboard; }

private:
    void handleNoteOn (juce::MidiKeyboardState*, int, int note, float) override  { ctx.proc.addUiNote (note, true); }
    void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override { ctx.proc.addUiNote (note, false); }

    EditorContext& ctx;
    OscillatorPanel oscA, oscB;
    CompactOscillatorPanel oscC;
    SubPanel sub;
    NoisePanel noise;
    FilterPanel filterA, filterB;
    VoicePanel voice;
    EnvelopePanel envelopes;
    LfoPanel lfos;
    juce::MidiKeyboardState keyboardState;
    juce::MidiKeyboardComponent keyboard { keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard };
};

/** The whole interface at its design size; the editor scales it to the window. */
class FluxView final : public juce::Component, public juce::DragAndDropContainer,
                       public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    static constexpr int designWidth = 1100, designHeight = 768;

    explicit FluxView (FluxProcessor&);
    ~FluxView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    std::function<void (float)> onScaleChosen;

private:
    enum Page { pageSynth, pageMatrix, pageFx };

    void timerCallback() override;
    void showPage (int);
    void applyTheme();
    bool isLightMode() const;
    float glassAmount() const;
    void showSettingsMenu();
    void renameMacro (int);
    void refreshAfterPatchChange();

    void loadEntry (const PresetEntry&);
    void loadFile (const juce::File&);
    void loadPatch (const Patch&, const juce::String& source);
    void stepPreset (int delta);
    void savePreset();
    void importPreset();
    void showImportLog();
    void showToast (const juce::String& s) { toast.show (s); }

    FluxProcessor& proc;
    juce::SharedResourcePointer<FluxUserSettings> settings;
    VoxWaveLookAndFeel lookAndFeel;
    EditorContext ctx;

    // top bar
    PillButton prevButton { "<" }, nextButton { ">" }, presetButton { "Init" }, saveButton { "SAVE" }, logButton { "!" };
    std::array<std::unique_ptr<ModSourceChip>, numMacros> macroChips;
    std::array<std::unique_ptr<FluxKnob>, numMacros> macroKnobs;
    PillButton synthTab { "SYNTH" }, matrixTab { "MATRIX" }, fxTab { "FX" };
    ThemeToggle themeButton;
    PillButton settingsButton { "..." };
    FluxKnob masterVolume;

    // pages
    SynthPage synthPage;
    ModMatrixPanel matrixPanel;
    EffectsPanel effectsPanel;
    int page = pageSynth;

    PresetBrowser browser;
    Toast toast;
    juce::TooltipWindow tooltipWindow { this, 700 };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::StringArray lastImportLog;
    juce::String lastImportSource;
    int shownPatchVersion = -1, shownStructureVersion = -1;
    float meterLevel = 0;
    juce::Rectangle<int> topBar, meterArea, logoArea;

    LinearAnimation themeBlend { 200.0 };
    float shownGlass = -1;
    juce::Image background;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluxView)
};
}

class FluxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit FluxEditor (FluxProcessor&);
    ~FluxEditor() override;
    void resized() override;

private:
    juce::SharedResourcePointer<FluxUserSettings> settings;
    flux::ui::FluxView view;
    bool rememberSize = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FluxEditor)
};
