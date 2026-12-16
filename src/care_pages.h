// AnkhCore 3.1 System Care pages: Smart Cleaner, AutoCare, Registry Care, DeepScan, Self Repair and the Health Report.
// Not a standalone header: app.cpp includes it right after util_pages.h and shares its helpers (namespace uip).
// A check that could not run is shown as "not checked", never as healthy; "Fixed" is only what the engine verified.
#pragma once

namespace uip {

const wchar_t* const kAutoCareTask = L"AnkhCore\\AutoCare";   // RemoveInstall() deletes it with the other tasks
uint64_t NowTicks() { FILETIME f{}; GetSystemTimeAsFileTime(&f); return (static_cast<uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime; }
void SystemDriveSpace(uint64_t& total, uint64_t& free) {
    wchar_t win[MAX_PATH] = {}; GetWindowsDirectoryW(win, MAX_PATH);
    const std::wstring root = std::wstring(win).substr(0, 3);
    ULARGE_INTEGER a{}, t{}, f{};
    total = free = 0;
    if (GetDiskFreeSpaceExW(root.c_str(), &a, &t, &f)) { total = t.QuadPart; free = f.QuadPart; }
}
void OpenSavedFile(const std::wstring& p) { ShowInExplorer(p); }
void SaveText(const std::wstring& path, const std::string& text, std::wstring& result, bool& bad) {
    bad = !WriteAll(path, reinterpret_cast<const uint8_t*>(text.data()), text.size());
    result = bad ? L"The file could not be saved." : L"Saved " + path;
}

// ================================================================ Smart Cleaner
struct CleanUi { bool have = false; CleanScan scan; std::set<std::wstring> selected; std::vector<CleanInsight> insights; bool haveDone = false; CleanReportOut done; } g_cl;

void SmartScanNow() {
    const auto ignore = CareIgnoreNow();
    Start(L"Smart Cleaner scan", [ignore] {
        const CleanEnv env = LiveCleanEnv();
        CleanScan s = SmartScan(DefaultCleanCategories(), ignore, env, &g_cancel);
        const std::wstring history = SubDir(L"cleaner") + L"\\snapshots.txt";
        uint64_t total = 0, free = 0; SystemDriveSpace(total, free);
        std::vector<CleanInsight> ins = CleanInsights(LoadSnapshots(history), s, total, free);
        if (!s.cancelled) { MadeDir(L"cleaner"); SaveSnapshot(history, SnapshotOf(s, NowTicks())); }
        std::lock_guard<std::recursive_mutex> g2(g_m);
        g_cl.scan = std::move(s); g_cl.insights = std::move(ins); g_cl.have = true; g_cl.haveDone = false; g_cl.selected.clear();
        for (const auto& r : g_cl.scan.categories)
            if (r.category.cls == CleanClass::Safe && r.blocked.empty() && r.count) g_cl.selected.insert(r.category.id);   // REVIEW is never pre-selected
        return !g_cl.scan.cancelled;
    });
}

void PageCleaner(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"Smart Cleaner", L"SAFE items are rebuilt by Windows or the program. REVIEW items are never ticked for you. PROTECTED items are only measured.");
    Buttons(c, {{g_cl.have ? L"Scan again" : L"Scan", Btn::Primary, Idle(), [] { SmartScanNow(); }}});
    if (g_cl.haveDone) {
        Section(c, L"Last cleaning", L"Removed " + Plural(g_cl.done.deleted, L"item", L"items") + L", " + FormatBytes(g_cl.done.bytes) + (g_cl.done.cancelled ? L" (cancelled)." : L"."));
        for (const auto& d : g_cl.done.categories) {
            RowSpec r; r.title = d.title;
            r.desc = !d.skippedWhy.empty() ? L"Not cleaned: " + d.skippedWhy : Plural(d.deleted, L"item", L"items") + L" removed, " + N(d.inUse) + L" in use, " + N(d.changed) + L" changed since the scan, " + N(d.failed) + L" failed";
            r.right = FormatBytes(d.bytes); Row(c, r);
        }
    }
    if (!g_cl.have) { Para(c, L"The scan only reads. Nothing is removed until you choose and confirm.", c.u.f.small, col::sub); return; }
    if (g_cl.scan.cancelled) Para(c, L"The scan was cancelled, so nothing can be cleaned from it.", c.u.f.small, col::warn);
    for (const auto& i : g_cl.insights) Para(c, i.text, c.u.f.small, col::accent);
    for (const auto cls : {CleanClass::Safe, CleanClass::Review, CleanClass::Protected}) {
        Section(c, cls == CleanClass::Safe ? L"SAFE" : cls == CleanClass::Review ? L"REVIEW" : L"PROTECTED",
                cls == CleanClass::Protected ? L"Never cleaned." : FormatBytes(g_cl.scan.Bytes(cls)) + L" found.");
        for (const auto& res : g_cl.scan.categories) {
            if (res.category.cls != cls) continue;
            RowSpec r; r.title = res.category.title; r.desc = res.category.why;
            r.right = FormatBytes(res.bytes) + L"  \x00B7  " + Plural(res.count, L"item", L"items");
            if (!res.blocked.empty()) r.chips.push_back({res.blocked, col::warn});
            if (res.denied) r.chips.push_back({N(res.denied) + L" not readable", col::sub});
            if (cls != CleanClass::Protected && res.blocked.empty() && res.count) {
                const std::wstring id = res.category.id;
                r.check = g_cl.selected.count(id) ? 1 : 0;
                r.onCheck = [id] { if (g_cl.selected.count(id)) g_cl.selected.erase(id); else g_cl.selected.insert(id); Redraw(); };
            }
            Row(c, r);
        }
    }
    uint64_t bytes = 0; size_t review = 0;
    for (const auto& res : g_cl.scan.categories) if (g_cl.selected.count(res.category.id)) { bytes += res.bytes; if (res.category.cls == CleanClass::Review) ++review; }
    Buttons(c, {{L"Clean selected (" + FormatBytes(bytes) + L")", Btn::Primary, Idle() && !g_cl.selected.empty() && !g_cl.scan.cancelled, [bytes, review] {
        if (!Confirm(L"Permanently remove the selected items (about " + FormatBytes(bytes) + L")?" + (review ? L"\n\nIncluding " + Plural(review, L"REVIEW category", L"REVIEW categories") + L" you ticked yourself." : L"") + L"\n\nThis cannot be undone.", L"Clean", true)) return;
        const CleanScan scan = g_cl.scan; const std::set<std::wstring> sel = g_cl.selected;
        Start(L"Smart Cleaner", [scan, sel] {
            const CleanEnv env = LiveCleanEnv();
            std::set<std::wstring> approved;
            for (const auto& r : scan.categories) if (r.category.cls == CleanClass::Review && sel.count(r.category.id)) approved.insert(r.category.id);
            const CleanReportOut out = SmartClean(scan, sel, approved, env, &g_cancel, [](size_t d, size_t t) { Progress(d, t, L"Cleaning..."); });
            MadeDir(L"cleaner"); LogCleanReport(SubDir(L"cleaner") + L"\\history.txt", out, L"Smart Cleaner");
            std::lock_guard<std::recursive_mutex> g2(g_m);
            g_cl.done = out; g_cl.haveDone = true; g_cl.have = false; g_cl.selected.clear();
            return !out.cancelled;
        });
    }}});
}

// ================================================================ AutoCare (off until turned on; a Windows scheduled task, no service)
AutoCareConfig LoadAutoCare() {
    AutoCareConfig c;
    c.enabled = Cfg().Bool(L"autocare.enabled", false);
    c.paused = Cfg().Bool(L"autocare.paused", false);
    c.mode = static_cast<CareMode>(Cfg().Int(L"autocare.mode", 0, 0, 2));
    c.schedule = static_cast<CareSchedule>(Cfg().Int(L"autocare.schedule", static_cast<int>(CareSchedule::Weekly), 0, 5));
    c.everyDays = Cfg().Int(L"autocare.everyDays", 3, 1, 365);
    c.hour = Cfg().Int(L"autocare.hour", 14, 0, 23);
    c.onlyOnPower = Cfg().Bool(L"autocare.onlyOnPower", true);
    const std::wstring cats = Cfg().Str(L"autocare.categories", L"");
    for (size_t a = 0; a < cats.size();) { size_t b = cats.find(L';', a); if (b == std::wstring::npos) b = cats.size(); if (b > a) c.categories.insert(cats.substr(a, b - a)); a = b + 1; }
    return c;
}
void SaveAutoCare(const AutoCareConfig& c) {
    Cfg().SetBool(L"autocare.enabled", c.enabled); Cfg().SetBool(L"autocare.paused", c.paused);
    Cfg().SetInt(L"autocare.mode", static_cast<int>(c.mode)); Cfg().SetInt(L"autocare.schedule", static_cast<int>(c.schedule));
    Cfg().SetInt(L"autocare.everyDays", c.everyDays); Cfg().SetInt(L"autocare.hour", c.hour); Cfg().SetBool(L"autocare.onlyOnPower", c.onlyOnPower);
    std::wstring cats; for (const auto& s : c.categories) cats += s + L";";
    Cfg().SetStr(L"autocare.categories", cats); Cfg().Save();
}
std::wstring CurrentSidText() {
    std::vector<uint8_t> sid = ak::util::CurrentUserSid();
    LPWSTR s = nullptr; std::wstring out;
    if (!sid.empty() && ConvertSidToStringSidW(sid.data(), &s) && s) { out = s; LocalFree(s); }
    return out;
}
std::wstring SchtasksExe() { wchar_t sys[MAX_PATH] = {}; GetSystemDirectoryW(sys, MAX_PATH); return std::wstring(sys) + L"\\schtasks.exe"; }
void RemoveAutoCareTask() { Run(SchtasksExe(), std::wstring(L"/Delete /TN \"") + kAutoCareTask + L"\" /F", true, 60000); }
// Writes or removes the scheduled task so that it matches the saved settings. Returns "" when Windows accepted it.
std::wstring ApplyAutoCareTask(const AutoCareConfig& c) {
    if (!c.enabled) { RemoveAutoCareTask(); return L""; }
    const std::wstring sid = CurrentSidText();
    if (sid.empty()) return L"Your account could not be identified.";
    const std::wstring xml = AutoCareTaskXml(c, SelfPath(), sid);
    const std::wstring file = MadeDir(L"autocare") + L"\\task.xml";
    std::string bytes("\xFF\xFE", 2);
    bytes.append(reinterpret_cast<const char*>(xml.data()), xml.size() * sizeof(wchar_t));
    if (!WriteAll(file, reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size())) return L"The task file could not be written.";
    const DWORD rc = Run(SchtasksExe(), std::wstring(L"/Create /TN \"") + kAutoCareTask + L"\" /XML \"" + file + L"\" /F", true, 60000);
    return rc == 0 ? L"" : L"Windows did not accept the scheduled task (code " + N(rc) + L").";
}
// One AutoCare run: used by the scheduled task (--autocare, no window) and by Run now.
AutoCareRun AutoCareOnce(bool runNow, const std::atomic<bool>* cancel) {
    const AutoCareConfig cfg = LoadAutoCare();
    const std::wstring stamp = MadeDir(L"autocare") + L"\\last-run.txt";
    const uint64_t lastRun = _strtoui64(ReadText(stamp).c_str(), nullptr, 10);
    AutoCareConditions cond = LiveCareConditions(lastRun);
    cond.runNow = runNow;
    uint64_t total = 0, free = 0; SystemDriveSpace(total, free);
    const AutoCareRun r = RunAutoCare(cfg, cond, DefaultCleanCategories(), CareIgnoreNow(), LiveCleanEnv(), MadeDir(L"cleaner") + L"\\history.txt", total, free, cancel);
    if (r.ran) { const std::string t = std::to_string(cond.now); WriteAtomic(stamp, reinterpret_cast<const uint8_t*>(t.data()), t.size()); }
    if (r.ran && !runNow) {   // 3.8.1: a scheduled run that leaves work for the person leaves Anubis a note (the app shows it)
        uint64_t waiting = 0;
        for (const auto& cat : r.scan.categories) if (cat.blocked.empty() && !r.action.clean.count(cat.category.id)) waiting += cat.bytes;
        if (waiting >= 1024ull * 1024 * 1024 || (total && free * 10 < total)) {
            const std::string t = WToUtf8(L"AutoCare: " + FormatBytes(waiting) + L" waiting for review, " + FormatBytes(free) + L" free on the system drive.");
            WriteAtomic(MadeDir(L"autocare") + L"\\alert.txt", reinterpret_cast<const uint8_t*>(t.data()), t.size());
        }
    }
    return r;
}
struct AutoUi { std::wstring result; bool bad = false; } g_auto;

void AutoChange(const std::function<void(AutoCareConfig&)>& edit) {
    AutoCareConfig c = LoadAutoCare();
    const bool wasOn = c.enabled;
    edit(c);
    if (TestGuard(L"Change AutoCare")) return;
    SaveAutoCare(c);
    if (c.enabled || wasOn) { const std::wstring e = ApplyAutoCareTask(c); g_auto.bad = !e.empty(); g_auto.result = !e.empty() ? e : c.enabled ? L"The schedule was saved in Windows." : L"AutoCare is off and its scheduled task was removed."; }
    Redraw();
}

void PageAutoCare(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    const AutoCareConfig cfg = LoadAutoCare();
    Section(c, L"AutoCare", L"Off until you turn it on. It uses a Windows scheduled task, runs, records what it did and exits. It never cleans REVIEW items and never touches the registry.");
    RowSpec on; on.icon = L"\xE823"; on.title = L"AutoCare"; on.desc = cfg.enabled ? (cfg.paused ? L"On, paused" : L"On") : L"Off"; on.toggle = cfg.enabled ? 1 : 0; on.enabled = Idle();
    on.onToggle = [] { AutoChange([](AutoCareConfig& x) { x.enabled = !x.enabled; x.paused = false; }); };
    Row(c, on);
    ResultLine(c, g_auto.result, g_auto.bad);
    if (cfg.enabled) { RowSpec p; p.title = L"Pause"; p.desc = L"Keeps the settings but does not run."; p.toggle = cfg.paused ? 1 : 0; p.onToggle = [] { AutoChange([](AutoCareConfig& x) { x.paused = !x.paused; }); }; Row(c, p); }
    auto mode = [](CareMode m) { return [m] { AutoChange([m](AutoCareConfig& x) { x.mode = m; }); }; };
    Chips(c, L"When it runs", {{L"Scan only", cfg.mode == CareMode::Manual, mode(CareMode::Manual)}, {L"Smart: clean when worth it", cfg.mode == CareMode::Smart, mode(CareMode::Smart)}, {L"Always clean what I allowed", cfg.mode == CareMode::Silent, mode(CareMode::Silent)}});
    auto sch = [](CareSchedule s) { return [s] { AutoChange([s](AutoCareConfig& x) { x.schedule = s; }); }; };
    Chips(c, L"Schedule", {{L"Daily", cfg.schedule == CareSchedule::Daily, sch(CareSchedule::Daily)}, {L"Every 3 days", cfg.schedule == CareSchedule::EveryNDays, sch(CareSchedule::EveryNDays)},
                           {L"Weekly", cfg.schedule == CareSchedule::Weekly, sch(CareSchedule::Weekly)}, {L"Monthly", cfg.schedule == CareSchedule::Monthly, sch(CareSchedule::Monthly)},
                           {L"When idle", cfg.schedule == CareSchedule::WhenIdle, sch(CareSchedule::WhenIdle)}, {L"After sign-in", cfg.schedule == CareSchedule::AtStartup, sch(CareSchedule::AtStartup)}});
    std::vector<ChipOpt> hours;
    for (int h : {2, 9, 14, 20, 23}) hours.push_back({std::to_wstring(h) + L":00", cfg.hour == h, [h] { AutoChange([h](AutoCareConfig& x) { x.hour = h; }); }});
    Chips(c, L"Time", hours);
    Chips(c, L"Battery", {{L"Only on power", cfg.onlyOnPower, [] { AutoChange([](AutoCareConfig& x) { x.onlyOnPower = true; }); }}, {L"Also on battery above 40%", !cfg.onlyOnPower, [] { AutoChange([](AutoCareConfig& x) { x.onlyOnPower = false; }); }}});
    Section(c, L"What it may clean", L"Only SAFE categories. Nothing is allowed until you tick it.");
    for (const auto& cat : DefaultCleanCategories()) {
        if (cat.cls != CleanClass::Safe) continue;
        RowSpec r; r.title = cat.title; r.desc = cat.why; r.check = cfg.categories.count(cat.id) ? 1 : 0;
        const std::wstring id = cat.id;
        r.onCheck = [id] { AutoChange([id](AutoCareConfig& x) { if (x.categories.count(id)) x.categories.erase(id); else x.categories.insert(id); }); };
        Row(c, r);
    }
    Buttons(c, {{L"Run now", Btn::Primary, Idle() && cfg.enabled && !cfg.paused, [] {
        if (!Confirm(L"Run AutoCare now with these settings?\n\nIn a cleaning mode it permanently removes the SAFE items you ticked.", L"Run now", false)) return;
        Start(L"AutoCare", [] {
            const AutoCareRun r = AutoCareOnce(true, &g_cancel);
            std::lock_guard<std::recursive_mutex> g2(g_m);
            g_auto.bad = !r.ran;
            g_auto.result = r.gate.decision != CareDecision::Run ? L"Not run: " + r.gate.reason : r.action.summary + (r.report.deleted ? L" Removed " + Plural(r.report.deleted, L"item", L"items") + L" (" + FormatBytes(r.report.bytes) + L")." : L"");
            return r.ran;
        });
    }}});
}

// ================================================================ Registry Care
struct RegUi { bool have = false; RegScanReport rep; std::set<size_t> pick; std::wstring result; bool bad = false; std::vector<OpIssue> issues; std::vector<RegBackup> backups; ULONGLONG backupsAt = 0; } g_reg;

void RegScanNow() {
    Start(L"Registry Care scan", [] {
        RegScanReport r = ScanRegistry(LiveRegEnv(), &g_cancel);
        std::lock_guard<std::recursive_mutex> g2(g_m);
        g_reg.rep = std::move(r); g_reg.have = true; g_reg.pick.clear();
        return !g_reg.rep.cancelled;
    });
}

void PageRegCare(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"Registry Care", L"Looks only for leftovers of removed programs: uninstall entries, startup entries and application paths. It does not promise a faster PC.");
    Buttons(c, {{g_reg.have ? L"Scan again" : L"Scan", Btn::Primary, Idle(), [] { g_reg.result.clear(); g_reg.issues.clear(); RegScanNow(); }}});
    ResultLine(c, g_reg.result, g_reg.bad);
    if (g_reg.have) {
        const RegScanReport& r = g_reg.rep;
        Section(c, L"Findings", Plural(r.checked, L"entry", L"entries") + L" checked, " + Plural(r.findings.size(), L"leftover", L"leftovers") + L". " + N(r.installerManaged) + L" managed by Windows Installer and " + N(r.unverifiable) + L" that cannot be verified were left alone.");
        if (r.findings.empty()) Para(c, r.cancelled ? L"The scan was cancelled." : L"No leftovers were found in these places.", c.u.f.small, col::ok);
        for (size_t i = 0; i < r.findings.size() && i < 200; ++i) {
            const RegFinding& f = r.findings[i];
            RowSpec row; row.title = f.name.empty() ? f.Path() : f.name;
            row.desc = std::wstring(RegKindName(f.kind)) + L": " + f.reason + L"\n" + Short(f.Path()) + (f.isValue ? L"  [" + f.valueName + L"]" : L"");
            row.chips.push_back({L"Confidence: " + f.Confidence(), f.highConfidence ? col::ok : col::warn});
            row.check = g_reg.pick.count(i) ? 1 : 0;
            row.onCheck = [i] { if (g_reg.pick.count(i)) g_reg.pick.erase(i); else g_reg.pick.insert(i); Redraw(); };
            Row(c, row);
        }
        if (!r.findings.empty()) Buttons(c, {{L"Remove " + N(g_reg.pick.size()) + L" selected", Btn::Primary, Idle() && !g_reg.pick.empty(), [] {
            if (!Confirm(L"Remove the selected registry entries?\n\nA full backup is saved and checked first, so you can restore them.", L"Remove", true)) return;
            std::vector<RegFinding> chosen; for (size_t i : g_reg.pick) if (i < g_reg.rep.findings.size()) chosen.push_back(g_reg.rep.findings[i]);
            Start(L"Remove registry leftovers", [chosen] {
                const RegCleanResult res = CleanRegistry(chosen, true, MadeDir(L"registry"), LiveRegEnv());
                std::lock_guard<std::recursive_mutex> g2(g_m);
                g_reg.bad = !res.error.empty() || !res.skipped.empty();
                g_reg.result = !res.error.empty() ? res.error : L"Removed " + Plural(res.removed, L"entry", L"entries") + (res.skipped.empty() ? L"." : L"; " + N(res.skipped.size()) + L" were skipped.") + (res.backupPath.empty() ? L"" : L" Backup: " + res.backupPath);
                g_reg.issues = res.skipped; g_reg.have = false; g_reg.backupsAt = 0;
                return res.error.empty();
            });
        }}});
    }
    IssueList(c, g_reg.issues, L"Skipped");
    if (!g_reg.backupsAt || GetTickCount64() - g_reg.backupsAt > 10000) { g_reg.backups = ListRegBackups(SubDir(L"registry")); g_reg.backupsAt = GetTickCount64(); }
    if (!g_reg.backups.empty()) {
        Section(c, L"Backups", L"Restore never overwrites an entry that exists again.");
        for (size_t i = 0; i < g_reg.backups.size() && i < 10; ++i) {
            const RegBackup& b = g_reg.backups[i];
            RowSpec row; row.icon = L"\xE81C"; row.title = b.created.empty() ? NameOf(b.path) : b.created;
            row.desc = b.valid ? Plural(b.entries.size(), L"entry", L"entries") + L"  \x00B7  " + NameOf(b.path) : L"Damaged: " + b.error;
            const std::wstring p = b.path; const size_t count = b.entries.size();
            row.buttons = {{L"Restore", Btn::Secondary, Idle() && b.valid, [p, count] {
                if (!Confirm(L"Restore the entries saved in this backup?", L"Restore", false)) return;
                Start(L"Restore registry backup", [p, count] {
                    std::set<size_t> all; for (size_t k = 0; k < count; ++k) all.insert(k);
                    const RegRestoreResult rr = RestoreRegBackup(p, all, LiveRegEnv());
                    std::lock_guard<std::recursive_mutex> g2(g_m);
                    g_reg.bad = !rr.error.empty() || !rr.failed.empty();
                    g_reg.result = !rr.error.empty() ? rr.error : L"Restored " + N(rr.restored) + L", already there " + N(rr.alreadyThere) + (rr.failed.empty() ? L"." : L", failed " + N(rr.failed.size()) + L".");
                    g_reg.issues = rr.failed; g_reg.have = false;
                    return !g_reg.bad;
                });
            }}};
            Row(c, row);
        }
    }
}

// ================================================================ DeepScan, Health Report
struct ScanUi { bool have = false; DsReport rep; uint64_t time = 0; bool deep = false; std::vector<std::wstring> queue; std::wstring result; bool bad = false; } g_ds;

std::wstring ScansDir() { return SubDir(L"scans"); }
std::wstring IgnoreFile() { return UtilDir() + L"\\ignored-findings.txt"; }
std::wstring RepairHistoryFile() { return UtilDir() + L"\\repair-history.txt"; }

void DeepScanNow() {
    const bool deep = g_ds.deep;
    Start(L"DeepScan", [deep] {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        DsOptions o; o.integrityQuick = true; o.integrityDeep = deep;
        DsReport r = RunDeepScan(LiveProbes(o), &g_cancel, [](size_t d, size_t t, const std::wstring& title) { Progress(d, t, title); });
        const uint64_t now = NowTicks();
        if (!r.cancelled) SaveScan(MadeDir(L"scans"), r, now, -1);
        if (SUCCEEDED(com)) CoUninitialize();
        std::lock_guard<std::recursive_mutex> g2(g_m);
        g_ds.rep = std::move(r); g_ds.time = now; g_ds.have = true;
        return !g_ds.rep.cancelled;
    });
}
void FindingRow(Ctx& c, const DsFinding& f, bool allowIgnore) {
    RowSpec row; row.title = f.title; row.desc = f.evidence + (f.advice.empty() ? L"" : L"\n" + f.advice);
    row.chips.push_back({DsSeverityName(f.severity), f.severity == DsSeverity::Critical ? col::err : f.severity == DsSeverity::Warning ? col::warn : col::sub});
    row.chips.push_back({f.confirmed ? L"Confirmed" : L"Possible", f.confirmed ? col::accent : col::sub});
    const std::wstring repair = f.repair, id = f.id;
    if (!repair.empty()) {
        if (repair == L"settings.security") row.buttons.push_back({L"Open Windows Security", Btn::Secondary, true, [] { if (!g_selftest && !kTestBuild) ShellExecuteW(g_wnd, L"open", L"windowsdefender:", nullptr, nullptr, SW_SHOWNORMAL); }});
        else if (repair == L"cleaner.open") row.buttons.push_back({L"Open Smart Cleaner", Btn::Secondary, true, [] { NavGo(PUCleaner); }});
        else if (repair == L"registrycare.open") row.buttons.push_back({L"Open Registry Care", Btn::Secondary, true, [] { NavGo(PURegCare); }});
        else if (!RepairIsNavigation(repair) && FindRepair(repair)) row.buttons.push_back({L"Open repair", Btn::Secondary, true, [repair] {
            if (std::find(g_ds.queue.begin(), g_ds.queue.end(), repair) == g_ds.queue.end()) g_ds.queue.push_back(repair);
            NavGo(PURepair);
        }});
    }
    if (allowIgnore && !id.empty()) row.buttons.push_back({L"Ignore", Btn::Secondary, Idle(), [id] {
        if (TestGuard(L"Ignore a finding")) return;
        auto set = LoadIgnoredFindings(IgnoreFile()); set.insert(id); EnsureDir(UtilDir()); SaveIgnoredFindings(IgnoreFile(), set); Redraw();
    }});
    Row(c, row);
}

void PageDeepScan(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"DeepScan", L"Read-only health checks of Windows integrity, storage, drivers, services, startup, security and performance. A check that cannot run is reported as not checked.");
    Chips(c, L"Integrity", {{L"Quick", !g_ds.deep, [] { g_ds.deep = false; }}, {L"Deep (DISM and SFC, many minutes)", g_ds.deep, [] { g_ds.deep = true; }}});
    Buttons(c, {{g_ds.have ? L"Scan again" : L"Start DeepScan", Btn::Primary, Idle(), [] { DeepScanNow(); }}, {L"Health Report", Btn::Secondary, true, [] { NavGo(PUReport); }}});
    if (!g_ds.have) return;
    const DsReport& r = g_ds.rep;
    if (r.cancelled) Para(c, L"The scan was cancelled: checks that did not run are marked below, and this scan is not saved.", c.u.f.small, col::warn);
    Section(c, L"Findings", Plural(r.findings.size(), L"finding", L"findings") + L", " + Plural(r.NotChecked(), L"check not run", L"checks not run") + L".");
    if (r.findings.empty()) Para(c, L"The checks that ran found nothing to report.", c.u.f.small, col::ok);
    const auto ignored = LoadIgnoredFindings(IgnoreFile());
    size_t shown = 0, hidden = 0;
    for (const auto& f : r.findings) { if (ignored.count(f.id)) { ++hidden; continue; } if (++shown <= 100) FindingRow(c, f, true); }
    if (hidden) Para(c, Plural(hidden, L"ignored finding is", L"ignored findings are") + L" hidden (see Health Report).", c.u.f.small, col::sub);
    Section(c, L"Checks");
    for (const auto& k : r.checks) {
        RowSpec row; row.title = k.title; row.desc = k.ran ? L"" : k.whyNot;
        row.chips.push_back(k.ran ? std::make_pair(std::wstring(L"Checked"), col::ok) : std::make_pair(std::wstring(L"Not checked"), col::warn));
        Row(c, row);
    }
}

struct RepairUi { std::vector<RepairResult> results; } g_rp;

void RunOneRepair(const std::wstring& id, bool withoutPoint) {
    Start(L"Self Repair", [id, withoutPoint] {
        RepairConsent consent; consent.confirmed = true; consent.withoutRestorePoint = withoutPoint;
        EnsureDir(UtilDir());
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        const RepairResult r = RunRepair(id, consent, LiveRepairEnv(RepairHistoryFile()), &g_cancel);
        if (SUCCEEDED(com)) CoUninitialize();
        std::lock_guard<std::recursive_mutex> g2(g_m);
        g_rp.results.insert(g_rp.results.begin(), r);
        return r.Succeeded() || r.status == RepairStatus::NeedsRestart;
    });
}
void AskRepair(const std::wstring& id, bool withoutPoint) {
    const RepairProc* p = FindRepair(id);
    if (!p) return;
    std::wstring text = p->title + L"\n\n" + p->explanation;
    if (!p->changes.empty()) text += L"\n\nChanges: " + p->changes;
    if (!p->protection.empty()) text += L"\nProtection: " + p->protection;
    if (withoutPoint) text = L"Continue WITHOUT a System Restore point?\n\n" + text;
    if (p->level != RepairLevel::Diagnose && !Confirm(text, withoutPoint ? L"Continue anyway" : L"Run repair", withoutPoint)) return;
    RunOneRepair(id, withoutPoint);
}

void PageRepair(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"Self Repair", L"Each repair first confirms the problem, protects what it can, then checks the result. \"Fixed\" is shown only when a check confirms it.");
    for (const auto& res : g_rp.results) {
        RowSpec r; r.title = res.title; std::wstring d;
        for (const auto& n : res.notes) d += (d.empty() ? L"" : L"\n") + n;
        if (!res.protectionNote.empty()) d += L"\n" + res.protectionNote;
        if (!res.recovery.empty()) d += L"\nIf you need it: " + res.recovery;
        r.desc = d;
        const bool good = res.status == RepairStatus::Fixed || res.status == RepairStatus::NotNeeded;
        r.chips.push_back({RepairStatusName(res.status), good ? col::ok : res.status == RepairStatus::Failed ? col::err : col::warn});
        const std::wstring id = res.id, setAside = res.setAside;
        if (res.status == RepairStatus::Refused && res.protectionNote.rfind(L"No System Restore point:", 0) == 0)
            r.buttons.push_back({L"Continue without one", Btn::Secondary, Idle(), [id] { AskRepair(id, true); }});
        if (!setAside.empty()) r.buttons.push_back({L"Put the old folder back", Btn::Secondary, Idle(), [setAside] {
            if (!Confirm(L"Put the previous Windows Update download folder back?", L"Restore", false)) return;
            Start(L"Restore update cache", [setAside] { const std::wstring e = RestoreUpdateCache(setAside, LiveRepairEnv(RepairHistoryFile())); (e.empty() ? LogOk : LogW)(L"Self Repair: " + (e.empty() ? std::wstring(L"the old update folder is back.") : e)); return e.empty(); });
        }});
        Row(c, r);
    }
    auto procRow = [&](const std::wstring& id, const RepairProc& p) {
        RowSpec r; r.icon = L"\xE90F"; r.title = p.title + (RepairArgument(id).empty() ? L"" : L": " + RepairArgument(id)); r.desc = p.explanation + (p.changes.empty() ? L"" : L"\n" + p.changes);
        r.chips.push_back({RepairLevelName(p.level), p.level == RepairLevel::Diagnose ? col::sub : p.level == RepairLevel::Safe ? col::ok : col::warn});
        if (p.restorePoint) r.chips.push_back({L"Restore point first", col::accent});
        if (p.mayNeedRestart) r.chips.push_back({L"May need a restart", col::warn});
        r.buttons = {{p.level == RepairLevel::Diagnose ? L"Check" : L"Run", Btn::Secondary, Idle(), [id] { AskRepair(id, false); }}};
        Row(c, r);
    };
    if (!g_ds.queue.empty()) {
        Section(c, L"Suggested by DeepScan");
        for (const auto& id : g_ds.queue) if (const RepairProc* p = FindRepair(id)) procRow(id, *p);
    }
    Section(c, L"All procedures");
    for (const auto& p : RepairProcedures()) if (p.id.rfind(L"service.start", 0) != 0) procRow(p.id, p);   // starting a service needs the name DeepScan found
}

struct ReportUi { std::wstring result; bool bad = false; std::vector<SavedScan> saved; ULONGLONG savedAt = 0; } g_hr;

void PageReport(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    if (!g_hr.savedAt || GetTickCount64() - g_hr.savedAt > 10000) { g_hr.saved = ListSavedScans(ScansDir()); g_hr.savedAt = GetTickCount64(); }
    std::vector<const SavedScan*> scans; for (const auto& s : g_hr.saved) if (s.valid) scans.push_back(&s);
    std::sort(scans.begin(), scans.end(), [](const SavedScan* a, const SavedScan* b) { return a->time > b->time; });
    Section(c, L"Health Report", L"Built from your latest DeepScan. The score covers only what was checked.");
    Buttons(c, {{L"Run DeepScan", Btn::Primary, Idle(), [] { g_hr.savedAt = 0; NavGo(PUDeepScan); DeepScanNow(); }}});
    if (scans.empty()) { Para(c, L"No saved scan yet. Run DeepScan first.", c.u.f.small, col::sub); return; }
    const auto ignored = LoadIgnoredFindings(IgnoreFile());
    const HealthReport rep = BuildHealthReport(scans[0]->scan, ignored, scans[0]->time, scans[0]->registryLeftovers);
    Section(c, rep.score < 0 ? L"No score" : L"Score " + std::to_wstring(rep.score) + L" of 100", rep.when + L"  \x00B7  " + N(rep.checksRun) + L" of " + N(rep.checksTotal) + L" checks ran.");
    Para(c, rep.headline, c.u.f.btn, rep.critical ? col::err : rep.warnings ? col::warn : col::ok);
    if (!rep.scoreNote.empty()) Para(c, rep.scoreNote, c.u.f.small, col::sub);
    for (const auto& line : rep.breakdown) Para(c, line, c.u.f.small, col::sub);
    HealthChanges changes; const bool haveChanges = scans.size() > 1;
    if (haveChanges) {
        changes = CompareScans(scans[1]->scan, scans[0]->scan);
        Para(c, L"Since the scan before: " + N(changes.fresh.size()) + L" new, " + N(changes.resolved.size()) + L" resolved, " + N(changes.worse.size()) + L" worse, " + N(changes.better.size()) + L" better, " + N(changes.notRechecked.size()) + L" not re-checked.", c.u.f.small, col::accent);
    }
    ResultLine(c, g_hr.result, g_hr.bad);
    auto exporter = [&](bool html) {
        return [rep, changes, haveChanges, html] {
            const std::wstring out = PickSavePath(L"Save the health report", html ? L"AnkhCore health report.html" : L"AnkhCore health report.txt", html ? L"html" : L"txt");
            if (!out.empty()) SaveText(out, html ? ExportHealthHtml(rep, haveChanges ? &changes : nullptr) : ExportHealthText(rep, haveChanges ? &changes : nullptr), g_hr.result, g_hr.bad);
            Redraw();
        };
    };
    Buttons(c, {{L"Export HTML", Btn::Secondary, true, exporter(true)}, {L"Export text", Btn::Secondary, true, exporter(false)}});
    for (const auto& s : rep.sections) {
        Section(c, DsAreaName(s.area), SectionStateName(s.state));
        for (const auto& f : s.findings) FindingRow(c, f, true);
    }
    if (!rep.ignored.empty()) {
        Section(c, L"Ignored", L"Ignored findings do not count. Remove one to see it again.");
        for (const auto& f : rep.ignored) {
            RowSpec row; row.title = f.title; row.desc = f.evidence; const std::wstring id = f.id;
            row.buttons = {{L"Stop ignoring", Btn::Secondary, Idle(), [id] { if (TestGuard(L"Stop ignoring a finding")) return; auto set = LoadIgnoredFindings(IgnoreFile()); set.erase(id); SaveIgnoredFindings(IgnoreFile(), set); Redraw(); }}};
            Row(c, row);
        }
    }
}

}  // namespace uip
