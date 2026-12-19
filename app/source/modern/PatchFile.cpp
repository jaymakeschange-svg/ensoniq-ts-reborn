// DECISION A149, A150: see PatchFile.h.
#include "PatchFile.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace tsm {
namespace {

bool isTsHeader(const std::vector<uint8_t>& f, size_t at, size_t size) {
    return size >= 8 && f[at] == 0xF0 && f[at + 1] == kManuEnsoniq && f[at + 2] == kDevTs;
}

// The common TS header is six bytes: F0 0F 07 00 <device-id> <message-type>.
// A BankSet has one additional message byte (the BankSet number); a single patch has no argument byte.
constexpr size_t kSingleHeader = 6;

DumpType classify(const std::vector<uint8_t>& f, size_t at, size_t size, uint8_t& arg) {
    arg = 0;
    if (size <= 16) return DumpType::Command;
    const uint8_t type = size > 5 ? f[at + 5] : 0xFF;
    const size_t singlePayload = size - kSingleHeader - 1;  // after the six-byte header and before F7
    const size_t bankPayload = size >= size_t(kDumpHeader + 1) ? size - kDumpHeader - 1 : 0;
    if (type == uint8_t(DumpType::ProgramBank) && bankPayload == size_t(kBankSlots) * kProgRaw) {
        arg = f[at + kSingleHeader];
        return DumpType::ProgramBank;
    }
    if (type == uint8_t(DumpType::PresetBank) && bankPayload == size_t(kBankSlots) * kPresetRaw) {
        arg = f[at + kSingleHeader];
        return DumpType::PresetBank;
    }
    if (type == uint8_t(DumpType::ProgramSingle) &&
        (singlePayload == size_t(kProgRaw - 1) || singlePayload == size_t(kProgRaw)))
        return DumpType::ProgramSingle;
    if (type == uint8_t(DumpType::PresetSingle) &&
        (singlePayload == size_t(kPresetRaw - 1) || singlePayload == size_t(kPresetRaw)))
        return DumpType::PresetSingle;

    // Keep length-based recognition for older/librarian files whose type byte is nonstandard.
    if (bankPayload == size_t(kBankSlots) * kProgRaw) {
        arg = f[at + kSingleHeader];
        return DumpType::ProgramBank;
    }
    if (bankPayload == size_t(kBankSlots) * kPresetRaw) {
        arg = f[at + kSingleHeader];
        return DumpType::PresetBank;
    }
    if (singlePayload == size_t(kProgRaw) || singlePayload == size_t(kProgRaw - 1))
        return DumpType::ProgramSingle;
    if (singlePayload == size_t(kPresetRaw) || singlePayload == size_t(kPresetRaw - 1))
        return DumpType::PresetSingle;
    return DumpType::Sequence;
}

void cutPatches(const std::vector<uint8_t>& f, size_t at, Dump& d) {
    const bool preset = d.type == DumpType::PresetBank || d.type == DumpType::PresetSingle;
    const int raw = preset ? kPresetRaw : kProgRaw;
    const bool bank = d.type == DumpType::ProgramBank || d.type == DumpType::PresetBank;
    const int count = bank ? kBankSlots : 1;
    const size_t header = bank ? size_t(kDumpHeader) : kSingleHeader;
    const size_t payload = d.size - header - 1;
    const bool missingFirstNibble = !bank && payload == size_t(raw - 1);
    const uint8_t* body = f.data() + at + header;
    for (int i = 0; i < count; ++i) {
        FilePatch p;
        p.kind = preset ? PatchKind::Preset : PatchKind::Program;
        p.slot = bank ? i : 0;
        const uint8_t* record = body + size_t(i) * size_t(raw);
        if (missingFirstNibble) {
            // Compatibility with older six-byte-header single dumps that really omit the first nibble.
            std::vector<uint8_t> nibbles;
            nibbles.reserve(static_cast<size_t>(raw));
            nibbles.push_back(0);
            nibbles.insert(nibbles.end(), record, record + raw - 1);
            p.data = decodeNibbles(nibbles.data(), nibbles.size());
        } else {
            p.data = decodeNibbles(record, static_cast<size_t>(raw));
        }
        p.rawName = recordName(p.data);
        p.name = trimName(p.rawName);
        p.hash = fnv1a(p.data.data(), p.data.size());
        d.patches.push_back(std::move(p));
    }
}

uint32_t readVar(const std::vector<uint8_t>& f, size_t& i, bool& ok) {
    uint32_t v = 0;
    for (int n = 0; n < 4; ++n) {
        if (i >= f.size()) { ok = false; return 0; }
        const uint8_t b = f[i++];
        v = (v << 7) | uint32_t(b & 0x7F);
        if (!(b & 0x80)) return v;
    }
    ok = false;
    return v;
}

uint32_t be32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

}  // namespace

uint64_t fnv1a(const uint8_t* p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 1099511628211ull; }
    return h;
}

std::vector<uint8_t> decodeNibbles(const uint8_t* p, size_t n) {
    std::vector<uint8_t> out;
    out.reserve(n / 2);
    for (size_t i = 0; i + 1 < n; i += 2) out.push_back(uint8_t(((p[i] & 0x0F) << 4) | (p[i + 1] & 0x0F)));
    return out;
}

std::vector<uint8_t> encodeNibbles(const uint8_t* p, size_t n) {
    std::vector<uint8_t> out;
    out.reserve(n * 2);
    for (size_t i = 0; i < n; ++i) { out.push_back(uint8_t((p[i] >> 4) & 0x0F)); out.push_back(uint8_t(p[i] & 0x0F)); }
    return out;
}

std::string trimName(const std::string& s) {
    size_t a = s.find_first_not_of(' ');
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(' ');
    return s.substr(a, b - a + 1);
}

std::string recordName(const std::vector<uint8_t>& record) {
    const size_t offset = record.size() == size_t(kPresetDec) ? size_t(kPresetNameOff) : size_t(kNameOff);
    if (record.size() < offset + kNameLen) return {};
    std::string s;
    for (int i = 0; i < kNameLen; ++i) {
        const uint8_t c = record[offset + size_t(i)];
        s.push_back(c >= 32 && c < 127 ? char(c) : ' ');
    }
    return s;
}

std::vector<Dump> readSysex(const std::vector<uint8_t>& file) {
    std::vector<Dump> out;
    size_t i = 0;
    while (i < file.size()) {
        if (file[i] != 0xF0) { ++i; continue; }  // a librarian header, or padding between messages
        size_t end = i + 1;
        while (end < file.size() && file[end] != 0xF7) ++end;
        if (end >= file.size()) {  // a message with no F7: the file is cut short
            Dump d;
            d.at = i;
            d.size = file.size() - i;
            d.note = "the message is cut short (no F7)";
            out.push_back(std::move(d));
            break;
        }
        const size_t size = end - i + 1;
        Dump d;
        d.at = i;
        d.size = size;
        if (!isTsHeader(file, i, size)) {
            d.note = "not an Ensoniq TS message";
        } else {
            d.type = classify(file, i, size, d.arg);
            switch (d.type) {
                case DumpType::ProgramBank:
                case DumpType::PresetBank:
                case DumpType::ProgramSingle:
                case DumpType::PresetSingle: cutPatches(file, i, d); break;
                case DumpType::Command: d.note = "a command message, not a patch"; break;
                case DumpType::Sequence: d.note = "a sequencer dump, not a patch"; break;
                default: d.note = "an unknown TS message"; break;
            }
        }
        out.push_back(std::move(d));
        i = end + 1;
    }
    return out;
}

std::vector<uint8_t> sysexFromMidiFile(const std::vector<uint8_t>& file, std::string& err) {
    std::vector<uint8_t> out;
    if (file.size() < 14 || file[0] != 'M' || file[1] != 'T' || file[2] != 'h' || file[3] != 'd') {
        err = "not a standard MIDI file";
        return out;
    }
    size_t i = 8 + be32(&file[4]);  // past the header chunk
    std::vector<uint8_t> pending;   // a sysex being continued by F7 packets
    while (i + 8 <= file.size()) {
        const bool track = file[i] == 'M' && file[i + 1] == 'T' && file[i + 2] == 'r' && file[i + 3] == 'k';
        const uint32_t len = be32(&file[i + 4]);
        size_t p = i + 8, stop = std::min(file.size(), p + len);
        i = p + len;
        if (!track) continue;
        uint8_t status = 0;
        while (p < stop) {
            bool ok = true;
            readVar(file, p, ok);  // delta time
            if (!ok || p >= stop) break;
            uint8_t b = file[p];
            if (b == 0xFF) {  // meta
                p += 2;
                if (p > stop) break;
                const uint32_t n = readVar(file, p, ok);
                p += n;
                continue;
            }
            if (b == 0xF0 || b == 0xF7) {
                ++p;
                const uint32_t n = readVar(file, p, ok);
                if (!ok || p + n > stop) break;
                if (b == 0xF0) {
                    pending.assign(1, 0xF0);
                    pending.insert(pending.end(), file.begin() + long(p), file.begin() + long(p + n));
                } else {
                    pending.insert(pending.end(), file.begin() + long(p), file.begin() + long(p + n));
                }
                p += n;
                if (!pending.empty() && pending.back() == 0xF7) {
                    out.insert(out.end(), pending.begin(), pending.end());
                    pending.clear();
                }
                continue;
            }
            if (b & 0x80) { status = b; ++p; }
            const uint8_t s = uint8_t(status & 0xF0);
            p += (s == 0xC0 || s == 0xD0) ? 1 : 2;
        }
    }
    if (out.empty()) err = "the MIDI file holds no system exclusive data";
    return out;
}

std::vector<Dump> readPatchFile(const std::vector<uint8_t>& file, const std::string& name, std::string& err) {
    auto lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(::tolower(c)); });
    auto endsWith = [&lower](const char* s) {
        const size_t n = std::char_traits<char>::length(s);
        return lower.size() >= n && lower.compare(lower.size() - n, n, s) == 0;
    };
    const bool midi = endsWith(".mid") || endsWith(".midi");
    if (midi || (file.size() > 4 && file[0] == 'M' && file[1] == 'T' && file[2] == 'h' && file[3] == 'd')) {
        const auto sx = sysexFromMidiFile(file, err);
        if (sx.empty()) return {};
        err.clear();
        return readSysex(sx);
    }
    auto dumps = readSysex(file);
    if (dumps.empty()) err = "no system exclusive message in the file";
    return dumps;
}

std::vector<uint8_t> singleDump(const FilePatch& p, uint8_t /*arg*/) {
    const auto type = p.kind == PatchKind::Program ? DumpType::ProgramSingle : DumpType::PresetSingle;
    const uint8_t t = uint8_t(type);
    const size_t expected = p.kind == PatchKind::Program ? size_t(kProgDec) : size_t(kPresetDec);
    if (p.data.size() != expected) return {};

    // A single-patch packet has only the six-byte common header. Unlike a bank packet, it has no
    // BankSet argument byte: the complete nibblized record starts immediately after message type.
    std::vector<uint8_t> out{0xF0, kManuEnsoniq, kDevTs, 0x00, 0x00, t};
    const auto body = encodeNibbles(p.data.data(), p.data.size());
    out.insert(out.end(), body.begin(), body.end());
    out.push_back(0xF7);
    return out;
}

std::vector<uint8_t> bankDump(const std::vector<FilePatch>& patches, PatchKind kind, uint8_t bankSet) {
    const bool preset = kind == PatchKind::Preset;
    const uint8_t t = preset ? uint8_t(DumpType::PresetBank) : uint8_t(DumpType::ProgramBank);
    if (t >= 0xF0) return {};
    const size_t dec = preset ? size_t(kPresetDec) : size_t(kProgDec);
    std::vector<uint8_t> out{0xF0, kManuEnsoniq, kDevTs, 0x00, 0x00, t, bankSet};
    std::vector<uint8_t> empty(dec, 0);
    for (int i = 0; i < kBankSlots; ++i) {
        const std::vector<uint8_t>& r =
            size_t(i) < patches.size() && patches[size_t(i)].data.size() == dec ? patches[size_t(i)].data : empty;
        const auto body = encodeNibbles(r.data(), r.size());
        out.insert(out.end(), body.begin(), body.end());
    }
    out.push_back(0xF7);
    return out;
}

}  // namespace tsm
