#include "ModernEditor.h"

#include <cstring>
#include <utility>

#include "../AppSettings.h"
#include "../PanelEditor.h"
#include "../Processor.h"
#include "TsArt.h"
#include "app/panel_layout.h"

namespace tsm {

using ens::ts::Button;

namespace {
// The design size; the window scales it. As The Usual Suspects' skins: a header with the display, the knobs and the
// page buttons, the page below it, and here the keyboard at the bottom.
constexpr int kW = 1200, kH = 760;
const juce::Rectangle<int> kHeader{0, 0, kW, 212};
const juce::Rectangle<int> kBody{20, 222, kW - 40, 396};
const juce::Rectangle<int> kKeys{20, 628, kW - 40, 120};
constexpr int kSeqLed = 16;  // panel_layout.h kSeqLedId: the Seqs/Songs LED, from the snapshot's seqLed

juce::String panelText(const ens::ts::PanelState& panel) {
    return juce::String(ens::ts::rowText(panel, 0)) + " " + juce::String(ens::ts::rowText(panel, 1));
}

bool isEditBufferPage(const juce::String& text) {
    return text.containsIgnoreCase("WRITE EDIT") || text.containsIgnoreCase("PRESET EDITED") ||
           text.containsIgnoreCase("*EDITED*");
}

int exitSoftKey(const ens::ts::PanelState& panel) {
    const Button top[] = {Button::Soft1, Button::Soft2, Button::Soft3};
    const Button bottom[] = {Button::Soft4, Button::Soft5, Button::Soft6};
    for (int row = 0; row < 2; ++row) {
        const juce::String line(ens::ts::rowText(panel, row));
        const int at = line.indexOfIgnoreCase("EXIT");
        if (at < 0) continue;
        const int zone = juce::jlimit(0, 2, ((at + 2) * 3) / ens::ts::kPanelCols);
        return static_cast<int>(row == 0 ? top[zone] : bottom[zone]);
    }
    return isEditBufferPage(panelText(panel)) ? static_cast<int>(Button::Soft6) : -1;
}

const juce::String kStarOn = juce::String(juce::CharPointer_UTF8("\xe2\x98\x85"));
const juce::String kStarOff = juce::String(juce::CharPointer_UTF8("\xe2\x98\x86"));
const juce::String kDot = juce::String(juce::CharPointer_UTF8("  \xc2\xb7  "));

bool ledLit(const ens::app::Snapshot& s, int led, bool blink) {
    if (led < 0) return false;
    if (led == kSeqLed) return s.seqLed;
    const bool on = (s.panel.leds >> led) & 1u, flash = (s.panel.leds >> (16 + led)) & 1u;
    return on || (flash && blink);
}

std::unique_ptr<juce::Drawable> svg(const char* data, int size) {
    return juce::Drawable::createFromImageData(data, static_cast<size_t>(size));
}

void chevron(juce::Graphics& g, juce::Rectangle<float> r, bool right, juce::Colour c) {
    const auto m = r.getCentre();
    const float s = std::min(r.getWidth(), r.getHeight()) * 0.22f;
    juce::Path p;
    p.startNewSubPath(m.x + (right ? -s * 0.5f : s * 0.5f), m.y - s);
    p.lineTo(m.x + (right ? s * 0.5f : -s * 0.5f), m.y);
    p.lineTo(m.x + (right ? -s * 0.5f : s * 0.5f), m.y + s);
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void knobStyle(juce::Slider& k) {
    k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    k.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    k.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k.setMouseDragSensitivity(220);
}
}  // namespace


// ================================================================================================== HwButton
// One of the TS's own buttons: a click presses and releases it; a right click holds it down until the next click
// (for the TS's two-button shortcuts, as the original panel's latch).
class HwButton : public juce::Component, public juce::SettableTooltipClient {
public:
    enum class Style { Pill, Pad, Mode, Big };
    HwButton(ModernEditor& ed, juce::String label, Button code, int led = -1, Style style = Style::Pill)
        : ed_(ed), label_(std::move(label)), code_(code), led_(led), style_(style) {
        setTooltip(label_.replace("\n", " ") + "   (right-click holds it down)");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void setLed(bool on) {
        if (on != ledOn_) {
            ledOn_ = on;
            repaint();
        }
    }
    int led() const { return led_; }
    Button code() const { return code_; }
    void forget() {  // the engine was replaced: nothing is held on the new one
        down_ = latched_ = false;
        repaint();
    }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(1.0f);
        const bool held = down_ || latched_, over = isMouseOver();
        if (style_ == Style::Pad) {
            // the soft buttons: slim bars at the display's edge, as on the TS
            const auto bar = r.withSizeKeepingCentre(r.getWidth(), std::min(r.getHeight(), 14.0f));
            g.setColour(held ? col::vfd.withAlpha(0.35f) : over ? col::buttonHi : col::button);
            g.fillRoundedRectangle(bar, 4.0f);
            g.setColour(held ? col::vfd : col::edge);
            g.drawRoundedRectangle(bar.reduced(0.5f), 4.0f, 1.0f);
            return;
        }
        const float rad = style_ == Style::Mode ? 7.0f : 6.0f;
        g.setColour(held ? col::buttonDown : over ? col::buttonHi : col::button);
        g.fillRoundedRectangle(r, rad);
        if (!held) {
            juce::ColourGradient sheen(juce::Colours::white.withAlpha(0.05f), 0, r.getY(), juce::Colours::transparentWhite,
                                       0, r.getCentreY(), false);
            g.setGradientFill(sheen);
            g.fillRoundedRectangle(r, rad);
        }
        g.setColour(latched_ ? col::vfd : ledOn_ && style_ == Style::Mode ? col::vfdDim : col::edgeSoft);
        g.drawRoundedRectangle(r.reduced(0.5f), rad, latched_ ? 1.6f : 1.0f);
        auto text = r;
        if (led_ >= 0) drawLed(g, {r.getX() + 11, r.getY() + 11}, 3.2f, ledOn_);
        const auto lines = juce::StringArray::fromLines(label_);
        if (style_ == Style::Big) {
            g.setFont(uiFont(std::min(30.0f, r.getHeight() * 0.42f), Weight::SemiBold));
            g.setColour(held ? col::vfd : ledOn_ ? col::bright : col::text);
            g.drawText(label_, text, juce::Justification::centred, false);
            return;
        }
        const float h = std::min(13.0f, r.getHeight() * (lines.size() > 1 ? 0.34f : 0.42f));
        const auto c = held ? col::vfd : ledOn_ && style_ == Style::Mode ? col::bright : col::text;
        if (lines.size() == 1) {
            drawCaps(g, label_, text, h, c, juce::Justification::centred, 0.08f);
        } else {
            const float lh = h * 1.15f, top = text.getCentreY() - lh * lines.size() / 2.0f;
            for (int i = 0; i < lines.size(); ++i)
                drawCaps(g, lines[i], {text.getX(), top + i * lh, text.getWidth(), lh}, h, c,
                         juce::Justification::centred, 0.06f);
        }
    }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) {
            latched_ = !latched_;
            ed_.press(code_, latched_);
        } else if (latched_) {  // a click lets a held button go
            latched_ = false;
            ed_.press(code_, false);
        } else {
            down_ = true;
            ed_.press(code_, true);
        }
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (down_) {
            down_ = false;
            ed_.press(code_, false);
        }
        repaint();
    }

private:
    ModernEditor& ed_;
    juce::String label_;
    Button code_;
    int led_;
    Style style_;
    bool down_ = false, latched_ = false, ledOn_ = false;
};

// ================================================================================================== the display
// The 2 x 40 display, drawn as the original panel draws it (A141's font and cursor bar, A113's blink), larger. Its
// six thirds are the soft buttons' places: clicking one presses that soft button.
class VfdView : public juce::Component {
public:
    explicit VfdView(ModernEditor& ed) : ed_(ed) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paint(juce::Graphics& g) override {
        const auto b = getLocalBounds().toFloat();
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillRoundedRectangle(b.translated(0, 2), 10);
        g.setColour(col::vfdBack);
        g.fillRoundedRectangle(b, 10);
        g.setColour(col::edge);
        g.drawRoundedRectangle(b.reduced(0.5f), 10, 1.2f);
        const auto area = text();
        const float cell = area.getWidth() / ens::ts::kPanelCols, rowH = area.getHeight() / 2;
        // the zone under the mouse
        if (hover_ >= 0) {
            g.setColour(col::vfd.withAlpha(held_ == hover_ ? 0.16f : 0.07f));
            g.fillRoundedRectangle(zone(hover_).expanded(2, 2), 6);
        }
        const auto err = ed_.romError();
        const auto& p = ed_.snap().panel;
        const auto vfd = vfdFont(cell);
        const float em = cell / 0.72f, baseDrop = rowH / 2.0f + 0.438f * em;
        for (int row = 0; row < 2; ++row)
            for (int c = 0; c < ens::ts::kPanelCols; ++c) {
                const juce::Rectangle<float> r(area.getX() + c * cell, area.getY() + row * rowH, cell, rowH);
                int code = ' ';
                bool hide = false, under = false;
                if (err.isNotEmpty()) {
                    const auto line = displayMessageRow(err, row);
                    if (c < line.length()) code = static_cast<int>(line[c]) & 0x7F;
                } else {
                    code = static_cast<unsigned char>(p.text[row][c]);
                    const bool flash = (p.blink[row] >> c) & 1u, off = flash && !ed_.blinkOn();
                    under = ((p.underline[row] >> c) & 1u) != 0;
                    hide = off && !under;
                    under = under && !off;
                }
                if (!hide && code > 0x20 && code <= 0x7E) {
                    juce::GlyphArrangement glyph;
                    glyph.addLineOfText(vfd, juce::String::charToString(static_cast<juce::juce_wchar>(code)), r.getX(),
                                        r.getY() + baseDrop);
                    // the phosphor's glow, then the glyph
                    g.setColour(col::vfd.withAlpha(0.18f));
                    for (const auto off : {-0.8f, 0.8f}) {
                        juce::GlyphArrangement halo(glyph);
                        halo.moveRangeOfGlyphs(0, -1, off, 0);
                        halo.draw(g);
                    }
                    g.setColour(col::vfd);
                    glyph.draw(g);
                }
                if (under) {
                    g.setColour(col::vfd);
                    const auto bar = vfdCursorBar(cell, {r.getX(), r.getY() + baseDrop});
                    g.fillRoundedRectangle(bar, bar.getHeight() / 2.0f);
                }
            }
        // glass
        juce::ColourGradient glass(juce::Colours::white.withAlpha(0.045f), 0, b.getY(), juce::Colours::transparentWhite,
                                   0, b.getCentreY(), false);
        g.setGradientFill(glass);
        g.fillRoundedRectangle(b.reduced(2), 9);
    }
    void mouseMove(const juce::MouseEvent& e) override { setHover(zoneAt(e.position)); }
    void mouseExit(const juce::MouseEvent&) override { setHover(-1); }
    void mouseDown(const juce::MouseEvent& e) override {
        held_ = zoneAt(e.position);
        if (held_ >= 0) ed_.press(kSoft[held_], true);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (held_ >= 0) ed_.press(kSoft[held_], false);
        held_ = -1;
        repaint();
    }

private:
    static constexpr Button kSoft[6] = {Button::Soft1, Button::Soft2, Button::Soft3,
                                        Button::Soft4, Button::Soft5, Button::Soft6};
    juce::Rectangle<float> text() const { return getLocalBounds().toFloat().reduced(22, 16); }
    // The thirds of each row, split where the bank page's name fields split (columns 17 and 29).
    juce::Rectangle<float> zone(int z) const {
        const auto a = text();
        const float cell = a.getWidth() / ens::ts::kPanelCols;
        static const int edges[4] = {0, 17, 29, 40};
        const int third = z % 3, row = z / 3;
        return {a.getX() + edges[third] * cell, a.getY() + row * a.getHeight() / 2,
                (edges[third + 1] - edges[third]) * cell, a.getHeight() / 2};
    }
    int zoneAt(juce::Point<float> p) const {
        for (int z = 0; z < 6; ++z)
            if (zone(z).expanded(4, 4).contains(p)) return z;
        return -1;
    }
    void setHover(int z) {
        if (z != hover_) {
            hover_ = z;
            repaint();
        }
    }
    ModernEditor& ed_;
    int hover_ = -1, held_ = -1;
};


// ================================================================================================== icon button
class IconButton : public juce::Button {
public:
    enum class Icon { Gear, Disk };
    IconButton(const juce::String& name, Icon icon) : juce::Button(name), icon_(icon) {
        setTooltip(name);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paintButton(juce::Graphics& g, bool over, bool down) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(down ? col::buttonDown : over ? col::buttonHi : col::button);
        g.fillRoundedRectangle(r, 6);
        g.setColour(col::edgeSoft);
        g.drawRoundedRectangle(r, 6, 1.0f);
        const auto c = r.getCentre();
        g.setColour(over ? col::bright : col::text);
        if (icon_ == Icon::Gear) {
            for (int i = 0; i < 8; ++i) {
                const float a = i * juce::MathConstants<float>::twoPi / 8;
                juce::Path tooth;
                tooth.addRoundedRectangle(-1.9f, -9.0f, 3.8f, 5.0f, 1.0f);
                g.fillPath(tooth, juce::AffineTransform::rotation(a).translated(c.x, c.y));
            }
            g.fillEllipse(juce::Rectangle<float>(13.0f, 13.0f).withCentre(c));
            g.setColour(down ? col::buttonDown : over ? col::buttonHi : col::button);
            g.fillEllipse(juce::Rectangle<float>(5.0f, 5.0f).withCentre(c));
        } else {
            // a floppy: the body, the shutter, the label
            const auto d = juce::Rectangle<float>(16, 16).withCentre(c);
            g.drawRoundedRectangle(d, 2.0f, 1.6f);
            g.fillRect(juce::Rectangle<float>(d.getX() + 4, d.getY(), 8, 5));
            g.drawRect(juce::Rectangle<float>(d.getX() + 3.5f, d.getY() + 8.5f, 9, 6), 1.2f);
        }
    }

private:
    Icon icon_;
};


// ================================================================================================== page buttons
// The round page buttons of The Usual Suspects' skins: lit when their page is shown.
class PageButton : public juce::Component, public juce::SettableTooltipClient {
public:
    PageButton(juce::String label, std::function<void()> click) : label_(std::move(label)), click_(std::move(click)) {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void setActive(bool a) {
        if (a != active_) {
            active_ = a;
            repaint();
        }
    }
    void paint(juce::Graphics& g) override {
        const auto b = getLocalBounds().toFloat();
        const float d = std::min(b.getWidth() - 8, b.getHeight() - 22);
        const auto c = juce::Rectangle<float>(d, d).withCentre({b.getCentreX(), 4 + d / 2});
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillEllipse(c.translated(0, 2).expanded(1));
        juce::ColourGradient body(juce::Colour(0xff3b3e44), c.getCentreX(), c.getY(), juce::Colour(0xff1b1c1f),
                                  c.getCentreX(), c.getBottom(), false);
        g.setGradientFill(body);
        g.fillEllipse(c);
        g.setColour(active_ ? col::vfd : isMouseOver() ? col::edge.brighter(0.3f) : col::edge);
        g.drawEllipse(c.reduced(1), active_ ? 2.2f : 1.2f);
        if (active_) {
            juce::ColourGradient glow(col::vfd.withAlpha(0.55f), c.getCentreX(), c.getCentreY(), col::vfd.withAlpha(0.0f),
                                      c.getCentreX() + d * 0.32f, c.getCentreY(), true);
            g.setGradientFill(glow);
            g.fillEllipse(c.reduced(d * 0.18f));
            g.setColour(col::vfd);
            g.fillEllipse(juce::Rectangle<float>(d * 0.16f, d * 0.16f).withCentre(c.getCentre()));
        } else {
            g.setColour(col::ledOff.brighter(0.2f));
            g.fillEllipse(juce::Rectangle<float>(d * 0.14f, d * 0.14f).withCentre(c.getCentre()));
        }
        drawCaps(g, label_, {0, c.getBottom() + 4, b.getWidth(), 14}, 11.0f, active_ ? col::vfd : col::dim,
                 juce::Justification::centred, 0.1f);
    }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseDown(const juce::MouseEvent&) override {
        if (click_) click_();
    }

private:
    juce::String label_;
    std::function<void()> click_;
    bool active_ = false;
};

// ================================================================================================== name bar
// Under the display: the sound's name (click: the patch manager), its arrows, its star and Save (the TS's Write).
class NameBar : public juce::Component {
public:
    explicit NameBar(ModernEditor& ed) : ed_(ed) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paint(juce::Graphics& g) override {
        const auto l = left(), r = right(), p = pill(), st = star(), sv = save();
        for (const auto& [area, isRight] : {std::pair{l, false}, std::pair{r, true}}) {
            const bool over = hover_ == (isRight ? 2 : 1);
            g.setColour(over ? col::buttonHi : col::button);
            g.fillRoundedRectangle(area, 6);
            g.setColour(col::edgeSoft);
            g.drawRoundedRectangle(area.reduced(0.5f), 6, 1.0f);
            chevron(g, area, isRight, over ? col::vfd : col::text);
        }
        g.setColour(juce::Colour(0xff0f2724));
        g.fillRoundedRectangle(p, 6);
        g.setColour(ed_.libraryShown() || hover_ == 3 ? col::vfd : col::vfdDim);
        g.drawRoundedRectangle(p.reduced(0.5f), 6, 1.0f);
        const int cur = ed_.current();
        const auto& lib = ed_.library();
        const Entry* e = cur >= 0 ? &lib.entries()[static_cast<size_t>(cur)] : nullptr;
        juce::String name, sub;
        const auto err = ed_.romError();
        if (err.isNotEmpty()) {
            name = "No ROMs";
            sub = "Choose the ROM folder in Settings";
        } else if (!ed_.snap().booted) {
            name = "Starting";
            sub = "The TS is booting";
        } else if (e != nullptr) {
            name = e->name.isNotEmpty() ? e->name : e->location();
            sub = e->location() + (e->category.isNotEmpty() ? kDot + e->category : juce::String());
        } else {
            name = "Sampled sound";
            sub = "BankSet S8 or S9";
        }
        if (e != nullptr) {
            g.setColour(categoryColour(e->category));
            g.fillEllipse(juce::Rectangle<float>(9, 9).withCentre({p.getX() + 16, p.getCentreY()}));
        }
        g.setFont(uiFont(17.0f, Weight::SemiBold));
        g.setColour(col::bright);
        g.drawText(name, p.withTrimmedLeft(30).withTrimmedRight(8), juce::Justification::centredLeft, true);
        g.setFont(uiFont(12.5f));
        g.setColour(col::vfdDim);
        g.drawText(sub, p.withTrimmedRight(12), juce::Justification::centredRight, true);
        g.setFont(uiFont(21.0f));
        g.setColour(e != nullptr && e->favourite() ? col::vfd : hover_ == 4 ? col::dim : col::faint);
        g.drawText(e != nullptr && e->favourite() ? kStarOn : kStarOff, st, juce::Justification::centred, false);
        g.setColour(saving_ ? col::buttonDown : hover_ == 5 ? col::buttonHi : col::button);
        g.fillRoundedRectangle(sv, 6);
        g.setColour(col::edgeSoft);
        g.drawRoundedRectangle(sv.reduced(0.5f), 6, 1.0f);
        drawCaps(g, "Save", sv, 12.5f, saving_ ? col::vfd : col::text, juce::Justification::centred, 0.12f);
    }
    void mouseMove(const juce::MouseEvent& e) override {
        const auto p = e.position;
        const int h = left().contains(p) ? 1 : right().contains(p) ? 2 : pill().contains(p) ? 3
                    : star().contains(p) ? 4 : save().contains(p) ? 5 : 0;
        if (h != hover_) {
            hover_ = h;
            repaint();
        }
    }
    void mouseExit(const juce::MouseEvent&) override {
        hover_ = 0;
        repaint();
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const auto p = e.position;
        if (left().contains(p)) {
            ed_.stepSound(-1);
        } else if (right().contains(p)) {
            ed_.stepSound(1);
        } else if (pill().contains(p)) {
            ed_.showLibrary(!ed_.libraryShown());
        } else if (star().contains(p)) {
            if (const int cur = ed_.current(); cur >= 0) {
                ed_.library().setFavourite(cur, !ed_.library().entries()[static_cast<size_t>(cur)].favourite());
                ed_.library().saveSoon();
            }
        } else if (save().contains(p)) {
            saving_ = true;
            ed_.press(Button::Write, true);
        }
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (saving_) {
            saving_ = false;
            ed_.press(Button::Write, false);
        }
        repaint();
    }

private:
    juce::Rectangle<float> left() const { return {0, 0, 34, static_cast<float>(getHeight())}; }
    juce::Rectangle<float> right() const { return pill().withX(pill().getRight() + 6).withWidth(34); }
    juce::Rectangle<float> pill() const { return {40, 0, getWidth() - 40 - 6 - 34 - 6 - 30 - 6 - 62.0f, static_cast<float>(getHeight())}; }
    juce::Rectangle<float> star() const { return right().withX(right().getRight() + 6).withWidth(30); }
    juce::Rectangle<float> save() const { return {getWidth() - 62.0f, 0, 62, static_cast<float>(getHeight())}; }
    ModernEditor& ed_;
    int hover_ = 0;
    bool saving_ = false;
};

// ================================================================================================== header
class ModernEditor::Header : public juce::Component {
public:
    explicit Header(ModernEditor& ed) : ed_(ed), vfd_(ed), name_(ed) {
        addAndMakeVisible(vfd_);
        addAndMakeVisible(name_);
        static const Button soft[6] = {Button::Soft1, Button::Soft2, Button::Soft3,
                                       Button::Soft4, Button::Soft5, Button::Soft6};
        for (int i = 0; i < 6; ++i) {
            pads_.add(new HwButton(ed, "Soft " + juce::String(i + 1), soft[i], -1, HwButton::Style::Pad));
            addAndMakeVisible(pads_.getLast());
        }
        knobStyle(data_);
        knobStyle(volume_);
        data_.setTooltip("Data Entry: changes the value the display underlines");
        volume_.setTooltip("Volume");
        addAndMakeVisible(data_);
        addAndMakeVisible(volume_);
        if (auto* p = ed.param("dataEntry")) dataAt_ = std::make_unique<juce::SliderParameterAttachment>(*p, data_, nullptr);
        if (auto* p = ed.param("volume")) volumeAt_ = std::make_unique<juce::SliderParameterAttachment>(*p, volume_, nullptr);
        up_ = std::make_unique<HwButton>(ed, "Up", Button::Up);
        down_ = std::make_unique<HwButton>(ed, "Down", Button::Down);
        addAndMakeVisible(*up_);
        addAndMakeVisible(*down_);
        const std::pair<const char*, Page> pages[] = {{"Play", Page::Play},         {"Program", Page::Program},
                                                      {"Track", Page::Track},       {"Songs", Page::Sequencer},
                                                      {"System", Page::System},     {"Patches", Page::Patches}};
        for (const auto& [label, page] : pages) {
            const Page pg = page;
            pageButtons_.add(new PageButton(label, [this, pg] {
                ed_.showPage(ed_.page() == pg && pg == Page::Patches ? Page::Play : pg);
            }));
            addAndMakeVisible(pageButtons_.getLast());
        }
        panelButton_.onClick = [this] { ed_.showPanel(true); };
        panelButton_.setTooltip("The original TS panel");
        settings_.onClick = [this] { ed_.openSettings(); };
        disk_.onClick = [this] { ed_.diskMenu(&disk_); };
        addAndMakeVisible(panelButton_);
        addAndMakeVisible(settings_);
        addAndMakeVisible(disk_);
        setModel(ens::ts::Model::Ts10);
    }
    ~Header() override {
        dataAt_.reset();
        volumeAt_.reset();
    }
    void setModel(ens::ts::Model m) {
        logo_ = m == ens::ts::Model::Ts12 ? svg(TsArt::ts12_logo_svg, TsArt::ts12_logo_svgSize)
                                          : svg(TsArt::ts10_logo_svg, TsArt::ts10_logo_svgSize);
        badge_ = svg(TsArt::ensoniq_logo_svg, TsArt::ensoniq_logo_svgSize);
        if (badge_ != nullptr) {
            badge_->replaceColour(juce::Colours::black, col::dim);
            badge_->replaceColour(juce::Colour(0xff231f20), col::dim);
        }
        repaint();
    }
    void refresh() {
        for (int i = 0; i < pageButtons_.size(); ++i) pageButtons_[i]->setActive(static_cast<int>(ed_.page()) == i);
        vfd_.repaint();
        name_.repaint();
    }
    void forget() {
        for (auto* p : pads_) p->forget();
        up_->forget();
        down_->forget();
    }
    void paint(juce::Graphics& g) override {
        juce::ColourGradient top(col::panel.brighter(0.05f), 0, 0, col::panel, 0, static_cast<float>(getHeight()), false);
        g.setGradientFill(top);
        g.fillRect(getLocalBounds());
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.fillRect(0, getHeight() - 2, getWidth(), 2);
        if (logo_ != nullptr)
            logo_->drawWithin(g, {22, 18, 152, 38}, juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid, 1.0f);
        if (badge_ != nullptr)
            badge_->drawWithin(g, {24, 64, 62, 12}, juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid, 1.0f);
        drawCaps(g, "Modern panel", {24, 82, 150, 14}, 10.5f, col::faint, juce::Justification::centredLeft, 0.2f);
        drawCaps(g, "Data Entry", data_.getBounds().toFloat().withY(static_cast<float>(data_.getBottom() - 2)).withHeight(14),
                 11.0f, col::dim, juce::Justification::centred);
        drawCaps(g, "Volume", volume_.getBounds().toFloat().withY(static_cast<float>(volume_.getBottom() - 2)).withHeight(14),
                 11.0f, col::dim, juce::Justification::centred);
    }
    void resized() override {
        // the display between its soft buttons, the name bar under it
        const juce::Rectangle<int> display(196, 26, 578, 112);
        vfd_.setBounds(display);
        const float cell = (display.getWidth() - 44) / 40.0f;
        static const int centres[3] = {11, 23, 34};  // the name fields' middles (columns 5-15, 17-27, 29-39)
        for (int i = 0; i < 6; ++i) {
            const int cx = display.getX() + 22 + static_cast<int>(centres[i % 3] * cell);
            pads_[i]->setBounds(cx - 52, i < 3 ? 8 : display.getBottom() + 3, 104, 15);
        }
        name_.setBounds(196, 164, 578, 36);
        data_.setBounds(790, 14, 108, 108);
        volume_.setBounds(906, 26, 84, 84);
        up_->setBounds(796, 150, 46, 30);
        down_->setBounds(848, 150, 46, 30);
        // the page buttons: two rows of three
        for (int i = 0; i < pageButtons_.size(); ++i)
            pageButtons_[i]->setBounds(1004 + (i % 3) * 62, 12 + (i / 3) * 98, 60, 92);
        panelButton_.setBounds(22, 126, 150, 30);
        disk_.setBounds(22, 166, 34, 30);
        settings_.setBounds(62, 166, 34, 30);
    }

private:
    ModernEditor& ed_;
    VfdView vfd_;
    NameBar name_;
    juce::OwnedArray<HwButton> pads_;
    juce::Slider data_, volume_;
    std::unique_ptr<juce::SliderParameterAttachment> dataAt_, volumeAt_;
    std::unique_ptr<HwButton> up_, down_;
    juce::OwnedArray<PageButton> pageButtons_;
    juce::TextButton panelButton_{"Original panel"};
    IconButton disk_{"Disk drive", IconButton::Icon::Disk}, settings_{"Settings", IconButton::Icon::Gear};
    std::unique_ptr<juce::Drawable> logo_, badge_;
};

// ================================================================================================== pages
// A page of the TS's buttons in groups, one click each.
class ModernEditor::ButtonPage : public juce::Component {
public:
    struct Def {
        const char* label;
        Button code;
        int led;
    };
    struct GroupDef {
        const char* title;
        std::vector<Def> buttons;
        int cols;
    };
    ButtonPage(ModernEditor& ed, std::vector<GroupDef> groups, juce::String hint)
        : ed_(ed), defs_(std::move(groups)), hint_(std::move(hint)) {
        for (const auto& gr : defs_) {
            groups_.emplace_back();
            for (const auto& d : gr.buttons) {
                auto* b = new HwButton(ed, d.label, d.code, d.led);
                owned_.add(b);
                groups_.back().push_back(b);
                addAndMakeVisible(b);
            }
        }
    }
    void refresh() {
        for (auto* b : owned_) b->setLed(ledLit(ed_.snap(), b->led(), ed_.blinkOn()));
    }
    void forget() {
        for (auto* b : owned_) b->forget();
    }
    void paint(juce::Graphics& g) override {
        for (size_t i = 0; i < defs_.size(); ++i) drawGroup(g, plates_[i], defs_[i].title);
        if (hint_.isNotEmpty()) {
            g.setFont(uiFont(13.5f));
            g.setColour(col::faint);
            g.drawText(hint_, getLocalBounds().toFloat().removeFromBottom(22).withTrimmedLeft(6),
                       juce::Justification::centredLeft, true);
        }
    }
    void resized() override {
        auto r = getLocalBounds().withTrimmedBottom(hint_.isNotEmpty() ? 28 : 0).toFloat();
        plates_.clear();
        // groups side by side, widths in proportion to their columns
        int totalCols = 0;
        for (const auto& gr : defs_) totalCols += gr.cols;
        const float gap = 12;
        const float unit = (r.getWidth() - gap * (defs_.size() - 1)) / totalCols;
        float x = r.getX();
        for (size_t i = 0; i < defs_.size(); ++i) {
            const auto& gr = defs_[i];
            const auto plate = juce::Rectangle<float>(x, r.getY(), unit * gr.cols, r.getHeight());
            plates_.push_back(plate);
            x += plate.getWidth() + gap;
            const auto inner = plate.reduced(14).withTrimmedTop(22);
            const int cols = gr.cols, rows = (static_cast<int>(gr.buttons.size()) + cols - 1) / cols;
            const float bw = (inner.getWidth() - (cols - 1) * 10) / cols;
            const float bh = std::min(64.0f, (inner.getHeight() - (rows - 1) * 10) / rows);
            for (size_t k = 0; k < groups_[i].size(); ++k) {
                const int c = static_cast<int>(k) % cols, row = static_cast<int>(k) / cols;
                groups_[i][k]->setBounds(juce::Rectangle<float>(inner.getX() + c * (bw + 10), inner.getY() + row * (bh + 10),
                                                                bw, bh)
                                             .toNearestInt());
            }
        }
    }

private:
    ModernEditor& ed_;
    std::vector<GroupDef> defs_;
    juce::String hint_;
    juce::OwnedArray<HwButton> owned_;
    std::vector<std::vector<HwButton*>> groups_;
    std::vector<juce::Rectangle<float>> plates_;
};

// The play page: the modes, the banks, the sound now playing and the recently used ones.
class ModernEditor::PlayPage : public juce::Component {
public:
    explicit PlayPage(ModernEditor& ed) : ed_(ed) {
        const ButtonPage::Def modes[] = {{"Sounds", Button::Sounds, 9},
                                         {"Presets", Button::Presets, 1},
                                         {"Seqs / Songs", Button::SeqsSongs, kSeqLed},
                                         {"BankSet", Button::BankSet, -1},
                                         {"Compare", Button::Compare, 14},
                                         {"Select\nVoice", Button::SelectVoice, -1}};
        for (const auto& d : modes) add(new HwButton(ed, d.label, d.code, d.led, HwButton::Style::Mode), modes_);
        static const Button banks[10] = {Button::Bank0, Button::Bank1, Button::Bank2, Button::Bank3, Button::Bank4,
                                         Button::Bank5, Button::Bank6, Button::Bank7, Button::Bank8, Button::Bank9};
        static const int bankLed[10] = {0, 8, 2, 10, 3, 11, 4, 12, 5, 13};  // panel_layout.cpp
        for (int i = 0; i < 10; ++i)
            add(new HwButton(ed, juce::String(i), banks[i], bankLed[i], HwButton::Style::Big), banks_);
        setMouseCursor(juce::MouseCursor::NormalCursor);
    }
    void refresh() {
        for (auto* b : owned_) b->setLed(ledLit(ed_.snap(), b->led(), ed_.blinkOn()));
        repaint();
    }
    void forget() {
        for (auto* b : owned_) b->forget();
    }
    void paint(juce::Graphics& g) override {
        drawGroup(g, modeArea_, "Mode");
        drawGroup(g, bankArea_, "Banks");
        drawGroup(g, nowArea_, "Now playing");
        // the BankSet chips: the TS's direct dial, the one on the display lit
        const auto shown = shownBankSet();
        drawCaps(g, "BankSet", bankSetTitle_, 11.0f, col::faint);
        for (int i = 0; i < 6; ++i) {
            const auto r = bankSetChip(i);
            const bool on = shown == kSetNames[i], over = hoverChip_ == i;
            g.setColour(on ? juce::Colour(0xff17302c) : over ? col::buttonHi : col::button);
            g.fillRoundedRectangle(r, 6);
            g.setColour(on ? col::vfd : col::edgeSoft);
            g.drawRoundedRectangle(r.reduced(0.5f), 6, on ? 1.4f : 1.0f);
            g.setFont(uiFont(16.0f, Weight::SemiBold));
            g.setColour(on ? col::vfd : col::text);
            g.drawText(kSetNames[i], r, juce::Justification::centred, false);
        }
        g.setFont(uiFont(12.0f));
        g.setColour(col::faint);
        g.drawFittedText("U0 U1: User RAM   R2 R3 R4: ROM   S8: sampled", bankSetHint_.toNearestInt(),
                         juce::Justification::topLeft, 2);
        // the six sounds of the bank page on the display: a click is the soft button under or above it
        paintTiles(g);
        paintNow(g);
    }
    void resized() override {
        auto r = getLocalBounds().toFloat();
        modeArea_ = r.removeFromLeft(250);
        r.removeFromLeft(12);
        nowArea_ = r.removeFromRight(390);
        r.removeFromRight(12);
        bankArea_ = r;
        auto m = modeArea_.reduced(14).withTrimmedTop(24);
        for (size_t i = 0; i < modes_.size(); ++i) {
            const int c = static_cast<int>(i) % 2, row = static_cast<int>(i) / 2;
            modes_[i]->setBounds(juce::Rectangle<float>(m.getX() + c * (m.getWidth() / 2 + 3), m.getY() + row * 58,
                                                        m.getWidth() / 2 - 3, 48)
                                     .toNearestInt());
        }
        bankSetTitle_ = juce::Rectangle<float>(m.getX(), m.getY() + 178, m.getWidth(), 16);
        chipsArea_ = juce::Rectangle<float>(m.getX(), m.getY() + 198, m.getWidth(), 2 * 40 + 8);
        bankSetHint_ = juce::Rectangle<float>(m.getX(), chipsArea_.getBottom() + 10, m.getWidth(), 34);
        auto b = bankArea_.reduced(16).withTrimmedTop(24);
        const float bw = (b.getWidth() - 4 * 10) / 5, bh = 76;
        for (size_t i = 0; i < banks_.size(); ++i) {
            const int c = static_cast<int>(i) % 5, row = static_cast<int>(i) / 5;
            banks_[i]->setBounds(juce::Rectangle<float>(b.getX() + c * (bw + 10), b.getY() + row * (bh + 12), bw, bh)
                                     .toNearestInt());
        }
        tilesArea_ = juce::Rectangle<float>(b.getX(), b.getY() + 2 * (bh + 12) + 26, b.getWidth(),
                                            b.getBottom() - (b.getY() + 2 * (bh + 12) + 26));
        card_ = nowArea_.reduced(16, 0).withTrimmedTop(30).withHeight(132);
        recent_ = nowArea_.reduced(16, 0).withTop(card_.getBottom() + 10).withBottom(nowArea_.getBottom() - 10);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const auto p = e.position;
        const int cur = ed_.current();
        for (int i = 0; i < 6; ++i)
            if (bankSetChip(i).contains(p)) {
                ed_.dialBankSet(kSetBanks[i]);
                return;
            }
        if (const int t = tileAt(p); t >= 0) {
            static const Button soft[6] = {Button::Soft1, Button::Soft2, Button::Soft3,
                                           Button::Soft4, Button::Soft5, Button::Soft6};
            heldTile_ = t;
            ed_.press(soft[t], true);
            repaint(tilesArea_.toNearestInt());
            return;
        }
        if (cur >= 0 && star_.contains(p)) {
            ed_.library().setFavourite(cur, !ed_.library().entries()[static_cast<size_t>(cur)].favourite());
            ed_.library().saveSoon();
            repaint();
        } else if (cur >= 0 && card_.contains(p)) {
            ed_.showLibrary(true);
        } else if (recent_.contains(p)) {
            const int row = static_cast<int>((p.y - recent_.getY() - 24) / kRow);
            const auto& rec = ed_.library().recent();
            if (row >= 0 && row < static_cast<int>(rec.size()) && row < rows()) ed_.load(rec[static_cast<size_t>(row)]);
        }
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (heldTile_ >= 0) {
            static const Button soft[6] = {Button::Soft1, Button::Soft2, Button::Soft3,
                                           Button::Soft4, Button::Soft5, Button::Soft6};
            ed_.press(soft[heldTile_], false);
            heldTile_ = -1;
            repaint(tilesArea_.toNearestInt());
        }
    }
    void mouseMove(const juce::MouseEvent& e) override {
        const int row = recent_.contains(e.position) ? static_cast<int>((e.position.y - recent_.getY() - 24) / kRow) : -1;
        int chip = -1;
        for (int i = 0; i < 6; ++i)
            if (bankSetChip(i).contains(e.position)) chip = i;
        const int tile = tileAt(e.position);
        if (row != hover_ || chip != hoverChip_ || tile != hoverTile_) {
            hover_ = row;
            hoverChip_ = chip;
            hoverTile_ = tile;
            repaint();
        }
        setMouseCursor(chip >= 0 || tile >= 0 || row >= 0 || card_.contains(e.position)
                           ? juce::MouseCursor::PointingHandCursor
                           : juce::MouseCursor::NormalCursor);
    }
    void mouseExit(const juce::MouseEvent&) override {
        hover_ = hoverChip_ = hoverTile_ = -1;
        repaint();
    }

private:
    static constexpr float kRow = 27;
    static constexpr const char* kSetNames[6] = {"U0", "U1", "R2", "R3", "R4", "S8"};
    static constexpr int kSetBanks[6] = {0, 1, 2, 3, 4, 8};  // the Bank button that dials each
    int rows() const { return static_cast<int>((recent_.getHeight() - 24) / kRow); }
    juce::Rectangle<float> bankSetChip(int i) const {
        const float w = (chipsArea_.getWidth() - 2 * 8) / 3;
        return {chipsArea_.getX() + (i % 3) * (w + 8), chipsArea_.getY() + (i / 3) * 48.0f, w, 40};
    }
    juce::String shownBankSet() const {
        const auto row0 = ens::ts::rowText(ed_.snap().panel, 0);
        if (ed_.romError().isNotEmpty() || row0.size() < 5 || row0[2] != '-' || row0[4] != ' ') return {};
        return juce::String(row0.substr(0, 2));
    }
    juce::Rectangle<float> tile(int i) const {
        const float w = (tilesArea_.getWidth() - 2 * 8) / 3, h = std::min(46.0f, (tilesArea_.getHeight() - 26 - 8) / 2);
        return {tilesArea_.getX() + (i % 3) * (w + 8), tilesArea_.getY() + 22 + (i / 3) * (h + 8), w, h};
    }
    int tileAt(juce::Point<float> p) const {
        if (!pageShown_) return -1;
        for (int i = 0; i < 6; ++i)
            if (tile(i).contains(p)) return i;
        return -1;
    }
    void paintTiles(juce::Graphics& g) {
        Kind k{};
        int bs = 0, b = 0;
        std::array<juce::String, kSlots> names;
        const auto& p = ed_.snap().panel;
        pageShown_ = ed_.romError().isEmpty() && readBankPage(p, k, bs, b, names);
        const auto row0 = ens::ts::rowText(p, 0);
        const bool sampled = !pageShown_ && row0.size() > 4 && row0[0] == 'S' && row0[2] == '-' && row0[4] == ' ';
        if (sampled) {  // S8 / S9: the names on the display, no library entry
            pageShown_ = true;
            static const int columns[3] = {5, 17, 29};
            for (int r = 0; r < 2; ++r)
                for (int f = 0; f < 3; ++f)
                    names[static_cast<size_t>(r * 3 + f)] =
                        juce::String(ens::ts::rowText(p, r).substr(static_cast<size_t>(columns[f]), 11)).trim();
        }
        drawCaps(g, pageShown_ ? "On the display: " + juce::String(row0.substr(0, 4)) + (k == Kind::Preset ? "  presets" : "")
                               : juce::String("Open a bank to see its sounds here"),
                 tilesArea_.withHeight(16), 11.0f, col::faint);
        if (!pageShown_) return;
        const auto& lib = ed_.library();
        for (int i = 0; i < 6; ++i) {
            const auto r = tile(i);
            const int index = sampled ? -1 : lib.indexOf(k, bs, b, i);
            const bool cur = index >= 0 && index == ed_.current(), over = hoverTile_ == i, held = heldTile_ == i;
            g.setColour(held ? col::buttonDown : cur ? juce::Colour(0xff17302c) : over ? col::buttonHi : col::button);
            g.fillRoundedRectangle(r, 6);
            g.setColour(cur ? col::vfd : col::edgeSoft);
            g.drawRoundedRectangle(r.reduced(0.5f), 6, cur ? 1.4f : 1.0f);
            const auto cat = index >= 0 ? lib.entries()[static_cast<size_t>(index)].category : juce::String();
            g.setColour(index >= 0 ? categoryColour(cat) : col::faint);
            g.fillEllipse(juce::Rectangle<float>(8, 8).withCentre({r.getX() + 14, r.getCentreY()}));
            g.setFont(uiFont(15.0f, Weight::SemiBold));
            g.setColour(cur ? col::vfd : names[static_cast<size_t>(i)].isNotEmpty() ? col::bright : col::faint);
            g.drawText(names[static_cast<size_t>(i)].isNotEmpty() ? names[static_cast<size_t>(i)]
                                                                 : juce::String(juce::CharPointer_UTF8("\xe2\x80\x94")),
                       r.withTrimmedLeft(26).withTrimmedRight(6), juce::Justification::centredLeft, true);
        }
    }
    void add(HwButton* b, std::vector<HwButton*>& into) {
        owned_.add(b);
        into.push_back(b);
        addAndMakeVisible(b);
    }
    void paintNow(juce::Graphics& g) {
        const int cur = ed_.current();
        const auto& lib = ed_.library();
        const Entry* e = cur >= 0 ? &lib.entries()[static_cast<size_t>(cur)] : nullptr;
        auto r = card_;
        star_ = {};
        if (e == nullptr) {
            g.setFont(uiFont(15.0f));
            g.setColour(col::dim);
            g.drawFittedText(ed_.romError().isNotEmpty() ? "No ROMs: choose the ROM folder in Settings (the gear)."
                                                          : "A sampled sound, or nothing selected yet.",
                             r.toNearestInt().withHeight(48), juce::Justification::topLeft, 2);
        } else {
            star_ = r.withLeft(r.getRight() - 32).withHeight(36);
            g.setFont(uiFont(22.0f));
            g.setColour(e->favourite() ? col::vfd : col::faint);
            g.drawText(e->favourite() ? kStarOn : kStarOff, star_, juce::Justification::centred, false);
            g.setFont(uiFont(27.0f, Weight::SemiBold));
            g.setColour(col::bright);
            g.drawFittedText(e->displayName(), r.removeFromTop(36).withTrimmedRight(36).toNearestInt(),
                             juce::Justification::centredLeft, 1);
            g.setFont(uiFont(14.5f));
            g.setColour(col::dim);
            g.drawText(juce::String(e->kind == Kind::Preset ? "Preset" : "Sound") + "  " + e->location() +
                           (e->rom() ? "   ROM" : "   User RAM"),
                       r.removeFromTop(22), juce::Justification::centredLeft, true);
            r.removeFromTop(10);
            auto chips = r.removeFromTop(26);
            const auto chip = [&](const juce::String& text, juce::Colour dotColour) {
                const auto f = uiFont(13.0f, Weight::SemiBold);
                const float w = juce::GlyphArrangement::getStringWidth(f, text) + 28;
                if (w > chips.getWidth()) return;
                const auto c = chips.removeFromLeft(w);
                chips.removeFromLeft(6);
                g.setColour(col::button);
                g.fillRoundedRectangle(c, 13);
                g.setColour(dotColour);
                g.fillEllipse(juce::Rectangle<float>(8, 8).withCentre({c.getX() + 12, c.getCentreY()}));
                g.setFont(f);
                g.setColour(col::text);
                g.drawText(text, c.withTrimmedLeft(20), juce::Justification::centredLeft, false);
            };
            chip(e->category.isNotEmpty() ? e->category : juce::String("Uncategorised"), categoryColour(e->category));
            const auto names = lib.tagNames();
            for (const auto& t : e->tags) chip(t, tagColour(t, names.indexOf(t)));
            r.removeFromTop(10);
            g.setFont(uiFont(12.5f));
            g.setColour(col::faint);
            g.drawText("Click to open the patch manager", r.removeFromTop(18), juce::Justification::centredLeft, true);
        }
        drawCaps(g, "Recently used", recent_.withHeight(18), 11.5f, col::dim);
        const auto& rec = lib.recent();
        const int n = std::min(rows(), static_cast<int>(rec.size()));
        for (int i = 0; i < n; ++i) {
            const auto& en = lib.entries()[static_cast<size_t>(rec[static_cast<size_t>(i)])];
            const auto row = juce::Rectangle<float>(recent_.getX(), recent_.getY() + 24 + i * kRow, recent_.getWidth(), kRow - 2);
            const bool isCur = rec[static_cast<size_t>(i)] == cur;
            if (i == hover_ || isCur) {
                g.setColour(isCur ? juce::Colour(0xff2f3a38) : col::buttonHi.withAlpha(0.7f));
                g.fillRoundedRectangle(row, 5);
            }
            g.setColour(categoryColour(en.category));
            g.fillEllipse(juce::Rectangle<float>(8, 8).withCentre({row.getX() + 12, row.getCentreY()}));
            g.setFont(uiFont(14.5f, isCur ? Weight::SemiBold : Weight::Regular));
            g.setColour(isCur ? col::vfd : col::text);
            g.drawText(en.displayName(), row.withTrimmedLeft(24).withTrimmedRight(80), juce::Justification::centredLeft, true);
            g.setFont(uiFont(12.5f));
            g.setColour(col::faint);
            g.drawText(en.location(), row.withTrimmedRight(8), juce::Justification::centredRight, false);
        }
        if (rec.empty()) {
            g.setFont(uiFont(13.5f));
            g.setColour(col::faint);
            g.drawText("Sounds you load appear here.", recent_.withTrimmedTop(24).withHeight(24),
                       juce::Justification::centredLeft, true);
        }
    }

    ModernEditor& ed_;
    juce::OwnedArray<HwButton> owned_;
    std::vector<HwButton*> modes_, banks_;
    juce::Rectangle<float> modeArea_, bankArea_, nowArea_, card_, recent_, star_, bankSetTitle_, chipsArea_, bankSetHint_,
        tilesArea_;
    int hover_ = -1, hoverChip_ = -1, hoverTile_ = -1, heldTile_ = -1;
    bool pageShown_ = false;
};


// ================================================================================================== keyboard strip
class PatchButton : public juce::Component, public juce::SettableTooltipClient {
public:
    PatchButton(ModernEditor& ed, int side) : ed_(ed), side_(side) {
        setTooltip(juce::String("Patch Select ") + (side == 0 ? "left" : "right") + "   (right-click holds it)");
    }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(1);
        const bool held = down_ || latched_;
        g.setColour(held ? col::vfd.withAlpha(0.3f) : isMouseOver() ? col::buttonHi : col::button);
        g.fillRoundedRectangle(r, 4);
        g.setColour(latched_ ? col::vfd : col::edgeSoft);
        g.drawRoundedRectangle(r.reduced(0.5f), 4, 1.0f);
    }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) {
            latched_ = !latched_;
            ed_.patchSelect(side_, latched_);
        } else if (!latched_) {
            down_ = true;
            ed_.patchSelect(side_, true);
        }
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (down_) {
            down_ = false;
            ed_.patchSelect(side_, false);
        }
        repaint();
    }
    void forget() {
        down_ = latched_ = false;
        repaint();
    }

private:
    ModernEditor& ed_;
    int side_;
    bool down_ = false, latched_ = false;
};

class ModernEditor::KeyStrip : public juce::Component {
public:
    KeyStrip(ModernEditor& ed, juce::MidiKeyboardState& state)
        : ed_(ed), keyboard_(state, juce::MidiKeyboardComponent::horizontalKeyboard), patchL_(ed, 0), patchR_(ed, 1) {
        for (auto* w : {&pitch_, &mod_}) {
            w->setSliderStyle(juce::Slider::LinearVertical);
            w->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            addAndMakeVisible(*w);
        }
        if (auto* p = ed.param("pitchWheel")) {
            pitchAt_ = std::make_unique<juce::SliderParameterAttachment>(*p, pitch_, nullptr);
            const float rest = p->convertFrom0to1(p->getDefaultValue());
            pitch_.onDragEnd = [this, rest] { pitch_.setValue(rest, juce::sendNotificationSync); };
        }
        if (auto* p = ed.param("modWheel")) modAt_ = std::make_unique<juce::SliderParameterAttachment>(*p, mod_, nullptr);
        pitch_.setTooltip("Pitch wheel (springs back)");
        mod_.setTooltip("Mod wheel");
        keyboard_.setColour(juce::MidiKeyboardComponent::whiteNoteColourId, col::keyWhite);
        keyboard_.setColour(juce::MidiKeyboardComponent::blackNoteColourId, col::keyBlack);
        keyboard_.setColour(juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour(0xff9a9993));
        keyboard_.setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::vfd.withAlpha(0.18f));
        keyboard_.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, col::vfd.withAlpha(0.55f));
        keyboard_.setColour(juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha(0.35f));
        keyboard_.setColour(juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, col::button);
        keyboard_.setColour(juce::MidiKeyboardComponent::upDownButtonArrowColourId, col::text);
        keyboard_.setVelocity(0.8f, true);
        keyboard_.setOctaveForMiddleC(4);  // the TS-10's keys are C2-C7 (docs/ts-hardware-interface.md)
        keyboard_.setScrollButtonsVisible(false);
        keyboard_.setWantsKeyboardFocus(false);
        addAndMakeVisible(keyboard_);
        addAndMakeVisible(patchL_);
        addAndMakeVisible(patchR_);
        setModel(ens::ts::Model::Ts10);
    }
    ~KeyStrip() override {
        pitchAt_.reset();
        modAt_.reset();
    }
    void setModel(ens::ts::Model m) {
        const auto range = ens::ts::keyRange(m);
        keyboard_.setAvailableRange(range.lowest, range.lowest + range.count - 1);
        resized();
    }
    void forget() {
        patchL_.forget();
        patchR_.forget();
    }
    void paint(juce::Graphics& g) override {
        drawGroup(g, wheels_, {});
        drawCaps(g, "Pitch", pitch_.getBounds().toFloat().withY(static_cast<float>(pitch_.getBottom() + 2)).withHeight(14),
                 11.0f, col::dim, juce::Justification::centred);
        drawCaps(g, "Mod", mod_.getBounds().toFloat().withY(static_cast<float>(mod_.getBottom() + 2)).withHeight(14), 11.0f,
                 col::dim, juce::Justification::centred);
        drawCaps(g, "Patch", patchL_.getBounds().toFloat().withX(patchL_.getX() - 2.0f).withWidth(80).translated(0, -16)
                                  .withHeight(14),
                 11.0f, col::dim, juce::Justification::centredLeft);
        g.setColour(col::well);
        g.fillRoundedRectangle(keyboard_.getBounds().toFloat().expanded(4, 4), 8);
    }
    void resized() override {
        auto r = getLocalBounds();
        wheels_ = r.removeFromLeft(168).toFloat();
        r.removeFromLeft(14);
        keyboard_.setBounds(r.reduced(4, 4));
        const int keys = keyboard_.getRangeEnd() - keyboard_.getRangeStart() + 1;
        const int white = keys * 7 / 12 + 1;
        keyboard_.setKeyWidth(keyboard_.getWidth() / static_cast<float>(white));
        const auto w = wheels_.toNearestInt().reduced(12, 10);
        pitch_.setBounds(w.getX(), w.getY(), 40, w.getHeight() - 16);
        mod_.setBounds(w.getX() + 48, w.getY(), 40, w.getHeight() - 16);
        patchL_.setBounds(w.getX() + 100, w.getY() + 36, 22, 30);
        patchR_.setBounds(w.getX() + 124, w.getY() + 36, 22, 30);
    }

private:
    ModernEditor& ed_;
    juce::Slider pitch_, mod_;
    std::unique_ptr<juce::SliderParameterAttachment> pitchAt_, modAt_;
    juce::MidiKeyboardComponent keyboard_;
    PatchButton patchL_, patchR_;
    juce::Rectangle<float> wheels_;
};


// ================================================================================================== content
class ModernEditor::Content : public juce::Component {
public:
    Content(ModernEditor& ed, juce::MidiKeyboardState& keys)
        : header(ed), play(ed),
          program(ed,
                  {{"Program pages",
                    {{"Wave", Button::Wave, -1}, {"Pitch", Button::Pitch, -1}, {"Pitch\nMods", Button::PitchMods, -1},
                     {"Filters", Button::Filters, -1}, {"Output", Button::Output, -1}, {"LFO", Button::Lfo, -1},
                     {"Env 1", Button::Env1, -1}, {"Env 2", Button::Env2, -1}, {"Env 3", Button::Env3, -1},
                     {"Mod\nMixer", Button::ModMixer, -1}, {"Program\nControl", Button::ProgramControl, -1},
                     {"Program\nEffects", Button::ProgramEffects, -1}},
                    4},
                   {"Program",
                    {{"Select\nVoice", Button::SelectVoice, -1}, {"Compare", Button::Compare, 14},
                     {"Copy", Button::Copy, -1}, {"Write\nProgram", Button::Write, -1}},
                    2}},
                  "Pick a page, then a parameter with the soft buttons around the display, then turn Data Entry."),
          track(ed,
                {{"Track parameters",
                  {{"Mix /\nPan", Button::MixPan, -1}, {"Attack /\nRelease", Button::AttackRelease, -1},
                   {"Brightness /\nTimbre", Button::BrightnessTimbre, -1},
                   {"Key Zone /\nVelocity", Button::KeyZoneVelocity, -1}, {"Tuning", Button::Tuning, -1},
                   {"Controllers\nOn / Off", Button::ControllersOnOff, -1},
                   {"Performance\nOptions", Button::PerformanceOptions, -1}, {"Track\nMIDI", Button::TrackMidi, -1},
                   {"Track\nEffects", Button::TrackEffects, -1}},
                  3},
                 {"Seq / song tracks",
                  {{"Tracks\n1-6", Button::Tracks1to6, 7}, {"Tracks\n7-12", Button::Tracks7to12, 15},
                   {"Replace\nTrack Sound", Button::ReplaceTrackSound, 6}},
                  1}},
                "The track pages set the selected track's mix, envelopes, brightness, zone and tuning."),
          sequencer(ed,
                    {{"Transport",
                      {{"Record", Button::Record, -1}, {"Stop /\nContinue", Button::StopContinue, -1},
                       {"Play", Button::Play, -1}, {"Locate", Button::Locate, -1}, {"Click", Button::Click, -1},
                       {"Sequencer\nControl", Button::SequencerControl, -1}},
                      3},
                     {"Edit",
                      {{"Edit\nSong", Button::EditSong, -1}, {"Edit\nSequence", Button::EditSequence, -1},
                       {"Edit\nTrack", Button::EditTrack, -1}},
                      1}},
                    "Hold Record (right-click) and click Play to record, as on the TS."),
          system(ed,
                 {{"System",
                   {{"System", Button::System, -1}, {"MIDI\nControl", Button::MidiControl, -1},
                    {"Storage\n(Disk)", Button::Storage, -1}},
                   3}},
                 "The disk drive's menu and the settings are the disk and gear buttons under the logo."),
          patches(ed.library()), strip(ed, keys) {
        addAndMakeVisible(header);
        for (juce::Component* c : pages()) addChildComponent(c);
        play.setVisible(true);
        addAndMakeVisible(strip);
        setSize(kW, kH);
    }
    std::vector<juce::Component*> pages() { return {&play, &program, &track, &sequencer, &system, &patches}; }
    void paint(juce::Graphics& g) override {
        g.fillAll(col::bg);
        g.setColour(col::panel);
        g.fillRect(0, kKeys.getY() - 6, kW, kH - kKeys.getY() + 6);
    }
    void resized() override {
        header.setBounds(kHeader);
        for (auto* c : pages()) c->setBounds(kBody);
        strip.setBounds(kKeys);
    }
    void refresh() {
        header.refresh();
        play.refresh();
        for (auto* p : {&program, &track, &sequencer, &system}) p->refresh();
    }
    void forget() {
        header.forget();
        play.forget();
        for (auto* p : {&program, &track, &sequencer, &system}) p->forget();
        strip.forget();
    }
    Header header;
    PlayPage play;
    ButtonPage program, track, sequencer, system;
    PatchManager patches;
    KeyStrip strip;
};

// ================================================================================================== the original panel
class ModernEditor::PanelHolder : public juce::Component {
public:
    explicit PanelHolder(ModernEditor& ed) : ed_(ed) {
        back_.setTooltip("Back to the modern panel");
        back_.onClick = [this] { ed_.showPanel(false); };
        addAndMakeVisible(back_);
    }
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff1c1d20)); }
    void resized() override {
        back_.setBounds(getWidth() - 152, 8, 140, 28);
        ed_.layoutPanel();
    }
    juce::TextButton back_{"Modern panel"};

private:
    ModernEditor& ed_;
};

// ================================================================================================== the editor
ModernEditor::ModernEditor(TsProcessor& p) : juce::AudioProcessorEditor(p), proc_(p), model_(p.model()) {
    setLookAndFeel(&look_);
    // A first start beside TS Reborn: the ROMs inside its VST3 package (the release folder's layout), next to this
    // plugin's package, are used and stored, so the modern panel starts without setup.
    if (proc_.engine() == nullptr) {
        const auto self = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        const auto package = self.getParentDirectory().getParentDirectory().getParentDirectory();  // the .vst3
        const auto roms = package.getSiblingFile("TS Reborn.vst3").getChildFile("Contents/Resources/roms");
        if (package.hasFileExtension("vst3") && roms.isDirectory()) {
            juce::String err;
            proc_.setRomFolder(roms, err, true);
        }
    }
    lib_.load(AppSettings::folder().getChildFile(model_ == ens::ts::Model::Ts12 ? "modern-library-ts12.json"
                                                                                : "modern-library-ts10.json"));
    content_ = std::make_unique<Content>(*this, keys_);
    addAndMakeVisible(*content_);
    content_->header.setModel(model_);
    content_->strip.setModel(model_);
    auto& pm = content_->patches;
    pm.onLoad = [this](int i) { load(i); };
    pm.onLoadAndClose = [this](int i) {
        load(i);
        showPage(lastPage_);
    };
    pm.onClose = [this] { showPage(lastPage_); };
    pm.onRescan = [this] { startScan(true); };
    keys_.addListener(this);
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(kW) / kH);
    getConstrainer()->setSizeLimits(900, 570, 2 * kW, 2 * kH);
    setSize(kW, kH);
    setWantsKeyboardFocus(true);
    engine_ = proc_.engine();
    showPage(Page::Play);
    startTimerHz(30);
}

ModernEditor::~ModernEditor() {
    stopTimer();
    keys_.removeListener(this);
    scanner_.reset();
    lib_.saveIfDirty();
    panel_.reset();
    panelHolder_.reset();
    content_.reset();
    setLookAndFeel(nullptr);
}

void ModernEditor::paint(juce::Graphics& g) { g.fillAll(col::bg); }

void ModernEditor::resized() {
    const float s = std::min(getWidth() / static_cast<float>(kW), getHeight() / static_cast<float>(kH));
    content_->setTransform(juce::AffineTransform::scale(s).translated((getWidth() - kW * s) / 2, 0));
    if (panelHolder_ != nullptr) panelHolder_->setBounds(getLocalBounds());
}

juce::RangedAudioParameter* ModernEditor::param(const char* id) { return proc_.params().getParameter(id); }

juce::String ModernEditor::romError() const { return previewing_ ? juce::String() : proc_.romError(); }

void ModernEditor::showPage(Page p) {
    if (content_ == nullptr) return;
    if (page_ != Page::Patches) lastPage_ = page_;
    page_ = p;
    const auto pages = content_->pages();
    for (size_t i = 0; i < pages.size(); ++i) pages[i]->setVisible(static_cast<int>(i) == static_cast<int>(p));
    content_->header.refresh();
    if (p == Page::Patches) {
        auto& pm = content_->patches;
        pm.setCurrent(current_);
        pm.refresh();
        pm.revealCurrent();
        pm.focusSearch();
        updateScan();
        if (!previewing_ && scanner_ == nullptr && engine_ != nullptr && snap_.booted &&
            (!userScanned_ || !lib_.romNamesComplete()))
            startScan(false);
    } else {
        grabKeyboardFocus();
    }
}

void ModernEditor::showPanel(bool show) {
    if (show && panel_ == nullptr) {
        panelHolder_ = std::make_unique<PanelHolder>(*this);
        panel_ = std::make_unique<PanelEditor>(proc_);
        panel_->setResizable(false, false);
        panelHolder_->addAndMakeVisible(*panel_);
        panelHolder_->back_.toFront(false);
        addChildComponent(*panelHolder_);
        panelHolder_->setBounds(getLocalBounds());
    }
    if (panelHolder_ != nullptr) panelHolder_->setVisible(show);
    content_->setVisible(!show);
    if (show) layoutPanel();
}

// The original panel at its own aspect, centred: full with its keyboard strip, or the top only (A139).
void ModernEditor::layoutPanel() {
    if (panel_ == nullptr || panelHolder_ == nullptr) return;
    const auto area = panelHolder_->getLocalBounds().withTrimmedTop(44).reduced(8, 4).toFloat();
    const float h = static_cast<float>(panel_->keyboardShown() ? ens::app::kDesignH : ens::app::kTopH);
    const float s = std::min(area.getWidth() / ens::app::kDesignW, area.getHeight() / h);
    const auto r = juce::Rectangle<float>(ens::app::kDesignW * s, h * s).withCentre(area.getCentre());
    panel_->setBounds(r.toNearestInt());
}

void ModernEditor::openSettings() {
    if (panel_ == nullptr) {
        showPanel(true);
        showPanel(false);
    }
    panel_->openSettings();
}

void ModernEditor::diskMenu(juce::Component* target) { proc_.drive().showMenu(target); }

void ModernEditor::filesDropped(const juce::StringArray& files, int x, int y) {
    if (panel_ == nullptr) {
        showPanel(true);
        showPanel(false);
    }
    panel_->filesDropped(files, x, y);
}

bool ModernEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress('l', juce::ModifierKeys::commandModifier, 0) ||
        k == juce::KeyPress('p', juce::ModifierKeys::commandModifier, 0)) {
        showLibrary(!libraryShown());
        return true;
    }
    if (!libraryShown() && (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey)) {
        stepSound(k == juce::KeyPress::leftKey ? -1 : 1);
        return true;
    }
    return false;
}

void ModernEditor::press(Button b, bool down) {
    pending_.push_back({ens::app::Event::Kind::Button, static_cast<uint8_t>(b), down, 0});
    flush();
}

void ModernEditor::dialBankSet(int n) {
    static const Button banks[10] = {Button::Bank0, Button::Bank1, Button::Bank2, Button::Bank3, Button::Bank4,
                                     Button::Bank5, Button::Bank6, Button::Bank7, Button::Bank8, Button::Bank9};
    if (n < 0 || n > 9 || !steps_.empty()) return;
    using K = ens::app::Event::Kind;
    const auto ev = [](Button b, bool down) { return ens::app::Event{K::Button, static_cast<uint8_t>(b), down, 0}; };
    steps_ = {ev(Button::BankSet, true), ev(banks[n], true), ev(banks[n], false), ev(Button::BankSet, false)};
}

void ModernEditor::patchSelect(int side, bool down) {
    pending_.push_back({ens::app::Event::Kind::PatchSelect, static_cast<uint8_t>(side), down, 0});
    flush();
}

void ModernEditor::handleNoteOn(juce::MidiKeyboardState*, int, int note, float velocity) {
    pending_.push_back({ens::app::Event::Kind::Key, static_cast<uint8_t>(note), true,
                        static_cast<uint16_t>(juce::jlimit(1, 127, juce::roundToInt(velocity * 127)))});
    flush();
}

void ModernEditor::handleNoteOff(juce::MidiKeyboardState*, int, int note, float) {
    pending_.push_back({ens::app::Event::Kind::Key, static_cast<uint8_t>(note), false, 64});
    flush();
}

// A full queue (A102) keeps the rest in order for the next tick; with no engine nothing is kept.
void ModernEditor::flush() {
    if (engine_ == nullptr || previewing_) {
        pending_.clear();
        return;
    }
    while (!pending_.empty() && engine_->post(pending_.front())) pending_.pop_front();
}

void ModernEditor::load(int index) {
    if (fileLoadStage_ != FileLoadStage::Idle) {
        content_->patches.setStatus("The TS is still loading the previous patch. Please wait for that transfer to finish.", true);
        return;
    }
    if (index < 0 || index >= lib_.size()) return;
    current_ = index;
    shownPending_ = index;
    pendingUntil_ = juce::Time::getMillisecondCounter() + 1500;
    lib_.touchRecent(index);
    lib_.saveSoon();

    const auto& e = lib_.entries()[static_cast<size_t>(index)];
    if (e.fromFile()) {
        if (const auto* fp = lib_.filePatch(e)) {
            auto bytes = singleDump(*fp, 0);  // single dumps target the edit buffer, not the source BankSet
            if (bytes.empty()) {
                auditionedFile_ = -1;
                fileLoadStage_ = FileLoadStage::Idle;
                content_->patches.setStatus("This file entry has an invalid or incomplete TS patch record.", false);
            } else {
                // A file patch is auditioned in the TS edit buffer. Prepare the receiver and return the TS
                // to its sound/preset page automatically; the user never has to navigate MIDI Control or press EXIT.
                auditionedFile_ = index;
                auditionedProgramSeq_ = snap_.programSeq;
                fileLoadBytes_ = std::move(bytes);
                fileLoadName_ = e.displayName();
                fileLoadPreset_ = fp->kind == PatchKind::Preset;
                fileLoadSettingAttempts_ = 0;
                fileLoadWaitTicks_ = 0;
                fileLoadDeadline_ = 0;
                fileLoadEarliestCheck_ = 0;
                shownPending_ = -1;
                fileLoadStage_ = FileLoadStage::EnableSysEx;
                content_->patches.setStatus("Preparing the TS to load " + fileLoadName_ + "...", true);
            }
        } else {
            auditionedFile_ = -1;
            fileLoadStage_ = FileLoadStage::Idle;
            content_->patches.setStatus("The selected file patch is no longer available. Rescan its source.", false);
        }
    } else {
        auditionedFile_ = -1;
        fileLoadStage_ = FileLoadStage::Idle;
        fileLoadBytes_.clear();
        if (engine_ != nullptr && !previewing_) {
            const int ch = snap_.selectLen > 0 ? (snap_.select[0] & 0x0F) : 0;
            proc_.receiveLongMidi(Library::selectBytes(e, ch));
        }
    }
    currentChanged();
}

void ModernEditor::stepSound(int delta) {
    const int from = current_ >= 0 ? current_ : 0;
    load(content_->patches.step(from, delta));
}

void ModernEditor::queueButtonClick(Button b) {
    using K = ens::app::Event::Kind;
    steps_.push_back({K::Button, static_cast<uint8_t>(b), true, 0});
    steps_.push_back({K::Button, static_cast<uint8_t>(b), false, 0});
}

void ModernEditor::failFileLoad(const juce::String& reason) {
    auditionedFile_ = -1;
    fileLoadStage_ = FileLoadStage::Idle;
    fileLoadBytes_.clear();
    if (fileLoadDataEntryAdjusted_) {
        if (sysExModeFromDisplay(panelText(snap_.panel)) != SysExMode::Unknown) {
            queueButtonClick(fileLoadPreset_ ? Button::Presets : Button::Sounds);
            fileLoadDataEntryRestorePending_ = true;
        } else {
            restoreDataEntryAfterSysExNavigation(true);
        }
    }
    content_->patches.setStatus("Could not load " + fileLoadName_ + ": " + reason, false);
}

void ModernEditor::prepareDataEntryForSysExNavigation() {
    if (fileLoadDataEntryAdjusted_) return;
    auto* parameter = proc_.params().getParameter("dataEntry");
    if (parameter == nullptr) return;
    const float current = parameter->getValue();
    if (current > 0.001f) return;  // any non-zero raw value permits Up/Down
    fileLoadSavedDataEntry_ = current;
    fileLoadDataEntryAdjusted_ = true;
    parameter->setValueNotifyingHost(0.5f);  // safe temporary midpoint, restored after leaving MIDI Control
}

void ModernEditor::restoreDataEntryAfterSysExNavigation(bool force) {
    if (!fileLoadDataEntryAdjusted_) {
        fileLoadDataEntryRestorePending_ = false;
        return;
    }
    if (!force && sysExModeFromDisplay(panelText(snap_.panel)) != SysExMode::Unknown) {
        fileLoadDataEntryRestorePending_ = true;
        return;
    }
    if (auto* parameter = proc_.params().getParameter("dataEntry"))
        parameter->setValueNotifyingHost(fileLoadSavedDataEntry_);
    fileLoadDataEntryAdjusted_ = false;
    fileLoadDataEntryRestorePending_ = false;
}

void ModernEditor::advanceFileLoad() {
    if (fileLoadStage_ == FileLoadStage::Idle) return;
    if (engine_ == nullptr || previewing_) {
        failFileLoad("the TS engine is not running.");
        return;
    }

    const auto display = panelText(snap_.panel);
    const bool inputPending = !steps_.empty() || !pending_.empty();
    const auto now = juce::Time::getMillisecondCounter();

    switch (fileLoadStage_) {
        case FileLoadStage::Idle:
            return;

        case FileLoadStage::EnableSysEx:
            // Up/Down do not change a selected value when the TS Data Entry input is at raw zero (T8).
            // Temporarily move it off zero if the user left the knob at its minimum.
            prepareDataEntryForSysExNavigation();
            // Start on the correct Play mode, then use the firmware-checked MIDI Control x3 / Soft1 path.
            // Button events are queued asynchronously: an empty editor queue does not mean the TS has acted yet.
            queueButtonClick(fileLoadPreset_ ? Button::Presets : Button::Sounds);
            queueButtonClick(Button::MidiControl);
            queueButtonClick(Button::MidiControl);
            queueButtonClick(Button::MidiControl);
            queueButtonClick(Button::Soft1);
            fileLoadStage_ = FileLoadStage::CheckSysEx;
            fileLoadWaitTicks_ = 0;
            fileLoadEarliestCheck_ = now + 250;
            return;

        case FileLoadStage::CheckSysEx: {
            // Wait for the emulated panel to catch up with events already accepted by Engine::post().
            // The real panel can render this field as "SYS-EX=ON" or "MIDI:SYSEX ON".
            if (inputPending || now < fileLoadEarliestCheck_) return;
            const auto mode = sysExModeFromDisplay(display);
            if (mode == SysExMode::On) {
                queueButtonClick(fileLoadPreset_ ? Button::Presets : Button::Sounds);
                fileLoadStage_ = FileLoadStage::ReturnToPlay;
                fileLoadWaitTicks_ = 0;
                fileLoadEarliestCheck_ = now + 250;
                fileLoadDeadline_ = now + 5000;
                return;
            }
            if (mode == SysExMode::Off || mode == SysExMode::Old) {
                // The range is ordered OFF, ON, OLD: Up takes OFF to ON; Down takes OLD to ON.
                if (fileLoadSettingAttempts_ >= 1) {
                    failFileLoad(mode == SysExMode::Old
                                     ? "the TS did not step MIDI:SYSEX from OLD down to ON."
                                     : "the TS did not step MIDI:SYSEX from OFF up to ON.");
                    return;
                }
                queueButtonClick(sysExAdjustmentButton(mode));
                ++fileLoadSettingAttempts_;
                fileLoadEarliestCheck_ = now + 250;
                return;
            }
            if (++fileLoadWaitTicks_ > 90)
                failFileLoad("could not identify the MIDI:SYSEX value on the MIDI Control page.");
            return;
        }

        case FileLoadStage::ReturnToPlay:
            if (inputPending || now < fileLoadEarliestCheck_) return;
            // Do not send the dump merely because the mode-button event was queued. Confirm the
            // actual panel left the MIDI Control SYS-EX page before transmitting the patch.
            if (sysExModeFromDisplay(display) != SysExMode::Unknown) {
                if (now > fileLoadDeadline_)
                    failFileLoad("the TS stayed on the MIDI Control page after returning to Play.");
                return;
            }
            // Require more than one settled panel tick so a just-posted mode event cannot race the dump.
            if (++fileLoadWaitTicks_ < 2) return;
            restoreDataEntryAfterSysExNavigation();
            auditionedProgramSeq_ = snap_.programSeq;
            auditionedSelect_ = snap_.select;
            auditionedSelectLen_ = snap_.selectLen;
            proc_.receiveLongMidi(std::move(fileLoadBytes_));
            fileLoadDeadline_ = now + 10000;
            fileLoadEarliestCheck_ = now + 400;
            fileLoadStage_ = FileLoadStage::WaitForEdit;
            content_->patches.setStatus("Loading " + fileLoadName_ + " into the TS edit buffer...", true);
            return;

        case FileLoadStage::WaitForEdit:
            if (fileLoadPreset_ && now >= fileLoadEarliestCheck_ && engine_->midiWaiting() == 0) {
                // A preset dump populates the preset edit buffer. The TS marks it *EDITED* on the Presets
                // page, where it is immediately playable; unlike a program it does not enter WRITE EDIT PROGRAM.
                if (display.containsIgnoreCase("NAK") || display.containsIgnoreCase("ERROR")) {
                    failFileLoad("the TS reported an error while receiving the preset.");
                    return;
                }
                if (display.containsIgnoreCase("EDITED")) {
                    auditionedProgramSeq_ = snap_.programSeq;
                    auditionedSelect_ = snap_.select;
                    auditionedSelectLen_ = snap_.selectLen;
                    fileLoadStage_ = FileLoadStage::Idle;
                    fileLoadBytes_.clear();
                    content_->patches.setStatus(fileLoadName_ + " loaded into the preset edit buffer and ready to play.", false);
                    return;
                }
            }
            if (isEditBufferPage(display) && engine_->midiWaiting() == 0 && !fileLoadPreset_) {
                const int exitKey = exitSoftKey(snap_.panel);
                if (exitKey < 0) {
                    failFileLoad("the TS accepted the dump, but its EXIT soft key could not be identified.");
                    return;
                }
                queueButtonClick(static_cast<Button>(exitKey));
                fileLoadDeadline_ = now + 5000;
                fileLoadStage_ = FileLoadStage::WaitForExit;
                return;
            }
            if (now > fileLoadDeadline_)
                failFileLoad("the TS did not confirm the patch transfer. Check the displayed SysEx error.");
            return;

        case FileLoadStage::WaitForExit:
            if (!inputPending && !isEditBufferPage(display)) {
                auditionedProgramSeq_ = snap_.programSeq;
                auditionedSelect_ = snap_.select;
                auditionedSelectLen_ = snap_.selectLen;
                fileLoadStage_ = FileLoadStage::Idle;
                fileLoadBytes_.clear();
                content_->patches.setStatus(fileLoadName_ + " loaded and ready to play.", false);
                return;
            }
            if (now > fileLoadDeadline_)
                failFileLoad("the patch arrived, but the TS did not leave its edit screen.");
            return;
    }
}

void ModernEditor::currentChanged() {
    content_->patches.setCurrent(current_);
    content_->header.refresh();
    content_->play.repaint();
}

void ModernEditor::refreshAll() {
    content_->patches.refresh();
    content_->header.refresh();
    content_->play.repaint();
}

void ModernEditor::engineChanged() {
    restoreDataEntryAfterSysExNavigation(true);
    pending_.clear();
    steps_.clear();
    auditionedFile_ = -1;
    fileLoadStage_ = FileLoadStage::Idle;
    fileLoadBytes_.clear();
    content_->forget();
    keys_.allNotesOff(0);
}

void ModernEditor::modelChanged() {
    restoreDataEntryAfterSysExNavigation(true);
    auditionedFile_ = -1;
    fileLoadStage_ = FileLoadStage::Idle;
    fileLoadBytes_.clear();
    lib_.saveIfDirty();
    model_ = proc_.model();
    lib_ = Library();
    lib_.load(AppSettings::folder().getChildFile(model_ == ens::ts::Model::Ts12 ? "modern-library-ts12.json"
                                                                                : "modern-library-ts10.json"));
    scanner_.reset();
    userScanned_ = false;
    content_->header.setModel(model_);
    content_->strip.setModel(model_);
    refreshAll();
}

void ModernEditor::startScan(bool everything) {
    if (previewing_ || engine_ == nullptr || !snap_.booted) {
        scanMessage_ = "Names are read once the TS has started.";
        updateScan();
        return;
    }
    if (scanner_ != nullptr && !scanner_->finished()) return;
    NameScanner::Request r;
    r.romFolder = proc_.romFolder();
    r.model = model_;
    r.ram = proc_.copyRam();
    r.knownStamp = lib_.romStamp();
    r.romComplete = lib_.romNamesComplete();
    r.user = true;
    r.everything = everything;
    scanner_ = std::make_unique<NameScanner>(std::move(r));
    scanner_->startThread(juce::Thread::Priority::low);
    userScanned_ = true;
    scanMessage_.clear();
    updateScan();
}

juce::String ModernEditor::scanStatus(bool& busy) const {
    busy = scanner_ != nullptr && !scanner_->finished();
    if (busy) {
        const int total = scanner_->pagesTotal();
        return total > 0 ? "Reading names from the TS: page " + juce::String(std::min(total, scanner_->pagesDone() + 1)) +
                               " of " + juce::String(total)
                         : "Starting the name reader";
    }
    if (scanMessage_.isNotEmpty()) return scanMessage_;
    const int named = lib_.namedCount();
    return juce::String(named) + " of " + juce::String(lib_.size()) + " names read" +
           (named < lib_.size() ? ". Rescan reads the rest." : ".");
}

void ModernEditor::updateScan() {
    if (scanner_ != nullptr) {
        const auto stamp = scanner_->romStamp();
        if (stamp.isNotEmpty() && stamp != lib_.romStamp()) lib_.setRomStamp(stamp);
        bool changed = false;
        for (const auto& page : scanner_->takePages())
            if (lib_.setNames(page.kind, page.bankSet, page.bank, page.names)) changed = true;
        if (scanner_->finished()) {
            scanMessage_ = scanner_->error();
            if (scanMessage_.isEmpty()) lib_.setUserScanTime(juce::Time::currentTimeMillis());
            scanner_.reset();
            changed = true;
        }
        if (changed) refreshAll();
    }
    bool busy = false;
    const auto status = scanStatus(busy);
    content_->patches.setStatus(status, busy);
}

void ModernEditor::preview(const ens::app::Snapshot& s) {
    previewing_ = true;
    stopTimer();
    snap_ = s;
    current_ = lib_.indexForSnapshot(s);
    content_->refresh();
    currentChanged();
    bool busy = false;
    content_->patches.setStatus(scanStatus(busy), false);
}

void ModernEditor::timerCallback() {
    if (auto* e = proc_.engine(); e != engine_) {
        engine_ = e;
        engineChanged();
    }
    if (proc_.model() != model_) modelChanged();
    if (!steps_.empty() && pending_.empty()) {  // a step a tick, about 33 ms apart, as a hand would
        pending_.push_back(steps_.front());
        steps_.pop_front();
    }
    flush();
    const auto old = snap_;
    snap_ = engine_ != nullptr ? engine_->snapshot() : ens::app::Snapshot{};
    blinkOn_ = (juce::Time::getMillisecondCounter() / 250) % 2 == 0;

    if (fileLoadDataEntryRestorePending_ && steps_.empty() && pending_.empty() &&
        sysExModeFromDisplay(panelText(snap_.panel)) == SysExMode::Unknown)
        restoreDataEntryAfterSysExNavigation(true);

    advanceFileLoad();

    // File patches live in the edit buffer, so the TS's numbered program snapshot cannot identify them.
    // Keep the selected file entry until MIDI reports a different program selection.
    if (auditionedFile_ >= 0 && fileLoadStage_ == FileLoadStage::Idle &&
        (snap_.programSeq != auditionedProgramSeq_ || snap_.selectLen != auditionedSelectLen_ ||
         std::memcmp(snap_.select.data(), auditionedSelect_.data(), auditionedSelect_.size()) != 0))
        auditionedFile_ = -1;
    int idx = lib_.indexForSnapshot(snap_);
    if (auditionedFile_ >= 0 && auditionedFile_ < lib_.size()) idx = auditionedFile_;
    if (shownPending_ >= 0) {
        if (idx == shownPending_ || juce::Time::getMillisecondCounter() > pendingUntil_)
            shownPending_ = -1;
        else
            idx = shownPending_;
    }
    if (idx != current_) {
        current_ = idx;
        currentChanged();
    }
    // A bank page the player opens on the TS gives its six names too.
    Kind k{};
    int bs = 0, b = 0;
    std::array<juce::String, kSlots> names;
    if (snap_.booted && readBankPage(snap_.panel, k, bs, b, names) && lib_.setNames(k, bs, b, names)) refreshAll();
    // the display and LEDs
    const auto &o = old.panel, &n = snap_.panel;
    const bool blinking = (n.blink[0] | n.blink[1]) != 0 || (n.leds >> 16) != 0;
    if (std::memcmp(o.text, n.text, sizeof n.text) != 0 || std::memcmp(o.blink, n.blink, sizeof n.blink) != 0 ||
        std::memcmp(o.underline, n.underline, sizeof n.underline) != 0 || o.leds != n.leds ||
        old.seqLed != snap_.seqLed || blinking || old.booted != snap_.booted || (++ticks_ % 15) == 0)
        content_->refresh();
    // the names, read in the background once the TS runs
    if (snap_.booted && !old.booted && scanner_ == nullptr && (!lib_.romNamesComplete() || lib_.namedCount() == 0))
        startScan(false);
    if (scanner_ != nullptr || (ticks_ % 30) == 0) updateScan();
    if ((ticks_ % 60) == 0) lib_.saveIfDirty();
}

}  // namespace tsm
