// web_ext.h - (owner) installs the browser toolkit (WhatsApp privacy switches and the Facebook glass theme).
// The files in src/webext are embedded as WEBEXT<n> in app.rc, in the order below.
// Browsers do not let a program add an extension by itself, so two honest ways are offered:
// guided "Load unpacked" (stays installed) and, for Edge and Brave, a launch with --load-extension (that session only).
// Included from app.cpp before the Appearance page.
#pragma once
#include <tlhelp32.h>

inline const wchar_t* const kWebExtFiles[] = {
    L"ankh-bg.jpg",
    L"background.js",
    L"blur.css",
    L"config.js",
    L"content.js",
    L"dark.js",
    L"fb.js",
    L"glow.js",
    L"icons\\thoth128.png",
    L"icons\\thoth16.png",
    L"icons\\thoth32.png",
    L"icons\\thoth48.png",
    L"manifest.json",
    L"offscreen.html",
    L"offscreen.js",
    L"page.js",
    L"popup-links.js",
    L"popup.html",
    L"theme.js",
    L"toolkit-content.js",
    L"toolkit-shared.js",
    L"toolkit-ui.js",
    L"toolkit-worker.js",
    L"toolkit.css",
    L"toolkit.html",
    L"vendor\\LICENSE",
    L"vendor\\wppconnect-wa.js",
    L"vendor\\wppconnect-wa.js.LICENSE.txt",
    L"wa-panel.js",
    L"wa-theme.js"};

inline std::wstring WebExtDir() { return DataDir() + L"\\web-extension"; }

// The files of this build that are absent from the Thoth folder (missing) or differ there (changed).
inline size_t WebExtMismatches(std::vector<std::wstring>* missing = nullptr, std::vector<std::wstring>* changed = nullptr) {
    size_t bad = 0;
    for (size_t i = 0; i < std::size(kWebExtFiles); ++i) {
        const size_t before = bad;
        const auto id = L"WEBEXT" + std::to_wstring(i);
        HRSRC r = FindResourceW(nullptr, id.c_str(), RT_RCDATA);
        HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
        const auto bytes = g ? static_cast<const char*>(LockResource(g)) : nullptr;
        std::ifstream in((WebExtDir() + L"\\" + kWebExtFiles[i]).c_str(), std::ios::binary | std::ios::ate);
        if (!bytes || !in || in.tellg() != std::streampos(SizeofResource(nullptr, r))) {
            ++bad;
            if (auto* list = in.is_open() ? changed : missing) list->push_back(kWebExtFiles[i]);
            continue;
        }
        in.seekg(0);
        char buf[16384];
        size_t at = 0, size = SizeofResource(nullptr, r);
        while (at < size) {
            const size_t n = std::min(sizeof(buf), size - at);
            if (!in.read(buf, n) || std::memcmp(buf, bytes + at, n)) { ++bad; break; }
            at += n;
        }
        if (bad > before) if (auto* list = in.is_open() ? changed : missing) list->push_back(kWebExtFiles[i]);
    }
    return bad;
}

inline size_t WebExtMismatchCount() { return WebExtMismatches(); }

inline bool WebExtWrite() {
    CreateDirectoryW(DataDir().c_str(), nullptr);
    CreateDirectoryW(WebExtDir().c_str(), nullptr);
    CreateDirectoryW((WebExtDir() + L"\\vendor").c_str(), nullptr);
    CreateDirectoryW((WebExtDir() + L"\\icons").c_str(), nullptr);
    ResourceBatch batch;
    const auto write = [&](const wchar_t* name, size_t i) {
        const auto id = L"WEBEXT" + std::to_wstring(i);
        const auto r = FindResourceW(nullptr, id.c_str(), RT_RCDATA);
        const auto g = r ? LoadResource(nullptr, r) : nullptr;
        return g && batch.Stage(WebExtDir() + L"\\" + name, LockResource(g), SizeofResource(nullptr, r));
    };
    size_t manifest = std::size(kWebExtFiles);
    for (size_t i = 0; i < std::size(kWebExtFiles); ++i) {
        if (wcscmp(kWebExtFiles[i], L"manifest.json") == 0) { manifest = i; continue; }
        if (!write(kWebExtFiles[i], i)) return false;
    }
    return manifest < std::size(kWebExtFiles) && write(kWebExtFiles[manifest], manifest) &&
        batch.Commit([] { return WebExtMismatchCount() == 0; },
                     [](const std::wstring& path) { LogE(L"Thoth rollback needs attention: " + path); });
}

struct WebBrowser { const wchar_t* name; const wchar_t* exe; const wchar_t* page; bool commandLine; const wchar_t* userData; bool roamingUserData = false; };
inline const WebBrowser kWebBrowsers[] = {
    {L"Chrome", L"chrome.exe", L"chrome://extensions", false, L"Google\\Chrome\\User Data"},   // Chrome ignores --load-extension since version 137
    {L"Edge", L"msedge.exe", L"edge://extensions", true, L"Microsoft\\Edge\\User Data"},
    {L"Brave", L"brave.exe", L"brave://extensions", true, L"BraveSoftware\\Brave-Browser\\User Data"},
    {L"Opera", L"opera.exe", L"opera://extensions", true, L"Opera Software\\Opera Stable", true},
};

inline std::wstring WebBrowserUserDataPath(const WebBrowser& browser) {
    wchar_t root[MAX_PATH]{};
    if (!GetEnvironmentVariableW(browser.roamingUserData ? L"APPDATA" : L"LOCALAPPDATA", root, MAX_PATH)) return {};
    return std::wstring(root) + L"\\" + browser.userData;
}

inline std::wstring WebBrowserPath(const wchar_t* exe) {
    const std::wstring key = std::wstring(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\") + exe;
    for (HKEY root : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) {
        wchar_t buf[MAX_PATH]{}; DWORD size = sizeof buf;
        if (RegGetValueW(root, key.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS &&
            GetFileAttributesW(buf) != INVALID_FILE_ATTRIBUTES) return buf;
    }
    return {};
}

inline bool WebBrowserRunning(const wchar_t* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W p{sizeof p}; bool found = false;
    for (BOOL more = Process32FirstW(snap, &p); more && !found; more = Process32NextW(snap, &p)) found = _wcsicmp(p.szExeFile, exe) == 0;
    CloseHandle(snap);
    return found;
}

inline bool WebBrowserStart(const std::wstring& path, const std::wstring& args, int show = SW_SHOWNORMAL) {
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(), args.c_str(), nullptr, show)) > 32;
}
