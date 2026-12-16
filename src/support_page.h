// support_page.h - Settings > Health Center and Privacy: component states, file check, repair, restarts, scoped reset,
// process usage, support report and compatibility. Included from app.cpp before PageSettings.
#pragma once

struct SupportState {
    std::vector<ak::ComponentRow> rows;
    std::wstring usage, compat, checkedAt;
    std::atomic<bool> recheck{false};   // the file check ended: the rows are read again on the window's own thread
    std::mutex fileMx; ak::InstallCheck files; std::wstring filesAt;
    bool include[4] = {true, true, true, true};   // support report parts: components, processor and memory, this PC, file names
    bool preview = false;
};
inline SupportState& Support() { static SupportState s; return s; }
inline std::wstring SupportTr(const wchar_t* en, const wchar_t* ar) { return ak::arabicUi ? ar : en; }

inline DWORD SupportPid(const wchar_t* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W p{sizeof p}; DWORD id = 0;
    for (BOOL more = Process32FirstW(snap, &p); more && !id; more = Process32NextW(snap, &p))
        if (_wcsicmp(p.szExeFile, exe) == 0) id = p.th32ProcessID;
    CloseHandle(snap);
    return id;
}

inline std::wstring ProcessResources(DWORD id, const std::wstring& label) {
    if (!id) return label + L"  |  not running";
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, id);
    if (!process) return label + L"  |  unknown (no access)";
    static std::map<std::wstring, ak::UsageSample> previous;
    auto number = [](FILETIME f) { return (ULONGLONG(f.dwHighDateTime)<<32) | f.dwLowDateTime; };
    PROCESS_MEMORY_COUNTERS_EX mem{};
    FILETIME born{}, exit{}, kernel{}, user{};
    std::wstring result = label + L"  |  unknown";
    if (K32GetProcessMemoryInfo(process,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof(mem)) && GetProcessTimes(process,&born,&exit,&kernel,&user)) {
        const ak::UsageSample now{id,number(born),GetTickCount64(),number(kernel)+number(user)};
        result = label + L"  |  " + ak::UsageText(previous[label],now,std::max<DWORD>(1,GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)),mem.PrivateUsage,mem.WorkingSetSize);
        previous[label] = now;
    }
    CloseHandle(process);
    return result;
}

inline void SupportRunChecks() {
    using ak::CompState;
    auto& s = Support();
    s.checkedAt = NowText(true);
    s.rows.clear();
    const auto add = [&](const std::wstring& name, CompState state, const std::wstring& detail, const wchar_t* source) {
        s.rows.push_back({name, state, detail, source, s.checkedAt});
    };
    add(L"Interface", CompState::Ok, std::wstring(kVersionLabel), L"this process");
    {
        const ak::UpdateState u = ak::ReadUpdateState(ak::UpdateStateDir());
        bool problem = false;
        const std::wstring text = ak::UpdateStateText(u, kVersion, ak::arabicUi, problem);
        add(L"Last update", !u.present ? CompState::Unknown : problem ? CompState::Problem : CompState::Ok, text, L"Setup's update record");
    }
    add(L"Monitoring engine", g_engine.Running() ? CompState::Ok : CompState::Problem, g_engine.Running() ? L"connected" : L"not connected", L"engine pipe");
    const bool recent = g_lastFrameMs && GetTickCount64() - g_lastFrameMs < 5000;
    add(L"Readings", recent ? CompState::Ok : CompState::Unknown, recent ? L"recent" : L"none in the last 5 s", L"last engine frame");
    add(L"Sidebar", !g_sidebarOn ? CompState::Off : g_sidebar ? CompState::Ok : CompState::Problem, g_sidebarOn ? L"switched on" : L"switched off", L"its window");
    add(L"Mini Monitor", !g_miniOn ? CompState::Off : g_mini ? CompState::Ok : CompState::Problem, g_miniOn ? L"switched on" : L"switched off", L"its window");
    const size_t total = std::size(kWebExtFiles);
    if (!DirExists(WebExtDir())) add(L"Thoth files", CompState::Missing, L"not installed", L"data folder");
    else {
        const size_t bad = WebExtMismatchCount();
        add(L"Thoth files", bad ? CompState::Problem : CompState::Ok, std::to_wstring(bad) + L" of " + std::to_wstring(total) + L" missing or different", L"bytes compared with this build");
    }
    const auto browsers = ak::BrowserAiAll();
    if (browsers.empty()) add(L"Browser bridge", CompState::Unknown, L"no browser has reported", L"bridge files");
    for (const auto& b : browsers) {
        const bool up = ak::BrowserAiPipeExistsOf(b.browser);
        add(L"Browser bridge (" + Utf8ToW(b.browser) + L")", !up ? CompState::Off : b.heartbeat ? CompState::Ok : CompState::Unknown,
            !up ? L"disconnected" : b.heartbeat ? L"connected" : L"connected, extension may need a reload", L"bridge pipe and heartbeat");
    }
    const bool ptah = WindhawkInstalled();
    add(L"Ptah engine", !ptah ? CompState::Missing : WindhawkRunning() ? CompState::Ok : CompState::Problem, !ptah ? L"not installed" : L"installed", L"service and program file");
    if (ptah) {
        const auto mods = WindhawkMods();
        size_t on = 0; for (const auto& m : mods) on += m.enabled ? 1 : 0;
        add(L"Ptah mods", mods.empty() ? CompState::Unknown : CompState::Ok, std::to_wstring(on) + L" on, " + std::to_wstring(mods.size() - on) + L" off; whether each one loaded is not checked", L"Windhawk registry");
    }
    const bool pawn = RegKeyExists(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\PawnIO");
    add(L"PawnIO driver", pawn ? CompState::Ok : CompState::Missing, pawn ? L"installed" : L"not installed", L"service registry");
    {
        std::lock_guard<std::mutex> lk(s.fileMx);
        const auto& f = s.files;
        if (s.filesAt.empty() || !f.known) add(L"Program files", CompState::Unknown, s.filesAt.empty() ? L"not checked yet" : L"no list of installed files (run Setup once)", L"installed file list");
        else {
            s.rows.push_back({L"Program files", f.Clean() ? CompState::Ok : CompState::Problem,
                std::to_wstring(f.missing.size()) + L" missing, " + std::to_wstring(f.changed.size()) + L" changed of " + std::to_wstring(f.total) +
                L"; list version " + f.version + (f.versionMatches ? L"" : L" does not match this program"), L"SHA-256 list written by Setup", s.filesAt});
        }
    }

    s.usage = ProcessResources(GetCurrentProcessId(), L"Interface") + L"\n" + ProcessResources(g_engine.EnginePid(), L"Engine");
    if (ptah) s.usage += L"\n" + ProcessResources(SupportPid(L"windhawk.exe"), L"Ptah engine");
    s.usage += L"\nMods run inside other programs; their share of those programs is not measured.";

    ak::CompatFacts facts;
    facts.build = GetWinVer().build; facts.pawnIo = pawn; facts.ptah = ptah;
    facts.fullWindhawk = FileExists(KnownFolder(FOLDERID_ProgramFiles) + L"\\Windhawk\\UI\\VSCodium.exe");
    facts.chrome = !WebBrowserPath(L"chrome.exe").empty(); facts.edge = !WebBrowserPath(L"msedge.exe").empty(); facts.brave = !WebBrowserPath(L"brave.exe").empty();
    s.compat.clear();
    for (const auto& row : ak::Compatibility(facts)) s.compat += ak::CompatLine(row) + L"\n";
    InvalidateRect(g_wnd, nullptr, FALSE);
}

inline std::wstring SupportReportText() {
    auto& s = Support();
    std::wstring text = std::wstring(kProductFull) + L" " + kVersionLabel + L"\nWindows build " + std::to_wstring(GetWinVer().build) +
                        L"  |  DPI " + std::to_wstring(g_ui.dpi) + L"\nChecked " + s.checkedAt + L"\n\n";
    if (s.include[0]) { for (const auto& row : s.rows) text += ak::ComponentLine(row) + L"\n"; text += L"\n"; }
    if (s.include[1]) text += s.usage + L"\n\n";
    if (s.include[2]) text += s.compat;
    if (s.include[3]) {
        std::lock_guard<std::mutex> lk(s.fileMx);
        for (const auto& f : s.files.missing) text += L"\nmissing: " + f;
        for (const auto& f : s.files.changed) text += L"\nchanged: " + f;
    }
    return Utf8ToW(ak::RedactText(WToUtf8(text), ak::CurrentIdentity()));
}

// What is shown is what is saved: Copy and Export sit under the preview and use the same text.
inline void SupportReportSection(Ctx& c) {
    auto& s = Support();
    Section(c, L"Support report", L"Choose the parts, read exactly what will be saved, then copy or export it. Nothing is sent.");
    static const wchar_t* const kEn[4] = {L"Components", L"Processor and memory", L"This PC", L"File names"};
    static const wchar_t* const kAr[4] = {L"المكونات", L"المعالج والذاكرة", L"هذا الجهاز", L"أسماء الملفات"};
    std::vector<BtnSpec> parts;
    for (int i = 0; i < 4; ++i)
        parts.push_back({(s.include[i] ? std::wstring(L"\x2713 ") : std::wstring()) + SupportTr(kEn[i], kAr[i]), s.include[i] ? Btn::Primary : Btn::Secondary, true,
                         [i] { Support().include[i] = !Support().include[i]; InvalidateRect(g_wnd, nullptr, FALSE); }});
    Buttons(c, parts);
    Buttons(c, {{s.preview ? L"Hide preview" : L"Preview report", Btn::Secondary, !s.rows.empty(), [] { Support().preview = !Support().preview; InvalidateRect(g_wnd, nullptr, FALSE); }}});
    if (s.rows.empty()) { Para(c, L"Press Run checks first.", c.u.f.small, col::sub); return; }
    if (!s.preview) return;
    Para(c, SupportReportText(), c.u.f.small, col::text);
    Buttons(c, {{L"Copy report", Btn::Secondary, true, [] { CopyTextToClipboard(SupportReportText()); }},
                {L"Export report", Btn::Primary, true, [] {
                    if (TestGuard(L"Export support report")) return;
                    const std::wstring dst = UserFolder(FOLDERID_Desktop) + L"\\AnkhCore-Report-" + NowText(true).substr(0, 10) + L".txt";
                    const std::string text = WToUtf8(SupportReportText());
                    if (WriteAtomic(dst, reinterpret_cast<const uint8_t*>(text.data()), text.size())) AddToast(L"Report saved to the desktop.", col::ok, 0);
                    else AddToast(L"The report could not be saved.", col::err, 0); }}});
}

inline void SupportResetScope(const wchar_t* prefix, const std::wstring& name) {
    if (g_selftest || !g_trialTheme.empty()) return;
    LookUndo defaults; defaults.values = LookDefaults(prefix);
    std::wstring diff;
    const auto changes = LookChanges(defaults, prefix, diff);
    if (changes.empty()) { AddToast(name + L": already at the defaults.", col::sub, 0); return; }
    size_t lines = 0, cut = 0;
    while (cut < diff.size() && lines < 8) if (diff[cut++] == L'\n') ++lines;
    const std::wstring list = diff.substr(0, cut) + (cut < diff.size() ? L"..." : L"");
    if (!Confirm(L"Reset " + name + L" only? " + std::to_wstring(changes.size()) + L" setting(s) change. Undo is in Activity.\n\n" + list, L"Reset", false)) return;
    if (!RestoreKeepingHistory(changes, [&] { return SnapshotLookForUndo(L"Before reset: " + name); })) { AddToast(L"Reset failed. Nothing was changed.", col::err, 0); return; }
    ApplyLookNow();
}

inline void SupportRepairThoth() {
    if (TestGuard(L"Repair Thoth")) return;
    std::vector<std::wstring> missing, changed;
    const size_t differ = WebExtMismatches(&missing, &changed);
    if (!differ) { AddToast(SupportTr(L"The Thoth files already match this version. Nothing was written.", L"ملفات تحوت مطابقة لهذا الإصدار. لم يُكتب أي شيء."), col::ok, 0); return; }
    if (!Confirm(ak::RepairPreviewText(missing, changed, std::size(kWebExtFiles), ak::arabicUi), L"Repair", true)) return;
    std::wstring stamp = NowText(true);
    for (auto& ch : stamp) if (ch == L':' || ch == L' ') ch = L'-';
    const std::wstring backup = DataDir() + L"\\Backups\\web-extension-" + stamp;
    if (!ak::BackupFolderVerified(WebExtDir(), backup)) { LogE(L"Thoth repair not started: the backup could not be written."); AddToast(L"Backup failed. Nothing was changed.", col::err, 0); return; }
    const bool ok = WebExtWrite() && WebExtMismatchCount() == 0;   // WebExtWrite puts the old files back when it fails
    if (ok) LogOk(L"Thoth files repaired. Previous files: " + backup);
    else LogE(L"Thoth repair failed; the previous files were kept. Backup: " + backup);
    AddToast(ok ? SupportTr(L"Thoth repaired: ", L"اتصلح تحوت: ") + std::to_wstring(differ) + SupportTr(L" file(s) now match. Reload the extension. The old files are in Backups.", L" ملف بقى مطابق. اعمل Reload للإضافة. الملفات القديمة في Backups.")
                : SupportTr(L"Thoth repair failed; the old files were kept. See the log.", L"فشل إصلاح تحوت، والملفات القديمة زي ما هي. راجع السجل."), ok ? col::ok : col::err, 0);
    SupportRunChecks();
}

// 4.6 (N1): "something broke". The server address is kReportHost in device_ban.h.

// The report's facts, one per line ("name: value"), which is what the Worker counts.
inline std::wstring SupportProblemFacts() {
    const auto line = [](const wchar_t* name, const std::wstring& v) { return v.empty() ? std::wstring() : std::wstring(name) + L": " + v + L"\r\n"; };
    std::wstring t = line(L"cpu", RegStr(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString"));
    for (const wchar_t* n : {L"0000", L"0001"})
        t += line(L"gpu", RegStr(HKEY_LOCAL_MACHINE, std::wstring(L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\") + n, L"DriverDesc"));
    t += line(L"mod-stopped", Cfg().Str(L"guard.disabled", L""));
    SupportRunChecks();
    for (const auto& row : Support().rows) if (row.state == ak::CompState::Problem) t += line(L"problem", row.name + L" (" + row.detail + L")");
    for (const auto& m : GuardMods()) if (m.enabled) t += line(L"mod-on", m.id);
    return t;
}

// The report exactly as it is shown, saved or sent: built from facts, then cleaned of names, paths and keys.
inline std::wstring SupportReportBuild(const std::wstring& note) {
    const auto& snap = Snapshot();
    int activeMods = 0;
    for (const auto& m : snap.mods) if (m.enabled) ++activeMods;
    return Utf8ToW(ak::RedactText(WToUtf8(BuildSanitizedProblemReport(
        kVersionLabel, snap.ver.build, ActiveTheme().id, activeMods, note, SupportProblemFacts())), ak::CurrentIdentity()));
}
inline void SupportReportSend(const std::string& utf8) {
    RunOp(L"Send problem report", [utf8] {
        const std::string body = "{\"text\":\"" + ak::AnubisClient::EscapeJson(utf8) + "\"}";
        std::string reply; DWORD status = 0;
        return ak::AnubisClient::HttpPostJson(kReportHost, L"/", body, 10000, reply, status);
    });
}
// 4.6 (N2): asked once; the answer can be changed under Privacy. Nothing is asked while there is nowhere to send.
inline void SupportAskAutoReport() {
    if (!kReportHost[0] || kTestBuild || g_selftest || Cfg().Bool(L"report.asked", false)) return;
    const bool yes = Confirm(SupportTr(L"When a mod is switched off after crashes, send an anonymous report by itself? Version, Windows build, processor, graphics, mods and failed parts. No names, paths, chats or keys.",
                                       L"لما مود يتقفل بسبب أعطال، نبعت تقرير مجهول لوحده؟ فيه الإصدار ونسخة ويندوز والمعالج وكارت الشاشة والمودات والأجزاء المتعطلة. من غير أسماء أو مسارات أو محادثات أو مفاتيح."),
                             SupportTr(L"Allow", L"موافق").c_str(), false);
    Cfg().SetBool(L"report.asked", true); Cfg().SetBool(L"report.auto", yes); Cfg().Save();
}
// Once for each mod the guard switched off.
inline void SupportAutoReport() {
    if (!kReportHost[0] || kTestBuild || g_selftest || g_busy || !Cfg().Bool(L"report.auto", false)) return;
    const std::wstring off = Cfg().Str(L"guard.disabled", L"");
    if (off.empty() || Cfg().Str(L"report.sentFor", L"") == off) return;
    Cfg().SetStr(L"report.sentFor", off); Cfg().Save();
    SupportReportSend(WToUtf8(SupportReportBuild(L"")));
}

inline void SupportReportProblem() {
    if (TestGuard(L"Report a problem")) return;
    const bool online = kReportHost[0] != 0;
    std::wstring note;
    if (!PromptText(SupportTr(L"Something broke", L"فيه حاجة باظت"),
                    SupportTr(L"What happened? (optional). You will see the report before anything is done with it.",
                              L"إيه اللي حصل؟ (اختياري). هتشوف التقرير قبل ما يحصل بيه أي حاجة."), note)) return;
    const std::wstring report = SupportReportBuild(note);
    if (!Confirm(report, online ? L"Send" : L"Save", false)) return;
    const std::wstring logsDir = DataDir() + L"\\Logs";
    EnsureDir(logsDir);
    const std::wstring outPath = logsDir + L"\\problem_report.txt";
    const std::string utf8 = WToUtf8(report);
    const bool saved = WriteAtomic(outPath, reinterpret_cast<const uint8_t*>(utf8.data()), utf8.size());
    if (!online) {
        if (saved) { AddToast(SupportTr(L"Report saved to Logs.", L"اتحفظ التقرير في مجلد السجلات."), col::ok, 0); ShellExecuteW(nullptr, L"open", outPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
        else AddToast(SupportTr(L"Could not save the report.", L"تعذّر حفظ التقرير."), col::err, 0);
        return;
    }
    SupportReportSend(utf8);
}

inline void SupportSection(Ctx& c) {
    auto& s = Support();
    Section(c, L"Health Center", L"The state of each part, where it was read from and when. Nothing is repaired on its own.");
    if (s.recheck.exchange(false)) SupportRunChecks();
    // One button checks both: the parts now, then every installed file in the background.
    Buttons(c, {{L"Run checks", Btn::Primary, !g_busy, [] {
                    SupportRunChecks();
                    RunOp(L"Check program files", [] {
                        const auto result = ak::CheckInstalled(AppDir(), kVersion);
                        { std::lock_guard<std::mutex> lk(Support().fileMx); Support().files = result; Support().filesAt = NowText(true); }
                        Support().recheck = true;
                        return !result.known || result.Clean();
                    }, false, false, true); }}});
    for (const auto& row : s.rows)
        Para(c, ak::ComponentLine(row), c.u.f.small, row.state == ak::CompState::Problem ? col::warn : row.state == ak::CompState::Ok ? col::text : col::sub);
    {
        std::lock_guard<std::mutex> lk(s.fileMx);
        size_t shown = 0;
        for (const auto& f : s.files.missing) if (shown++ < 8) Para(c, L"Missing: " + f, c.u.f.small, col::warn);
        for (const auto& f : s.files.changed) if (shown++ < 8) Para(c, L"Changed: " + f, c.u.f.small, col::warn);
        if (!s.files.missing.empty() || !s.files.changed.empty())
            Para(c, SupportTr(L"Repair preview: running the AnkhCore installer again writes these files back (", L"معاينة الإصلاح: تشغيل مثبّت عنخ كور تاني هيكتب الملفات دي من جديد (") +
                    std::to_wstring(s.files.missing.size() + s.files.changed.size()) +
                    SupportTr(L"). Your settings and saved copies stay. Nothing is written from this page.", L"). إعداداتك ونسخك المحفوظة هتفضل. الصفحة دي مش بتكتب أي حاجة."), c.u.f.small, col::sub);
    }

    SupportReportSection(c);

    Section(c, L"Restart one part", L"Only the part you choose. A part that is switched off stays off. The monitoring engine is not restarted here: it holds the fan control.");
    Buttons(c, {{L"Restart Sidebar", Btn::Secondary, g_sidebarOn && !g_busy, [] {
                    if (g_selftest || !g_sidebarOn) return;
                    ToggleSidebar(false,false); ToggleSidebar(true,false); SupportRunChecks(); }},
                {L"Restart Mini", Btn::Secondary, g_miniOn && !g_busy, [] {
                    if (g_selftest || !g_miniOn) return;
                    ToggleMini(false,false); ToggleMini(true,false); SupportRunChecks(); }},
                {L"Restart Ptah", Btn::Secondary, WindhawkInstalled() && !g_busy, [] {
                    if (TestGuard(L"Restart Ptah")) return;
                    RunOp(L"Restart Ptah", [] { return RestartWindhawk(); }); }}});

    Section(c, L"Reset one group", L"Choose a group. The changes are listed before anything is written.");
    Buttons(c, {{L"Reset appearance", Btn::Secondary, !g_busy, [] { SupportResetScope(L"appearance.", L"Appearance"); }},
                {L"Reset dashboard", Btn::Secondary, !g_busy, [] { SupportResetScope(L"dashboard.", L"Dashboard"); }},
                {L"Reset Sidebar look", Btn::Secondary, !g_busy, [] { SupportResetScope(L"sidebar.", L"Sidebar look"); }},
                {L"Reset Mini look", Btn::Secondary, !g_busy, [] { SupportResetScope(L"mini.", L"Mini look"); }},
                {L"Reset navigation", Btn::Secondary, !g_busy, [] { SupportResetScope(L"nav.", L"Navigation"); }}});

    Section(c, L"Thoth files", L"Repair backs up the folder, writes this build's files and compares them. A failed write puts the old files back.");
    Buttons(c, {{L"Repair Thoth files", Btn::Secondary, !g_busy, [] { SupportRepairThoth(); }}});

    if (!s.usage.empty()) { Section(c, L"Processor and memory"); Para(c, s.usage, c.u.f.small, col::text); }
    if (!s.compat.empty()) { Section(c, L"On this PC"); Para(c, s.compat, c.u.f.small, col::text); }

    Section(c, L"Startup recovery", L"If the main window stops working, exit from the tray and run AnkhCore.exe --recovery. It opens a small dialog without loading the dashboard.");
    Section(c, L"Report a problem", L"A cleaned report: version, Windows build, processor, graphics, mods and failed parts. No names, paths, chats or keys.");
    Buttons(c, {{SupportTr(L"Something broke", L"فيه حاجة باظت"), Btn::Primary, !g_busy, [] { SupportReportProblem(); }}});

    Section(c, L"Local files");
    Para(c, L"Data folder: " + DataDir(), c.u.f.small, col::sub);
    Para(c, L"Settings file: " + Cfg().Path(), c.u.f.small, col::sub);
    Buttons(c, {{L"Open data folder", Btn::Secondary, true, [] { if (TestGuard(L"Open data folder")) return; EnsureDir(DataDir()); ShellExecuteW(nullptr, L"open", DataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL); }},
                {L"Open log folder", Btn::Secondary, true, [] { if (TestGuard(L"Open log folder")) return; ShellExecuteW(nullptr, L"open", (DataDir() + L"\\Logs").c_str(), nullptr, nullptr, SW_SHOWNORMAL); }}});
}

inline void PrivacySection(Ctx& c) {
    Section(c, L"On this PC");
    Para(c, Cfg().Bool(L"clipboard.enabled", false) ? L"Clipboard history enabled. Profiles can pause recording." : L"Clipboard history disabled. Nothing copied is recorded.", c.u.f.small, col::text);
    Buttons(c, {{L"Manage clipboard", Btn::Secondary, true, [] { NavGo(PClipboard); }},
                {L"Browser controls", Btn::Secondary, true, [] { NavGo(PAppBrowsers); }}});
    Para(c, L"Saved Thoth sessions include complete web addresses. Delete them in the extension under Open tabs.", c.u.f.small, col::sub);
    Para(c, L"Settings, logs and backups stay on this PC. Clipboard history is off by default. When enabled, it is encrypted for your Windows account.", c.u.f.small, col::sub);
    Section(c, L"Delete local data", L"Each button asks first. Deleted data cannot be brought back.");
    Buttons(c, {{L"Clear clipboard history", Btn::Secondary, true, [] {
                    if (TestGuard(L"Clear clipboard history") || !Confirm(L"Delete every clipboard item that is not pinned?", L"Delete", true)) return;
                    const size_t n = ak::ClipStore().ClearManual(ak::ClipboardClearMode::UnpinnedAll);
                    AddToast(std::to_wstring(n) + L" clipboard item(s) deleted.", col::ok, 0); }},
                {L"Forget Anubis notes", Btn::Secondary, true, [] {
                    if (TestGuard(L"Forget Anubis notes") || !Confirm(L"Delete everything Anubis was asked to remember?", L"Delete", true)) return;
                    MemLoad(); const size_t n = g_mem.size(); g_mem.clear();
                    AddToast(MemSave() ? std::to_wstring(n) + L" note(s) deleted." : L"The notes could not be deleted.", col::ok, 0); }}});
    Section(c, L"Online services");
    Para(c, AnubisOnlineState() == 1 ? L"Online Anubis answers: allowed by you." : L"Online Anubis answers: off. Nothing from the chat leaves this PC.", c.u.f.small, col::text);
    if (AnubisOnlineState() == 1)
        Buttons(c, {{L"Turn online answers off", Btn::Secondary, true, [] { if (g_selftest) return; Cfg().SetInt(L"anubis.online", 0); Cfg().Save(); InvalidateRect(g_wnd, nullptr, FALSE); }}});
    Para(c, L"AnkhCore does not send usage data. It checks GitHub for AnkhCore releases and uses UniGetUI to check other apps when you ask. Online Anubis answers require your permission and can send your message and recent chat to the online services that are set up, at the same time.", c.u.f.small, col::sub);
    if (kReportHost[0]) {
        const bool autoReport = Cfg().Bool(L"report.auto", false);
        Para(c, autoReport ? L"A problem report is sent after you read it and press Send, and by itself (no names, paths, chats or keys) when a mod is switched off after crashes."
                           : L"A problem report is sent only after you read it and press Send.", c.u.f.small, col::sub);
        Buttons(c, {{autoReport ? L"Stop automatic reports" : L"Allow automatic reports", Btn::Secondary, true, [] {
            if (g_selftest) return; Cfg().SetBool(L"report.asked", true); Cfg().SetBool(L"report.auto", !Cfg().Bool(L"report.auto", false)); Cfg().Save(); InvalidateRect(g_wnd, nullptr, FALSE); }}});
    }
    Buttons(c, {{L"Anubis AI settings", Btn::Secondary, true, [] { ShowSettingsTopic(SettingsTopic::Anubis); }}});
}
