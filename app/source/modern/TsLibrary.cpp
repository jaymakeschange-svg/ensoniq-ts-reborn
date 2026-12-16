#include "TsLibrary.h"

#include <algorithm>
#include <map>
#include <utility>

namespace tsm {

juce::String bankSetName(int bs) {
    static const char* const names[kBankSets] = {"U0", "U1", "R2", "R3", "R4"};
    return bs >= 0 && bs < kBankSets ? names[bs] : juce::String("S") + juce::String(bs);
}

juce::String Entry::key() const {
    return juce::String(kind == Kind::Preset ? "P-" : "S-") + bankSetName(bankSet) + "-" + juce::String(bank) + "-" +
           juce::String(slot);
}

juce::String Entry::location() const {
    return bankSetName(bankSet) + "-" + juce::String(bank) + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) +
           juce::String(slot + 1);
}

juce::String Entry::displayName() const { return name.isNotEmpty() ? name : location(); }

const juce::StringArray& categories() {
    static const juce::StringArray c{"Piano",  "Keys",  "Organ",  "Strings", "Brass & Wind", "Choir & Vox",
                                     "Guitar", "Bass",  "Bells",  "Pad",     "Lead",         "Synth",
                                     "Drums",  "FX",    "Split & Layer"};
    return c;
}

// Keywords by category, in the order they are tried: a name takes the first category with a word that starts with
// one of its keywords ("STR" takes STRINGS and STRNGS). Specific instruments come before the broad families, so
// SYNTH-BASS is a bass and WARM-GRAND a piano.
juce::String keywordCategory(const juce::String& rawName) {
    struct Rule {
        const char* category;
        std::initializer_list<const char*> words;
    };
    static const Rule rules[] = {
        {"Drums", {"DRUM", "DRMS", "KIT", "PERC", "TOM", "SNARE", "SNR", "KICK", "HAT", "HIHAT", "CYMB", "RIDE",
                   "CONGA", "BONGO", "TIMP", "TABLA", "SHAKER", "TAMB", "CLAP"}},
        {"Bass", {"BASS", "BS", "FRETLS", "FRETLESS", "SLAP", "SUBBASS", "UPRBASS", "ACBASS"}},
        {"Organ", {"ORG", "ORGAN", "B3", "HAMMOND", "PIPE", "DRAWBAR", "ROTO", "LESLIE", "CHURCH", "COMBO",
                   "FARFISA", "CHAPEL"}},
        {"Keys", {"EPNO", "E-PNO", "EPIANO", "E-PIANO", "RHODES", "RHODE", "ROADS", "TINE", "WURLI", "CLAV", "HARPSI",
                  "HRPSI", "HARPSCH", "CELESTE", "CELESTA", "DX", "FMPNO", "FM-PNO", "KEYS", "SUITCASE", "STAGE",
                  "ELECPNO", "ELEC"}},
        {"Piano", {"PNO", "PIANO", "GRAND", "UPRIGHT", "HONKY", "BABY-GR", "CONCERT", "STEINWAY"}},
        {"Guitar", {"GTR", "GUITAR", "GUIT", "NYLON", "STEEL", "12STR", "12-STR", "JAZZG", "DIST", "STRAT",
                    "BANJO", "SITAR", "KOTO", "MANDO", "UKE", "FUNKG", "CRUNCH", "OVERDRV", "SHAMI", "BIWA", "DULCIMER",
                    "HMRDULCIMER"}},
        {"Strings", {"STR", "STRING", "VIOLIN", "VIOLA", "CELLO", "ORCH", "PIZZ", "ENSEMB", "SECTION", "HARP",
                     "FIDDLE", "SYMPH", "ARCO", "TREMOLO", "QUARTET", "VLN", "VLA", "VCL"}},
        {"Brass & Wind", {"BRASS", "BRS", "HORN", "HRN", "TRUMP", "TRPT", "TRMB", "TROMB", "TBONE", "BONE", "TUBA", "SAX",
                          "FLUTE",
                          "FLT", "CLARI", "CLAR", "OBOE", "BASSOON", "WIND", "WOODWIND", "PANFL", "PAN-FL",
                          "PANPIPE", "WHISTLE", "OCARINA", "BAGPIPE", "HARMONICA", "RECORDER", "SHAKU", "PICC",
                          "BRASSY", "FANFARE"}},
        {"Choir & Vox", {"CHOIR", "VOX", "VOICE", "VOCAL", "AAH", "OOH", "AHH", "OHH", "SING", "CHANT", "HUMAN",
                         "CHORALE", "VOX-"}},
        {"Bells", {"BELL", "MALLET", "MARIMBA", "MRMBA", "VIBE", "VIBES", "XYLO", "GLOCK", "CHIME", "KALIMBA",
                   "STEELDR", "MUSICBOX", "TINK", "GAMELAN", "CRYSTAL", "GLASS", "TUBULAR"}},
        {"Lead", {"LEAD", "LD", "SOLO", "SQUARE", "SQR", "SAWLEAD", "MONO", "WHISTL", "SCREAM", "SYNLD"}},
        {"Pad", {"PAD", "PADS", "SWEEP", "ATMOS", "SPACE", "AIR", "DREAM", "WASH", "HALO", "CLOUD", "SHIMMER",
                 "ETHER", "WARMTH", "HEAVEN", "ANGEL", "NEWAGE", "NEW-AGE", "MIST", "FOG", "AMBIEN", "DRIFT"}},
        {"FX", {"FX", "SFX", "NOISE", "HIT", "STORM", "RAIN", "WAVES", "ZAP", "LASER", "BIRD", "ALIEN", "SCIFI",
                "SCI-FI", "EFFECT", "DROP", "BOMB", "BUBBLE", "INDUST", "METAL", "TRAIN", "GHOST", "WOW", "WEIRD"}},
        {"Synth", {"SYN", "SYNTH", "POLY", "ANALOG", "ANLG", "DIGI", "BRITE", "BRIGHT", "PULSE", "SAW", "PWM",
                   "RESO", "SEQ", "ARP", "STAB", "PLUCK", "WAVE"}},
    };
    // Names a family rule would take for the wrong instrument.
    static const std::pair<const char*, const char*> exceptions[] = {
        {"BASSOON", "Brass & Wind"}, {"PANPIPE", "Brass & Wind"}, {"PANFL", "Brass & Wind"},
        {"ORCHHIT", "FX"},           {"ORCHESTRAHIT", "FX"},      {"STEELDRUM", "Bells"},
        {"STEELDR", "Bells"},        {"MUTETRUMP", "Brass & Wind"}, {"MUTETRPT", "Brass & Wind"},
        {"6STRING", "Guitar"},       {"12STRING", "Guitar"},      {"ORCHBRASS", "Brass & Wind"},
        {"WINDCHIME", "Bells"},      {"UPBEATKEYS", "Keys"}};
    const auto name = rawName.toUpperCase().trim();
    if (name.isEmpty()) return {};
    juce::StringArray words;
    words.addTokens(name, " -/_.+&", "");
    words.removeEmptyStrings();
    const auto whole = name.removeCharacters(" -_./");
    for (const auto& [k, c] : exceptions)
        if (whole.contains(k)) return c;
    for (const auto& r : rules) {
        for (const char* k : r.words) {
            const juce::String key(k);
            // Short keys only as word starts (BS, LD, DX, EPNO); long ones anywhere in the run-together name, so
            // BRITE-PNO is not an E-PNO and CLASSFLUTE is still a flute.
            if (key.length() >= 6 && whole.contains(key.removeCharacters("-"))) return r.category;
            for (const auto& w : words)
                if (w.startsWith(key)) return r.category;
        }
    }
    return {};
}

// A preset with no instrument in its name is most often a split or a layer; a sound, a synth.
juce::String guessCategory(const juce::String& name, Kind kind) {
    const auto c = keywordCategory(name);
    if (c.isNotEmpty() || name.trim().isEmpty()) return c;
    return kind == Kind::Preset ? "Split & Layer" : "Synth";
}

Library::Library() {
    entries_.reserve(2 * kPerKind);
    for (int k = 0; k < 2; ++k)
        for (int bs = 0; bs < kBankSets; ++bs)
            for (int b = 0; b < kBanks; ++b)
                for (int s = 0; s < kSlots; ++s) {
                    Entry e;
                    e.kind = k == 0 ? Kind::Sound : Kind::Preset;
                    e.bankSet = static_cast<uint8_t>(bs);
                    e.bank = static_cast<uint8_t>(b);
                    e.slot = static_cast<uint8_t>(s);
                    entries_.push_back(e);
                }
}

int Library::indexOf(Kind k, int bs, int b, int s) const {
    if (bs < 0 || bs >= kBankSets || b < 0 || b >= kBanks || s < 0 || s >= kSlots) return -1;
    return (k == Kind::Preset ? kPerKind : 0) + (bs * kBanks + b) * kSlots + s;
}

int Library::indexForSnapshot(const ens::app::Snapshot& snap) const {
    if (!snap.booted) return -1;
    int bankSet = 0, program = snap.program;
    // A105's bytes: "Bn 00 msb 20 lsb" once a bank select has been seen, then "Cn pp".
    uint8_t status = 0;
    for (int i = 0; i < snap.selectLen; ++i) {
        const uint8_t b = snap.select[static_cast<size_t>(i)];
        if (b & 0x80) {
            status = b;
            continue;
        }
        if ((status & 0xF0) == 0xB0 && b == 0x20 && i + 1 < snap.selectLen) {
            bankSet = snap.select[static_cast<size_t>(++i)];
        } else if ((status & 0xF0) == 0xB0) {
            ++i;  // the controller's value
        } else if ((status & 0xF0) == 0xC0) {
            program = b;
        }
    }
    if (program < 0 || bankSet >= kBankSets) return -1;
    if (program < 60) return indexOf(Kind::Sound, bankSet, program / kSlots, program % kSlots);
    if (program < 120) return indexOf(Kind::Preset, bankSet, (program - 60) / kSlots, (program - 60) % kSlots);
    return -1;
}

bool Library::setNames(Kind k, int bs, int b, const std::array<juce::String, kSlots>& names) {
    bool changed = false;
    for (int s = 0; s < kSlots; ++s) {
        const int i = indexOf(k, bs, b, s);
        if (i < 0) continue;
        auto& e = entries_[static_cast<size_t>(i)];
        if (e.name != names[static_cast<size_t>(s)]) {
            e.name = names[static_cast<size_t>(s)];
            changed = true;
        }
    }
    if (changed) {
        categorisePage(k, bs, b);
        dirty_ = true;
    }
    return changed;
}

// The factory banks group one family per bank: a name with no instrument word takes the family most of the
// page's other names have (three or more of the six), else the default.
void Library::categorisePage(Kind k, int bs, int b) {
    std::map<juce::String, int> votes;
    for (int s = 0; s < kSlots; ++s) {
        const int i = indexOf(k, bs, b, s);
        if (i < 0) continue;
        const auto c = keywordCategory(entries_[static_cast<size_t>(i)].name);
        if (c.isNotEmpty()) ++votes[c];
    }
    juce::String family;
    int most = 0;
    for (const auto& [c, n] : votes)
        if (n > most) most = n, family = c;
    for (int s = 0; s < kSlots; ++s) {
        const int i = indexOf(k, bs, b, s);
        if (i < 0) continue;
        auto& e = entries_[static_cast<size_t>(i)];
        if (e.userCategory) continue;
        const auto own = keywordCategory(e.name);
        e.category = own.isNotEmpty() ? own : (most >= 3 && e.name.isNotEmpty()) ? family : guessCategory(e.name, k);
    }
}

int Library::namedCount() const {
    return static_cast<int>(std::count_if(entries_.begin(), entries_.end(), [](const Entry& e) {
        return e.name.isNotEmpty();
    }));
}

bool Library::pageNamed(Kind k, int bs, int b) const {
    for (int s = 0; s < kSlots; ++s) {
        const int i = indexOf(k, bs, b, s);
        if (i >= 0 && entries_[static_cast<size_t>(i)].name.isNotEmpty()) return true;
    }
    return false;
}

void Library::setTag(int i, const juce::String& tag, bool on) {
    if (i < 0 || i >= size() || tag.trim().isEmpty()) return;
    auto& tags = entries_[static_cast<size_t>(i)].tags;
    if (on) {
        tags.addIfNotAlreadyThere(tag.trim());
        addTagName(tag);
    } else {
        tags.removeString(tag.trim());
    }
    dirty_ = true;
}

juce::StringArray Library::tagNames() const { return tagOrder_; }

void Library::addTagName(const juce::String& tag) {
    if (tag.trim().isNotEmpty() && !tagOrder_.contains(tag.trim())) {
        tagOrder_.add(tag.trim());
        dirty_ = true;
    }
}

void Library::setCategory(int i, const juce::String& c) {
    if (i < 0 || i >= size()) return;
    auto& e = entries_[static_cast<size_t>(i)];
    e.userCategory = c.isNotEmpty();
    e.category = c.isNotEmpty() ? c : guessCategory(e.name, e.kind);
    dirty_ = true;
}

void Library::touchRecent(int i) {
    if (i < 0 || i >= size()) return;
    recent_.erase(std::remove(recent_.begin(), recent_.end(), i), recent_.end());
    recent_.insert(recent_.begin(), i);
    if (recent_.size() > static_cast<size_t>(kRecent)) recent_.resize(kRecent);
    dirty_ = true;
}

void Library::setRomStamp(const juce::String& s) {
    if (s == romStamp_) return;
    // Another ROM set: its ROM names are unknown again (the User RAM ones stay; a rescan replaces them).
    for (auto& e : entries_)
        if (e.rom()) {
            e.name.clear();
            if (!e.userCategory) e.category.clear();
        }
    romStamp_ = s;
    dirty_ = true;
}

bool Library::romNamesComplete() const {
    if (romStamp_.isEmpty()) return false;
    for (int k = 0; k < 2; ++k)
        for (int bs = 2; bs < kBankSets; ++bs)
            for (int b = 0; b < kBanks; ++b)
                if (!pageNamed(k == 0 ? Kind::Sound : Kind::Preset, bs, b)) return false;
    return true;
}

std::vector<uint8_t> Library::selectBytes(const Entry& e, int ch) {
    const auto c = static_cast<uint8_t>(ch & 0x0F);
    return {static_cast<uint8_t>(0xB0 | c), 0x00, 0x00, static_cast<uint8_t>(0xB0 | c), 0x20, e.bankSet,
            static_cast<uint8_t>(0xC0 | c), static_cast<uint8_t>(e.program())};
}

void Library::load(const juce::File& file) {
    file_ = file;
    const auto json = juce::JSON::parse(file.loadFileAsString());
    auto* root = json.getDynamicObject();
    if (root == nullptr) return;
    romStamp_ = root->getProperty("romStamp").toString();
    userScanMs_ = static_cast<juce::int64>(root->getProperty("userScan"));
    std::map<juce::String, int> byKey;
    for (int i = 0; i < size(); ++i) byKey[entries_[static_cast<size_t>(i)].key()] = i;
    if (auto* list = root->getProperty("entries").getArray())
        for (const auto& v : *list) {
            auto* o = v.getDynamicObject();
            if (o == nullptr) continue;
            const auto it = byKey.find(o->getProperty("k").toString());
            if (it == byKey.end()) continue;
            auto& e = entries_[static_cast<size_t>(it->second)];
            e.name = o->getProperty("n").toString();
            e.tags.clear();
            if (auto* t = o->getProperty("t").getArray())
                for (const auto& tag : *t) e.tags.addIfNotAlreadyThere(tag.toString());
            const auto c = o->getProperty("c").toString();
            e.userCategory = c.isNotEmpty() && categories().contains(c);
            e.category = e.userCategory ? c : guessCategory(e.name, e.kind);
        }
    for (int k = 0; k < 2; ++k)
        for (int bs = 0; bs < kBankSets; ++bs)
            for (int b = 0; b < kBanks; ++b) categorisePage(k == 0 ? Kind::Sound : Kind::Preset, bs, b);
    tagOrder_ = {kFavourites};
    if (auto* list = root->getProperty("tags").getArray())
        for (const auto& t : *list) tagOrder_.addIfNotAlreadyThere(t.toString());
    for (const auto& e : entries_)
        for (const auto& t : e.tags) tagOrder_.addIfNotAlreadyThere(t);
    recent_.clear();
    if (auto* list = root->getProperty("recent").getArray())
        for (const auto& v : *list) {
            const auto it = byKey.find(v.toString());
            if (it != byKey.end()) recent_.push_back(it->second);
        }
    dirty_ = false;
}

void Library::save() {
    if (file_ == juce::File()) return;
    auto* root = new juce::DynamicObject();
    root->setProperty("version", 1);
    root->setProperty("romStamp", romStamp_);
    root->setProperty("userScan", userScanMs_);
    juce::Array<juce::var> list;
    for (const auto& e : entries_) {
        if (e.name.isEmpty() && e.tags.isEmpty() && !e.userCategory) continue;
        auto* o = new juce::DynamicObject();
        o->setProperty("k", e.key());
        if (e.name.isNotEmpty()) o->setProperty("n", e.name);
        if (!e.tags.isEmpty()) {
            juce::Array<juce::var> t;
            for (const auto& tag : e.tags) t.add(tag);
            o->setProperty("t", t);
        }
        if (e.userCategory) o->setProperty("c", e.category);
        list.add(juce::var(o));
    }
    root->setProperty("entries", list);
    juce::Array<juce::var> tagList;
    for (const auto& t : tagOrder_) tagList.add(t);
    root->setProperty("tags", tagList);
    juce::Array<juce::var> rec;
    for (int i : recent_) rec.add(entries_[static_cast<size_t>(i)].key());
    root->setProperty("recent", rec);
    file_.getParentDirectory().createDirectory();
    // Written beside the file and moved over it, so a crash never leaves half a file.
    const auto tmp = file_.getSiblingFile(file_.getFileName() + ".tmp");
    if (tmp.replaceWithText(juce::JSON::toString(juce::var(root), false))) tmp.moveFileTo(file_);
    dirty_ = false;
}

void Library::saveIfDirty() {
    if (dirty_) save();
}

bool readBankPage(const ens::ts::PanelState& p, Kind& kind, int& bankSet, int& bank,
                  std::array<juce::String, kSlots>& names) {
    const auto row0 = ens::ts::rowText(p, 0), row1 = ens::ts::rowText(p, 1);
    // "U0-3 " ... "R4-9 ": the BankSet, a dash, the bank, a space.
    if (row0.size() < 5 || row0[2] != '-' || row0[4] != ' ' || row0[3] < '0' || row0[3] > '9') return false;
    const auto bsName = juce::String(row0.substr(0, 2));
    bankSet = -1;
    for (int bs = 0; bs < kBankSets; ++bs)
        if (bankSetName(bs) == bsName) bankSet = bs;
    if (bankSet < 0) return false;
    bank = row0[3] - '0';
    kind = row1.compare(0, 4, "PSET") == 0 ? Kind::Preset : Kind::Sound;
    static const int columns[3] = {5, 17, 29};
    for (int r = 0; r < 2; ++r)
        for (int f = 0; f < 3; ++f) {
            const auto& row = r == 0 ? row0 : row1;
            names[static_cast<size_t>(r * 3 + f)] =
                juce::String(row.substr(static_cast<size_t>(columns[f]), 11)).trim();
        }
    return true;
}

}  // namespace tsm
