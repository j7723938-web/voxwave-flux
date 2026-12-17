#include "PluginEditor.h"
#include "Presets/VitalConvert.h"
#include "DSP/FactoryWavetables.h"

namespace
{
    constexpr auto lightModeKey = "lightMode", editorWidthKey = "editorWidth";
    constexpr int userPresetIdOffset = 10000;

    const VoxWaveTheme& darkTheme()  { static const auto t = VoxWaveTheme::dark();  return t; }
    const VoxWaveTheme& lightTheme() { static const auto t = VoxWaveTheme::light(); return t; }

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
}

FluxUserSettings::FluxUserSettings() : file (settingsOptions()) {}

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
    repaint();
}

void Toast::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    g.setFont (VoxWaveLookAndFeel::font (12.0f, true));
    const int w = juce::jmin (getWidth(), juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 40);
    const auto r = getLocalBounds().withSizeKeepingCentre (w, 32).toFloat();
    g.setColour (t.popupBackground.withAlpha (0.95f * alpha));
    g.fillRoundedRectangle (r, 16.0f);
    g.setColour (t.accent.withAlpha (alpha));
    g.drawRoundedRectangle (r.reduced (0.5f), 16.0f, 1.0f);
    g.setColour (t.textPrimary.withAlpha (alpha));
    g.drawText (text, r, juce::Justification::centred);
}

//==============================================================================
FluxView::FluxView (FluxProcessor& p)
    : proc (p),
      ctx { p, {}, {}, {} },
      wavetable (ctx),
      envelopes (ctx),
      lfos (ctx),
      matrix (ctx),
      effects (ctx),
      glide (ctx, "portamento_time", "Glide"),
      polyphony (ctx, "polyphony", "Voices"),
      volume (ctx, "volume", "Volume")
{
    setOpaque (false);   // the Liquid Glass layer underneath draws background and glass

    ctx.toast = [this] (const juce::String& s) { toast.show (s); };
    ctx.onModulationsChanged = [this] { matrix.rebuild(); };

    // Header
    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setTitle ("Preset");
    presetBox.onChange = [this] { presetSelected(); };
    presetBar.onStep = [this] (int d) { stepPreset (d); };
    presetBar.onSave = [this] { savePreset(); };
    presetBar.onLoad = [this] { loadFromFile(); };
    presetBar.loadButton.setTooltip ("Open a .flux, .vital or Serum .fxp preset");
    themeButton.onClick = [this] { settings->file.setValue (lightModeKey, ! isLightMode()); };
    logButton.setTooltip ("What the last import could not convert");
    logButton.onClick = [this]
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Import notes",
                                                proc.lastImportLog.joinIntoString ("\n"), "OK", this);
    };

    for (auto* c : std::initializer_list<juce::Component*> { &logo, &presetBar, &themeButton })
        addAndMakeVisible (c);
    addChildComponent (logButton);

    // Row 1
    for (int i = 0; i < vital::kNumOscillators; ++i)
    {
        oscPanels[(size_t) i] = std::make_unique<OscillatorPanel> (ctx, i);
        oscPanels[(size_t) i]->onSelect = [this] (int osc) { selectOscillator (osc); };
        oscPanels[(size_t) i]->onWavetableMenu = [this] (int osc) { showWavetableMenu (osc); };
        addAndMakeVisible (*oscPanels[(size_t) i]);
    }

    tablePanel.setTitle ("Wavetable");
    addAndMakeVisible (tablePanel);
    oscTabs.onSelect = [this] (int i) { selectOscillator (i); };
    addAndMakeVisible (oscTabs);
    addAndMakeVisible (wavetable);

    for (int i = 0; i < 2; ++i)
    {
        filterPanels[(size_t) i] = std::make_unique<FilterPanel> (ctx, i);
        addAndMakeVisible (*filterPanels[(size_t) i]);
    }

    // Row 2
    addAndMakeVisible (envelopes);
    addAndMakeVisible (lfos);
    addAndMakeVisible (rightPanel);
    matrixTab.onClick = [this] { showRightPage (0); };
    effectsTab.onClick = [this] { showRightPage (1); };
    addAndMakeVisible (matrixTab);
    addAndMakeVisible (effectsTab);
    addAndMakeVisible (matrix);
    addChildComponent (effects);

    // Status bar
    addAndMakeVisible (statusPanel);
    for (int i = 0; i < vital::kNumMacros; ++i)
    {
        macros[(size_t) i] = std::make_unique<EngineKnob> (ctx, "macro_control_" + std::to_string (i + 1), "Macro " + juce::String (i + 1));
        addAndMakeVisible (*macros[(size_t) i]);
    }
    for (auto* k : { &glide, &polyphony, &volume })
        addAndMakeVisible (k);

    addChildComponent (toast);

    setLookAndFeel (&lookAndFeel);
    themeBlend.jumpTo (isLightMode() ? 1.0f : 0.0f);
    applyTheme();

    selectOscillator (0);
    showRightPage (0);
    refreshPresetList();

    setSize (designWidth, designHeight);
    startTimerHz (30);
}

FluxView::~FluxView()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void FluxView::resized()
{
    // Header (0..64)
    presetBar.setBounds (16, 16, 360, 32);
    logo.setBounds (getWidth() / 2 - 64, 4, 128, 56);
    themeButton.setBounds (getWidth() - 48, 18, 32, 28);
    logButton.setBounds (getWidth() - 88, 18, 32, 28);

    // Row 1 (72..352)
    for (int i = 0; i < vital::kNumOscillators; ++i)
        oscPanels[(size_t) i]->setBounds (16, 72 + i * 96, 352, 88);

    tablePanel.setBounds (384, 72, 352, 280);
    oscTabs.setBounds (tablePanel.getRight() - 12 - 96, 78, 96, 22);
    wavetable.setBounds (tablePanel.getBounds().withTrimmedTop (32).reduced (8, 4));

    filterPanels[0]->setBounds (752, 72, 352, 136);
    filterPanels[1]->setBounds (752, 216, 352, 136);

    // Row 2 (368..640)
    envelopes.setBounds (16, 368, 352, 272);
    lfos.setBounds (384, 368, 352, 272);
    rightPanel.setBounds (752, 368, 352, 272);
    effectsTab.setBounds (rightPanel.getRight() - 12 - 72, 374, 72, 22);
    matrixTab.setBounds (effectsTab.getX() - 6 - 72, 374, 72, 22);
    const auto content = rightPanel.getBounds().withTrimmedTop (34).reduced (12, 8);
    matrix.setBounds (content);
    effects.setBounds (content);

    // Status bar (656..704)
    statusPanel.setBounds (16, 652, 1088, 60);
    {
        constexpr int knob = 42;
        int x = 48;
        for (auto& m : macros)
        {
            m->place ({ x, 656 }, knob);
            x += 64;
        }
        volume.place ({ 1072, 656 }, knob);
        polyphony.place ({ 1008, 656 }, knob);
        glide.place ({ 944, 656 }, knob);
        statusText = { 304, 664, 600, 36 };
    }

    toast.setBounds (getLocalBounds().withSizeKeepingCentre (520, 40).withY (600));
}

void FluxView::paint (juce::Graphics& g)
{
    const auto& t = lookAndFeel.getTheme();
    g.setColour (t.textSecondary);
    g.setFont (VoxWaveLookAndFeel::font (11.0f));
    g.drawText (statusLine, statusText, juce::Justification::centred);

    // Right panel title (tabs show the page)
    g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
    g.drawText (rightPage == 0 ? "MODULATION" : "EFFECTS", rightPanel.getX() + 16, rightPanel.getY() + 4, 140, 26,
                juce::Justification::centredLeft);
}

//==============================================================================
bool FluxView::isLightMode() const
{
    return settings->file.getBoolValue (lightModeKey, false);
}

void FluxView::applyTheme()
{
    const auto blend = themeBlend.eased();
    lookAndFeel.setTheme (VoxWaveTheme::lerp (darkTheme(), lightTheme(), blend));
    themeButton.setBlend (blend);
    themeButton.setTooltip (isLightMode() ? "Dark Mode" : "Light Mode");
    presetBox.sendLookAndFeelChange();

    if (onThemeChanged)
        onThemeChanged (lookAndFeel.getTheme());

    repaint();
}

void FluxView::selectOscillator (int osc)
{
    selectedOsc = osc;
    oscTabs.setSelected (osc);
    wavetable.setOscillator (osc);
    for (int i = 0; i < vital::kNumOscillators; ++i)
        oscPanels[(size_t) i]->setSelected (i == osc);
}

void FluxView::showRightPage (int page)
{
    rightPage = page;
    matrix.setVisible (page == 0);
    effects.setVisible (page == 1);
    matrixTab.setToggleState (page == 0, juce::dontSendNotification);
    effectsTab.setToggleState (page == 1, juce::dontSendNotification);
    if (page == 0)
        matrix.rebuild();
    repaint (rightPanel.getBounds());
}

void FluxView::timerCallback()
{
    // Theme (shared setting: every open instance follows)
    themeBlend.setTarget (isLightMode() ? 1.0f : 0.0f);
    if (themeBlend.tick())
        applyTheme();

    // A preset / host state was loaded: everything refreshes
    if (proc.stateVersion.load() != shownStateVersion)
    {
        shownStateVersion = proc.stateVersion.load();
        matrix.rebuild();
        refreshPresetList();
        logButton.setVisible (! proc.lastImportLog.isEmpty());
    }

    for (auto* c : ctx.controls)
        c->refresh();

    wavetable.tick();
    for (auto& o : oscPanels) o->tick();
    for (auto& f : filterPanels) f->tick();
    envelopes.tick();
    lfos.tick();
    if (matrix.isVisible()) matrix.tick();
    if (effects.isVisible()) effects.tick();

    if (++statusCounter >= 8)
    {
        statusCounter = 0;
        int voices = 0;
        if (const auto* status = proc.getStatusOutput ("num_voices"))
            voices = juce::roundToInt (status->value()[0]);
        const auto line = juce::String (voices) + " voices   " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "   CPU "
                          + juce::String (juce::roundToInt (proc.getCpuLoad() * 100.0f)) + " %   "
                          + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "   " + proc.meta.name;
        if (line != statusLine)
        {
            statusLine = line;
            repaint (statusText);
        }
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

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (oscPanels[(size_t) osc].get()),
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
                            else if (result > 0)
                            {
                                if (auto table = createFactoryWavetable (result - 1))
                                {
                                    proc.setOscillatorWavetable (osc, VitalConvert::wavetableJson (*table));
                                    selectOscillator (osc);
                                }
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
    selectOscillator (osc);
    toast.show ("Loaded " + file.getFileName() + " into OSC " + juce::String (osc + 1));
}

//==============================================================================
void FluxView::refreshPresetList()
{
    presets = PresetLibrary::allPresets();
    presetBox.clear (juce::dontSendNotification);

    int selectedId = 0;
    juce::String section;
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        const auto& e = presets[(size_t) i];
        const auto heading = (e.factory ? juce::String() : juce::String ("User  -  ")) + (e.category.isNotEmpty() ? e.category : juce::String ("Other"));
        if (heading != section)
        {
            section = heading;
            presetBox.addSectionHeading (heading);
        }
        presetBox.addItem (e.name, i + 1);

        const bool isCurrent = e.factory ? (proc.presetFile == juce::File() && e.name == proc.meta.name)
                                         : e.file == proc.presetFile;
        if (isCurrent && selectedId == 0)
            selectedId = i + 1;
    }

    if (selectedId > 0)
        presetBox.setSelectedId (selectedId, juce::dontSendNotification);
    else
        presetBox.setText (proc.meta.name, juce::dontSendNotification);
}

void FluxView::presetSelected()
{
    const int index = presetBox.getSelectedId() - 1;
    if (index < 0 || index >= (int) presets.size())
        return;

    juce::String error;
    if (! PresetLibrary::loadEntry (proc, presets[(size_t) index], error))
    {
        toast.show (error);
        refreshPresetList();
        return;
    }
    afterLoad (presets[(size_t) index].name);
}

void FluxView::stepPreset (int delta)
{
    const int count = presetBox.getNumItems();
    if (count == 0)
        return;
    const int current = presetBox.getSelectedItemIndex();
    const int next = current < 0 ? (delta > 0 ? 0 : count - 1) : (current + delta + count) % count;
    presetBox.setSelectedItemIndex (next, juce::sendNotificationSync);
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
    shownStateVersion = -1;   // timer refreshes everything
    if (! proc.lastImportLog.isEmpty())
        toast.show ("Loaded " + source + " (" + juce::String (proc.lastImportLog.size()) + " import notes: press !)");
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
            refreshPresetList();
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
        for (auto ext : { ".flux", ".vital", ".fxp", ".wav", ".aif", ".aiff", ".flac" })
            if (f.endsWithIgnoreCase (ext))
                return true;
    return false;
}

void FluxView::filesDropped (const juce::StringArray& files, int, int)
{
    const juce::File file (files[0]);
    if (file.hasFileExtension ("wav;aif;aiff;flac"))
        loadWavetableFile (selectedOsc, file);
    else
        loadFile (file);
}
}

//==============================================================================
FluxEditor::FluxEditor (FluxProcessor& p)
    : AudioProcessorEditor (p), view (p)
{
    // Classic VoxWave look: glass drawn with gradients, no OpenGL shader
    VoxWaveLookAndFeel::shaderGlass = false;
    setOpaque (false);
    addAndMakeVisible (view);

    view.onThemeChanged = [this] (const VoxWaveTheme& t)
    {
        glass.setTheme (t, 0.5f);
        repaint();
    };
    view.applyTheme();
    glass.attachTo (*this);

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
    glass.detach();
    view.onThemeChanged = nullptr;
    resizableCorner->setLookAndFeel (nullptr);
}

void FluxEditor::paint (juce::Graphics& g)
{
    if (! glass.isRendering())
        glass.paintFallback (g);
}

void FluxEditor::resized()
{
    const auto sx = (float) getWidth() / (float) flux::ui::FluxView::designWidth;
    const auto sy = (float) getHeight() / (float) flux::ui::FluxView::designHeight;
    view.setTransform (juce::AffineTransform::scale (sx, sy));

    if (rememberSize)
        settings->file.setValue (editorWidthKey, getWidth());
}
