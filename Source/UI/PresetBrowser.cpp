#include "PresetBrowser.h"

namespace flux::ui
{
namespace
{
    juce::String sourceLabel (const PresetEntry& e)
    {
        if (e.factory) return "FACTORY";
        const auto ext = e.file.getFileExtension().toLowerCase();
        if (ext == ".vital") return "VITAL";
        if (ext == ".fxp") return "SERUM";
        return "USER";
    }
}

PresetBrowser::PresetBrowser (EditorContext& c) : ctx (c)
{
    juce::StringArray cats { "All" };
    cats.addArray (PresetLibrary::categories());
    cats.addArray ({ "User", "Imports" });
    for (const auto& cat : cats)
    {
        auto* b = categoryButtons.add (new PillButton (cat.toUpperCase()));
        b->setClickingTogglesState (false);
        b->onClick = [this, cat]
        {
            category = cat;
            for (auto* other : categoryButtons)
                other->setToggleState (other->getName() == cat, juce::dontSendNotification);
            applyFilter();
        };
        b->setName (cat);
        addAndMakeVisible (b);
    }
    categoryButtons[0]->setToggleState (true, juce::dontSendNotification);

    search.setTextToShowWhenEmpty ("Search name, author, category...", juce::Colours::grey);
    search.setFont (Font::font (13.0f));
    search.onTextChange = [this] { applyFilter(); };
    search.onEscapeKey = [this] { close(); };
    addAndMakeVisible (search);

    list.setRowHeight (26);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setOutlineThickness (0);
    addAndMakeVisible (list);

    saveButton.onClick = [this] { if (onSave) onSave(); };
    importButton.setTooltip ("Load a .flux, Vital (.vital) or Serum (.fxp) preset");
    importButton.onClick = [this] { if (onImport) onImport(); };
    folderButton.setTooltip ("User presets live here. Put .flux, .vital or .fxp files in this folder (subfolders = categories).");
    folderButton.onClick = []
    {
        auto dir = PresetLibrary::userDirectory();
        dir.createDirectory();
        dir.startAsProcess();
    };
    rescanButton.onClick = [this] { rescan(); };
    closeButton.onClick = [this] { close(); };
    for (auto* b : { &saveButton, &importButton, &folderButton, &rescanButton, &closeButton })
        addAndMakeVisible (b);

    setWantsKeyboardFocus (true);
    rescan();
}

void PresetBrowser::rescan()
{
    entries = PresetLibrary::allPresets();
    applyFilter();
}

void PresetBrowser::applyFilter()
{
    filtered.clear();
    const auto words = juce::StringArray::fromTokens (search.getText().toLowerCase(), " ", "");
    for (const auto& e : entries)
    {
        const auto src = sourceLabel (e);
        if (category == "User" && src != "USER") continue;
        if (category == "Imports" && src != "VITAL" && src != "SERUM") continue;
        if (category != "All" && category != "User" && category != "Imports" && e.category != category) continue;

        const auto hay = (e.name + " " + e.author + " " + e.category + " " + src).toLowerCase();
        bool ok = true;
        for (const auto& w : words)
            ok &= hay.contains (w);
        if (ok)
            filtered.push_back (e);
    }
    list.updateContent();
    list.repaint();

    const int cur = indexOfCurrent();
    for (int i = 0; i < (int) filtered.size(); ++i)
        if (cur >= 0 && filtered[(size_t) i].name == entries[(size_t) cur].name && filtered[(size_t) i].file == entries[(size_t) cur].file)
            list.selectRow (i, false, true);
}

int PresetBrowser::indexOfCurrent() const
{
    for (int i = 0; i < (int) entries.size(); ++i)
    {
        const auto& e = entries[(size_t) i];
        if (ctx.proc.presetFile != juce::File() ? e.file == ctx.proc.presetFile
                                                : (e.factory && e.name == ctx.proc.presetName))
            return i;
    }
    return -1;
}

void PresetBrowser::open()
{
    rescan();
    setVisible (true);
    toFront (true);
    search.grabKeyboardFocus();
}

void PresetBrowser::close()
{
    setVisible (false);
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    return false;
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    if (! sheetBounds().contains (e.getPosition()))
        close();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    g.fillAll (t.backgroundBottom.withAlpha (0.55f));
    const auto sheet = sheetBounds().toFloat();
    VoxWaveLookAndFeel::drawPanelShadow (g, t, sheet, VoxWaveLookAndFeel::panelRadius);
    g.setColour (t.popupBackground);
    g.fillRoundedRectangle (sheet, VoxWaveLookAndFeel::panelRadius);
    g.setColour (t.panelBorder);
    g.drawRoundedRectangle (sheet.reduced (0.5f), VoxWaveLookAndFeel::panelRadius, 1.0f);

    g.setColour (t.textPrimary);
    g.setFont (Font::font (14.0f, true, 2.0f));
    g.drawText ("PRESETS", sheet.reduced (20.0f, 14.0f).removeFromTop (20.0f), juce::Justification::centredLeft);
    g.setColour (t.textSecondary);
    g.setFont (Font::font (11.0f));
    g.drawText (juce::String ((int) filtered.size()) + " of " + juce::String ((int) entries.size()),
                sheet.reduced (20.0f, 14.0f).removeFromTop (20.0f), juce::Justification::centredRight);
}

void PresetBrowser::resized()
{
    auto sheet = sheetBounds().reduced (16, 12);
    sheet.removeFromTop (28);
    auto bottom = sheet.removeFromBottom (30);
    closeButton.setBounds (bottom.removeFromRight (80).reduced (2, 3));
    saveButton.setBounds (bottom.removeFromLeft (100).reduced (2, 3));
    importButton.setBounds (bottom.removeFromLeft (90).reduced (2, 3));
    folderButton.setBounds (bottom.removeFromLeft (110).reduced (2, 3));
    rescanButton.setBounds (bottom.removeFromLeft (80).reduced (2, 3));
    sheet.removeFromBottom (8);

    auto left = sheet.removeFromLeft (120);
    for (auto* b : categoryButtons)
    {
        b->setBounds (left.removeFromTop (28).reduced (0, 2));
        left.removeFromTop (2);
    }
    sheet.removeFromLeft (12);
    search.setBounds (sheet.removeFromTop (28));
    sheet.removeFromTop (8);
    list.setBounds (sheet);
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= (int) filtered.size())
        return;
    const auto& e = filtered[(size_t) row];
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    auto r = juce::Rectangle<int> (0, 0, width, height).reduced (0, 1);

    if (selected)
    {
        g.setColour (t.accent.withAlpha (0.22f));
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
    }
    else if (row % 2 == 1)
    {
        g.setColour (t.knobBody.withMultipliedAlpha (0.4f));
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
    }

    r.reduce (10, 0);
    const auto src = sourceLabel (e);
    auto badge = r.removeFromRight (64);
    g.setColour (src == "FACTORY" ? t.textInactive : t.accent.withAlpha (0.8f));
    g.setFont (Font::font (9.0f, true, 1.0f));
    g.drawText (src, badge, juce::Justification::centredRight);

    g.setColour (t.textSecondary);
    g.setFont (Font::font (11.0f));
    g.drawText (e.author, r.removeFromRight (140), juce::Justification::centredLeft, true);
    g.drawText (e.category, r.removeFromRight (90), juce::Justification::centredLeft, true);

    g.setColour (t.textPrimary);
    g.setFont (Font::font (13.0f, selected));
    g.drawText (e.name, r, juce::Justification::centredLeft, true);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    loadRow (row);
}

void PresetBrowser::loadRow (int row)
{
    if (row >= 0 && row < (int) filtered.size() && onLoad)
        onLoad (filtered[(size_t) row]);
}
}
