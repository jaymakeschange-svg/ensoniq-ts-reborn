#pragma once
// TS Reborn Modern: the modern editor, arranged as The Usual Suspects' skins are. A header with the TS's display
// between its soft buttons, the sound's name with its arrows and Save, Data Entry and Volume as knobs, and round page
// buttons; below it one page at a time: Play (modes, banks, the sound now playing), Program, Track, Sequencer, System
// and the Patch Manager; the keyboard and wheels at the bottom. Every control presses the TS's own buttons or moves
// its own sliders (the engine's events and the host parameters), so the TS behaves as from its panel; the patch
// manager selects sounds through MIDI in with the bytes the TS sends for a panel pick. The original panel is one
// click away, and its settings window and disk drive menu are used as they are. Nothing of the emulation changes.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <cctype>
#include <string>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "ModernLook.h"
#include "NameScanner.h"
#include "PatchManager.h"
#include "TsLibrary.h"
#include "app/engine.h"

class TsProcessor;
class PanelEditor;

namespace tsm {

// The third MIDI Control page may display either the abbreviated field name (SYS-EX) or the
// panel-style label (MIDI:SYSEX). Keep the value parser tolerant of both renderings.
enum class SysExMode { Unknown, Off, On, Old };

inline SysExMode sysExModeFromDisplay(const juce::String& display) {
    const auto upper = display.toUpperCase();
    int at = upper.indexOf("SYS-EX");
    int labelLength = 6;
    if (at < 0) {
        at = upper.indexOf("SYSEX");
        labelLength = 5;
    }
    if (at < 0) return SysExMode::Unknown;

    auto value = upper.substring(at + labelLength).trimStart();
    while (value.startsWithChar('=') || value.startsWithChar(':'))
        value = value.substring(1).trimStart();

    if (value.startsWith("OFF")) return SysExMode::Off;
    if (value.startsWith("ON")) return SysExMode::On;
    if (value.startsWith("OLD")) return SysExMode::Old;
    return SysExMode::Unknown;
}

inline ens::ts::Button sysExAdjustmentButton(SysExMode mode) {
    // The TS manual lists the parameter range OFF, ON, OLD: Up moves forward, Down moves back.
    return mode == SysExMode::Old ? ens::ts::Button::Down : ens::ts::Button::Up;
}

class ModernEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::Timer,
                     private juce::MidiKeyboardState::Listener {
public:
    enum class Page { Play, Program, Track, Sequencer, System, Patches };

    explicit ModernEditor(TsProcessor& p);
    ~ModernEditor() override;

    void resized() override;
    void paint(juce::Graphics& g) override;
    bool keyPressed(const juce::KeyPress& k) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override { return !files.isEmpty(); }
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    // Used by the parts.
    void press(ens::ts::Button b, bool down);  // queued in order; a full engine queue is retried on the timer
    // A BankSet by the TS's direct dial: BankSet held, Bank n pressed (bank 0-4 U0-R4, 8-9 S8-S9), a step a tick.
    void dialBankSet(int n);
    void patchSelect(int side, bool down);     // 0 left, 1 right
    const ens::app::Snapshot& snap() const { return snap_; }
    bool blinkOn() const { return blinkOn_; }
    juce::String romError() const;
    Library& library() { return lib_; }
    int current() const { return current_; }
    void load(int index);       // select library entry `index` on the TS
    void stepSound(int delta);  // the header's arrows: through the patch manager's list
    void showPage(Page p);
    Page page() const { return page_; }
    void showLibrary(bool show) { showPage(show ? Page::Patches : lastPage_); }
    bool libraryShown() const { return page_ == Page::Patches; }
    void showPanel(bool show);  // the original panel in place of the modern one
    void openSettings();
    void diskMenu(juce::Component* target);
    void startScan(bool everything);
    juce::String scanStatus(bool& busy) const;
    juce::RangedAudioParameter* param(const char* id);

    // The preview tool: draw with this snapshot and no engine or timer.
    void preview(const ens::app::Snapshot& s);

private:
    class Content;
    class Header;
    class PlayPage;
    class ButtonPage;
    class KeyStrip;
    class PanelHolder;

    void timerCallback() override;
    void handleNoteOn(juce::MidiKeyboardState*, int channel, int note, float velocity) override;
    void handleNoteOff(juce::MidiKeyboardState*, int channel, int note, float velocity) override;
    void flush();
    void engineChanged();
    void modelChanged();
    void currentChanged();
    void updateScan();
    void layoutPanel();
    void refreshAll();
    void queueButtonClick(ens::ts::Button b);
    void advanceFileLoad();
    void failFileLoad(const juce::String& reason);
    void prepareDataEntryForSysExNavigation();
    void restoreDataEntryAfterSysExNavigation(bool force = false);

    TsProcessor& proc_;
    ModernLook look_;
    Library lib_;
    ens::app::Engine* engine_ = nullptr;
    ens::ts::Model model_;
    ens::app::Snapshot snap_{};
    std::deque<ens::app::Event> pending_;
    std::deque<ens::app::Event> steps_;  // timed sequences: one event a timer tick (dialBankSet)
    bool blinkOn_ = true, previewing_ = false;
    int current_ = -1, shownPending_ = -1;
    // File patches live in the TS edit buffer rather than one of its numbered ROM/RAM slots.
    int auditionedFile_ = -1;
    uint32_t auditionedProgramSeq_ = 0;
    std::array<uint8_t, 8> auditionedSelect_{};
    uint8_t auditionedSelectLen_ = 0;
    enum class FileLoadStage { Idle, EnableSysEx, CheckSysEx, ReturnToPlay, WaitForEdit, WaitForExit };
    FileLoadStage fileLoadStage_ = FileLoadStage::Idle;
    std::vector<uint8_t> fileLoadBytes_;
    juce::String fileLoadName_;
    bool fileLoadPreset_ = false;
    int fileLoadSettingAttempts_ = 0, fileLoadWaitTicks_ = 0;
    bool fileLoadDataEntryAdjusted_ = false, fileLoadDataEntryRestorePending_ = false;
    float fileLoadSavedDataEntry_ = 0.0f;
    juce::uint32 fileLoadDeadline_ = 0, fileLoadEarliestCheck_ = 0;
    juce::uint32 pendingUntil_ = 0;
    int ticks_ = 0;
    Page page_ = Page::Play, lastPage_ = Page::Play;

    std::unique_ptr<NameScanner> scanner_;
    juce::String scanMessage_;
    bool userScanned_ = false;  // this editor has read the User RAM names once

    juce::MidiKeyboardState keys_;
    std::unique_ptr<Content> content_;  // the design size, scaled by a transform
    std::unique_ptr<PanelHolder> panelHolder_;
    std::unique_ptr<PanelEditor> panel_;
    juce::TooltipWindow tooltips_{this, 600};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModernEditor)
};

}  // namespace tsm
