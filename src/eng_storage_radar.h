// AnkhCore 2027 — Storage Footprint Radar ("Why did C: fill up suddenly?").
// Takes lightweight folder-size snapshots, computes growth deltas over time, and offers allowlisted safe cache cleanup.
// Never traverses junctions/symlinks; unit-tested in tests/test_base.cpp.
#pragma once
#include "base.h"
#include "json_min.h"
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace ak {

struct RadarFolderEntry {
    std::wstring path;
    std::wstring category;
    uint64_t bytes = 0;
};

struct RadarSnapshot {
    uint64_t timestampSec = 0;
    std::vector<RadarFolderEntry> folders;
};

struct RadarGrowthDelta {
    std::wstring path;
    std::wstring category;
    uint64_t oldBytes = 0;
    uint64_t newBytes = 0;
    int64_t deltaBytes = 0;
};

inline bool RadarIsReparsePoint(DWORD attrs) {
    return (attrs != INVALID_FILE_ATTRIBUTES) && ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0);
}

inline uint64_t RadarMeasureDirBytes(const std::wstring& dir, int maxDepth = 4) {
    if (dir.empty() || maxDepth < 0) return 0;
    const DWORD rootAttr = GetFileAttributesW(dir.c_str());
    if (rootAttr == INVALID_FILE_ATTRIBUTES || !(rootAttr & FILE_ATTRIBUTE_DIRECTORY) || RadarIsReparsePoint(rootAttr)) {
        return 0;
    }

    uint64_t total = 0;
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileExW((dir + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        if (RadarIsReparsePoint(fd.dwFileAttributes)) continue; // never follow junctions/symlinks
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (maxDepth > 0) {
                total += RadarMeasureDirBytes(dir + L"\\" + fd.cFileName, maxDepth - 1);
            }
        } else {
            ULARGE_INTEGER sz{};
            sz.LowPart = fd.nFileSizeLow;
            sz.HighPart = fd.nFileSizeHigh;
            total += sz.QuadPart;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return total;
}

inline std::vector<RadarGrowthDelta> RadarComputeGrowth(const RadarSnapshot& older, const RadarSnapshot& newer) {
    std::vector<RadarGrowthDelta> out;
    for (const auto& nf : newer.folders) {
        uint64_t oldB = 0;
        const std::wstring nl = Lower(nf.path);
        for (const auto& of : older.folders) {
            if (Lower(of.path) == nl) {
                oldB = of.bytes;
                break;
            }
        }
        RadarGrowthDelta d;
        d.path = nf.path;
        d.category = nf.category;
        d.oldBytes = oldB;
        d.newBytes = nf.bytes;
        d.deltaBytes = static_cast<int64_t>(nf.bytes) - static_cast<int64_t>(oldB);
        out.push_back(std::move(d));
    }
    std::sort(out.begin(), out.end(), [](const RadarGrowthDelta& a, const RadarGrowthDelta& b) {
        if (a.deltaBytes != b.deltaBytes) return a.deltaBytes > b.deltaBytes;
        return a.newBytes > b.newBytes;
    });
    return out;
}

inline bool RadarIsAllowlistedCachePath(const std::wstring& path) {
    const std::wstring p = Lower(Slashes(path));
    if (p.find(L"..") != std::wstring::npos) return false;
    static const wchar_t* kAllowedSuffixes[] = {
        L"\\npm-cache",
        L"\\pip\\cache",
        L"\\nvidia\\dxcache",
        L"\\nvidia\\glcache",
        L"\\amd\\dxcache",
        L"\\crashdumps",
        L"\\temp",
    };
    for (const wchar_t* suf : kAllowedSuffixes) {
        if (EndsWithI(p, suf)) return true;
    }
    return false;
}

inline std::vector<RadarFolderEntry> RadarDefaultTargets() {
    const std::wstring local = KnownFolder(FOLDERID_LocalAppData);
    const std::wstring roaming = KnownFolder(FOLDERID_RoamingAppData);
    const std::wstring profile = KnownFolder(FOLDERID_Profile);
    const std::wstring win = WinDir();

    std::vector<RadarFolderEntry> targets = {
        {local + L"\\Temp",            L"Temp"},
        {win + L"\\Temp",              L"Temp"},
        {local + L"\\CrashDumps",      L"Crash Dumps"},
        {local + L"\\NVIDIA\\DXCache", L"GPU Cache"},
        {local + L"\\NVIDIA\\GLCache", L"GPU Cache"},
        {local + L"\\AMD\\DxCache",    L"GPU Cache"},
        {local + L"\\pip\\Cache",      L"Dev Cache"},
        {local + L"\\npm-cache",       L"Dev Cache"},
        {roaming + L"\\npm-cache",     L"Dev Cache"},
        {profile + L"\\.nuget\\packages", L"Dev Cache"},
        {local + L"\\Docker",          L"Containers"},
    };
    return targets;
}

class StorageRadarStore {
public:
    StorageRadarStore() = default;
    explicit StorageRadarStore(const std::wstring& rootOverride) : rootOverride_(rootOverride) {}

    void SetRootForTest(const std::wstring& root) { rootOverride_ = root; }
    std::wstring RootDir() const { return !rootOverride_.empty() ? rootOverride_ : (DataDir() + L"\\Radar"); }
    std::wstring SnapshotsPath() const { return RootDir() + L"\\snapshots.jsonl"; }

    RadarSnapshot ScanAndRecord(uint64_t nowSec, const std::vector<RadarFolderEntry>* customTargets = nullptr) {
        RadarSnapshot snap;
        snap.timestampSec = nowSec;
        const auto targets = customTargets ? *customTargets : RadarDefaultTargets();
        for (auto t : targets) {
            if (!DirExists(t.path)) continue;
            t.bytes = RadarMeasureDirBytes(t.path, 4);
            snap.folders.push_back(std::move(t));
        }
        auto all = LoadAll();
        all.push_back(snap);
        if (all.size() > 60) {
            all.erase(all.begin(), all.begin() + (all.size() - 60));
        }
        SaveAll(all);
        return snap;
    }

    std::vector<RadarSnapshot> LoadAll() const {
        std::vector<RadarSnapshot> out;
        const std::string raw = ReadText(SnapshotsPath());
        if (raw.empty()) return out;
        std::istringstream iss(raw);
        std::string line;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            RadarSnapshot s;
            // Format: ts|<path>|<cat>|<bytes>;...
            const size_t sep = line.find('|');
            if (sep == std::string::npos) continue;
            s.timestampSec = std::strtoull(line.substr(0, sep).c_str(), nullptr, 10);
            std::istringstream items(line.substr(sep + 1));
            std::string tok;
            while (std::getline(items, tok, ';')) {
                if (tok.empty()) continue;
                const auto parts = Split(Utf8ToW(tok), L'|');
                if (parts.size() >= 3) {
                    RadarFolderEntry e;
                    e.path = parts[0];
                    e.category = parts[1];
                    e.bytes = std::strtoull(WToUtf8(parts[2]).c_str(), nullptr, 10);
                    s.folders.push_back(std::move(e));
                }
            }
            out.push_back(std::move(s));
        }
        return out;
    }

    bool SaveAll(const std::vector<RadarSnapshot>& snaps) const {
        EnsureDir(RootDir());
        std::ostringstream oss;
        for (const auto& s : snaps) {
            oss << s.timestampSec << "|";
            for (size_t i = 0; i < s.folders.size(); ++i) {
                if (i > 0) oss << ";";
                oss << WToUtf8(s.folders[i].path) << "|" << WToUtf8(s.folders[i].category) << "|" << s.folders[i].bytes;
            }
            oss << "\n";
        }
        const std::string data = oss.str();
        return WriteAtomic(SnapshotsPath(), reinterpret_cast<const uint8_t*>(data.data()), data.size());
    }

private:
    std::wstring rootOverride_;
};

inline StorageRadarStore& RadarStore() {
    static StorageRadarStore s;
    return s;
}

} // namespace ak
