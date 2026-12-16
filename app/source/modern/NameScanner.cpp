#include "NameScanner.h"

#include "../RomFolder.h"

namespace tsm {

namespace {
constexpr double kRate = 48000.0;
constexpr int kBlock = 1024;  // 21 ms of output a call
constexpr ens::ts::Button kBank[kBanks] = {ens::ts::Button::Bank0, ens::ts::Button::Bank1, ens::ts::Button::Bank2,
                                           ens::ts::Button::Bank3, ens::ts::Button::Bank4, ens::ts::Button::Bank5,
                                           ens::ts::Button::Bank6, ens::ts::Button::Bank7, ens::ts::Button::Bank8,
                                           ens::ts::Button::Bank9};
}  // namespace

NameScanner::NameScanner(Request r)
    : juce::Thread("TS name scan"), req_(std::move(r)), scratch_(static_cast<size_t>(kBlock) * 4) {}

NameScanner::~NameScanner() { stopThread(5000); }

std::vector<ScanPage> NameScanner::takePages() {
    const std::lock_guard<std::mutex> lock(mu_);
    std::vector<ScanPage> out;
    out.swap(pages_);
    return out;
}

juce::String NameScanner::error() const {
    const std::lock_guard<std::mutex> lock(mu_);
    return error_;
}

juce::String NameScanner::romStamp() const {
    const std::lock_guard<std::mutex> lock(mu_);
    return stamp_;
}

// FNV-1a over the six files, with their sizes: another OS version or another dump gives another stamp.
juce::String NameScanner::stamp(const ens::ts::RomSet& r) {
    uint64_t h = 1469598103934665603ull;
    const auto eat = [&h](uint8_t b) {
        h ^= b;
        h *= 1099511628211ull;
    };
    for (const auto* v : {&r.osHigh, &r.osLow, &r.u41, &r.u43, &r.u45, &r.u46}) {
        for (int i = 0; i < 4; ++i) eat(static_cast<uint8_t>(v->size() >> (8 * i)));
        for (const auto b : *v) eat(b);
    }
    return juce::String::toHexString(static_cast<juce::int64>(h));
}

bool NameScanner::render(ens::app::Engine& e, double ms) {
    int frames = static_cast<int>(ms * kRate / 1000.0);
    float* l = scratch_.data();
    float* r = l + kBlock;
    float* al = r + kBlock;
    float* ar = al + kBlock;
    while (frames > 0) {
        if (threadShouldExit()) return false;
        const int n = std::min(frames, kBlock);
        e.render(l, r, al, ar, n);
        frames -= n;
    }
    return true;
}

bool NameScanner::press(ens::app::Engine& e, ens::ts::Button b, bool down, double afterMs) {
    const ens::app::Event ev{ens::app::Event::Kind::Button, static_cast<uint8_t>(b), down, 0};
    for (int tries = 0; !e.post(ev); ++tries) {  // A102: a full queue empties as the machine runs
        if (tries > 50 || !render(e, 10)) return false;
    }
    return render(e, afterMs);
}

bool NameScanner::waitForPage(ens::app::Engine& e, Kind kind, int bankSet, int bank, ScanPage& page, double maxMs) {
    for (double t = 0; t < maxMs; t += 20) {
        Kind k{};
        int bs = -1, b = -1;
        std::array<juce::String, kSlots> names;
        if (readBankPage(e.snapshot().panel, k, bs, b, names) && k == kind && bs == bankSet && b == bank) {
            // The OS writes a page a byte a millisecond: wait until two reads 40 ms apart agree.
            if (!render(e, 40)) return false;
            std::array<juce::String, kSlots> again;
            if (readBankPage(e.snapshot().panel, k, bs, b, again) && again == names) {
                page = {kind, bankSet, bank, names};
                return true;
            }
            continue;
        }
        if (!render(e, 20)) return false;
    }
    return false;
}

void NameScanner::run() {
    const auto fail = [this](const juce::String& why) {
        const std::lock_guard<std::mutex> lock(mu_);
        error_ = why;
    };
    ens::ts::RomSet roms;
    checkRomFolder(req_.romFolder, req_.model, &roms);
    if (roms.osHigh.empty() || roms.u41.empty()) {
        fail("The ROMs are not in the ROM folder, so the names cannot be read.");
        finished_ = true;
        return;
    }
    const auto st = stamp(roms);
    {
        const std::lock_guard<std::mutex> lock(mu_);
        stamp_ = st;
    }
    // Which BankSets: the ROM ones when the library has none for these ROMs (or all are asked for), the User RAM ones
    // when asked; sounds first, then presets.
    std::vector<ScanJob> jobs;
    const bool rom = req_.everything || !req_.romComplete || st != req_.knownStamp;
    for (int k = 0; k < 2; ++k)
        for (int bs = 0; bs < kBankSets; ++bs)
            if (bs < 2 ? (req_.user || req_.everything) : rom)
                jobs.push_back({k == 0 ? Kind::Sound : Kind::Preset, bs});
    total_ = static_cast<int>(jobs.size()) * kBanks;
    if (jobs.empty()) {
        finished_ = true;
        return;
    }
    std::string err;
    // As the processor's (Processor.cpp, restart): the SCSI board, 8 MB of sample RAM and the SQX-70, so the memory
    // image is read the same way.
    auto e = ens::app::Engine::create(roms, err, true, true, req_.model, true);
    if (!e) {
        fail("The name scan could not start the machine: " + juce::String(err));
        finished_ = true;
        return;
    }
    e->prepare(kRate, kBlock);
    e->setAnswerAutoLoad(true);  // A124: *NO* to the power-on auto-load question; no sampled sound is needed
    if (!req_.ram.empty() && !e->loadRam(req_.ram, err)) {
        fail("The name scan could not load the memory: " + juce::String(err));
        finished_ = true;
        return;
    }
    for (double t = 0; !e->snapshot().booted; t += 100) {
        if (t > 30000 || !render(*e, 100)) {
            if (!threadShouldExit()) fail("The name scan's machine did not finish booting.");
            finished_ = true;
            return;
        }
    }
    if (!render(*e, 300)) {
        finished_ = true;
        return;
    }

    int failures = 0;
    for (const auto& job : jobs) {
        // Sounds or Presets mode, then the BankSet by direct dial: BankSet held, its Bank button pressed.
        const auto mode = job.kind == Kind::Preset ? ens::ts::Button::Presets : ens::ts::Button::Sounds;
        if (!press(*e, mode, true, 60) || !press(*e, mode, false, 150)) break;
        if (!press(*e, ens::ts::Button::BankSet, true, 60) || !press(*e, kBank[job.bankSet], true, 60) ||
            !press(*e, kBank[job.bankSet], false, 60) || !press(*e, ens::ts::Button::BankSet, false, 200))
            break;
        for (int b = 0; b < kBanks; ++b) {
            if (!press(*e, kBank[b], true, 50) || !press(*e, kBank[b], false, 50)) break;
            ScanPage page;
            if (waitForPage(*e, job.kind, job.bankSet, b, page, 1500)) {
                const std::lock_guard<std::mutex> lock(mu_);
                pages_.push_back(page);
            } else if (!threadShouldExit()) {
                ++failures;
            }
            ++done_;
        }
        if (threadShouldExit()) break;
    }
    if (failures > 0 && !threadShouldExit())
        fail(juce::String(failures) + " bank page" + (failures == 1 ? "" : "s") + " could not be read.");
    finished_ = true;
}

}  // namespace tsm
