#pragma once
// TS Reborn Modern: the colours, fonts and control drawing of the modern panel. The colours are the TS-10's own:
// the hardware panel's (PanelEditor.cpp: kPanel, kButton, kVfd, kLedOn) and the logo's (resources/ts10_logo.svg).
// The labels use Roboto, as The Usual Suspects' patch manager does (SIL OFL 1.1,
// resources/modern/OFL-Roboto.txt); the display keeps Ensoniq VFD.
#include <juce_gui_basics/juce_gui_basics.h>

namespace tsm {

namespace col {
inline const juce::Colour bg{0xff17181b},  // the window behind the groups
    panel{0xff1c1d20},                     // the TS-10 panel
    group{0xff202226},                     // a group's plate
    raised{0xff26282c}, button{0xff2b2c30}, buttonHi{0xff34363b}, buttonDown{0xff1f2023},
    edge{0xff45474c}, edgeSoft{0xff303237}, well{0xff0c0d0e},
    text{0xffc9cbcf}, bright{0xffe6e7ea}, dim{0xff8b8f96}, faint{0xff5b5f66},
    vfd{0xff7fe8d6}, vfdDim{0xff3e8378}, vfdFaint{0xff1d3a35}, vfdBack{0xff050807},
    led{0xffff4a3d}, ledOff{0xff3a2321},
    logoTeal{0xff85a5a2}, logoBlue{0xff8894af}, logoLine{0xffb4b8c4},
    keyWhite{0xffecebe6}, keyBlack{0xff1a1a1c};
}  // namespace col

enum class Weight { Light, Regular, SemiBold, Bold };
juce::Font uiFont(float height, Weight w = Weight::Regular);

// Letter-spaced capitals for group titles and small labels.
void drawCaps(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float height,
              juce::Colour c, juce::Justification j = juce::Justification::centredLeft, float tracking = 0.12f,
              Weight w = Weight::SemiBold);

// A round LED: lit (with its glow) or dark.
void drawLed(juce::Graphics& g, juce::Point<float> centre, float radius, bool lit);

// The colour dot of a category and of a user tag, as The Usual Suspects' patch manager marks its tags.
juce::Colour categoryColour(const juce::String& category);
juce::Colour tagColour(const juce::String& tag, int index);

// A group's plate with its title in the top-left corner.
void drawGroup(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title);

class ModernLook : public juce::LookAndFeel_V4 {
public:
    ModernLook();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end,
                          juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    void fillTextEditorBackground(juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline(juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart,
                       int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 10; }
    juce::Font getPopupMenuFont() override { return uiFont(15.0f); }
    juce::Font getLabelFont(juce::Label&) override { return uiFont(14.0f); }
    void drawPopupMenuBackground(juce::Graphics&, int w, int h) override;
};

}  // namespace tsm
