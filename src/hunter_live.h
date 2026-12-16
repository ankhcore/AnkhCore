// hunter_live.h - 3.9.0: Process Hunter, the live part and its section of the Process Manager page. Included from app.cpp (one translation unit),
// after the Process Manager's globals. The decisions are in eng_hunter.h (tested); every change goes through the Process Manager's gate
// (ProcMayChange / ProcApplyChange): critical, system, security and unidentifiable processes and AnkhCore itself are never touched.
//
// How it is used: press "Pick a window" (or the shortcut, off by default), AnkhCore steps aside, click the window you want to know about.
// One mouse click is caught by a short-lived low-level mouse hook (removed as soon as the click is done, or after 20 s, or by a right click)
// and is NOT passed on to the window. Nothing else is watched. Reading the process runs on a worker thread.
#pragma once
#include "eng_hunter.h"
#include <winsvc.h>
#include <pdh.h>

constexpr UINT WM_HUNTPICK = WM_APP + 85;   // wParam: 1 picked (the point is in g_huntPt), 0 cancelled, 2 timed out
constexpr int kHuntHotkeyId = 9104;

std::mutex g_huntMx;
HunterCard g_huntCard; bool g_huntHave = false; bool g_huntAnubisPending = false;
std::atomic<bool> g_huntBusy{false}, g_huntDefBusy{false};
std::wstring g_huntMsg, g_huntDefender;          // under g_huntMx
std::vector<HunterTreeLine> g_huntTree; bool g_huntShowTree = false;
bool g_huntPicking = false, g_huntSwallowUp = false, g_huntHotkeyOk = false;
HHOOK g_huntHook = nullptr; POINT g_huntPt{}; unsigned g_huntGen = 0;
std::map<DWORD, std::wstring> g_huntSuspended;    // suspended by this window: shown in a list, resumed again when AnkhCore closes

inline void HuntSay(const std::wstring& t) { { std::lock_guard<std::mutex> lk(g_huntMx); g_huntMsg = t; } if (g_wnd && !g_quitting) PostMessageW(g_wnd, WM_ICONUI, 0, 0); }

// ---------------------------------------------------------------- the probes (worker thread)
inline std::wstring HunterImageName(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return {};
    wchar_t b[MAX_PATH * 2]{}; DWORD n = static_cast<DWORD>(std::size(b));
    const bool ok = QueryFullProcessImageNameW(h, 0, b, &n) != FALSE;
    CloseHandle(h);
    return ok ? NameOf(b) : std::wstring();
}
// The window under the point and the process behind it. A modern (UWP) window sits inside ApplicationFrameHost: the app's own process is its child window's.
inline bool HunterWindowAt(POINT pt, DWORD& pid, std::wstring& title, std::wstring& why) {
    HWND w = WindowFromPoint(pt);
    if (!w) { why = L"No window was found there."; return false; }
    HWND root = GetAncestor(w, GA_ROOT); if (!root) root = w;
    DWORD p = 0; GetWindowThreadProcessId(root, &p);
    if (!p) { why = L"The window's process could not be found."; return false; }
    wchar_t t[256]{}; GetWindowTextW(root, t, 256);
    if (Lower(HunterImageName(p)) == L"applicationframehost.exe") {
        struct S { DWORD host, found; } s{p, 0};
        EnumChildWindows(root, [](HWND h, LPARAM l) -> BOOL { auto* s = reinterpret_cast<S*>(l); DWORD q = 0; GetWindowThreadProcessId(h, &q); if (q && q != s->host) { s->found = q; return FALSE; } return TRUE; }, reinterpret_cast<LPARAM>(&s));
        if (s.found) p = s.found;
    }
    if (IsAnkhPid(p)) { why = L"That is AnkhCore itself."; return false; }
    pid = p; title = t; return true;
}
inline std::wstring HunterFileDescription(const std::wstring& path) {
    DWORD h = 0; const DWORD sz = GetFileVersionInfoSizeW(path.c_str(), &h);
    if (!sz) return {};
    std::vector<BYTE> buf(sz);
    if (!GetFileVersionInfoW(path.c_str(), 0, sz, buf.data())) return {};
    struct LT { WORD lang, cp; }* tr = nullptr; UINT n = 0;
    if (!VerQueryValueW(buf.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<LPVOID*>(&tr), &n) || n < sizeof(LT)) return {};
    wchar_t sub[80]; swprintf_s(sub, L"\\StringFileInfo\\%04x%04x\\FileDescription", tr[0].lang, tr[0].cp);
    wchar_t* v = nullptr; UINT vn = 0;
    return VerQueryValueW(buf.data(), sub, reinterpret_cast<LPVOID*>(&v), &vn) && v ? std::wstring(v) : std::wstring();
}
inline bool HunterServicesOf(DWORD pid, std::vector<std::wstring>& out) {
    SC_HANDLE sc = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE);
    if (!sc) return false;
    std::vector<BYTE> buf(1 << 16); DWORD need = 0, cnt = 0, resume = 0; bool ok = true;
    for (;;) {
        const BOOL r = EnumServicesStatusExW(sc, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL, buf.data(), static_cast<DWORD>(buf.size()), &need, &cnt, &resume, nullptr);
        const auto* s = reinterpret_cast<const ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
        for (DWORD i = 0; i < cnt; ++i) if (s[i].ServiceStatusProcess.dwProcessId == pid) out.push_back(s[i].lpDisplayName);
        if (r) break;
        if (GetLastError() != ERROR_MORE_DATA) { ok = false; break; }
    }
    CloseServiceHandle(sc);
    return ok;
}
// -1: no reading (the process uses no GPU, or the counters are not there). Two collections 0.7 s apart: the counter is a rate.
inline int HunterGpuLive(DWORD pid) {
    PDH_HQUERY q = nullptr; PDH_HCOUNTER ctr = nullptr; int result = -1;
    if (PdhOpenQueryW(nullptr, 0, &q) != ERROR_SUCCESS) return -1;
    if (PdhAddEnglishCounterW(q, L"\\GPU Engine(*)\\Utilization Percentage", 0, &ctr) == ERROR_SUCCESS) {
        PdhCollectQueryData(q); Sleep(700); PdhCollectQueryData(q);
        DWORD sz = 0, n = 0;
        if (PdhGetFormattedCounterArrayW(ctr, PDH_FMT_DOUBLE, &sz, &n, nullptr) == static_cast<PDH_STATUS>(PDH_MORE_DATA)) {
            std::vector<BYTE> b(sz); auto* it = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(b.data());
            if (PdhGetFormattedCounterArrayW(ctr, PDH_FMT_DOUBLE, &sz, &n, it) == ERROR_SUCCESS) {
                std::vector<ak::GpuCounterSample> v;
                for (DWORD i = 0; i < n; ++i) v.push_back({it[i].szName, it[i].FmtValue.doubleValue});
                result = ak::HunterGpuFor(v, pid);
            }
        }
    }
    PdhCloseQuery(q);
    return result;
}
inline std::wstring HunterDefenderExe() {
    wchar_t pd[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH)) {   // the newest platform folder is the one Windows itself runs
        const std::wstring base = std::wstring(pd) + L"\\Microsoft\\Windows Defender\\Platform\\";
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((base + L"*").c_str(), &fd); std::wstring best;
        if (h != INVALID_HANDLE_VALUE) {
            do { if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.' && FileExists(base + fd.cFileName + L"\\MpCmdRun.exe") && std::wstring(fd.cFileName) > best) best = fd.cFileName; } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        if (!best.empty()) return base + best + L"\\MpCmdRun.exe";
    }
    wchar_t pf[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH) && FileExists(std::wstring(pf) + L"\\Windows Defender\\MpCmdRun.exe")) return std::wstring(pf) + L"\\Windows Defender\\MpCmdRun.exe";
    return {};
}

void HunterBuildAsync(DWORD pid, const std::wstring& title) {
    if (g_huntBusy.exchange(true)) return;
    std::thread([pid, title] {
        try {
            HunterCard c; c.windowTitle = title;
            const std::vector<ProcRaw> raw = ProcCollectLive();
            const ProcInventory inv = ProcBuildInventory(raw, ProcContextLive());
            for (const ProcEntry& e : inv.entries) if (e.raw.pid == pid) { c.e = e; c.found = true; }
            if (!c.found) { HuntSay(L"That program ended before it could be read."); g_huntBusy = false; return; }
            HunterRelatives(raw, pid, c);
            const std::vector<HunterTreeLine> tree = HunterTree(raw, pid);
            c.ram = c.e.raw.workingSet;
            { uint64_t b1 = 0, u1 = 0, b2 = 0, u2 = 0; SYSTEM_INFO si; GetSystemInfo(&si);
              const ULONGLONG t1 = GetTickCount64();
              if (AnubisProcessTimes(pid, b1, u1)) { Sleep(500); const ULONGLONG t2 = GetTickCount64();
                  if (AnubisProcessTimes(pid, b2, u2) && b1 == b2 && u2 >= u1 && t2 > t1) c.cpu = std::min(100.0, 100.0 * ((u2 - u1) / 10000.0) / ((t2 - t1) * std::max<DWORD>(1, si.dwNumberOfProcessors))); } }
            const std::wstring path = c.e.raw.path;
            if (!path.empty() && FileExists(path)) {
                const ak::util::SignatureInfo sg = ak::util::CheckSignature(path);
                c.sigState = sg.state; c.publisher = sg.signer; c.sig = HunterSigFrom(sg.state);
                c.description = HunterFileDescription(path);
                WIN32_FILE_ATTRIBUTE_DATA a{};
                const uint64_t size = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a) ? ((static_cast<uint64_t>(a.nFileSizeHigh) << 32) | a.nFileSizeLow) : 0;
                std::string hex; uint64_t got = 0;
                if (size && size <= (600ull << 20) && AcbHashFile(path, got, hex)) c.sha256 = Utf8ToW(hex);
                std::vector<std::pair<std::wstring, std::wstring>> entries;
                for (const WatchdogEntry& w : WatchdogProbeLive()) entries.push_back({w.source, w.command});
                c.startupWhere = HunterStartupMatch(path, entries); c.startupChecked = true;
            }
            c.servicesChecked = HunterServicesOf(pid, c.services);
            c.gpu = HunterGpuLive(pid);
            { std::lock_guard<std::mutex> lk(g_huntMx); g_huntCard = c; g_huntTree = tree; g_huntHave = true; g_huntMsg.clear(); g_huntDefender.clear(); }
        } catch (...) { HuntSay(L"The program could not be read completely."); }
        g_huntBusy = false;
        if (g_wnd && !g_quitting) PostMessageW(g_wnd, WM_ICONUI, 0, 0);
    }).detach();
}

// ---------------------------------------------------------------- picking a window
LRESULT CALLBACK HuntMouseProc(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && (g_huntPicking || g_huntSwallowUp)) {
        const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
        if (g_huntPicking && w == WM_LBUTTONDOWN) { g_huntPt = ms->pt; g_huntPicking = false; g_huntSwallowUp = true; PostMessageW(g_wnd, WM_HUNTPICK, 1, 0); return 1; }
        if (g_huntPicking && w == WM_RBUTTONDOWN) { g_huntPicking = false; PostMessageW(g_wnd, WM_HUNTPICK, 0, 0); return 1; }
        if (g_huntSwallowUp && w == WM_LBUTTONUP) { g_huntSwallowUp = false; return 1; }   // the click is the program's own: the window never sees it
    }
    return CallNextHookEx(nullptr, code, w, l);
}
void HunterUnhook() { if (g_huntHook) { UnhookWindowsHookEx(g_huntHook); g_huntHook = nullptr; } g_huntPicking = false; g_huntSwallowUp = false; }
void HunterPickStart() {
    if (g_selftest || g_huntPicking || g_huntBusy) return;
    if (TestGuard(L"Process Hunter pick")) return;
    g_huntHook = SetWindowsHookExW(WH_MOUSE_LL, HuntMouseProc, GetModuleHandleW(nullptr), 0);
    if (!g_huntHook) { HuntSay(L"Windows did not allow the pick (the mouse hook could not be installed)."); return; }
    g_huntPicking = true; const unsigned gen = ++g_huntGen;
    if (g_wnd && IsWindowVisible(g_wnd)) ShowWindow(g_wnd, SW_MINIMIZE);
    AnubisPop p; p.key = L"hunt"; p.seconds = 18; p.text = L"اضغط على النافذة اللي عايز تعرف إيه اللي وراها 🔎 (كليك يمين للإلغاء)";
    p.choices = {{L"إلغاء", [] { if (g_huntPicking) { HunterUnhook(); if (g_wnd) PostMessageW(g_wnd, WM_HUNTPICK, 0, 0); } }}};
    AnubisPopShow(std::move(p));
    std::thread([gen] { Sleep(20000); if (g_huntPicking && g_huntGen == gen && g_wnd && !g_quitting) PostMessageW(g_wnd, WM_HUNTPICK, 2, 0); }).detach();
}
void HunterAt(POINT pt) {
    if (g_selftest || g_huntPicking || g_huntBusy) return;
    if (TestGuard(L"Process Hunter pick")) return;
    std::thread([pt] {
        Sleep(180);   // the ring that was clicked has to be gone first
        HWND w = WindowFromPoint(pt);
        DWORD pid = 0; if (w) GetWindowThreadProcessId(GetAncestor(w, GA_ROOT), &pid);
        if (!g_wnd || g_quitting) return;
        g_huntPt = pt;
        PostMessageW(g_wnd, WM_HUNTPICK, pid && !IsAnkhPid(pid) ? 1 : 3, 0);
    }).detach();
}
void HunterOnPick(WPARAM w) {
    if (w == 3) { HunterPickStart(); return; }   // the mouse was on AnkhCore itself
    if (w != 1) HunterUnhook();   // a pick keeps the hook until the button comes up (the hook proc ends it itself: see HunterUnhookLater)
    auto card = [](const std::wstring& t) { AnubisPop p; p.key = L"hunter_report"; p.seconds = 12; p.text = t; AnubisPopShow(std::move(p)); };
    if (w != 1) { HuntSay(w == 2 ? L"No window was picked (20 seconds passed)." : L"Cancelled."); card(w == 2 ? L"ماختارتش أي نافذة، فوقفت البحث." : L"تمام، لغيت البحث."); return; }
    DWORD pid = 0; std::wstring title, why;
    const bool ok = HunterWindowAt(g_huntPt, pid, title, why);
    if (!ok) { HuntSay(why); card(L"معرفتش أقرا النافذة دي: " + why); return; }
    { std::lock_guard<std::mutex> lk(g_huntMx); g_huntMsg = L"Reading the program\x2026"; g_huntAnubisPending = true; }
    HunterBuildAsync(pid, title);
}
void HunterSyncHotkey() {
    if (!g_wnd || g_selftest) return;
    if (g_huntHotkeyOk) { UnregisterHotKey(g_wnd, kHuntHotkeyId); g_huntHotkeyOk = false; }
    if (Cfg().Bool(L"hunter.hotkey", false)) g_huntHotkeyOk = RegisterHotKey(g_wnd, kHuntHotkeyId, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'H') != FALSE;
}
// Programs this window suspended are never left frozen: they run again when AnkhCore closes.
void HunterResumeAll() {
    if (kTestBuild) return;
    const ProcBackend be = ProcLiveBackend();
    for (const auto& kv : g_huntSuspended) { std::wstring why; if (be.resume) be.resume(kv.first, why); }
    g_huntSuspended.clear();
    HunterUnhook();
}

// ---------------------------------------------------------------- actions (UI thread)
int HunterCloseWindows(DWORD pid) {
    struct S { DWORD pid; int n; } s{pid, 0};
    EnumWindows([](HWND h, LPARAM l) -> BOOL { auto* s = reinterpret_cast<S*>(l); DWORD p = 0; GetWindowThreadProcessId(h, &p);
        if (p == s->pid && IsWindowVisible(h) && !GetWindow(h, GW_OWNER)) { PostMessageW(h, WM_CLOSE, 0, 0); ++s->n; } return TRUE; }, reinterpret_cast<LPARAM>(&s));
    return s.n;
}
void HunterRefresh(DWORD pid) { std::wstring t; { std::lock_guard<std::mutex> lk(g_huntMx); t = g_huntCard.windowTitle; } HunterBuildAsync(pid, t); }
void HunterDo(const ProcEntry& e, ProcAction a, uint64_t value) {
    const wchar_t* what = a == ProcAction::Terminate ? L"End a process" : a == ProcAction::Suspend ? L"Suspend a process" : a == ProcAction::Resume ? L"Resume a process" : L"Change a process";
    if (TestGuard(what)) return;
    const std::wstring nm = e.raw.name + L" (PID " + std::to_wstring(e.raw.pid) + L")";
    if (a == ProcAction::Terminate && !Confirm(L"End " + nm + L"?\n\nAnything it has not saved is lost. This is not the same as uninstalling it: the program stays installed and can be started again.", L"End process", true)) return;
    if (a == ProcAction::Suspend && !Confirm(L"Suspend " + nm + L"?\n\nIt stops responding until you resume it (from this page). AnkhCore resumes it by itself when AnkhCore closes.", L"Suspend", false)) return;
    ProcHistory h = g_pm.History();
    const ProcChange r = ProcApplyChange(e, a, value, true, GetCurrentProcessId(), ProcLiveBackend(), h);
    g_pm.SetHistory(h);
    if (r.ok && a == ProcAction::Suspend) g_huntSuspended[e.raw.pid] = e.raw.name;
    if (r.ok && a == ProcAction::Resume) g_huntSuspended.erase(e.raw.pid);
    LogI(L"Process Hunter: " + e.raw.name + L": " + r.detail);
    HuntSay(e.raw.name + L": " + r.detail);
    if (a == ProcAction::Terminate && r.ok) { std::lock_guard<std::mutex> lk(g_huntMx); g_huntHave = false; }
    g_pm.RefreshAsync(PmNotify);
}
void HunterAskDefender(const std::wstring& path) {
    if (TestGuard(L"Ask Defender")) return;
    if (path.empty() || path.find(L'"') != std::wstring::npos || !FileExists(path)) { HuntSay(L"Not checked: the program's file could not be found."); return; }
    if (g_huntDefBusy.exchange(true)) return;
    { std::lock_guard<std::mutex> lk(g_huntMx); g_huntDefender = L"Asking Microsoft Defender\x2026"; }
    std::thread([path] {
        std::wstring res; const std::wstring exe = HunterDefenderExe();
        if (exe.empty()) res = L"Not checked: Microsoft Defender's command-line scanner was not found (another antivirus may be in charge).";
        else {
            const DWORD rc = RunCapture(exe, L"-Scan -ScanType 3 -DisableRemediation -File \"" + path + L"\"", [](const std::wstring&) {}, 5 * 60 * 1000);
            if (rc == 0) res = L"Defender scanned the file and found no threat. One engine's clean answer is not a guarantee.";
            else if (rc == 2) res = L"Defender reports a THREAT in this file. Nothing was removed or deleted. Open Windows Security to review it and let Defender quarantine it.";
            else res = L"Not checked: the Defender scan did not complete (exit code " + std::to_wstring(rc) + L"). Its protection may be off or another antivirus may be active.";
        }
        { std::lock_guard<std::mutex> lk(g_huntMx); g_huntDefender = res; }
        g_huntDefBusy = false;
        if (g_wnd && !g_quitting) PostMessageW(g_wnd, WM_ICONUI, 0, 0);
    }).detach();
}

inline void AnubisOnHunterReady() {
    HunterCard c{};
    bool fire = false;
    {
        std::lock_guard<std::mutex> lk(g_huntMx);
        if (g_huntAnubisPending && g_huntHave && !g_huntBusy) {
            c = g_huntCard;
            g_huntAnubisPending = false;
            fire = true;
        }
    }
    if (!fire || g_selftest || g_quitting) return;

    const std::wstring ramTxt = FormatBytes(c.e.raw.workingSet);
    const std::wstring cpuTxt = c.cpu >= 0.0 ? std::to_wstring(static_cast<int>(c.cpu + 0.5)) + L"%" : L"غير مقاس";
    const std::wstring sigTxt = !c.publisher.empty() ? (L"موقّع: " + c.publisher) : (c.sig == ak::HunterSig::Valid ? L"موقّع رقمياً" : L"بدون توقيع مدمج");
    std::wstring msg = L"البرنامج: " + AnubisLtr(c.e.raw.name) + L" (PID " + std::to_wstring(c.e.raw.pid) + L")\n";
    if (!c.windowTitle.empty()) msg += L"النافذة: " + c.windowTitle.substr(0, 60) + L"\n";
    msg += L"الذاكرة: " + AnubisLtr(ramTxt) + L"     •     المعالج: " + cpuTxt + L"\n";
    msg += sigTxt;

    AnubisNote(msg);

    AnubisPop p;
    p.key = L"hunter_report";
    p.seconds = 600;   // stays until it is closed
    p.text = msg;
    p.process={msg,c.e.raw.name,std::to_wstring(c.e.raw.pid),c.windowTitle.substr(0,60),sigTxt,ramTxt,cpuTxt};

    const std::wstring procName = c.e.raw.name;
    const std::wstring exePath = c.e.raw.path;
    const ProcEntry entry = c.e;

    p.choices.push_back({L"سيبه", [] {}, L"\xE73E", true});
    p.choices.push_back({L"التفاصيل الكاملة", [] { ShowMainWindow(); NavGo(PProcMgr); }, L"\xE9D9"});
    p.choices.push_back({L"ابحث عنه على النت", [procName] {
        if (TestGuard(L"Search process online")) return;
        std::wstring q = procName;
        for (wchar_t& ch : q) if (ch == L' ') ch = L'+';
        ShellExecuteW(nullptr, L"open", (L"https://www.google.com/search?q=" + q).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }, L"\xE721"});
    if (ProcMayChange(entry, ProcAction::SetPriority, kProcPrioBelowNormal, GetCurrentProcessId()).allowed) {
        p.choices.push_back({L"وطّي أولويته", [entry] { HunterDo(entry, ProcAction::SetPriority, kProcPrioBelowNormal); }, L"\xE74B"});
    }
    if (ProcMayChange(entry, ProcAction::Terminate, 0, GetCurrentProcessId()).allowed) {
        p.choices.push_back({L"اقفله", [entry] { HunterDo(entry, ProcAction::Terminate, 0); }, L"\xE8BB", false, true});
    }
    if (!exePath.empty() && FileExists(exePath)) {
        p.choices.push_back({L"افتح مكانه", [exePath] {
            if (!TestGuard(L"Open file location")) {
                ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + exePath + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
            }
        }, L"\xE838"});
    }
    // Keep the destructive action last, after navigation and read-only actions.
    std::stable_partition(p.choices.begin(),p.choices.end(),[](const auto& choice){ return !choice.destructive; });

    AnubisPopShow(std::move(p));
}

// ---------------------------------------------------------------- 4.0.3.5: Process Hunter in the background, no click needed
// Every ~20 s (AnubisWatch2Tick), on a worker thread: a cheap pass (signature + startup-key only, no hash/services/GPU) over
// processes that are new since the last pass. The very first pass only builds the baseline (everything already running when
// AnkhCore started is not "new"); nothing is flagged that run. A process is reported only at HunterEvidence level 2 (a core
// Windows name running from the wrong file, or an invalid signature) - the same bar the manual report already uses, so this
// never nags about an ordinary unsigned program. One report per program PATH per Watch quiet period (the same relaunching
// program is not reported again and again).
std::mutex g_hunterAutoMx;
std::vector<HunterCard> g_hunterAutoFlagged;   // under g_hunterAutoMx; drained on the UI thread
std::set<DWORD> g_hunterSeenPids;              // worker thread only (single writer: gated by g_hunterAutoBusy)
std::atomic<bool> g_hunterAutoBusy{false};

void HunterAutoSample() {
    if (g_selftest || kTestBuild || g_hunterAutoBusy.exchange(true)) return;
    std::thread([] {
        try {
            const std::vector<ProcRaw> raw = ProcCollectLive();
            const ProcInventory inv = ProcBuildInventory(raw, ProcContextLive());
            const DWORD selfPid = GetCurrentProcessId();
            const bool firstRun = g_hunterSeenPids.empty();
            std::set<DWORD> nowPids;
            std::vector<HunterCard> flagged;
            for (const ProcEntry& e : inv.entries) {
                nowPids.insert(e.raw.pid);
                if (firstRun || g_hunterSeenPids.count(e.raw.pid)) continue;   // only a pid that is genuinely new since last pass
                if (e.raw.pid == selfPid || IsAnkhPid(e.raw.pid) || HunterIsSelfTree(raw, e.raw.pid, selfPid)) continue;
                if (e.raw.path.empty() || !FileExists(e.raw.path)) continue;
                HunterCard c; c.e = e; c.found = true; c.ram = e.raw.workingSet;
                HunterRelatives(raw, e.raw.pid, c);
                const ak::util::SignatureInfo sg = ak::util::CheckSignature(e.raw.path);
                c.sigState = sg.state; c.publisher = sg.signer; c.sig = HunterSigFrom(sg.state);
                std::vector<std::pair<std::wstring, std::wstring>> entries;
                for (const WatchdogEntry& w : WatchdogProbeLive()) entries.push_back({w.source, w.command});
                c.startupWhere = HunterStartupMatch(e.raw.path, entries); c.startupChecked = true;
                if (HunterLevel(HunterEvidence(c, L"C:\\Windows")) >= 2) flagged.push_back(std::move(c));
            }
            g_hunterSeenPids = std::move(nowPids);
            if (!flagged.empty()) { std::lock_guard<std::mutex> lk(g_hunterAutoMx); for (auto& c : flagged) g_hunterAutoFlagged.push_back(std::move(c)); }
        } catch (...) {}
        g_hunterAutoBusy = false;
    }).detach();
}
void HunterAutoDrain() {
    std::vector<HunterCard> flagged;
    { std::lock_guard<std::mutex> lk(g_hunterAutoMx); if (g_hunterAutoFlagged.empty()) return; flagged = std::move(g_hunterAutoFlagged); g_hunterAutoFlagged.clear(); }
    const uint64_t quiet = static_cast<uint64_t>(WatchRulesNow().quietMin) * 60000ull, now = GetTickCount64();
    for (const HunterCard& c : flagged) {
        if (g_huntBusy || g_huntAnubisPending) continue;   // a manual pick is in progress or already has a report pending: do not step on it
        const std::string key = ak::WatchKey(ak::WatchKind::ProcHunter, Lower(c.e.raw.path));
        if (!g_watchGate.Feed(key, true, ak::WatchHoldMs(ak::WatchKind::ProcHunter), quiet, now)) continue;
        { std::lock_guard<std::mutex> lk(g_huntMx); g_huntCard = c; g_huntHave = true; g_huntAnubisPending = true; g_huntTree.clear(); g_huntMsg.clear(); g_huntDefender.clear(); }
        AnubisOnHunterReady();
    }
}

// ---------------------------------------------------------------- the section of the Process Manager page
void PageHunterSection(Ctx& c) {
    Section(c, L"Process Hunter", L"Point at any window to see what is behind it: the program, who started it, what it uses, whether it is signed, and what you can do. It reads and explains; it changes nothing until you press an action.");
    {
        RowSpec r; r.icon = L"\xE721"; r.title = L"Pick a window";
        r.desc = L"AnkhCore steps aside; click the window you want to know about. Right click cancels. The click is not passed on to that window.";
        r.buttons = {{g_huntPicking ? L"Waiting for your click\x2026" : L"Pick a window", Btn::Primary, !g_huntPicking && !g_huntBusy, [] { HunterPickStart(); }}};
        Row(c, r);
    }
    {
        const bool on = Cfg().Bool(L"hunter.hotkey", false);
        RowSpec r; r.icon = L"\xE765"; r.title = L"Shortcut Ctrl+Alt+H"; r.desc = L"Starts the same pick from anywhere. Off by default.";
        r.toggle = on ? 1 : 0;
        r.onToggle = [on] { if (TestGuard(L"Process Hunter shortcut")) return; Cfg().SetBool(L"hunter.hotkey", !on); Cfg().Save(); HunterSyncHotkey(); InvalidateRect(g_wnd, nullptr, FALSE); };
        Row(c, r);
    }
    {   // System Detective: why does it feel slow? Measurements only, each finding says how sure it is.
        RowSpec r; r.icon = L"\xE9D9"; r.title = L"Why is my PC slow?";
        r.desc = L"Reads memory, drive space, temperature, windows that do not answer and critical services, then lists what it found as Confirmed, Probable or Unverified. It changes nothing.";
        r.buttons = {{g_detBusy ? L"Checking\x2026" : L"Find out", Btn::Primary, !g_detBusy, [] { DetectiveStart(); }}};
        Row(c, r);
        ak::DetReport rep; bool have; { std::lock_guard<std::mutex> lk(g_detMx); rep = g_detReport; have = g_detHave; }
        if (have) {
            Para(c, ak::DetHeadline(rep), c.u.f.small, col::accent);
            for (const ak::DetFinding& d : rep.findings) {
                RowSpec fr; fr.icon = d.level == ak::DetLevel::Confirmed ? L"\xE73E" : d.level == ak::DetLevel::Probable ? L"\xE7BA" : L"\xE9CE";
                fr.title = d.title; fr.right = ak::DetLevelName(d.level);
                for (const auto& e : d.evidence) fr.desc += (fr.desc.empty() ? L"" : L"\n") + e;
                const std::wstring pid = d.pageId;
                if (!pid.empty()) fr.buttons = {{L"Show me", Btn::Secondary, true, [pid] { if (pid == L"services") { if (!TestGuard(L"Open Services")) ShellExecuteW(nullptr, L"open", L"services.msc", nullptr, nullptr, SW_SHOWNORMAL); } else NavGo(pid == L"storage" ? PStorage : pid == L"monitor" ? PMonitor : PProcMgr); }}};
                Row(c, fr);
            }
            if (!rep.notChecked.empty()) { std::wstring nc = L"Not checked: "; for (size_t i = 0; i < rep.notChecked.size(); ++i) nc += (i ? L", " : L"") + rep.notChecked[i]; Para(c, nc, c.u.f.small, col::faint); }
        }
    }
    {   // Screen Intelligence: what a window shows, from its controls. No screenshot, no text recognition.
        RowSpec r; r.icon = L"\xE7B3"; r.title = L"What is on my screen?";
        r.desc = L"Reads the buttons, links and messages of the window behind AnkhCore through Windows UI Automation. Only control names are read: what is typed in a field (a password too) is never read, nothing is stored or sent, and no picture of the screen is taken.";
        r.buttons = {{g_scrBusy ? L"Reading\x2026" : L"Read the window behind", Btn::Primary, !g_scrBusy, [] { if (TestGuard(L"Read a window")) return; ScreenStart(); }}};
        Row(c, r);
        std::wstring txt; bool have; { std::lock_guard<std::mutex> lk(g_scrMx); txt = g_scrText; have = g_scrHave; }
        if (have) Para(c, txt, c.u.f.small, col::sub);
    }
    for (const auto& kv : g_huntSuspended) {
        const DWORD pid = kv.first; const std::wstring nm = kv.second;
        RowSpec r; r.icon = L"\xE769"; r.title = nm + L" is suspended"; r.desc = L"Suspended by you (PID " + std::to_wstring(pid) + L"). It runs again when you resume it, or when AnkhCore closes.";
        r.buttons = {{L"Resume", Btn::Primary, true, [pid, nm] { std::wstring why; const ProcBackend be = ProcLiveBackend(); if (TestGuard(L"Resume a process")) return;
            const bool ok = be.resume && be.resume(pid, why); if (ok) g_huntSuspended.erase(pid); HuntSay(nm + (ok ? L" runs again." : L": " + why)); }}};
        Row(c, r);
    }
    HunterCard card; std::vector<HunterTreeLine> tree; std::wstring msg, def; bool have;
    { std::lock_guard<std::mutex> lk(g_huntMx); card = g_huntCard; tree = g_huntTree; msg = g_huntMsg; def = g_huntDefender; have = g_huntHave; }
    if (!msg.empty()) Para(c, msg, c.u.f.small, col::accent);
    if (g_huntBusy && !have) { Para(c, L"Reading the program\x2026", c.u.f.small, col::sub); return; }
    if (!have) return;

    const ProcEntry e = card.e; const DWORD self = GetCurrentProcessId();
    Section(c, (card.description.empty() ? e.raw.name : card.description) + L"  (" + e.raw.name + L", PID " + std::to_wstring(e.raw.pid) + L")",
            std::wstring(ProcProtectionLabel(e.prot)) + L": " + e.reason);
    auto line = [&](const wchar_t* icon, const std::wstring& title, const std::wstring& desc, const std::wstring& right = std::wstring()) {
        RowSpec r; r.icon = icon; r.title = title; r.desc = desc; r.right = right; Row(c, r);
    };
    line(L"\xE7C4", L"Application", (card.windowTitle.empty() ? std::wstring() : L"Window: " + card.windowTitle + L"\n") + ProcClassLabel(e.cls));
    line(L"\xE8B7", L"Executable", e.raw.path.empty() ? std::wstring(L"The path could not be read.") : e.raw.path);
    {
        std::wstring kids; for (size_t i = 0; i < card.children.size() && i < 5; ++i) kids += (i ? L", " : L"") + card.children[i].second + L" (" + std::to_wstring(card.children[i].first) + L")";
        if (card.children.size() > 5) kids += L" \x2026 +" + std::to_wstring(card.children.size() - 5);
        line(L"\xE8B5", L"Parent and children", L"Parent: " + (card.parentName.empty() ? std::wstring(L"none found") : card.parentName + L" (" + std::to_wstring(card.parentPid) + L")") + L"\nChildren: " + (kids.empty() ? std::wstring(L"none") : kids));
    }
    line(L"\xE950", L"Resources", L"RAM " + FormatBytes(card.ram) + L"   \x00B7   CPU " + (card.cpu < 0 ? std::wstring(L"not measured") : std::to_wstring(static_cast<int>(card.cpu + .5)) + L"%") +
         L"   \x00B7   GPU " + (card.gpu < 0 ? std::wstring(L"none seen / not available") : std::to_wstring(card.gpu) + L"%"));
    line(L"\xE72E", L"Digital signature", card.sig == HunterSig::NotChecked ? std::wstring(L"Not checked.") : card.sigState + (card.publisher.empty() ? std::wstring() : L"\nPublisher: " + card.publisher));
    line(L"\xE8D4", L"File hash (SHA-256)", card.sha256.empty() ? std::wstring(L"Not computed (file unreadable or very large).") : card.sha256);
    line(L"\xE7E8", L"Starts with Windows", !card.startupChecked ? std::wstring(L"Not checked.") : card.startupWhere.empty() ? std::wstring(L"Not found in the Run keys.") : card.startupWhere);
    line(L"\xE713", L"Related services", !card.servicesChecked ? std::wstring(L"Not checked.") : card.services.empty() ? std::wstring(L"This program hosts no service.") : [&] { std::wstring s; for (size_t i = 0; i < card.services.size() && i < 6; ++i) s += (i ? L", " : L"") + card.services[i]; return s; }());

    const std::vector<HunterNote> notes = HunterEvidence(card, L"C:\\Windows");
    const std::vector<std::wstring> missing = HunterNotChecked(card);
    const int lvl = HunterLevel(notes);
    Para(c, HunterVerdictText(lvl, !missing.empty()), c.u.f.small, lvl >= 2 ? col::err : lvl == 1 ? col::warn : col::ok);
    for (const auto& n : notes) Para(c, L"\x2022 " + n.text, c.u.f.small, n.level >= 2 ? col::err : n.level == 1 ? col::warn : col::sub);
    if (!missing.empty()) { std::wstring m; for (size_t i = 0; i < missing.size(); ++i) m += (i ? L", " : L"") + missing[i]; Para(c, L"Did not run: " + m + L".", c.u.f.small, col::faint); }
    if (!def.empty()) Para(c, def, c.u.f.small, col::accent);

    std::wstring whyNot; const bool mayClose = HunterMayClose(e, self, &whyNot);
    const bool adj = e.prot == ProcProtection::Adjustable && e.raw.pid != self;
    const bool suspended = g_huntSuspended.count(e.raw.pid) > 0;
    const DWORD pid = e.raw.pid;
    Buttons(c, {{L"Close politely", Btn::Secondary, mayClose, [e, pid] {
                     if (TestGuard(L"Close a program")) return;
                     if (!Confirm(L"Ask " + e.raw.name + L" to close?\n\nIt may ask you to save first. If it does not close, nothing else happens.", L"Close", false)) return;
                     const int n = HunterCloseWindows(pid); HuntSay(n ? L"Asked " + std::to_wstring(n) + L" window(s) of " + e.raw.name + L" to close." : L"No open window to close was found."); LogI(L"Process Hunter: close request for " + e.raw.name); }},
                {suspended ? L"Resume" : L"Suspend", Btn::Secondary, adj, [e, suspended] { HunterDo(e, suspended ? ProcAction::Resume : ProcAction::Suspend, 0); }},
                {L"Lower priority", Btn::Secondary, adj, [e] { HunterDo(e, ProcAction::SetPriority, kProcPrioBelowNormal); }},
                {L"Normal priority", Btn::Ghost, adj, [e] { HunterDo(e, ProcAction::SetPriority, kProcPrioNormal); }},
                {L"End process", Btn::Danger, adj, [e] { HunterDo(e, ProcAction::Terminate, 0); }}});
    Buttons(c, {{L"CPU cores\x2026", Btn::Secondary, adj, [pid, e] { g_pmSel = pid; g_pmPrio = 0; g_pmAff = 0; g_pmEco = -1; g_pmMsg = L"Choose the CPU cores below, then Apply."; InvalidateRect(g_wnd, nullptr, FALSE); }},
                {L"Open file location", Btn::Secondary, !e.raw.path.empty(), [e] { if (TestGuard(L"Open a folder")) return; ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + e.raw.path + L"\"").c_str(), nullptr, SW_SHOWNORMAL); }},
                {g_huntShowTree ? L"Hide process tree" : L"Inspect process tree", Btn::Secondary, true, [] { g_huntShowTree = !g_huntShowTree; InvalidateRect(g_wnd, nullptr, FALSE); }},
                {g_huntDefBusy ? L"Asking Defender\x2026" : L"Ask Defender", Btn::Secondary, !e.raw.path.empty() && !g_huntDefBusy, [e] { HunterAskDefender(e.raw.path); }},
                {L"Refresh", Btn::Ghost, !g_huntBusy, [pid] { HunterRefresh(pid); }},
                {L"Dismiss", Btn::Ghost, true, [] { std::lock_guard<std::mutex> lk(g_huntMx); g_huntHave = false; g_huntMsg.clear(); g_huntDefender.clear(); }}});
    if (!mayClose && !whyNot.empty()) Para(c, L"Protected: " + whyNot, c.u.f.small, col::faint);
    Para(c, L"Ending a program is not uninstalling it, and AnkhCore never deletes a program's file to \"uninstall\" it. To remove it properly use Apps Manager (it also looks for leftovers).", c.u.f.small, col::faint);
    Buttons(c, {{L"Uninstall in Apps Manager\x2026", Btn::Secondary, !e.raw.path.empty(), [] { NavGo(PApps); }}});
    if (g_huntShowTree) {
        Section(c, L"Process tree", L"Ancestors, this program (marked), and what it started.");
        for (const auto& t : tree) Para(c, std::wstring(static_cast<size_t>(t.depth) * 3, L' ') + (t.target ? L"\x25B6 " : L"\x2514 ") + t.name + L"  (" + std::to_wstring(t.pid) + L")", c.u.f.small, t.target ? col::accent : col::sub);
    }
}
