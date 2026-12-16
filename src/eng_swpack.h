// eng_swpack.h - 3.0.1 Installed Software Backup & Restore, the real engine.
//
// For each program the person ticks, a backup takes (in this order): the program's own folder (Program Files ...), its settings from ProgramData and AppData
// (Roaming and Local), and its registry keys; each part is compressed on its own and recorded with a SHA-256 in one manifest, in a folder the person chooses.
// A restore puts every part back in the same place, with the same rules, after checking the checksums.
//
// Programs that cannot be copied safely (Windows Store apps, drivers/runtimes, huge or licence-bound programs) are not copied as files: they are marked
// "install again with the updater", and only their settings and registry keys are taken, to be put back after the reinstall.
//
// Pure over an injected SwpBackend (compression, registry, running-process test), so tests run on temp folders. The live backend uses Windows' own zip engine (eng_swzip.h) and reg.exe.
// Never copied: caches, logs, temp files, browser/credential stores, keys, tokens, passwords. The full-registry export is a REFERENCE copy only and is never restored automatically.
#pragma once
#include <atomic>
#include <filesystem>
#include <functional>
#include "base.h"
#include "install.h"
#include "acbackup.h"
#include "eng_backup.h"
#include "eng_swbackup.h"
#include "eng_swzip.h"
#include "json_min.h"

namespace ak {

struct SwpRoots { std::wstring programFiles, programFilesX86, programData, roaming, local; };
inline SwpRoots SwpDefaultRoots() {
    return { KnownFolder(FOLDERID_ProgramFiles), KnownFolder(FOLDERID_ProgramFilesX86), KnownFolder(FOLDERID_ProgramData), KnownFolder(FOLDERID_RoamingAppData), KnownFolder(FOLDERID_LocalAppData) };
}
// The backup stores "%AppData%\Name", never "C:\Users\<person>\AppData\Roaming\Name": the same set restores on another account or PC.
inline std::wstring SwpRootFor(const SwpRoots& r, const std::wstring& token) {
    if (token == L"%ProgramFiles%") return r.programFiles; if (token == L"%ProgramFiles(x86)%") return r.programFilesX86; if (token == L"%ProgramData%") return r.programData;
    if (token == L"%AppData%") return r.roaming; if (token == L"%LocalAppData%") return r.local; return L"";
}
inline bool SwpTokenOk(const std::wstring& t) { return t == L"%ProgramFiles%" || t == L"%ProgramFiles(x86)%" || t == L"%ProgramData%" || t == L"%AppData%" || t == L"%LocalAppData%"; }
inline bool SwpRelSafe(const std::wstring& rel) {
    if (rel.empty() || rel.size() > 400 || rel.find(L':') != std::wstring::npos || rel[0] == L'\\' || rel[0] == L'/') return false;
    std::wstring seg; for (size_t i = 0; i <= rel.size(); ++i) { if (i == rel.size() || rel[i] == L'\\' || rel[i] == L'/') { if (seg.empty() || seg.find_first_not_of(L". ") == std::wstring::npos) return false; seg.clear(); } else seg += rel[i]; }
    return true;
}
inline bool SwpUnder(const std::wstring& root, const std::wstring& path, std::wstring* relOut = nullptr) {
    if (root.empty() || path.size() <= root.size() + 1 || _wcsnicmp(path.c_str(), root.c_str(), root.size()) != 0 || path[root.size()] != L'\\') return false;
    if (relOut) *relOut = path.substr(root.size() + 1); return true;
}

// ---- what is never taken
inline bool SwpNameIn(const std::wstring& n, std::initializer_list<const wchar_t*> l) { const std::wstring x = Lower(n); for (const wchar_t* s : l) if (x == s) return true; return false; }
inline bool SwpComponentExcluded(const std::wstring& comp, bool isFile) {
    if (SwpNameIn(comp, {L"cache", L"code cache", L"gpucache", L"cache2", L"cachestorage", L"crashpad", L"crash reports", L"temp", L"tmp", L"logs", L"log", L"blob_storage", L"shadercache", L"dawncache", L"grshadercache", L"component_crx_cache", L"_staging"})) return true;
    if (!isFile) return false;
    if (SwpNameIn(comp, {L"login data", L"cookies", L"web data", L"key4.db", L"key3.db", L"logins.json", L"cert9.db", L"cert8.db", L"credentials", L".git-credentials", L"id_rsa", L"id_ed25519", L"singletonlock", L"lockfile", L"lock", L"parent.lock", L"desktop.ini", L"thumbs.db"})) return true;
    const std::wstring x = Lower(comp);
    for (const wchar_t* e : {L".tmp", L".temp", L".pfx", L".p12", L".pem", L".key", L".kdbx", L".kdb", L".ppk", L".jks", L".keystore", L".ankh-before"}) { const size_t n = wcslen(e); if (x.size() > n && x.compare(x.size() - n, n, e) == 0) return true; }
    for (const wchar_t* w : {L"token", L"password", L"passwd", L"secret", L"credential"}) if (x.find(w) != std::wstring::npos) return true;
    return false;
}
inline bool SwpExcluded(const std::wstring& rel) {
    std::wstring seg; std::vector<std::wstring> parts;
    for (size_t i = 0; i <= rel.size(); ++i) { if (i == rel.size() || rel[i] == L'\\' || rel[i] == L'/') { if (!seg.empty()) parts.push_back(seg); seg.clear(); } else seg += rel[i]; }
    for (size_t i = 0; i < parts.size(); ++i) if (SwpComponentExcluded(parts[i], i + 1 == parts.size())) return true;
    return false;
}
// The exclude patterns handed to the archive step. A non-empty list means "apply the rules above": the live backend filters with SwpExcluded itself, and the result is audited with it too.
inline std::vector<std::string> SwpTarExcludes() {
    return {"cache", "Cache", "Code Cache", "GPUCache", "Cache2", "CacheStorage", "Crashpad", "Crash Reports", "Temp", "tmp", "Logs", "log", "blob_storage", "ShaderCache", "DawnCache", "GrShaderCache",
            "Login Data", "Cookies", "Web Data", "key4.db", "key3.db", "logins.json", "cert9.db", "cert8.db", "Credentials", ".git-credentials", "id_rsa", "id_ed25519", "SingletonLock", "lockfile", "parent.lock",
            "*.tmp", "*.temp", "*.pfx", "*.p12", "*.pem", "*.key", "*.kdbx", "*.kdb", "*.ppk", "*.jks", "*.keystore", "*.ankh-before", "*token*", "*password*", "*passwd*", "*secret*", "*credential*"};
}

// ---- walking a folder (never into junctions or symbolic links)
inline void SwpWalk(const std::wstring& dir, const std::wstring& rel, int depth, const std::function<void(const std::wstring&, bool, uint64_t)>& cb) {
    if (depth > 40) return;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring n = fd.cFileName; if (n == L"." || n == L"..") continue;
        const bool isDir = !!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        const std::wstring r = rel.empty() ? n : rel + L"\\" + n;
        if (SwpExcluded(r)) continue;
        const uint64_t sz = (static_cast<uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
        cb(r, isDir, sz);
        if (isDir) SwpWalk(dir + L"\\" + n, r, depth + 1, cb);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
inline void SwpMeasure(const std::wstring& dir, uint64_t& bytes, uint32_t& files) {
    bytes = 0; files = 0; SwpWalk(dir, L"", 0, [&](const std::wstring&, bool d, uint64_t s) { if (!d) { bytes += s; ++files; } });
}

// ---- the injected backend
struct SwpBackend {
    std::function<int(const std::wstring& srcDir, const std::wstring& zip, const std::vector<std::string>& excludes)> archive;   // 0 ok, 1 partly (some files were in use), anything else failed
    std::function<bool(const std::wstring& zip, const std::wstring& destDir)> extract;
    std::function<bool(const std::wstring& zip, std::vector<std::string>& names)> list;
    std::function<bool(const std::wstring& key, const std::wstring& file)> regExport;
    std::function<bool(const std::wstring& file)> regImport;
    std::function<bool(const std::wstring& key)> regExists;
    std::function<bool(const wchar_t* exe)> isRunning;
};

// ---- planning
enum class SwpMethod { Capture = 0, ReinstallThenData, NotRestorable };
inline const char* SwpMethodId(SwpMethod m) { return m == SwpMethod::Capture ? "capture" : m == SwpMethod::ReinstallThenData ? "reinstall" : "none"; }
inline SwpMethod SwpParseMethod(const std::string& s) { return s == "capture" ? SwpMethod::Capture : s == "reinstall" ? SwpMethod::ReinstallThenData : SwpMethod::NotRestorable; }
inline const wchar_t* SwpMethodLabel(SwpMethod m) {
    return m == SwpMethod::Capture ? L"Copied: program files, settings and registry" : m == SwpMethod::ReinstallThenData ? L"Install again with the updater, then settings and registry come back" : L"Not backed up (driver, runtime or Windows part)";
}
struct SwpInput { std::wstring name, publisher, version, installLocation, uninstallKey; bool store = false, userHive = false; };
struct SwpTarget { std::wstring token, rel, path; uint64_t bytes = 0; uint32_t files = 0; bool program = false; };
struct SwpApp { std::string id; std::wstring name, publisher, version; SwKind kind = SwKind::Installer; SwpMethod method = SwpMethod::NotRestorable;
                std::vector<SwpTarget> targets; std::vector<std::wstring> regKeys, exes; std::wstring note; uint64_t bytes = 0; };

constexpr uint64_t kSwpMaxProgramBytes = 8ull << 30;   // a program folder above this is not copied (install it again instead)

inline std::string SwpMakeId(const std::wstring& name, const std::wstring& publisher) {
    const std::string t = WToUtf8(Lower(name) + L"|" + Lower(publisher)); return "p" + Sha256Hex(reinterpret_cast<const uint8_t*>(t.data()), t.size()).substr(0, 12);
}
inline std::wstring SwpTrimPath(std::wstring p) {
    while (!p.empty() && (p.front() == L'"' || p.front() == L' ')) p.erase(p.begin());
    while (!p.empty() && (p.back() == L'"' || p.back() == L' ' || p.back() == L'\\')) p.pop_back();
    return p;
}
inline bool SwpDeniedFolder(const std::wstring& n) { const std::wstring x = Lower(n); if (x.compare(0, 7, L"windows") == 0 || x.compare(0, 9, L"microsoft") == 0) return true; return SwpNameIn(n, {L"microsoft", L"windows", L"packages", L"temp", L"programs", L"common files", L"windowsapps", L"system32", L"google", L"mozilla", L"intel", L"nvidia corporation", L"nvidia", L"amd", L"apple"}); }

inline SwpApp SwpPlanApp(const SwpInput& in, const SwpRoots& roots, const SwpBackend& be, uint64_t maxProgramBytes = kSwpMaxProgramBytes) {
    SwpApp a; a.id = SwpMakeId(in.name, in.publisher); a.name = in.name; a.publisher = in.publisher; a.version = in.version;
    SwApp sw; sw.name = in.name; sw.publisher = in.publisher; sw.version = in.version; sw.store = in.store; a.kind = SwClassify(sw);
    if (a.kind == SwKind::ServiceDriver || a.kind == SwKind::Protected) { a.method = SwpMethod::NotRestorable; a.note = SwKindLabel(a.kind); return a; }
    // program folder
    std::wstring progPath = SwpTrimPath(in.installLocation); std::wstring token, rel; bool progOk = false;
    if (!in.store && !progPath.empty() && DirExists(progPath)) {
        struct R { const wchar_t* tok; std::wstring root; }; const R rs[] = {{L"%ProgramFiles%", roots.programFiles}, {L"%ProgramFiles(x86)%", roots.programFilesX86}, {L"%LocalAppData%", roots.local + L"\\Programs"}, {L"%LocalAppData%", roots.local}, {L"%AppData%", roots.roaming}};
        for (const R& r : rs) { std::wstring rr; if (SwpUnder(r.root, progPath, &rr) && !SwpDeniedFolder(rr.substr(0, rr.find(L'\\')))) {
            token = r.tok; rel = (r.root == roots.local + L"\\Programs") ? L"Programs\\" + rr : rr; progOk = true; break; } }
    }
    SwpTarget prog;
    if (progOk) { prog.token = token; prog.rel = rel; prog.path = progPath; prog.program = true; SwpMeasure(progPath, prog.bytes, prog.files); }
    const bool copyProgram = progOk && prog.files > 0 && prog.bytes <= maxProgramBytes && a.kind != SwKind::Store;
    // settings folders: the exact program name (or the install folder's name), or Publisher\Name
    std::vector<std::wstring> names; names.push_back(in.name);
    if (progOk) { const std::wstring leaf = progPath.substr(progPath.find_last_of(L'\\') + 1); if (!leaf.empty() && Lower(leaf) != Lower(in.name)) names.push_back(leaf); }
    struct D { const wchar_t* tok; std::wstring root; }; const D ds[] = {{L"%ProgramData%", roots.programData}, {L"%AppData%", roots.roaming}, {L"%LocalAppData%", roots.local}};
    for (const D& d : ds) {
        std::vector<std::wstring> cand;
        for (const auto& n : names) if (!SwpDeniedFolder(n)) cand.push_back(n);
        if (!in.publisher.empty() && !SwpDeniedFolder(in.publisher)) for (const auto& n : names) cand.push_back(in.publisher + L"\\" + n);
        for (const auto& c : cand) {
            if (!SwpRelSafe(c)) continue;
            const std::wstring p = d.root + L"\\" + c; if (!DirExists(p)) continue;
            if (progOk && _wcsicmp(p.c_str(), progPath.c_str()) == 0) continue;
            SwpTarget t; t.token = d.tok; t.rel = c; t.path = p; SwpMeasure(p, t.bytes, t.files); if (t.files == 0) continue;
            bool dup = false; for (const auto& x : a.targets) if (x.token == t.token && _wcsicmp(x.rel.c_str(), t.rel.c_str()) == 0) dup = true;
            if (!dup) a.targets.push_back(std::move(t));
        }
    }
    // registry keys
    std::vector<std::wstring> rc;
    const auto addKeys = [&](const std::wstring& base, bool wow) {
        for (const auto& n : names) { if (SwpDeniedFolder(n)) continue; rc.push_back(base + L"\\" + n); if (!in.publisher.empty() && !SwpDeniedFolder(in.publisher)) rc.push_back(base + L"\\" + in.publisher + L"\\" + n); }
        (void)wow; };
    addKeys(L"HKEY_CURRENT_USER\\Software", false); addKeys(L"HKEY_LOCAL_MACHINE\\SOFTWARE", false); addKeys(L"HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node", true);
    for (const auto& k : rc) { if (be.regExists && be.regExists(k)) { bool dup = false; for (const auto& x : a.regKeys) if (_wcsicmp(x.c_str(), k.c_str()) == 0) dup = true; if (!dup) a.regKeys.push_back(k); } }
    if (copyProgram) {
        a.method = SwpMethod::Capture; a.targets.insert(a.targets.begin(), prog);
        if (!in.uninstallKey.empty()) { const std::wstring uk = (in.userHive ? L"HKEY_CURRENT_USER\\" : L"HKEY_LOCAL_MACHINE\\") + in.uninstallKey; if (be.regExists && be.regExists(uk)) a.regKeys.push_back(uk); }
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((progPath + L"\\*.exe").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) { do a.exes.push_back(fd.cFileName); while (FindNextFileW(h, &fd) && a.exes.size() < 40); FindClose(h); }
        a.note = L"";
    } else {
        a.method = SwpMethod::ReinstallThenData;
        a.note = in.store ? L"Windows Store app: install it again from the Store (or the updater), then its settings come back."
               : !progOk ? L"The program's folder was not found in a normal place: install it again, then its settings come back."
               : prog.bytes > maxProgramBytes ? L"The program folder is very large, so it is not copied: install it again with the updater, then its settings come back."
               : L"Install it again with the updater, then its settings come back.";
    }
    for (const auto& t : a.targets) a.bytes += t.bytes;
    return a;
}

// ---- manifest
struct SwpArtifact { std::string type; std::wstring token, rel, key, file; std::string sha256; uint64_t size = 0; bool partial = false; };   // type: files | reg | reg-reference
struct SwpManApp { std::string id, name, publisher, version, kind, method, note; std::vector<std::string> exes; std::vector<SwpArtifact> arts; };
struct SwpManifest { std::string created, appVersion; std::vector<SwpManApp> apps; std::vector<SwpArtifact> extra; };

inline std::string SwpBuildManifest(const SwpManifest& m) {
    const auto q = [](const std::string& s) { return "\"" + JsonEsc(s) + "\""; };
    const auto art = [&](const SwpArtifact& a) {
        return "{ \"type\": " + q(a.type) + ", \"token\": " + q(WToUtf8(a.token)) + ", \"rel\": " + q(WToUtf8(a.rel)) + ", \"key\": " + q(WToUtf8(a.key)) + ", \"file\": " + q(WToUtf8(a.file)) +
               ", \"sha256\": " + q(a.sha256) + ", \"size\": " + std::to_string(a.size) + ", \"partial\": " + (a.partial ? "true" : "false") + " }"; };
    std::string j = "{\r\n  \"format\": \"ankhcore-software-pack\",\r\n  \"version\": 1,\r\n  \"created\": " + q(m.created) + ",\r\n  \"appVersion\": " + q(m.appVersion) + ",\r\n  \"apps\": [";
    for (size_t i = 0; i < m.apps.size(); ++i) {
        const SwpManApp& a = m.apps[i];
        j += std::string(i ? "," : "") + "\r\n    { \"id\": " + q(a.id) + ", \"name\": " + q(a.name) + ", \"publisher\": " + q(a.publisher) + ", \"version\": " + q(a.version) + ", \"kind\": " + q(a.kind) +
             ", \"method\": " + q(a.method) + ", \"note\": " + q(a.note) + ", \"exes\": [";
        for (size_t k = 0; k < a.exes.size(); ++k) j += std::string(k ? ", " : "") + q(a.exes[k]);
        j += "], \"artifacts\": [";
        for (size_t k = 0; k < a.arts.size(); ++k) j += std::string(k ? ",\r\n      " : "\r\n      ") + art(a.arts[k]);
        j += "\r\n    ] }";
    }
    j += "\r\n  ],\r\n  \"extra\": [";
    for (size_t i = 0; i < m.extra.size(); ++i) j += std::string(i ? ",\r\n    " : "\r\n    ") + art(m.extra[i]);
    return j + "\r\n  ]\r\n}\r\n";
}
inline bool SwpParseManifest(const std::string& text, SwpManifest& out, std::wstring& err) {
    out = SwpManifest{}; JVal r;
    if (!JsonParse(text, r) || !r.Is(JVal::Obj)) { err = L"The software backup has no readable manifest."; return false; }
    const JVal* f = r.Get("format"); if (!f || !f->Is(JVal::Str) || f->s != "ankhcore-software-pack") { err = L"This is not an AnkhCore software backup."; return false; }
    uint64_t v = 0; if (!r.Get("version") || !r.Get("version")->AsUInt(v) || v != 1) { err = L"This software backup has an unsupported version."; return false; }
    const auto str = [](const JVal& o, const char* k, std::string& d) { const JVal* x = o.Get(k); if (!x || !x->Is(JVal::Str)) return false; d = x->s; return true; };
    if (!str(r, "created", out.created) || !str(r, "appVersion", out.appVersion)) { err = L"The software backup is incomplete."; return false; }
    const auto parseArt = [&](const JVal& o, SwpArtifact& a) {
        std::string tok, rel, key, file; if (!str(o, "type", a.type) || !str(o, "token", tok) || !str(o, "rel", rel) || !str(o, "key", key) || !str(o, "file", file) || !str(o, "sha256", a.sha256)) return false;
        const JVal* z = o.Get("size"); if (!z || !z->AsUInt(a.size)) return false; if (const JVal* p = o.Get("partial"); p && p->Is(JVal::Bool)) a.partial = p->b;
        a.token = Utf8ToW(tok); a.rel = Utf8ToW(rel); a.key = Utf8ToW(key); a.file = Utf8ToW(file);
        if (a.type != "files" && a.type != "reg" && a.type != "reg-reference") return false;
        if (!SwpRelSafe(a.file)) return false;                                                       // a stored file must live inside the set
        if (a.type == "files" && (!SwpTokenOk(a.token) || !SwpRelSafe(a.rel))) return false;         // and a restore may only target the known roots, never ".." or a drive path
        if (a.type == "reg" && (a.key.compare(0, 18, L"HKEY_CURRENT_USER\\") != 0 && a.key.compare(0, 19, L"HKEY_LOCAL_MACHINE\\") != 0)) return false;
        return true; };
    const JVal* arr = r.Get("apps"); if (!arr || !arr->Is(JVal::Arr)) { err = L"The software backup lists no programs."; return false; }
    for (const JVal& it : arr->a) {
        SwpManApp a; if (!it.Is(JVal::Obj) || !str(it, "id", a.id) || !str(it, "name", a.name) || !str(it, "publisher", a.publisher) || !str(it, "version", a.version) || !str(it, "kind", a.kind) || !str(it, "method", a.method) || !str(it, "note", a.note)) { err = L"A program entry is damaged."; return false; }
        if (const JVal* e = it.Get("exes"); e && e->Is(JVal::Arr)) for (const JVal& x : e->a) if (x.Is(JVal::Str)) a.exes.push_back(x.s);
        const JVal* ar = it.Get("artifacts"); if (!ar || !ar->Is(JVal::Arr)) { err = L"A program entry is damaged."; return false; }
        for (const JVal& x : ar->a) { SwpArtifact s; if (!x.Is(JVal::Obj) || !parseArt(x, s)) { err = L"A stored file entry of " + Utf8ToW(a.name) + L" is damaged or not allowed."; return false; } a.arts.push_back(std::move(s)); }
        out.apps.push_back(std::move(a));
    }
    if (const JVal* ex = r.Get("extra"); ex && ex->Is(JVal::Arr)) for (const JVal& x : ex->a) { SwpArtifact s; if (!x.Is(JVal::Obj) || !parseArt(x, s)) { err = L"A reference entry is damaged."; return false; } out.extra.push_back(std::move(s)); }
    return true;
}

inline std::wstring SwpSetName(const std::wstring& stamp) { return L"AnkhCore-Software-" + stamp; }
inline bool SwpHashOk(const std::wstring& path, const SwpArtifact& a) { uint64_t sz = 0; std::string sha; return AcbHashFile(path, sz, sha) && sz == a.size && sha == a.sha256; }
// A stored zip name as a relative Windows path; "" is the root entry "./".
inline std::wstring SwpEntryRel(const std::string& n) {
    std::wstring w = Utf8ToW(n); for (auto& c : w) if (c == L'/') c = L'\\';
    for (;;) { if (w.size() >= 2 && w[0] == L'.' && w[1] == L'\\') w.erase(0, 2); else if (!w.empty() && w[0] == L'\\') w.erase(0, 1); else break; }
    while (!w.empty() && w.back() == L'\\') w.pop_back();
    return w == L"." ? std::wstring() : w;
}
inline bool SwpEntryAllowed(const std::wstring& rel) { return SwpRelSafe(rel) && !SwpExcluded(rel); }   // never "..", a drive path, or something that must never be copied
// A zip entry list must hold no excluded and no unsafe names.
inline int SwpAuditNames(const std::vector<std::string>& names) {
    int bad = 0;
    for (const auto& n : names) { const std::wstring w = SwpEntryRel(n); if (!w.empty() && !SwpEntryAllowed(w)) ++bad; }
    return bad;
}

struct SwpAppResult { std::string id; std::wstring name; bool ok = false, partial = false, skipped = false; std::wstring message; int parts = 0; uint64_t bytes = 0; };
struct SwpBackupReport { bool ok = false; std::wstring error, setDir; std::vector<SwpAppResult> apps; std::vector<std::wstring> notes; };

inline ULONGLONG SwpFreeBytes(const std::wstring& dir) { ULARGE_INTEGER f{}; return GetDiskFreeSpaceExW(dir.c_str(), &f, nullptr, nullptr) ? f.QuadPart : 0; }

// extraRegistry: also write a reference export of HKLM\SOFTWARE and HKCU\Software (never restored automatically).
inline SwpBackupReport SwpBackup(const std::vector<SwpApp>& apps, const std::wstring& destParent, const std::wstring& stamp, const SwpBackend& be,
                                 const std::string& created, const std::string& appVersion, bool extraRegistry,
                                 const std::function<void(const std::wstring&)>& say = {}, const std::atomic<bool>* cancel = nullptr) {
    SwpBackupReport rep; const auto talk = [&](const std::wstring& s) { if (say) say(s); };
    if (apps.empty()) { rep.error = L"No program was selected."; return rep; }
    uint64_t need = 0; for (const auto& a : apps) need += a.bytes;
    EnsureDir(destParent);
    if (!DirExists(destParent)) { rep.error = L"The backup folder cannot be created."; return rep; }
    if (SwpFreeBytes(destParent) < need) { rep.error = L"Not enough free space in the backup folder (about " + FormatBytes(need) + L" of program data may be needed)."; return rep; }
    const std::wstring set = destParent + L"\\" + SwpSetName(stamp); rep.setDir = set; EnsureDir(set);
    SwpManifest man; man.created = created; man.appVersion = appVersion;
    for (const SwpApp& a : apps) {
        if (cancel && cancel->load()) { rep.notes.push_back(L"Cancelled: the programs after " + a.name + L" were not backed up."); break; }
        SwpAppResult res; res.id = a.id; res.name = a.name; SwpManApp ma;
        ma.id = a.id; ma.name = WToUtf8(a.name); ma.publisher = WToUtf8(a.publisher); ma.version = WToUtf8(a.version); ma.kind = SwKindId(a.kind); ma.method = SwpMethodId(a.method); ma.note = WToUtf8(a.note);
        for (const auto& e : a.exes) ma.exes.push_back(WToUtf8(e));
        if (a.method == SwpMethod::NotRestorable) { res.ok = true; res.message = a.note; rep.apps.push_back(res); man.apps.push_back(std::move(ma)); continue; }
        const std::wstring adir = set + L"\\" + Utf8ToW(a.id); EnsureDir(adir); bool failed = false; int idx = 0;
        for (const SwpTarget& t : a.targets) {
            talk(L"Compressing " + a.name + L": " + t.token + L"\\" + t.rel);
            const std::wstring fname = std::wstring(t.program ? L"program" : t.token == L"%ProgramData%" ? L"programdata" : t.token == L"%AppData%" ? L"roaming" : L"local") + L"-" + std::to_wstring(++idx) + L".zip";
            const std::wstring zip = adir + L"\\" + fname;
            const int rc = be.archive ? be.archive(t.path, zip, SwpTarExcludes()) : 99;
            if ((rc != 0 && rc != 1) || !FileExists(zip)) { res.message = L"Could not compress " + t.token + L"\\" + t.rel + L"."; failed = true; break; }
            std::vector<std::string> names; if (!be.list || !be.list(zip, names)) { DeleteFileW(zip.c_str()); res.message = L"The archive of " + t.rel + L" could not be read back."; failed = true; break; }
            if (SwpAuditNames(names) > 0) { DeleteFileW(zip.c_str()); res.message = L"The archive of " + t.rel + L" contained files that must never be copied; it was removed."; failed = true; break; }
            SwpArtifact ar; ar.type = "files"; ar.token = t.token; ar.rel = t.rel; ar.file = Utf8ToW(a.id) + L"\\" + fname; ar.partial = rc == 1;
            if (!AcbHashFile(zip, ar.size, ar.sha256)) { res.message = L"The archive could not be checked."; failed = true; break; }
            if (rc == 1) { res.partial = true; rep.notes.push_back(a.name + L": some files in " + t.rel + L" were in use and were not copied."); }
            res.bytes += ar.size; ++res.parts; ma.arts.push_back(std::move(ar));
        }
        for (size_t k = 0; !failed && k < a.regKeys.size(); ++k) {
            talk(L"Exporting registry of " + a.name + L": " + a.regKeys[k]);
            const std::wstring fname = L"registry-" + std::to_wstring(k + 1) + L".reg", f = adir + L"\\" + fname;
            if (!be.regExport || !be.regExport(a.regKeys[k], f) || !FileExists(f)) { rep.notes.push_back(a.name + L": the registry key " + a.regKeys[k] + L" could not be exported and was skipped."); continue; }
            SwpArtifact ar; ar.type = "reg"; ar.key = a.regKeys[k]; ar.file = Utf8ToW(a.id) + L"\\" + fname;
            if (!AcbHashFile(f, ar.size, ar.sha256)) { rep.notes.push_back(a.name + L": a registry export could not be checked and was skipped."); DeleteFileW(f.c_str()); continue; }
            res.bytes += ar.size; ++res.parts; ma.arts.push_back(std::move(ar));
        }
        res.ok = !failed && res.parts > 0; if (res.ok && res.message.empty()) res.message = res.partial ? L"Backed up (some files were in use)." : L"Backed up.";
        if (!res.ok && res.message.empty()) { res.message = L"Nothing to back up for this program."; res.skipped = true; }   // 3.0.2: nothing to copy is a skip, not a failure
        rep.apps.push_back(res); if (res.ok) man.apps.push_back(std::move(ma));
    }
    if (extraRegistry && !(cancel && cancel->load())) {
        const std::wstring rdir = set + L"\\Registry"; EnsureDir(rdir);
        struct K { const wchar_t* key; const wchar_t* f; }; const K ks[] = {{L"HKEY_LOCAL_MACHINE\\SOFTWARE", L"HKLM-SOFTWARE.reg"}, {L"HKEY_CURRENT_USER\\Software", L"HKCU-Software.reg"}};
        bool any = false;
        for (const K& k : ks) { talk(std::wstring(L"Exporting ") + k.key + L" (reference)"); if (be.regExport && be.regExport(k.key, rdir + L"\\" + k.f)) any = true; else rep.notes.push_back(std::wstring(L"The reference export of ") + k.key + L" failed (administrator rights may be needed)."); }
        if (any) {
            const std::wstring zip = set + L"\\Registry-reference.zip"; const int rc = be.archive ? be.archive(rdir, zip, {}) : 99;
            if (rc == 0 || rc == 1) { SwpArtifact ar; ar.type = "reg-reference"; ar.key = L"HKLM\\SOFTWARE and HKCU\\Software"; ar.file = L"Registry-reference.zip"; if (AcbHashFile(zip, ar.size, ar.sha256)) man.extra.push_back(ar); }
            else rep.notes.push_back(L"The reference registry export could not be compressed.");
        }
        { std::error_code ec; std::filesystem::remove_all(rdir, ec); }
    }
    const std::string mj = SwpBuildManifest(man);
    if (!WriteAtomic(set + L"\\manifest.json", reinterpret_cast<const uint8_t*>(mj.data()), mj.size())) { rep.error = L"The manifest could not be written."; return rep; }
    SwpManifest back; std::wstring perr; if (!SwpParseManifest(ReadText(set + L"\\manifest.json"), back, perr)) { rep.error = L"The manifest failed its own check: " + perr; return rep; }
    for (const auto& a : back.apps) for (const auto& ar : a.arts) if (!SwpHashOk(set + L"\\" + ar.file, ar)) { rep.error = L"A written file does not match its SHA-256 (" + ar.file + L")."; return rep; }
    rep.ok = true; return rep;
}

// ---- restore
struct SwpRestoreOptions { bool overwriteNewer = false; };
struct SwpRestoreReport { bool ok = false; std::wstring error; int filesRestored = 0, filesSame = 0, filesKept = 0, regImported = 0; std::vector<std::wstring> notes; };

// Only keys the backup recorded may be imported; deleting syntax and other roots are refused.
inline bool SwpRegFileOk(const std::wstring& file, const std::wstring& key, std::wstring& why) {
    std::vector<uint8_t> raw; if (!ReadAll(file, raw) || raw.size() < 4) { why = L"The registry export cannot be read."; return false; }
    std::wstring t;
    if (raw[0] == 0xFF && raw[1] == 0xFE) t.assign(reinterpret_cast<const wchar_t*>(raw.data() + 2), (raw.size() - 2) / 2); else t = Utf8ToW(std::string(raw.begin(), raw.end()));
    std::wstring line; bool any = false;
    for (size_t i = 0; i <= t.size(); ++i) {
        if (i == t.size() || t[i] == L'\n') {
            while (!line.empty() && (line.back() == L'\r' || line.back() == L' ')) line.pop_back();
            if (!line.empty() && line[0] == L'[') {
                if (line.size() > 1 && line[1] == L'-') { why = L"The registry export contains a delete instruction."; return false; }
                const std::wstring k = line.substr(1, line.size() >= 2 ? line.size() - 2 : 0);
                if (_wcsnicmp(k.c_str(), key.c_str(), key.size()) != 0 || (k.size() > key.size() && k[key.size()] != L'\\')) { why = L"The registry export names a key outside the recorded one: " + k; return false; }
                any = true;
            }
            line.clear();
        } else line += t[i];
    }
    if (!any) { why = L"The registry export holds no keys."; return false; }
    return true;
}
inline void SwpSafeRemoveAll(const std::wstring& dir) { std::error_code ec; std::filesystem::remove_all(dir, ec); }

// Merge: new files are copied; identical files skipped; a file that is NEWER here than the backup is kept (unless told otherwise); a replaced file is saved as ".ankh-before".
inline bool SwpMerge(const std::wstring& staging, const std::wstring& liveRoot, bool overwriteNewer, SwpRestoreReport& rep, std::wstring& err) {
    bool ok = true; EnsureDir(liveRoot);
    SwpWalk(staging, L"", 0, [&](const std::wstring& rel, bool isDir, uint64_t) {
        if (!ok) return;
        const std::wstring src = staging + L"\\" + rel, live = liveRoot + L"\\" + rel;
        if (isDir) { EnsureDir(live); return; }
        if (!SwpRelSafe(rel)) { ok = false; err = L"An unsafe path was found in the backup."; return; }
        uint64_t ss = 0; std::string sh; if (!AcbHashFile(src, ss, sh)) { ok = false; err = L"A backed-up file could not be read: " + rel; return; }
        if (FileExists(live)) {
            uint64_t ls = 0; std::string lh; if (AcbHashFile(live, ls, lh) && lh == sh) { ++rep.filesSame; return; }
            std::error_code e1, e2; const auto lt = std::filesystem::last_write_time(live, e1), bt = std::filesystem::last_write_time(src, e2);
            if (!overwriteNewer && !e1 && !e2 && lt > bt) { ++rep.filesKept; return; }
            if (!CopyFileW(live.c_str(), (live + L".ankh-before").c_str(), FALSE)) { ok = false; err = L"The current file could not be saved first: " + rel; return; }
        } else EnsureDir(DirOf(live));
        if (!CopyFileW(src.c_str(), live.c_str(), FALSE)) { ok = false; err = L"A file could not be restored: " + rel; return; }
        uint64_t cs = 0; std::string ch; if (!AcbHashFile(live, cs, ch) || ch != sh) { ok = false; err = L"A restored file does not match its SHA-256: " + rel; return; }
        ++rep.filesRestored;
    });
    return ok;
}

inline SwpRestoreReport SwpRestoreApp(const std::wstring& setDir, const SwpManApp& app, const SwpRoots& roots, const SwpBackend& be, const SwpRestoreOptions& opt,
                                      const std::function<void(const std::wstring&)>& say = {}) {
    SwpRestoreReport rep; const auto talk = [&](const std::wstring& s) { if (say) say(s); };
    const std::wstring name = Utf8ToW(app.name);
    if (app.arts.empty()) { rep.error = name + L" has nothing stored."; return rep; }
    for (const auto& ar : app.arts) if (!SwpHashOk(setDir + L"\\" + ar.file, ar)) { rep.error = L"A stored file of " + name + L" does not match its SHA-256 (" + ar.file + L"); nothing was changed."; return rep; }
    if (be.isRunning) for (const auto& e : app.exes) if (be.isRunning(Utf8ToW(e).c_str())) { rep.error = name + L" is running (" + Utf8ToW(e) + L"). Close it and try again; nothing was changed."; return rep; }
    for (const auto& ar : app.arts) {
        if (ar.type == "files") {
            talk(L"Restoring " + name + L": " + ar.token + L"\\" + ar.rel);
            const std::wstring base = SwpRootFor(roots, ar.token); if (base.empty()) { rep.error = L"Unknown location " + ar.token; return rep; }
            const std::wstring staging = setDir + L"\\" + Utf8ToW(app.id) + L"\\_staging"; SwpSafeRemoveAll(staging); EnsureDir(staging);
            std::vector<std::string> names; if (!be.list || !be.list(setDir + L"\\" + ar.file, names) || SwpAuditNames(names) > 0) { SwpSafeRemoveAll(staging); rep.error = L"The stored archive of " + ar.rel + L" has unsafe contents; it was not extracted."; return rep; }
            if (!be.extract || !be.extract(setDir + L"\\" + ar.file, staging)) { SwpSafeRemoveAll(staging); rep.error = L"The archive of " + ar.rel + L" could not be extracted."; return rep; }
            std::wstring err; const bool ok = SwpMerge(staging, base + L"\\" + ar.rel, opt.overwriteNewer, rep, err);
            SwpSafeRemoveAll(staging); if (!ok) { rep.error = err; return rep; }
        } else if (ar.type == "reg") {
            talk(L"Importing registry: " + ar.key);
            std::wstring why; if (!SwpRegFileOk(setDir + L"\\" + ar.file, ar.key, why)) { rep.error = why; return rep; }
            if (!be.regImport || !be.regImport(setDir + L"\\" + ar.file)) { rep.error = L"The registry key " + ar.key + L" could not be imported (administrator rights may be needed)."; return rep; }
            ++rep.regImported;
        }
    }
    if (SwpParseMethod(app.method) == SwpMethod::ReinstallThenData) rep.notes.push_back(name + L": install the program first (Apps Manager > updates, or winget); its settings were put back.");
    rep.ok = true; return rep;
}

// ---- the live backend: Windows' own zip engine (the one inside tar.exe, called in-process: tar.exe itself cannot handle every name) and reg.exe
inline std::wstring SwpSys32(const wchar_t* exe) { return KnownFolder(FOLDERID_System) + L"\\" + exe; }
inline SwpBackend SwpLiveBackend() {
    SwpBackend b;
    b.archive = [](const std::wstring& src, const std::wstring& zip, const std::vector<std::string>& ex) -> int {
        if (kTestBuild) { TestRefused(L"archive " + src); return 99; }
        std::function<bool(const std::wstring&)> skip; if (!ex.empty()) skip = [](const std::wstring& rel) { return SwpExcluded(rel); };
        return SwzCreate(src, zip, skip); };
    b.list = [](const std::wstring& zip, std::vector<std::string>& names) {
        names.clear(); if (kTestBuild) { TestRefused(L"list " + zip); return false; }
        return SwzRead(zip, [&](const SwzEntry& e, const std::function<intptr_t(void*, size_t)>&) { names.push_back(e.name); return true; }); };
    b.extract = [](const std::wstring& zip, const std::wstring& dest) {
        if (kTestBuild) { TestRefused(L"extract " + zip); return false; }
        return SwzExtract(zip, dest, [](const std::string& name, std::wstring& rel) { rel = SwpEntryRel(name); return rel.empty() || SwpEntryAllowed(rel); }); };
    b.regExport = [](const std::wstring& key, const std::wstring& file) { DeleteFileW(file.c_str()); return Run(SwpSys32(L"reg.exe"), L"export \"" + key + L"\" \"" + file + L"\" /y", true, 1800000) == 0; };
    b.regImport = [](const std::wstring& file) { return Run(SwpSys32(L"reg.exe"), L"import \"" + file + L"\"", true, 600000) == 0; };
    b.regExists = [](const std::wstring& key) {
        const bool cu = key.compare(0, 18, L"HKEY_CURRENT_USER\\") == 0; const bool lm = key.compare(0, 19, L"HKEY_LOCAL_MACHINE\\") == 0; if (!cu && !lm) return false;
        return RegKeyExists(cu ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE, key.substr(cu ? 18 : 19)); };
    b.isRunning = [](const wchar_t* exe) { return ProcessRunning(exe); };
    return b;
}

// ---- finding saved sets
struct SwpSetInfo { std::wstring name, path, why, created; bool valid = false; SwpManifest man; };
inline std::vector<SwpSetInfo> SwpListSets(const std::wstring& parent, size_t maxCount = 8) {
    std::vector<SwpSetInfo> out; if (!DirExists(parent)) return out;
    std::vector<std::wstring> names = ListDir(parent, true, L"AnkhCore-Software-*");
    std::sort(names.begin(), names.end(), [](const std::wstring& a, const std::wstring& b) { return Lower(a) > Lower(b); });
    for (const auto& n : names) { if (out.size() >= maxCount) break; SwpSetInfo i; i.name = n; i.path = parent + L"\\" + n; i.valid = SwpParseManifest(ReadText(i.path + L"\\manifest.json"), i.man, i.why); i.created = Utf8ToW(i.man.created); out.push_back(std::move(i)); }
    return out;
}

}  // namespace ak
