// AnkhCore 3.1 - the pages of the ten utilities (src/util). Not a standalone header: app.cpp includes it inside its own
// namespace, after the shared page helpers (Ctx, Row, Chips, Buttons, RunOp, Confirm, PromptText, PickFolderDialog, NavGo).
// Rules every page keeps: reads and changes run through RunOp (one at a time, refused in the test build); every change asks
// first; a result is shown only as the engine reported it. System Care tools are in care_pages.h.
#pragma once

namespace uip {

using namespace ak::util;

// One lock for all page state. Recursive: a click that opens the glass dialog repaints the page on the same thread.
std::recursive_mutex g_m;
std::atomic<bool> g_cancel{false};

std::wstring UtilDir() { return DataDir() + L"\\Utilities"; }
std::wstring SubDir(const wchar_t* name) { const std::wstring d = UtilDir() + L"\\" + name; return d; }
std::wstring MadeDir(const wchar_t* name) { EnsureDir(UtilDir()); const std::wstring d = SubDir(name); EnsureDir(d); return d; }
const ProtectedRoots& Roots() { static const ProtectedRoots r = SystemProtectedRoots(); return r; }

void Repaint() { if (g_wnd && !g_quitting) PostMessageW(g_wnd, WM_ICONUI, 0, 0); }
void Redraw() { InvalidateRect(g_wnd, nullptr, FALSE); }
std::wstring N(uint64_t v) { return std::to_wstring(v); }
std::wstring Plural(uint64_t v, const wchar_t* one, const wchar_t* many) { return N(v) + L" " + (v == 1 ? one : many); }
std::wstring Short(const std::wstring& p, size_t n = 96) { return p.size() <= n ? p : p.substr(0, n / 2 - 2) + L"..." + p.substr(p.size() - n / 2); }

// A long operation: runs on RunOp's worker thread; the window stays usable and the page offers Cancel.
bool Start(const std::wstring& name, std::function<bool()> fn) {
    g_cancel = false;
    return RunOp(name, [fn] { const bool ok = fn(); Repaint(); return ok; }, false, false, true);
}
void Progress(size_t done, size_t total, const std::wstring& line) {
    if (total) g_progress = static_cast<int>(done * 100 / total);
    SetOpLine(line);
}
void CancelRow(Ctx& c) {
    if (!g_busy.load() || !g_opBackground.load()) return;
    RowSpec r; r.icon = L"\xE916"; r.title = L"Working: " + g_opName; r.desc = L"Cancel stops at the next safe point.";
    r.buttons = {{L"Cancel", Btn::Secondary, !g_cancel.load(), [] { g_cancel = true; Redraw(); }}};
    Row(c, r);
}
bool Idle() { return !g_busy.load(); }

// ---------------------------------------------------------------- system dialogs (never opened by the scripted walk)
std::vector<std::wstring> PickFiles(const wchar_t* title, bool many) {
    std::vector<std::wstring> out;
    if (g_selftest) return out;
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return out;
    DWORD opt = 0; dlg->GetOptions(&opt);
    dlg->SetOptions(opt | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | (many ? FOS_ALLOWMULTISELECT : 0));
    dlg->SetTitle(title);
    if (SUCCEEDED(dlg->Show(g_wnd))) {
        IShellItemArray* items = nullptr;
        if (SUCCEEDED(dlg->GetResults(&items))) {
            DWORD n = 0; items->GetCount(&n);
            for (DWORD i = 0; i < n; ++i) {
                IShellItem* it = nullptr;
                if (FAILED(items->GetItemAt(i, &it))) continue;
                PWSTR p = nullptr;
                if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) { out.push_back(p); CoTaskMemFree(p); }
                it->Release();
            }
            items->Release();
        }
    }
    dlg->Release();
    return out;
}
std::wstring PickFile(const wchar_t* title) { const auto v = PickFiles(title, false); return v.empty() ? std::wstring() : v[0]; }
std::wstring PickFolder(const wchar_t* title) { return g_selftest ? std::wstring() : PickFolderDialog(title); }
std::wstring PickSavePath(const wchar_t* title, const wchar_t* suggested, const wchar_t* ext) {
    std::wstring out;
    if (g_selftest) return out;
    IFileSaveDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return out;
    dlg->SetTitle(title); dlg->SetFileName(suggested); dlg->SetDefaultExtension(ext);
    if (SUCCEEDED(dlg->Show(g_wnd))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(dlg->GetResult(&it))) { PWSTR p = nullptr; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) { out = p; CoTaskMemFree(p); } it->Release(); }
    }
    dlg->Release();
    return out;
}
// The app runs elevated, so Explorer is started as the signed-in user and only ever asked to show a place.
void ShowInExplorer(const std::wstring& path) {
    if (g_selftest || kTestBuild) return;
    ShellExecuteW(g_wnd, L"open", L"explorer.exe", (L"/select,\"" + path + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
}

void ResultLine(Ctx& c, const std::wstring& s, bool bad) { if (!s.empty()) Para(c, s, c.u.f.small, bad ? col::err : col::ok); }
void IssueList(Ctx& c, const std::vector<OpIssue>& v, const wchar_t* title) {
    if (v.empty()) return;
    Section(c, title, Plural(v.size(), L"item", L"items") + (v.size() > 30 ? L" (the first 30 are shown)" : L""));
    for (size_t i = 0; i < v.size() && i < 30; ++i) { RowSpec r; r.title = Short(NameOf(v[i].path), 60); r.desc = Short(v[i].path) + L"\n" + v[i].reason; Row(c, r); }
}

// ---------------------------------------------------------------- undo history (journals written by Architect, Renamer and Duplicate Finder)
struct JournalRow { std::wstring path, title; size_t moves = 0, undone = 0; };
struct JournalList { std::vector<JournalRow> rows; ULONGLONG readAt = 0; };
std::map<std::wstring, JournalList> g_journals;
void ForgetJournals() { std::lock_guard<std::recursive_mutex> g(g_m); g_journals.clear(); }
const std::vector<JournalRow>& Journals(const std::wstring& prefix) {
    JournalList& l = g_journals[prefix];
    if (!l.readAt || GetTickCount64() - l.readAt > 5000) {
        l.readAt = GetTickCount64(); l.rows.clear();
        auto files = ListDir(SubDir(L"journals"), false, (prefix + L"-*.journal").c_str());
        std::sort(files.rbegin(), files.rend());
        for (size_t i = 0; i < files.size() && l.rows.size() < 10; ++i) {
            const std::wstring p = SubDir(L"journals") + L"\\" + files[i];
            const JournalData d = ReadJournal(p);
            if (!d.ok || d.moves.empty()) continue;
            JournalRow r{p, d.title, d.moves.size(), 0};
            for (const auto& m : d.moves) if (m.undone) ++r.undone;
            l.rows.push_back(std::move(r));
        }
    }
    return l.rows;
}
std::wstring g_undoText; bool g_undoBad = false;
void UndoSection(Ctx& c, const wchar_t* prefix) {
    const auto& rows = Journals(prefix);
    Section(c, L"Undo history", L"A file is moved back only when it is the same unchanged file and its old place is free.");
    if (rows.empty()) { Para(c, L"Nothing to undo yet.", c.u.f.small, col::sub); return; }
    ResultLine(c, g_undoText, g_undoBad);
    for (const auto& j : rows) {
        RowSpec r; r.icon = L"\xE7A7"; r.title = j.title.empty() ? NameOf(j.path) : Short(j.title, 70);
        r.desc = NameOf(j.path) + L"  \x00B7  " + Plural(j.moves, L"move", L"moves") + (j.undone ? L", " + N(j.undone) + L" already undone" : L"");
        const std::wstring p = j.path;
        r.buttons = {{L"Undo", Btn::Secondary, Idle() && j.undone < j.moves, [p] {
            if (!Confirm(L"Move the files of this operation back where they were?", L"Undo", false)) return;
            Start(L"Undo file moves", [p] {
                const UndoReport u = UndoJournal(p, &g_cancel);
                std::lock_guard<std::recursive_mutex> g(g_m);
                g_undoBad = !u.journalOk || !u.skipped.empty();
                g_undoText = !u.journalOk ? L"The journal could not be read; nothing was moved."
                    : L"Put back " + Plural(u.restored, L"file", L"files") + (u.skipped.empty() ? L"." : L"; " + N(u.skipped.size()) + L" could not be moved back (changed, missing, or the old place is taken).");
                g_journals.clear();
                return !g_undoBad;
            });
        }}};
        Row(c, r);
    }
}

// ================================================================ File Architect
struct ArchState { std::wstring folder; ArchOptions opt; bool havePlan = false; ArchPlan plan; std::wstring result; bool bad = false; std::vector<OpIssue> issues; } g_arch;

void PageArchitect(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"Folder to sort", L"Files are moved into category sub-folders of the same folder. Windows and program folders are refused.");
    RowSpec f; f.icon = L"\xE8B7"; f.title = g_arch.folder.empty() ? L"No folder chosen" : Short(g_arch.folder, 70); f.desc = L"Nothing moves until you press Organize.";
    f.buttons = {{L"Choose folder", Btn::Secondary, Idle(), [] { const std::wstring p = PickFolder(L"Folder to organize"); if (!p.empty()) { std::lock_guard<std::recursive_mutex> g2(g_m); g_arch.folder = p; g_arch.havePlan = false; g_arch.result.clear(); } Redraw(); }}};
    Row(c, f);
    Chips(c, L"Sub-folders", {{L"This folder only", !g_arch.opt.recursive, [] { g_arch.opt.recursive = false; g_arch.havePlan = false; }}, {L"Include sub-folders", g_arch.opt.recursive, [] { g_arch.opt.recursive = true; g_arch.havePlan = false; }}});
    std::vector<ChipOpt> cats;
    for (size_t i = 0; i < g_arch.opt.categories.size(); ++i)
        cats.push_back({g_arch.opt.categories[i].folder, g_arch.opt.categories[i].enabled, [i] { g_arch.opt.categories[i].enabled = !g_arch.opt.categories[i].enabled; g_arch.havePlan = false; }});
    Chips(c, L"Categories", cats);
    Buttons(c, {{L"Preview", Btn::Primary, Idle() && !g_arch.folder.empty(), [] {
        const std::wstring folder = g_arch.folder; const ArchOptions opt = g_arch.opt;
        Start(L"Preview folder organization", [folder, opt] {
            ArchPlan p = PlanOrganize(folder, opt, Roots(), &g_cancel);
            std::lock_guard<std::recursive_mutex> g2(g_m);
            g_arch.plan = std::move(p); g_arch.havePlan = true; g_arch.result.clear(); g_arch.issues.clear();
            return g_arch.plan.error.empty();
        });
    }}});
    ResultLine(c, g_arch.result, g_arch.bad);
    if (g_arch.havePlan) {
        const ArchPlan& p = g_arch.plan;
        if (!p.error.empty()) Para(c, p.error, c.u.f.small, col::err);
        else {
            Section(c, L"Preview", Plural(p.items.size(), L"file", L"files") + L" to move (" + FormatBytes(p.bytes) + L"), " + N(p.alreadySorted) + L" already sorted, " + N(p.leftAlone) + L" left alone.");
            for (const auto& k : p.counts) { RowSpec r; r.icon = L"\xE8B7"; r.title = k.folder; r.desc = Plural(k.files, L"file", L"files"); r.right = FormatBytes(k.bytes); Row(c, r); }
            for (size_t i = 0; i < p.items.size() && i < 60; ++i) {
                RowSpec r; r.title = Short(NameOf(p.items[i].from), 60); r.desc = L"to  " + Short(p.items[i].to);
                if (p.items[i].renamed) r.chips.push_back({L"Renamed to avoid a conflict", col::warn});
                Row(c, r);
            }
            if (p.items.size() > 60) Para(c, N(p.items.size() - 60) + L" more file(s) are not listed here.", c.u.f.small, col::sub);
            Buttons(c, {{L"Organize", Btn::Primary, Idle() && !p.items.empty(), [] {
                if (!Confirm(L"Move " + Plural(g_arch.plan.items.size(), L"file", L"files") + L" into category folders?\n\nYou can undo this from Undo history.", L"Organize", false)) return;
                const ArchPlan plan = g_arch.plan;
                Start(L"Organize folder", [plan] {
                    const ArchResult r = ExecuteOrganize(plan, MadeDir(L"journals"), &g_cancel, [](size_t d, size_t t) { Progress(d, t, L"Moving files..."); });
                    std::lock_guard<std::recursive_mutex> g2(g_m);
                    g_arch.bad = !r.error.empty() || !r.skipped.empty();
                    g_arch.result = !r.error.empty() ? r.error : L"Moved " + Plural(r.moved, L"file", L"files") + (r.skipped.empty() ? L"" : L", left " + N(r.skipped.size()) + L" in place") + (r.cancelled ? L" (cancelled)." : L".");
                    g_arch.issues = r.skipped; g_arch.havePlan = false; g_journals.clear();
                    return r.error.empty();
                });
            }}});
        }
    }
    IssueList(c, g_arch.issues, L"Left in place");
    UndoSection(c, L"architect");
}

// ================================================================ Bulk Renamer
struct RenState { std::vector<std::wstring> files; RenRules rules; bool dirty = true; RenPlan plan; std::wstring result; bool bad = false; std::vector<OpIssue> issues; } g_ren;

void RenText(const wchar_t* title, const wchar_t* label, std::wstring RenRules::* field) {
    std::wstring v = g_ren.rules.*field;
    if (PromptText(title, label, v)) { g_ren.rules.*field = v; g_ren.dirty = true; }
    Redraw();
}

void PageRenamer(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"Files", Plural(g_ren.files.size(), L"file", L"files") + L" chosen. Every new name is previewed first.");
    Buttons(c, {{L"Add files", Btn::Secondary, Idle(), [] { const auto v = PickFiles(L"Files to rename", true); for (const auto& f : v) if (std::find(g_ren.files.begin(), g_ren.files.end(), f) == g_ren.files.end()) g_ren.files.push_back(f); g_ren.dirty = true; g_ren.result.clear(); Redraw(); }},
                {L"Clear list", Btn::Secondary, Idle() && !g_ren.files.empty(), [] { g_ren.files.clear(); g_ren.dirty = true; g_ren.result.clear(); Redraw(); }}});
    Section(c, L"Rules", L"Applied to the name without its extension: replace, pattern, prefix and suffix. Pattern tokens: {name} {n} {n:3} {date}.");
    auto rule = [&](const wchar_t* title, const std::wstring& value, std::function<void()> fn) {
        RowSpec r; r.title = title; r.desc = value.empty() ? L"Not set" : value;
        r.buttons = {{L"Edit", Btn::Secondary, Idle(), std::move(fn)}}; Row(c, r);
    };
    rule(L"Find", g_ren.rules.find, [] { RenText(L"Find", L"Text to look for in the names", &RenRules::find); });
    rule(L"Replace with", g_ren.rules.replaceWith, [] { RenText(L"Replace with", L"Replacement text", &RenRules::replaceWith); });
    rule(L"New name pattern", g_ren.rules.pattern, [] { RenText(L"Pattern", L"Example: Holiday {n:3}", &RenRules::pattern); });
    rule(L"Prefix", g_ren.rules.prefix, [] { RenText(L"Prefix", L"Added before every name", &RenRules::prefix); });
    rule(L"Suffix", g_ren.rules.suffix, [] { RenText(L"Suffix", L"Added after every name", &RenRules::suffix); });
    const RenCase nc = g_ren.rules.nameCase, ec = g_ren.rules.extCase;
    auto nameCase = [](RenCase v) { return [v] { g_ren.rules.nameCase = v; g_ren.dirty = true; }; };
    Chips(c, L"Name case", {{L"Keep", nc == RenCase::Keep, nameCase(RenCase::Keep)}, {L"lower", nc == RenCase::Lower, nameCase(RenCase::Lower)}, {L"UPPER", nc == RenCase::Upper, nameCase(RenCase::Upper)}, {L"Title", nc == RenCase::Title, nameCase(RenCase::Title)}});
    auto extCase = [](RenCase v) { return [v] { g_ren.rules.extCase = v; g_ren.dirty = true; }; };
    Chips(c, L"Extension", {{L"Keep", ec == RenCase::Keep, extCase(RenCase::Keep)}, {L"lower", ec == RenCase::Lower, extCase(RenCase::Lower)}, {L"UPPER", ec == RenCase::Upper, extCase(RenCase::Upper)}});
    if (g_ren.dirty && Idle()) { g_ren.plan = g_ren.files.empty() ? RenPlan{} : PlanRename(g_ren.files, g_ren.rules, Roots()); g_ren.dirty = false; }
    ResultLine(c, g_ren.result, g_ren.bad);
    const RenPlan& p = g_ren.plan;
    if (!g_ren.files.empty()) {
        Section(c, L"Preview", p.error.empty() ? Plural(p.toRename, L"name changes", L"names change") + L", " + Plural(p.problems, L"problem", L"problems") + L"." : p.error);
        for (size_t i = 0; i < p.items.size() && i < 100; ++i) {
            const RenItem& it = p.items[i];
            RowSpec r; r.title = Short(NameOf(it.from), 60); r.desc = L"to  " + Short(it.newName);
            if (it.status == RenStatus::Unchanged) r.chips.push_back({L"Unchanged", col::sub});
            else if (it.status == RenStatus::Invalid) r.chips.push_back({L"Not a valid name", col::err});
            else if (it.status == RenStatus::Collision) r.chips.push_back({L"Name already taken", col::err});
            else if (it.status == RenStatus::Missing) r.chips.push_back({L"File is missing", col::err});
            Row(c, r);
        }
        if (p.items.size() > 100) Para(c, N(p.items.size() - 100) + L" more file(s) are not listed here.", c.u.f.small, col::sub);
        Buttons(c, {{L"Rename", Btn::Primary, Idle() && p.CanRun(), [] {
            if (!Confirm(L"Rename " + Plural(g_ren.plan.toRename, L"file", L"files") + L"?\n\nYou can undo this from Undo history.", L"Rename", false)) return;
            const RenPlan plan = g_ren.plan;
            Start(L"Rename files", [plan] {
                const RenResult r = ExecuteRename(plan, MadeDir(L"journals"), &g_cancel, [](size_t d, size_t t) { Progress(d, t, L"Renaming..."); });
                std::lock_guard<std::recursive_mutex> g2(g_m);
                g_ren.bad = !r.error.empty() || !r.skipped.empty() || r.cancelled;
                g_ren.result = !r.error.empty() ? r.error : r.cancelled ? L"Cancelled: every file kept its old name."
                    : L"Renamed " + Plural(r.renamed, L"file", L"files") + (r.skipped.empty() ? L"." : L"; " + N(r.skipped.size()) + L" kept the old name.");
                g_ren.issues = r.skipped; g_ren.files.clear(); g_ren.plan = RenPlan{}; g_journals.clear();
                return r.error.empty();
            });
        }}});
    }
    IssueList(c, g_ren.issues, L"Kept the old name");
    UndoSection(c, L"rename");
}

// ================================================================ Duplicate Finder
struct DupState { std::vector<std::wstring> folders; DupOptions opt; bool have = false; DupReport rep; std::vector<std::set<size_t>> pick; std::wstring result; bool bad = false; std::vector<OpIssue> issues; } g_dup;

void PageDuplicates(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"Where to look", L"Only files with identical contents count as duplicates. Nothing is deleted: chosen copies go to a quarantine on the same drive.");
    for (size_t i = 0; i < g_dup.folders.size(); ++i) {
        RowSpec r; r.icon = L"\xE8B7"; r.title = Short(g_dup.folders[i], 70);
        r.buttons = {{L"Remove", Btn::Secondary, Idle(), [i] { if (i < g_dup.folders.size()) g_dup.folders.erase(g_dup.folders.begin() + i); g_dup.have = false; Redraw(); }}};
        Row(c, r);
    }
    Buttons(c, {{L"Add folder", Btn::Secondary, Idle(), [] { const std::wstring p = PickFolder(L"Folder to search for duplicates"); if (!p.empty()) { g_dup.folders.push_back(p); g_dup.have = false; } Redraw(); }},
                {L"Find duplicates", Btn::Primary, Idle() && !g_dup.folders.empty(), [] {
        const auto folders = g_dup.folders; const DupOptions opt = g_dup.opt;
        Start(L"Find duplicate files", [folders, opt] {
            DupReport r = FindDuplicates(folders, opt, Roots(), &g_cancel, [](size_t d, size_t t) { Progress(d, t, L"Comparing contents..."); });
            std::lock_guard<std::recursive_mutex> g2(g_m);
            g_dup.rep = std::move(r); g_dup.have = true; g_dup.result.clear(); g_dup.issues.clear();
            g_dup.pick.assign(g_dup.rep.groups.size(), {});
            return g_dup.rep.error.empty();
        });
    }}});
    ResultLine(c, g_dup.result, g_dup.bad);
    if (g_dup.have) {
        const DupReport& r = g_dup.rep;
        if (!r.error.empty()) Para(c, r.error, c.u.f.small, col::err);
        else {
            Section(c, L"Results", Plural(r.groups.size(), L"group", L"groups") + L", up to " + FormatBytes(r.reclaimable) + L" repeated. " + N(r.scanned) + L" files read, " + N(r.inUse) + L" in use, " + N(r.unreadable) + L" unreadable" + (r.cancelled ? L". Cancelled: the list is not complete." : L"."));
            size_t chosen = 0; uint64_t chosenBytes = 0;
            for (size_t i = 0; i < g_dup.pick.size(); ++i) { chosen += g_dup.pick[i].size(); chosenBytes += g_dup.pick[i].size() * r.groups[i].size; }
            Buttons(c, {{L"Select all copies but the oldest", Btn::Secondary, Idle() && !r.groups.empty(), [] { for (size_t i = 0; i < g_dup.pick.size(); ++i) { g_dup.pick[i].clear(); for (size_t k = 1; k < g_dup.rep.groups[i].files.size(); ++k) g_dup.pick[i].insert(k); } Redraw(); }},
                        {L"Clear selection", Btn::Secondary, Idle() && chosen, [] { for (auto& s : g_dup.pick) s.clear(); Redraw(); }},
                        {L"Export CSV", Btn::Secondary, Idle() && !r.groups.empty(), [] {
                            const std::wstring out = PickSavePath(L"Save the duplicate report", L"duplicates.csv", L"csv");
                            if (!out.empty()) { const std::string csv = DuplicateReportCsv(g_dup.rep); g_dup.bad = !WriteAll(out, reinterpret_cast<const uint8_t*>(csv.data()), csv.size()); g_dup.result = g_dup.bad ? L"The report could not be saved." : L"Report saved."; }
                            Redraw(); }}});
            for (size_t i = 0; i < r.groups.size() && i < 40; ++i) {
                Section(c, FormatBytes(r.groups[i].size) + L" each, " + Plural(r.groups[i].files.size(), L"copy", L"copies"));
                for (size_t k = 0; k < r.groups[i].files.size() && k < 20; ++k) {
                    RowSpec row; row.title = Short(NameOf(r.groups[i].files[k].path), 60); row.desc = Short(r.groups[i].files[k].path);
                    row.check = g_dup.pick[i].count(k) ? 1 : 0;
                    row.onCheck = [i, k] {
                        auto& s = g_dup.pick[i];
                        if (s.count(k)) s.erase(k); else if (s.size() + 1 < g_dup.rep.groups[i].files.size()) s.insert(k);   // one copy always stays
                        Redraw();
                    };
                    if (k == 0) row.chips.push_back({L"Oldest", col::accent});
                    const std::wstring path = r.groups[i].files[k].path;
                    row.buttons = {{L"Show", Btn::Secondary, true, [path] { ShowInExplorer(path); }}};
                    Row(c, row);
                }
            }
            if (r.groups.size() > 40) Para(c, N(r.groups.size() - 40) + L" smaller groups are not listed here (they are in the CSV report).", c.u.f.small, col::sub);
            Buttons(c, {{L"Move " + N(chosen) + L" to quarantine (" + FormatBytes(chosenBytes) + L")", Btn::Primary, Idle() && chosen, [] {
                if (!Confirm(L"Move the selected copies to the quarantine?\n\nNothing is deleted. One copy of every group stays where it is, and you can undo this.", L"Quarantine", false)) return;
                const auto groups = g_dup.rep.groups; const auto pick = g_dup.pick;
                Start(L"Quarantine duplicates", [groups, pick] {
                    const QuarantineResult q = QuarantineDuplicates(groups, pick, MadeDir(L"journals"), [](const std::wstring& f) { return DefaultQuarantineRoot(f); }, Roots(), &g_cancel);
                    std::lock_guard<std::recursive_mutex> g2(g_m);
                    g_dup.bad = !q.error.empty() || !q.skipped.empty();
                    g_dup.result = !q.error.empty() ? q.error : L"Moved " + Plural(q.moved, L"file", L"files") + L" (" + FormatBytes(q.bytes) + L") to the quarantine" + (q.skipped.empty() ? L"." : L"; " + N(q.skipped.size()) + L" stayed.");
                    g_dup.issues = q.skipped; g_dup.have = false; g_journals.clear();
                    return q.error.empty();
                });
            }}});
        }
    }
    IssueList(c, g_dup.issues, L"Stayed in place");
    UndoSection(c, L"quarantine");
}

// ================================================================ Folder Compare
struct CmpUi { std::wstring a, b; CmpOptions opt; bool have = false; CmpReport rep; std::wstring result; bool bad = false; std::vector<OpIssue> issues; } g_cmp;

void CmpCopy(bool aToB) {
    const auto plan = PlanCopyMissing(g_cmp.rep, aToB);
    if (plan.empty()) return;
    uint64_t bytes = 0; for (const auto& p : plan) bytes += p.size;
    if (!Confirm(L"Copy " + Plural(plan.size(), L"missing file", L"missing files") + L" (" + FormatBytes(bytes) + L") " + (aToB ? L"from A to B" : L"from B to A") + L"?\n\nExisting files are never replaced.", L"Copy", false)) return;
    Start(L"Copy missing files", [plan] {
        const CopyResult r = ExecuteCopy(plan, Roots(), &g_cancel, [](size_t d, size_t t) { Progress(d, t, L"Copying..."); });
        std::lock_guard<std::recursive_mutex> g2(g_m);
        g_cmp.bad = !r.skipped.empty();
        g_cmp.result = L"Copied " + Plural(r.copied, L"file", L"files") + L" (" + FormatBytes(r.bytes) + L")" + (r.skipped.empty() ? L"" : L"; " + N(r.skipped.size()) + L" were not copied") + (r.cancelled ? L" (cancelled)." : L". Compare again to check.");
        g_cmp.issues = r.skipped; g_cmp.have = false;
        return !g_cmp.bad;
    });
}

void PageCompare(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"Two folders", L"See what is only in one of them and what differs. Copying only adds missing files.");
    auto side = [&](const wchar_t* name, std::wstring CmpUi::* field) {
        RowSpec r; r.icon = L"\xE8B7"; r.title = std::wstring(L"Folder ") + name; r.desc = (g_cmp.*field).empty() ? L"Not chosen" : Short(g_cmp.*field);
        r.buttons = {{L"Choose", Btn::Secondary, Idle(), [field] { const std::wstring p = PickFolder(L"Folder to compare"); if (!p.empty()) { g_cmp.*field = p; g_cmp.have = false; } Redraw(); }}};
        Row(c, r);
    };
    side(L"A", &CmpUi::a); side(L"B", &CmpUi::b);
    Chips(c, L"Compare by", {{L"Contents", g_cmp.opt.byContent, [] { g_cmp.opt.byContent = true; g_cmp.have = false; }}, {L"Size and date (faster)", !g_cmp.opt.byContent, [] { g_cmp.opt.byContent = false; g_cmp.have = false; }}});
    Buttons(c, {{L"Compare", Btn::Primary, Idle() && !g_cmp.a.empty() && !g_cmp.b.empty(), [] {
        const std::wstring a = g_cmp.a, b = g_cmp.b; const CmpOptions opt = g_cmp.opt;
        Start(L"Compare folders", [a, b, opt] {
            CmpReport r = CompareFolders(a, b, opt, &g_cancel);
            std::lock_guard<std::recursive_mutex> g2(g_m);
            g_cmp.rep = std::move(r); g_cmp.have = true; g_cmp.result.clear(); g_cmp.issues.clear();
            return g_cmp.rep.error.empty();
        });
    }}});
    ResultLine(c, g_cmp.result, g_cmp.bad);
    if (g_cmp.have) {
        const CmpReport& r = g_cmp.rep;
        if (!r.error.empty()) Para(c, r.error, c.u.f.small, col::err);
        else {
            Section(c, L"Differences", N(r.onlyA) + L" only in A, " + N(r.onlyB) + L" only in B, " + N(r.different) + L" different, " + N(r.same) + L" the same, " + N(r.unreadable) + L" unreadable." + (r.byContent ? L"" : L" Compared by size and date only."));
            if (r.walkA.denied || r.walkB.denied) Para(c, L"Some folders could not be opened, so the result is not complete.", c.u.f.small, col::warn);
            Buttons(c, {{L"Copy missing A to B", Btn::Secondary, Idle() && r.onlyA, [] { CmpCopy(true); }}, {L"Copy missing B to A", Btn::Secondary, Idle() && r.onlyB, [] { CmpCopy(false); }}});
            size_t shown = 0;
            for (const auto& e : r.files) {
                if (e.state == CmpState::Same) continue;
                if (++shown > 150) break;
                RowSpec row; row.title = Short(e.rel, 80);
                row.desc = e.state == CmpState::OnlyA ? FormatBytes(e.sizeA) : e.state == CmpState::OnlyB ? FormatBytes(e.sizeB) : L"A " + FormatBytes(e.sizeA) + L"  \x00B7  B " + FormatBytes(e.sizeB);
                row.chips.push_back(e.state == CmpState::OnlyA ? std::make_pair(std::wstring(L"Only in A"), col::accent) : e.state == CmpState::OnlyB ? std::make_pair(std::wstring(L"Only in B"), col::accent)
                                    : e.state == CmpState::Different ? std::make_pair(std::wstring(L"Different"), col::warn) : std::make_pair(std::wstring(L"Unreadable"), col::err));
                Row(c, row);
            }
            if (shown > 150) Para(c, L"Only the first 150 differences are listed.", c.u.f.small, col::sub);
        }
    }
    IssueList(c, g_cmp.issues, L"Not copied");
}

// ================================================================ Space Analyzer
struct SpaceUi { std::wstring folder; bool have = false; StorReport rep; } g_space;

void PageSpace(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"Folder or drive", L"Read-only. It shows where the space goes; it never changes anything.");
    RowSpec f; f.icon = L"\xEDA2"; f.title = g_space.folder.empty() ? L"Nothing chosen" : Short(g_space.folder, 70);
    f.buttons = {{L"Choose", Btn::Secondary, Idle(), [] { const std::wstring p = PickFolder(L"Folder or drive to analyze"); if (!p.empty()) { g_space.folder = p; g_space.have = false; } Redraw(); }},
                 {L"Analyze", Btn::Primary, Idle() && !g_space.folder.empty(), [] {
        const std::wstring folder = g_space.folder;
        Start(L"Analyze disk space", [folder] {
            StorReport r = AnalyzeStorage(folder, StorOptions{}, &g_cancel, [](uint64_t files, uint64_t bytes) { SetOpLine(N(files) + L" files, " + FormatBytes(bytes)); });
            std::lock_guard<std::recursive_mutex> g2(g_m);
            g_space.rep = std::move(r); g_space.have = true;
            return g_space.rep.error.empty();
        });
    }}};
    Row(c, f);
    if (!g_space.have) return;
    const StorReport& r = g_space.rep;
    if (!r.error.empty()) { Para(c, r.error, c.u.f.small, col::err); return; }
    Section(c, L"Total", FormatBytes(r.bytes) + L" in " + N(r.files) + L" files and " + N(r.folders) + L" folders. Drive: " + FormatBytes(r.driveFree) + L" free of " + FormatBytes(r.driveTotal) + L".");
    if (r.walk.denied || r.walk.cancelled) Para(c, L"Some folders could not be read (or the scan was cancelled), so the totals are lower than the truth.", c.u.f.small, col::warn);
    auto types = [&](const wchar_t* title, const std::vector<StorType>& v) {
        Section(c, title);
        for (size_t i = 0; i < v.size() && i < 10; ++i) { RowSpec row; row.title = v[i].key.empty() ? L"(no extension)" : v[i].key; row.desc = Plural(v[i].files, L"file", L"files"); row.right = FormatBytes(v[i].bytes); Row(c, row); }
    };
    types(L"By kind", r.byCategory);
    types(L"By extension", r.byExtension);
    auto place = [&](const std::wstring& title, const std::wstring& path, uint64_t bytes) {
        RowSpec row; row.title = Short(title, 60); row.desc = Short(path); row.right = FormatBytes(bytes);
        row.buttons = {{L"Show", Btn::Secondary, true, [path] { ShowInExplorer(path); }}}; Row(c, row);
    };
    Section(c, L"Largest folders");
    for (size_t i = 0; i < r.allFolders.size() && i < 15; ++i) place(NameOf(r.allFolders[i].path), r.allFolders[i].path, r.allFolders[i].bytes);
    Section(c, L"Largest files");
    for (size_t i = 0; i < r.largest.size() && i < 25; ++i) place(NameOf(r.largest[i].path), r.largest[i].path, r.largest[i].size);
    Section(c, L"Large files not changed for a year", Plural(r.oldFiles, L"old file", L"old files") + L", " + FormatBytes(r.oldBytes) + L" in total.");
    for (size_t i = 0; i < r.oldest.size() && i < 15; ++i) place(NameOf(r.oldest[i].path), r.oldest[i].path, r.oldest[i].size);
}

// ================================================================ File Unlocker
struct UnlockUi { std::wstring target; bool have = false; LockReport rep; std::wstring result; bool bad = false; } g_lock;

void FindHolders() {
    const std::wstring t = g_lock.target;
    Start(L"Find what is using the file", [t] {
        LockReport r = FindLockers(t, ProcContextLive(), &g_cancel);
        std::lock_guard<std::recursive_mutex> g2(g_m);
        g_lock.rep = std::move(r); g_lock.have = true;
        return g_lock.rep.error.empty();
    });
}

void PageUnlocker(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"File or folder in use", L"Shows the programs holding it. Windows and security processes are never closed or ended.");
    RowSpec f; f.icon = L"\xE785"; f.title = g_lock.target.empty() ? L"Nothing chosen" : Short(g_lock.target, 70);
    f.buttons = {{L"Choose file", Btn::Secondary, Idle(), [] { const std::wstring p = PickFile(L"File that is in use"); if (!p.empty()) { g_lock.target = p; g_lock.have = false; g_lock.result.clear(); } Redraw(); }},
                 {L"Choose folder", Btn::Secondary, Idle(), [] { const std::wstring p = PickFolder(L"Folder that is in use"); if (!p.empty()) { g_lock.target = p; g_lock.have = false; g_lock.result.clear(); } Redraw(); }},
                 {L"Check", Btn::Primary, Idle() && !g_lock.target.empty(), [] { g_lock.result.clear(); FindHolders(); }}};
    Row(c, f);
    ResultLine(c, g_lock.result, g_lock.bad);
    if (!g_lock.have) return;
    const LockReport& r = g_lock.rep;
    if (!r.error.empty()) { Para(c, r.error, c.u.f.small, col::err); return; }
    Section(c, L"Programs using it", r.holders.empty() ? L"Windows reports no program holding it." : Plural(r.holders.size(), L"program", L"programs"));
    if (r.truncated) Para(c, L"The folder has more files than were checked (" + N(r.checkedFiles) + L"), so the list may be incomplete.", c.u.f.small, col::warn);
    for (const auto& h : r.holders) {
        RowSpec row; row.icon = L"\xECAA"; row.title = h.appName.empty() ? h.exeName : h.appName;
        row.desc = h.exeName + L"  (process " + N(h.pid) + L")" + (h.path.empty() ? L"" : L"\n" + Short(h.path));
        if (!h.protectionReason.empty()) row.chips.push_back({h.protectionReason, col::warn});
        const LockHolder holder = h;
        if (h.canClose) row.buttons.push_back({L"Ask to close", Btn::Secondary, Idle(), [holder] { const std::wstring e = AskToClose(holder); g_lock.bad = !e.empty(); g_lock.result = e.empty() ? L"The program was asked to close. Press Check again." : e; Redraw(); }});
        if (h.canEnd) row.buttons.push_back({L"End", Btn::Secondary, Idle(), [holder] {
            if (!Confirm(L"End " + holder.exeName + L"?\n\nUnsaved work in it is lost." + (holder.caution ? L"\n\nThis looks like an anti-cheat or virtual machine program: ending it can break the game or the virtual machine." : L""), L"End program", true)) return;
            if (TestGuard(L"End a program")) return;
            const std::wstring e = EndLocker(holder, true); g_lock.bad = !e.empty(); g_lock.result = e.empty() ? holder.exeName + L" was ended. Press Check again." : e; Redraw();
        }});
        Row(c, row);
    }
}

// ================================================================ Access Control
struct AccessUi { std::wstring target; bool have = false, recursive = false; AccessInfo info; std::wstring result; bool bad = false; std::vector<OpIssue> issues; } g_acl;

void InspectNow() { g_acl.info = InspectAccess(g_acl.target, Roots()); g_acl.have = true; }
void AccessApply(AccessChange change) {
    const std::wstring target = g_acl.target; const bool recursive = g_acl.recursive;
    if (!Confirm(ExplainAccessChange(change, recursive) + L"\n\n" + Short(target) + L"\n\nThe current permissions are backed up first, so you can restore them.", L"Change access", true)) return;
    Start(L"Change file access", [target, change, recursive] {
        const AccessResult r = ApplyAccess(target, change, recursive, true, MadeDir(L"access"), Roots(), &g_cancel);
        std::lock_guard<std::recursive_mutex> g2(g_m);
        g_acl.bad = !r.error.empty() || !r.failed.empty();
        g_acl.result = !r.error.empty() ? r.error : L"Changed " + Plural(r.changed, L"item", L"items") + L", " + N(r.unchanged) + L" already had it" + (r.failed.empty() ? L"" : L", " + N(r.failed.size()) + L" failed") + (r.truncated ? L". The folder was too large: not every item was reached." : L".");
        g_acl.issues = r.failed; InspectNow();
        return r.error.empty() && r.failed.empty();
    });
}

void PageAccess(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"File or folder", L"See who may do what, and take back access to your own files. Windows and program folders are never changed.");
    auto choose = [](bool folder) { return [folder] { const std::wstring p = folder ? PickFolder(L"Folder to inspect") : PickFile(L"File to inspect"); if (!p.empty()) { g_acl.target = p; g_acl.result.clear(); g_acl.issues.clear(); InspectNow(); } Redraw(); }; };
    RowSpec f; f.icon = L"\xE72E"; f.title = g_acl.target.empty() ? L"Nothing chosen" : Short(g_acl.target, 70);
    f.buttons = {{L"Choose file", Btn::Secondary, Idle(), choose(false)}, {L"Choose folder", Btn::Secondary, Idle(), choose(true)}};
    Row(c, f);
    ResultLine(c, g_acl.result, g_acl.bad);
    if (g_acl.have) {
        const AccessInfo& a = g_acl.info;
        if (!a.error.empty()) Para(c, a.error, c.u.f.small, col::err);
        else {
            Section(c, L"Now", L"Owner: " + a.owner + (a.ownedByCurrentUser ? L" (you)" : L"") + (a.inheritanceOff ? L". Inheritance is off." : L"."));
            Para(c, std::wstring(L"What you can do: ") + (a.fullControl ? L"full control" : a.canModify ? L"modify" : a.canWrite ? L"write" : a.canRead ? L"read only" : L"nothing") + L".", c.u.f.small, col::sub);
            for (size_t i = 0; i < a.entries.size() && i < 40; ++i) {
                RowSpec r; r.title = a.entries[i].account; r.desc = a.entries[i].rights + (a.entries[i].inherited ? L"  (inherited)" : L"");
                r.chips.push_back({a.entries[i].allow ? L"Allow" : L"Deny", a.entries[i].allow ? col::ok : col::err}); Row(c, r);
            }
            Section(c, L"Change", a.changeBlocked.empty() ? L"Each change is backed up first." : a.changeBlocked);
            if (a.changeBlocked.empty()) {
                Chips(c, L"Apply to", {{L"This item", !g_acl.recursive, [] { g_acl.recursive = false; }}, {L"Everything inside too", g_acl.recursive, [] { g_acl.recursive = true; }}});
                Buttons(c, {{L"Take ownership", Btn::Secondary, Idle(), [] { AccessApply(AccessChange::TakeOwnership); }},
                            {L"Give me Modify", Btn::Secondary, Idle(), [] { AccessApply(AccessChange::GrantModify); }},
                            {L"Give me Full control", Btn::Secondary, Idle(), [] { AccessApply(AccessChange::GrantFullControl); }}});
            }
        }
    }
    IssueList(c, g_acl.issues, L"Could not be changed");
    auto backups = ListDir(SubDir(L"access"), false, L"*");
    std::sort(backups.rbegin(), backups.rend());
    if (!backups.empty()) {
        Section(c, L"Permission backups", L"Restore puts the saved permissions back.");
        for (size_t i = 0; i < backups.size() && i < 10; ++i) {
            const std::wstring p = SubDir(L"access") + L"\\" + backups[i];
            RowSpec r; r.icon = L"\xE81C"; r.title = backups[i];
            r.buttons = {{L"Restore", Btn::Secondary, Idle(), [p] {
                if (!Confirm(L"Put the permissions saved in this backup back?", L"Restore", false)) return;
                Start(L"Restore file access", [p] {
                    const RestoreResult rr = RestoreAccess(p, Roots());
                    std::lock_guard<std::recursive_mutex> g2(g_m);
                    g_acl.bad = !rr.backupOk || !rr.failed.empty();
                    g_acl.result = !rr.backupOk ? L"The backup is damaged; nothing was changed." : L"Restored " + Plural(rr.restored, L"item", L"items") + (rr.failed.empty() ? L"." : L"; " + N(rr.failed.size()) + L" failed.");
                    g_acl.issues = rr.failed; if (!g_acl.target.empty()) InspectNow();
                    return !g_acl.bad;
                });
            }}};
            Row(c, r);
        }
    }
}

// ================================================================ Image Converter
struct ImgUi { std::vector<std::wstring> files; ImgOptions opt; std::vector<ImgResult> results; std::vector<std::wstring> inputs; } g_img;

void PageImages(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"Pictures", Plural(g_img.files.size(), L"picture", L"pictures") + L" chosen. Originals are never changed; each result is a new file.");
    Buttons(c, {{L"Add pictures", Btn::Secondary, Idle(), [] { for (const auto& f : PickFiles(L"Pictures to convert", true)) g_img.files.push_back(f); Redraw(); }},
                {L"Clear list", Btn::Secondary, Idle() && !g_img.files.empty(), [] { g_img.files.clear(); g_img.results.clear(); Redraw(); }}});
    ImgOptions& o = g_img.opt;
    auto fmt = [](ImgFormat f) { return [f] { g_img.opt.format = f; }; };
    Chips(c, L"Format", {{L"PNG", o.format == ImgFormat::Png, fmt(ImgFormat::Png)}, {L"JPEG", o.format == ImgFormat::Jpeg, fmt(ImgFormat::Jpeg)}, {L"BMP", o.format == ImgFormat::Bmp, fmt(ImgFormat::Bmp)}, {L"TIFF", o.format == ImgFormat::Tiff, fmt(ImgFormat::Tiff)}});
    if (o.format == ImgFormat::Jpeg) {
        std::vector<ChipOpt> q;
        for (int v : {100, 95, 90, 80, 70}) q.push_back({std::to_wstring(v), o.quality == v, [v] { g_img.opt.quality = v; }});
        Chips(c, L"Quality", q);
    }
    std::vector<ChipOpt> sc;
    for (int v : {100, 75, 50, 25}) sc.push_back({std::to_wstring(v) + L"%", o.scalePercent == v, [v] { g_img.opt.scalePercent = v; }});
    Chips(c, L"Scale", sc);
    std::vector<ChipOpt> mw;
    for (int v : {0, 3840, 2560, 1920, 1280}) mw.push_back({v ? std::to_wstring(v) + L" px" : L"No limit", o.maxWidth == static_cast<UINT>(v), [v] { g_img.opt.maxWidth = static_cast<UINT>(v); }});
    Chips(c, L"Max width", mw);
    Chips(c, L"Photo details", {{L"Remove", !o.keepMetadata, [] { g_img.opt.keepMetadata = false; }}, {L"Keep when possible", o.keepMetadata, [] { g_img.opt.keepMetadata = true; }}});
    RowSpec out; out.icon = L"\xE8B7"; out.title = L"Save to"; out.desc = o.outputDir.empty() ? L"Next to each original" : Short(o.outputDir);
    out.buttons = {{L"Choose folder", Btn::Secondary, Idle(), [] { const std::wstring p = PickFolder(L"Folder for the converted pictures"); if (!p.empty()) g_img.opt.outputDir = p; Redraw(); }},
                   {L"Next to originals", Btn::Secondary, Idle() && !o.outputDir.empty(), [] { g_img.opt.outputDir.clear(); Redraw(); }}};
    Row(c, out);
    Buttons(c, {{L"Convert", Btn::Primary, Idle() && !g_img.files.empty(), [] {
        const auto files = g_img.files; const ImgOptions opt = g_img.opt;
        Start(L"Convert pictures", [files, opt] {
            const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            std::vector<ImgResult> res; std::vector<std::wstring> in; bool ok = true;
            for (size_t i = 0; i < files.size() && !g_cancel.load(); ++i) {
                Progress(i, files.size(), NameOf(files[i]));
                res.push_back(ConvertImage(files[i], opt)); in.push_back(files[i]); ok = ok && res.back().error.empty();
            }
            if (SUCCEEDED(com)) CoUninitialize();
            std::lock_guard<std::recursive_mutex> g2(g_m);
            g_img.results = std::move(res); g_img.inputs = std::move(in); g_img.files.clear();
            return ok;
        });
    }}});
    if (!g_img.results.empty()) {
        Section(c, L"Results");
        for (size_t i = 0; i < g_img.results.size() && i < 100; ++i) {
            const ImgResult& r = g_img.results[i];
            RowSpec row; row.title = Short(NameOf(g_img.inputs[i]), 60);
            row.desc = r.error.empty() ? Short(r.output) + L"  \x00B7  " + N(r.width) + L" x " + N(r.height) + (r.note.empty() ? L"" : L"\n" + r.note) : r.error;
            row.chips.push_back(r.error.empty() ? std::make_pair(std::wstring(L"Done"), col::ok) : std::make_pair(std::wstring(L"Failed"), col::err));
            if (r.error.empty()) { const std::wstring p = r.output; row.buttons = {{L"Show", Btn::Secondary, true, [p] { ShowInExplorer(p); }}}; }
            Row(c, row);
        }
    }
}

// ================================================================ Metadata Inspector
struct MetaUi { std::wstring file; bool have = false, hash = false; MetaReport rep; } g_meta;

void PageMetadata(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    Section(c, L"File", L"Read-only details: size and dates, picture and media data, program version and signature.");
    RowSpec f; f.icon = L"\xE946"; f.title = g_meta.file.empty() ? L"No file chosen" : Short(g_meta.file, 70);
    f.buttons = {{L"Choose file", Btn::Secondary, Idle(), [] { const std::wstring p = PickFile(L"File to inspect"); if (!p.empty()) { g_meta.file = p; g_meta.have = false; } Redraw(); }},
                 {L"Inspect", Btn::Primary, Idle() && !g_meta.file.empty(), [] {
        const std::wstring file = g_meta.file; const bool hash = g_meta.hash;
        Start(L"Read file details", [file, hash] {
            const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            MetaReport r = InspectFile(file, hash, &g_cancel);
            if (SUCCEEDED(com)) CoUninitialize();
            std::lock_guard<std::recursive_mutex> g2(g_m);
            g_meta.rep = std::move(r); g_meta.have = true;
            return g_meta.rep.error.empty();
        });
    }}};
    Row(c, f);
    Chips(c, L"SHA-256", {{L"Skip", !g_meta.hash, [] { g_meta.hash = false; g_meta.have = false; }}, {L"Calculate", g_meta.hash, [] { g_meta.hash = true; g_meta.have = false; }}});
    if (!g_meta.have) return;
    if (!g_meta.rep.error.empty()) { Para(c, g_meta.rep.error, c.u.f.small, col::err); return; }
    if (g_meta.rep.hasLocation) Para(c, L"This picture stores where it was taken. Remove photo details before sharing it (Image Converter, Photo details: Remove).", c.u.f.small, col::warn);
    for (const auto& s : g_meta.rep.sections) {
        Section(c, s.title);
        for (const auto& fld : s.fields) { RowSpec r; r.title = fld.label; r.desc = fld.value; Row(c, r); }
    }
}

// ================================================================ Archive Manager (7-Zip, shipped beside AnkhCore)
struct ArcUi {
    std::wstring archive, password; bool listed = false; ArcListing list; bool separate = true;
    std::vector<std::wstring> sources; ArcFormat format = ArcFormat::Zip; std::wstring name, outDir, newPassword;
    std::wstring result; bool bad = false;
} g_arc;

void ArcList() {
    const std::wstring a = g_arc.archive, pw = g_arc.password;
    Start(L"Open archive", [a, pw] {
        ArcListing l = ListArchive(BundledSevenZip(), a, pw, &g_cancel);
        std::lock_guard<std::recursive_mutex> g2(g_m);
        g_arc.list = std::move(l); g_arc.listed = true;
        return g_arc.list.error.empty();
    });
}

void PageArchives(Ctx& c) {
    std::lock_guard<std::recursive_mutex> g(g_m);
    CancelRow(c);
    if (!FileExists(BundledSevenZip())) { StatePanel(c, L"\xE7BA", L"7-Zip is not installed with this copy", L"The Archive Manager uses the 7-Zip that AnkhCore Setup puts beside the program. Run Setup again to add it."); return; }
    ResultLine(c, g_arc.result, g_arc.bad);
    Section(c, L"Open an archive", L"ZIP, 7z, RAR, TAR and more. Unsafe entries (paths that leave the folder, links) are refused.");
    RowSpec f; f.icon = L"\xF012"; f.title = g_arc.archive.empty() ? L"No archive chosen" : Short(g_arc.archive, 70);
    f.buttons = {{L"Choose archive", Btn::Secondary, Idle(), [] { const std::wstring p = PickFile(L"Archive to open"); if (!p.empty()) { g_arc.archive = p; g_arc.password.clear(); g_arc.listed = false; g_arc.result.clear(); ArcList(); } Redraw(); }},
                 {L"Password", Btn::Secondary, Idle() && !g_arc.archive.empty(), [] { std::wstring v; if (PromptText(L"Archive password", L"The password of this archive", v)) { const std::wstring bad = PasswordProblem(v); if (!bad.empty()) { g_arc.bad = true; g_arc.result = bad; } else { g_arc.password = v; ArcList(); } } Redraw(); }}};
    Row(c, f);
    if (g_arc.listed) {
        const ArcListing& l = g_arc.list;
        if (!l.error.empty()) Para(c, l.error + (l.needsPassword ? L" Press Password." : L""), c.u.f.small, col::err);
        else {
            Section(c, L"Contents", Plural(l.entries.size(), L"entry", L"entries") + L", " + FormatBytes(l.bytes) + L" unpacked" + (l.encrypted ? L", password protected." : L"."));
            for (size_t i = 0; i < l.entries.size() && i < 100; ++i) {
                RowSpec r; r.title = Short(l.entries[i].path, 80); r.right = l.entries[i].folder ? L"Folder" : FormatBytes(l.entries[i].size);
                const std::wstring bad = UnsafeEntryReason(l.entries[i]); if (!bad.empty()) r.chips.push_back({bad, col::err});
                Row(c, r);
            }
            if (l.entries.size() > 100) Para(c, N(l.entries.size() - 100) + L" more entries are not listed here.", c.u.f.small, col::sub);
            Chips(c, L"Extract into", {{L"A new folder", g_arc.separate, [] { g_arc.separate = true; }}, {L"The chosen folder", !g_arc.separate, [] { g_arc.separate = false; }}});
            Buttons(c, {{L"Test archive", Btn::Secondary, Idle(), [] {
                            const std::wstring a = g_arc.archive, pw = g_arc.password;
                            Start(L"Test archive", [a, pw] { const std::wstring e = TestArchive(BundledSevenZip(), a, pw, &g_cancel); std::lock_guard<std::recursive_mutex> g2(g_m); g_arc.bad = !e.empty(); g_arc.result = e.empty() ? L"The archive passed the test." : e; return e.empty(); });
                        }},
                        {L"Extract...", Btn::Primary, Idle(), [] {
                            const std::wstring dest = PickFolder(L"Extract to"); if (dest.empty()) return;
                            const std::wstring a = g_arc.archive, pw = g_arc.password; const bool sep = g_arc.separate;
                            Start(L"Extract archive", [a, pw, sep, dest] {
                                const ExtractResult r = ExtractArchive(BundledSevenZip(), a, dest, sep, Roots(), pw, &g_cancel);
                                std::lock_guard<std::recursive_mutex> g2(g_m);
                                g_arc.bad = !r.error.empty() || r.cancelled;
                                g_arc.result = !r.error.empty() ? r.error : r.cancelled ? L"Cancelled." : L"Extracted " + Plural(r.files, L"file", L"files") + L" to " + r.folder + (r.renamed ? L" (" + N(r.renamed) + L" renamed so nothing was replaced)." : L".");
                                return r.error.empty() && !r.cancelled;
                            });
                        }}});
        }
    }
    Section(c, L"Create an archive", Plural(g_arc.sources.size(), L"item", L"items") + L" chosen.");
    for (size_t i = 0; i < g_arc.sources.size() && i < 20; ++i) { RowSpec r; r.title = Short(g_arc.sources[i], 80); r.buttons = {{L"Remove", Btn::Secondary, Idle(), [i] { if (i < g_arc.sources.size()) g_arc.sources.erase(g_arc.sources.begin() + i); Redraw(); }}}; Row(c, r); }
    Buttons(c, {{L"Add files", Btn::Secondary, Idle(), [] { for (const auto& p : PickFiles(L"Files to compress", true)) g_arc.sources.push_back(p); Redraw(); }},
                {L"Add folder", Btn::Secondary, Idle(), [] { const std::wstring p = PickFolder(L"Folder to compress"); if (!p.empty()) g_arc.sources.push_back(p); Redraw(); }}});
    auto fm = [](ArcFormat v) { return [v] { g_arc.format = v; }; };
    Chips(c, L"Format", {{L"ZIP", g_arc.format == ArcFormat::Zip, fm(ArcFormat::Zip)}, {L"7z", g_arc.format == ArcFormat::SevenZ, fm(ArcFormat::SevenZ)}, {L"TAR", g_arc.format == ArcFormat::Tar, fm(ArcFormat::Tar)}});
    auto text = [&](const wchar_t* title, const std::wstring& shown, std::function<void()> fn) { RowSpec r; r.title = title; r.desc = shown; r.buttons = {{L"Edit", Btn::Secondary, Idle(), std::move(fn)}}; Row(c, r); };
    text(L"Archive name", g_arc.name.empty() ? L"Not set" : g_arc.name, [] { std::wstring v = g_arc.name; if (PromptText(L"Archive name", L"Without the extension", v)) g_arc.name = v; Redraw(); });
    if (g_arc.format != ArcFormat::Tar) text(L"Password (optional)", g_arc.newPassword.empty() ? L"None" : L"Set", [] { std::wstring v; if (PromptText(L"Archive password", L"Leave empty for no password", v)) { const std::wstring bad = PasswordProblem(v); if (!bad.empty()) { g_arc.bad = true; g_arc.result = bad; } else g_arc.newPassword = v; } Redraw(); });
    text(L"Save to", g_arc.outDir.empty() ? L"Not set" : Short(g_arc.outDir), [] { const std::wstring p = PickFolder(L"Folder for the new archive"); if (!p.empty()) g_arc.outDir = p; Redraw(); });
    Buttons(c, {{L"Create archive", Btn::Primary, Idle() && !g_arc.sources.empty() && !g_arc.name.empty() && !g_arc.outDir.empty(), [] {
        const auto src = g_arc.sources; const std::wstring dir = g_arc.outDir, name = g_arc.name, pw = g_arc.format == ArcFormat::Tar ? std::wstring() : g_arc.newPassword; const ArcFormat format = g_arc.format;
        Start(L"Create archive", [src, dir, name, pw, format] {
            const CompressResult r = CreateArchive(BundledSevenZip(), src, dir, name, format, pw, &g_cancel);
            std::lock_guard<std::recursive_mutex> g2(g_m);
            g_arc.bad = !r.error.empty() || r.cancelled;
            g_arc.result = !r.error.empty() ? r.error : r.cancelled ? L"Cancelled." : L"Created " + r.archive + L" (it passed 7-Zip's test).";
            if (!g_arc.bad) { g_arc.sources.clear(); g_arc.newPassword.clear(); }
            return !g_arc.bad;
        });
    }}});
}

}  // namespace uip

// ---------------------------------------------------------------- the Utilities hub
void PageUtilities(Ctx& c, const Cache&) {
    Section(c, L"File and system tools", L"Everything previews first. Changes ask for confirmation, and file moves can be undone.");
    std::vector<BentoCardSpec> cards;
    for (int page = PUArchitect; page <= PUArchives; ++page) {
        BentoCardSpec b; b.icon = kPageIcon[page]; b.iconColor = col::accent; b.title = kPageName[page]; b.desc = kPageSub[page];
        b.actionLabel = L"Open"; b.onClick = [page] { NavGo(page); };
        cards.push_back(std::move(b));
    }
    BentoGrid(c, cards);
}
