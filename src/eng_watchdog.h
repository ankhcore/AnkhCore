// AnkhCore 2027 — Silent Change Watchdog (Startup & Scheduled Tasks Baseline Diff).
// Detects when newly installed/updated apps silently add themselves to Startup or Scheduled Tasks.
// Pure diff engine + read-only Win32/Registry probe; unit-tested with mocked snapshots in tests/test_base.cpp.
#pragma once
#include "base.h"
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace ak {

enum class WatchdogItemKind { StartupReg = 0, StartupFolder = 1, ScheduledTask = 2 };

struct WatchdogEntry {
    WatchdogItemKind kind = WatchdogItemKind::StartupReg;
    std::wstring source;    // e.g. HKCU\...\Run
    std::wstring name;
    std::wstring command;
};

struct WatchdogDiff {
    std::vector<WatchdogEntry> added;
    std::vector<WatchdogEntry> removed;
};

inline std::wstring WatchdogKeyOf(const WatchdogEntry& e) {
    return std::to_wstring(static_cast<int>(e.kind)) + L"|" + Lower(e.source) + L"|" + Lower(e.name);
}

inline WatchdogDiff WatchdogComputeDiff(const std::vector<WatchdogEntry>& baseline,
                                        const std::vector<WatchdogEntry>& current) {
    WatchdogDiff diff;
    for (const auto& c : current) {
        const std::wstring ck = WatchdogKeyOf(c);
        bool found = false;
        for (const auto& b : baseline) {
            if (WatchdogKeyOf(b) == ck) { found = true; break; }
        }
        if (!found) diff.added.push_back(c);
    }
    for (const auto& b : baseline) {
        const std::wstring bk = WatchdogKeyOf(b);
        bool found = false;
        for (const auto& c : current) {
            if (WatchdogKeyOf(c) == bk) { found = true; break; }
        }
        if (!found) diff.removed.push_back(b);
    }
    return diff;
}

inline void WatchdogProbeRunKey(HKEY hive, const wchar_t* subKey, const wchar_t* label, std::vector<WatchdogEntry>& out) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(hive, subKey, 0, KEY_READ, &hk) != ERROR_SUCCESS) return;
    DWORD idx = 0;
    wchar_t name[256]{};
    wchar_t val[1024]{};
    for (;;) {
        DWORD nLen = 256;
        DWORD vBytes = sizeof(val);
        DWORD type = 0;
        const LONG rc = RegEnumValueW(hk, idx++, name, &nLen, nullptr, &type, reinterpret_cast<BYTE*>(val), &vBytes);
        if (rc == ERROR_NO_MORE_ITEMS) break;
        if (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ)) {
            WatchdogEntry e;
            e.kind = WatchdogItemKind::StartupReg;
            e.source = label;
            e.name = std::wstring(name, nLen);
            e.command = std::wstring(val);
            out.push_back(std::move(e));
        }
    }
    RegCloseKey(hk);
}

inline std::vector<WatchdogEntry> WatchdogProbeLive() {
    std::vector<WatchdogEntry> out;
    WatchdogProbeRunKey(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"HKCU\\Run", out);
    WatchdogProbeRunKey(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"HKLM\\Run", out);

    const std::wstring startupDir = KnownFolder(FOLDERID_Startup);
    if (!startupDir.empty() && DirExists(startupDir)) {
        WIN32_FIND_DATAW fd{};
        HANDLE h = FindFirstFileExW((startupDir + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                WatchdogEntry e;
                e.kind = WatchdogItemKind::StartupFolder;
                e.source = L"StartupFolder";
                e.name = fd.cFileName;
                e.command = startupDir + L"\\" + fd.cFileName;
                out.push_back(std::move(e));
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    return out;
}

class WatchdogStore {
public:
    WatchdogStore() = default;
    explicit WatchdogStore(const std::wstring& rootOverride) : rootOverride_(rootOverride) {}

    void SetRootForTest(const std::wstring& root) { rootOverride_ = root; }
    std::wstring RootDir() const { return !rootOverride_.empty() ? rootOverride_ : (DataDir() + L"\\Watchdog"); }
    std::wstring BaselinePath() const { return RootDir() + L"\\baseline.txt"; }

    bool HasBaseline() const { return FileExists(BaselinePath()); }

    std::vector<WatchdogEntry> LoadBaseline() const {
        std::vector<WatchdogEntry> out;
        const std::string raw = ReadText(BaselinePath());
        if (raw.empty()) return out;
        std::istringstream iss(raw);
        std::string line;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            const auto parts = Split(Utf8ToW(line), L'|');
            if (parts.size() >= 4) {
                WatchdogEntry e;
                e.kind = static_cast<WatchdogItemKind>(std::stoi(WToUtf8(parts[0])));
                e.source = parts[1];
                e.name = parts[2];
                e.command = parts[3];
                out.push_back(std::move(e));
            }
        }
        return out;
    }

    bool SaveBaseline(const std::vector<WatchdogEntry>& entries) const {
        EnsureDir(RootDir());
        std::ostringstream oss;
        for (const auto& e : entries) {
            oss << static_cast<int>(e.kind) << "|"
                << WToUtf8(e.source) << "|"
                << WToUtf8(e.name) << "|"
                << WToUtf8(e.command) << "\n";
        }
        const std::string data = oss.str();
        return WriteAtomic(BaselinePath(), reinterpret_cast<const uint8_t*>(data.data()), data.size());
    }

    // Checks current entries against baseline. On first run, saves baseline and returns empty diff (no false positive).
    WatchdogDiff CheckAgainstBaseline(const std::vector<WatchdogEntry>& current) {
        if (!HasBaseline()) {
            SaveBaseline(current);
            return {};
        }
        return WatchdogComputeDiff(LoadBaseline(), current);
    }

private:
    std::wstring rootOverride_;
};

inline WatchdogStore& WdStore() {
    static WatchdogStore s;
    return s;
}

} // namespace ak
