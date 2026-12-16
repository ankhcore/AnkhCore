// AnkhCore 3.1 System Care - Smart Cleaner. Builds on the 3.0.4 cleaner (browser cache locations, ignore list).
//   SAFE      disposable files that pass the category's rules (age, program not running);
//   REVIEW    removed only when the user approves that category;
//   PROTECTED never touched: user folders, Windows and program folders outside a short allowed list, anything reached through a link.
// AnkhCore runs elevated and cleans folders that any program of the user can write to, so a file is deleted through an open
// handle whose REAL location has just been checked: swapping a folder for a junction cannot redirect a delete.
#pragma once
#include "util_core.h"
#include "../eng_system.h"
#include "../eng_syscare.h"

namespace ak::util {

enum class CleanClass { Safe, Review, Protected };
enum class CleanKind { Files, RecycleBin };
struct CleanCategory {
    std::wstring id, title, why;                    // `why`: what is removed and what it costs, shown to the user
    CleanClass cls = CleanClass::Review;
    CleanKind kind = CleanKind::Files;
    std::vector<std::wstring> roots;                // only their CONTENTS are ever removed
    bool recursive = true;
    std::vector<std::wstring> patterns;             // file name patterns; empty = every file
    int minAgeDays = 0;                             // not modified for at least this long
    std::vector<std::wstring> blockers;             // running programs that make cleaning unsafe
    bool blockedByUpdate = false;                   // not while Windows is installing updates
    bool custom = false;                            // a rule the user wrote
};
// Folders that are never cleaned, whatever a rule or an environment variable says.
struct CleanGuard {
    std::vector<std::wstring> neverUnder;           // the folder and everything below
    std::vector<std::wstring> neverExact;           // too broad to clean as a whole
    std::vector<std::wstring> windowsAllowed;       // the only places under `windows` that may be cleaned
    std::wstring windows;
};
inline CleanGuard SystemCleanGuard() {
    CleanGuard g;
    auto add = [](std::vector<std::wstring>& v, const std::wstring& p) { if (!p.empty()) v.push_back(TrimSlash(p)); };
    g.windows = WinDir();
    for (const wchar_t* s : { L"\\Temp", L"\\SoftwareDistribution\\Download", L"\\Minidump", L"\\Logs\\CBS", L"\\Logs\\DISM", L"\\Logs\\DPX",
                              L"\\ServiceProfiles\\NetworkService\\AppData\\Local\\Microsoft\\Windows\\DeliveryOptimization\\Cache" })
        g.windowsAllowed.push_back(g.windows + s);
    for (REFKNOWNFOLDERID id : { FOLDERID_Desktop, FOLDERID_Documents, FOLDERID_Pictures, FOLDERID_Videos, FOLDERID_Music, FOLDERID_Downloads, FOLDERID_PublicDesktop, FOLDERID_PublicDocuments })
        add(g.neverUnder, KnownFolder(id));
    add(g.neverUnder, KnownFolder(FOLDERID_ProgramFiles));
    add(g.neverUnder, KnownFolder(FOLDERID_ProgramFilesX86));
    for (REFKNOWNFOLDERID id : { FOLDERID_Profile, FOLDERID_LocalAppData, FOLDERID_RoamingAppData, FOLDERID_ProgramData }) add(g.neverExact, KnownFolder(id));
    add(g.neverExact, ParentOf(KnownFolder(FOLDERID_Profile)));
    add(g.neverExact, KnownFolder(FOLDERID_LocalAppData) + L"Low");
    return g;
}
// Why the contents of `root` must not be cleaned. Empty = allowed. `root` is a real path.
inline std::wstring CleanRootProblem(const std::wstring& root, const CleanGuard& g) {
    if (root.size() < 4 || IsDriveRoot(root)) return L"A whole drive is never cleaned.";
    for (const auto& n : g.neverUnder)
        if (IsUnder(root, n) || IsUnder(n, root)) return L"It is, or holds, a protected folder: " + n;
    for (const auto& n : g.neverExact)
        if (SamePath(root, n) || IsUnder(n, root)) return L"This folder is too broad to clean: " + n;
    if (!g.windows.empty()) {
        if (IsUnder(g.windows, root)) return L"It holds the Windows folder.";
        if (IsUnder(root, g.windows)) {
            for (const auto& a : g.windowsAllowed) if (IsUnder(root, a)) return {};
            return L"This part of Windows is never cleaned.";
        }
    }
    return {};
}
inline std::vector<CleanCategory> DefaultCleanCategories() {
    const std::wstring la = KnownFolder(FOLDERID_LocalAppData), pd = KnownFolder(FOLDERID_ProgramData), win = WinDir();
    std::vector<CleanCategory> v;
    auto add = [&](const wchar_t* id, const wchar_t* title, CleanClass cls, std::vector<std::wstring> roots, int age, const wchar_t* why) -> CleanCategory& {
        CleanCategory c; c.id = id; c.title = title; c.cls = cls; c.roots = std::move(roots); c.minAgeDays = age; c.why = why;
        v.push_back(std::move(c));
        return v.back();
    };
    add(L"usertemp", L"Your temporary files", CleanClass::Safe, { Expand(L"%TEMP%") }, 1, L"Files in your Temp folder not changed for a day. Files in use are left.");
    add(L"wintemp", L"Windows temporary files", CleanClass::Safe, { win + L"\\Temp" }, 7, L"Files in Windows Temp not changed for a week.").blockedByUpdate = true;
    {
        CleanCategory& c = add(L"thumbs", L"Thumbnail cache", CleanClass::Safe, { la + L"\\Microsoft\\Windows\\Explorer" }, 0, L"Picture previews. Windows rebuilds them. Files Explorer is using are left.");
        c.recursive = false; c.patterns = { L"thumbcache_*.db", L"iconcache_*.db" };
    }
    add(L"shader", L"Graphics shader cache", CleanClass::Review, { la + L"\\D3DSCache", la + L"\\NVIDIA\\DXCache", la + L"\\NVIDIA\\GLCache", la + L"\\AMD\\DxCache", la + L"\\AMD\\GLCache" }, 0,
        L"Compiled shaders. Rebuilt by games and the driver, which can stutter the first time afterwards.");
    // One category per browser, so one open browser does not hold back the others. Cache folders only: never history, cookies or passwords.
    struct Browser { const wchar_t* id; const wchar_t* title; const wchar_t* marker; const wchar_t* exe; };
    const std::vector<std::wstring> caches = BrowserCacheDirs();
    for (const Browser& b : { Browser{ L"chrome", L"Chrome cache", L"\\Google\\Chrome\\", L"chrome.exe" }, Browser{ L"edge", L"Edge cache", L"\\Microsoft\\Edge\\", L"msedge.exe" },
                              Browser{ L"brave", L"Brave cache", L"\\BraveSoftware\\", L"brave.exe" }, Browser{ L"firefox", L"Firefox cache", L"\\Mozilla\\Firefox\\", L"firefox.exe" } }) {
        std::vector<std::wstring> roots;
        for (const auto& d : caches) if (Lower(d).find(Lower(b.marker)) != std::wstring::npos) roots.push_back(d);
        if (!roots.empty()) add(b.id, b.title, CleanClass::Safe, roots, 0, L"Saved copies of web pages. Sites load a little slower once. History, cookies and passwords are not touched.").blockers = { b.exe };
    }
    add(L"wer", L"Old error reports", CleanClass::Safe, { pd + L"\\Microsoft\\Windows\\WER\\ReportArchive", la + L"\\Microsoft\\Windows\\WER\\ReportArchive" }, 14, L"Error reports already handled by Windows, older than two weeks.");
    add(L"dumps", L"Crash dumps", CleanClass::Review, { la + L"\\CrashDumps", win + L"\\Minidump" }, 7, L"Used to find out why a program or Windows crashed. Keep them if you are chasing a problem.");
    {
        CleanCategory& c = add(L"oldlogs", L"Old Windows logs", CleanClass::Review, { win + L"\\Logs\\CBS", win + L"\\Logs\\DISM", win + L"\\Logs\\DPX" }, 30, L"Servicing logs older than a month. Useful when diagnosing update problems.");
        c.patterns = { L"*.log", L"*.cab" }; c.blockedByUpdate = true;
    }
    add(L"wucache", L"Windows Update downloads", CleanClass::Review, { win + L"\\SoftwareDistribution\\Download" }, 10, L"Downloaded update files older than ten days. Windows downloads them again if needed.").blockedByUpdate = true;
    add(L"delivery", L"Delivery Optimization cache", CleanClass::Review, { win + L"\\ServiceProfiles\\NetworkService\\AppData\\Local\\Microsoft\\Windows\\DeliveryOptimization\\Cache" }, 3, L"Update pieces shared with other computers.").blockedByUpdate = true;
    {
        CleanCategory c; c.id = L"recycle"; c.title = L"Recycle Bin"; c.cls = CleanClass::Review; c.kind = CleanKind::RecycleBin;
        c.why = L"Permanently removes everything in the Recycle Bin on all drives.";
        v.push_back(c);
    }
    return v;
}
// A rule the user writes: always REVIEW, and it must narrow what it removes (by extension or age).
// Pass the guard too when checking a rule as it is written, so it is not accepted and then refused by the scan.
inline std::wstring CustomRuleProblem(const CleanCategory& c, const ProtectedRoots& roots, const CleanGuard* guard = nullptr) {
    if (c.roots.size() != 1) return L"A rule cleans one folder.";
    if (c.patterns.empty() && c.minAgeDays < 1) return L"Limit the rule by file type or age, so it cannot empty a folder by mistake.";
    for (const auto& p : c.patterns)
        if (p == L"*" || p == L"*.*" || !CleanPatternOk(p.c_str())) return L"\"" + p + L"\" is not an allowed file pattern.";
    std::wstring real;
    const std::wstring why = CheckWorkFolder(c.roots[0], roots, &real);
    return why.empty() && guard ? CleanRootProblem(real, *guard) : why;
}
struct CleanEnv {
    CleanGuard guard;
    ProtectedRoots customRoots;                                          // for custom rules
    std::function<bool(const std::wstring& exe)> running;
    std::function<bool()> updateActive;
    std::function<void(uint64_t& bytes, uint64_t& items)> binQuery;      // Recycle Bin
    std::function<bool()> binEmpty;
    std::function<uint64_t()> now;                                       // FILETIME ticks
};
inline bool WindowsUpdateActive() { return ProcessRunning(L"TiWorker.exe") || ProcessRunning(L"wusa.exe"); }
inline CleanEnv LiveCleanEnv() {
    CleanEnv e;
    e.guard = SystemCleanGuard();
    e.customRoots = SystemProtectedRoots();
    e.running = [](const std::wstring& exe) { return ProcessRunning(exe.c_str()); };
    e.updateActive = WindowsUpdateActive;
    e.binQuery = [](uint64_t& bytes, uint64_t& items) {
        SHQUERYRBINFO q{ sizeof(q) };
        const bool ok = SUCCEEDED(SHQueryRecycleBinW(nullptr, &q));
        bytes = ok ? static_cast<uint64_t>(q.i64Size) : 0; items = ok ? static_cast<uint64_t>(q.i64NumItems) : 0;
    };
    e.binEmpty = [] {
        if (kTestBuild) { TestRefused(L"empty the Recycle Bin"); return false; }
        return SUCCEEDED(SHEmptyRecycleBinW(nullptr, nullptr, SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND));
    };
    e.now = [] { FILETIME f; GetSystemTimeAsFileTime(&f); return (static_cast<uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    return e;
}
struct CleanFile { std::wstring path, root; uint64_t size = 0, mtime = 0; };
struct CleanResultCategory {
    CleanCategory category;
    std::vector<CleanFile> files;
    uint64_t bytes = 0, count = 0, tooNew = 0, denied = 0, excluded = 0;
    std::wstring blocked;                 // non-empty = cannot be cleaned now
    std::vector<OpIssue> refusedRoots;    // protected or linked places that were not looked into
};
struct CleanScan {
    std::vector<CleanResultCategory> categories;
    bool cancelled = false;
    uint64_t Bytes(CleanClass c) const {
        uint64_t t = 0;
        for (const auto& r : categories) if (r.category.cls == c && r.blocked.empty()) t += r.bytes;
        return t;
    }
    const CleanResultCategory* Find(const std::wstring& id) const {
        for (const auto& r : categories) if (r.category.id == id) return &r;
        return nullptr;
    }
};
inline std::wstring CleanBlockedNow(const CleanCategory& c, const CleanEnv& env) {
    for (const auto& b : c.blockers) if (env.running && env.running(b)) return L"Close " + b + L" first.";
    if (c.blockedByUpdate && env.updateActive && env.updateActive()) return L"Windows is installing updates.";
    return {};
}
// `exclusions`: lower-case full paths (a file, or a folder with everything in it), the same list form System Care uses.
inline CleanScan SmartScan(const std::vector<CleanCategory>& categories, const std::set<std::wstring>& exclusions, const CleanEnv& env,
                           const std::atomic<bool>* cancel = nullptr) {
    CleanScan scan;
    const uint64_t now = env.now ? env.now() : 0;
    for (const auto& c : categories) {
        if (Cancelled(cancel)) { scan.cancelled = true; break; }
        CleanResultCategory r; r.category = c;
        if (c.cls == CleanClass::Protected) continue;
        r.blocked = CleanBlockedNow(c, env);
        if (c.custom) {
            r.category.cls = CleanClass::Review;
            const std::wstring why = CustomRuleProblem(c, env.customRoots, &env.guard);
            if (!why.empty()) { r.blocked = why; scan.categories.push_back(std::move(r)); continue; }
        }
        if (c.kind == CleanKind::RecycleBin) {
            r.category.cls = CleanClass::Review;
            if (env.binQuery) env.binQuery(r.bytes, r.count);
            scan.categories.push_back(std::move(r)); continue;
        }
        std::set<std::wstring> seen;
        for (const auto& wanted : c.roots) {
            const std::wstring full = FullPath(wanted);
            if (full.empty() || !DirExists(Long(full))) continue;
            const std::wstring real = RealPath(full);
            const DWORD attr = GetFileAttributesW(Long(full).c_str());
            // A root that is itself a link, or sits behind one, leads somewhere the rule never meant.
            wchar_t longName[32768];
            const DWORD n = GetLongPathNameW(Long(full).c_str(), longName, 32768);
            const std::wstring spelled = n && n < 32768 ? TrimSlash(Unlong(longName)) : full;
            if (real.empty() || (attr & FILE_ATTRIBUTE_REPARSE_POINT) || !SamePath(real, spelled)) { r.refusedRoots.push_back({ full, L"It is a link to another place." }); continue; }
            const std::wstring why = CleanRootProblem(real, env.guard);
            if (!why.empty()) { r.refusedRoots.push_back({ real, why }); continue; }
            WalkOptions w; w.recursive = c.recursive; w.includeHidden = true; w.includeSystem = true;
            const WalkStats st = Walk(real, w, [&](const WalkFile& f) {
                bool match = c.patterns.empty();
                for (const auto& p : c.patterns) match = match || PathMatchSpecW(f.name.c_str(), p.c_str());
                if (!match || !seen.insert(Lower(f.path)).second) return;
                if (c.minAgeDays > 0 && f.mtime + static_cast<uint64_t>(c.minAgeDays) * 864000000000ull > now) { ++r.tooNew; return; }
                for (std::wstring p = Lower(f.path); p.size() > 3; p = ParentOf(p))
                    if (CareIsIgnored(exclusions, p)) { ++r.excluded; return; }
                r.files.push_back({ f.path, real, f.size, f.mtime });
                r.bytes += f.size; ++r.count;
            }, cancel);
            r.denied += st.denied;
            if (st.cancelled) { scan.cancelled = true; break; }
        }
        scan.categories.push_back(std::move(r));
        if (scan.cancelled) break;
    }
    return scan;
}
enum class DeleteOutcome { Deleted, Gone, InUse, Changed, Escaped, Failed };
// Deletes exactly the file that was scanned, only if its real location is still inside `root`.
inline DeleteOutcome DeleteUnderRoot(const CleanFile& f) {
    if (kTestBuild && !InTestArea(f.path)) { TestRefused(L"delete " + f.path); return DeleteOutcome::Failed; }
    HANDLE h = CreateFileW(Long(f.path).c_str(), DELETE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        const DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? DeleteOutcome::Gone : DeleteOutcome::InUse;
    }
    DeleteOutcome out = DeleteOutcome::Failed;
    std::vector<wchar_t> buf(32768);
    const DWORD n = GetFinalPathNameByHandleW(h, buf.data(), static_cast<DWORD>(buf.size()), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    BY_HANDLE_FILE_INFORMATION i{};
    if (!n || n >= buf.size() || !IsUnder(Unlong(std::wstring(buf.data(), n)), f.root)) out = DeleteOutcome::Escaped;
    else if (GetFileInformationByHandle(h, &i)) {
        const uint64_t size = (static_cast<uint64_t>(i.nFileSizeHigh) << 32) | i.nFileSizeLow;
        const uint64_t mtime = (static_cast<uint64_t>(i.ftLastWriteTime.dwHighDateTime) << 32) | i.ftLastWriteTime.dwLowDateTime;
        if ((i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || size != f.size || mtime != f.mtime) out = DeleteOutcome::Changed;
        else {
            FILE_DISPOSITION_INFO_EX ex{ FILE_DISPOSITION_FLAG_DELETE | FILE_DISPOSITION_FLAG_IGNORE_READONLY_ATTRIBUTE };
            FILE_DISPOSITION_INFO plain{ TRUE };
            if (SetFileInformationByHandle(h, FileDispositionInfoEx, &ex, sizeof(ex)) ||
                SetFileInformationByHandle(h, FileDispositionInfo, &plain, sizeof(plain))) out = DeleteOutcome::Deleted;
            else out = DeleteOutcome::InUse;   // a running program's file, for example
        }
    }
    CloseHandle(h);
    return out;
}
struct CleanDoneCategory {
    std::wstring id, title, skippedWhy;       // skippedWhy non-empty = the category was not cleaned
    uint64_t deleted = 0, bytes = 0, inUse = 0, changed = 0, gone = 0, failed = 0;
};
struct CleanReportOut {
    std::vector<CleanDoneCategory> categories;
    uint64_t deleted = 0, bytes = 0;
    bool cancelled = false;
};
// `selected`: category ids to clean. A REVIEW category is cleaned only when it is ALSO in `approvedReview`.
// Only the files of the scan are removed (the preview is the promise); nothing that appeared later is touched.
inline CleanReportOut SmartClean(const CleanScan& scan, const std::set<std::wstring>& selected, const std::set<std::wstring>& approvedReview,
                                 const CleanEnv& env, const std::atomic<bool>* cancel = nullptr,
                                 const std::function<void(size_t done, size_t total)>& progress = {}) {
    CleanReportOut out;
    size_t total = 0, done = 0;
    for (const auto& c : scan.categories) if (selected.count(c.category.id)) total += c.files.size();
    for (const auto& c : scan.categories) {
        if (!selected.count(c.category.id)) continue;
        CleanDoneCategory d; d.id = c.category.id; d.title = c.category.title;
        if (scan.cancelled) d.skippedWhy = L"The scan was not finished.";
        else if (c.category.cls == CleanClass::Protected) d.skippedWhy = L"Protected.";
        else if (c.category.cls == CleanClass::Review && !approvedReview.count(c.category.id)) d.skippedWhy = L"It needs your approval.";
        else d.skippedWhy = CleanBlockedNow(c.category, env);   // asked again: a browser may have been opened since the scan
        if (d.skippedWhy.empty() && c.category.custom) d.skippedWhy = CustomRuleProblem(c.category, env.customRoots, &env.guard);
        if (!d.skippedWhy.empty()) { out.categories.push_back(d); continue; }
        if (c.category.kind == CleanKind::RecycleBin) {
            if (env.binEmpty && env.binEmpty()) { d.deleted = c.count; d.bytes = c.bytes; } else d.skippedWhy = L"The Recycle Bin could not be emptied.";
        } else {
            std::set<std::wstring> emptied;   // folders something was removed from
            for (const auto& f : c.files) {
                if (Cancelled(cancel)) { out.cancelled = true; break; }
                if (!CleanRootProblem(f.root, env.guard).empty()) { ++d.failed; continue; }
                switch (DeleteUnderRoot(f)) {
                    case DeleteOutcome::Deleted:
                        ++d.deleted; d.bytes += f.size;
                        for (std::wstring p = ParentOf(f.path); p.size() > f.root.size() && IsUnder(p, f.root); p = ParentOf(p)) emptied.insert(p);
                        break;
                    case DeleteOutcome::InUse: ++d.inUse; break;
                    case DeleteOutcome::Changed: ++d.changed; break;
                    case DeleteOutcome::Gone: ++d.gone; break;
                    default: ++d.failed; break;
                }
                if (progress && (++done % 100 == 0 || done == total)) progress(done, total);
            }
            // Deepest first; RemoveDirectory only ever removes an empty folder (or a link itself, never its target's contents).
            for (auto it = emptied.rbegin(); it != emptied.rend(); ++it) RemoveDirectoryW(Long(*it).c_str());
        }
        out.deleted += d.deleted; out.bytes += d.bytes;
        out.categories.push_back(d);
        if (out.cancelled) break;
    }
    return out;
}

// ---------------------------------------------------------------- history and what it shows
struct CleanSnapshot {
    uint64_t time = 0;                            // FILETIME ticks
    bool afterCleaning = false;
    std::map<std::wstring, uint64_t> bytes;       // per category id
};
inline CleanSnapshot SnapshotOf(const CleanScan& s, uint64_t time) {
    CleanSnapshot n; n.time = time;
    for (const auto& c : s.categories) n.bytes[c.category.id] = c.bytes;
    return n;
}
inline bool AppendLine(const std::wstring& path, const std::wstring& line) {
    if (kTestBuild && !InTestArea(path)) { TestRefused(L"write " + path); return false; }
    MakeDirs(ParentOf(path), nullptr);
    HANDLE h = CreateFileW(Long(path).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const std::string u = WToUtf8(line) + "\n";
    DWORD wrote = 0;
    const bool ok = WriteFile(h, u.data(), static_cast<DWORD>(u.size()), &wrote, nullptr) && wrote == u.size();
    CloseHandle(h);
    return ok;
}
inline bool SaveSnapshot(const std::wstring& file, const CleanSnapshot& s) {
    std::wstring line = L"S\t" + std::to_wstring(s.time) + L"\t" + (s.afterCleaning ? L"1" : L"0") + L"\t";
    for (const auto& kv : s.bytes) line += kv.first + L"=" + std::to_wstring(kv.second) + L";";
    return AppendLine(file, line);
}
inline std::vector<CleanSnapshot> LoadSnapshots(const std::wstring& file, size_t newest = 60) {
    std::vector<CleanSnapshot> out;
    std::vector<uint8_t> raw;
    if (!ReadAll(Long(file), raw)) return out;
    for (const auto& line : Split(Utf8ToW(std::string(raw.begin(), raw.end())), L'\n')) {
        const auto f = Split(line, L'\t');
        if (f.size() != 4 || f[0] != L"S") continue;
        CleanSnapshot s; s.time = _wcstoui64(f[1].c_str(), nullptr, 10); s.afterCleaning = f[2] == L"1";
        for (const auto& kv : Split(f[3], L';')) {
            const size_t eq = kv.find(L'=');
            if (eq != std::wstring::npos) s.bytes[kv.substr(0, eq)] = _wcstoui64(kv.c_str() + eq + 1, nullptr, 10);
        }
        out.push_back(std::move(s));
    }
    if (out.size() > newest) out.erase(out.begin(), out.end() - static_cast<ptrdiff_t>(newest));
    return out;
}
struct CleanInsight { std::wstring categoryId, text; };
constexpr uint64_t kUnusualGrowthBytes = 500ull << 20;
// Statements come only from measured numbers: growth since the previous measurement, space that can be freed, a nearly full drive.
inline std::vector<CleanInsight> CleanInsights(const std::vector<CleanSnapshot>& history, const CleanScan& now, uint64_t driveTotal, uint64_t driveFree) {
    std::vector<CleanInsight> out;
    if (!history.empty()) {
        const CleanSnapshot& before = history.back();
        for (const auto& c : now.categories) {
            const auto at = before.bytes.find(c.category.id);
            if (at == before.bytes.end()) continue;
            if (c.bytes >= at->second + kUnusualGrowthBytes && c.bytes >= at->second * 2)
                out.push_back({ c.category.id, c.category.title + L" grew from " + FormatBytes(at->second) + L" to " + FormatBytes(c.bytes) +
                                (before.afterCleaning ? L" since the last cleaning." : L" since the last scan.") });
        }
    }
    const uint64_t safe = now.Bytes(CleanClass::Safe);
    if (safe >= (1ull << 30)) out.push_back({ L"", FormatBytes(safe) + L" can be freed from items marked Safe." });
    if (driveTotal && driveFree * 10 < driveTotal) out.push_back({ L"", L"The system drive has less than 10% free space (" + FormatBytes(driveFree) + L")." });
    return out;
}
// One readable line per cleaned category, for the cleanup history.
inline void LogCleanReport(const std::wstring& file, const CleanReportOut& r, const std::wstring& by) {
    for (const auto& c : r.categories)
        AppendLine(file, NowText(true) + L"  " + by + L"  " + c.title + L": " +
                   (!c.skippedWhy.empty() ? L"not cleaned - " + c.skippedWhy
                    : std::to_wstring(c.deleted) + L" removed, " + FormatBytes(c.bytes) +
                      (c.inUse ? L", " + std::to_wstring(c.inUse) + L" in use" : L"") +
                      (c.changed ? L", " + std::to_wstring(c.changed) + L" changed since the scan" : L"") +
                      (c.failed ? L", " + std::to_wstring(c.failed) + L" failed" : L"")));
    if (r.cancelled) AppendLine(file, NowText(true) + L"  " + by + L"  cancelled");
}

}  // namespace ak::util
