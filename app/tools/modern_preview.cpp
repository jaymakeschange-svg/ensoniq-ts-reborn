// TS Reborn Modern: paints the modern editor to PNG files with sample data, without ROMs or an audio device, so the
// look can be checked on any machine. Usage: TSRebornModern_Preview <output folder>
// The display text of the play screen is the TS-10's boot screen as docs/ts-hardware-interface.md records it; every
// other name is sample text, not the TS's own.
#include <juce_audio_utils/juce_audio_utils.h>

#include <cstdlib>

#include "../source/Processor.h"
#include "../source/modern/ModernEditor.h"

namespace {

void row(ens::ts::PanelState& p, int r, const char* text) {
    std::memset(p.text[r], ' ', ens::ts::kPanelCols);
    for (int c = 0; c < ens::ts::kPanelCols && text[c] != 0; ++c) p.text[r][c] = text[c];
}

void write(juce::Component& c, const juce::File& file, float scale) {
    const auto img = c.createComponentSnapshot(c.getLocalBounds(), true, scale);
    file.deleteFile();
    juce::FileOutputStream out(file);
    juce::PNGImageFormat().writeImageToStream(img, out);
    std::printf("wrote %s (%d x %d)\n", file.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

// Sample names for the library's pages (not the TS's own, apart from U0-0's six, which the repo's docs record).
void fillSampleLibrary(const juce::File& file) {
    tsm::Library lib;
    lib.load(file);
    using A = std::array<juce::String, tsm::kSlots>;
    const std::vector<std::pair<int, A>> soundBanks = {
        {0, {"BABY-GRAND", "FULL-BODY", "BRITE-PNO", "STEREO-PNO", "WARM-GRAND", "ALL-PURPOSE"}},
        {1, {"TINE-EPNO", "SOFT-RHODES", "DX-KEYS", "WURLI-BARK", "CLAV-FUNK", "HARPSICHRD"}},
        {2, {"ROTO-ORGAN", "B3-PERC", "CHURCH-ORG", "FULL-DRAWBR", "JAZZ-ORGAN", "PIPE-ORGAN"}},
        {3, {"STRING-SECT", "SLOW-STRNGS", "PIZZICATO", "CELLO-SOLO", "ORCH-HIT", "HARP-GLISS"}},
        {4, {"BRASS-SECTN", "SOFT-HORNS", "TRUMPET-1", "TENOR-SAX", "FLUTE-AIR", "PAN-PIPES"}},
        {5, {"WARM-PAD", "GLASS-PAD", "WOW-SWEEP", "BEST-PAD", "DREAM-AIR", "SPACE-CHOIR"}},
        {6, {"SYNTH-BASS", "FRETLESS", "SLAP-BASS", "PICK-BASS", "SUB-BASS", "ACOUSTIC-BS"}},
        {7, {"NYLON-GTR", "STEEL-GTR", "JAZZ-GTR", "MUTED-GTR", "12-STRING", "DIST-GTR"}},
        {8, {"VOX-AAH", "CHOIR-OOH", "MARIMBA", "VIBES", "TUBULR-BELL", "KALIMBA"}},
        {9, {"DRUM-KIT", "PERC-KIT", "GENESIS", "REMEMBER-ME", "SQUARE-LEAD", "SAW-LEAD"}},
    };
    for (int bs = 0; bs < tsm::kBankSets; ++bs)
        for (const auto& [bank, names] : soundBanks) {
            A n = names;
            if (bs > 0)  // the other BankSets get the same families under other names
                for (auto& s : n) s = s.substring(0, 8) + "-" + juce::String(bs);
            lib.setNames(tsm::Kind::Sound, bs, bank, n);
        }
    const std::vector<std::pair<int, A>> presetBanks = {
        {0, {"PNO/STRINGS", "SPLIT-BASS", "LAYER-PADS", "ORGAN+LESLI", "BRASS/SAX", "BIG-STACK"}},
        {1, {"EP/VIBES", "BASS/PIANO", "WIND-ENSMBL", "SWEEP-STACK", "GTR/STRINGS", "FULL-BAND"}},
    };
    for (int bs = 0; bs < 2; ++bs)
        for (const auto& [bank, names] : presetBanks) lib.setNames(tsm::Kind::Preset, bs, bank, names);
    for (const auto& [bs, b, s] : std::vector<std::tuple<int, int, int>>{{0, 0, 0}, {0, 5, 3}, {0, 3, 0}, {0, 2, 0}})
        lib.setFavourite(lib.indexOf(tsm::Kind::Sound, bs, b, s), true);
    for (const auto& [bs, b, s] : std::vector<std::tuple<int, int, int>>{
             {0, 6, 0}, {0, 2, 0}, {0, 5, 3}, {0, 1, 0}, {0, 3, 1}, {0, 0, 4}, {0, 0, 0}})
        lib.touchRecent(lib.indexOf(tsm::Kind::Sound, bs, b, s));
    lib.save();
}

}  // namespace

int main(int argc, char** argv) {
    const juce::File out(argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile(argv[1])
                                  : juce::File::getCurrentWorkingDirectory());
    out.createDirectory();
    // Settings and the library in a scratch folder, never the user's (AppSettings::folder).
    const auto settings = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("tsm-preview");
    settings.deleteRecursively();
    settings.createDirectory();
#if JUCE_WINDOWS
    _putenv_s("TSR_SETTINGS_DIR", settings.getFullPathName().toRawUTF8());
#else
    setenv("TSR_SETTINGS_DIR", settings.getFullPathName().toRawUTF8(), 1);
#endif
    fillSampleLibrary(settings.getChildFile("modern-library-ts10.json"));

    juce::ScopedJuceInitialiser_GUI gui;
    TsProcessor proc(MemoryMode::Project);
    auto ed = std::make_unique<tsm::ModernEditor>(proc);
    ed->setSize(1200, 760);

    ens::app::Snapshot s{};
    s.booted = true;
    s.program = 0;
    // The boot's play screen (docs/ts-hardware-interface.md, "Display and LEDs"), BABY-GRAND selected.
    row(s.panel, 0, "U0-0 BABY-GRAND   FULL-BODY   BRITE-PNO ");
    row(s.panel, 1, "     STEREO-PNO  WARM-GRAND  ALL-PURPOSE");
    for (int c = 5; c < 15; ++c) s.panel.underline[0] |= uint64_t{1} << c;
    s.panel.leds = (1u << 0) | (1u << 9);  // Bank 0, Sounds
    ed->preview(s);
    write(*ed, out.getChildFile("ts-modern-play.png"), 1.5f);

    ed->showLibrary(true);
    write(*ed, out.getChildFile("ts-modern-library.png"), 1.5f);

    ed->showLibrary(false);
    ed.reset();
    return 0;
}
