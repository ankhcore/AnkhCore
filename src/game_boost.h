// game_boost.h - 4.1.0.3 (owner): Game Mode. One press on, one press back.
// On: the Sidebar and Mini close, heavy background programs are closed (politely first), services a game has no use for
// are paused, High performance power plan, Windows Game Mode, no pop-ups. Off: all of it comes back.
// Never touched: fans, antivirus and firewall, network, audio, Smart Card services, the Magic Engine, game launchers.
// Included from profiles_live.h.
#pragma once
#include <tlhelp32.h>
#include "game_boost_session.h"

inline GameBoostCloseSession g_boostCloseSession;

inline bool GameBoostActive() { return Cfg().Bool(L"boost.on", false); }

struct BoostApp { std::wstring exe, path; std::vector<DWORD> pids; SIZE_T mem = 0; };

// Services that only run background chores. Only the ones that were running are started again.
inline const std::vector<const wchar_t*>& BoostServices() {
    static const std::vector<const wchar_t*> v = {L"SysMain", L"WSearch", L"wuauserv", L"BITS", L"DoSvc", L"DiagTrack", L"dmwappushservice",
                                                  L"Spooler", L"MapsBroker", L"WerSvc", L"Fax", L"RetailDemo", L"RemoteRegistry", L"WMPNetworkSvc"};
    return v;
}

inline bool BoostService(const wchar_t* name, bool start) {
    SC_HANDLE m = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT); if (!m) return false;
    bool done = false;
    if (SC_HANDLE s = OpenServiceW(m, name, SERVICE_QUERY_STATUS | SERVICE_START | SERVICE_STOP)) {
        constexpr DWORD kTransitionTimeoutMs = 15000;
        auto state = [&]() -> DWORD { SERVICE_STATUS st{}; return QueryServiceStatus(s, &st) ? st.dwCurrentState : 0; };
        auto waitFor = [&](DWORD wanted) {
            return GameBoostWaitForState(wanted, kTransitionTimeoutMs, state,
                [](uint32_t v) { return v == SERVICE_START_PENDING || v == SERVICE_STOP_PENDING || v == SERVICE_CONTINUE_PENDING || v == SERVICE_PAUSE_PENDING; },
                [] { return GetTickCount64(); }, [](uint32_t ms) { Sleep(ms); });
        };
        if (start) {
            DWORD current = state();
            if (current == SERVICE_RUNNING) done = true;
            else if (current == SERVICE_START_PENDING || current == SERVICE_CONTINUE_PENDING) done = waitFor(SERVICE_RUNNING);
            else if (current == SERVICE_STOP_PENDING && waitFor(SERVICE_STOPPED)) current = SERVICE_STOPPED;
            if (!done && current == SERVICE_STOPPED) {
                const BOOL accepted = StartServiceW(s, 0, nullptr);
                if (accepted || GetLastError() == ERROR_SERVICE_ALREADY_RUNNING) done = waitFor(SERVICE_RUNNING);
            }
        } else {
            DWORD current = state();
            if (current == SERVICE_STOPPED) done = true;
            else if (current == SERVICE_STOP_PENDING) done = waitFor(SERVICE_STOPPED);
            else {
                if (current == SERVICE_START_PENDING || current == SERVICE_CONTINUE_PENDING) {
                    current = waitFor(SERVICE_RUNNING) ? SERVICE_RUNNING : 0;
                }
                if (current == SERVICE_RUNNING) {
                    SERVICE_STATUS st{};
                    const BOOL accepted = ControlService(s, SERVICE_CONTROL_STOP, &st);
                    if (accepted || GetLastError() == ERROR_SERVICE_NOT_ACTIVE) done = waitFor(SERVICE_STOPPED);
                }
            }
        }
        CloseServiceHandle(s);
    }
    CloseServiceHandle(m);
    return done;
}

// Programs Game Mode leaves alone whatever the person chose (matched as the start of the file name).
inline bool BoostProtected(const std::wstring& exe, const std::wstring& path) {
    static const wchar_t* const keep[] = {L"explorer", L"ankh", L"windhawk", L"ptah", L"nbfc", L"fancontrol", L"steam", L"epicgames", L"epicwebhelper",
        L"battle.net", L"agent.exe", L"riot", L"vgc", L"vgtray", L"easyanticheat", L"beservice", L"eadesktop", L"eabackground", L"ubisoft", L"upc.exe",
        L"galaxyclient", L"xbox", L"gamingservices", L"gamebar", L"discord", L"obs", L"nvidia", L"nvcontainer", L"nvdisplay", L"amd", L"radeon",
        L"igfx", L"intel", L"rtk", L"realtek", L"audiodg", L"nahimic", L"msiafterburner", L"rtss", L"hwinfo", L"securityhealth", L"msmpeng", L"avp", L"avast", L"avg", L"mbam"};
    for (const wchar_t* k : keep) if (exe.rfind(k, 0) == 0) return true;
    const std::wstring p = Lower(path);
    return p.find(L"\\steamapps\\") != std::wstring::npos || p.find(L"anticheat") != std::wstring::npos || p.find(L"\\ankhcore") != std::wstring::npos;
}

// The person's own programs that are heavy enough to matter (or known background hogs), biggest first.
inline std::vector<BoostApp> BoostHeavyApps() {
    std::map<std::wstring, BoostApp> by;
    wchar_t win[MAX_PATH]{}; GetWindowsDirectoryW(win, MAX_PATH);
    const std::wstring winDir = Lower(win) + L"\\";
    DWORD mySession = 0, front = 0; ProcessIdToSessionId(GetCurrentProcessId(), &mySession);
    GetWindowThreadProcessId(GetForegroundWindow(), &front);
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (snap == INVALID_HANDLE_VALUE) return {};
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
        DWORD session = 0;
        if (pe.th32ProcessID == GetCurrentProcessId() || !ProcessIdToSessionId(pe.th32ProcessID, &session) || session != mySession) continue;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID); if (!p) continue;
        wchar_t full[MAX_PATH * 2]{}; DWORD len = MAX_PATH * 2;
        PROCESS_MEMORY_COUNTERS mc{};
        if (QueryFullProcessImageNameW(p, 0, full, &len) && Lower(full).rfind(winDir, 0) != 0) {
            const std::wstring exe = Lower(pe.szExeFile);
            if (!BoostProtected(exe, full)) {
                BoostApp& a = by[exe];
                a.exe = exe; if (a.path.empty()) a.path = full;
                a.pids.push_back(pe.th32ProcessID);
                if (GetProcessMemoryInfo(p, &mc, sizeof(mc))) a.mem += mc.WorkingSetSize;
            }
        }
        CloseHandle(p);
    }
    CloseHandle(snap);
    static const wchar_t* const hogs[] = {L"onedrive", L"teams", L"ms-teams", L"skype", L"dropbox", L"googledrive", L"adobe", L"creative cloud", L"ccxprocess"};
    std::vector<BoostApp> out;
    for (auto& kv : by) {
        BoostApp& a = kv.second;
        bool hog = false; for (const wchar_t* h : hogs) if (a.exe.rfind(h, 0) == 0) hog = true;
        const bool inFront = std::find(a.pids.begin(), a.pids.end(), front) != a.pids.end();
        if (!inFront && (hog || a.mem >= 120ull * 1024 * 1024)) out.push_back(a);
    }
    std::sort(out.begin(), out.end(), [](const BoostApp& a, const BoostApp& b) { return a.mem > b.mem; });
    return out;
}

inline bool BoostKept(const std::wstring& exe) { return Cfg().Str(L"boost.keep", L"").find(L"|" + exe + L"|") != std::wstring::npos; }
inline void BoostKeep(const std::wstring& exe, bool keep) {
    std::wstring v = Cfg().Str(L"boost.keep", L"");
    const std::wstring tag = L"|" + exe + L"|";
    const size_t at = v.find(tag);
    if (keep && at == std::wstring::npos) v += tag;
    if (!keep && at != std::wstring::npos) v.erase(at, tag.size());
    Cfg().SetStr(L"boost.keep", v); Cfg().Save();
}

struct BoostWindows { const std::vector<DWORD>* pids; std::vector<HWND> found; };
inline BOOL CALLBACK BoostFindWindows(HWND h, LPARAM lp) {
    auto* w = reinterpret_cast<BoostWindows*>(lp);
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    if (IsWindowVisible(h) && !GetWindow(h, GW_OWNER) && std::find(w->pids->begin(), w->pids->end(), pid) != w->pids->end()) w->found.push_back(h);
    return TRUE;
}

// A window is asked to close, so unsaved work still gets its "save?" question. Only what has no window is ended.
inline void BoostCloseApps(std::vector<BoostApp> apps) {
    const auto generation = g_boostCloseSession.Next();
    if (apps.empty()) return;
    std::thread([apps = std::move(apps), generation] {
        std::vector<bool> windowed(apps.size());
        for (size_t i = 0; i < apps.size(); ++i) {
            BoostWindows w{&apps[i].pids, {}};
            EnumWindows(BoostFindWindows, reinterpret_cast<LPARAM>(&w));
            windowed[i] = !w.found.empty();
            if (!g_boostCloseSession.Run(generation, [&] {
                for (HWND h : w.found) PostMessageW(h, WM_CLOSE, 0, 0);
            })) return;
        }
        Sleep(5000);
        for (size_t i = 0; i < apps.size(); ++i) {
            if (windowed[i]) continue;
            BoostWindows w{&apps[i].pids, {}};
            EnumWindows(BoostFindWindows, reinterpret_cast<LPARAM>(&w));
            if (!w.found.empty()) continue;   // it is asking the person something: leave it
            if (!g_boostCloseSession.Run(generation, [&] {
                for (DWORD pid : apps[i].pids) {
                    if (HANDLE p = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
                        wchar_t path[MAX_PATH * 2]{};
                        DWORD len = static_cast<DWORD>(std::size(path));
                        if (QueryFullProcessImageNameW(p, 0, path, &len) && Lower(path) == Lower(apps[i].path)) TerminateProcess(p, 0);
                        CloseHandle(p);
                    }
                }
            })) return;
        }
    }).detach();
}

inline bool BoostRunning(const std::wstring& path) {
    const auto wanted = Lower(path);
    const auto name = wanted.substr(wanted.find_last_of(L"\\/") + 1);
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe); bool found = false;
    for (BOOL ok = Process32FirstW(snap, &pe); ok && !found; ok = Process32NextW(snap, &pe)) {
        if (Lower(pe.szExeFile) != name) continue;
        if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID)) {
            wchar_t executable[MAX_PATH * 2]{};
            DWORD size = static_cast<DWORD>(std::size(executable));
            found = QueryFullProcessImageNameW(p, 0, executable, &size) && wanted == Lower(executable);
            CloseHandle(p);
        }
    }
    CloseHandle(snap);
    return found;
}

inline std::wstring BoostPowerPlan(const GUID* set) {   // returns the plan that was active
    std::wstring was;
    HMODULE m = LoadLibraryW(L"powrprof.dll"); if (!m) return was;
    auto get = reinterpret_cast<DWORD(WINAPI*)(HKEY, GUID**)>(GetProcAddress(m, "PowerGetActiveScheme"));
    auto put = reinterpret_cast<DWORD(WINAPI*)(HKEY, const GUID*)>(GetProcAddress(m, "PowerSetActiveScheme"));
    GUID* cur = nullptr;
    if (get && get(nullptr, &cur) == 0 && cur) { wchar_t b[64]{}; StringFromGUID2(*cur, b, 64); was = b; LocalFree(cur); }
    if (put && set) put(nullptr, set);
    FreeLibrary(m);
    return was;
}

inline const wchar_t* const kBoostToastKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\PushNotifications";
inline const wchar_t* const kBoostGameKey = L"Software\\Microsoft\\GameBar";
inline void BoostSetDword(const wchar_t* key, const wchar_t* name, DWORD v) { RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_DWORD, &v, sizeof(v)); }
inline std::wstring BoostRegistrySnapshot(const wchar_t* key, const wchar_t* name) {
    const RegValue value = RegGet(HKEY_CURRENT_USER, key, name);
    if (!value.exists) return L"missing";
    return std::to_wstring(value.type) + L":" + Hex(value.data.data(), value.data.size());
}
inline bool BoostRestoreRegistry(const wchar_t* key, const wchar_t* name, const std::wstring& saved) {
    if (saved == L"missing") return RegDel(HKEY_CURRENT_USER, key, name) && !RegGet(HKEY_CURRENT_USER, key, name).exists;
    const auto separator = saved.find(L':');
    if (separator == std::wstring::npos || separator == 0 || saved.substr(0, separator).find_first_not_of(L"0123456789") != std::wstring::npos) return false;
    const auto encoded = saved.substr(separator + 1);
    if (encoded.size() % 2 || encoded.find_first_not_of(L"0123456789abcdef") != std::wstring::npos) return false;
    const auto data = Unhex(encoded);
    const DWORD type = static_cast<DWORD>(wcstoul(saved.c_str(), nullptr, 10));
    return RegSet(HKEY_CURRENT_USER, key, name, type, data.data(), static_cast<DWORD>(data.size())) && BoostRegistrySnapshot(key, name) == saved;
}

// 4.1.5.6 (owner): the visual mods pause for the game like the services: the Explorer light, the window animations,
// wobbly windows and the mouse trail. Only the ones that were on are switched off (kept in boost.mods) and come back after.
inline const wchar_t* const kBoostMods[] = {L"local@explorer-reveal-glow", L"local@anubis-windows-animations", L"local@wobbly-windows", L"mouse-trail", L"local@mouse-trail"};
inline void BoostPauseMods() {
    if (kTestBuild) return;
    std::wstring paused = Cfg().Str(L"boost.mods", L"");
    if (!Cfg().Bool(L"boost.pauseMods", true)) { Cfg().SetStr(L"boost.mods", L""); return; }
    for (const wchar_t* id : kBoostMods) {
        const std::wstring k = std::wstring(WhModsKey()) + L"\\" + id;
        if (!RegKeyExists(HKEY_LOCAL_MACHINE, k) || RegDword(HKEY_LOCAL_MACHINE, k, L"Disabled", 0) != 0) continue;
        const bool changed = GameBoostJournalBeforeChange(paused, id,
            [&](const std::wstring& durable) { Cfg().SetStr(L"boost.mods", durable); return Cfg().Save(); },
            [&] { if (RegSetDword(HKEY_LOCAL_MACHINE, k, L"Disabled", 1)) return true; return RegDword(HKEY_LOCAL_MACHINE, k, L"Disabled", 0) == 1; });
        if (!changed && paused.find(L"|" + std::wstring(id) + L"|") == std::wstring::npos)
            LogW(L"Game Mode: could not safely pause " + std::wstring(id) + L"; its recovery record was not saved.");
    }
    Cfg().SetStr(L"boost.mods", paused); Cfg().Save();
    if (!paused.empty() && WindhawkRunning()) RestartWindhawk();
    LogOk(L"Game Mode: visual mods paused: " + (paused.empty() ? std::wstring(L"none") : paused));
}
inline bool BoostResumeMods() {
    const std::wstring paused = Cfg().Str(L"boost.mods", L"");
    if (paused.empty() || kTestBuild) return true;
    bool ok = true;
    for (const wchar_t* id : kBoostMods)
        if (paused.find(L"|" + std::wstring(id) + L"|") != std::wstring::npos) {
            const std::wstring k = std::wstring(WhModsKey()) + L"\\" + id;
            if (RegKeyExists(HKEY_LOCAL_MACHINE, k) &&
                (!RegSetDword(HKEY_LOCAL_MACHINE, k, L"Disabled", 0) || RegDword(HKEY_LOCAL_MACHINE, k, L"Disabled", 1) != 0)) ok = false;
        }
    if (ok) { Cfg().SetStr(L"boost.mods", L""); Cfg().Save(); }
    if (WindhawkRunning()) RestartWindhawk();
    if (!ok) LogW(L"Game Mode: a visual mod could not be switched back on.");
    return ok;
}
inline void GameBoostStart() {
    if (GameBoostActive()) return;
    static const GUID high = {0x8c5e7fda, 0xe8bf, 0x4a96, {0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c}};
    const std::wstring previousPlan = BoostPowerPlan(nullptr);
    if (previousPlan.empty()) { LogE(L"Game Mode could not read the active power plan."); return; }
    Cfg().SetStr(L"boost.plan", previousPlan);
    Cfg().SetStr(L"boost.savedToasts", BoostRegistrySnapshot(kBoostToastKey, L"ToastEnabled"));
    Cfg().SetStr(L"boost.savedAutoMode", BoostRegistrySnapshot(kBoostGameKey, L"AutoGameModeEnabled"));
    Cfg().SetStr(L"boost.savedAllowMode", BoostRegistrySnapshot(kBoostGameKey, L"AllowAutoGameMode"));
    Cfg().SetBool(L"boost.sidebar", g_sidebarOn);
    Cfg().SetBool(L"boost.mini", g_miniOn);
    Cfg().SetStr(L"boost.apps", L"");
    Cfg().SetStr(L"boost.services", L"");
    Cfg().SetBool(L"boost.on", true);
    if (!Cfg().Save()) { Cfg().SetBool(L"boost.on", false); LogE(L"Game Mode could not save the original settings."); return; }
    BoostPowerPlan(&high);
    BoostSetDword(kBoostToastKey, L"ToastEnabled", 0);
    BoostSetDword(kBoostGameKey, L"AutoGameModeEnabled", 1);
    BoostSetDword(kBoostGameKey, L"AllowAutoGameMode", 1);

    if (g_sidebarOn) ToggleSidebar(false);
    if (g_miniOn) ToggleMini(false);
    BoostPauseMods();

    std::vector<BoostApp> close; std::wstring paths;
    for (const auto& a : BoostHeavyApps()) if (!BoostKept(a.exe)) { close.push_back(a); paths += a.path + L"|"; }
    Cfg().SetStr(L"boost.apps", paths);

    std::wstring stopped;
    for (const wchar_t* s : BoostServices()) {
        if (ServiceState(s) != SERVICE_RUNNING) continue;
        const auto pending = stopped + L"|" + s + L"|";
        Cfg().SetStr(L"boost.services", pending);
        if (!Cfg().Save()) { LogW(L"Game Mode: could not record the next service. Further stops skipped."); break; }
        if (BoostService(s, false)) stopped = pending;
    }
    Cfg().SetStr(L"boost.services", stopped);
    if (!Cfg().Save()) { LogW(L"Game Mode: recovery data could not be saved. Program closing skipped."); return; }
    BoostCloseApps(close);
    LogOk(L"Game Mode on: closing " + std::to_wstring(close.size()) + L" program(s), paused services " + (stopped.empty() ? std::wstring(L"none") : stopped));
}

inline void GameBoostStop() {
    if (!GameBoostActive()) return;
    const auto restoreGeneration = g_boostCloseSession.Next();
    bool restored = true;
    GUID plan{};
    const std::wstring previousPlan = Cfg().Str(L"boost.plan", L"");
    if (SUCCEEDED(CLSIDFromString(previousPlan.c_str(), &plan))) {
        BoostPowerPlan(&plan);
        GUID activePlan{};
        const auto active = BoostPowerPlan(nullptr);
        if (FAILED(CLSIDFromString(active.c_str(), &activePlan)) || !IsEqualGUID(activePlan, plan)) {
            LogW(L"Game Mode: the previous power plan did not restore.");
            restored = false;
        }
    }
    auto restore = [&](const wchar_t* key, const wchar_t* name, const wchar_t* savedKey, const wchar_t* legacyKey) {
        const auto saved = Cfg().Str(savedKey, L"");
        const bool ok = !saved.empty() ? BoostRestoreRegistry(key, name, saved)
                       : !legacyKey || RegSetDword(HKEY_CURRENT_USER, key, name, Cfg().Bool(legacyKey, true) ? 1 : 0);
        if (!ok) { LogW(std::wstring(L"Game Mode: could not restore ") + name); restored = false; }
    };
    restore(kBoostToastKey, L"ToastEnabled", L"boost.savedToasts", L"boost.toasts");
    restore(kBoostGameKey, L"AutoGameModeEnabled", L"boost.savedAutoMode", L"boost.gamemode");
    restore(kBoostGameKey, L"AllowAutoGameMode", L"boost.savedAllowMode", nullptr);
    const std::wstring stopped = Cfg().Str(L"boost.services", L"");
    std::wstring pendingServices;
    for (const wchar_t* s : BoostServices()) {
        if (stopped.find(L"|" + std::wstring(s) + L"|") == std::wstring::npos) continue;
        if (!BoostService(s, true)) {
            pendingServices += L"|" + std::wstring(s) + L"|";
            LogW(std::wstring(L"Game Mode: could not request startup for ") + s);
            restored = false;
        }
    }
    Cfg().SetStr(L"boost.services", pendingServices);
    if (!BoostResumeMods()) restored = false;

    // Reopened through Explorer, so they do not inherit AnkhCore's administrator rights. Store apps cannot be started by path.
    const std::wstring paths = Cfg().Str(L"boost.apps", L"");
    std::wstring pendingApps;
    std::vector<std::wstring> launched;
    for (size_t at = 0; at < paths.size();) {
        const size_t end = paths.find(L'|', at); if (end == std::wstring::npos) break;
        const std::wstring path = paths.substr(at, end - at); at = end + 1;
        const size_t slash = path.rfind(L'\\');
        if (slash == std::wstring::npos || BoostRunning(path)) continue;
        if (Lower(path).find(L"\\windowsapps\\") != std::wstring::npos) { LogW(L"Game Mode: reopen this Store app from Start: " + path.substr(slash + 1)); continue; }
        const std::wstring arg = L"\"" + path + L"\"";
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWMINNOACTIVE)) <= 32) {
            pendingApps += path + L"|";
            LogW(L"Game Mode: could not request reopening " + path);
            restored = false;
        } else launched.push_back(path);
    }
    if (!launched.empty()) std::thread([apps = std::move(launched), restoreGeneration]() mutable {
        for (int i = 0; i < 10 && !apps.empty(); ++i) {
            Sleep(750);
            if (!g_boostCloseSession.Run(restoreGeneration, [] {})) return;
            std::erase_if(apps, [restoreGeneration](const std::wstring& path) {
                if (!BoostRunning(path)) return false;
                g_boostCloseSession.Run(restoreGeneration, [&] {
                    LogOk(L"Game Mode: confirmed running: " + path);
                });
                return true;
            });
        }
        g_boostCloseSession.Run(restoreGeneration, [&] {
            for (const auto& path : apps) LogW(L"Game Mode: reopen requested but process not confirmed: " + path);
        });
    }).detach();
    if (Cfg().Bool(L"boost.sidebar", false) && !g_sidebarOn) ToggleSidebar(true);
    if (Cfg().Bool(L"boost.mini", false) && !g_miniOn) ToggleMini(true);
    Cfg().SetStr(L"boost.apps", pendingApps);
    Cfg().SetBool(L"boost.on", !restored);
    if (!Cfg().Save()) {
        Cfg().SetBool(L"boost.on", true);
        LogW(L"Game Mode: the recovery state could not be saved. Use the toggle again to retry.");
        return;
    }
    if (restored) LogOk(L"Game Mode off: settings restored and reopen requests sent.");
    else LogW(L"Game Mode: restoration is incomplete. Use the toggle again to retry.");
}
