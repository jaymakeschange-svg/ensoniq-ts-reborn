#include "cd_file.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iterator>
#include <system_error>

using namespace ens::ts;
namespace fs = std::filesystem;

namespace {
bool endsWithNoCase(const std::string& s, const char* ext) {
    const std::string e = ext;
    return s.size() >= e.size() && sameNameNoCase(s.substr(s.size() - e.size()), e);
}
}  // namespace

// Paths are opened as given, through std::ifstream (the system's narrow encoding, as files.cpp opens a disk image):
// MinGW's std::filesystem takes a narrow string as UTF-8 and throws on others. It is used only to look in the .cue's
// folder, and a name it cannot take there is not the one.
bool CdFile::open(const std::string& path, std::string& err) {
    f_.close();
    f_.clear();
    sectors_ = 0;
    if (endsWithNoCase(path, ".iso")) {
        layout_ = isoLayout(path);
    } else if (endsWithNoCase(path, ".cue")) {
        std::ifstream c(path, std::ios::binary);
        if (!c) { err = "cannot open " + path; return false; }
        const std::string text((std::istreambuf_iterator<char>(c)), std::istreambuf_iterator<char>());
        if (!parseCue(text, layout_, err)) return false;
        if (!std::ifstream(layout_.file, std::ios::binary)) {
            // The .cue often names the ripper's own path; look for the name beside the .cue instead.
            const std::string want = baseName(layout_.file);
            const size_t slash = path.find_last_of("/\\");
            const std::string dir = slash == std::string::npos ? "." : path.substr(0, slash);
            std::string found;
            std::error_code ec;
            try {
                for (const auto& e : fs::directory_iterator(fs::path(dir), ec)) {
                    std::string name;
                    try { name = e.path().filename().string(); } catch (const std::exception&) { continue; }
                    if (sameNameNoCase(name, want)) { found = dir + "/" + name; break; }
                }
            } catch (const std::exception&) {
            }
            if (found.empty()) { err = "image file not found: " + want; return false; }
            layout_.file = found;
        }
    } else {
        err = "unsupported CD image (use .iso or .cue)";
        return false;
    }
    f_.open(layout_.file, std::ios::binary);
    if (!f_) { err = "cannot open " + layout_.file; return false; }
    f_.seekg(0, std::ios::end);
    const auto bytes = static_cast<uint64_t>(static_cast<std::streamoff>(f_.tellg()));
    if (!sectorCount(layout_, bytes, sectors_, err)) {
        sectors_ = 0;
        f_.close();
        return false;
    }
    return true;
}

bool CdFile::read(uint32_t lba, uint8_t* out2048) {
    if (lba >= sectors_ || !f_.is_open()) return false;
    f_.clear();
    f_.seekg((std::streamoff)sectorOffset(layout_, lba));
    f_.read(reinterpret_cast<char*>(out2048), 2048);
    return (bool)f_;
}
