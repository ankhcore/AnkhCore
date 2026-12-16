// term_glass.h - 4.1.0.4 (owner): glass (acrylic) for CMD and PowerShell in Windows Terminal, one switch.
// Only "useAcrylic" and "opacity" under profiles.defaults are written; the rest of the person's settings.json is kept as it is.
// Included from app.cpp before the Appearance page.
#pragma once

inline std::wstring TermSettingsPath() {
    wchar_t local[MAX_PATH]{}; if (!GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH)) return {};
    const std::wstring p = std::wstring(local) + L"\\Packages\\Microsoft.WindowsTerminal_8wekyb3d8bbwe\\LocalState\\settings.json";
    return GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES ? std::wstring() : p;
}
inline std::string TermRead() {
    std::ifstream f(TermSettingsPath().c_str(), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}
// The braces of profiles.defaults: [open, close]. npos when there is none.
inline std::pair<size_t, size_t> TermDefaults(const std::string& t) {
    const std::pair<size_t, size_t> none{std::string::npos, std::string::npos};
    size_t p = t.find("\"defaults\""); if (p == std::string::npos) return none;
    p = t.find('{', p); if (p == std::string::npos) return none;
    int depth = 0; bool str = false;
    for (size_t i = p; i < t.size(); ++i) {
        if (str) { if (t[i] == '\\') ++i; else if (t[i] == '"') str = false; continue; }
        if (t[i] == '"') str = true;
        else if (t[i] == '{') ++depth;
        else if (t[i] == '}' && --depth == 0) return {p, i};
    }
    return none;
}
inline bool TermSet(std::string& t, const char* key, const char* value) {
    const auto d = TermDefaults(t); if (d.first == std::string::npos) return false;
    const std::string quoted = std::string("\"") + key + "\"";
    const size_t k = t.find(quoted, d.first);
    if (k != std::string::npos && k < d.second) {
        size_t v = t.find(':', k); if (v == std::string::npos) return false;
        v = t.find_first_not_of(" \t\r\n", v + 1);
        const size_t end = t.find_first_of(",}\r\n", v);
        t.replace(v, end - v, value);
    } else {
        const size_t first = t.find_first_not_of(" \t\r\n", d.first + 1);
        t.insert(d.first + 1, "\r\n            " + quoted + ": " + value + (first < d.second ? "," : "\r\n        "));
    }
    return true;
}
inline bool TermGlassOn() {
    const std::string t = TermRead(); const auto d = TermDefaults(t); if (d.first == std::string::npos) return false;
    std::string in = t.substr(d.first, d.second - d.first);
    in.erase(std::remove(in.begin(), in.end(), ' '), in.end());
    return in.find("\"useAcrylic\":true") != std::string::npos;
}
// The tab row (the strip above the text) is a setting of its own, at the top level of the file.
inline void TermSetTabRow(std::string& t, bool on) {
    const std::string value = on ? "true" : "false";
    const size_t k = t.find("\"useAcrylicInTabRow\"");
    if (k != std::string::npos) {
        const size_t v = t.find_first_not_of(" \t\r\n", t.find(':', k) + 1);
        t.replace(v, t.find_first_of(",}\r\n", v) - v, value);
    } else if (const size_t b = t.find('{'); b != std::string::npos) t.insert(b + 1, "\r\n    \"useAcrylicInTabRow\": " + value + ",");
}
// The Translucent Windows mod draws over every program; on Windows Terminal it paints the tab row black, so Terminal is left to itself.
inline void TermLeaveToItself() {
    const wchar_t* mod = L"SOFTWARE\\Windhawk\\Engine\\Mods\\local@translucent-windows";
    const std::wstring set = std::wstring(mod) + L"\\Settings";
    for (int i = 0; i < 32; ++i) {
        const std::wstring name = L"ExcludedProcesses[" + std::to_wstring(i) + L"].target";
        const std::wstring cur = RegStr(HKEY_LOCAL_MACHINE, set, name.c_str());
        if (_wcsicmp(cur.c_str(), L"WindowsTerminal.exe") == 0) return;
        if (!cur.empty()) continue;
        const wchar_t exe[] = L"WindowsTerminal.exe";
        if (RegSetKeyValueW(HKEY_LOCAL_MACHINE, set.c_str(), name.c_str(), REG_SZ, exe, sizeof(exe)) == ERROR_SUCCESS) {
            const DWORD now = static_cast<DWORD>(time(nullptr));
            RegSetKeyValueW(HKEY_LOCAL_MACHINE, mod, L"SettingsChangeTime", REG_DWORD, &now, sizeof(now));
        }
        return;
    }
}
inline bool TermGlassApply(bool on) {
    std::string t = TermRead(); if (t.empty()) return false;
    if (!TermSet(t, "useAcrylic", on ? "true" : "false") || !TermSet(t, "opacity", on ? "60" : "100")) return false;
    TermSetTabRow(t, on);
    if (on) TermLeaveToItself();
    const std::wstring path = TermSettingsPath();
    CopyFileW(path.c_str(), (path + L".ankh-backup").c_str(), TRUE);   // the first one only: how it was before AnkhCore
    std::ofstream f(path.c_str(), std::ios::binary | std::ios::trunc);
    f << t;
    return static_cast<bool>(f);
}
