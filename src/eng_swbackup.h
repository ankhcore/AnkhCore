// eng_swbackup.h - 3.0 Installed Software Backup & Restore, Phase 1 (spec S-01..S-14, section 6 of RELEASE_3.0_STABLE_UPDATED.txt).
//
// What it is: a verified record of the installed programs (name, publisher, version, how each one can come back), and a restore PLAN that compares the
// record with the programs installed now. What it is NOT: a copy of programs, installers, licences, services, drivers or program data.
// Pure over plain structs and strings, so tests run without touching the registry; the page builds the SwApp list from the real inventory.
#pragma once
#include "base.h"
#include "install.h"
#include "json_min.h"

namespace ak {

// How a program can come back (spec section 6 categories).
enum class SwKind { Installer = 0, Portable, Store, ServiceDriver, MachineBound, Protected };
inline const char* SwKindId(SwKind k) {
    switch (k) { case SwKind::Installer: return "installer"; case SwKind::Portable: return "portable"; case SwKind::Store: return "store";
                 case SwKind::ServiceDriver: return "service-driver"; case SwKind::MachineBound: return "machine-bound"; default: return "protected"; }
}
inline SwKind SwParseKind(const std::string& s) {
    for (int i = 0; i < 6; ++i) if (s == SwKindId(static_cast<SwKind>(i))) return static_cast<SwKind>(i);
    return SwKind::Protected;   // unknown text is treated as the most cautious category
}
inline const wchar_t* SwKindLabel(SwKind k) {
    switch (k) {
    case SwKind::Installer:     return L"Installer program: can be reinstalled; its own data is not included";
    case SwKind::Portable:      return L"Portable program: must be copied by hand; not included";
    case SwKind::Store:         return L"Microsoft Store app: reinstall from the Store; data is protected";
    case SwKind::ServiceDriver: return L"Driver, runtime or service: not restored by AnkhCore";
    case SwKind::MachineBound:  return L"Licence or machine-bound: sign in or activate again; not restored";
    default:                    return L"Windows or protected component: never restored";
    }
}
// Only these two can be reinstalled without the person doing it by hand.
inline bool SwReinstallable(SwKind k) { return k == SwKind::Installer || k == SwKind::Store; }

struct SwApp { std::wstring name, publisher, version; bool store = false, userHive = false; std::wstring locationClass; };   // locationClass: program-files | user-profile | other | unknown (never a real path)

inline bool SwHas(const std::wstring& hay, const wchar_t* needle) { return Lower(hay).find(needle) != std::wstring::npos; }

// Cautious by design: anything that looks like a driver/runtime/licence-bound/Windows part is NOT offered for reinstall.
inline SwKind SwClassify(const SwApp& a) {
    const std::wstring& n = a.name;
    if (SwHas(a.publisher, L"microsoft") && (SwHas(n, L"windows") || SwHas(n, L"edge") || SwHas(n, L"webview2") || SwHas(n, L"defender") || SwHas(n, L"update health")))
        return SwKind::Protected;
    if (a.store) return SwKind::Store;
    for (const wchar_t* k : {L"driver", L"redistributable", L"runtime", L"visual c++", L".net", L"chipset", L"firmware", L"bios", L"directx", L"vcredist", L"pawnio", L"service pack"})
        if (SwHas(n, k)) return SwKind::ServiceDriver;
    for (const wchar_t* k : {L"nvidia", L"realtek", L"intel(r)", L"amd software"})
        if (SwHas(n, k) || SwHas(a.publisher, k)) return SwKind::ServiceDriver;
    for (const wchar_t* k : {L"antivirus", L"security", L"vpn", L"office", L"adobe", L"autodesk", L"vmware", L"kaspersky", L"norton", L"mcafee", L"licen"})
        if (SwHas(n, k) || SwHas(a.publisher, k)) return SwKind::MachineBound;
    return SwKind::Installer;
}

inline const std::vector<std::string>& SwExclusions() {
    static const std::vector<std::string> v = {
        "Program files, installers and downloaded setup files are not copied.",
        "Program data, settings, saves and profiles of other programs are not included (no application data map yet).",
        "Licences, activation, passwords and sign-ins are not included.",
        "Drivers, services and Windows components are never restored.",
        "Microsoft Store app data is protected by Windows and is not included.",
        "Portable programs are not found automatically; copy their folders yourself."};
    return v;
}

struct SwEntry { std::string name, publisher, version, kind, location; };
struct SwBackup { std::string created, appVersion, entriesSha256; std::vector<SwEntry> entries; };

// The text the integrity hash covers: the entries only, in their stored order, one per line.
inline std::string SwEntriesText(const std::vector<SwEntry>& es) {
    std::string t;
    for (const SwEntry& e : es) t += e.name + "\t" + e.publisher + "\t" + e.version + "\t" + e.kind + "\t" + e.location + "\n";
    return t;
}
inline SwBackup SwMakeBackup(const std::vector<SwApp>& apps, const std::string& created, const std::string& appVersion) {
    SwBackup b; b.created = created; b.appVersion = appVersion;
    std::vector<SwApp> s = apps;
    std::sort(s.begin(), s.end(), [](const SwApp& x, const SwApp& y) { return Lower(x.name) < Lower(y.name); });
    for (const SwApp& a : s) {
        if (a.name.empty()) continue;
        b.entries.push_back({WToUtf8(a.name), WToUtf8(a.publisher), WToUtf8(a.version), SwKindId(SwClassify(a)),
                             a.locationClass.empty() ? "unknown" : WToUtf8(a.locationClass)});
    }
    const std::string t = SwEntriesText(b.entries);
    b.entriesSha256 = Sha256Hex(reinterpret_cast<const uint8_t*>(t.data()), t.size());
    return b;
}
inline std::string SwBuildJson(const SwBackup& b) {
    const auto q = [](const std::string& s) { return "\"" + JsonEsc(s) + "\""; };
    std::string j = "{\r\n  \"format\": \"ankhcore-software-backup\",\r\n  \"version\": 1,\r\n  \"created\": " + q(b.created) + ",\r\n  \"appVersion\": " + q(b.appVersion) +
                    ",\r\n  \"entriesSha256\": " + q(b.entriesSha256) + ",\r\n  \"notIncluded\": [";
    const auto& ex = SwExclusions();
    for (size_t i = 0; i < ex.size(); ++i) j += std::string(i ? ", " : "") + q(ex[i]);
    j += "],\r\n  \"programs\": [";
    for (size_t i = 0; i < b.entries.size(); ++i) {
        const SwEntry& e = b.entries[i];
        j += std::string(i ? "," : "") + "\r\n    { \"name\": " + q(e.name) + ", \"publisher\": " + q(e.publisher) + ", \"version\": " + q(e.version) +
             ", \"kind\": " + q(e.kind) + ", \"location\": " + q(e.location) + " }";
    }
    return j + "\r\n  ]\r\n}\r\n";
}
// Refuses anything that is not our format, has a wrong version, or whose entries no longer match their hash (edited or damaged).
inline bool SwParseJson(const std::string& text, SwBackup& out, std::wstring& err) {
    out = SwBackup{};
    JVal r;
    if (!JsonParse(text, r) || !r.Is(JVal::Obj)) { err = L"The file is not valid JSON."; return false; }
    const JVal* f = r.Get("format");
    if (!f || !f->Is(JVal::Str) || f->s != "ankhcore-software-backup") { err = L"The file is not an AnkhCore software backup."; return false; }
    uint64_t v = 0;
    if (!r.Get("version") || !r.Get("version")->AsUInt(v) || v != 1) { err = L"This software backup was made by a different version and is not supported."; return false; }
    const auto str = [&](const JVal& o, const char* k, std::string& d) { const JVal* x = o.Get(k); if (!x || !x->Is(JVal::Str)) return false; d = x->s; return true; };
    if (!str(r, "created", out.created) || !str(r, "appVersion", out.appVersion) || !str(r, "entriesSha256", out.entriesSha256)) { err = L"The software backup is incomplete."; return false; }
    const JVal* arr = r.Get("programs");
    if (!arr || !arr->Is(JVal::Arr)) { err = L"The software backup has no programs list."; return false; }
    for (const JVal& it : arr->a) {
        SwEntry e;
        if (!it.Is(JVal::Obj) || !str(it, "name", e.name) || e.name.empty() || !str(it, "publisher", e.publisher) || !str(it, "version", e.version) || !str(it, "kind", e.kind) || !str(it, "location", e.location)) {
            err = L"A program entry in the software backup is damaged."; return false;
        }
        out.entries.push_back(std::move(e));
    }
    const std::string t = SwEntriesText(out.entries);
    if (Sha256Hex(reinterpret_cast<const uint8_t*>(t.data()), t.size()) != out.entriesSha256) { err = L"The software backup does not match its checksum (it was changed or damaged)."; out = SwBackup{}; return false; }
    return true;
}

// ---- restore plan
enum class SwAction { AlreadyThere = 0, KeepNewer, ReinstallAvailable, StoreReinstall, Manual, NeverRestored };
struct SwPlanItem { std::string name, backupVersion, installedVersion, kind; SwAction action = SwAction::Manual; };
struct SwPlan { std::vector<SwPlanItem> items; int already = 0, keepNewer = 0, reinstall = 0, store = 0, manual = 0, never = 0; };

// Dotted numeric comparison: -1, 0, 1; "unknown" when either side has no digits.
inline int SwCompareVersion(const std::string& a, const std::string& b, bool* known = nullptr) {
    const auto parts = [](const std::string& s) { std::vector<unsigned long long> p; unsigned long long cur = 0; bool in = false;
        for (char c : s) { if (c >= '0' && c <= '9') { cur = cur * 10 + (c - '0'); in = true; } else if (in) { p.push_back(cur); cur = 0; in = false; if (c != '.') break; } }
        if (in) p.push_back(cur); return p; };
    auto pa = parts(a), pb = parts(b);
    if (known) *known = !pa.empty() && !pb.empty();
    if (pa.empty() || pb.empty()) return 0;
    const size_t n = std::max(pa.size(), pb.size()); pa.resize(n, 0); pb.resize(n, 0);
    for (size_t i = 0; i < n; ++i) if (pa[i] != pb[i]) return pa[i] < pb[i] ? -1 : 1;
    return 0;
}

// Never downgrades: a newer installed version is kept. A missing program is reinstallable only for the two kinds that can be.
inline SwPlan SwMakePlan(const SwBackup& b, const std::vector<SwApp>& installedNow) {
    SwPlan p;
    for (const SwEntry& e : b.entries) {
        SwPlanItem it; it.name = e.name; it.backupVersion = e.version; it.kind = e.kind;
        const SwKind k = SwParseKind(e.kind);
        const SwApp* found = nullptr;
        for (const SwApp& a : installedNow) if (WToUtf8(Lower(a.name)) == WToUtf8(Lower(Utf8ToW(e.name)))) { found = &a; break; }
        if (k == SwKind::Protected || k == SwKind::ServiceDriver) { it.action = SwAction::NeverRestored; if (found) it.installedVersion = WToUtf8(found->version); }
        else if (found) {
            it.installedVersion = WToUtf8(found->version);
            bool known = false; const int c = SwCompareVersion(e.version, it.installedVersion, &known);
            it.action = (known && c > 0) ? SwAction::Manual : (known && c < 0) ? SwAction::KeepNewer : SwAction::AlreadyThere;   // backed-up version is newer than installed: do not auto-change, say so
        }
        else if (k == SwKind::Store) it.action = SwAction::StoreReinstall;
        else if (k == SwKind::Installer) it.action = SwAction::ReinstallAvailable;
        else it.action = SwAction::Manual;
        switch (it.action) { case SwAction::AlreadyThere: ++p.already; break; case SwAction::KeepNewer: ++p.keepNewer; break; case SwAction::ReinstallAvailable: ++p.reinstall; break;
                             case SwAction::StoreReinstall: ++p.store; break; case SwAction::Manual: ++p.manual; break; default: ++p.never; }
        p.items.push_back(std::move(it));
    }
    return p;
}
inline const wchar_t* SwActionLabel(SwAction a) {
    switch (a) { case SwAction::AlreadyThere: return L"Already installed";   case SwAction::KeepNewer: return L"Newer version installed (kept)";
                 case SwAction::ReinstallAvailable: return L"Missing: reinstall";   case SwAction::StoreReinstall: return L"Missing: get it from the Store";
                 case SwAction::Manual: return L"Needs you (manual)";               default: return L"Not restored"; }
}
// A plain-text report of the plan, for the person to keep. It states what is not restored; it never says "complete".
inline std::string SwPlanReport(const SwBackup& b, const SwPlan& p) {
    std::string t = "AnkhCore software restore plan\r\nBackup created: " + b.created + " (AnkhCore " + b.appVersion + ")\r\n\r\n";
    t += "Already installed: " + std::to_string(p.already) + "\r\nNewer version installed (kept): " + std::to_string(p.keepNewer) + "\r\nMissing, can be reinstalled: " + std::to_string(p.reinstall) +
         "\r\nMissing, from the Microsoft Store: " + std::to_string(p.store) + "\r\nNeeds you: " + std::to_string(p.manual) + "\r\nNot restored: " + std::to_string(p.never) + "\r\n\r\n";
    for (const SwPlanItem& i : p.items) t += WToUtf8(SwActionLabel(i.action)) + "  |  " + i.name + "  |  backup " + i.backupVersion + (i.installedVersion.empty() ? "" : "  |  installed " + i.installedVersion) + "\r\n";
    t += "\r\nNot included in this backup:\r\n";
    for (const std::string& e : SwExclusions()) t += " - " + e + "\r\n";
    return t;
}

inline std::wstring SwDir(const std::wstring& backupDir) { return backupDir + L"\\Software"; }
inline std::wstring SwFileName(const std::wstring& stamp) { return L"Software-" + stamp + L".json"; }

struct SwFileInfo { std::wstring name, path; int count = 0; std::wstring created; bool valid = false; std::wstring why; };
inline std::vector<SwFileInfo> SwListFiles(const std::wstring& dir, size_t maxCount = 6) {
    std::vector<SwFileInfo> out;
    if (!DirExists(dir)) return out;
    std::vector<std::wstring> names = ListDir(dir, false, L"Software-*.json");
    std::sort(names.begin(), names.end(), [](const std::wstring& a, const std::wstring& b) { return Lower(a) > Lower(b); });
    for (const std::wstring& n : names) {
        if (out.size() >= maxCount) break;
        SwFileInfo i; i.name = n; i.path = dir + L"\\" + n;
        SwBackup b; i.valid = SwParseJson(ReadText(i.path), b, i.why);
        i.count = static_cast<int>(b.entries.size()); i.created = Utf8ToW(b.created);
        out.push_back(i);
    }
    return out;
}
// Saves one backup file atomically and reads it back through the verifier before saying it worked.
inline bool SwSave(const std::wstring& dir, const std::wstring& stamp, const SwBackup& b, std::wstring& pathOut, std::wstring& err) {
    EnsureDir(dir);
    pathOut = dir + L"\\" + SwFileName(stamp);
    const std::string j = SwBuildJson(b);
    if (!WriteAtomic(pathOut, reinterpret_cast<const uint8_t*>(j.data()), j.size())) { err = L"The file could not be written."; return false; }
    SwBackup back; if (!SwParseJson(ReadText(pathOut), back, err)) { DeleteFileW(pathOut.c_str()); return false; }
    if (back.entries.size() != b.entries.size()) { DeleteFileW(pathOut.c_str()); err = L"The saved file does not match what was written."; return false; }
    return true;
}

}  // namespace ak
