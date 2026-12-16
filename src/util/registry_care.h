// AnkhCore 3.1 System Care - Registry Care. Deliberately narrow: uninstall entries, startup entries and App Paths of programs
// that are provably gone. No file association, COM, service, driver or boot cleaning.
//   - A missing file alone proves nothing: removable, network and unplugged drives, Windows Installer products, entries run
//     through a host program (rundll32, cmd...) and anything that cannot be checked are left out.
//   - Nothing is selected for the user. Before anything is removed the whole key (every value, sub-key and its security) is
//     saved, read back and compared. The removal is recorded in AnkhCore's change journal, so the normal Undo restores it.
//   - Only the listed locations can be changed, and registry links are never followed.
#pragma once
#include "util_core.h"
#include "duplicate_finder.h"
#include <sddl.h>

namespace ak::util {

enum class RegIssueKind { Uninstall, Startup, AppPath };
inline const wchar_t* RegKindName(RegIssueKind k) { return k == RegIssueKind::Uninstall ? L"Uninstall entry" : k == RegIssueKind::Startup ? L"Startup entry" : L"Application path"; }
struct RegLocation { RegIssueKind kind = RegIssueKind::Uninstall; HKEY root = HKEY_CURRENT_USER; std::wstring path; REGSAM view = KEY_WOW64_64KEY; };
inline const wchar_t* HiveName(HKEY h) { return h == HKEY_LOCAL_MACHINE ? L"HKLM" : L"HKCU"; }
inline std::wstring RegDisplayPath(HKEY root, const std::wstring& path, REGSAM view) {
    return std::wstring(HiveName(root)) + L"\\" + path + (view == KEY_WOW64_32KEY ? L"  (32-bit)" : L"");
}
inline std::vector<RegLocation> DefaultRegLocations() {
    const std::wstring base = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\";
    std::vector<RegLocation> v;
    auto add = [&](RegIssueKind k, const std::wstring& path, bool both32) {
        v.push_back({ k, HKEY_LOCAL_MACHINE, path, KEY_WOW64_64KEY });
        if (both32) v.push_back({ k, HKEY_LOCAL_MACHINE, path, KEY_WOW64_32KEY });
        v.push_back({ k, HKEY_CURRENT_USER, path, KEY_WOW64_64KEY });
    };
    add(RegIssueKind::Uninstall, base + L"Uninstall", true);
    add(RegIssueKind::Startup, base + L"Run", true);
    add(RegIssueKind::Startup, base + L"RunOnce", true);
    add(RegIssueKind::AppPath, base + L"App Paths", false);   // shared between the 32- and 64-bit views
    return v;
}

// ---------------------------------------------------------------- is the program really gone?
enum class TargetState { Present, Missing, Unverifiable };
// Missing only on a fixed drive that is there now, and only when Windows says "not found" (never "access denied").
inline TargetState CheckTarget(const std::wstring& path) {
    if (path.size() < 4 || path[1] != L':' || path[2] != L'\\' || !iswalpha(path[0]) || path.find(L'%') != std::wstring::npos) return TargetState::Unverifiable;
    if (GetDriveTypeW(path.substr(0, 3).c_str()) != DRIVE_FIXED) return TargetState::Unverifiable;
    if (Lower(path).find(L"\\windowsapps\\") != std::wstring::npos) return TargetState::Unverifiable;
    if (GetFileAttributesW(Long(path).c_str()) != INVALID_FILE_ATTRIBUTES) return TargetState::Present;
    const DWORD e = GetLastError();
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? TargetState::Missing : TargetState::Unverifiable;
}
inline std::wstring TrimQuotes(std::wstring s) {
    while (!s.empty() && iswspace(s.back())) s.pop_back();
    while (!s.empty() && iswspace(s.front())) s.erase(s.begin());
    if (s.size() > 1 && s.front() == L'"' && s.back() == L'"') s = s.substr(1, s.size() - 2);
    return s;
}
// The program a command line starts. Empty when that cannot be told for certain.
inline std::wstring ExtractExePath(const std::wstring& command) {
    std::wstring s = Expand(command);
    while (!s.empty() && iswspace(s.front())) s.erase(s.begin());
    if (s.empty()) return {};
    if (s.front() == L'"') {
        const size_t end = s.find(L'"', 1);
        return end == std::wstring::npos ? std::wstring() : s.substr(1, end - 1);
    }
    const std::wstring low = Lower(s);
    for (size_t at = low.find(L".exe"); at != std::wstring::npos; at = low.find(L".exe", at + 1)) {
        const size_t after = at + 4;
        if (after == low.size() || low[after] == L' ' || low[after] == L',') return s.substr(0, after);
    }
    return {};
}
// Programs that run something else: their command line, not their own file, decides what the entry is about.
inline bool IsHostProgram(const std::wstring& exe) {
    const std::wstring n = Lower(NameOf(exe));
    for (const wchar_t* h : { L"cmd.exe", L"powershell.exe", L"pwsh.exe", L"wscript.exe", L"cscript.exe", L"rundll32.exe", L"mshta.exe", L"msiexec.exe", L"explorer.exe", L"regsvr32.exe", L"conhost.exe", L"javaw.exe", L"java.exe", L"python.exe", L"pythonw.exe" })
        if (n == h) return true;
    return false;
}
inline bool FolderIsEmpty(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(Long(JoinPath(TrimSlash(dir), L"*")).c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE) return false;
    bool empty = true;
    do { const std::wstring n = fd.cFileName; if (n != L"." && n != L"..") { empty = false; break; } } while (FindNextFileW(f, &fd));
    FindClose(f);
    return empty;
}

// ---------------------------------------------------------------- native registry capture
struct RegVal { std::wstring name; DWORD type = REG_NONE; std::vector<uint8_t> data; };
struct RegKeyData { std::wstring rel, sddl; std::vector<RegVal> values; };   // rel: path below the captured key ("" = itself)
inline bool operator==(const RegVal& a, const RegVal& b) { return a.name == b.name && a.type == b.type && a.data == b.data; }
inline bool operator==(const RegKeyData& a, const RegKeyData& b) { return a.rel == b.rel && a.sddl == b.sddl && a.values == b.values; }
inline LONG RegOpenNoFollow(HKEY root, const std::wstring& path, REGSAM access, REGSAM view, HKEY* out) {
    return RegOpenKeyExW(root, path.c_str(), REG_OPTION_OPEN_LINK, access | view, out);
}
inline bool RegIsLink(HKEY k) {
    DWORD type = 0;
    return RegQueryValueExW(k, L"SymbolicLinkValue", nullptr, &type, nullptr, nullptr) == ERROR_SUCCESS && type == REG_LINK;
}
// Owner, group and permission list. (The audit list needs an extra privilege and is not saved.)
constexpr SECURITY_INFORMATION kRegSecurityParts = OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;
inline std::wstring RegSddl(HKEY k) {
    DWORD size = 0;
    RegGetKeySecurity(k, kRegSecurityParts, nullptr, &size);
    if (!size) return {};
    std::vector<uint8_t> sd(size);
    if (RegGetKeySecurity(k, kRegSecurityParts, sd.data(), &size) != ERROR_SUCCESS) return {};
    LPWSTR text = nullptr;
    if (!ConvertSecurityDescriptorToStringSecurityDescriptorW(sd.data(), SDDL_REVISION_1, kRegSecurityParts, &text, nullptr)) return {};
    const std::wstring s = text; LocalFree(text);
    return s;
}
inline bool RegReadValues(HKEY k, std::vector<RegVal>& out) {
    DWORD count = 0, nameMax = 0, dataMax = 0;
    if (RegQueryInfoKeyW(k, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &count, &nameMax, &dataMax, nullptr, nullptr) != ERROR_SUCCESS || dataMax > (16u << 20)) return false;
    std::vector<wchar_t> name(static_cast<size_t>(nameMax) + 2);
    std::vector<uint8_t> data(static_cast<size_t>(dataMax) + 2);
    for (DWORD i = 0; i < count; ++i) {
        DWORD n = static_cast<DWORD>(name.size()), d = static_cast<DWORD>(data.size()), type = 0;
        if (RegEnumValueW(k, i, name.data(), &n, nullptr, &type, data.data(), &d) != ERROR_SUCCESS) return false;
        out.push_back({ std::wstring(name.data(), n), type, std::vector<uint8_t>(data.begin(), data.begin() + d) });
    }
    std::sort(out.begin(), out.end(), [](const RegVal& a, const RegVal& b) { return Lower(a.name) < Lower(b.name); });
    return true;
}
inline bool RegChildNames(HKEY k, std::vector<std::wstring>& out) {
    for (DWORD i = 0;; ++i) {
        wchar_t name[256]; DWORD n = 256;
        const LONG rc = RegEnumKeyExW(k, i, name, &n, nullptr, nullptr, nullptr, nullptr);
        if (rc == ERROR_NO_MORE_ITEMS) break;
        if (rc != ERROR_SUCCESS) return false;
        out.emplace_back(name, n);
    }
    std::sort(out.begin(), out.end(), [](const std::wstring& a, const std::wstring& b) { return Lower(a) < Lower(b); });
    return true;
}
// The complete key, parents before children. False (with the reason) if ANY part cannot be saved: then nothing may be removed.
inline bool CaptureKey(HKEY root, const std::wstring& path, REGSAM view, std::vector<RegKeyData>& out, std::wstring& why, const std::wstring& rel = {}, int depth = 0) {
    if (depth > 32 || out.size() > 2000) { why = L"The key is unusually large."; return false; }
    HKEY k = nullptr;
    if (RegOpenNoFollow(root, rel.empty() ? path : path + L"\\" + rel, KEY_READ, view, &k) != ERROR_SUCCESS) { why = L"A part of the key cannot be read."; return false; }
    bool ok = false;
    RegKeyData d; d.rel = rel; d.sddl = RegSddl(k);
    std::vector<std::wstring> children;
    if (RegIsLink(k)) why = L"It is a link to another part of the registry.";
    else if (d.sddl.empty()) why = L"The key's security settings cannot be read.";
    else if (!RegReadValues(k, d.values) || !RegChildNames(k, children)) why = L"A part of the key cannot be read.";
    else ok = true;
    RegCloseKey(k);
    if (!ok) return false;
    out.push_back(std::move(d));
    for (const auto& c : children)
        if (!CaptureKey(root, path, view, out, why, rel.empty() ? c : rel + L"\\" + c, depth + 1)) return false;
    return true;
}

// ---------------------------------------------------------------- scan
struct RegFinding {
    RegIssueKind kind = RegIssueKind::Uninstall;
    HKEY root = HKEY_CURRENT_USER;
    REGSAM view = KEY_WOW64_64KEY;
    std::wstring keyPath;             // the key to remove, or the key holding the value
    std::wstring valueName;           // startup entries only
    bool isValue = false;
    std::wstring name, currentValue, reason;
    bool highConfidence = false;      // nothing is ever pre-selected; this only orders and labels the list
    std::wstring Path() const { return RegDisplayPath(root, keyPath, view); }
    std::wstring Confidence() const { return highConfidence ? L"High" : L"Medium"; }
    std::wstring Risk() const { return highConfidence ? L"Low" : L"Review first"; }
    std::wstring Recommendation() const { return highConfidence ? L"Remove (a backup is made first)" : L"Check it, then decide"; }
};
struct RegScanReport {
    std::vector<RegFinding> findings;
    size_t checked = 0, installerManaged = 0, unverifiable = 0;
    bool cancelled = false;
};
struct RegEnv {
    std::vector<RegLocation> locations;   // the only places that are read and the only places that can be changed
    std::wstring windowsDir;
    std::function<TargetState(const std::wstring&)> target;
};
inline RegEnv LiveRegEnv() { return { DefaultRegLocations(), WinDir(), CheckTarget }; }
inline std::wstring RegText(const std::vector<RegVal>& values, const wchar_t* name) {
    for (const auto& v : values)
        if (_wcsicmp(v.name.c_str(), name) == 0 && (v.type == REG_SZ || v.type == REG_EXPAND_SZ)) {
            std::wstring s(reinterpret_cast<const wchar_t*>(v.data.data()), v.data.size() / 2);
            const size_t z = s.find(L'\0'); if (z != std::wstring::npos) s.resize(z);
            return s;
        }
    return {};
}
inline DWORD RegNumber(const std::vector<RegVal>& values, const wchar_t* name) {
    for (const auto& v : values)
        if (_wcsicmp(v.name.c_str(), name) == 0 && v.type == REG_DWORD && v.data.size() >= 4) return *reinterpret_cast<const DWORD*>(v.data.data());
    return 0;
}
enum class RegVerdict { Healthy, Installer, Unverifiable, Gone };
// An executable an entry depends on: usable only if it is not part of Windows and not a host program.
inline RegVerdict JudgeProgram(const std::wstring& exe, const RegEnv& env) {
    if (exe.empty() || IsHostProgram(exe)) return RegVerdict::Unverifiable;
    if (!env.windowsDir.empty() && IsUnder(exe, env.windowsDir)) return RegVerdict::Healthy;
    const TargetState s = env.target(exe);
    return s == TargetState::Present ? RegVerdict::Healthy : s == TargetState::Missing ? RegVerdict::Gone : RegVerdict::Unverifiable;
}
inline RegVerdict JudgeUninstall(const std::vector<RegVal>& v, const RegEnv& env, RegFinding& f) {
    f.name = RegText(v, L"DisplayName");
    if (f.name.empty() || RegNumber(v, L"SystemComponent") || !RegText(v, L"ParentKeyName").empty() || !RegText(v, L"ReleaseType").empty()) return RegVerdict::Healthy;
    if (RegNumber(v, L"WindowsInstaller")) return RegVerdict::Installer;
    const std::wstring command = RegText(v, L"UninstallString");
    const std::wstring exe = ExtractExePath(command);
    if (!exe.empty() && Lower(NameOf(exe)) == L"msiexec.exe") return RegVerdict::Installer;
    const RegVerdict main = JudgeProgram(exe, env);
    if (main != RegVerdict::Gone) return main;
    // The uninstaller is gone. Everything else the entry points to must be gone too.
    size_t corroborating = 0;
    const std::wstring location = TrimQuotes(Expand(RegText(v, L"InstallLocation")));
    if (!location.empty()) {
        const TargetState s = env.target(TrimSlash(location));
        if (s == TargetState::Unverifiable) return RegVerdict::Unverifiable;
        if (s == TargetState::Present && !FolderIsEmpty(location)) return RegVerdict::Healthy;
        ++corroborating;
    }
    std::wstring icon = Expand(RegText(v, L"DisplayIcon"));
    const size_t comma = icon.find_last_of(L',');
    if (comma != std::wstring::npos && comma + 1 < icon.size() && (iswdigit(icon[comma + 1]) || icon[comma + 1] == L'-')) icon.resize(comma);
    icon = TrimQuotes(icon);
    if (!icon.empty()) {
        const TargetState s = env.target(icon);
        if (s == TargetState::Present) return RegVerdict::Healthy;
        if (s == TargetState::Missing && !SamePath(icon, exe)) ++corroborating;
    }
    const std::wstring quiet = ExtractExePath(RegText(v, L"QuietUninstallString"));
    if (!quiet.empty() && !IsHostProgram(quiet) && env.target(quiet) == TargetState::Present) return RegVerdict::Healthy;
    const std::wstring folder = ParentOf(exe);
    const bool folderGone = env.target(folder) == TargetState::Missing;
    f.highConfidence = corroborating >= 1 && folderGone;
    f.currentValue = command;
    f.reason = L"The uninstaller is missing" + std::wstring(!location.empty() ? L", the install folder is missing or empty" : L"") +
               (folderGone ? L" and its folder no longer exists." : L", but its folder still exists.");
    return RegVerdict::Gone;
}
inline RegVerdict JudgeTargetEntry(const std::wstring& command, const std::wstring& exe, const RegEnv& env, RegFinding& f, const wchar_t* what) {
    const RegVerdict v = JudgeProgram(exe, env);
    if (v != RegVerdict::Gone) return v;
    const bool folderGone = env.target(ParentOf(exe)) == TargetState::Missing;
    f.highConfidence = folderGone;
    f.currentValue = command;
    f.reason = std::wstring(what) + (folderGone ? L" is missing, and so is its folder." : L" is missing, but its folder still exists (an update may replace it).");
    return v;
}
inline void CountVerdict(RegScanReport& r, RegVerdict v, const RegFinding& f) {
    ++r.checked;
    if (v == RegVerdict::Gone) r.findings.push_back(f);
    else if (v == RegVerdict::Installer) ++r.installerManaged;
    else if (v == RegVerdict::Unverifiable) ++r.unverifiable;
}
// Reads only.
inline RegScanReport ScanRegistry(const RegEnv& env, const std::atomic<bool>* cancel = nullptr) {
    RegScanReport r;
    for (const auto& l : env.locations) {
        HKEY k = nullptr;
        if (RegOpenNoFollow(l.root, l.path, KEY_READ, l.view, &k) != ERROR_SUCCESS) continue;
        if (RegIsLink(k)) { RegCloseKey(k); continue; }
        RegFinding base; base.kind = l.kind; base.root = l.root; base.view = l.view;
        if (l.kind == RegIssueKind::Startup) {
            std::vector<RegVal> values;
            if (RegReadValues(k, values))
                for (const auto& v : values) {
                    if (Cancelled(cancel)) { r.cancelled = true; break; }
                    if (v.type != REG_SZ && v.type != REG_EXPAND_SZ) continue;
                    RegFinding f = base; f.keyPath = l.path; f.valueName = v.name; f.isValue = true; f.name = v.name;
                    const std::wstring command = RegText(values, v.name.c_str());
                    CountVerdict(r, JudgeTargetEntry(command, ExtractExePath(command), env, f, L"The program it starts"), f);
                }
        } else {
            std::vector<std::wstring> children;
            RegChildNames(k, children);
            for (const auto& name : children) {
                if (Cancelled(cancel)) { r.cancelled = true; break; }
                RegFinding f = base; f.keyPath = l.path + L"\\" + name; f.name = name;
                HKEY sub = nullptr;
                if (RegOpenNoFollow(l.root, f.keyPath, KEY_READ, l.view, &sub) != ERROR_SUCCESS) { ++r.unverifiable; continue; }
                std::vector<RegVal> values;
                const bool ok = !RegIsLink(sub) && RegReadValues(sub, values);
                RegCloseKey(sub);
                if (!ok) { ++r.unverifiable; continue; }
                if (l.kind == RegIssueKind::Uninstall) CountVerdict(r, JudgeUninstall(values, env, f), f);
                else {
                    const std::wstring command = RegText(values, L"");
                    if (command.empty()) continue;
                    CountVerdict(r, JudgeTargetEntry(command, TrimQuotes(Expand(command)), env, f, L"The registered program"), f);
                }
            }
        }
        RegCloseKey(k);
        if (r.cancelled) break;
    }
    std::stable_sort(r.findings.begin(), r.findings.end(), [](const RegFinding& a, const RegFinding& b) { return a.highConfidence > b.highConfidence; });
    return r;
}
// The location list is also the permission list: a key must be a direct child of a listed key, a value must sit in a listed startup key.
inline bool RegChangeAllowed(const RegEnv& env, RegIssueKind kind, HKEY root, REGSAM view, const std::wstring& keyPath, bool isValue) {
    if (isValue != (kind == RegIssueKind::Startup)) return false;
    for (const auto& l : env.locations) {
        if (l.kind != kind || l.root != root || l.view != view) continue;
        if (isValue) { if (_wcsicmp(keyPath.c_str(), l.path.c_str()) == 0) return true; }
        else if (keyPath.size() > l.path.size() + 1 && _wcsnicmp(keyPath.c_str(), (l.path + L"\\").c_str(), l.path.size() + 1) == 0 &&
                 keyPath.find(L'\\', l.path.size() + 1) == std::wstring::npos) return true;
    }
    return false;
}

// ---------------------------------------------------------------- backup file
struct RegBackupEntry {
    RegIssueKind kind = RegIssueKind::Uninstall;
    HKEY root = HKEY_CURRENT_USER;
    REGSAM view = KEY_WOW64_64KEY;
    std::wstring keyPath, valueName, name, reason;
    bool isValue = false;
    std::vector<RegKeyData> keys;     // for a value: one item holding just that value
};
struct RegBackup {
    std::wstring path, id, created, error;
    bool valid = false;
    std::vector<RegBackupEntry> entries;
};
inline std::wstring HexText(const std::wstring& s) { return Hex(reinterpret_cast<const uint8_t*>(s.data()), s.size() * 2); }
inline std::wstring UnhexText(const std::wstring& h) {
    const std::vector<uint8_t> b = Unhex(h);
    return std::wstring(reinterpret_cast<const wchar_t*>(b.data()), b.size() / 2);
}
inline std::string Sha256Bytes(const std::string& data) {
    UCHAR digest[32]{};
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) return {};
    const bool ok = BCryptHash(alg, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()), digest, 32) >= 0;
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok ? std::string(reinterpret_cast<char*>(digest), 32) : std::string();
}
// Lines: R id created | E kind hive view path isValue valueName name reason | K rel sddl | V name type data | H sha256
// Registry names may hold any character, so every name and datum is written as hex.
inline std::string SerializeRegBackup(const RegBackup& b) {
    std::wstring s = L"R\t" + b.id + L"\t" + b.created + L"\n";
    for (const auto& e : b.entries) {
        s += L"E\t" + std::to_wstring(static_cast<int>(e.kind)) + L"\t" + HiveName(e.root) + L"\t" + (e.view == KEY_WOW64_32KEY ? L"32" : L"64") + L"\t" +
             HexText(e.keyPath) + L"\t" + (e.isValue ? L"1" : L"0") + L"\t" + HexText(e.valueName) + L"\t" + HexText(e.name) + L"\t" + HexText(e.reason) + L"\n";
        for (const auto& k : e.keys) {
            s += L"K\t" + HexText(k.rel) + L"\t" + k.sddl + L"\n";
            for (const auto& v : k.values) s += L"V\t" + HexText(v.name) + L"\t" + std::to_wstring(v.type) + L"\t" + Hex(v.data.data(), v.data.size()) + L"\n";
        }
    }
    const std::string body = WToUtf8(s);
    const std::string digest = Sha256Bytes(body);
    return body + "H\t" + WToUtf8(HashHex(digest)) + "\n";
}
inline RegBackup ReadRegBackup(const std::wstring& path) {
    RegBackup b; b.path = path;
    std::vector<uint8_t> raw;
    if (!ReadAll(Long(path), raw)) { b.error = L"The backup cannot be read."; return b; }
    const std::string all(raw.begin(), raw.end());
    const size_t h = all.rfind("\nH\t");
    if (h == std::string::npos || all.back() != '\n') { b.error = L"The backup is incomplete."; return b; }
    const std::string body = all.substr(0, h + 1);
    const std::string stored = all.substr(h + 3, all.size() - h - 4);
    if (stored != WToUtf8(HashHex(Sha256Bytes(body)))) { b.error = L"The backup has been changed or damaged."; return b; }
    for (const auto& line : Split(Utf8ToW(body), L'\n')) {
        const auto f = Split(line, L'\t');
        if (f.size() == 3 && f[0] == L"R") { b.id = f[1]; b.created = f[2]; }
        else if (f.size() == 9 && f[0] == L"E") {
            RegBackupEntry e;
            e.kind = static_cast<RegIssueKind>(_wtoi(f[1].c_str()));
            e.root = f[2] == L"HKLM" ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
            e.view = f[3] == L"32" ? KEY_WOW64_32KEY : KEY_WOW64_64KEY;
            e.keyPath = UnhexText(f[4]); e.isValue = f[5] == L"1"; e.valueName = UnhexText(f[6]); e.name = UnhexText(f[7]); e.reason = UnhexText(f[8]);
            b.entries.push_back(std::move(e));
        } else if (f.size() == 3 && f[0] == L"K" && !b.entries.empty()) b.entries.back().keys.push_back({ UnhexText(f[1]), f[2], {} });
        else if (f.size() == 4 && f[0] == L"V" && !b.entries.empty() && !b.entries.back().keys.empty())
            b.entries.back().keys.back().values.push_back({ UnhexText(f[1]), static_cast<DWORD>(wcstoul(f[2].c_str(), nullptr, 10)), Unhex(f[3]) });
        else if (!line.empty()) { b.error = L"The backup is damaged."; return b; }
    }
    b.valid = !b.id.empty() && !b.entries.empty();
    if (!b.valid) b.error = L"The backup is empty.";
    return b;
}
inline std::vector<RegBackup> ListRegBackups(const std::wstring& dir) {
    std::vector<RegBackup> out;
    for (const auto& n : ListDir(dir, false, L"registry-*.regbackup")) out.push_back(ReadRegBackup(JoinPath(dir, n)));
    std::sort(out.begin(), out.end(), [](const RegBackup& a, const RegBackup& b) { return NameOf(a.path) > NameOf(b.path); });
    return out;
}

// ---------------------------------------------------------------- clean
inline bool CaptureEntry(RegBackupEntry& e, std::wstring& why) {
    e.keys.clear();
    if (!e.isValue) return CaptureKey(e.root, e.keyPath, e.view, e.keys, why);
    HKEY k = nullptr;
    if (RegOpenNoFollow(e.root, e.keyPath, KEY_READ, e.view, &k) != ERROR_SUCCESS) { why = L"The key cannot be read."; return false; }
    RegKeyData d; d.sddl = RegSddl(k);
    std::vector<RegVal> values;
    const bool ok = !RegIsLink(k) && !d.sddl.empty() && RegReadValues(k, values);
    RegCloseKey(k);
    if (ok) for (const auto& v : values) if (_wcsicmp(v.name.c_str(), e.valueName.c_str()) == 0) d.values.push_back(v);
    if (!ok || d.values.size() != 1) { why = L"The entry is no longer there or cannot be read."; return false; }
    e.keys.push_back(std::move(d));
    return true;
}
inline bool SameEntryContent(const RegBackupEntry& a, const RegBackupEntry& b) {
    if (a.isValue) return a.keys.size() == 1 && b.keys.size() == 1 && a.keys[0].values == b.keys[0].values;
    return a.keys == b.keys;
}
inline bool RegTestRefuses(HKEY root, const std::wstring& key) {
    if (kTestBuild && !TestRegAllowed(root, key)) { TestRefused(L"registry change " + key); return true; }
    return false;
}
inline std::wstring RemoveEntry(const RegBackupEntry& e) {
    if (RegTestRefuses(e.root, e.keyPath)) return L"Refused in the test build.";
    if (e.isValue) {
        HKEY k = nullptr;
        LONG rc = RegOpenNoFollow(e.root, e.keyPath, KEY_SET_VALUE | KEY_QUERY_VALUE, e.view, &k);
        if (rc == ERROR_SUCCESS) { rc = RegDeleteValueW(k, e.valueName.c_str()); RegCloseKey(k); }
        return rc == ERROR_SUCCESS ? std::wstring() : rc == ERROR_ACCESS_DENIED ? L"Access denied (administrator rights are needed)." : L"Windows could not remove it.";
    }
    // Children first, and only the keys that were saved: a key that appeared since then makes its parent's removal fail.
    for (size_t i = e.keys.size(); i-- > 0;) {
        const std::wstring p = e.keys[i].rel.empty() ? e.keyPath : e.keyPath + L"\\" + e.keys[i].rel;
        const LONG rc = RegDeleteKeyExW(e.root, p.c_str(), e.view, 0);
        if (rc != ERROR_SUCCESS) return rc == ERROR_ACCESS_DENIED ? L"Access denied (administrator rights are needed)." : L"Windows could not remove it.";
    }
    return {};
}
struct RegRestoreResult { std::wstring error; size_t restored = 0, alreadyThere = 0; std::vector<OpIssue> failed; };
inline std::wstring RestoreEntry(const RegBackupEntry& e, const RegEnv& env, bool& already) {
    already = false;
    if (!RegChangeAllowed(env, e.kind, e.root, e.view, e.keyPath, e.isValue)) return L"This location may not be changed.";
    if (e.keys.empty()) return L"The backup holds nothing for it.";
    if (RegTestRefuses(e.root, e.keyPath)) return L"Refused in the test build.";
    RegBackupEntry now = e; std::wstring why;
    if (CaptureEntry(now, why)) {
        // Values alone decide "already restored": Windows may rewrite the security text.
        bool same = now.keys.size() == e.keys.size();
        for (size_t i = 0; same && i < e.keys.size(); ++i) same = now.keys[i].rel == e.keys[i].rel && now.keys[i].values == e.keys[i].values;
        if (same) { already = true; return {}; }
        return L"Something else now uses this place, so it was not overwritten.";
    }
    if (!e.isValue) {
        HKEY k = nullptr;
        if (RegOpenNoFollow(e.root, e.keyPath, KEY_READ, e.view, &k) == ERROR_SUCCESS) { RegCloseKey(k); return L"Something else now uses this place, so it was not overwritten."; }
    }
    for (const auto& saved : e.keys) {
        const std::wstring p = saved.rel.empty() ? e.keyPath : e.keyPath + L"\\" + saved.rel;
        HKEY k = nullptr;
        if (RegCreateKeyExW(e.root, p.c_str(), 0, nullptr, 0, KEY_SET_VALUE | KEY_QUERY_VALUE | (e.isValue ? 0 : WRITE_DAC) | e.view, nullptr, &k, nullptr) != ERROR_SUCCESS)
            return L"Windows could not create the key (administrator rights may be needed).";
        std::wstring problem;
        for (const auto& v : saved.values)
            if (RegSetValueExW(k, v.name.c_str(), 0, v.type, v.data.data(), static_cast<DWORD>(v.data.size())) != ERROR_SUCCESS) { problem = L"A value could not be written."; break; }
        if (problem.empty() && !e.isValue) {
            PSECURITY_DESCRIPTOR sd = nullptr;
            if (ConvertStringSecurityDescriptorToSecurityDescriptorW(saved.sddl.c_str(), SDDL_REVISION_1, &sd, nullptr)) {
                SECURITY_DESCRIPTOR_CONTROL control = 0; DWORD revision = 0;
                GetSecurityDescriptorControl(sd, &control, &revision);
                // Only a key with its own permission list needs it set; the others inherit from their parent as before.
                if ((control & SE_DACL_PROTECTED) && RegSetKeySecurity(k, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, sd) != ERROR_SUCCESS)
                    problem = L"The values were restored, but not the key's permissions.";
                LocalFree(sd);
            } else problem = L"The saved permissions are damaged.";
        }
        RegCloseKey(k);
        if (!problem.empty()) return problem;
    }
    RegBackupEntry check = e;
    if (!CaptureEntry(check, why)) return L"The restore could not be verified.";
    for (const auto& saved : e.keys) {
        bool found = false;
        for (const auto& got : check.keys) found = found || (_wcsicmp(got.rel.c_str(), saved.rel.c_str()) == 0 && got.values == saved.values);
        if (!found) return L"The restore could not be verified.";
    }
    return {};
}
// `which`: entry numbers to restore; empty = the whole operation.
inline RegRestoreResult RestoreRegBackup(const std::wstring& path, const std::set<size_t>& which, const RegEnv& env) {
    RegRestoreResult r;
    const RegBackup b = ReadRegBackup(path);
    if (!b.valid) { r.error = b.error; return r; }
    for (size_t i = 0; i < b.entries.size(); ++i) {
        if (!which.empty() && !which.count(i)) continue;
        bool already = false;
        const std::wstring why = RestoreEntry(b.entries[i], env, already);
        if (!why.empty()) r.failed.push_back({ b.entries[i].name, why }); else if (already) ++r.alreadyThere; else ++r.restored;
    }
    return r;
}
constexpr wchar_t kRegCareJournalKind[] = L"REGCARE";
// Lets AnkhCore's own Undo (the change journal) restore a removed entry. Call once at start-up with the live environment.
inline void RegisterRegistryCareUndo(const RegEnv& env) {
    UndoHandlers()[kRegCareJournalKind] = [env](const JEntry& e) {
        if (e.f.size() < 2) return false;
        const RegRestoreResult r = RestoreRegBackup(e.f[0], { static_cast<size_t>(_wtoi(e.f[1].c_str())) }, env);
        return r.error.empty() && r.failed.empty() && r.restored + r.alreadyThere == 1;
    };
}
struct RegCleanResult {
    std::wstring error, backupPath, backupId;
    size_t removed = 0;
    std::vector<OpIssue> skipped;
};
inline RegCleanResult CleanRegistry(const std::vector<RegFinding>& chosen, bool confirmed, const std::wstring& backupDir, const RegEnv& env) {
    RegCleanResult r;
    if (!confirmed) { r.error = L"Removing registry entries needs your confirmation."; return r; }
    if (chosen.empty()) { r.error = L"Nothing is selected."; return r; }
    RegBackup b;
    std::set<std::wstring> seen;
    for (const auto& f : chosen) {
        if (!seen.insert(Lower(f.Path() + L"|" + f.valueName)).second) continue;
        if (!RegChangeAllowed(env, f.kind, f.root, f.view, f.keyPath, f.isValue)) { r.skipped.push_back({ f.Path(), L"This location may not be changed." }); continue; }
        RegBackupEntry e;
        e.kind = f.kind; e.root = f.root; e.view = f.view; e.keyPath = f.keyPath; e.valueName = f.valueName; e.isValue = f.isValue; e.name = f.name; e.reason = f.reason;
        std::wstring why;
        if (!CaptureEntry(e, why)) { r.skipped.push_back({ f.Path(), why }); continue; }
        // Judge it again from what was just saved: the program may have been installed again since the scan.
        RegFinding again;
        RegVerdict verdict;
        const std::vector<RegVal>& values = e.keys[0].values;
        if (f.kind == RegIssueKind::Uninstall) verdict = JudgeUninstall(values, env, again);
        else {
            const std::wstring command = RegText(values, f.isValue ? f.valueName.c_str() : L"");
            verdict = JudgeTargetEntry(command, f.isValue ? ExtractExePath(command) : TrimQuotes(Expand(command)), env, again, L"The program");
        }
        if (verdict != RegVerdict::Gone || again.currentValue != f.currentValue) { r.skipped.push_back({ f.Path(), L"It changed since the scan, or its program is there again." }); continue; }
        b.entries.push_back(std::move(e));
    }
    if (b.entries.empty()) { r.error = L"No entry can be removed."; return r; }
    // Back up first; nothing is removed unless the backup reads back identical.
    if (kTestBuild && !InTestArea(JoinPath(backupDir, L"x"))) { TestRefused(L"write a backup in " + backupDir); r.error = L"Refused in the test build."; return r; }
    if (!MakeDirs(backupDir, nullptr)) { r.error = L"The backup folder could not be created, so nothing was removed."; return r; }
    std::wstring file = NewJournalPath(backupDir, L"registry");
    file = file.substr(0, file.find_last_of(L'.')) + L".regbackup";
    b.id = NameOf(file).substr(0, NameOf(file).find_last_of(L'.'));
    b.created = NowText(true);
    const std::string data = SerializeRegBackup(b);
    if (PathTaken(file) || !WriteAtomic(Long(file), reinterpret_cast<const uint8_t*>(data.data()), data.size())) { r.error = L"The backup could not be written, so nothing was removed."; return r; }
    const RegBackup back = ReadRegBackup(file);
    bool verified = back.valid && back.entries.size() == b.entries.size();
    for (size_t i = 0; verified && i < b.entries.size(); ++i)
        verified = back.entries[i].keyPath == b.entries[i].keyPath && back.entries[i].valueName == b.entries[i].valueName && back.entries[i].keys == b.entries[i].keys;
    if (!verified) { r.error = L"The backup could not be verified, so nothing was removed."; return r; }
    r.backupPath = file; r.backupId = b.id;
    JournalOpScope scope(L"Registry Care " + b.id);
    for (size_t i = 0; i < b.entries.size(); ++i) {
        const RegBackupEntry& e = b.entries[i];
        const std::wstring shown = RegDisplayPath(e.root, e.keyPath, e.view);
        RegBackupEntry now = e; std::wstring why;
        if (!CaptureEntry(now, why) || !SameEntryContent(now, e)) { r.skipped.push_back({ shown, L"It changed while the backup was made." }); continue; }
        // Recorded before the removal: if the removal stops half way, Undo still knows about it.
        JournalAdd(L"Registry Care", kRegCareJournalKind, std::wstring(L"Removed ") + RegKindName(e.kind) + L": " + e.name, { file, std::to_wstring(i) });
        why = RemoveEntry(e);
        if (why.empty()) ++r.removed; else r.skipped.push_back({ shown, why });
    }
    return r;
}

}  // namespace ak::util
