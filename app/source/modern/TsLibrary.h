#pragma once
// TS Reborn Modern: the sound library. Every program and preset of the TS's BankSets U0, U1 (User RAM) and R2-R4
// (ROM), 600 in all, as a flat list a browser can filter. A location is selected through MIDI in with the bytes the
// OS itself sends for a panel pick (docs/ts-hardware-interface.md, "MIDI"): bank select LSB = the BankSet, then
// program change 6 x bank + slot for a sound, 60 + 6 x bank + slot for a preset. Names are read from the display's
// bank pages; categories are guessed from the names and can be changed. Favourites, categories, the names read and
// the recently used list are kept in a JSON file beside the app's settings.
#include <juce_core/juce_core.h>

#include <array>
#include <map>
#include <cstdint>
#include <vector>

#include "PatchFile.h"
#include "app/engine.h"

namespace tsm {

enum class Kind : uint8_t { Sound, Preset };

inline constexpr int kBankSets = 5;  // U0, U1, R2, R3, R4 (bank select LSB 0-4)
inline constexpr int kBanks = 10, kSlots = 6;
inline constexpr int kPerKind = kBankSets * kBanks * kSlots;  // 300
inline const juce::String kFavourites{"Favourites"};

// DECISION A152: one Entry covers both a location in the TS's own memory and a patch read out of a file, so the
// browser, the search, the categories and the tags work across the two without a second code path. `source` is 0 for
// the instrument's memory and the source's id otherwise; a file patch has no BankSet, bank or slot, and is keyed by
// the hash of its record instead.
struct Entry {
    Kind kind = Kind::Sound;
    uint8_t bankSet = 0, bank = 0, slot = 0;
    int source = 0;        // 0: the TS's own memory; otherwise Source::id
    int fileIndex = -1;    // the patch's place in the source's list
    uint64_t hash = 0;     // the record's hash: what tags and categories hang off for a file patch
    bool fromFile() const { return source != 0; }
    juce::String name;       // from the display; empty until read
    juce::String category;   // the guess, or the user's choice
    bool userCategory = false;
    juce::StringArray tags;  // the user's tags, as The Usual Suspects' patch manager has them; "Favourites" is one

    bool favourite() const { return tags.contains(kFavourites); }

    int program() const { return (kind == Kind::Preset ? 60 : 0) + kSlots * bank + slot; }
    bool rom() const { return bankSet >= 2; }
    juce::String key() const;       // "S-R2-3-4": kind, BankSet, bank, slot
    juce::String location() const;  // "R2-3 · 4": BankSet-bank, then the slot counted from 1
    juce::String displayName() const;  // the name, or the location while it is unknown
};

juce::String bankSetName(int bankSet);       // "U0" ... "R4"
const juce::StringArray& categories();      // the categories in the browser's order
juce::String keywordCategory(const juce::String& name);  // empty when no instrument word is found
juce::String guessCategory(const juce::String& name, Kind kind);

// A place patches are read from: one file, or a folder scanned for patch files. The files themselves are only ever
// read (standing rule): nothing here writes to them, and the metadata lives in the app's own JSON.
struct Source {
    int id = 0;
    juce::File path;
    bool folder = false;
    juce::String name;       // what the tree shows: the file or folder name
    int patches = 0;         // how many were read
    int duplicates = 0;      // how many of those were already held
    juce::String error;      // empty when the scan worked
    juce::StringArray notes;  // per-file remarks (a command message, a sequencer dump, a short file)
};

class Library {
public:
    Library();
    void load(const juce::File& file);  // the file for the running model; a missing or bad file leaves the defaults
    void save();                        // now
    void saveSoon() { dirty_ = true; }  // at the next saveIfDirty
    void saveIfDirty();

    std::vector<Entry>& entries() { return entries_; }
    const std::vector<Entry>& entries() const { return entries_; }
    int size() const { return static_cast<int>(entries_.size()); }
    int indexOf(Kind k, int bankSet, int bank, int slot) const;
    // The entry the TS is on, from the engine's selection (A105); -1 for a sampled sound (S8, S9) or before the boot.
    int indexForSnapshot(const ens::app::Snapshot& s) const;

    // A bank page's six names; true when any of them changed.
    bool setNames(Kind k, int bankSet, int bank, const std::array<juce::String, kSlots>& names);
    int namedCount() const;
    bool pageNamed(Kind k, int bankSet, int bank) const;
    void setFavourite(int i, bool on) { setTag(i, kFavourites, on); }
    void setTag(int i, const juce::String& tag, bool on);
    juce::StringArray tagNames() const;  // Favourites first, then the others in the order they were made
    void addTagName(const juce::String& tag);
    void setCategory(int i, const juce::String& c);  // empty: back to the guess
    void touchRecent(int i);
    const std::vector<int>& recent() const { return recent_; }

    // The ROM set the ROM names were read from (a hash of the files); names of R2-R4 are kept while it matches.
    const juce::String& romStamp() const { return romStamp_; }
    void setRomStamp(const juce::String& s);
    bool romNamesComplete() const;
    // When the User RAM pages were last read in full (0: never).
    juce::int64 userScanTime() const { return userScanMs_; }
    void setUserScanTime(juce::int64 ms) { userScanMs_ = ms; dirty_ = true; }

    // The bytes that select entry e on MIDI channel ch (0-15).
    static std::vector<uint8_t> selectBytes(const Entry& e, int ch);

    // --- Patch files (DECISION A152) -------------------------------------------------------------------------
    // Add a file or a folder as a source and read it. Returns the new source's id, or 0 with `err` set. A folder is
    // walked one level deep by default; files that hold no patches are listed in the source's notes.
    int addSource(const juce::File& path, juce::String& err);
    void removeSource(int id);
    void rescanSource(int id);
    void rescanSources();
    const std::vector<Source>& sources() const { return sources_; }
    const Source* source(int id) const;
    // The patch behind a file entry, or nullptr for a memory entry.
    const FilePatch* filePatch(const Entry& e) const;
    // Entries whose record is byte for byte one already held, newest source first: what "hide duplicates" hides.
    bool duplicate(int i) const;
    void setHideDuplicates(bool on);
    bool hideDuplicates() const { return hideDuplicates_; }
    int fileEntryCount() const { return int(entries_.size()) - 2 * kPerKind; }

private:
    void categorisePage(Kind k, int bankSet, int bank);
    int scanSource(Source& src);                 // reads the files; fills patches/duplicates/notes
    void dropEntriesOf(int id);                  // removes a source's entries and renumbers the rest

    std::vector<Entry> entries_;  // sounds first, then presets, each in BankSet, bank, slot order, then file patches
    std::vector<Source> sources_;
    std::vector<FilePatch> patches_;             // the records behind the file entries, in entry order
    // DECISION A153: a file patch's key is the hash of its record ("H-<hex>"), so the tags, the category and the
    // renamed display name already saved by key survive a rescan, a renamed file and a moved folder.
    std::map<uint64_t, int> firstSeen_;          // hash -> the first entry holding that record
    bool hideDuplicates_ = true;
    int nextSourceId_ = 1;
    std::vector<int> recent_;     // newest first, at most kRecent
    juce::StringArray tagOrder_{kFavourites};
    juce::File file_;
    juce::String romStamp_;
    juce::int64 userScanMs_ = 0;
    bool dirty_ = false;
    static constexpr int kRecent = 24;
};

// The display as a bank page of Sounds or Presets mode: row 0 starts with the BankSet and bank ("R2-3 "); presets
// show "PSET" at the start of row 1 (docs/ts-hardware-interface.md). Names are the 11-character fields at columns 5,
// 17 and 29 of each row. False for any other page.
bool readBankPage(const ens::ts::PanelState& p, Kind& kind, int& bankSet, int& bank,
                  std::array<juce::String, kSlots>& names);

}  // namespace tsm
