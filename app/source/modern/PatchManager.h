#pragma once
// TS Reborn Modern: the patch manager, laid out as The Usual Suspects' (gearmulator's tus_patchmanager.rml): three
// columns. Data sources (the TS's BankSets, all, recently used), categories and tags (each with its colour and
// count), and the patches as a list beside an info panel, or as a grid of six per row, one bank page a row. A search
// field sits under the patches and a status line under the info. A click loads a patch at once (the TS changes sound
// by MIDI); a double click or Enter loads it and goes back to the page before; the arrow keys step and load.
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

#include "TsLibrary.h"

namespace tsm {

class PatchManager : public juce::Component, private juce::ListBoxModel {
public:
    explicit PatchManager(Library& lib);
    ~PatchManager() override;

    std::function<void(int)> onLoad;          // a click, or the arrows
    std::function<void(int)> onLoadAndClose;  // a double click, or Enter
    std::function<void()> onClose;            // Escape
    std::function<void()> onRescan;
    std::function<void()> onSourcesChanged;  // a file or folder was added, rescanned or removed

    void refresh();              // names, tags or categories changed: filter and repaint
    void setCurrent(int index);  // the entry the TS is on
    void revealCurrent();        // scroll the list or grid to it
    void setStatus(const juce::String& text, bool busy);
    // The entry delta places from `current` in the patches as filtered and sorted now (wrapping).
    int step(int current, int delta) const;
    void focusSearch();

    // Data sources: all, recently used, each kind and BankSet, then one id per patch-file source (DECISION A152).
    enum Source { All = 0, Recent = 1, Sounds0 = 10, Presets0 = 20, AddFiles = 99, Files0 = 100 };
    void setSource(int s);
    void setCategory(const juce::String& c);  // a category, or empty
    void setTag(const juce::String& t);       // a tag, or empty
    void setSearch(const juce::String& text);
    void setGrid(bool grid);

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& k) override;

private:
    class Tree;
    class Grid;
    class Info;
    friend class Tree;
    friend class Grid;
    friend class Info;

    int getNumRows() override { return static_cast<int>(rows_.size()); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent& e) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent& e) override;
    void returnKeyPressed(int lastRow) override;
    void selectedRowsChanged(int lastRow) override;

    bool matches(const Entry& e, int index, int source, const juce::String& category, const juce::String& tag) const;
    int count(int source, const juce::String& category, const juce::String& tag) const;
    void refilter();
    void showPatchMenu(int index, juce::Component* target);
    void newTag(int forIndex);
    juce::String sourceName(int s) const;
    void chooseFiles();              // the "Add patch files" row: a file and folder chooser, async
    void showSourceMenu(int id, juce::Component* target);  // rescan, remove, show where it is
    void sourcesChanged();

    Library& lib_;
    std::vector<int> rows_;  // entry indices, filtered, in the TS's order (BankSet, bank, slot)
    int source_ = All;
    juce::String category_, tag_, search_;
    int current_ = -1, shown_ = -1;  // the TS's entry; the one the info panel describes
    bool quiet_ = false, grid_ = false, busy_ = false;
    juce::String status_;

    std::unique_ptr<Tree> sources_, tags_;
    juce::Viewport sourcesView_, tagsView_;
    std::unique_ptr<Grid> grid;
    std::unique_ptr<Info> info_;
    std::unique_ptr<juce::Viewport> gridView_;
    juce::ListBox list_{"Patches", this};
    juce::TextEditor searchBox_;
    juce::TextButton listButton_{"List"}, gridButton_{"Grid"}, rescan_{"Rescan names"};
    juce::Rectangle<int> colA_, colB_, colC_;
    std::unique_ptr<juce::FileChooser> chooser_;
};

}  // namespace tsm
