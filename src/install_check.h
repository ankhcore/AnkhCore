#pragma once
// The list of files Setup installed, with their SHA-256, and the check against it. Reports only; nothing is repaired here.
#include "base.h"
#include "install.h"
#include <filesystem>
#include <map>

namespace ak {

constexpr wchar_t kInstalledList[] = L"installed-files.sha256";

// files: path relative to the program folder -> lower-case SHA-256.
inline bool WriteInstalledList(const std::wstring& dir, const std::wstring& version, const std::map<std::wstring, std::string>& files) {
    std::string out = "version=" + WToUtf8(version) + "\n";
    for (const auto& [rel, sha] : files) out += sha + "  " + WToUtf8(rel) + "\n";
    return WriteAtomic(dir + L"\\" + kInstalledList, reinterpret_cast<const uint8_t*>(out.data()), out.size());
}

struct InstallCheck {
    bool known = false;                    // false: no readable list, so the state is unknown
    std::wstring version;                  // the version the list was written by
    bool versionMatches = false;
    size_t total = 0;
    std::vector<std::wstring> missing, changed;
    bool Clean() const { return known && versionMatches && missing.empty() && changed.empty(); }
};

inline InstallCheck CheckInstalled(const std::wstring& dir, const std::wstring& runningVersion) {
    InstallCheck c;
    const std::string text = ReadText(dir + L"\\" + kInstalledList);
    std::vector<std::pair<std::string, std::wstring>> entries;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string::npos) return c;   // cut off
        const std::string line = text.substr(pos, nl - pos);
        pos = nl + 1;
        if (c.version.empty()) {
            if (line.rfind("version=", 0) != 0 || line.size() == 8) return c;
            c.version = Utf8ToW(line.substr(8));
            continue;
        }
        if (line.size() < 67 || line.compare(64, 2, "  ") != 0) return c;
        const std::wstring rel = Utf8ToW(line.substr(66));
        if (rel.find(L"..") != std::wstring::npos || rel.find(L':') != std::wstring::npos || rel[0] == L'\\') return c;
        entries.push_back({line.substr(0, 64), rel});
    }
    if (entries.empty()) return c;
    c.known = true;
    c.versionMatches = c.version == runningVersion;
    c.total = entries.size();
    for (const auto& [sha, rel] : entries) {
        const std::wstring path = dir + L"\\" + rel;
        if (!FileExists(path)) c.missing.push_back(rel);
        else if (Sha256File(path) != sha) c.changed.push_back(rel);
    }
    return c;
}

// Copies a folder and reads every copy back. Used before a repair replaces files; false means do not repair.
inline bool BackupFolderVerified(const std::wstring& from, const std::wstring& to) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!fs::exists(from, ec)) return !ec;   // nothing to keep
    if (fs::exists(to, ec)) return false;    // never write into an earlier backup
    fs::create_directories(fs::path(to).parent_path(), ec);
    ec.clear();
    fs::copy(from, to, fs::copy_options::recursive, ec);
    if (ec) return false;
    for (fs::recursive_directory_iterator it(from, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const std::wstring source = it->path().wstring();
        const std::wstring copy = to + source.substr(from.size());
        if (!FileExists(copy) || Sha256File(source) != Sha256File(copy)) return false;
    }
    return !ec;
}

}  // namespace ak
