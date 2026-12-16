// AnkhCore 2027 — Workspace Snapshots (save & restore open apps + window bounds/monitors).
// Uses EnumWindows + DWMWA_CLOAKED filtering to capture real user windows, and atomic line-based storage.
#pragma once
#include "base.h"
#include "eng_clipboard.h" // ClipJsonEsc
#include "json_min.h"
#include <dwmapi.h>
#include <algorithm>
#include <charconv>
#include <sstream>
#include <string>
#include <vector>

namespace ak {

struct WorkspaceApp {
    std::wstring exePath;
    std::wstring exeName;
    int left = 100;
    int top = 100;
    int right = 1100;
    int bottom = 800;
    UINT showCmd = SW_SHOWNORMAL;
};

struct WorkspaceProfile {
    uint64_t id = 0;
    std::wstring name;
    uint64_t createdAt = 0;
    std::vector<WorkspaceApp> apps;
};

inline bool WorkspaceIsSystemExe(const std::wstring& exeName) {
    const std::wstring n = Lower(exeName);
    return n.empty()
        || n == L"ankhcore.exe"
        || n == L"ankhcore_test.exe"
        || n == L"explorer.exe"
        || n == L"applicationframehost.exe"
        || n == L"shellexperiencehost.exe"
        || n == L"searchhost.exe"
        || n == L"startmenuexperiencehost.exe"
        || n == L"textinputhost.exe"
        || n == L"lockapp.exe";
}

inline RECT WorkspaceClampRect(RECT rc, RECT workArea) {
    const int w = std::max(320, static_cast<int>(rc.right - rc.left));
    const int h = std::max(240, static_cast<int>(rc.bottom - rc.top));
    const int maxW = std::max(320, static_cast<int>(workArea.right - workArea.left));
    const int maxH = std::max(240, static_cast<int>(workArea.bottom - workArea.top));
    const int cw = std::min(w, maxW);
    const int ch = std::min(h, maxH);
    const int cx = std::clamp(static_cast<int>(rc.left), static_cast<int>(workArea.left), static_cast<int>(workArea.right) - cw);
    const int cy = std::clamp(static_cast<int>(rc.top), static_cast<int>(workArea.top), static_cast<int>(workArea.bottom) - ch);
    return RECT{cx, cy, cx + cw, cy + ch};
}

inline std::vector<WorkspaceApp> WorkspaceCaptureLiveWindows() {
    std::vector<WorkspaceApp> out;
    struct Ctx { std::vector<WorkspaceApp>* list; } ctx{&out};

    EnumWindows([](HWND w, LPARAM lp) -> BOOL {
        if (!IsWindowVisible(w)) return TRUE;
        if (GetWindow(w, GW_OWNER) != nullptr) return TRUE;
        const LONG ex = GetWindowLongW(w, GWL_EXSTYLE);
        if (ex & WS_EX_TOOLWINDOW) return TRUE;

        BOOL cloaked = FALSE;
        DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
        if (cloaked) return TRUE;

        wchar_t title[64]{};
        if (GetWindowTextW(w, title, 64) == 0) return TRUE;

        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        if (!pid) return TRUE;
        HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!hp) return TRUE;
        wchar_t path[MAX_PATH]{};
        DWORD len = MAX_PATH;
        const bool gotPath = QueryFullProcessImageNameW(hp, 0, path, &len) && len > 0;
        CloseHandle(hp);
        if (!gotPath) return TRUE;

        const std::wstring exePath(path, len);
        const std::wstring exeName = NameOf(exePath);
        if (WorkspaceIsSystemExe(exeName)) return TRUE;

        WINDOWPLACEMENT wp{sizeof(wp)};
        if (!GetWindowPlacement(w, &wp)) return TRUE;

        auto* list = reinterpret_cast<Ctx*>(lp)->list;
        // Deduplicate by exePath so multi-window apps don't spawn 10 copies
        for (const auto& existing : *list) {
            if (Lower(existing.exePath) == Lower(exePath)) return TRUE;
        }

        WorkspaceApp app;
        app.exePath = exePath;
        app.exeName = exeName;
        app.left = wp.rcNormalPosition.left;
        app.top = wp.rcNormalPosition.top;
        app.right = wp.rcNormalPosition.right;
        app.bottom = wp.rcNormalPosition.bottom;
        app.showCmd = wp.showCmd;
        list->push_back(std::move(app));
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    return out;
}

class WorkspaceStore {
public:
    WorkspaceStore() = default;
    explicit WorkspaceStore(const std::wstring& rootOverride) : rootOverride_(rootOverride) {}

    void SetRootForTest(const std::wstring& root) { rootOverride_ = root; }
    std::wstring RootDir() const { return !rootOverride_.empty() ? rootOverride_ : (DataDir() + L"\\Workspaces"); }
    std::wstring FilePath() const { return RootDir() + L"\\workspaces.txt"; }

    std::vector<WorkspaceProfile> LoadAll() const {
        std::vector<WorkspaceProfile> out;
        const std::string raw = ReadText(FilePath());
        if (raw.empty()) return out;
        std::istringstream iss(raw);
        std::string line;
        WorkspaceProfile cur{};
        bool inProfile = false;
        const auto number = [](const std::wstring& field, auto& value) {
            const auto text = WToUtf8(field);
            const auto end = text.data() + text.size();
            const auto parsed = std::from_chars(text.data(), end, value);
            return parsed.ec == std::errc{} && parsed.ptr == end;
        };
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            if (line.rfind("WS|", 0) == 0) {
                if (inProfile) out.push_back(std::move(cur));
                cur = WorkspaceProfile{};
                const auto parts = Split(Utf8ToW(line), L'|');
                inProfile = parts.size() == 4 && number(parts[1], cur.id) && cur.id != 0 &&
                            number(parts[2], cur.createdAt);
                if (inProfile) cur.name = parts[3];
            } else if (line.rfind("APP|", 0) == 0 && inProfile) {
                const auto parts = Split(Utf8ToW(line), L'|');
                if (parts.size() >= 8) {
                    WorkspaceApp a;
                    a.exePath = parts[1];
                    a.exeName = parts[2];
                    if (!number(parts[3],a.left) || !number(parts[4],a.top) ||
                        !number(parts[5],a.right) || !number(parts[6],a.bottom) ||
                        !number(parts[7],a.showCmd) || a.showCmd > SW_MAX ||
                        a.left < -1000000 || a.top < -1000000 || a.right > 1000000 || a.bottom > 1000000 ||
                        a.right <= a.left || a.bottom <= a.top) continue;
                    cur.apps.push_back(std::move(a));
                }
            }
        }
        if (inProfile) out.push_back(std::move(cur));
        return out;
    }

    bool SaveAll(const std::vector<WorkspaceProfile>& list) const {
        EnsureDir(RootDir());
        std::ostringstream oss;
        for (const auto& ws : list) {
            auto name = ws.name;
            for (auto& c : name) if (c == L'|' || c == L'\n' || c == L'\r') c = L' ';
            oss << "WS|" << ws.id << "|" << ws.createdAt << "|" << WToUtf8(name) << "\n";
            for (const auto& a : ws.apps) {
                oss << "APP|" << WToUtf8(a.exePath) << "|" << WToUtf8(a.exeName)
                    << "|" << a.left << "|" << a.top << "|" << a.right << "|" << a.bottom
                    << "|" << a.showCmd << "\n";
            }
        }
        const std::string data = oss.str();
        return WriteAtomic(FilePath(), reinterpret_cast<const uint8_t*>(data.data()), data.size());
    }

    uint64_t SaveProfile(const std::wstring& name, const std::vector<WorkspaceApp>& apps, uint64_t nowSec) {
        auto list = LoadAll();
        uint64_t maxId = 0;
        for (const auto& w : list) if (w.id > maxId) maxId = w.id;
        WorkspaceProfile ws;
        if (maxId == UINT64_MAX) return 0;
        ws.id = maxId + 1;
        ws.name = name.empty() ? L"Workspace" : name;
        ws.createdAt = nowSec;
        ws.apps = apps;
        list.push_back(ws);
        return SaveAll(list) ? ws.id : 0;
    }

    bool DeleteProfile(uint64_t id) {
        auto list = LoadAll();
        for (size_t i = 0; i < list.size(); ++i) {
            if (list[i].id == id) {
                list.erase(list.begin() + i);
                return SaveAll(list);
            }
        }
        return false;
    }

    // Opens the programs of a workspace that are not already running, as the signed-in user (never with AnkhCore's administrator rights).
    // Window positions are recorded in the file but are not re-applied. Returns how many were started; `failed` counts the refusals.
    static int RestoreProfile(const WorkspaceProfile& ws, int* alreadyRunning = nullptr, int* failed = nullptr) {
        int launched = 0, running = 0, bad = 0;
        for (const auto& a : ws.apps) {
            if (WorkspaceIsSystemExe(a.exeName)) continue;
            if (!FileExists(a.exePath)) { ++bad; continue; }
            if (ProcessRunning(a.exeName.c_str())) { ++running; continue; }
            std::wstring why;
            if (LaunchAsSignedInUser(a.exePath, std::wstring(), why)) ++launched; else ++bad;
        }
        if (alreadyRunning) *alreadyRunning = running;
        if (failed) *failed = bad;
        return launched;
    }

private:
    std::wstring rootOverride_;
};

inline WorkspaceStore& WsStore() {
    static WorkspaceStore s;
    return s;
}

} // namespace ak
