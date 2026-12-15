#pragma once

#include "Widgets.h"
#include "../Presets/PresetLibrary.h"

namespace flux::ui
{
/** Overlay with all factory and user presets: categories, search, load, save, import. */
class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (EditorContext&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void open();
    void close();
    void rescan();

    /** Visible (filtered) entries, used by the editor's prev / next buttons too. */
    const std::vector<PresetEntry>& getAllEntries() const { return entries; }
    int indexOfCurrent() const;

    std::function<void (const PresetEntry&)> onLoad;
    std::function<void()> onSave, onImport;

private:
    int getNumRows() override { return (int) filtered.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override { loadRow (row); }
    void loadRow (int row);

    void applyFilter();
    juce::Rectangle<int> sheetBounds() const { return getLocalBounds().reduced (60, 40); }

    EditorContext& ctx;
    std::vector<PresetEntry> entries, filtered;
    juce::String category = "All";
    juce::OwnedArray<PillButton> categoryButtons;
    juce::TextEditor search;
    juce::ListBox list { "Presets", this };
    PillButton saveButton { "SAVE AS...", true }, importButton { "IMPORT..." }, folderButton { "OPEN FOLDER" },
               rescanButton { "RESCAN" }, closeButton { "CLOSE" };
};
}
