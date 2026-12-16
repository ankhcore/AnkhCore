// AnkhCore 3.1 utilities - File Unlocker: which programs are using a file (Windows Restart Manager), ask them to close, or end one
// after an explicit confirmation. Windows, security, service and AnkhCore processes are never ended (rules of eng_procintel.h).
#pragma once
#include "util_core.h"
#include "../eng_procintel.h"
#include <restartmanager.h>
#pragma comment(lib, "rstrtmgr.lib")

namespace ak::util {

struct LockHolder {
    DWORD pid = 0;
    uint64_t started = 0;            // process start time: tells a reused PID apart from the process that was listed
    std::wstring appName, exeName, path, service;
    std::wstring protectionReason;
    bool canClose = false;           // may be asked to close
    bool canEnd = false;             // may be ended, after a confirmation
    bool caution = false;            // ending needs a stronger warning (anti-cheat, virtual machine)
};
struct LockReport {
    std::wstring error;
    std::vector<LockHolder> holders;
    size_t checkedFiles = 0;
    bool truncated = false;          // a folder held more files than were checked
};
constexpr size_t kMaxLockFiles = 2000;

inline uint64_t ProcessStartTime(HANDLE h) {
    FILETIME c{}, e{}, k{}, u{};
    return GetProcessTimes(h, &c, &e, &k, &u) ? (static_cast<uint64_t>(c.dwHighDateTime) << 32) | c.dwLowDateTime : 0;
}
// `context` decides what is protected; the live one is ProcContextLive().
inline LockReport FindLockers(const std::wstring& target, const ProcContext& context, const std::atomic<bool>* cancel = nullptr) {
    LockReport r;
    const std::wstring full = FullPath(target);
    const DWORD attr = full.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(Long(full).c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) { r.error = L"The file or folder does not exist."; return r; }
    std::vector<std::wstring> files;
    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        // Windows reports users of files, not of folders: check the files inside.
        std::atomic<bool> stop{ false };
        WalkOptions w; w.includeHidden = true; w.includeSystem = true;
        Walk(full, w, [&](const WalkFile& f) {
            if (files.size() < kMaxLockFiles) files.push_back(f.path); else { r.truncated = true; stop = true; }
            if (Cancelled(cancel)) stop = true;
        }, &stop);
        if (Cancelled(cancel)) { r.error = L"Cancelled."; return r; }
    } else files.push_back(full);
    r.checkedFiles = files.size();
    if (files.empty()) return r;

    DWORD session = 0;
    wchar_t key[CCH_RM_SESSION_KEY + 1]{};
    if (RmStartSession(&session, 0, key) != ERROR_SUCCESS) { r.error = L"Windows could not start the lock check."; return r; }
    std::vector<const wchar_t*> names;
    for (const auto& f : files) names.push_back(f.c_str());
    std::vector<RM_PROCESS_INFO> info;
    DWORD rc = RmRegisterResources(session, static_cast<UINT>(names.size()), names.data(), 0, nullptr, 0, nullptr);
    if (rc == ERROR_SUCCESS) {
        UINT needed = 0, count = 0; DWORD reasons = 0;
        for (int attempt = 0; attempt < 5; ++attempt) {
            rc = RmGetList(session, &needed, &count, info.empty() ? nullptr : info.data(), &reasons);
            if (rc != ERROR_MORE_DATA) break;
            info.resize(needed + 4); count = static_cast<UINT>(info.size());
        }
        info.resize(rc == ERROR_SUCCESS ? count : 0);
    }
    RmEndSession(session);
    if (rc != ERROR_SUCCESS) { r.error = L"Windows could not list the programs using it (error " + std::to_wstring(rc) + L")."; return r; }

    std::set<DWORD> selfTree;
    const std::vector<ProcRaw> all = ProcCollectLive();
    const ProcInventory inv = ProcBuildInventory(all, context);
    for (const auto& i : info) {
        LockHolder h;
        h.pid = i.Process.dwProcessId;
        h.started = (static_cast<uint64_t>(i.Process.ProcessStartTime.dwHighDateTime) << 32) | i.Process.ProcessStartTime.dwLowDateTime;
        h.appName = i.strAppName; h.service = i.strServiceShortName;
        bool found = false;
        for (const auto& e : inv.entries) {
            if (e.raw.pid != h.pid) continue;
            found = true;
            h.exeName = e.raw.name; h.path = e.raw.path; h.protectionReason = e.reason;
            h.canEnd = e.prot != ProcProtection::Protected;
            h.caution = e.prot == ProcProtection::Caution;
            break;
        }
        if (!found) h.protectionReason = L"The process could not be identified.";
        // What Windows itself calls a service, the shell or critical is never closed or ended from here.
        if (i.ApplicationType == RmService || i.ApplicationType == RmExplorer || i.ApplicationType == RmCritical || !h.service.empty()) {
            h.canEnd = false;
            h.protectionReason = i.ApplicationType == RmExplorer ? L"File Explorer: close its window on this folder instead."
                               : L"A Windows service or critical process.";
        }
        h.canClose = h.canEnd;
        r.holders.push_back(std::move(h));
    }
    return r;
}
// A handle to the SAME process that was listed (never a newer one that got its PID).
inline HANDLE OpenListedProcess(const LockHolder& h, DWORD access) {
    HANDLE p = OpenProcess(access | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, h.pid);
    if (p && (!h.started || ProcessStartTime(p) != h.started)) { CloseHandle(p); p = nullptr; }
    return p;
}
// Posts the same request as clicking the window's close button, so the program can ask to save. Returns why nothing was asked.
inline std::wstring AskToClose(const LockHolder& h) {
    if (!h.canClose) return L"This process is protected: " + h.protectionReason;
    if (kTestBuild) { TestRefused(L"close process " + h.exeName); return L"Refused in the test build."; }
    HANDLE p = OpenListedProcess(h, 0);
    if (!p) return L"The process has already ended, or cannot be opened. Refresh the list.";
    CloseHandle(p);
    struct Ctx { DWORD pid; int asked; } ctx{ h.pid, 0 };
    EnumWindows([](HWND w, LPARAM l) -> BOOL {
        auto* c = reinterpret_cast<Ctx*>(l);
        DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
        if (pid == c->pid && IsWindowVisible(w) && !GetWindow(w, GW_OWNER) && PostMessageW(w, WM_CLOSE, 0, 0)) ++c->asked;
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
    return ctx.asked ? std::wstring() : std::wstring(L"The program has no window to close.");
}
// `confirmed` must come from a dialog that named this process. Unsaved work in it is lost.
inline std::wstring EndLocker(const LockHolder& h, bool confirmed) {
    if (!h.canEnd) return L"This process is protected: " + h.protectionReason;
    if (!confirmed) return L"Ending a process needs a confirmation.";
    if (kTestBuild) { TestRefused(L"end process " + h.exeName); return L"Refused in the test build."; }
    HANDLE p = OpenListedProcess(h, PROCESS_TERMINATE | SYNCHRONIZE);
    if (!p) return L"The process has already ended, or Windows denies access to it. Refresh the list.";
    const bool ok = TerminateProcess(p, 1) && WaitForSingleObject(p, 5000) == WAIT_OBJECT_0;
    CloseHandle(p);
    return ok ? std::wstring() : std::wstring(L"Windows could not end the process.");
}

}  // namespace ak::util
