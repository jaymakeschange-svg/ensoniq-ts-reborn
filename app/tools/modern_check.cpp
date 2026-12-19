// TS Reborn Modern: checks against the real firmware. Usage: TSRebornModern_Check <ROM folder> [output folder]
// 1. The name reader reads every bank page of U0, U1 and R2-R4, sounds and presets, on its own machine.
// 2. A library selection sent through the processor's MIDI in lands on the sound asked for: the engine's tracked
//    selection maps back to the same entry, and the display shows its bank page with that name underlined.
// 3. The bank page read from the live display gives the same names as the reader's.
// With an output folder it also writes the names it read (names.txt) and the editor painted from the running TS.
#include <juce_audio_utils/juce_audio_utils.h>

#include <cstdlib>
#include <string>

#include "../source/AppSettings.h"
#include "../source/Processor.h"
#include "../source/modern/ModernEditor.h"
#include "../source/modern/NameScanner.h"
#include "../source/modern/TsLibrary.h"

namespace {
int failures = 0;
void check(bool ok, const juce::String& what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (!ok) ++failures;
}

void run(TsProcessor& p, int ms) {
    juce::AudioBuffer<float> buf(4, 480);
    juce::MidiBuffer midi;
    for (int i = 0; i < ms / 10; ++i) {
        buf.clear();
        p.processBlock(buf, midi);
        midi.clear();
        if (i % 3 == 0) p.tick();  // the processor's 30 Hz timer: the queued MIDI moves on (A145)
    }
}

juce::String rows(const ens::ts::PanelState& s) {
    return "|" + juce::String(ens::ts::rowText(s, 0)) + "|  |" + juce::String(ens::ts::rowText(s, 1)) + "|";
}

// the name under the display's underline
juce::String underlined(const ens::ts::PanelState& s) {
    for (int r = 0; r < 2; ++r)
        for (int c = 0; c < ens::ts::kPanelCols; ++c)
            if ((s.underline[r] >> c) & 1u) {
                int e = c;
                while (e < ens::ts::kPanelCols && ((s.underline[r] >> e) & 1u)) ++e;
                return juce::String(ens::ts::rowText(s, r).substr(static_cast<size_t>(c), static_cast<size_t>(e - c))).trim();
            }
    return {};
}

void checkSysExPageRecognition() {
    check(tsm::sysExModeFromDisplay("MIDI:SYSEX OLD") == tsm::SysExMode::Old,
          "recognises the panel label MIDI:SYSEX OLD");
    check(tsm::sysExModeFromDisplay("SYS-EX=OFF") == tsm::SysExMode::Off,
          "recognises SYS-EX=OFF");
    check(tsm::sysExModeFromDisplay("SYS-EX=ON") == tsm::SysExMode::On,
          "recognises SYS-EX=ON");
    check(tsm::sysExModeFromDisplay("MIDI:SYSEX OLD DEVICE-ID=01 SEND-PARAMS=ON") == tsm::SysExMode::Old,
          "does not confuse SEND-PARAMS=ON with the SYS-EX value");
    check(tsm::sysExModeFromDisplay("BASE-CHAN=01 MODE=POLY") == tsm::SysExMode::Unknown,
          "does not mistake another MIDI Control page for SYS-EX");
    check(tsm::sysExAdjustmentButton(tsm::SysExMode::Off) == ens::ts::Button::Up,
          "steps from SYS-EX OFF up to ON");
    check(tsm::sysExAdjustmentButton(tsm::SysExMode::Old) == ens::ts::Button::Down,
          "steps from SYS-EX OLD down to ON");
}

void checkPatchFileRoundTrips() {
    tsm::FilePatch program;
    program.kind = tsm::PatchKind::Program;
    program.data.assign(tsm::kProgDec, 0);
    program.data[0] = 0x67;  // non-zero high nibble, still a valid 7-bit program parameter
    program.data[tsm::kNameOff] = 'T';
    program.data[tsm::kNameOff + 1] = 'E';
    program.data[tsm::kNameOff + 2] = 'S';
    program.data[tsm::kNameOff + 3] = 'T';
    const auto programBytes = tsm::singleDump(program, 0);
    check(programBytes.size() == size_t(tsm::kSingleDumpHeader + tsm::kProgRaw + 1) &&
              programBytes[5] == uint8_t(tsm::DumpType::ProgramSingle) &&
              programBytes[tsm::kSingleDumpHeader] == 0x06 && programBytes[tsm::kSingleDumpHeader + 1] == 0x07,
          "single program uses the six-byte TS header and preserves its first data nibble");
    const auto programRead = tsm::readSysex(programBytes);
    check(programRead.size() == 1 && programRead[0].type == tsm::DumpType::ProgramSingle &&
              programRead[0].patches.size() == 1 && programRead[0].patches[0].data == program.data,
          "single program dump round-trips a non-zero first byte exactly");

    tsm::FilePatch preset;
    preset.kind = tsm::PatchKind::Preset;
    preset.data.assign(tsm::kPresetDec, 0);
    preset.data[0] = 0xB6;  // real preset track data can have any high nibble here
    preset.data[tsm::kPresetNameOff] = 'P';
    preset.data[tsm::kPresetNameOff + 1] = 'S';
    preset.data[tsm::kPresetNameOff + 2] = 'T';
    const auto presetBytes = tsm::singleDump(preset, 0);
    check(presetBytes.size() == size_t(tsm::kSingleDumpHeader + tsm::kPresetRaw + 1) &&
              presetBytes[5] == uint8_t(tsm::DumpType::PresetSingle) &&
              presetBytes[tsm::kSingleDumpHeader] == 0x0B && presetBytes[tsm::kSingleDumpHeader + 1] == 0x06,
          "single preset uses the six-byte TS header and preserves its first data nibble");
    const auto presetRead = tsm::readSysex(presetBytes);
    check(presetRead.size() == 1 && presetRead[0].type == tsm::DumpType::PresetSingle &&
              presetRead[0].patches.size() == 1 && presetRead[0].patches[0].data == preset.data,
          "single preset type 05 round-trips a non-zero first byte exactly");

    const auto programBankBytes = tsm::bankDump(std::vector<tsm::FilePatch>{program}, tsm::PatchKind::Program, 0);
    const auto programBankRead = tsm::readSysex(programBankBytes);
    check(programBankRead.size() == 1 && programBankRead[0].type == tsm::DumpType::ProgramBank &&
              programBankRead[0].arg == 0 && programBankRead[0].patches.size() == tsm::kBankSlots &&
              programBankRead[0].patches[0].data == program.data,
          "program BankSet type 04 retains its BankSet byte and complete records");

    const auto presetBankBytes = tsm::bankDump(std::vector<tsm::FilePatch>{preset}, tsm::PatchKind::Preset, 0);
    const auto presetBankRead = tsm::readSysex(presetBankBytes);
    check(presetBankRead.size() == 1 && presetBankRead[0].type == tsm::DumpType::PresetBank &&
              presetBankRead[0].arg == 0 && presetBankRead[0].patches.size() == tsm::kBankSlots &&
              presetBankRead[0].patches[0].data == preset.data,
          "preset BankSet type 06 retains its BankSet byte and complete records");
}

void write(juce::Component& c, const juce::File& file) {
    const auto img = c.createComponentSnapshot(c.getLocalBounds(), true, 1.5f);
    file.deleteFile();
    juce::FileOutputStream out(file);
    juce::PNGImageFormat().writeImageToStream(img, out);
    std::printf("wrote %s\n", file.getFullPathName().toRawUTF8());
}
}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--patch-check") {
        checkPatchFileRoundTrips();
        checkSysExPageRecognition();
        std::printf("%s: %d failure%s\n", failures == 0 ? "PASS" : "FAIL",
                    failures, failures == 1 ? "" : "s");
        return failures == 0 ? 0 : 1;
    }
    checkPatchFileRoundTrips();
    checkSysExPageRecognition();
    if (argc < 2) {
        std::printf("usage: TSRebornModern_Check <ROM folder> [output folder]\n");
        return 2;
    }
    const juce::File romDir = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]);
    const juce::File out = argc > 2 ? juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]) : juce::File();
    const auto settings = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("tsm-check");
    settings.deleteRecursively();
    settings.createDirectory();
#if JUCE_WINDOWS
    _putenv_s("TSR_SETTINGS_DIR", settings.getFullPathName().toRawUTF8());
#else
    setenv("TSR_SETTINGS_DIR", settings.getFullPathName().toRawUTF8(), 1);
#endif
    AppSettings().setRomFolder(romDir);
    juce::ScopedJuceInitialiser_GUI gui;

    TsProcessor p(MemoryMode::Project);
    check(p.engine() != nullptr, "the machine starts from the ROM folder");
    if (p.engine() == nullptr) return 1;
    p.prepareToPlay(48000, 480);
    run(p, 5400);
    check(p.engine()->snapshot().booted, "it boots: " + rows(p.engine()->snapshot().panel));

    // 1. the name reader, on a machine of its own, everything
    tsm::NameScanner::Request req;
    req.romFolder = romDir;
    req.model = ens::ts::Model::Ts10;
    req.ram = p.copyRam();
    req.everything = true;
    tsm::NameScanner scanner(std::move(req));
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    scanner.run();  // here, on this thread
    const double secs = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
    const auto pages = scanner.takePages();
    check(scanner.error().isEmpty(), "the reader reports no error" +
                                         (scanner.error().isNotEmpty() ? ": " + scanner.error() : juce::String()));
    check(pages.size() == 100, juce::String(static_cast<int>(pages.size())) + " of 100 bank pages read in " +
                                   juce::String(secs, 1) + " s");
    tsm::Library lib;
    for (const auto& pg : pages) lib.setNames(pg.kind, pg.bankSet, pg.bank, pg.names);
    int empty = 0;
    for (const auto& e : lib.entries())
        if (e.name.isEmpty()) ++empty;
    check(empty == 0, juce::String(lib.namedCount()) + " names, " + juce::String(empty) + " empty");
    if (out != juce::File()) {
        out.createDirectory();
        juce::String text;
        for (const auto& e : lib.entries())
            text << (e.kind == tsm::Kind::Preset ? "preset " : "sound  ") << e.location() << "  " << e.name << "  ["
                 << e.category << "]\n";
        out.getChildFile("names.txt").replaceWithText(text);
    }

    // 2. selections through MIDI in, as the editor sends them
    struct Case {
        tsm::Kind kind;
        int bs, bank, slot;
    };
    const Case cases[] = {{tsm::Kind::Sound, 2, 3, 4}, {tsm::Kind::Sound, 4, 9, 5}, {tsm::Kind::Sound, 1, 7, 0},
                          {tsm::Kind::Sound, 3, 0, 2}, {tsm::Kind::Preset, 2, 2, 1}, {tsm::Kind::Preset, 0, 5, 3},
                          {tsm::Kind::Sound, 0, 0, 0}};
    for (const auto& c : cases) {
        const int i = lib.indexOf(c.kind, c.bs, c.bank, c.slot);
        const auto& e = lib.entries()[static_cast<size_t>(i)];
        const auto ch = p.engine()->snapshot().selectLen > 0 ? (p.engine()->snapshot().select[0] & 0x0F) : 0;
        p.receiveLongMidi(tsm::Library::selectBytes(e, ch));
        run(p, 500);
        const auto snap = p.engine()->snapshot();
        const int got = lib.indexForSnapshot(snap);
        check(got == i, juce::String(e.kind == tsm::Kind::Preset ? "preset " : "sound ") + e.location() + " " + e.name +
                            ": the TS reports " +
                            (got >= 0 ? lib.entries()[static_cast<size_t>(got)].location() : juce::String("nothing")) +
                            "   " + rows(snap.panel));
        tsm::Kind k{};
        int bs = 0, b = 0;
        std::array<juce::String, tsm::kSlots> names;
        const bool page = tsm::readBankPage(snap.panel, k, bs, b, names);
        // 3. the live page's names are the reader's
        if (page) {
            bool same = true;
            for (int s = 0; s < tsm::kSlots; ++s)
                same = same && names[static_cast<size_t>(s)] ==
                                   lib.entries()[static_cast<size_t>(lib.indexOf(k, bs, b, s))].name;
            check(same, "  the live bank page " + tsm::bankSetName(bs) + "-" + juce::String(b) + " has the reader's names");
            check(underlined(snap.panel) == e.name, "  the display underlines " + underlined(snap.panel));
        } else {
            std::printf("      (the display shows another page)\n");
        }
    }

    // 4. the play page's shortcuts: the BankSet direct dial a step a tick (ModernEditor::dialBankSet), then a tile,
    //    which is the soft button above or below its name
    {
        const auto post = [&p](ens::ts::Button b, bool down) {
            p.engine()->post({ens::app::Event::Kind::Button, static_cast<uint8_t>(b), down, 0});
            run(p, 40);  // about one editor timer tick
        };
        const std::pair<int, const char*> dials[] = {{3, "R3-"}, {1, "U1-"}, {4, "R4-"}, {0, "U0-"}};
        static const ens::ts::Button banks[10] = {ens::ts::Button::Bank0, ens::ts::Button::Bank1, ens::ts::Button::Bank2,
                                                  ens::ts::Button::Bank3, ens::ts::Button::Bank4, ens::ts::Button::Bank5,
                                                  ens::ts::Button::Bank6, ens::ts::Button::Bank7, ens::ts::Button::Bank8,
                                                  ens::ts::Button::Bank9};
        for (const auto& [bank, prefix] : dials) {
            post(ens::ts::Button::BankSet, true);
            post(banks[bank], true);
            post(banks[bank], false);
            post(ens::ts::Button::BankSet, false);
            run(p, 300);
            const auto snap = p.engine()->snapshot();
            check(ens::ts::rowText(snap.panel, 0).rfind(prefix, 0) == 0,
                  juce::String("direct dial to ") + prefix + "   " + rows(snap.panel));
        }
        // Bank 6 of U0, then the tile in row 1, column 2: Soft 5
        post(ens::ts::Button::Bank6, true);
        post(ens::ts::Button::Bank6, false);
        run(p, 300);
        post(ens::ts::Button::Soft5, true);
        post(ens::ts::Button::Soft5, false);
        run(p, 400);
        const auto snap = p.engine()->snapshot();
        const int want = lib.indexOf(tsm::Kind::Sound, 0, 6, 4);
        check(lib.indexForSnapshot(snap) == want, "the tile for U0-6 sound 5 selects " +
                                                      lib.entries()[static_cast<size_t>(want)].name + "   " + rows(snap.panel));
    }

    // 5. the editor itself, live: its timer follows the TS, reads the names on its own once the TS has booted,
    //    loads from the library, steps with the arrows and dials a BankSet
    {
        const auto libFile = settings.getChildFile("modern-library-ts10.json");
        libFile.deleteFile();  // a first start: nothing read yet
        TsProcessor q(MemoryMode::Project);
        q.prepareToPlay(48000, 480);
        auto ed = std::make_unique<tsm::ModernEditor>(q);
        ed->setSize(1200, 760);
        const auto live = [&q](int ms) {  // the audio and the message thread, interleaved
            for (int t = 0; t < ms; t += 30) {
                run(q, 30);
                juce::MessageManager::getInstance()->runDispatchLoopUntil(3);
            }
        };
        live(5600);
        check(q.engine()->snapshot().booted, "live: the TS boots under the editor");
        bool busy = true;
        for (int t = 0; t < 40000 && busy; t += 300) {
            live(300);
            ed->scanStatus(busy);
        }
        live(600);
        check(ed->library().namedCount() == 600,
              "live: the editor read the names by itself: " + juce::String(ed->library().namedCount()) + " of 600");
        const int target = ed->library().indexOf(tsm::Kind::Sound, 4, 2, 1);
        ed->load(target);
        live(600);
        check(ed->current() == target && ed->library().indexForSnapshot(q.engine()->snapshot()) == target,
              "live: the library loads " + ed->library().entries()[static_cast<size_t>(target)].name + "   " +
                  rows(q.engine()->snapshot().panel));
        ed->stepSound(1);
        live(600);
        const int next = ed->library().indexOf(tsm::Kind::Sound, 4, 2, 2);
        check(ed->current() == next && ed->library().indexForSnapshot(q.engine()->snapshot()) == next,
              "live: the right arrow steps to " + ed->library().entries()[static_cast<size_t>(next)].name);
        ed->dialBankSet(1);
        live(800);
        check(ens::ts::rowText(q.engine()->snapshot().panel, 0).rfind("U1-", 0) == 0,
              "live: the BankSet button dials U1   " + rows(q.engine()->snapshot().panel));
        ed->showPage(tsm::ModernEditor::Page::Patches);
        live(300);
        if (out != juce::File()) write(*ed, out.getChildFile("ts-modern-live-patches.png"));
        ed.reset();
        check(libFile.existsAsFile(), "live: the library is saved beside the settings");
    }

    if (out != juce::File()) {
        // the editor painted from the running TS, its library filled with what was read
        lib.save();
        {
            auto file = settings.getChildFile("modern-library-ts10.json");
            tsm::Library l2;
            l2.load(file);
            for (const auto& pg : pages) l2.setNames(pg.kind, pg.bankSet, pg.bank, pg.names);
            for (const auto& c : cases) l2.touchRecent(l2.indexOf(c.kind, c.bs, c.bank, c.slot));
            l2.setFavourite(l2.indexOf(tsm::Kind::Sound, 2, 3, 4), true);
            l2.save();
        }
        // land on R2-3 sound 5 for the picture
        tsm::Library l3;
        l3.load(settings.getChildFile("modern-library-ts10.json"));
        p.receiveLongMidi(tsm::Library::selectBytes(l3.entries()[static_cast<size_t>(l3.indexOf(tsm::Kind::Sound, 2, 3, 4))], 0));
        run(p, 500);
        auto ed = std::make_unique<tsm::ModernEditor>(p);
        ed->setSize(1200, 760);
        ed->preview(p.engine()->snapshot());
        write(*ed, out.getChildFile("ts-modern-play.png"));
        ed->showLibrary(true);
        write(*ed, out.getChildFile("ts-modern-patches.png"));
        ed.reset();
    }
    std::printf("%s: %d failure%s\n", failures == 0 ? "PASS" : "FAIL", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
