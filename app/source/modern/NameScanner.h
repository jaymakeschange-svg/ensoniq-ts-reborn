#pragma once
// TS Reborn Modern: reads the names of the TS's programs and presets the way a player would, on a second machine
// that nobody hears. It boots from the same ROMs and a copy of the running memory, then for each BankSet asked for
// it dials the BankSet (held with its Bank button, the manual's direct dial) and steps through Bank 0-9, reading
// each bank page from the display (TsLibrary's readBankPage). The machine the player hears is never touched. The
// pages come back through a queue the editor empties on its timer.
#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <mutex>
#include <vector>

#include "TsLibrary.h"
#include "app/engine.h"
#include "ts/roms.h"

namespace tsm {

struct ScanJob {
    Kind kind;
    int bankSet;  // 0-4
};

struct ScanPage {
    Kind kind;
    int bankSet, bank;
    std::array<juce::String, kSlots> names;
};

class NameScanner : public juce::Thread {
public:
    struct Request {
        juce::File romFolder;      // the processor's (TsProcessor::romFolder)
        ens::ts::Model model;
        std::vector<uint8_t> ram;  // the running machine's memory (TsProcessor::copyRam); empty: a cold start
        juce::String knownStamp;   // the ROM set the library's ROM names come from
        bool romComplete = false;  // the library has every ROM page
        bool user = true;          // read the User RAM BankSets U0 and U1
        bool everything = false;   // read the ROM BankSets even when the library has them
    };
    explicit NameScanner(Request r);
    ~NameScanner() override;

    // Message thread: the pages read since the last call.
    std::vector<ScanPage> takePages();
    bool finished() const { return finished_.load(); }
    juce::String error() const;
    juce::String romStamp() const;  // set once the ROMs are read; empty before
    int pagesDone() const { return done_.load(); }
    int pagesTotal() const { return total_.load(); }

    static juce::String stamp(const ens::ts::RomSet& roms);  // the ROM set's hash, for the library

    void run() override;

private:
    bool render(ens::app::Engine& e, double ms);  // false when the thread is asked to stop
    bool press(ens::app::Engine& e, ens::ts::Button b, bool down, double afterMs);
    bool waitForPage(ens::app::Engine& e, Kind kind, int bankSet, int bank, ScanPage& page, double maxMs);

    const Request req_;
    std::vector<float> scratch_;
    mutable std::mutex mu_;
    std::vector<ScanPage> pages_;
    juce::String error_, stamp_;
    std::atomic<bool> finished_{false};
    std::atomic<int> done_{0}, total_{0};
};

}  // namespace tsm
