// Resources kept on GitHub and fetched when first needed. Each file is checked against the SHA-256 built into
// this program before it is used; a partial download resumes next time.
#pragma once
#include "eng_appupdate.h"
#include "res_manifest.h"
#include "ankpack.h"

namespace ak {

inline constexpr char kResBaseUrl[] = "https://github.com/ankhcore/AnkhCore/releases/download/resources/";

// Set by the app to tell the person that something is being downloaded. Called from worker threads.
inline std::function<void(const std::wstring&, bool failed)> g_resNotify;
inline std::wstring ResFriendlyName(const std::wstring& name) {
    if (name.rfind(L"powertoys", 0) == 0) return L"PowerToys";
    if (name.rfind(L"afterdark", 0) == 0) return L"After Dark theme";
    return L"icon theme " + name.substr(6, name.size() - 15);   // icons-<theme>.ankhcore
}

inline bool ResFetch(const std::wstring& name, const std::wstring& dest, const std::function<void(const std::wstring&, int)>& prog, std::wstring& why) {
    const ResEntry* e = nullptr;
    for (const auto& r : kResEntries) if (name == r.name) e = &r;
    if (!e) { why = L"this version of AnkhCore does not list " + name; return false; }
    if (FileExists(dest) && Sha256File(dest) == e->sha256) return true;
    const AuBackend be = AuLiveBackend();
    std::string url = std::string(kResBaseUrl) + WToUtf8(name);
    int last = -1, told = -1;
    const std::wstring friendly = ResFriendlyName(name);
    auto tell = [&](const std::wstring& t, bool failed) { if (g_resNotify) g_resNotify(t, failed); };
    tell(L"Downloading resources: " + friendly + L"\x2026", false);
    const bool got = be.resume(url, dest, e->size, [&](uint64_t done, uint64_t total) {
        const int pct = total ? static_cast<int>(done * 100 / total) : 0;
        if (pct != last && prog) { last = pct; prog(L"Downloading " + name + L" (" + std::to_wstring(pct) + L"%)", pct); }
        if (pct / 20 != told) { told = pct / 20; tell(L"Downloading resources: " + friendly + L" (" + std::to_wstring(pct) + L"%)", false); }
    });
    if (!got) { why = L"it could not be downloaded; check the internet connection and try again"; tell(friendly + L" could not be downloaded. Check the internet connection.", true); return false; }
    if (Sha256File(dest) != e->sha256) { DeleteFileW(dest.c_str()); why = L"the downloaded file does not match; try again"; tell(friendly + L": the download was damaged. Try again.", true); return false; }
    tell(friendly + L" downloaded.", false);
    return true;
}

inline bool ResFetchFolder(const std::wstring& name, const std::wstring& dir, const std::function<void(const std::wstring&, int)>& prog, std::wstring& why) {
    const std::wstring cache = DataDir() + L"\\Downloads";
    EnsureDir(cache);
    const std::wstring file = cache + L"\\" + name;
    if (!ResFetch(name, file, prog, why)) return false;
    EnsureDir(dir);
    const std::string bad = ak::pack::Unpack(file, dir);
    if (!bad.empty()) { why = L"it could not be unpacked (" + Utf8ToW(bad) + L")"; return false; }
    DeleteFileW(file.c_str());
    return true;
}

}  // namespace ak
