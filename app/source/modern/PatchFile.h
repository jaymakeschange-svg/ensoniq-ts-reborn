#pragma once
// TS Reborn Modern: reading patches out of files (DECISION A150). Plain C++17 on byte vectors, no JUCE and no file
// I/O, so the readers are checked by the app checks and by a standalone tool without a JUCE build; the callers in
// app/ read the files. The TS's own sysex dumps are the source of truth; the format below was read out of the user's
// own bank files on 19 Dec 2026 (DECISION A149) and nothing here writes to a file the user owns.
#include <cstdint>
#include <string>
#include <vector>

namespace tsm {

// The TS common SysEx head is six bytes: F0 0F 07 00 <device-id> <message-type>.
// BankSet messages add one byte (the BankSet number), so kDumpHeader is the seven-byte bank prefix.
// Single patch messages have no argument byte; their nibblized record starts immediately after the six-byte head.
inline constexpr int kDumpHeader = 7, kSingleDumpHeader = 6;
inline constexpr int kProgRaw = 1232, kProgDec = 616, kNameOff = 552, kNameLen = 11;
inline constexpr int kPresetRaw = 236, kPresetDec = 118;
inline constexpr int kPresetNameOff = 106;
inline constexpr int kBankSlots = 60;
inline constexpr uint8_t kManuEnsoniq = 0x0F, kDevTs = 0x07;

enum class DumpType : uint8_t {
    Unknown = 0xFF,
    Command = 0x00,       // the 9-byte command messages (e.g. F0 0F 07 00 00 00 00 07 F7): not a patch
    ProgramBank = 0x04,   // 60 programs, confirmed from the user's files
    ProgramSingle = 0x03, // one program; single message types and framing are defined in the v2.0 specification
    PresetSingle = 0x05, // one preset, defined by the TS-10/TS-12 MIDI SysEx specification v2.0
    PresetBank = 0x06,   // 60 presets, 14,168 bytes; the User BankSet follows the header
    Sequence = 0xF3,      // sequencer dumps: listed, never a patch
};

enum class PatchKind : uint8_t { Program, Preset };

// One patch as it will be listed and loaded: the decoded record, plus the exact bytes to send to load it.
struct FilePatch {
    PatchKind kind = PatchKind::Program;
    std::string name;             // trimmed for display
    std::string rawName;          // the 11 characters as stored
    std::vector<uint8_t> data;    // the decoded record (616 or 118 bytes)
    int slot = 0;                 // position inside its bank, 0 for a single
    uint64_t hash = 0;            // FNV-1a of data: the key tags and categories hang off, and duplicate detection
    bool operator==(const FilePatch& o) const { return hash == o.hash && data == o.data; }
};

// What one sysex message in a file turned out to be.
struct Dump {
    DumpType type = DumpType::Unknown;
    size_t at = 0, size = 0;      // where the message sat in the file
    uint8_t arg = 0;              // the BankSet byte on a bank dump; singles have no argument
    std::vector<FilePatch> patches;  // empty for a command or a sequence dump
    std::string note;             // why it holds no patches, for the status line
};

uint64_t fnv1a(const uint8_t* p, size_t n);
// Nibble pairs, high nibble first, to bytes. An odd length drops the last nibble.
std::vector<uint8_t> decodeNibbles(const uint8_t* p, size_t n);
std::vector<uint8_t> encodeNibbles(const uint8_t* p, size_t n);
std::string trimName(const std::string& s);
// The 11-character field at kNameOff (program) or kPresetNameOff (preset), or empty when too short.
std::string recordName(const std::vector<uint8_t>& record);

// Every sysex message in a blob, in order, each classified. Leading bytes that are not F0 (a librarian header such
// as the 120-byte "Sysex Manager+" one) are skipped; any F0 message that is not Ensoniq/TS is reported Unknown.
std::vector<Dump> readSysex(const std::vector<uint8_t>& file);
// The sysex messages carried in a standard MIDI file's tracks (FF/F0/F7 events, including split sysex).
std::vector<uint8_t> sysexFromMidiFile(const std::vector<uint8_t>& file, std::string& err);
// Everything a file holds, whatever its kind: .syx and raw dumps, .mid, and a librarian-headered dump.
// `name` is used only to choose the midi reader; the content decides the rest.
std::vector<Dump> readPatchFile(const std::vector<uint8_t>& file, const std::string& name, std::string& err);

// The bytes that load one patch into the TS: its complete record is nibblized immediately after the six-byte
// common header (type 03 for a program, 05 for a preset), then F7. The arg parameter is retained for source
// compatibility but ignored: only BankSet packets have a seventh, BankSet-number byte.
// Empty only when the patch record does not match the selected message type.
std::vector<uint8_t> singleDump(const FilePatch& p, uint8_t arg = 0);
// A whole bank message from 60 records, for export and for the bank fallback.
std::vector<uint8_t> bankDump(const std::vector<FilePatch>& patches, PatchKind kind, uint8_t bankSet);

}  // namespace tsm
