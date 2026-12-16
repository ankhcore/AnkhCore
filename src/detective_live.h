// detective_live.h - 3.9.0: System Detective, the live part. Gathers the readings (worker thread), asks eng_detective.h what they show.
// Reads only: it ends nothing, stops nothing, changes nothing. Included from app.cpp before the Anubis chat (he can run it by request).
#pragma once
#include "eng_detective.h"
#include <winsvc.h>

std::mutex g_detMx;
ak::DetReport g_detReport; bool g_detHave = false; std::atomic<bool> g_detBusy{false};

// Worker thread. The same facts the Watch uses, taken once, on request.
// Snapshot UI-owned readings before dispatch. A worker must never read a partially updated frame.
inline ak::DetFacts DetectiveFrame() {
    ak::DetFacts f;
    if (!ak::RecentFrame(GetTickCount64(),g_lastFrameMs)) return f;
    const auto& u = g_usage;
    if (u.ramTotal && u.ramUsed<=u.ramTotal) {
        f.ram=100.0*static_cast<double>(u.ramUsed)/u.ramTotal;
        f.ramTotal=u.ramTotal;
    }
    if (u.cpu>=0 && u.cpu<=100) f.cpu=u.cpu;
    if (u.diskTotal && u.diskFree<=u.diskTotal) f.diskFreePct=100.0*static_cast<double>(u.diskFree)/u.diskTotal;
    if (g_read.present && g_read.cpuTemp>=1 && g_read.cpuTemp<=150) f.cpuTemp=g_read.cpuTemp;
    return f;
}
inline ak::DetFacts DetectiveCollect(ak::DetFacts f) {
    f.uptimeMs = GetTickCount64();
    for (const RamUser& r : RamReadTopUsers(5)) f.topMemory.push_back({r.name, r.bytes});
    try {
        std::vector<ak::WatchHung> hung;
        EnumWindows([](HWND h, LPARAM l) -> BOOL {
            if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER) || !IsHungAppWindow(h)) return TRUE;
            DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
            std::wstring name = L"A program";
            if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { wchar_t b[MAX_PATH * 2]{}; DWORD n = static_cast<DWORD>(std::size(b)); if (QueryFullProcessImageNameW(p, 0, b, &n)) name = NameOf(b); CloseHandle(p); }
            reinterpret_cast<std::vector<ak::WatchHung>*>(l)->push_back({pid, name});
            return TRUE;
        }, reinterpret_cast<LPARAM>(&hung));
        hung = ak::WatchHungUnique(hung, GetCurrentProcessId());
        f.hungWindows = static_cast<int>(hung.size());
        for (const auto& h : hung) f.hungNames.push_back(h.name);
    } catch (...) { f.hungWindows = -1; }
    if (SC_HANDLE sc = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT)) {
        for (const std::wstring& name : ak::WatchCriticalServices()) {
            SC_HANDLE sv = OpenServiceW(sc, name.c_str(), SERVICE_QUERY_CONFIG | SERVICE_QUERY_STATUS);
            if (!sv) continue;
            SERVICE_STATUS_PROCESS st{}; DWORD need = 0, need2 = 0; unsigned start = 0; std::vector<BYTE> buf(1024);
            if (QueryServiceConfigW(sv, reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buf.data()), static_cast<DWORD>(buf.size()), &need2)) start = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buf.data())->dwStartType;
            if (QueryServiceStatusEx(sv, SC_STATUS_PROCESS_INFO, reinterpret_cast<LPBYTE>(&st), sizeof(st), &need) && ak::WatchServiceDown(start, st.dwCurrentState)) f.servicesDown.push_back(name);
            CloseServiceHandle(sv);
        }
        CloseServiceHandle(sc);
        f.servicesChecked = true;
    }
    return f;
}

// Runs the analysis on a worker; the page shows g_detReport when it is ready.
inline void DetectiveStart() {
    if (g_detBusy.exchange(true)) return;
    std::thread([facts=DetectiveFrame()] {
        try { const ak::DetReport r = ak::DetectiveAnalyze(DetectiveCollect(facts)); std::lock_guard<std::mutex> lk(g_detMx); g_detReport = r; g_detHave = true; } catch (...) {}
        g_detBusy = false;
        if (g_wnd && !g_quitting) PostMessageW(g_wnd, WM_ICONUI, 0, 0);
    }).detach();
}
// Anubis: the same answer in words (worker thread).
inline std::wstring DetectiveText(const ak::DetFacts& facts,bool ar) {
    const auto report=ak::DetectiveAnalyze(DetectiveCollect(facts));
    { std::lock_guard<std::mutex> lk(g_detMx); g_detReport=report; g_detHave=true; }
    return ar ? ak::DetSpeech(report) : ak::DetEnglish(report);
}
