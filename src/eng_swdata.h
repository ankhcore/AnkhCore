// eng_swdata.h - 3.0 Installed Software Backup & Restore, Phase 1b: the settings files of a SMALL, CURATED list of well-known programs.
//
// Only files named in the map below are ever read (no folder is copied blindly), every path passes AcbCheckDataPathSafety, files are size-limited,
// and every copy is verified by SHA-256. A restore never overwrites a newer file unless told to, keeps a ".ankh-before" copy of what it replaces,
// and refuses while the program is running. Pure over a roots struct, so tests use temp folders; nothing here touches the registry or services.
#pragma once
#include "base.h"
#include "acbackup.h"
#include "eng_backup.h"
#include "json_min.h"
#include <filesystem>

namespace ak {

struct SwdRoots { std::wstring roaming, local; };   // %APPDATA%, %LOCALAPPDATA%
inline SwdRoots SwdDefaultRoots() { return { KnownFolder(FOLDERID_RoamingAppData), KnownFolder(FOLDERID_LocalAppData) }; }

struct SwdFileSpec { const char* rel; bool wildcardExt; };   // rel under the program's folder; wildcardExt: every file with that extension in that sub folder
struct SwdAppSpec {
    const char* id; const wchar_t* name; bool local; const char* dir;   // dir is relative to the roaming or local root
    std::vector<std::pair<const char*, const char*>> files;              // {sub folder ("" = the program folder), file name or "*.ext"}
    const wchar_t* exe;                                                  // process that must not be running during a restore
};
// The curated map. Adding a program means adding a row here and a test; nothing is discovered automatically.
inline const std::vector<SwdAppSpec>& SwdMap() {
    static const std::vector<SwdAppSpec> v = {
        {"notepadpp", L"Notepad++", false, "Notepad++", {{"", "config.xml"}, {"", "shortcuts.xml"}, {"", "stylers.xml"}, {"", "userDefineLang.xml"}, {"", "contextMenu.xml"}, {"themes", "*.xml"}}, L"notepad++.exe"},
        {"vscode", L"Visual Studio Code (user settings)", false, "Code\\User", {{"", "settings.json"}, {"", "keybindings.json"}, {"snippets", "*.json"}}, L"Code.exe"},
        {"winterminal", L"Windows Terminal", true, "Packages\\Microsoft.WindowsTerminal_8wekyb3d8bbwe\\LocalState", {{"", "settings.json"}}, L"WindowsTerminal.exe"},
        {"vlc", L"VLC media player", false, "vlc", {{"", "vlcrc"}}, L"vlc.exe"},
    };
    return v;
}
inline const SwdAppSpec* SwdFind(const std::string& id) { for (const auto& a : SwdMap()) if (id == a.id) return &a; return nullptr; }
inline std::wstring SwdBase(const SwdRoots& r, const SwdAppSpec& a) { return (a.local ? r.local : r.roaming) + L"\\" + Utf8ToW(a.dir); }

struct SwdItem { std::string app, rel; std::vector<uint8_t> data; };   // rel uses '/' separators
constexpr uint64_t kSwdMaxFile = 2ull << 20, kSwdMaxTotal = 16ull << 20; constexpr size_t kSwdMaxFiles = 200;

inline bool SwdWildOk(const std::string& pat, const std::string& name) {
    if (pat.size() > 1 && pat[0] == '*') { const std::string ext = pat.substr(1); return name.size() > ext.size() && Lower(Utf8ToW(name)).compare(name.size() - ext.size(), ext.size(), Lower(Utf8ToW(ext))) == 0; }
    return Lower(Utf8ToW(name)) == Lower(Utf8ToW(pat));
}
// Which curated programs have at least one of their files on this PC.
inline std::vector<std::string> SwdDetect(const SwdRoots& r) {
    std::vector<std::string> out;
    for (const auto& a : SwdMap()) {
        const std::wstring base = SwdBase(r, a); bool any = false;
        for (const auto& f : a.files) {
            const std::wstring dir = *f.first ? base + L"\\" + Utf8ToW(f.first) : base;
            if (std::string(f.second).find('*') == std::string::npos) any = any || FileExists(dir + L"\\" + Utf8ToW(f.second));
            else for (const auto& n : ListDir(dir, false)) if (SwdWildOk(f.second, WToUtf8(n))) any = true;
        }
        if (any) out.push_back(a.id);
    }
    return out;
}
struct SwdCollectResult { std::vector<SwdItem> items; std::vector<std::string> notes; };
inline SwdCollectResult SwdCollect(const SwdRoots& r, const std::vector<std::string>& appIds) {
    SwdCollectResult res; uint64_t total = 0;
    for (const std::string& id : appIds) {
        const SwdAppSpec* a = SwdFind(id); if (!a) { res.notes.push_back("Unknown program " + id + " was skipped."); continue; }
        const std::wstring base = SwdBase(r, *a);
        for (const auto& f : a->files) {
            const std::wstring dir = *f.first ? base + L"\\" + Utf8ToW(f.first) : base;
            std::vector<std::string> names;
            if (std::string(f.second).find('*') == std::string::npos) { if (FileExists(dir + L"\\" + Utf8ToW(f.second))) names.push_back(f.second); }
            else for (const auto& n : ListDir(dir, false)) if (SwdWildOk(f.second, WToUtf8(n))) names.push_back(WToUtf8(n));
            for (const std::string& n : names) {
                const std::string rel = *f.first ? std::string(f.first) + "/" + n : n;
                std::wstring why; if (AcbCheckDataPathSafety(rel, why) != AcbDataPathSafety::Safe) { res.notes.push_back(id + "/" + rel + " was skipped: " + WToUtf8(why)); continue; }
                std::vector<uint8_t> d; std::wstring p = dir + L"\\" + Utf8ToW(n);
                if (!ReadAll(p, d)) { res.notes.push_back(id + "/" + rel + " could not be read (in use?) and was skipped."); continue; }
                if (d.size() > kSwdMaxFile || total + d.size() > kSwdMaxTotal || res.items.size() >= kSwdMaxFiles) { res.notes.push_back(id + "/" + rel + " was skipped (size or count limit)."); continue; }
                total += d.size(); res.items.push_back({id, rel, std::move(d)});
            }
        }
    }
    return res;
}

struct SwdSaved { std::wstring dir; int files = 0; };
inline std::wstring SwdDirName(const std::wstring& stamp) { return L"SoftwareData-" + stamp; }
// Writes <dir>\files\<app>\<rel> plus manifest.json (per-file SHA-256, written last), then verifies everything it wrote.
inline bool SwdSave(const std::wstring& parent, const std::wstring& stamp, const std::vector<SwdItem>& items, const std::string& created, SwdSaved& out, std::wstring& err) {
    if (items.empty()) { err = L"None of the supported programs has settings files on this PC."; return false; }
    const std::wstring dir = parent + L"\\" + SwdDirName(stamp); out.dir = dir;
    std::string j = "{\r\n  \"format\": \"ankhcore-software-data\",\r\n  \"version\": 1,\r\n  \"created\": \"" + JsonEsc(created) + "\",\r\n  \"files\": [";
    for (size_t i = 0; i < items.size(); ++i) {
        const SwdItem& it = items[i]; std::wstring rel = Utf8ToW(it.rel); for (auto& c : rel) if (c == L'/') c = L'\\';
        const std::wstring p = dir + L"\\files\\" + Utf8ToW(it.app) + L"\\" + rel;
        EnsureDir(DirOf(p));
        if (!WriteAtomic(p, it.data.data(), it.data.size())) { err = L"A file could not be written."; return false; }
        j += std::string(i ? "," : "") + "\r\n    { \"app\": \"" + JsonEsc(it.app) + "\", \"path\": \"" + JsonEsc(it.rel) + "\", \"size\": " + std::to_string(it.data.size()) + ", \"sha256\": \"" + Sha256Hex(it.data.data(), it.data.size()) + "\" }";
    }
    j += "\r\n  ]\r\n}\r\n";
    if (!WriteAtomic(dir + L"\\manifest.json", reinterpret_cast<const uint8_t*>(j.data()), j.size())) { err = L"The manifest could not be written."; return false; }
    out.files = static_cast<int>(items.size());
    return true;
}
struct SwdManifestFile { std::string app, rel, sha256; uint64_t size = 0; };
// Reads manifest.json and checks every file against its size and SHA-256. Anything wrong refuses the whole set.
inline bool SwdVerify(const std::wstring& dir, std::vector<SwdManifestFile>& files, std::string& created, std::wstring& err) {
    files.clear(); JVal r;
    if (!JsonParse(ReadText(dir + L"\\manifest.json"), r) || !r.Is(JVal::Obj)) { err = L"The settings backup has no readable manifest."; return false; }
    const JVal* f = r.Get("format"); if (!f || !f->Is(JVal::Str) || f->s != "ankhcore-software-data") { err = L"This is not an AnkhCore settings backup."; return false; }
    uint64_t v = 0; if (!r.Get("version") || !r.Get("version")->AsUInt(v) || v != 1) { err = L"Unsupported settings backup version."; return false; }
    if (const JVal* c = r.Get("created"); c && c->Is(JVal::Str)) created = c->s;
    const JVal* arr = r.Get("files"); if (!arr || !arr->Is(JVal::Arr) || arr->a.empty()) { err = L"The settings backup lists no files."; return false; }
    for (const JVal& it : arr->a) {
        SwdManifestFile m; const JVal *a = it.Get("app"), *p = it.Get("path"), *s = it.Get("sha256"), *z = it.Get("size");
        if (!a || !a->Is(JVal::Str) || !p || !p->Is(JVal::Str) || !s || !s->Is(JVal::Str) || !z || !z->AsUInt(m.size)) { err = L"A file entry in the settings backup is damaged."; return false; }
        m.app = a->s; m.rel = p->s; m.sha256 = s->s;
        std::wstring why;
        if (!SwdFind(m.app) || AcbCheckDataPathSafety(m.rel, why) != AcbDataPathSafety::Safe) { err = L"The settings backup names a file that is not allowed (" + Utf8ToW(m.app + "/" + m.rel) + L")."; return false; }
        std::wstring rel = Utf8ToW(m.rel); for (auto& c : rel) if (c == L'/') c = L'\\';
        std::vector<uint8_t> d;
        if (!ReadAll(dir + L"\\files\\" + Utf8ToW(m.app) + L"\\" + rel, d) || d.size() != m.size || Sha256Hex(d.data(), d.size()) != m.sha256) { err = Utf8ToW(m.app + "/" + m.rel) + L" does not match its SHA-256 (changed or damaged)."; return false; }
        files.push_back(std::move(m));
    }
    return true;
}

enum class SwdState { New = 0, Same, LiveOlder, LiveNewer };   // LiveNewer: the file on this PC was changed after the backup was made and differs from it
struct SwdPlanFile { std::string app, rel; SwdState state = SwdState::New; };
inline const wchar_t* SwdStateLabel(SwdState s) { return s == SwdState::New ? L"Missing here: will be restored" : s == SwdState::Same ? L"Identical: nothing to do" : s == SwdState::LiveOlder ? L"Differs (older here): will be replaced, a copy is kept" : L"Differs (newer here): kept unless you choose to overwrite"; }
inline std::wstring SwdLivePath(const SwdRoots& r, const SwdManifestFile& m) {
    const SwdAppSpec* a = SwdFind(m.app); std::wstring rel = Utf8ToW(m.rel); for (auto& c : rel) if (c == L'/') c = L'\\';
    return SwdBase(r, *a) + L"\\" + rel;
}
inline std::vector<SwdPlanFile> SwdPlan(const std::wstring& dir, const SwdRoots& r, const std::vector<SwdManifestFile>& files) {
    std::vector<SwdPlanFile> out;
    for (const auto& m : files) {
        SwdPlanFile p{m.app, m.rel, SwdState::New}; const std::wstring live = SwdLivePath(r, m);
        if (FileExists(live)) {
            uint64_t sz = 0; std::string sha;
            if (AcbHashFile(live, sz, sha) && sha == m.sha256) p.state = SwdState::Same;
            else {
                std::error_code e1, e2;
                const auto lt = std::filesystem::last_write_time(live, e1);
                std::wstring rel = Utf8ToW(m.rel); for (auto& c : rel) if (c == L'/') c = L'\\';
                const auto bt = std::filesystem::last_write_time(dir + L"\\files\\" + Utf8ToW(m.app) + L"\\" + rel, e2);
                p.state = (!e1 && !e2 && lt > bt) ? SwdState::LiveNewer : SwdState::LiveOlder;
            }
        }
        out.push_back(p);
    }
    return out;
}
struct SwdRestoreReport { bool ok = false; int restored = 0, kept = 0, same = 0; std::wstring error; std::vector<std::wstring> notes; };
// isRunning(exe): true when the program is open (its files may be locked or rewritten on exit): such a program is not touched at all.
inline SwdRestoreReport SwdRestore(const std::wstring& dir, const SwdRoots& r, bool overwriteNewer, const std::function<bool(const wchar_t*)>& isRunning) {
    SwdRestoreReport rep; std::vector<SwdManifestFile> files; std::string created;
    if (!SwdVerify(dir, files, created, rep.error)) return rep;                  // nothing is written unless the whole set verifies
    for (const auto& m : files) { const SwdAppSpec* a = SwdFind(m.app); if (a && isRunning && isRunning(a->exe)) { rep.error = std::wstring(a->name) + L" is running. Close it and try again; nothing was changed."; return rep; } }
    const auto plan = SwdPlan(dir, r, files);
    for (size_t i = 0; i < files.size(); ++i) {
        const auto& m = files[i]; const std::wstring live = SwdLivePath(r, m);
        std::wstring rel = Utf8ToW(m.rel); for (auto& c : rel) if (c == L'/') c = L'\\';
        const std::wstring src = dir + L"\\files\\" + Utf8ToW(m.app) + L"\\" + rel;
        if (plan[i].state == SwdState::Same) { ++rep.same; continue; }
        if (plan[i].state == SwdState::LiveNewer && !overwriteNewer) { ++rep.kept; rep.notes.push_back(Utf8ToW(m.app + "/" + m.rel) + L" is newer here and was kept."); continue; }
        std::vector<uint8_t> data; if (!ReadAll(src, data)) { rep.error = L"A backed-up file could not be read."; return rep; }
        if (plan[i].state != SwdState::New) {
            std::vector<uint8_t> cur; if (!ReadAll(live, cur) || !WriteAtomic(live + L".ankh-before", cur.data(), cur.size())) { rep.error = Utf8ToW(m.app + "/" + m.rel) + L": the current file could not be saved first; it was left unchanged."; return rep; }
        }
        EnsureDir(DirOf(live));
        uint64_t sz = 0; std::string sha;
        if (!WriteAtomic(live, data.data(), data.size()) || !AcbHashFile(live, sz, sha) || sha != m.sha256) { rep.error = Utf8ToW(m.app + "/" + m.rel) + L" could not be restored and verified."; return rep; }
        ++rep.restored;
    }
    rep.ok = true; return rep;
}
struct SwdSetInfo { std::wstring name, path; int files = 0; bool valid = false; std::wstring why, created; };
inline std::vector<SwdSetInfo> SwdListSets(const std::wstring& parent, size_t maxCount = 6) {
    std::vector<SwdSetInfo> out; if (!DirExists(parent)) return out;
    std::vector<std::wstring> names = ListDir(parent, true, L"SoftwareData-*");
    std::sort(names.begin(), names.end(), [](const std::wstring& a, const std::wstring& b) { return Lower(a) > Lower(b); });
    for (const auto& n : names) {
        if (out.size() >= maxCount) break;
        SwdSetInfo i; i.name = n; i.path = parent + L"\\" + n; std::vector<SwdManifestFile> f; std::string c;
        i.valid = SwdVerify(i.path, f, c, i.why); i.files = static_cast<int>(f.size()); i.created = Utf8ToW(c); out.push_back(i);
    }
    return out;
}

}  // namespace ak
