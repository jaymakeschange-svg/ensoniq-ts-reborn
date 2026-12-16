#include "ModernLook.h"

#include "TsmFonts.h"

namespace tsm {

namespace {
// Roboto, as The Usual Suspects' patch manager uses (SIL OFL 1.1, resources/modern/OFL-Roboto.txt).
juce::Typeface::Ptr face(Weight w) {
    static const juce::Typeface::Ptr regular =
        juce::Typeface::createSystemTypefaceFor(TsmFonts::RobotoUIRegular_ttf, TsmFonts::RobotoUIRegular_ttfSize);
    static const juce::Typeface::Ptr semi =
        juce::Typeface::createSystemTypefaceFor(TsmFonts::RobotoUISemiBold_ttf, TsmFonts::RobotoUISemiBold_ttfSize);
    static const juce::Typeface::Ptr bold =
        juce::Typeface::createSystemTypefaceFor(TsmFonts::RobotoUIBold_ttf, TsmFonts::RobotoUIBold_ttfSize);
    switch (w) {
        case Weight::SemiBold: return semi;
        case Weight::Bold: return bold;
        default: return regular;
    }
}
}  // namespace

juce::Font uiFont(float height, Weight w) {
    if (auto f = face(w)) return juce::Font(juce::FontOptions(f)).withHeight(height);
    return juce::Font(juce::FontOptions().withHeight(height));
}

void drawCaps(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float height, juce::Colour c,
              juce::Justification j, float tracking, Weight w) {
    const auto f = uiFont(height, w).withExtraKerningFactor(tracking);
    g.setFont(f);
    g.setColour(c);
    g.drawText(text.toUpperCase(), r, j, false);
}

void drawLed(juce::Graphics& g, juce::Point<float> c, float radius, bool lit) {
    if (lit) {
        juce::ColourGradient glow(col::led.withAlpha(0.45f), c, col::led.withAlpha(0.0f), c.translated(radius * 3.2f, 0),
                                  true);
        g.setGradientFill(glow);
        g.fillEllipse(juce::Rectangle<float>(radius * 6.4f, radius * 6.4f).withCentre(c));
        g.setColour(col::led);
        g.fillEllipse(juce::Rectangle<float>(radius * 2, radius * 2).withCentre(c));
        g.setColour(juce::Colours::white.withAlpha(0.55f));
        g.fillEllipse(juce::Rectangle<float>(radius * 0.8f, radius * 0.8f).withCentre(c.translated(-radius * 0.3f,
                                                                                                    -radius * 0.3f)));
    } else {
        g.setColour(col::ledOff);
        g.fillEllipse(juce::Rectangle<float>(radius * 2, radius * 2).withCentre(c));
    }
}

juce::Colour categoryColour(const juce::String& c) {
    static const std::pair<const char*, juce::uint32> colours[] = {
        {"Piano", 0xffe6e2d3},   {"Keys", 0xffe0a458},          {"Organ", 0xffc9785a},  {"Strings", 0xffd4b16a},
        {"Brass & Wind", 0xffe07a5f}, {"Choir & Vox", 0xffc49bd9}, {"Guitar", 0xffb5c95a}, {"Bass", 0xff5fa8d3},
        {"Bells", 0xff8fd6c1},   {"Pad", 0xff7f9cf5},           {"Lead", 0xfff07167},   {"Synth", 0xff7fe8d6},
        {"Drums", 0xffe9c46a},   {"FX", 0xffa0a4ab},            {"Split & Layer", 0xff9c89b8}};
    for (const auto& [name, argb] : colours)
        if (c == name) return juce::Colour(argb);
    return col::faint;
}

juce::Colour tagColour(const juce::String& tag, int index) {
    if (tag == "Favourites") return col::vfd;
    static const juce::uint32 palette[] = {0xfff2c14e, 0xff7f9cf5, 0xfff07167, 0xffb5c95a, 0xffc49bd9, 0xff5fa8d3};
    return juce::Colour(palette[static_cast<size_t>(std::max(0, index)) % std::size(palette)]);
}

void drawGroup(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title) {
    g.setColour(col::group);
    g.fillRoundedRectangle(r, 10.0f);
    g.setColour(col::edgeSoft);
    g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
    if (title.isNotEmpty())
        drawCaps(g, title, {r.getX() + 14, r.getY() + 8, r.getWidth() - 28, 16}, 12.0f, col::dim);
}

ModernLook::ModernLook() {
    if (auto f = face(Weight::Regular)) setDefaultSansSerifTypeface(f);
    setColour(juce::ResizableWindow::backgroundColourId, col::bg);
    setColour(juce::TextButton::buttonColourId, col::button);
    setColour(juce::TextButton::buttonOnColourId, col::button);
    setColour(juce::TextButton::textColourOffId, col::text);
    setColour(juce::TextButton::textColourOnId, col::vfd);
    setColour(juce::TextEditor::backgroundColourId, col::well);
    setColour(juce::TextEditor::textColourId, col::bright);
    setColour(juce::TextEditor::highlightColourId, col::vfd.withAlpha(0.25f));
    setColour(juce::TextEditor::highlightedTextColourId, col::bright);
    setColour(juce::TextEditor::outlineColourId, col::edgeSoft);
    setColour(juce::TextEditor::focusedOutlineColourId, col::vfdDim);
    setColour(juce::CaretComponent::caretColourId, col::vfd);
    setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::ScrollBar::thumbColourId, col::edge);
    setColour(juce::PopupMenu::backgroundColourId, col::raised);
    setColour(juce::PopupMenu::textColourId, col::text);
    setColour(juce::PopupMenu::headerTextColourId, col::dim);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, col::vfd.withAlpha(0.16f));
    setColour(juce::PopupMenu::highlightedTextColourId, col::bright);
    setColour(juce::TooltipWindow::backgroundColourId, col::raised);
    setColour(juce::TooltipWindow::textColourId, col::text);
    setColour(juce::TooltipWindow::outlineColourId, col::edge);
    setColour(juce::Label::textColourId, col::text);
}

// A knob in the manner of a modern synth's: a dark cap, a faint track ring and the value's arc lit in the display's
// teal, with a soft glow. A slider whose "bipolar" property is set lights the arc from the centre.
void ModernLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
                                  juce::Slider& s) {
    const auto b = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w),
                                          static_cast<float>(h))
                       .reduced(2.0f);
    const float r = std::min(b.getWidth(), b.getHeight()) / 2.0f;
    const auto c = b.getCentre();
    const float ring = r - 3.0f, thick = std::max(3.0f, r * 0.085f);
    const float angle = start + pos * (end - start);
    const bool bipolar = s.getProperties()["bipolar"];
    const bool enabled = s.isEnabled();

    juce::Path track;
    track.addCentredArc(c.x, c.y, ring, ring, 0.0f, start, end, true);
    g.setColour(col::well);
    g.strokePath(track, juce::PathStrokeType(thick + 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(col::edgeSoft);
    g.strokePath(track, juce::PathStrokeType(thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float from = bipolar ? (start + end) / 2.0f : start;
    if (std::abs(angle - from) > 0.01f) {
        juce::Path value;
        value.addCentredArc(c.x, c.y, ring, ring, 0.0f, std::min(from, angle), std::max(from, angle), true);
        const auto lit = enabled ? col::vfd : col::faint;
        g.setColour(lit.withAlpha(0.16f));
        g.strokePath(value, juce::PathStrokeType(thick * 3.2f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
        g.setColour(lit);
        g.strokePath(value, juce::PathStrokeType(thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float capR = ring - thick * 2.2f;
    const auto cap = juce::Rectangle<float>(capR * 2, capR * 2).withCentre(c);
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillEllipse(cap.translated(0, capR * 0.08f).expanded(capR * 0.04f));
    juce::ColourGradient body(juce::Colour(0xff3a3c42), c.x, cap.getY(), juce::Colour(0xff1b1c1f), c.x,
                              cap.getBottom(), false);
    g.setGradientFill(body);
    g.fillEllipse(cap);
    g.setColour(juce::Colour(0xff4c4f55));
    g.drawEllipse(cap.reduced(0.5f), 1.0f);
    juce::ColourGradient top(juce::Colours::white.withAlpha(0.07f), c.x, cap.getY(), juce::Colours::transparentWhite,
                             c.x, c.y, false);
    g.setGradientFill(top);
    g.fillEllipse(cap.reduced(capR * 0.12f));

    const juce::Point<float> tip(c.x + capR * 0.78f * std::sin(angle), c.y - capR * 0.78f * std::cos(angle));
    const juce::Point<float> root(c.x + capR * 0.30f * std::sin(angle), c.y - capR * 0.30f * std::cos(angle));
    g.setColour(enabled ? col::bright : col::dim);
    g.drawLine({root, tip}, std::max(2.0f, capR * 0.09f));
}

// The pitch and mod wheels: a groove with the wheel's ridged face, its mark at the value.
void ModernLook::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                  juce::Slider::SliderStyle style, juce::Slider& s) {
    if (style != juce::Slider::LinearVertical) {
        LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    const auto b = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w),
                                          static_cast<float>(h));
    const auto groove = b.withSizeKeepingCentre(std::min(b.getWidth(), 34.0f), b.getHeight());
    g.setColour(col::well);
    g.fillRoundedRectangle(groove, 8.0f);
    const auto wheel = groove.reduced(4.0f, 3.0f);
    juce::ColourGradient body(juce::Colour(0xff2a2c30), wheel.getX(), wheel.getY(), juce::Colour(0xff2a2c30),
                              wheel.getX(), wheel.getBottom(), false);
    body.addColour(0.5, juce::Colour(0xff45484e));
    g.setGradientFill(body);
    g.fillRoundedRectangle(wheel, 6.0f);
    // ridges move with the value, as a turning wheel's would
    const float phase = std::fmod((pos - wheel.getY()) * 0.5f, 6.0f);
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    for (float ry = wheel.getY() + phase; ry < wheel.getBottom(); ry += 6.0f)
        g.fillRect(wheel.getX() + 3, ry, wheel.getWidth() - 6, 1.2f);
    const float mark = juce::jlimit(wheel.getY() + 4, wheel.getBottom() - 4, pos);
    g.setColour(col::vfd.withAlpha(0.2f));
    g.fillRoundedRectangle(wheel.getX() + 2, mark - 5, wheel.getWidth() - 4, 10, 3);
    g.setColour(s.isMouseButtonDown() ? col::bright : col::vfd);
    g.fillRoundedRectangle(wheel.getX() + 3, mark - 1.5f, wheel.getWidth() - 6, 3, 1.5f);
}

void ModernLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) {
    const auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = b.getToggleState();
    g.setColour(down ? col::buttonDown : over ? col::buttonHi : col::button);
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(on ? col::vfdDim : col::edgeSoft);
    g.drawRoundedRectangle(r, 6.0f, on ? 1.4f : 1.0f);
}

void ModernLook::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) {
    const bool on = b.getToggleState();
    drawCaps(g, b.getButtonText(), b.getLocalBounds().toFloat(), getTextButtonFont(b, b.getHeight()).getHeight(),
             on ? col::vfd : (b.isEnabled() ? col::text : col::faint), juce::Justification::centred, 0.1f);
}

juce::Font ModernLook::getTextButtonFont(juce::TextButton&, int h) {
    return uiFont(std::min(14.0f, h * 0.5f), Weight::SemiBold);
}

void ModernLook::fillTextEditorBackground(juce::Graphics& g, int w, int h, juce::TextEditor& t) {
    g.setColour(t.findColour(juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle(0, 0, static_cast<float>(w), static_cast<float>(h), 8.0f);
}

void ModernLook::drawTextEditorOutline(juce::Graphics& g, int w, int h, juce::TextEditor& t) {
    g.setColour(t.hasKeyboardFocus(true) ? col::vfdDim : col::edgeSoft);
    g.drawRoundedRectangle(0.5f, 0.5f, w - 1.0f, h - 1.0f, 8.0f, 1.0f);
}

void ModernLook::drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                               int thumbStart, int thumbSize, bool over, bool down) {
    juce::Rectangle<float> thumb = vertical ? juce::Rectangle<float>(x + w * 0.3f, static_cast<float>(thumbStart),
                                                                     w * 0.4f, static_cast<float>(thumbSize))
                                            : juce::Rectangle<float>(static_cast<float>(thumbStart), y + h * 0.3f,
                                                                     static_cast<float>(thumbSize), h * 0.4f);
    g.setColour(down ? col::vfdDim : over ? col::edge : col::edgeSoft);
    g.fillRoundedRectangle(thumb, std::min(thumb.getWidth(), thumb.getHeight()) / 2);
}

void ModernLook::drawPopupMenuBackground(juce::Graphics& g, int w, int h) {
    g.fillAll(col::raised);
    g.setColour(col::edge);
    g.drawRect(0, 0, w, h);
}

}  // namespace tsm
