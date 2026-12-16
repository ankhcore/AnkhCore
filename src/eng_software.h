#pragma once
#include "base.h"
#include <shellapi.h>

namespace ak {

struct InstalledSoftware {
    std::wstring name, version, publisher, installLocation, uninstallKey;
    uint64_t estimatedBytes = 0;
    bool userHive = false, registry32Bit = false;
};
struct SoftwareDuplicateGroup { std::wstring name, publisher, version; std::vector<size_t> itemIndexes; };
struct SoftwareBrokenRegistration { size_t itemIndex = 0; std::wstring reason; };
struct SoftwareInventory { std::vector<InstalledSoftware> items; std::vector<SoftwareDuplicateGroup> duplicates; std::vector<SoftwareBrokenRegistration> broken; };
struct SoftwareShortcut { std::wstring label, path; };

inline std::wstring SoftwareTrim(std::wstring s) {
    while (!s.empty() && iswspace(s.front())) s.erase(s.begin());
    while (!s.empty() && iswspace(s.back())) s.pop_back();
    if (s.size() > 1 && s.front() == L'"' && s.back() == L'"') s = s.substr(1, s.size() - 2);
    return s;
}

inline std::wstring SoftwareRegText(HKEY root, const std::wstring& key, const wchar_t* valueName, REGSAM view) {
    HKEY h = nullptr; if (RegOpenKeyExW(root, key.c_str(), 0, KEY_QUERY_VALUE | view, &h) != ERROR_SUCCESS) return {};
    DWORD type = 0, bytes = 0; LONG rc = RegQueryValueExW(h, valueName, nullptr, &type, nullptr, &bytes);
    std::wstring result;
    if (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && bytes >= sizeof(wchar_t) && bytes <= 65536) {
        std::vector<wchar_t> buf(bytes / sizeof(wchar_t) + 1, L'\0');
        if (RegQueryValueExW(h, valueName, nullptr, &type, reinterpret_cast<BYTE*>(buf.data()), &bytes) == ERROR_SUCCESS) {
            std::wstring raw(buf.data());
            if (type == REG_EXPAND_SZ) { DWORD n = ExpandEnvironmentStringsW(raw.c_str(), nullptr, 0); if (n && n < 32768) { std::wstring expanded(n, L'\0'); if (ExpandEnvironmentStringsW(raw.c_str(), expanded.data(), n)) { expanded.resize(wcslen(expanded.c_str())); raw = std::move(expanded); } } }
            result = std::move(raw);
        }
    }
    RegCloseKey(h); return result;
}
inline uint64_t SoftwareRegEstimatedBytes(HKEY root, const std::wstring& key, REGSAM view) {
    HKEY h = nullptr; if (RegOpenKeyExW(root, key.c_str(), 0, KEY_QUERY_VALUE | view, &h) != ERROR_SUCCESS) return 0;
    DWORD value = 0, type = 0, bytes = sizeof(value);
    const bool ok = RegQueryValueExW(h, L"EstimatedSize", nullptr, &type, reinterpret_cast<BYTE*>(&value), &bytes) == ERROR_SUCCESS && type == REG_DWORD && bytes == sizeof(value);
    RegCloseKey(h); return ok ? static_cast<uint64_t>(value) * 1024 : 0;
}
inline DWORD SoftwareRegDword(HKEY root, const std::wstring& key, const wchar_t* name, REGSAM view, DWORD fallback = 0) {
    HKEY h = nullptr; if (RegOpenKeyExW(root, key.c_str(), 0, KEY_QUERY_VALUE | view, &h) != ERROR_SUCCESS) return fallback;
    DWORD value = fallback, type = 0, bytes = sizeof(value);
    if (RegQueryValueExW(h, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &bytes) != ERROR_SUCCESS || type != REG_DWORD || bytes != sizeof(value)) value = fallback;
    RegCloseKey(h); return value;
}
inline bool SoftwareIsAbsoluteLocation(const std::wstring& path) {
    return path.size() >= 3 && iswalpha(path[0]) && path[1] == L':' && (path[2] == L'\\' || path[2] == L'/');
}

inline SoftwareInventory SoftwareInventoryCollectLive(size_t maxEntries = 10000) {
    SoftwareInventory inventory;
    const std::wstring base = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
    const struct { HKEY root; bool user; REGSAM view; bool is32; } sources[] = {
        {HKEY_LOCAL_MACHINE, false, KEY_WOW64_64KEY, false}, {HKEY_LOCAL_MACHINE, false, KEY_WOW64_32KEY, true},
        {HKEY_CURRENT_USER, true, KEY_WOW64_64KEY, false}, {HKEY_CURRENT_USER, true, KEY_WOW64_32KEY, true}};
    for (const auto& source : sources) {
        HKEY parent = nullptr; if (RegOpenKeyExW(source.root, base.c_str(), 0, KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE | source.view, &parent) != ERROR_SUCCESS) continue;
        for (DWORD i = 0; inventory.items.size() < maxEntries; ++i) {
            wchar_t sub[512]{}; DWORD len = static_cast<DWORD>(std::size(sub));
            const LONG rc = RegEnumKeyExW(parent, i, sub, &len, nullptr, nullptr, nullptr, nullptr);
            if (rc == ERROR_NO_MORE_ITEMS) break;
            if (rc != ERROR_SUCCESS) continue;
            const std::wstring key = base + L"\\" + std::wstring(sub, len);
            const std::wstring name = SoftwareRegText(source.root, key, L"DisplayName", source.view);
            if (name.empty() || SoftwareRegDword(source.root, key, L"SystemComponent", source.view) == 1 ||
                !SoftwareRegText(source.root, key, L"ParentKeyName", source.view).empty()) continue;
            InstalledSoftware row;
            row.name = name; row.version = SoftwareRegText(source.root, key, L"DisplayVersion", source.view);
            row.publisher = SoftwareRegText(source.root, key, L"Publisher", source.view);
            row.installLocation = SoftwareTrim(SoftwareRegText(source.root, key, L"InstallLocation", source.view));
            row.uninstallKey = std::wstring(source.user ? L"HKCU\\" : L"HKLM\\") + key + (source.is32 ? L" (32-bit)" : L" (64-bit)");
            row.estimatedBytes = SoftwareRegEstimatedBytes(source.root, key, source.view); row.userHive = source.user; row.registry32Bit = source.is32;
            inventory.items.push_back(std::move(row));
        }
        RegCloseKey(parent);
    }

    std::sort(inventory.items.begin(), inventory.items.end(), [](const auto& a, const auto& b) { return Lower(a.name) < Lower(b.name); });
    using Key = std::tuple<std::wstring, std::wstring, std::wstring>;
    std::map<Key, std::vector<size_t>> byIdentity;
    for (size_t i = 0; i < inventory.items.size(); ++i) {
        const auto& item = inventory.items[i];
        byIdentity[{Lower(SoftwareTrim(item.name)), Lower(SoftwareTrim(item.publisher)), Lower(SoftwareTrim(item.version))}].push_back(i);
        if (!item.installLocation.empty() && SoftwareIsAbsoluteLocation(item.installLocation) && GetFileAttributesW(item.installLocation.c_str()) == INVALID_FILE_ATTRIBUTES) {
            const DWORD error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
                inventory.broken.push_back({i, L"The uninstall registration names an install folder that is currently missing; verify before changing anything."});
        }
    }
    for (const auto& entry : byIdentity) if (entry.second.size() > 1) {
        const auto& item = inventory.items[entry.second.front()];
        inventory.duplicates.push_back({item.name, item.publisher, item.version, entry.second});
    }
    return inventory;
}

inline std::wstring SoftwareNormalizeName(const std::wstring& input) {
    std::wstring out; out.reserve(input.size());
    for (wchar_t c : Lower(input)) {
        if ((c >= 0x064B && c <= 0x065F) || c == 0x0640 || iswspace(c) || iswpunct(c)) continue;
        if (c == 0x0622 || c == 0x0623 || c == 0x0625 || c == 0x0671) c = 0x0627;
        if (c == 0x0649) c = 0x064A;
        out.push_back(c);
    }
    return out;
}
inline std::vector<std::wstring> SoftwareBuiltInAliases(const std::wstring& name) {
    const std::wstring n = SoftwareNormalizeName(name);
    if (n.find(L"googlechrome") != std::wstring::npos || n == L"chrome") return {L"كروم", L"جوجل كروم", L"google chrome", L"chrome"};
    if (n.find(L"microsoftedge") != std::wstring::npos || n == L"edge") return {L"ايدج", L"مايكروسوفت ايدج", L"microsoft edge", L"edge"};
    if (n.find(L"visualstudiocode") != std::wstring::npos || n == L"vscode") return {L"فيجوال ستوديو كود", L"في اس كود", L"visual studio code", L"vs code"};
    if (n.find(L"firefox") != std::wstring::npos) return {L"فايرفوكس", L"موزيلا فايرفوكس", L"mozilla firefox", L"firefox"};
    return {};
}
inline bool SoftwareNameMatches(const std::wstring& query, const std::wstring& name) {
    const auto q = SoftwareNormalizeName(query), n = SoftwareNormalizeName(name);
    if (q.empty() || n.empty()) return false;
    if (n.find(q) != std::wstring::npos || q.find(n) != std::wstring::npos) return true;
    for (const auto& alias : SoftwareBuiltInAliases(name)) { const auto a = SoftwareNormalizeName(alias); if (a == q || a.find(q) != std::wstring::npos) return true; }
    return false;
}
inline std::vector<InstalledSoftware> SoftwareSearch(const std::vector<InstalledSoftware>& apps, const std::wstring& query, size_t limit = 50) {
    std::vector<InstalledSoftware> matches;
    for (const auto& app : apps) if (SoftwareNameMatches(query, app.name)) { matches.push_back(app); if (matches.size() >= limit) break; }
    return matches;
}

inline void SoftwareCollectShortcutsIn(const std::wstring& dir, unsigned depth, std::vector<SoftwareShortcut>& out,
                                       const std::atomic<bool>* cancel, size_t max = 5000) {
    if (out.size() >= max || (cancel && cancel->load()) || depth > 5) return;
    WIN32_FIND_DATAW data{}; HANDLE f = FindFirstFileW((dir + L"\\*").c_str(), &data); if (f == INVALID_HANDLE_VALUE) return;
    do {
        if (cancel && cancel->load()) break;
        if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..") || (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        const std::wstring path = dir + L"\\" + data.cFileName;
        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { SoftwareCollectShortcutsIn(path, depth + 1, out, cancel, max); continue; }
        if (Lower(path).size() < 5 || Lower(path).substr(Lower(path).size() - 4) != L".lnk") continue;
        std::wstring label = data.cFileName; label.resize(label.size() - 4); out.push_back({std::move(label), path});
        if (out.size() >= max) break;
    } while (FindNextFileW(f, &data));
    FindClose(f);
}
inline std::vector<SoftwareShortcut> SoftwareCollectShortcutsLive(const std::atomic<bool>* cancel = nullptr) {
    std::vector<SoftwareShortcut> out;
    SoftwareCollectShortcutsIn(KnownFolder(FOLDERID_Programs), 0, out, cancel);
    if (!(cancel && cancel->load())) SoftwareCollectShortcutsIn(KnownFolder(FOLDERID_CommonPrograms), 0, out, cancel);
    return out;
}
inline std::wstring SoftwareResolveLaunchShortcut(const std::wstring& query, const std::vector<InstalledSoftware>& apps,
                                                  const std::vector<SoftwareShortcut>& shortcuts) {
    for (const auto& shortcut : shortcuts) {
        if (SoftwareNameMatches(query, shortcut.label)) return shortcut.path;
        for (const auto& app : apps) if (SoftwareNameMatches(query, app.name) && SoftwareNameMatches(shortcut.label, app.name)) return shortcut.path;
    }
    return {};
}
inline bool SoftwareLaunchByName(const std::wstring& query, const std::vector<InstalledSoftware>& apps,
                                 const std::vector<SoftwareShortcut>& shortcuts) {
    const auto path = SoftwareResolveLaunchShortcut(query, apps, shortcuts);
    return !path.empty() && reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

} // namespace ak
