#include "PluginEditor.h"
#include "Presets/VitalConvert.h"
#include "Presets/SerumToVital.h"
#include "DSP/FactoryWavetables.h"
#include "UI/WaveEditor.h"

namespace
{
    constexpr auto lightModeKey = "lightMode", editorWidthKey = "editorWidth";

    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "VoxWave Flux";
        options.filenameSuffix = "settings";
        options.folderName = "VoxWave";
        options.osxLibrarySubFolder = "Application Support";
        options.millisecondsBeforeSaving = 500;
        return options;
    }

    // Design grid (1120 x 720)
    constexpr int headerHeight = 80, contentTop = 88, contentHeight = 504, footerTop = 604, footerHeight = 104;
    constexpr int footerKnob = 64;
}

FluxUserSettings::FluxUserSettings() : file (settingsOptions()) {}

FluxPaintStats& fluxPaintStats()
{
    static FluxPaintStats stats;
    return stats;
}

namespace flux::ui
{
//==============================================================================
void Toast::show (const juce::String& message)
{
    text = message;
    shownAt = juce::Time::getMillisecondCounterHiRes();
    alpha = 1.0f;
    setVisible (true);
    toFront (false);
    repaint();
    startTimerHz (30);
}

void Toast::timerCallback()
{
    const double age = juce::Time::getMillisecondCounterHiRes() - shownAt;
    alpha = age < 2500.0 ? 1.0f : juce::jmax (0.0f, 1.0f - (float) (age - 2500.0) / 400.0f);
    if (alpha <= 0.0f)
    {
        stopTimer();
        setVisible (false);
    }
    if (age >= 2500.0)
        repaint();
}

void Toast::paint (juce::Graphics& g)
{
    const auto& t = LookAndFeel::theme (*this);
    g.setFont (LookAndFeel::font (12.0f, true));
    const int w = juce::jmin (getWidth(), juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 40);
    const auto r = getLocalBounds().withSizeKeepingCentre (w, 32).toFloat();
    g.setColour (t.popupBackground.withAlpha (0.96f * alpha));
    g.fillRoundedRectangle (r, 16.0f);
    g.setColour (t.accent.withAlpha (alpha));
    g.drawRoundedRectangle (r.reduced (0.5f), 16.0f, 1.0f);
    g.setColour (t.textPrimary.withAlpha (alpha));
    g.drawText (text, r, juce::Justification::centred);
}

//==============================================================================
void ThemeToggle::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);

    auto fill = t.knobBody;
    if (isButtonDown)      fill = fill.withMultipliedAlpha (1.6f);
    else if (isMouseOver)  fill = fill.withMultipliedAlpha (1.4f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setGradientFill (ColourGradient (t.glassHighlight.withMultipliedAlpha (0.5f), r.getX(), r.getY(),
                                       t.glassHighlight.withAlpha (0.0f), r.getX(), r.getCentreY(), false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (isMouseOver ? t.accent.withAlpha (0.6f) : t.panelBorder);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    const auto iconColour = isMouseOver ? t.textPrimary : t.textSecondary;
    const auto c = r.getCentre();
    const float size = jmin (r.getWidth(), r.getHeight());

    if (blend < 1.0f)   // moon
    {
        Graphics::ScopedSaveState s (g);
        g.addTransform (AffineTransform::rotation (-blend * MathConstants<float>::halfPi, c.x, c.y));
        g.setColour (iconColour.withMultipliedAlpha (1.0f - blend));
        const float mr = size * 0.24f;
        Path cut;
        cut.addRectangle (r.expanded (4.0f));
        cut.addEllipse (c.x - mr * 0.35f, c.y - mr * 1.35f, mr * 2.0f, mr * 2.0f);
        cut.setUsingNonZeroWinding (false);
        g.reduceClipRegion (cut);
        g.fillEllipse (c.x - mr, c.y - mr, mr * 2.0f, mr * 2.0f);
    }
    if (blend > 0.0f)   // sun
    {
        Graphics::ScopedSaveState s (g);
        g.addTransform (AffineTransform::rotation ((1.0f - blend) * MathConstants<float>::halfPi, c.x, c.y));
        g.setColour (iconColour.withMultipliedAlpha (blend));
        const float sr = size * 0.14f;
        g.fillEllipse (c.x - sr, c.y - sr, sr * 2.0f, sr * 2.0f);
        Path rays;
        for (int i = 0; i < 8; ++i)
        {
            const float a = (float) i * MathConstants<float>::twoPi / 8.0f;
            const float r1 = size * 0.23f, r2 = size * 0.31f;
            rays.startNewSubPath (c.x + r1 * std::sin (a), c.y - r1 * std::cos (a));
            rays.lineTo (c.x + r2 * std::sin (a), c.y - r2 * std::cos (a));
        }
        g.strokePath (rays, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
}

//==============================================================================
void OutMeter::push (float left, float right)
{
    bool changed = false;
    const float peaks[2] { left, right };
    for (size_t ch = 0; ch < 2; ++ch)
    {
        const float db = juce::Decibels::gainToDecibels (peaks[ch], minDb);
        const float next = db > level[ch] ? db : juce::jmax (minDb, level[ch] - 1.2f);
        changed |= std::abs (next - level[ch]) > 0.05f;
        level[ch] = next;
        if (db >= hold[ch]) { changed |= db > hold[ch] + 0.05f; hold[ch] = db; holdAge[ch] = 0; }
        else if (++holdAge[ch] > 45 && hold[ch] > minDb) { hold[ch] = juce::jmax (minDb, hold[ch] - 1.5f); changed = true; }
    }
    if (changed)
        repaint();
}

void OutMeter::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    auto r = getLocalBounds().toFloat();

    g.setFont (LookAndFeel::font (10.0f, true, 2.0f));
    g.setColour (t.textSecondary);
    g.drawText ("OUT", r.removeFromLeft (36.0f), Justification::centredLeft);

    const float maxPeak = jmax (hold[0], hold[1]);
    g.setFont (LookAndFeel::font (11.0f));
    g.setColour (maxPeak >= 0.0f ? t.meterRed : t.textPrimary);
    g.drawText (maxPeak <= minDb + 0.1f ? "-inf" : String (maxPeak, 1) + " dB", r.removeFromRight (62.0f), Justification::centredRight);

    auto bars = r.reduced (6.0f, 0.0f);
    const float barHeight = 4.0f, gap = 4.0f;
    float y = bars.getCentreY() - (2.0f * barHeight + gap) * 0.5f;
    for (size_t ch = 0; ch < 2; ++ch, y += barHeight + gap)
    {
        const Rectangle<float> bar (bars.getX(), y, bars.getWidth(), barHeight);
        g.setColour (t.meterBackground);
        g.fillRoundedRectangle (bar, 2.0f);
        if (level[ch] > minDb)
        {
            ColourGradient grad (t.meterGreen, bar.getX(), 0.0f, t.meterRed, bar.getRight(), 0.0f, false);
            grad.addColour (proportion (-12.0f), t.meterGreen);
            grad.addColour (proportion (-6.0f), t.meterYellow);
            grad.addColour (proportion (-3.0f), t.meterYellow);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * proportion (level[ch])), 2.0f);
        }
        if (hold[ch] > minDb)
        {
            const float hx = bar.getX() + bar.getWidth() * proportion (hold[ch]);
            g.setColour (hold[ch] >= -3.0f ? t.meterRed : t.textPrimary);
            g.fillRect (Rectangle<float> (hx - 1.0f, bar.getY(), 2.0f, barHeight));
        }
    }
}


//==============================================================================
/** What the last import approximated, could not convert, or could not find
    (with a CHOOSE button per missing wavetable / sample). */
class ImportNotesPanel final : public juce::Component
{
public:
    ImportNotesPanel (FluxProcessor& p, std::function<void (const juce::String&)> toastFn, std::function<void()> reload)
        : proc (p), toast (std::move (toastFn)), reloadPreset (std::move (reload))
    {
        folderButton.setTooltip ("Serum's data folder (with Tables and Noises); missing tables are looked up there");
        folderButton.onClick = [this] { chooseFolder(); };
        addAndMakeVisible (folderButton);
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
        rebuild();
        setSize (560, 420);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        folderButton.setBounds (r.removeFromBottom (28).removeFromRight (150));
        r.removeFromBottom (8);
        viewport.setBounds (r);
        layout();
    }

private:
    struct Line { juce::String text; int osc = -1; bool sample = false; juce::String reference; };

    void rebuild()
    {
        approximated.clear();
        impossible.clear();
        missing.clear();
        for (const auto& raw : proc.lastImportLog)
        {
            if (raw.startsWith ("missing-table:"))
            {
                const auto rest = raw.fromFirstOccurrenceOf ("missing-table:", false, false);
                Line l;
                l.osc = rest.upToFirstOccurrenceOf (":", false, false).getIntValue();
                l.reference = rest.fromFirstOccurrenceOf (":", false, false);
                l.text = "OSC " + juce::String (l.osc + 1) + ": wavetable \"" + l.reference + "\" not found (a sine plays)";
                missing.push_back (l);
            }
            else if (raw.startsWith ("missing-sample:"))
            {
                Line l;
                l.sample = true;
                l.reference = raw.fromFirstOccurrenceOf ("missing-sample:", false, false);
                l.text = "NOISE: sample \"" + l.reference + "\" not found (white noise plays)";
                missing.push_back (l);
            }
            else if (raw.startsWith ("impossible: "))
                impossible.add (raw.fromFirstOccurrenceOf ("impossible: ", false, false));
            else
                approximated.add (raw.startsWith ("approx: ") ? raw.fromFirstOccurrenceOf ("approx: ", false, false) : raw);
        }

        chooseButtons.clear();
        for (size_t i = 0; i < missing.size(); ++i)
        {
            auto* b = chooseButtons.add (new juce::TextButton ("CHOOSE"));
            b->setTooltip ("Pick the file yourself");
            b->onClick = [this, i] { chooseFile (missing[i]); };
            content.addAndMakeVisible (b);
        }
        content.repaint();
        layout();
    }

    void layout()
    {
        const int w = juce::jmax (100, viewport.getWidth() - 10);
        int y = 0;
        auto section = [&] (const juce::StringArray& lines) { y += 24; for (auto& l : lines) y += 18 * (1 + l.length() / 80); y += 8; };
        if (! missing.empty())
        {
            y += 24;
            for (size_t i = 0; i < missing.size(); ++i)
            {
                chooseButtons[(int) i]->setBounds (w - 80, y, 76, 24);
                y += 30;
            }
            y += 8;
        }
        section (approximated);
        section (impossible);
        content.setSize (w, juce::jmax (y, viewport.getHeight()));
        contentHeight = y;
    }

    struct Content final : juce::Component
    {
        explicit Content (ImportNotesPanel& o) : owner (o) {}
        void paint (juce::Graphics& g) override
        {
            const auto& t = LookAndFeel::theme (*this);
            int y = 0;
            const int w = getWidth();
            auto heading = [&] (const juce::String& text, juce::Colour c)
            {
                g.setFont (LookAndFeel::labelFont (10.0f));
                g.setColour (c);
                g.drawText (text, 0, y, w, 20, juce::Justification::centredLeft);
                y += 24;
            };
            auto lines = [&] (const juce::StringArray& items)
            {
                g.setFont (LookAndFeel::font (11.5f));
                g.setColour (t.textPrimary);
                for (const auto& l : items)
                {
                    const int h = 18 * (1 + l.length() / 80);
                    g.drawFittedText (juce::String (juce::CharPointer_UTF8 ("\xc2\xb7 ")) + l, 0, y, w, h, juce::Justification::topLeft, 4, 1.0f);
                    y += h;
                }
                y += 8;
            };
            if (! owner.missing.empty())
            {
                heading ("MISSING", t.accent);
                g.setFont (LookAndFeel::font (11.5f));
                for (const auto& m : owner.missing)
                {
                    g.setColour (t.textPrimary);
                    g.drawFittedText (m.text, 0, y, w - 90, 24, juce::Justification::centredLeft, 2, 1.0f);
                    y += 30;
                }
                y += 8;
            }
            heading ("APPROXIMATED  (" + juce::String (owner.approximated.size()) + ")", t.textSecondary);
            if (owner.approximated.isEmpty()) lines ({ "nothing" }); else lines (owner.approximated);
            heading ("NOT POSSIBLE  (" + juce::String (owner.impossible.size()) + ")", t.textSecondary);
            if (owner.impossible.isEmpty()) lines ({ "nothing" }); else lines (owner.impossible);
        }
        ImportNotesPanel& owner;
    };

    void chooseFile (const Line& line)
    {
        chooser = std::make_unique<juce::FileChooser> (line.sample ? "Choose the noise sample" : "Choose the wavetable", PresetLibrary::serumDataFolder(),
                                                       "*.wav;*.aif;*.aiff;*.flac");
        juce::Component::SafePointer<ImportNotesPanel> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, line] (const juce::FileChooser& fc)
        {
            if (safe == nullptr || fc.getResult() == juce::File())
                return;
            safe->applyFile (line, fc.getResult());
        });
    }

    void applyFile (const Line& line, const juce::File& file)
    {
        juce::String error;
        bool ok = false;
        if (line.sample)
        {
            ok = proc.loadSampleFile (file, error);
        }
        else
        {
            json table;
            ok = SerumToVital::wavetableFromFile (file, table, error);
            if (ok)
                proc.setOscillatorWavetable (line.osc, table);
        }
        if (! ok)
        {
            toast (error.isNotEmpty() ? error : "Could not read " + file.getFileName());
            return;
        }
        proc.lastImportLog.removeString (line.sample ? "missing-sample:" + line.reference
                                                     : "missing-table:" + juce::String (line.osc) + ":" + line.reference);
        toast ("Loaded " + file.getFileName());
        rebuild();
    }

    void chooseFolder()
    {
        chooser = std::make_unique<juce::FileChooser> ("Serum data folder (contains Tables and Noises)", PresetLibrary::serumDataFolder());
        juce::Component::SafePointer<ImportNotesPanel> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr || fc.getResult() == juce::File())
                return;
            juce::SharedResourcePointer<FluxUserSettings> settings;
            settings->file.setValue ("serumFolder", fc.getResult().getFullPathName());
            PresetLibrary::setSerumDataFolder (fc.getResult());
            if (safe->reloadPreset)
                safe->reloadPreset();
            safe->rebuild();
        });
    }

    FluxProcessor& proc;
    std::function<void (const juce::String&)> toast;
    std::function<void()> reloadPreset;
    juce::StringArray approximated, impossible;
    std::vector<Line> missing;
    juce::OwnedArray<juce::TextButton> chooseButtons;
    juce::TextButton folderButton { "SERUM FOLDER..." };
    juce::Viewport viewport;
    Content content { *this };
    int contentHeight = 0;
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
FluxView::FluxView (FluxProcessor& p)
    : ctx (p),
      proc (p),
      synth (ctx),
      effects (ctx),
      matrix (ctx),
      glide (ctx, "portamento_time", "Glide"),
      polyphony (ctx, "polyphony", "Voices"),
      volume (ctx, "volume", "Volume")
{
    setOpaque (true);
    setLookAndFeel (&lookAndFeel);

    ctx.toast = [this] (const juce::String& s) { toast.show (s); };
    ctx.showTab = [this] (int i) { showPage (i); };
    ctx.modulationsChanged = [this] { matrix.rebuild(); };
    ctx.highlightsChanged = [this] { repaint (contentArea); repaint (footerArea); };

    // Header
    tabs.switchOnDragHover = true;
    tabs.onSelect = [this] (int i) { showPage (i); };
    tabs.setTooltip ("Pages. While dragging a modulation source, hover a tab to switch to it.");
    addAndMakeVisible (tabs);

    prevButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    presetButton.setTooltip ("Choose a preset");
    saveButton.setTooltip ("Save the sound as a .flux preset");
    loadButton.setTooltip ("Open a .flux, .vital or Serum .fxp preset");
    notesButton.setTooltip ("What the last import approximated or could not convert");
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    presetButton.onClick = [this] { showPresetMenu(); };
    saveButton.onClick = [this] { savePreset(); };
    loadButton.onClick = [this] { loadFromFile(); };
    notesButton.onClick = [this]
    {
        auto panel = std::make_unique<ImportNotesPanel> (proc, [this] (const juce::String& s) { toast.show (s); },
                                                         [this] { if (proc.presetFile.hasFileExtension ("fxp")) loadFile (proc.presetFile); });
        juce::CallOutBox::launchAsynchronously (std::move (panel), notesButton.getScreenBounds(), nullptr);
    };
    PresetLibrary::setSerumDataFolder (juce::File (settings->file.getValue ("serumFolder")));
    themeButton.onClick = [this] { settings->file.setValue (lightModeKey, ! isLightMode()); };
    for (auto* c : std::initializer_list<juce::Component*> { &prevButton, &nextButton, &presetButton, &saveButton, &loadButton, &themeButton })
        addAndMakeVisible (c);
    addChildComponent (notesButton);

    // Pages
    synth.osc.onSelect = [this] (int i) { selectedOsc = i; synth.wavetable.setOscillator (i); };
    synth.osc.onWavetableMenu = [this] (int osc) { showWavetableMenu (osc); };
    synth.wavetable.onEdit = [this] { openWaveEditor (selectedOsc); };
    addAndMakeVisible (synth);
    addChildComponent (effects);
    addChildComponent (matrix);

    // Footer
    for (int i = 0; i < vital::kNumMacros; ++i)
    {
        macros[(size_t) i] = std::make_unique<Knob> (ctx, "macro_control_" + std::to_string (i + 1), "Macro " + juce::String (i + 1));
        addAndMakeVisible (*macros[(size_t) i]);
        auto* handle = macroHandles.add (new SourceChip (ctx, "macro_control_" + juce::String (i + 1), "M" + juce::String (i + 1)));
        addAndMakeVisible (handle);
    }
    for (auto* k : { &glide, &polyphony, &volume })
        addAndMakeVisible (k);
    addAndMakeVisible (meter);
    addChildComponent (toast);

    themeBlend.jumpTo (isLightMode() ? 1.0f : 0.0f);
    applyTheme();

    ctx.refreshModulations();
    showPage (0);
    scanPresets();
    updateStatus();

    setSize (designWidth, designHeight);
    vblank = std::make_unique<juce::VBlankAttachment> (this, [this] { tick(); });
}

FluxView::~FluxView()
{
    alive->store (false);
    vblank.reset();
    waveEditor.reset();
    setLookAndFeel (nullptr);
}

//==============================================================================
void FluxView::resized()
{
    headerArea = { 0, 0, getWidth(), headerHeight };
    contentArea = { 16, contentTop, getWidth() - 32, contentHeight };
    footerArea = { 16, footerTop, getWidth() - 32, footerHeight };

    // Header: tabs left, logo centre, presets right
    tabs.setBounds (24, 24, 300, 32);
    {
        auto r = juce::Rectangle<int> (getWidth() - 24 - 400, 24, 400, 32);
        themeButton.setBounds (r.removeFromRight (32).reduced (0, 2));
        r.removeFromRight (8);
        loadButton.setBounds (r.removeFromRight (52).reduced (0, 2));
        r.removeFromRight (4);
        saveButton.setBounds (r.removeFromRight (52).reduced (0, 2));
        r.removeFromRight (8);
        nextButton.setBounds (r.removeFromRight (24).reduced (0, 2));
        r.removeFromRight (2);
        prevButton.setBounds (r.removeFromLeft (24).reduced (0, 2));
        r.removeFromLeft (2);
        notesButton.setBounds (prevButton.getBounds().translated (-32, 0));
        presetButton.setBounds (r.reduced (0, 2));
    }

    synth.setBounds (contentArea);
    effects.setBounds (contentArea);
    matrix.setBounds (contentArea);
    if (waveEditor != nullptr)
        waveEditor->setBounds (contentArea);

    // Footer: macros | status | glide voices volume | OUT
    const int knobTop = footerTop + 10;
    for (int i = 0; i < vital::kNumMacros; ++i)
    {
        const int cx = 72 + i * 96;
        macros[(size_t) i]->place ({ cx, knobTop }, footerKnob);
        macroHandles[i]->setBounds (cx + 22, knobTop - 4, 40, 20);
    }
    statusArea = { 432, footerTop + 20, 236, footerHeight - 40 };
    glide.place ({ 712, knobTop }, footerKnob);
    polyphony.place ({ 800, knobTop }, footerKnob);
    volume.place ({ 888, knobTop }, footerKnob);
    meter.setBounds (940, footerTop + footerHeight / 2 - 14, getWidth() - 940 - 32, 28);

    toast.setBounds (getLocalBounds().withSizeKeepingCentre (560, 40).withY (footerTop - 52));
    staticLayer = {};
}

std::vector<juce::Rectangle<float>> FluxView::panelRects() const
{
    std::vector<juce::Rectangle<float>> rects;
    if (waveEditor == nullptr)
    {
        if (page == 0)      rects = synth.panels();
        else if (page == 1) rects = effects.panels();
        else                rects = matrix.panels();
    }
    else
    {
        rects.push_back (contentArea.toFloat());   // the wave editor's panel
    }
    rects.push_back (footerArea.toFloat());
    return rects;
}

void FluxView::renderStaticLayer (float scale)
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();

    staticLayer = Image (Image::ARGB, jmax (1, roundToInt ((float) getWidth() * scale)),
                         jmax (1, roundToInt ((float) getHeight() * scale)), true);
    staticLayerScale = scale;
    staticLayerBlend = themeBlend.getValue();

    Graphics g (staticLayer);
    g.addTransform (AffineTransform::scale (scale));
    const auto bounds = getLocalBounds().toFloat();

    g.setGradientFill (ColourGradient (t.backgroundTop, 0.0f, 0.0f, t.backgroundBottom, bounds.getWidth(), bounds.getHeight(), false));
    g.fillAll();

    {
        const auto frame = bounds.reduced (1.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (frame.reduced (0.5f), 16.0f, 1.0f);
        ColourGradient edge (t.glassHighlight.withAlpha (0.0f), frame.getX() + 16.0f, 0.0f,
                             t.glassHighlight.withAlpha (0.0f), frame.getRight() - 16.0f, 0.0f, false);
        edge.addColour (0.5, t.glassHighlight.withMultipliedAlpha (0.6f));
        g.setGradientFill (edge);
        g.fillRect (Rectangle<float> (frame.getX() + 16.0f, frame.getY() + 1.0f, frame.getWidth() - 32.0f, 1.0f));
    }

    const auto rects = panelRects();
    for (const auto& r : rects)
        LookAndFeel::drawPanelShadow (g, t, r, LookAndFeel::panelRadius);
    for (const auto& r : rects)
        LookAndFeel::drawGlassPanel (g, t, r);

    paintLogo (g);
}

void FluxView::paintLogo (juce::Graphics& g) const
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();
    const float cx = (float) getWidth() * 0.5f;

    g.setFont (LookAndFeel::font (14.0f, true, 4.0f));
    g.setColour (t.accent);
    g.drawText ("VOXWAVE", Rectangle<float> (cx - 100.0f, 10.0f, 204.0f, 20.0f), Justification::centred);
    g.setFont (LookAndFeel::font (26.0f, true));
    g.setColour (t.textPrimary);
    g.drawText ("FLUX", Rectangle<float> (cx - 100.0f, 27.0f, 200.0f, 32.0f), Justification::centred);
    g.setColour (t.accent);
    g.fillRoundedRectangle (Rectangle<float> (cx - 30.0f, 61.0f, 60.0f, 2.0f), 1.0f);
}

void FluxView::paint (juce::Graphics& g)
{
    paintStarted = juce::Time::getMillisecondCounterHiRes();

    const float scale = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (staticLayer.isNull() || ! juce::exactlyEqual (scale, staticLayerScale) || ! juce::exactlyEqual (themeBlend.getValue(), staticLayerBlend))
        renderStaticLayer (scale);
    g.drawImageTransformed (staticLayer, juce::AffineTransform::scale (1.0f / scale));

    const auto& t = lookAndFeel.getTheme();
    if (statusArea.intersects (g.getClipBounds()))
    {
        g.setColour (t.textSecondary);
        g.setFont (LookAndFeel::font (11.0f));
        g.drawFittedText (statusLine, statusArea, juce::Justification::centred, 2);
    }
}

void FluxView::paintOverChildren (juce::Graphics& g)
{
    // While a modulation source is dragged, everything but the knobs dims
    if (ctx.dragSource.isNotEmpty())
    {
        juce::RectangleList<int> dim (contentArea.getUnion (footerArea));
        for (auto* c : ctx.controls)
            if (auto* knob = dynamic_cast<Knob*> (c); knob != nullptr && knob->isShowing())
                dim.subtract (getLocalArea (knob, knob->getLocalBounds()));
        g.setColour (lookAndFeel.getTheme().backgroundBottom.withAlpha (0.45f));
        for (const auto& r : dim)
            g.fillRect (r);
    }

    const double ms = juce::Time::getMillisecondCounterHiRes() - paintStarted;
    auto& s = fluxPaintStats();
    ++s.frames;
    s.totalMs += ms;
    s.maxMs = juce::jmax (s.maxMs, ms);
}

//==============================================================================
bool FluxView::isLightMode() const
{
    return settings->file.getBoolValue (lightModeKey, false);
}

void FluxView::applyTheme()
{
    const auto blend = themeBlend.eased();
    lookAndFeel.setTheme (Theme::lerp (Theme::dark(), Theme::light(), blend));
    themeButton.setBlend (blend);
    themeButton.setTooltip (isLightMode() ? "Dark Mode" : "Light Mode");
    sendLookAndFeelChange();
    repaint();
}

void FluxView::showPage (int newPage)
{
    page = juce::jlimit (0, 2, newPage);
    tabs.setSelected (page);
    synth.setVisible (page == 0 && waveEditor == nullptr);
    effects.setVisible (page == 1 && waveEditor == nullptr);
    matrix.setVisible (page == 2 && waveEditor == nullptr);
    if (page == 2)
        matrix.rebuild();
    staticLayer = {};
    repaint();
}

void FluxView::openWaveEditor (int osc)
{
    if (waveEditor != nullptr)
        return;
    waveEditor = std::make_unique<WaveEditor> (ctx, osc);
    juce::Component::SafePointer<FluxView> safe (this);
    waveEditor->onClose = [safe] { juce::MessageManager::callAsync ([safe]
                                                                    { if (safe != nullptr) safe->closeWaveEditor(); }); };
    addAndMakeVisible (*waveEditor);
    waveEditor->setBounds (contentArea);
    showPage (page);
}

void FluxView::closeWaveEditor()
{
    waveEditor.reset();
    showPage (page);
}

void FluxView::dragOperationStarted (const juce::DragAndDropTarget::SourceDetails& d)
{
    const auto description = d.description.toString();
    if (description.startsWith ("mod:"))
    {
        ctx.dragSource = description.fromFirstOccurrenceOf ("mod:", false, false);
        repaint();
    }
}

void FluxView::dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&)
{
    if (ctx.dragSource.isNotEmpty())
    {
        ctx.dragSource = {};
        repaint();
    }
}

void FluxView::tick()
{
    // The display refreshes at ~60 Hz; the controls follow at 30 Hz
    if ((++frameCounter & 1) != 0)
        return;

    themeBlend.setTarget (isLightMode() ? 1.0f : 0.0f);
    if (themeBlend.tick())
        applyTheme();

    // A preset / host state was loaded: modulations and names refresh
    if (proc.stateVersion.load() != shownStateVersion)
    {
        shownStateVersion = proc.stateVersion.load();
        ctx.refreshModulations();
        if (ctx.modulationsChanged)
            ctx.modulationsChanged();
        notesButton.setVisible (! proc.lastImportLog.isEmpty());
    }
    if (proc.meta.name != shownPresetName)
    {
        shownPresetName = proc.meta.name;
        presetButton.setButtonText (shownPresetName);
    }

    for (auto* c : ctx.controls)
        if (auto* comp = c->asComponent(); comp->isShowing())
            c->refresh();

    for (auto& m : macros) m->tickModulation();
    for (auto* k : { &glide, &polyphony, &volume }) k->tickModulation();

    if (waveEditor != nullptr)  waveEditor->tick();
    else if (page == 0)         synth.tick();
    else if (page == 1)         effects.tick();
    else                        matrix.tick();

    if (const auto* peak = proc.getStatusOutput ("peak_meter"))
        meter.push (peak->value()[0], peak->value()[1]);

    if (frameCounter % 16 == 0)
        updateStatus();
}

void FluxView::updateStatus()
{
    const juce::String dot (juce::CharPointer_UTF8 ("   \xc2\xb7   "));
    const auto line = juce::String (ctx.activeVoices()) + " voices" + dot + "CPU " + juce::String (juce::roundToInt (proc.getCpuLoad() * 100.0f)) + " %";
    if (line != statusLine)
    {
        statusLine = line;
        repaint (statusArea);
    }
}

//==============================================================================
void FluxView::showWavetableMenu (int osc)
{
    juce::PopupMenu menu;
    const auto& tables = factoryWavetables();
    std::map<juce::String, juce::PopupMenu> byCategory;
    for (int i = 0; i < (int) tables.size(); ++i)
        byCategory[tables[(size_t) i].category].addItem (i + 1, tables[(size_t) i].name);
    for (auto& [category, sub] : byCategory)
        menu.addSubMenu (category, sub);
    menu.addSeparator();
    menu.addItem (100000, "Load audio file...");
    menu.addItem (100001, "Edit points...");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&synth.osc),
                        [this, osc] (int result)
                        {
                            if (result == 100000)
                            {
                                chooser = std::make_unique<juce::FileChooser> ("Load wavetable", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
                                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                                      [this, osc] (const juce::FileChooser& fc)
                                                      {
                                                          if (fc.getResult() != juce::File())
                                                              loadWavetableFile (osc, fc.getResult());
                                                      });
                            }
                            else if (result == 100001)
                            {
                                openWaveEditor (osc);
                            }
                            else if (result > 0)
                            {
                                if (auto table = createFactoryWavetable (result - 1))
                                    proc.setOscillatorWavetable (osc, VitalConvert::wavetableJson (*table));
                            }
                        });
}

void FluxView::loadWavetableFile (int osc, const juce::File& file)
{
    juce::String error;
    auto table = WavetableData::fromFile (file, error);
    if (table == nullptr)
    {
        toast.show (error.isNotEmpty() ? error : juce::String ("Could not read ") + file.getFileName());
        return;
    }
    proc.setOscillatorWavetable (osc, VitalConvert::wavetableJson (*table));
    toast.show ("Loaded " + file.getFileName() + " into OSC " + juce::String (osc + 1));
}

void FluxView::loadSampleFile (const juce::File& file)
{
    juce::String error;
    if (proc.loadSampleFile (file, error))
        toast.show ("Loaded " + file.getFileName() + " into NOISE");
    else
        toast.show (error.isNotEmpty() ? error : juce::String ("Could not read ") + file.getFileName());
}

//==============================================================================
void FluxView::scanPresets()
{
    // The factory list is in memory; user presets are read on a background thread
    if (presets.empty())
        presets = PresetLibrary::factoryPresets();
    if (scanning)
    {
        rescanWanted = true;
        return;
    }
    scanning = true;
    juce::Thread::launch ([safe = juce::Component::SafePointer<FluxView> (this), flag = alive]
    {
        auto list = PresetLibrary::allPresets();
        juce::MessageManager::callAsync ([safe, flag, list = std::move (list)]() mutable
        {
            if (! flag->load() || safe == nullptr)
                return;
            safe->presets = std::move (list);
            safe->scanning = false;
            if (std::exchange (safe->rescanWanted, false))
                safe->scanPresets();
        });
    });
}

int FluxView::currentPresetIndex() const
{
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        const auto& e = presets[(size_t) i];
        if (e.factory ? (proc.presetFile == juce::File() && e.name == proc.meta.name) : e.file == proc.presetFile)
            return i;
    }
    return -1;
}

void FluxView::showPresetMenu()
{
    juce::PopupMenu menu;
    std::map<juce::String, juce::PopupMenu> sections;
    juce::StringArray order;
    const int current = currentPresetIndex();
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        const auto& e = presets[(size_t) i];
        const auto heading = (e.factory ? juce::String() : juce::String ("User  -  ")) + (e.category.isNotEmpty() ? e.category : juce::String ("Other"));
        order.addIfNotAlreadyThere (heading);
        sections[heading].addItem (i + 1, e.name, true, i == current);
    }
    for (const auto& heading : order)
        menu.addSubMenu (heading, sections[heading]);
    menu.addSeparator();
    menu.addItem (-2, "Rescan user presets");

    juce::Component::SafePointer<FluxView> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton), [safe] (int r)
    {
        if (safe == nullptr)
            return;
        if (r == -2)
            safe->scanPresets();
        else if (r > 0)
            safe->loadPresetEntry (r - 1);
    });
}

void FluxView::loadPresetEntry (int index)
{
    if (index < 0 || index >= (int) presets.size())
        return;
    juce::String error;
    if (! PresetLibrary::loadEntry (proc, presets[(size_t) index], error))
    {
        toast.show (error);
        return;
    }
    afterLoad (presets[(size_t) index].name);
}

void FluxView::stepPreset (int delta)
{
    const int count = (int) presets.size();
    if (count == 0)
        return;
    const int current = currentPresetIndex();
    loadPresetEntry (current < 0 ? (delta > 0 ? 0 : count - 1) : (current + delta + count) % count);
}

void FluxView::loadFromFile()
{
    const auto dir = PresetLibrary::userDirectory();
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Open preset (.flux, .vital, .fxp)", dir, PresetLibrary::wildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult() != juce::File())
                                  loadFile (fc.getResult());
                          });
}

void FluxView::loadFile (const juce::File& file)
{
    juce::String error;
    if (! proc.loadPresetFile (file, error))
    {
        toast.show (error.isNotEmpty() ? error : juce::String ("Could not load ") + file.getFileName());
        return;
    }
    afterLoad (file.getFileName());
}

void FluxView::afterLoad (const juce::String& source)
{
    shownStateVersion = -1;
    ctx.undo.clearUndoHistory();
    if (! proc.lastImportLog.isEmpty())
    {
        int missing = 0;
        for (const auto& n : proc.lastImportLog)
            missing += n.startsWith ("missing-") ? 1 : 0;
        toast.show ("Loaded " + source + (missing > 0 ? "  (" + juce::String (missing) + " file(s) missing: press !)"
                                                      : "  (" + juce::String (proc.lastImportLog.size()) + " import notes: press !)"));
    }
}

void FluxView::savePreset()
{
    auto* window = new juce::AlertWindow ("Save preset", "Saved as .flux in your Flux preset folder.", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", proc.meta.name == "Init" ? juce::String ("My Sound") : proc.meta.name, "Name");
    window->addComboBox ("category", PresetLibrary::categories(), "Category");
    if (auto* box = window->getComboBoxComponent ("category"))
        box->setSelectedItemIndex (juce::jmax (0, PresetLibrary::categories().indexOf (proc.meta.category)), juce::dontSendNotification);
    window->addTextEditor ("author", proc.meta.author, "Author");
    window->addTextEditor ("tags", proc.meta.tags.joinIntoString (", "), "Tags (comma separated)");
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result)
    {
        if (result != 1)
            return;

        PresetMeta m = proc.meta;
        m.name = window->getTextEditorContents ("name").trim();
        if (m.name.isEmpty())
            m.name = "My Sound";
        if (auto* box = window->getComboBoxComponent ("category"))
            m.category = box->getText();
        m.author = window->getTextEditorContents ("author").trim();
        m.tags = juce::StringArray::fromTokens (window->getTextEditorContents ("tags"), ",", "");
        m.tags.trim();
        m.tags.removeEmptyStrings();

        const auto file = PresetLibrary::userDirectory().getChildFile (m.category)
                              .getChildFile (juce::File::createLegalFileName (m.name) + ".flux");
        if (proc.savePresetFile (file, m))
        {
            toast.show ("Saved " + file.getFileName());
            scanPresets();
        }
        else
        {
            toast.show ("Could not write " + file.getFullPathName());
        }
    }), true);
}

//==============================================================================
bool FluxView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        for (auto ext : { ".flux", ".vital", ".fxp", ".SerumPreset", ".wav", ".aif", ".aiff", ".flac" })
            if (f.endsWithIgnoreCase (ext))
                return true;
    return false;
}

void FluxView::filesDropped (const juce::StringArray& files, int x, int y)
{
    const juce::File file (files[0]);
    if (file.hasFileExtension ("wav;aif;aiff;flac"))
    {
        // Onto the noise panel: sample; anywhere else: wavetable of the selected osc
        if (page == 0 && synth.noise.getBounds().translated (synth.getX(), synth.getY()).contains (x, y))
            loadSampleFile (file);
        else
            loadWavetableFile (selectedOsc, file);
    }
    else
    {
        loadFile (file);
    }
}
}

//==============================================================================
FluxEditor::FluxEditor (FluxProcessor& p)
    : AudioProcessorEditor (p), view (p)
{
    setOpaque (true);
    addAndMakeVisible (view);

    constexpr auto width = flux::ui::FluxView::designWidth, height = flux::ui::FluxView::designHeight;
    const auto saved = juce::jlimit (width * 3 / 4, width * 2, settings->file.getIntValue (editorWidthKey, width));

    setResizable (true, true);
    setResizeLimits (width * 3 / 4, height * 3 / 4, width * 2, height * 2);
    getConstrainer()->setFixedAspectRatio ((double) width / height);

    resizableCorner->setLookAndFeel (&view.getLookAndFeel());
    setSize (saved, juce::roundToInt ((double) saved * height / width));
    rememberSize = true;
}

FluxEditor::~FluxEditor()
{
    resizableCorner->setLookAndFeel (nullptr);
}

void FluxEditor::resized()
{
    const auto sx = (float) getWidth() / (float) flux::ui::FluxView::designWidth;
    const auto sy = (float) getHeight() / (float) flux::ui::FluxView::designHeight;
    view.setTransform (juce::AffineTransform::scale (sx, sy));

    if (rememberSize)
        settings->file.setValue (editorWidthKey, getWidth());
}
