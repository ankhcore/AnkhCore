// AnkhCore — Dynamic Foreground CPU Boost & Background EcoQoS Governor
// Standalone module (zero conflict with core UI/app files).
// Uses Win32 SetProcessInformation(ProcessPowerThrottling + ProcessMemoryPriority),
// ntdll ProcessIoPriority, and SetPriorityClass to give active foreground apps
// full P-core + I/O + memory priority while shifting idle background apps to EcoQoS.
#pragma once
#include "base.h"
#include <unordered_map>
#include <unordered_set>

namespace ak {

#ifndef PROCESS_POWER_THROTTLING_CURRENT_VERSION
#define PROCESS_POWER_THROTTLING_CURRENT_VERSION 1
#endif
#ifndef PROCESS_POWER_THROTTLING_EXECUTION_SPEED
#define PROCESS_POWER_THROTTLING_EXECUTION_SPEED 0x1
#endif
#ifndef PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION
#define PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION 0x4
#endif

struct CpuGovConfig {
    bool enabled = false;
    bool boostForeground = true;          // Opt foreground out of EcoQoS + AboveNormal priority
    bool throttleBackground = true;       // Put non-whitelisted background apps into EcoQoS + BelowNormal
    bool manageIoAndMemory = true;        // Also adjust I/O and Memory priority
    bool throttleTimersInBg = true;       // Ignore high-res timer requests from throttled bg apps
    DWORD foregroundPriority = ABOVE_NORMAL_PRIORITY_CLASS;
    DWORD gameBoostPriority = HIGH_PRIORITY_CLASS;
    DWORD backgroundPriority = BELOW_NORMAL_PRIORITY_CLASS;
};

struct CpuGovProcessState {
    DWORD pid = 0;
    std::wstring exeName;
    DWORD originalPriority = NORMAL_PRIORITY_CLASS;
    uint64_t createdAt = 0;                 // with the pid: still the same process even if the pid is reused
    ULONG originalMemoryPriority = 5;
    ULONG originalIoPriority = 2;
    bool isBoosted = false;
    bool isThrottled = false;
};

struct CpuGovStats {
    size_t managedCount = 0;
    size_t boostedCount = 0;
    size_t throttledCount = 0;
    DWORD currentForegroundPid = 0;
    std::wstring currentForegroundExe;
};

class CpuGovernor {
public:
    CpuGovernor() { InitDefaultWhitelist(); }
    ~CpuGovernor() { RestoreAll(); }

    void SetConfig(const CpuGovConfig& cfg) {
        const bool wasEnabled = cfg_.enabled;
        cfg_ = cfg;
        if (wasEnabled && !cfg_.enabled) {
            RestoreAll();
        }
    }
    const CpuGovConfig& Config() const { return cfg_; }

    void AddWhitelist(const std::wstring& exeName) {
        if (!exeName.empty()) whitelist_.insert(Lower(exeName));
    }

    void RemoveWhitelist(const std::wstring& exeName) {
        whitelist_.erase(Lower(exeName));
    }

    bool IsWhitelisted(const std::wstring& exeName) const {
        if (exeName.empty()) return true;
        return whitelist_.count(Lower(exeName)) > 0;
    }

    void AddGameBoostApp(const std::wstring& exeName) {
        if (!exeName.empty()) gameBoostApps_.insert(Lower(exeName));
    }

    bool IsGameBoostApp(const std::wstring& exeName) const {
        if (exeName.empty()) return false;
        return gameBoostApps_.count(Lower(exeName)) > 0;
    }

    // Pure helper: resolves process executable basename from PID.
    static std::wstring QueryProcessExeName(DWORD pid) {
        if (pid <= 4) return L"System";
        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnap == INVALID_HANDLE_VALUE) return {};
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        std::wstring result;
        if (Process32FirstW(hSnap, &pe)) {
            do {
                if (pe.th32ProcessID == pid) {
                    result = pe.szExeFile;
                    break;
                }
            } while (Process32NextW(hSnap, &pe));
        }
        CloseHandle(hSnap);
        return result;
    }

    // Applies or clears EcoQoS (Efficiency Mode + optional timer throttling) on a process handle.
    static bool SetProcessEcoQoS(HANDLE hProc, bool enable, bool ignoreTimers = true) {
        if (!hProc) return false;
        PROCESS_POWER_THROTTLING_STATE state{};
        state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        ULONG mask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        if (ignoreTimers) mask |= PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
        state.ControlMask = mask;
        state.StateMask = enable ? mask : 0;
        return SetProcessInformation(hProc, ProcessPowerThrottling, &state, sizeof(state)) != FALSE;
    }

    // Sets Windows Memory Priority (5 = Normal, 2 = Low).
    static bool SetProcessMemPriority(HANDLE hProc, ULONG priority) {
        if (!hProc) return false;
        MEMORY_PRIORITY_INFORMATION memPrio{};
        memPrio.MemoryPriority = priority;
        return SetProcessInformation(hProc, ProcessMemoryPriority, &memPrio, sizeof(memPrio)) != FALSE;
    }

    // Sets Windows I/O Priority via ntdll!NtSetInformationProcess (ProcessIoPriority = 33).
    // ioPrio: 0 = VeryLow, 1 = Low, 2 = Normal.
    static bool SetProcessIoPriority(HANDLE hProc, ULONG ioPrio) {
        if (!hProc) return false;
        using FnNtSetInfo = LONG(NTAPI*)(HANDLE, ULONG, PVOID, ULONG);
        static FnNtSetInfo fn = []() -> FnNtSetInfo {
            HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
            return ntdll ? reinterpret_cast<FnNtSetInfo>(GetProcAddress(ntdll, "NtSetInformationProcess")) : nullptr;
        }();
        if (!fn) return false;
        constexpr ULONG kProcessIoPriority = 33;
        return fn(hProc, kProcessIoPriority, &ioPrio, sizeof(ioPrio)) >= 0;
    }

    // Called when foreground window changes (from SetWinEventHook or Tick).
    bool OnForegroundWindow(HWND hwnd) {
        if (!cfg_.enabled || !hwnd) return false;
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == 0) return false;
        return OnForegroundPid(pid);
    }

    bool OnForegroundPid(DWORD newFgPid) {
        if (!cfg_.enabled || newFgPid <= 4) return false;
        if (newFgPid == fgPid_) return true;

        const DWORD prevFgPid = fgPid_;
        fgPid_ = newFgPid;
        fgExe_ = QueryProcessExeName(newFgPid);

        // A browser or editor is many processes with one name: none of the foreground program's own may stay throttled.
        std::vector<DWORD> family;
        for (const auto& kv : managed_) if (kv.second.isThrottled && Lower(kv.second.exeName) == Lower(fgExe_)) family.push_back(kv.first);
        for (DWORD pid : family) RestoreProcess(pid);

        // 1. Demote previous foreground process if eligible
        if (prevFgPid > 4 && prevFgPid != newFgPid) {
            const std::wstring prevExe = QueryProcessExeName(prevFgPid);
            if (!prevExe.empty() && !IsWhitelisted(prevExe) && cfg_.throttleBackground && Lower(prevExe) != Lower(fgExe_) && SameSession(prevFgPid)) {
                ApplyState(prevFgPid, prevExe, false, true);
            } else {
                RestoreProcess(prevFgPid);
            }
        }

        // 2. Boost new foreground process (unless critical system shell)
        if (!fgExe_.empty() && cfg_.boostForeground) {
            if (IsSystemCritical(fgExe_)) return true;
            ApplyState(newFgPid, fgExe_, true, false);
        }
        return true;
    }

    // Periodic sweep: throttles pre-existing background processes and prunes dead PIDs.
    size_t SweepBackgroundProcesses() {
        if (!cfg_.enabled) return 0;

        // Prune exited PIDs first
        for (auto it = managed_.begin(); it != managed_.end();) {
            HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, it->first);
            if (!h) {
                it = managed_.erase(it);
            } else {
                const bool alive = (WaitForSingleObject(h, 0) == WAIT_TIMEOUT);
                CloseHandle(h);
                it = alive ? std::next(it) : managed_.erase(it);
            }
        }

        if (!cfg_.throttleBackground) return 0;

        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnap == INVALID_HANDLE_VALUE) return 0;

        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        size_t newlyThrottled = 0;
        const DWORD selfPid = GetCurrentProcessId();

        if (Process32FirstW(hSnap, &pe)) {
            do {
                const DWORD pid = pe.th32ProcessID;
                if (pid <= 4 || pid == fgPid_ || pid == selfPid) continue;
                const std::wstring exe = pe.szExeFile;
                if (IsWhitelisted(exe)) continue;
                if (!fgExe_.empty() && Lower(exe) == Lower(fgExe_)) continue;
                if (!SameSession(pid)) continue;   // never services or other users' processes
                auto it = managed_.find(pid);
                if (it != managed_.end() && it->second.isThrottled) continue;
                if (ApplyState(pid, exe, false, true)) ++newlyThrottled;
            } while (Process32NextW(hSnap, &pe));
        }
        CloseHandle(hSnap);
        return newlyThrottled;
    }

    // Restores all processes we touched back to their original priority and clears EcoQoS.
    void RestoreAll() {
        std::vector<DWORD> pids;
        pids.reserve(managed_.size());
        for (const auto& kv : managed_) pids.push_back(kv.first);
        for (DWORD pid : pids) RestoreProcess(pid);
        managed_.clear();
        fgPid_ = 0;
        fgExe_.clear();
    }

    CpuGovStats Stats() const {
        CpuGovStats s{};
        s.managedCount = managed_.size();
        s.currentForegroundPid = fgPid_;
        s.currentForegroundExe = fgExe_;
        for (const auto& kv : managed_) {
            if (kv.second.isBoosted) ++s.boostedCount;
            if (kv.second.isThrottled) ++s.throttledCount;
        }
        return s;
    }

private:
    static bool IsSystemCritical(const std::wstring& exeName) {
        const std::wstring lo = Lower(exeName);
        return lo == L"system" || lo == L"smss.exe" || lo == L"csrss.exe" ||
               lo == L"wininit.exe" || lo == L"services.exe" || lo == L"lsass.exe" ||
               lo == L"svchost.exe" || lo == L"dwm.exe" || lo == L"winlogon.exe";
    }

    void InitDefaultWhitelist() {
        const wchar_t* defaults[] = {
            L"system", L"smss.exe", L"csrss.exe", L"wininit.exe", L"services.exe",
            L"lsass.exe", L"svchost.exe", L"dwm.exe", L"winlogon.exe", L"explorer.exe",
            L"audiodg.exe", L"ankhcore.exe", L"ankhsensors.exe", L"windhawk.exe",
            L"discord.exe", L"spotify.exe", L"obs64.exe", L"taskmgr.exe",
            L"msmpeng.exe", L"shellexperiencehost.exe", L"startmenuexperiencehost.exe",
            L"ctfmon.exe", L"textinputhost.exe", L"sihost.exe", L"fontdrvhost.exe", L"runtimebroker.exe",
            L"windhawk-ui.exe", L"windhawk-mod.exe", L"hwinfo64.exe"
        };
        for (const wchar_t* name : defaults) whitelist_.insert(name);
    }

    static bool SameSession(DWORD pid) {
        DWORD mine = 0, theirs = 0;
        return ProcessIdToSessionId(GetCurrentProcessId(), &mine) && ProcessIdToSessionId(pid, &theirs) && mine == theirs;
    }
    static uint64_t CreationTime(HANDLE h) {
        FILETIME c{}, e{}, k{}, u{};
        if (!GetProcessTimes(h, &c, &e, &k, &u)) return 0;
        return (static_cast<uint64_t>(c.dwHighDateTime) << 32) | c.dwLowDateTime;
    }
    static ULONG QueryMemPriority(HANDLE h) {
        MEMORY_PRIORITY_INFORMATION m{};
        return GetProcessInformation(h, ProcessMemoryPriority, &m, sizeof(m)) ? m.MemoryPriority : MEMORY_PRIORITY_NORMAL;
    }
    static ULONG QueryIoPriority(HANDLE h) {
        using Fn = LONG(NTAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
        const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        const auto fn = ntdll ? reinterpret_cast<Fn>(GetProcAddress(ntdll, "NtQueryInformationProcess")) : nullptr;
        ULONG v = 2;
        return fn && fn(h, 33, &v, sizeof(v), nullptr) >= 0 ? v : 2;
    }
    // Hands power throttling back to Windows (ControlMask 0). A control bit with state 0 would pin the process to full speed.
    static void ReleasePowerThrottling(HANDLE h) {
        PROCESS_POWER_THROTTLING_STATE st{};
        st.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        SetProcessInformation(h, ProcessPowerThrottling, &st, sizeof(st));
    }

    bool ApplyState(DWORD pid, const std::wstring& exeName, bool boost, bool throttle) {
        HANDLE hProc = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!hProc) return false;

        const uint64_t born = CreationTime(hProc);
        auto it = managed_.find(pid);
        if (it != managed_.end() && it->second.createdAt != born) { managed_.erase(it); it = managed_.end(); }
        if (it == managed_.end()) {
            CpuGovProcessState st{};
            st.pid = pid;
            st.exeName = exeName;
            st.createdAt = born;
            const DWORD orig = GetPriorityClass(hProc);
            st.originalPriority = (orig != 0) ? orig : NORMAL_PRIORITY_CLASS;
            st.originalMemoryPriority = QueryMemPriority(hProc);
            st.originalIoPriority = QueryIoPriority(hProc);
            // a priority somebody chose (Idle, High, Realtime...) is left alone in the background
            if (throttle && st.originalPriority != NORMAL_PRIORITY_CLASS) { CloseHandle(hProc); return false; }
            it = managed_.emplace(pid, std::move(st)).first;
        }
        const bool normal = it->second.originalPriority == NORMAL_PRIORITY_CLASS;
        if (throttle && !normal) { CloseHandle(hProc); return false; }

        if (boost) {
            SetProcessEcoQoS(hProc, false, cfg_.throttleTimersInBg);
            if (normal) SetPriorityClass(hProc, IsGameBoostApp(exeName) ? cfg_.gameBoostPriority : cfg_.foregroundPriority);
            if (cfg_.manageIoAndMemory) {
                SetProcessMemPriority(hProc, it->second.originalMemoryPriority);
                SetProcessIoPriority(hProc, it->second.originalIoPriority);
            }
            it->second.isBoosted = true;
            it->second.isThrottled = false;
        } else if (throttle) {
            SetProcessEcoQoS(hProc, true, cfg_.throttleTimersInBg);
            SetPriorityClass(hProc, cfg_.backgroundPriority);
            if (cfg_.manageIoAndMemory) {
                SetProcessMemPriority(hProc, MEMORY_PRIORITY_LOW);
                SetProcessIoPriority(hProc, 1); // Low I/O
            }
            it->second.isBoosted = false;
            it->second.isThrottled = true;
        }

        CloseHandle(hProc);
        return true;
    }

    void RestoreProcess(DWORD pid) {
        auto it = managed_.find(pid);
        if (it == managed_.end()) return;
        HANDLE hProc = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hProc) {
            if (CreationTime(hProc) == it->second.createdAt) {
                ReleasePowerThrottling(hProc);
                SetPriorityClass(hProc, it->second.originalPriority);
                if (cfg_.manageIoAndMemory) {
                    SetProcessMemPriority(hProc, it->second.originalMemoryPriority);
                    SetProcessIoPriority(hProc, it->second.originalIoPriority);
                }
            }
            CloseHandle(hProc);
        }
        managed_.erase(it);
    }

    CpuGovConfig cfg_{};
    std::unordered_set<std::wstring> whitelist_;
    std::unordered_set<std::wstring> gameBoostApps_;
    std::unordered_map<DWORD, CpuGovProcessState> managed_;
    DWORD fgPid_ = 0;
    std::wstring fgExe_;
};

} // namespace ak
