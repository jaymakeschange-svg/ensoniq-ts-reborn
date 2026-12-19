#include "PatchManager.h"

#include "ModernLook.h"

namespace tsm {

namespace {
const juce::String kStarOn = juce::String(juce::CharPointer_UTF8("\xe2\x98\x85"));
const juce::String kDot = juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "));
constexpr int kRowH = 26;

void dot(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour) {
    g.setColour(colour);
    g.fillEllipse(juce::Rectangle<float>(r * 2, r * 2).withCentre(c));
}
}  // namespace

// ---------------------------------------------------------------------------------------------------- tree
// A column of The Usual Suspects' patch manager: groups and their items, each item with its count in brackets.
class PatchManager::Tree : public juce::Component {
public:
    struct Item {
        int id;              // < 0: a group heading
        juce::String label;
        juce::Colour colour;  // transparent: no dot
        int count = -1;       // -1: none shown
        bool action = false;  // "+ New tag": no selection, no count
    };
    std::function<std::vector<Item>()> items;
    std::function<int()> selected;
    std::function<void(int, const juce::MouseEvent&)> onClick;

    void paint(juce::Graphics& g) override {
        int y = 0;
        const int sel = selected ? selected() : -100;
        for (const auto& it : cache_) {
            const auto r = juce::Rectangle<float>(0, static_cast<float>(y), static_cast<float>(getWidth()), kRowH);
            if (it.id < 0) {
                drawCaps(g, it.label, r.withTrimmedLeft(8).withTrimmedTop(6), 11.0f, col::faint);
                y += kRowH;
                continue;
            }
            const bool on = it.id == sel, over = it.id == hover_;
            if (on || over) {
                g.setColour(on ? juce::Colour(0xff3a3d42) : col::buttonHi.withAlpha(0.55f));
                g.fillRoundedRectangle(r.reduced(2, 1), 4);
            }
            float x = 16;
            if (!it.colour.isTransparent()) {
                dot(g, {x + 4, r.getCentreY()}, 4.5f, it.colour);
                x += 16;
            }
            const auto f = uiFont(14.5f, on ? Weight::SemiBold : Weight::Regular);
            g.setFont(f);
            g.setColour(it.action ? col::dim : on ? col::bright : col::text);
            const float w = juce::GlyphArrangement::getStringWidth(f, it.label);
            g.drawText(it.label, r.withX(x).withWidth(std::min(w + 2, r.getWidth() - x - 40)),
                       juce::Justification::centredLeft, true);
            if (it.count >= 0 && !it.action) {
                // as tus_patchmanager.rcss's .pm-count: bold italic, in the accent colour
                g.setFont(uiFont(13.5f, Weight::Bold).italicised());
                g.setColour(on ? col::vfd : col::vfdDim);
                g.drawText(" (" + juce::String(it.count) + ")", r.withX(x + std::min(w + 2, r.getWidth() - x - 40)),
                           juce::Justification::centredLeft, false);
            }
            y += kRowH;
        }
    }
    void update() {
        cache_ = items ? items() : std::vector<Item>{};
        setSize(getWidth(), static_cast<int>(cache_.size()) * kRowH);
        repaint();
    }
    void mouseMove(const juce::MouseEvent& e) override {
        const int id = idAt(e.y);
        if (id != hover_) {
            hover_ = id;
            repaint();
        }
    }
    void mouseExit(const juce::MouseEvent&) override {
        hover_ = -100;
        repaint();
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int id = idAt(e.y);
        if (id >= 0 && onClick) onClick(id, e);
    }

private:
    int idAt(int y) const {
        const int i = y / kRowH;
        return i >= 0 && i < static_cast<int>(cache_.size()) ? cache_[static_cast<size_t>(i)].id : -100;
    }
    std::vector<Item> cache_;
    int hover_ = -100;
};

// ---------------------------------------------------------------------------------------------------- grid
// The grid layout: six patches a row, as the TS shows a bank page; a BankSet's ten banks are ten rows.
class PatchManager::Grid : public juce::Component {
public:
    explicit Grid(PatchManager& pm) : pm_(pm) {}
    static constexpr int kCols = 6, kCellH = 40;
    void update(int width) {
        const int rows = (static_cast<int>(pm_.rows_.size()) + kCols - 1) / kCols;
        setSize(width, std::max(1, rows * (kCellH + 6)));
        repaint();
    }
    void paint(juce::Graphics& g) override {
        const float cw = (getWidth() - (kCols - 1) * 6.0f) / kCols;
        for (size_t i = 0; i < pm_.rows_.size(); ++i) {
            const int index = pm_.rows_[i];
            const auto& e = pm_.lib_.entries()[static_cast<size_t>(index)];
            const int c = static_cast<int>(i) % kCols, r = static_cast<int>(i) / kCols;
            const juce::Rectangle<float> cell(c * (cw + 6), r * (kCellH + 6.0f), cw, kCellH);
            const bool cur = index == pm_.current_, over = static_cast<int>(i) == hover_;
            g.setColour(cur ? juce::Colour(0xff2f3a38) : over ? col::buttonHi : col::button);
            g.fillRoundedRectangle(cell, 5);
            g.setColour(cur ? col::vfdDim : col::edgeSoft);
            g.drawRoundedRectangle(cell.reduced(0.5f), 5, 1.0f);
            dot(g, {cell.getX() + 12, cell.getY() + 14}, 4.0f, categoryColour(e.category));
            g.setFont(uiFont(13.5f, Weight::SemiBold));
            g.setColour(cur ? col::vfd : e.name.isNotEmpty() ? col::bright : col::faint);
            g.drawText(e.name.isNotEmpty() ? e.name : juce::String(juce::CharPointer_UTF8("\xe2\x80\x94")),
                       cell.withTrimmedLeft(22).withTrimmedRight(6).withHeight(28), juce::Justification::centredLeft,
                       true);
            g.setFont(uiFont(11.5f));
            g.setColour(col::faint);
            g.drawText(e.location() + (e.favourite() ? "   " + kStarOn : juce::String()),
                       cell.withTrimmedLeft(22).withTop(cell.getY() + 22).withHeight(14),
                       juce::Justification::centredLeft, true);
        }
    }
    void mouseMove(const juce::MouseEvent& e) override {
        const int i = indexAt(e.position);
        if (i != hover_) {
            hover_ = i;
            repaint();
        }
    }
    void mouseExit(const juce::MouseEvent&) override {
        hover_ = -1;
        repaint();
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int i = indexAt(e.position);
        if (i < 0) return;
        const int index = pm_.rows_[static_cast<size_t>(i)];
        if (e.mods.isPopupMenu())
            pm_.showPatchMenu(index, this);
        else if (e.getNumberOfClicks() > 1 && pm_.onLoadAndClose)
            pm_.onLoadAndClose(index);
        else if (pm_.onLoad)
            pm_.onLoad(index);
    }

private:
    int indexAt(juce::Point<float> p) const {
        const float cw = (getWidth() - (kCols - 1) * 6.0f) / kCols;
        const int c = static_cast<int>(p.x / (cw + 6)), r = static_cast<int>(p.y / (kCellH + 6));
        const int i = r * kCols + c;
        return c < kCols && i >= 0 && i < static_cast<int>(pm_.rows_.size()) ? i : -1;
    }
    PatchManager& pm_;
    int hover_ = -1;
};

// ---------------------------------------------------------------------------------------------------- info
// As the patch manager's info panel: the name large, then Source, Category and Tags under their headlines.
class PatchManager::Info : public juce::Component {
public:
    explicit Info(PatchManager& pm) : pm_(pm) {}
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(14, 10);
        const int index = pm_.shown_ >= 0 ? pm_.shown_ : pm_.current_;
        tagAreas_.clear();
        addTag_ = {};
        star_ = {};
        if (index < 0) {
            g.setFont(uiFont(16.0f));
            g.setColour(col::dim);
            g.drawText("No patch selected", r.removeFromTop(30), juce::Justification::centredLeft, true);
            return;
        }
        const auto& e = pm_.lib_.entries()[static_cast<size_t>(index)];
        star_ = r.withLeft(r.getRight() - 30).withHeight(32);
        g.setFont(uiFont(22.0f));
        g.setColour(e.favourite() ? col::vfd : col::faint);
        g.drawText(e.favourite() ? kStarOn : juce::String(juce::CharPointer_UTF8("\xe2\x98\x86")), star_,
                   juce::Justification::centred, false);
        g.setFont(uiFont(25.0f, Weight::SemiBold));
        g.setColour(col::bright);
        g.drawFittedText(e.name.isNotEmpty() ? e.name : e.location(), r.removeFromTop(34).withTrimmedRight(34).toNearestInt(),
                         juce::Justification::centredLeft, 1);
        r.removeFromTop(10);
        const auto headline = [&](const char* t) {
            g.setFont(uiFont(13.0f));
            g.setColour(juce::Colour(0xff999999));
            g.drawText(t, r.removeFromTop(18), juce::Justification::centredLeft, false);
        };
        const auto text = [&](const juce::String& t, juce::Colour c = col::bright) {
            g.setFont(uiFont(15.0f));
            g.setColour(c);
            g.drawText(t, r.removeFromTop(22), juce::Justification::centredLeft, true);
            r.removeFromTop(8);
        };
        headline("Source");
        text(juce::String(e.rom() ? "ROM BankSet " : "User RAM BankSet ") + bankSetName(e.bankSet) + kDot + "Bank " +
             juce::String(e.bank) + kDot + (e.kind == Kind::Preset ? "Preset " : "Sound ") + juce::String(e.slot + 1));
        headline("Category");
        {
            auto line = r.removeFromTop(22);
            dot(g, {line.getX() + 5, line.getCentreY()}, 4.5f, categoryColour(e.category));
            g.setFont(uiFont(15.0f));
            g.setColour(col::bright);
            g.drawText((e.category.isNotEmpty() ? e.category : juce::String("Uncategorised")) +
                           (e.userCategory ? "" : "  (guessed)"),
                       line.withTrimmedLeft(16), juce::Justification::centredLeft, true);
            r.removeFromTop(8);
            categoryArea_ = line;
        }
        headline("Tags");
        auto line = r.removeFromTop(26);
        const auto all = pm_.lib_.tagNames();
        for (const auto& t : e.tags) {
            const auto f = uiFont(13.0f, Weight::SemiBold);
            const float w = juce::GlyphArrangement::getStringWidth(f, t) + 26;
            if (w > line.getWidth()) break;
            const auto chip = line.removeFromLeft(w);
            line.removeFromLeft(6);
            g.setColour(col::button);
            g.fillRoundedRectangle(chip, 13);
            dot(g, {chip.getX() + 10, chip.getCentreY()}, 3.5f, tagColour(t, all.indexOf(t)));
            g.setFont(f);
            g.setColour(col::text);
            g.drawText(t, chip.withTrimmedLeft(18), juce::Justification::centredLeft, false);
            tagAreas_.push_back({chip, t});
        }
        if (line.getWidth() > 60) {
            addTag_ = line.removeFromLeft(60);
            g.setColour(col::edgeSoft);
            g.drawRoundedRectangle(addTag_.reduced(0.5f), 13, 1.0f);
            g.setFont(uiFont(13.0f, Weight::SemiBold));
            g.setColour(col::dim);
            g.drawText("+ Tag", addTag_, juce::Justification::centred, false);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int index = pm_.shown_ >= 0 ? pm_.shown_ : pm_.current_;
        if (index < 0) return;
        if (star_.contains(e.position)) {
            pm_.lib_.setFavourite(index, !pm_.lib_.entries()[static_cast<size_t>(index)].favourite());
            pm_.refresh();
        } else if (addTag_.contains(e.position) || categoryArea_.contains(e.position)) {
            pm_.showPatchMenu(index, this);
        } else {
            for (const auto& [area, tag] : tagAreas_)
                if (area.contains(e.position)) {
                    // a click on a tag shows the patches that have it
                    pm_.setTag(tag);
                    return;
                }
        }
    }

private:
    PatchManager& pm_;
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> tagAreas_;
    juce::Rectangle<float> addTag_, star_, categoryArea_;
};

// ---------------------------------------------------------------------------------------------------- patch manager
PatchManager::PatchManager(Library& lib) : lib_(lib) {
    sources_ = std::make_unique<Tree>();
    sources_->items = [this] {
        std::vector<Tree::Item> v;
        const auto none = juce::Colours::transparentBlack;
        v.push_back({All, "All patches", none, count(All, {}, {})});
        v.push_back({Recent, "Recently used", none, count(Recent, {}, {})});
        v.push_back({-1, "ROM", none});
        for (int bs = 2; bs < kBankSets; ++bs)
            v.push_back({Sounds0 + bs, bankSetName(bs) + "  Sounds", none, count(Sounds0 + bs, {}, {})});
        for (int bs = 2; bs < kBankSets; ++bs)
            v.push_back({Presets0 + bs, bankSetName(bs) + "  Presets", none, count(Presets0 + bs, {}, {})});
        v.push_back({-2, "User RAM", none});
        for (int bs = 0; bs < 2; ++bs)
            v.push_back({Sounds0 + bs, bankSetName(bs) + "  Sounds", none, count(Sounds0 + bs, {}, {})});
        for (int bs = 0; bs < 2; ++bs)
            v.push_back({Presets0 + bs, bankSetName(bs) + "  Presets", none, count(Presets0 + bs, {}, {})});
        // DECISION A152: the files and folders the user added, as The Usual Suspects' patch manager lists its own
        // data sources. A source that failed to read keeps its row, with no count, so the reason can be seen.
        v.push_back({-3, "Patch files", none});
        for (const auto& src : lib_.sources()) {
            const auto label = src.name + (src.folder ? juce::String("/") : juce::String());
            v.push_back({Files0 + src.id, label, none, src.error.isNotEmpty() ? -1 : count(Files0 + src.id, {}, {})});
        }
        v.push_back({AddFiles, "+ Add patch files", none, -1, true});
        return v;
    };
    sources_->selected = [this] { return source_; };
    sources_->onClick = [this](int id, const juce::MouseEvent& e) {
        if (id == AddFiles) {
            chooseFiles();
            return;
        }
        if (id >= Files0 && (e.mods.isPopupMenu() || e.mods.isRightButtonDown())) {
            showSourceMenu(id - Files0, sources_.get());
            return;
        }
        setSource(id);
    };

    tags_ = std::make_unique<Tree>();
    tags_->items = [this] {
        std::vector<Tree::Item> v;
        v.push_back({-1, "Categories", juce::Colours::transparentBlack});
        for (int i = 0; i < categories().size(); ++i) {
            const auto& c = categories()[i];
            v.push_back({100 + i, c, categoryColour(c), count(source_, c, {})});
        }
        v.push_back({-2, "Tags", juce::Colours::transparentBlack});
        const auto names = lib_.tagNames();
        for (int i = 0; i < names.size(); ++i)
            v.push_back({200 + i, names[i], tagColour(names[i], i), count(source_, {}, names[i])});
        v.push_back({299, "+ New tag", juce::Colours::transparentBlack, -1, true});
        return v;
    };
    tags_->selected = [this] {
        if (category_.isNotEmpty()) return 100 + categories().indexOf(category_);
        if (tag_.isNotEmpty()) return 200 + lib_.tagNames().indexOf(tag_);
        return -100;
    };
    tags_->onClick = [this](int id, const juce::MouseEvent&) {
        if (id == 299) {
            newTag(-1);
        } else if (id >= 200) {
            const auto t = lib_.tagNames()[id - 200];
            setTag(t == tag_ ? juce::String() : t);
        } else if (id >= 100) {
            const auto c = categories()[id - 100];
            setCategory(c == category_ ? juce::String() : c);
        }
    };
    // each tree scrolls in its column
    sourcesView_.setViewedComponent(sources_.get(), false);
    tagsView_.setViewedComponent(tags_.get(), false);
    for (auto* v : {&sourcesView_, &tagsView_}) {
        v->setScrollBarsShown(true, false);
        v->setScrollBarThickness(8);
        addAndMakeVisible(*v);
    }

    grid = std::make_unique<Grid>(*this);
    gridView_ = std::make_unique<juce::Viewport>();
    gridView_->setViewedComponent(grid.get(), false);
    gridView_->setScrollBarsShown(true, false);
    addChildComponent(*gridView_);
    info_ = std::make_unique<Info>(*this);
    addAndMakeVisible(*info_);

    list_.setRowHeight(kRowH);
    list_.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(list_);

    searchBox_.setTextToShowWhenEmpty("Search...", col::faint);
    searchBox_.setFont(uiFont(15.0f));
    searchBox_.setIndents(10, 6);
    searchBox_.setEscapeAndReturnKeysConsumed(false);
    searchBox_.onTextChange = [this] {
        search_ = searchBox_.getText().trim();
        refilter();
    };
    searchBox_.onReturnKey = [this] {
        if (!rows_.empty() && onLoadAndClose) onLoadAndClose(rows_.front());
    };
    searchBox_.onEscapeKey = [this] {
        if (searchBox_.getText().isNotEmpty()) {
            searchBox_.clear();
            search_.clear();
            refilter();
        } else if (onClose) {
            onClose();
        }
    };
    addAndMakeVisible(searchBox_);

    listButton_.onClick = [this] { setGrid(false); };
    gridButton_.onClick = [this] { setGrid(true); };
    rescan_.onClick = [this] {
        if (onRescan) onRescan();
    };
    for (auto* b : {&listButton_, &gridButton_, &rescan_}) addAndMakeVisible(*b);
    listButton_.setToggleState(true, juce::dontSendNotification);
    refilter();
}

PatchManager::~PatchManager() {
    gridView_->setViewedComponent(nullptr, false);
    sourcesView_.setViewedComponent(nullptr, false);
    tagsView_.setViewedComponent(nullptr, false);
}

juce::String PatchManager::sourceName(int s) const {
    if (s == All) return "All patches";
    if (s == Recent) return "Recently used";
    if (s >= Files0) {
        const auto* src = lib_.source(s - Files0);
        return src != nullptr ? src->name : juce::String("Patch file");
    }
    const bool preset = s >= Presets0;
    const int bs = s - (preset ? Presets0 : Sounds0);
    return bankSetName(bs) + (preset ? " Presets" : " Sounds");
}

void PatchManager::paint(juce::Graphics& g) {
    drawGroup(g, colA_.toFloat(), "Data sources");
    drawGroup(g, colB_.toFloat(), "Categories & tags");
    drawGroup(g, colC_.toFloat(), "Patches");
    // the list's title line: where and how many
    const auto title = juce::Rectangle<float>(static_cast<float>(colC_.getX() + 110), static_cast<float>(colC_.getY() + 6),
                                              colC_.getWidth() - 260.0f, 20);
    g.setFont(uiFont(13.5f));
    g.setColour(col::dim);
    juce::String what = sourceName(source_);
    if (category_.isNotEmpty()) what << kDot << category_;
    if (tag_.isNotEmpty()) what << kDot << tag_;
    if (search_.isNotEmpty()) what << kDot << "\"" << search_ << "\"";
    g.drawText(what + "   " + juce::String(static_cast<int>(rows_.size())), title, juce::Justification::centredLeft, true);
    // the status line, under the info panel (tus_patchmanager.rcss's .pm-status)
    if (!grid_) {
        const auto st = info_->getBounds().toFloat().withY(static_cast<float>(info_->getBottom() + 6)).withHeight(30);
        g.setColour(col::well);
        g.fillRoundedRectangle(st, 6);
        g.setFont(uiFont(13.0f));
        g.setColour(busy_ ? col::vfd : col::dim);
        g.drawText(status_, st.reduced(10, 0).withTrimmedRight(static_cast<float>(rescan_.getWidth() + 6)),
                   juce::Justification::centredLeft, true);
    }
    // the divider between the list and the info
    if (!grid_) {
        g.setColour(col::edgeSoft);
        g.fillRect(static_cast<float>(list_.getRight() + 8), static_cast<float>(list_.getY()), 1.0f,
                   static_cast<float>(searchBox_.getBottom() - list_.getY()));
    }
}

void PatchManager::resized() {
    auto r = getLocalBounds();
    const int w = r.getWidth();
    colA_ = r.removeFromLeft(w * 21 / 100);
    r.removeFromLeft(8);
    colB_ = r.removeFromLeft(w * 18 / 100);
    r.removeFromLeft(8);
    colC_ = r;
    sourcesView_.setBounds(colA_.reduced(6, 8).withTrimmedTop(20));
    tagsView_.setBounds(colB_.reduced(6, 8).withTrimmedTop(20));
    sources_->setSize(sourcesView_.getWidth() - 10, sources_->getHeight());
    tags_->setSize(tagsView_.getWidth() - 10, tags_->getHeight());
    sources_->update();
    tags_->update();

    auto c = colC_.reduced(12, 8);
    auto top = c.removeFromTop(24);
    gridButton_.setBounds(top.removeFromRight(54));
    top.removeFromRight(4);
    listButton_.setBounds(top.removeFromRight(54));
    c.removeFromTop(8);
    if (grid_) {
        auto bottom = c.removeFromBottom(30);
        searchBox_.setBounds(bottom.removeFromLeft(bottom.getWidth() * 2 / 5));
        rescan_.setBounds(bottom.removeFromRight(128));
        c.removeFromBottom(8);
        gridView_->setBounds(c);
        grid->update(c.getWidth() - gridView_->getScrollBarThickness() - 4);
        info_->setVisible(false);
    } else {
        auto left = c.removeFromLeft(c.getWidth() * 47 / 100);
        c.removeFromLeft(17);
        auto bottomL = left.removeFromBottom(30);
        searchBox_.setBounds(bottomL);
        left.removeFromBottom(8);
        list_.setBounds(left);
        auto statusRow = c.removeFromBottom(30);
        rescan_.setBounds(statusRow.removeFromRight(124).reduced(3, 3));
        c.removeFromBottom(6);
        info_->setBounds(c);
        info_->setVisible(true);
    }
    gridView_->setVisible(grid_);
    list_.setVisible(!grid_);
}

bool PatchManager::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress::escapeKey && onClose) {
        onClose();
        return true;
    }
    return false;
}

void PatchManager::focusSearch() { searchBox_.grabKeyboardFocus(); }

void PatchManager::setSource(int s) {
    source_ = s;
    refilter();
}

void PatchManager::setCategory(const juce::String& c) {
    category_ = c;
    tag_.clear();
    refilter();
}

void PatchManager::setTag(const juce::String& t) {
    tag_ = t;
    category_.clear();
    refilter();
}

void PatchManager::setSearch(const juce::String& text) {
    searchBox_.setText(text, juce::dontSendNotification);
    search_ = text.trim();
    refilter();
}

void PatchManager::setGrid(bool g) {
    grid_ = g;
    listButton_.setToggleState(!g, juce::dontSendNotification);
    gridButton_.setToggleState(g, juce::dontSendNotification);
    resized();
    refilter();
}

void PatchManager::setStatus(const juce::String& text, bool busy) {
    if (text == status_ && busy == busy_) return;
    status_ = text;
    busy_ = busy;
    rescan_.setEnabled(!busy);
    repaint();
}

void PatchManager::refresh() {
    refilter();
    sources_->update();
    tags_->update();
    info_->repaint();
}

void PatchManager::setCurrent(int index) {
    if (index == current_) return;
    current_ = index;
    shown_ = -1;
    const auto it = std::find(rows_.begin(), rows_.end(), index);
    {
        const juce::ScopedValueSetter<bool> q(quiet_, true);
        if (it != rows_.end()) list_.selectRow(static_cast<int>(it - rows_.begin()), true, true);
    }
    list_.repaint();
    grid->repaint();
    info_->repaint();
}

void PatchManager::revealCurrent() {
    const auto it = std::find(rows_.begin(), rows_.end(), current_);
    if (it == rows_.end()) return;
    const int row = static_cast<int>(it - rows_.begin());
    list_.scrollToEnsureRowIsOnscreen(row);
    const int gridY = (row / Grid::kCols) * (Grid::kCellH + 6);
    if (gridY < gridView_->getViewPositionY() || gridY > gridView_->getViewPositionY() + gridView_->getHeight() - Grid::kCellH)
        gridView_->setViewPosition(0, std::max(0, gridY - gridView_->getHeight() / 3));
}

int PatchManager::step(int current, int delta) const {
    if (rows_.empty()) return current;
    const auto it = std::find(rows_.begin(), rows_.end(), current);
    const int n = static_cast<int>(rows_.size());
    if (it == rows_.end()) return delta > 0 ? rows_.front() : rows_.back();
    const int row = static_cast<int>(it - rows_.begin());
    return rows_[static_cast<size_t>(((row + delta) % n + n) % n)];
}

bool PatchManager::matches(const Entry& e, int index, int source, const juce::String& category,
                           const juce::String& tag) const {
    // DECISION A152: a patch read from a file has no BankSet, so a BankSet source never matches one, and a file
    // source matches only its own. Duplicates are hidden everywhere except inside the source that holds them, so
    // opening one file still shows all of it.
    const bool ownSource = source >= Files0 && e.fromFile() && e.source == source - Files0;
    if (lib_.hideDuplicates() && !ownSource && lib_.duplicate(index)) return false;
    if (source == Recent) {
        if (std::find(lib_.recent().begin(), lib_.recent().end(), index) == lib_.recent().end()) return false;
    } else if (source >= Files0) {
        if (!ownSource) return false;
    } else if (source != All) {
        if (e.fromFile()) return false;
        const bool preset = source >= Presets0;
        const int bs = source - (preset ? Presets0 : Sounds0);
        if (e.kind != (preset ? Kind::Preset : Kind::Sound) || e.bankSet != bs) return false;
    }
    if (category.isNotEmpty() && e.category != category) return false;
    if (tag.isNotEmpty() && !e.tags.contains(tag)) return false;
    return true;
}

int PatchManager::count(int source, const juce::String& category, const juce::String& tag) const {
    int n = 0;
    for (int i = 0; i < lib_.size(); ++i)
        if (matches(lib_.entries()[static_cast<size_t>(i)], i, source, category, tag)) ++n;
    return n;
}

void PatchManager::refilter() {
    rows_.clear();
    juce::StringArray words;
    words.addTokens(search_.toLowerCase(), " ", "");
    words.removeEmptyStrings();
    for (int i = 0; i < lib_.size(); ++i) {
        const auto& e = lib_.entries()[static_cast<size_t>(i)];
        if (!matches(e, i, source_, category_, tag_)) continue;
        if (!words.isEmpty()) {
            const auto hay = (e.name + " " + e.category + " " + e.tags.joinIntoString(" ") + " " + e.location() + " " +
                              (e.kind == Kind::Preset ? "preset" : "sound"))
                                 .toLowerCase();
            bool all = true;
            for (const auto& w : words) all = all && hay.contains(w);
            if (!all) continue;
        }
        rows_.push_back(i);
    }
    if (source_ == Recent) {  // newest first, as used
        std::vector<int> ordered;
        for (int i : lib_.recent())
            if (std::find(rows_.begin(), rows_.end(), i) != rows_.end()) ordered.push_back(i);
        rows_ = ordered;
    }
    list_.updateContent();
    {
        const juce::ScopedValueSetter<bool> q(quiet_, true);
        const auto it = std::find(rows_.begin(), rows_.end(), current_);
        if (it != rows_.end())
            list_.selectRow(static_cast<int>(it - rows_.begin()), true, true);
        else
            list_.deselectAllRows();
    }
    grid->update(gridView_->getWidth() - gridView_->getScrollBarThickness() - 4);
    sources_->update();
    tags_->update();
    list_.repaint();
    info_->repaint();
    repaint();
}

void PatchManager::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) {
    if (row < 0 || row >= static_cast<int>(rows_.size())) return;
    const int index = rows_[static_cast<size_t>(row)];
    const auto& e = lib_.entries()[static_cast<size_t>(index)];
    const bool cur = index == current_;
    const auto r = juce::Rectangle<float>(0, 0, static_cast<float>(w), static_cast<float>(h));
    if (cur || selected) {
        g.setColour(cur ? juce::Colour(0xff2f3a38) : juce::Colour(0xff3a3d42));
        g.fillRoundedRectangle(r.reduced(1, 1), 4);
    }
    dot(g, {10, r.getCentreY()}, 4.5f, categoryColour(e.category));
    g.setFont(uiFont(14.5f, cur ? Weight::SemiBold : Weight::Regular));
    g.setColour(cur ? col::vfd : e.name.isNotEmpty() ? col::bright : col::faint);
    g.drawText(e.name.isNotEmpty() ? e.name : juce::String(juce::CharPointer_UTF8("\xe2\x80\x94")),
               r.withTrimmedLeft(22).withTrimmedRight(96), juce::Justification::centredLeft, true);
    g.setFont(uiFont(12.5f));
    g.setColour(col::faint);
    g.drawText((e.favourite() ? kStarOn + "  " : juce::String()) + e.location(), r.withTrimmedRight(8),
               juce::Justification::centredRight, false);
}

void PatchManager::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    if (row < 0 || row >= static_cast<int>(rows_.size())) return;
    const int index = rows_[static_cast<size_t>(row)];
    if (e.mods.isPopupMenu()) {
        shown_ = index;
        info_->repaint();
        showPatchMenu(index, &list_);
        return;
    }
    if (onLoad) onLoad(index);
}

void PatchManager::listBoxItemDoubleClicked(int row, const juce::MouseEvent&) {
    if (row >= 0 && row < static_cast<int>(rows_.size()) && onLoadAndClose) onLoadAndClose(rows_[static_cast<size_t>(row)]);
}

void PatchManager::returnKeyPressed(int lastRow) {
    if (lastRow >= 0 && lastRow < static_cast<int>(rows_.size()) && onLoadAndClose)
        onLoadAndClose(rows_[static_cast<size_t>(lastRow)]);
}

// The arrows move the selection and the TS follows, as the patch manager loads as it steps.
void PatchManager::selectedRowsChanged(int lastRow) {
    if (quiet_ || lastRow < 0 || lastRow >= static_cast<int>(rows_.size())) return;
    if (!juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() && onLoad) onLoad(rows_[static_cast<size_t>(lastRow)]);
}

void PatchManager::showPatchMenu(int index, juce::Component* target) {
    const auto& e = lib_.entries()[static_cast<size_t>(index)];
    juce::PopupMenu m, cats, tags;
    m.addSectionHeader(e.displayName() + "   " + e.location());
    m.addItem("Load", [this, index] {
        if (onLoad) onLoad(index);
    });
    for (const auto& c : categories())
        cats.addItem(c, true, c == e.category, [this, index, c] {
            lib_.setCategory(index, c);
            refresh();
        });
    cats.addSeparator();
    cats.addItem("Guess from the name", e.userCategory, false, [this, index] {
        lib_.setCategory(index, {});
        refresh();
    });
    m.addSubMenu("Category", cats);
    for (const auto& t : lib_.tagNames())
        tags.addItem(t, true, e.tags.contains(t), [this, index, t] {
            lib_.setTag(index, t, !lib_.entries()[static_cast<size_t>(index)].tags.contains(t));
            refresh();
        });
    tags.addSeparator();
    tags.addItem("New tag...", [this, index] { newTag(index); });
    m.addSubMenu("Tags", tags);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target).withMousePosition());
}

void PatchManager::newTag(int forIndex) {
    auto* w = new juce::AlertWindow("New tag", "A name for the tag:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", {}, {});
    w->addButton("Add", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PatchManager> self(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w, forIndex](int result) {
                           const auto name = w->getTextEditorContents("name").trim();
                           if (self == nullptr || result != 1 || name.isEmpty()) return;
                           self->lib_.addTagName(name);
                           if (forIndex >= 0) self->lib_.setTag(forIndex, name, true);
                           self->refresh();
                       }),
                       true);
}


// DECISION A152: adding a source. Files and folders are chosen in two separate dialogs, because a chooser that takes
// both at once is not dependable across hosts. Nothing is written to what is chosen; it is only read.
void PatchManager::chooseFiles() {
    juce::PopupMenu m;
    m.addItem(1, "Add files...");
    m.addItem(2, "Add a folder...");
    if (!lib_.sources().empty() || lib_.fileEntryCount() > 0) {
        m.addSeparator();
        m.addItem(3, "Hide duplicate patches", true, lib_.hideDuplicates());
        m.addItem(4, "Rescan every file source");
    }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(sources_.get()), [this](int r) {
        if (r == 3) {
            lib_.setHideDuplicates(!lib_.hideDuplicates());
            sourcesChanged();
            return;
        }
        if (r == 4) {
            setStatus("Rescanning the patch files...", true);
            lib_.rescanSources();
            sourcesChanged();
            return;
        }
        if (r != 1 && r != 2) return;
        const bool folder = r == 2;
        chooser_ = std::make_unique<juce::FileChooser>(folder ? "Add a folder of TS patches" : "Add TS patch files",
                                                       juce::File(), folder ? juce::String() : "*.syx;*.mid;*.midi");
        const int flags = juce::FileBrowserComponent::openMode |
                          (folder ? juce::FileBrowserComponent::canSelectDirectories
                                  : juce::FileBrowserComponent::canSelectFiles |
                                        juce::FileBrowserComponent::canSelectMultipleItems);
        chooser_->launchAsync(flags, [this](const juce::FileChooser& fc) {
            const auto picked = fc.getResults();
            if (picked.isEmpty()) return;
            juce::StringArray added, failed;
            for (const auto& f : picked) {
                juce::String err;
                const int id = lib_.addSource(f, err);
                if (id == 0) {
                    failed.add(f.getFileName() + " (" + err + ")");
                    continue;
                }
                const auto* src = lib_.source(id);
                added.add(f.getFileName() + ": " + juce::String(src->patches) + " patches" +
                          (src->duplicates > 0 ? ", " + juce::String(src->duplicates) + " already held"
                                               : juce::String()));
            }
            sourcesChanged();
            juce::String msg = added.joinIntoString("; ");
            if (!failed.isEmpty()) msg += (msg.isEmpty() ? "" : " - ") + juce::String("not read: ") +
                                          failed.joinIntoString("; ");
            setStatus(msg, false);
        });
    });
}

void PatchManager::showSourceMenu(int id, juce::Component* target) {
    const auto* src = lib_.source(id);
    if (src == nullptr) return;
    juce::PopupMenu m;
    m.addSectionHeader(src->name);
    m.addItem(1, "Rescan");
    m.addItem(2, "Remove from the library");
    if (src->error.isNotEmpty() || !src->notes.isEmpty()) {
        m.addSeparator();
        m.addItem(3, "What was skipped...");
    }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target), [this, id](int r) {
        const auto* s = lib_.source(id);
        if (s == nullptr) return;
        if (r == 1) {
            lib_.rescanSource(id);
            sourcesChanged();
            setStatus(s->name + ": " + juce::String(s->patches) + " patches", false);
        } else if (r == 2) {
            const auto name = s->name;
            if (source_ == Files0 + id) setSource(All);
            lib_.removeSource(id);
            sourcesChanged();
            setStatus(name + " removed from the library; the file itself is untouched.", false);
        } else if (r == 3) {
            juce::String what = s->error.isNotEmpty() ? s->error : juce::String();
            if (!s->notes.isEmpty()) what += (what.isEmpty() ? "" : " - ") + s->notes.joinIntoString("; ");
            setStatus(what, false);
        }
    });
}

void PatchManager::sourcesChanged() {
    lib_.saveSoon();
    refresh();
    if (onSourcesChanged) onSourcesChanged();
}

}  // namespace tsm
