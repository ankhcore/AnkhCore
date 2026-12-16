// eng_ramclean.h - 3.3: the memory part of System Care. It asks Windows to trim the working sets of running programs and reports what the
// available memory really did. It closes nothing. It does not promise speed: Windows uses free memory as cache, and a program takes its
// trimmed pages back as soon as it needs them.
#pragma once
#include "base.h"
#include <psapi.h>
#include <tlhelp32.h>
#include <map>

namespace ak {

struct RamState {
    uint64_t total = 0, available = 0;
    uint64_t Used() const { return total > available ? total - available : 0; }
    int UsedPct() const { return total ? static_cast<int>(Used() * 100 / total) : 0; }
};
inline RamState RamNow() {
    MEMORYSTATUSEX m{sizeof(m)};
    RamState r;
    if (GlobalMemoryStatusEx(&m)) { r.total = m.ullTotalPhys; r.available = m.ullAvailPhys; }
    return r;
}

struct RamTrimResult {
    RamState before, after;
    int trimmed = 0, skipped = 0;
    long long Gained() const { return static_cast<long long>(after.available) - static_cast<long long>(before.available); }
};
// Only what was measured. A measurement that did not grow is said to be so.
inline std::wstring RamResultText(const RamTrimResult& r) {
    const long long g = r.Gained();
    std::wstring t = L"Available memory: " + FormatBytes(r.before.available) + L" before, " + FormatBytes(r.after.available) + L" after";
    t += g > (16LL << 20) ? L" (" + FormatBytes(static_cast<uint64_t>(g)) + L" more)." : L" (no real gain).";
    t += L" " + std::to_wstring(r.trimmed) + L" program(s) trimmed, " + std::to_wstring(r.skipped) + L" left alone. Nothing was closed.";
    return t;
}
// Windows' own core processes are never touched.
inline bool RamIsCore(const std::wstring& exe) {
    static const wchar_t* const core[] = {L"system", L"registry", L"memory compression", L"secure system", L"smss.exe", L"csrss.exe", L"wininit.exe", L"winlogon.exe", L"services.exe", L"lsass.exe", L"lsaiso.exe", L"fontdrvhost.exe", L"dwm.exe", L"msmpeng.exe", L"audiodg.exe"};
    const std::wstring l = Lower(exe);
    for (const wchar_t* c : core) if (l == c) return true;
    return false;
}

inline RamTrimResult RamTrimWorkingSets() {
    RamTrimResult r;
    r.before = RamNow();
    if (kTestBuild) { TestRefused(L"trim working sets"); r.after = RamNow(); return r; }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{sizeof(pe)};
        for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
            if (pe.th32ProcessID <= 4 || pe.th32ProcessID == GetCurrentProcessId() || RamIsCore(pe.szExeFile)) { ++r.skipped; continue; }
            HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_QUOTA, FALSE, pe.th32ProcessID);
            if (!h) { ++r.skipped; continue; }
            if (K32EmptyWorkingSet(h)) ++r.trimmed; else ++r.skipped;
            CloseHandle(h);
        }
        CloseHandle(snap);
    }
    Sleep(1200);   // let Windows account for the released pages before measuring again
    r.after = RamNow();
    return r;
}

struct RamUser { std::wstring name; uint64_t bytes = 0; int processes = 0; };
// The programs using the most memory, their processes added together. Pure over the raw list.
inline std::vector<RamUser> RamTopUsers(const std::vector<std::pair<std::wstring, uint64_t>>& processes, size_t count) {
    std::map<std::wstring, RamUser> by;
    for (const auto& p : processes) { RamUser& u = by[Lower(p.first)]; if (u.name.empty()) u.name = p.first; u.bytes += p.second; ++u.processes; }
    std::vector<RamUser> out;
    for (auto& kv : by) out.push_back(kv.second);
    std::stable_sort(out.begin(), out.end(), [](const RamUser& a, const RamUser& b) { return a.bytes > b.bytes; });
    if (out.size() > count) out.resize(count);
    return out;
}
inline std::vector<RamUser> RamReadTopUsers(size_t count) {
    std::vector<std::pair<std::wstring, uint64_t>> list;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{sizeof(pe)};
        for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
            if (pe.th32ProcessID <= 4 || RamIsCore(pe.szExeFile)) continue;
            HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
            if (!h) continue;
            PROCESS_MEMORY_COUNTERS m{sizeof(m)};
            if (K32GetProcessMemoryInfo(h, &m, sizeof(m))) list.push_back({pe.szExeFile, m.WorkingSetSize});
            CloseHandle(h);
        }
        CloseHandle(snap);
    }
    return RamTopUsers(list, count);
}

}  // namespace ak
