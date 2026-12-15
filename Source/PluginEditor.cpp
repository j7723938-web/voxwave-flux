#include "PluginEditor.h"

namespace
{
    constexpr auto lightModeKey = "lightMode", glassKey = "glass", editorWidthKey = "editorWidth";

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
void Toast::show (const juce::String& s)
{
    text = s;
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
    const float a = age < 3500.0 ? 1.0f : juce::jmax (0.0f, 1.0f - (float) (age - 3500.0) / 400.0f);
    if (a != alpha) { alpha = a; repaint(); }
    if (a <= 0.0f) { stopTimer(); setVisible (false); }
}

void Toast::paint (juce::Graphics& g)
{
    if (text.isEmpty() || alpha <= 0.0f)
        return;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto font = Font::font (12.0f, true);
    const float w = juce::jmin ((float) getWidth() - 20.0f, juce::GlyphArrangement::getStringWidth (font, text) + 40.0f);
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (w, 32.0f);
    g.setColour (t.popupBackground.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, 16.0f);
    g.setColour (t.accent.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r.reduced (0.5f), 16.0f, 1.0f);
    g.setColour (t.textPrimary.withMultipliedAlpha (alpha));
    g.setFont (font);
    g.drawFittedText (text, r.toNearestInt().reduced (14, 0), juce::Justification::centred, 1, 0.8f);
}

//==============================================================================
SynthPage::SynthPage (EditorContext& c)
    : ctx (c), oscA (c, 0), oscB (c, 1), oscC (c, 2), sub (c), noise (c), filterA (c, 0), filterB (c, 1),
      voice (c), envelopes (c), lfos (c)
{
    for (auto* comp : std::initializer_list<juce::Component*> { &oscA, &oscB, &oscC, &sub, &noise, &filterA, &filterB,
                                                               &voice, &envelopes, &lfos, &keyboard })
        addAndMakeVisible (comp);

    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (36);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setKeyPressBaseOctave (4);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setVelocity (0.8f, false);
    keyboardState.addListener (this);
}

SynthPage::~SynthPage()
{
    keyboardState.removeListener (this);
}

void SynthPage::resized()
{
    constexpr int gap = 6;
    auto area = getLocalBounds().reduced (8, 6);

    auto row1 = area.removeFromTop (272);
    oscA.setBounds (row1.removeFromLeft (352));
    row1.removeFromLeft (gap);
    oscB.setBounds (row1.removeFromLeft (352));
    row1.removeFromLeft (gap);
    oscC.setBounds (row1.removeFromTop (134));
    row1.removeFromTop (gap);
    sub.setBounds (row1.removeFromLeft (150));
    row1.removeFromLeft (gap);
    noise.setBounds (row1);
    area.removeFromTop (gap);

    auto row2 = area.removeFromTop (124);
    filterA.setBounds (row2.removeFromLeft (382));
    row2.removeFromLeft (gap);
    filterB.setBounds (row2.removeFromLeft (382));
    row2.removeFromLeft (gap);
    voice.setBounds (row2);
    area.removeFromTop (gap);

    auto kb = area.removeFromBottom (58);
    area.removeFromBottom (gap);
    envelopes.setBounds (area.removeFromLeft (510));
    area.removeFromLeft (gap);
    lfos.setBounds (area);

    keyboard.setBounds (kb);
    keyboard.setKeyWidth ((float) kb.getWidth() / 50.0f);
    keyboard.setLowestVisibleKey (24);
}

void SynthPage::update()
{
    oscA.update();
    oscB.update();
    oscC.update();
    filterA.update();
    filterB.update();
    voice.update();
    envelopes.update();
    lfos.update();
}

//==============================================================================
FluxView::FluxView (FluxProcessor& p)
    : proc (p),
      ctx { p, p.apvts, nullptr, nullptr },
      masterVolume (ctx, "master_volume", "VOLUME"),
      synthPage (ctx), matrixPanel (ctx), effectsPanel (ctx), browser (ctx)
{
    ctx.toast = [this] (const juce::String& s) { showToast (s); };
    ctx.showInMatrix = [this] (int paramIndex)
    {
        showPage (pageMatrix);
        matrixPanel.highlightTarget (paramIndex);
    };

    // Top bar
    prevButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    presetButton.setTooltip ("Open the preset browser");
    saveButton.setTooltip ("Save the current sound as a user preset");
    logButton.setTooltip ("Show what could not be imported exactly");
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    presetButton.onClick = [this] { if (browser.isVisible()) browser.close(); else browser.open(); };
    saveButton.onClick = [this] { savePreset(); };
    logButton.onClick = [this] { showImportLog(); };
    for (auto* b : { &prevButton, &nextButton, &presetButton, &saveButton })
        addAndMakeVisible (b);
    addChildComponent (logButton);

    for (int m = 0; m < numMacros; ++m)
    {
        macroChips[(size_t) m] = std::make_unique<ModSourceChip> (srcMacro1 + m, proc.macroNames[(size_t) m].toUpperCase());
        macroChips[(size_t) m]->setTooltip ("Drag onto any knob to control it with this macro. Click to rename.");
        macroChips[(size_t) m]->onClick = [this, m] { renameMacro (m); };
        macroKnobs[(size_t) m] = std::make_unique<FluxKnob> (ctx, "macro_" + juce::String (m + 1), " ");
        macroKnobs[(size_t) m]->setCompact (true);
        addAndMakeVisible (*macroChips[(size_t) m]);
        addAndMakeVisible (*macroKnobs[(size_t) m]);
    }

    synthTab.setComponentID ("tab-synth");
    matrixTab.setComponentID ("tab-matrix");
    fxTab.setComponentID ("tab-fx");
    presetButton.setComponentID ("preset-button");
    synthTab.onClick = [this] { showPage (pageSynth); };
    matrixTab.onClick = [this] { showPage (pageMatrix); };
    fxTab.onClick = [this] { showPage (pageFx); };
    themeButton.onClick = [this] { settings->file.setValue (lightModeKey, ! isLightMode()); };
    settingsButton.setTooltip ("Settings: glass, window size, preset folder");
    settingsButton.onClick = [this] { showSettingsMenu(); };
    for (auto* c : std::initializer_list<juce::Component*> { &synthTab, &matrixTab, &fxTab, &themeButton, &settingsButton, &masterVolume })
        addAndMakeVisible (c);

    addAndMakeVisible (synthPage);
    addChildComponent (matrixPanel);
    addChildComponent (effectsPanel);

    browser.onLoad = [this] (const PresetEntry& e) { loadEntry (e); };
    browser.onSave = [this] { savePreset(); };
    browser.onImport = [this] { importPreset(); };
    addChildComponent (browser);
    addChildComponent (toast);

    setLookAndFeel (&lookAndFeel);
    themeBlend.jumpTo (isLightMode() ? 1.0f : 0.0f);
    shownGlass = glassAmount();
    applyTheme();
    showPage (pageSynth);

    setSize (designWidth, designHeight);
    refreshAfterPatchChange();
    startTimerHz (30);
}

FluxView::~FluxView()
{
    setLookAndFeel (nullptr);
}

bool FluxView::isLightMode() const { return settings->file.getBoolValue (lightModeKey, false); }
float FluxView::glassAmount() const { return (float) settings->file.getDoubleValue (glassKey, 0.5); }

void FluxView::applyTheme()
{
    const auto blend = themeBlend.eased();
    lookAndFeel.setTheme (VoxWaveTheme::lerp (darkTheme(), lightTheme(), blend).withGlass (shownGlass));
    themeButton.setBlend (blend);
    themeButton.setTooltip (isLightMode() ? "Dark Mode" : "Light Mode");

    const auto& t = lookAndFeel.getTheme();
    auto& kb = synthPage.getKeyboard();
    kb.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, t.knobBody.withAlpha (1.0f).interpolatedWith (t.textPrimary, 0.75f));
    kb.setColour (juce::MidiKeyboardComponent::blackNoteColourId, t.backgroundBottom.interpolatedWith (juce::Colours::black, 0.5f));
    kb.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, t.panelBorder.withAlpha (0.6f));
    kb.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, t.accent.withAlpha (0.25f));
    kb.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, t.accent.withAlpha (0.8f));
    kb.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    kb.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, t.knobBody);

    background = {};
    sendLookAndFeelChange();
    repaint();
}

void FluxView::showPage (int p)
{
    page = p;
    synthPage.setVisible (p == pageSynth);
    matrixPanel.setVisible (p == pageMatrix);
    effectsPanel.setVisible (p == pageFx);
    synthTab.setToggleState (p == pageSynth, juce::dontSendNotification);
    matrixTab.setToggleState (p == pageMatrix, juce::dontSendNotification);
    fxTab.setToggleState (p == pageFx, juce::dontSendNotification);
}

void FluxView::resized()
{
    topBar = getLocalBounds().removeFromTop (72);
    auto r = topBar.reduced (12, 10);

    logoArea = r.removeFromLeft (122);
    r.removeFromLeft (6);
    auto presetRow = r.removeFromLeft (306).withSizeKeepingCentre (306, 28);
    prevButton.setBounds (presetRow.removeFromLeft (24));
    presetRow.removeFromLeft (2);
    logButton.setBounds (presetRow.removeFromRight (22));
    presetRow.removeFromRight (4);
    saveButton.setBounds (presetRow.removeFromRight (48));
    presetRow.removeFromRight (4);
    nextButton.setBounds (presetRow.removeFromRight (24));
    presetRow.removeFromRight (2);
    presetButton.setBounds (presetRow);

    r.removeFromLeft (10);
    for (int m = 0; m < numMacros; ++m)
    {
        auto cell = r.removeFromLeft (66).withTrimmedRight (4);
        macroChips[(size_t) m]->setBounds (cell.removeFromTop (16));
        macroKnobs[(size_t) m]->setBounds (cell.withTrimmedTop (2));
    }

    meterArea = r.removeFromRight (8).reduced (0, 4);
    r.removeFromRight (6);
    masterVolume.setBounds (r.removeFromRight (52).withTrimmedTop (-6).withTrimmedBottom (-4));
    r.removeFromRight (8);
    settingsButton.setBounds (r.removeFromRight (30).withSizeKeepingCentre (30, 28));
    r.removeFromRight (4);
    themeButton.setBounds (r.removeFromRight (30).withSizeKeepingCentre (30, 28));
    r.removeFromRight (10);
    auto tabs = r.removeFromRight (180).withSizeKeepingCentre (180, 28);
    fxTab.setBounds (tabs.removeFromRight (58));
    tabs.removeFromRight (3);
    matrixTab.setBounds (tabs.removeFromRight (62));
    tabs.removeFromRight (3);
    synthTab.setBounds (tabs);

    const auto body = getLocalBounds().withTrimmedTop (72);
    synthPage.setBounds (body);
    matrixPanel.setBounds (body.reduced (14, 8));
    effectsPanel.setBounds (body.reduced (14, 8));
    browser.setBounds (body);
    toast.setBounds (getLocalBounds().removeFromBottom (90).withSizeKeepingCentre (600, 40));
    background = {};
}

void FluxView::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();
    const float scale = (float) g.getInternalContext().getPhysicalPixelScaleFactor();

    if (background.isNull() || std::abs (background.getWidth() - getWidth() * scale) > 1.0f)
    {
        background = Image (Image::RGB, jmax (1, roundToInt ((float) getWidth() * scale)), jmax (1, roundToInt ((float) getHeight() * scale)), false);
        Graphics bg (background);
        bg.addTransform (AffineTransform::scale (scale));
        const auto b = getLocalBounds().toFloat();
        bg.setGradientFill (ColourGradient (t.backgroundTop, 0.0f, 0.0f, t.backgroundBottom, b.getWidth(), b.getHeight(), false));
        bg.fillAll();

        // soft accent glow behind the top bar
        bg.setGradientFill (ColourGradient (t.accent.withAlpha (0.10f), b.getWidth() * 0.5f, -40.0f,
                                            t.accent.withAlpha (0.0f), b.getWidth() * 0.5f, 220.0f, true));
        bg.fillRect (b);

        bg.setColour (t.panelBorder);
        bg.fillRect (Rectangle<float> (12.0f, (float) topBar.getBottom() - 1.0f, b.getWidth() - 24.0f, 1.0f));

        // logo
        const auto logo = logoArea.toFloat();
        bg.setFont (VoxWaveLookAndFeel::font (10.5f, true, 3.5f));
        bg.setColour (t.accent);
        bg.drawText ("VOXWAVE", logo.withHeight (16.0f).translated (0.0f, 4.0f), Justification::centredLeft);
        bg.setFont (VoxWaveLookAndFeel::font (24.0f, true, 1.0f));
        bg.setColour (t.textPrimary);
        bg.drawText ("FLUX", logo.withTrimmedTop (16.0f).withHeight (28.0f), Justification::centredLeft);
        bg.setColour (t.accent);
        bg.fillRoundedRectangle (Rectangle<float> (logo.getX(), logo.getY() + 44.0f, 34.0f, 2.0f), 1.0f);
    }
    g.drawImage (background, getLocalBounds().toFloat());

    // output meter
    const auto m = meterArea.toFloat();
    g.setColour (t.meterBackground);
    g.fillRoundedRectangle (m, 3.0f);
    const float db = Decibels::gainToDecibels (meterLevel, -60.0f);
    const float h = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * m.getHeight();
    g.setColour (db > -1.0f ? t.meterRed : db > -9.0f ? t.meterYellow : t.meterGreen);
    g.fillRoundedRectangle (m.withTop (m.getBottom() - h), 3.0f);
}

//==============================================================================
void FluxView::timerCallback()
{
    // Theme / glass (shared between instances)
    themeBlend.setTarget (isLightMode() ? 1.0f : 0.0f);
    const float glass = glassAmount();
    if (themeBlend.tick() || std::abs (glass - shownGlass) > 0.001f)
    {
        shownGlass = glass;
        applyTheme();
    }

    if (proc.patchVersion.load() != shownPatchVersion)
        refreshAfterPatchChange();

    if (proc.structureVersion.load() != shownStructureVersion)
    {
        shownStructureVersion = proc.structureVersion.load();
        FluxKnob::forEach ([] (FluxKnob& k) { k.refreshModulation(); });
    }

    // Live modulation on visible knobs
    FluxKnob::forEach ([this] (FluxKnob& k)
    {
        if (k.isShowing())
            k.setLiveModulation (proc.ui.modulatedNorm[(size_t) k.getParamIndex()].load());
    });

    for (int m = 0; m < numMacros; ++m)
        macroChips[(size_t) m]->setActivity (paramValue (proc.apvts, "macro_" + juce::String (m + 1)));

    if (page == pageSynth) synthPage.update();
    else if (page == pageMatrix) matrixPanel.update();
    else effectsPanel.update();

    const float peak = proc.ui.outputPeak.exchange (0.0f);
    const float level = juce::jmax (peak, meterLevel * 0.82f);
    if (std::abs (level - meterLevel) > 0.0005f)
    {
        meterLevel = level;
        repaint (meterArea.expanded (2));
    }
}

void FluxView::refreshAfterPatchChange()
{
    shownPatchVersion = proc.patchVersion.load();
    presetButton.setText (proc.presetName.isNotEmpty() ? proc.presetName : juce::String ("Init"));
    presetButton.setTooltip (proc.presetName + (proc.presetAuthor.isNotEmpty() ? "  by " + proc.presetAuthor : juce::String())
                             + (proc.presetDescription.isNotEmpty() ? "\n" + proc.presetDescription : juce::String()));
    for (int m = 0; m < numMacros; ++m)
        macroChips[(size_t) m]->setText (proc.macroNames[(size_t) m].toUpperCase());
    FluxKnob::forEach ([] (FluxKnob& k) { k.refreshModulation(); });
    effectsPanel.update();
    matrixPanel.update();
}

void FluxView::renameMacro (int m)
{
    auto* w = new juce::AlertWindow ("Rename macro", "Name of macro " + juce::String (m + 1) + ":", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.macroNames[(size_t) m]);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, m, w] (int r)
    {
        if (r == 1)
        {
            const auto name = w->getTextEditorContents ("name").trim().substring (0, 24);
            proc.macroNames[(size_t) m] = name.isNotEmpty() ? name : "Macro " + juce::String (m + 1);
            macroChips[(size_t) m]->setText (proc.macroNames[(size_t) m].toUpperCase());
        }
    }), true);
}

void FluxView::showSettingsMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("VoxWave Flux " JucePlugin_VersionString);
    menu.addItem (1, "Light mode", true, isLightMode());

    juce::PopupMenu glass;
    const std::pair<float, const char*> glassLevels[] = { { 0.0f, "Frosted" }, { 0.25f, "Soft" }, { 0.5f, "Default" },
                                                         { 0.75f, "Clear" }, { 1.0f, "Crystal" } };
    for (int i = 0; i < 5; ++i)
        glass.addItem (10 + i, glassLevels[i].second, true, std::abs (glassAmount() - glassLevels[i].first) < 0.01f);
    menu.addSubMenu ("Glass transparency", glass);

    juce::PopupMenu size;
    const float scales[] = { 0.75f, 0.9f, 1.0f, 1.25f, 1.5f, 1.75f };
    for (int i = 0; i < 6; ++i)
        size.addItem (20 + i, juce::String (juce::roundToInt (scales[i] * 100)) + " %");
    menu.addSubMenu ("Window size", size);

    menu.addSeparator();
    menu.addItem (30, "Open user preset folder");
    menu.addItem (31, "Import preset (.flux / .vital / .fxp)...");
    menu.addItem (32, "Initialise sound");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (settingsButton), [this, glassLevels, scales] (int r)
    {
        if (r == 1) settings->file.setValue (lightModeKey, ! isLightMode());
        else if (r >= 10 && r < 15) settings->file.setValue (glassKey, glassLevels[r - 10].first);
        else if (r >= 20 && r < 26) { if (onScaleChosen) onScaleChosen (scales[r - 20]); }
        else if (r == 30) { auto d = PresetLibrary::userDirectory(); d.createDirectory(); d.startAsProcess(); }
        else if (r == 31) importPreset();
        else if (r == 32)
        {
            proc.presetFile = juce::File();
            loadPatch (Patch::init(), {});
        }
    });
}

//==============================================================================
void FluxView::loadPatch (const Patch& p, const juce::String& source)
{
    proc.applyPatch (p);
    lastImportLog = p.importLog;
    lastImportSource = source;
    logButton.setVisible (! lastImportLog.isEmpty());
    refreshAfterPatchChange();

    if (! lastImportLog.isEmpty())
        showToast ("Imported from " + source + " - " + juce::String (lastImportLog.size()) + " notes (click ! for details)");
}

void FluxView::loadEntry (const PresetEntry& e)
{
    Patch p;
    juce::String error;
    if (! PresetLibrary::load (e, p, error))
    {
        showToast ("Could not load \"" + e.name + "\": " + error);
        return;
    }
    proc.presetFile = e.factory ? juce::File() : e.file;
    const auto ext = e.file.getFileExtension().toLowerCase();
    loadPatch (p, ext == ".vital" ? "Vital" : ext == ".fxp" ? "Serum" : "Flux");
}

void FluxView::loadFile (const juce::File& f)
{
    Patch p;
    juce::String error;
    if (! PresetLibrary::loadFile (f, p, error))
    {
        showToast ("Could not load " + f.getFileName() + ": " + error);
        return;
    }
    proc.presetFile = f;
    const auto ext = f.getFileExtension().toLowerCase();
    loadPatch (p, ext == ".vital" ? "Vital" : ext == ".fxp" ? "Serum" : "Flux");
    if (p.importLog.isEmpty())
        showToast ("Loaded " + p.name);
}

void FluxView::stepPreset (int delta)
{
    browser.rescan();
    const auto& all = browser.getAllEntries();
    if (all.empty())
        return;
    const int n = (int) all.size();
    const int cur = browser.indexOfCurrent();
    const int next = cur < 0 ? (delta > 0 ? 0 : n - 1) : (cur + delta + n) % n;
    loadEntry (all[(size_t) next]);
}

void FluxView::savePreset()
{
    auto* w = new juce::AlertWindow ("Save preset", "Saved to your VoxWave Flux user folder.", juce::MessageBoxIconType::NoIcon, this);
    const bool isFactory = proc.presetFile == juce::File();
    w->addTextEditor ("name", isFactory && proc.presetName != "Init" ? proc.presetName + " 2" : proc.presetName, "Name");
    w->addTextEditor ("author", proc.presetAuthor, "Author");
    w->addComboBox ("category", PresetLibrary::categories(), "Category");
    if (auto* box = w->getComboBoxComponent ("category"))
        box->setSelectedItemIndex (juce::jmax (0, PresetLibrary::categories().indexOf (proc.presetCategory)));
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        if (r != 1)
            return;
        const auto name = juce::File::createLegalFileName (w->getTextEditorContents ("name").trim());
        if (name.isEmpty())
        {
            showToast ("Please enter a name");
            return;
        }
        proc.presetName = name;
        proc.presetAuthor = w->getTextEditorContents ("author").trim();
        if (auto* box = w->getComboBoxComponent ("category"))
            proc.presetCategory = box->getText();

        const auto file = PresetLibrary::userDirectory().getChildFile (proc.presetCategory).getChildFile (name + FluxPreset::fileExtension);
        file.getParentDirectory().createDirectory();
        if (FluxPreset::save (proc.capturePatch(), file))
        {
            proc.presetFile = file;
            showToast ("Saved \"" + name + "\"");
            browser.rescan();
            refreshAfterPatchChange();
        }
        else
            showToast ("Could not write " + file.getFullPathName());
    }), true);
}

void FluxView::importPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Load preset", PresetLibrary::userDirectory(), PresetLibrary::wildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& c)
                          {
                              const auto f = c.getResult();
                              if (f.existsAsFile())
                              {
                                  loadFile (f);
                                  browser.close();
                              }
                          });
}

void FluxView::showImportLog()
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Imported from " + lastImportSource,
                                            "These settings have no exact equivalent in VoxWave Flux and were approximated or skipped:\n\n- "
                                                + lastImportLog.joinIntoString ("\n- "),
                                            "OK", this);
}

bool FluxView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("flux;vital;fxp"))
            return true;
    return false;
}

void FluxView::filesDropped (const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("flux;vital;fxp"))
        {
            loadFile (juce::File (f));
            return;
        }
}
}

//==============================================================================
FluxEditor::FluxEditor (FluxProcessor& p) : AudioProcessorEditor (p), view (p)
{
    using flux::ui::FluxView;
    setOpaque (true);
    addAndMakeVisible (view);

    constexpr auto width = FluxView::designWidth, height = FluxView::designHeight;
    const auto saved = juce::jlimit (width * 3 / 5, width * 2, settings->file.getIntValue (editorWidthKey, width));

    setResizable (true, true);
    setResizeLimits (width * 3 / 5, height * 3 / 5, width * 2, height * 2);
    getConstrainer()->setFixedAspectRatio ((double) width / height);
    if (resizableCorner != nullptr)
        resizableCorner->setLookAndFeel (&view.getLookAndFeel());

    view.onScaleChosen = [this] (float s)
    {
        setSize (juce::roundToInt (FluxView::designWidth * s), juce::roundToInt (FluxView::designHeight * s));
    };

    setSize (saved, juce::roundToInt ((double) saved * height / width));
    rememberSize = true;
}

FluxEditor::~FluxEditor()
{
    if (resizableCorner != nullptr)
        resizableCorner->setLookAndFeel (nullptr);
}

void FluxEditor::resized()
{
    using flux::ui::FluxView;
    const auto scaleX = (float) getWidth() / (float) FluxView::designWidth;
    const auto scaleY = (float) getHeight() / (float) FluxView::designHeight;
    view.setTransform (juce::AffineTransform::scale (scaleX, scaleY));

    if (rememberSize)
        settings->file.setValue (editorWidthKey, getWidth());
}
