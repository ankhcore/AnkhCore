// eng_appupdate.h - 2.13: AnkhCore updating ITSELF from its GitHub releases (github.com/ankhcore/AnkhCore).
//
// Safety model (owner: "an updater inside the program that updates what we push to GitHub"):
//   * it is never silent: AnkhCore checks only when the person presses "Check for AnkhCore updates"; downloading and installing each need a
//     confirmation; nothing is installed without it;
//   * HTTPS only, and only to GitHub hosts (api.github.com, github.com and GitHub's release-asset hosts);
//   * the download must match the SHA-256 GitHub publishes for the asset ("digest": "sha256:<hex>" in the release JSON); no digest, no install;
//   * the installer is AnkhCore Setup (asset AnkhCore_Installer.exe), run in Update mode: it keeps settings and takes its own recovery point;
//   * the pure model below is tested with a mock backend (tests/test_base.cpp, tag "appupd"); only AuLiveBackend() touches the network.
#pragma once
#include <string>
#include <array>
#include <vector>
#include <functional>
#include <cstdint>
#include "base.h"
#include "json_min.h"
#include "install.h"
#include "eng_ausig.h"
#include "au_pubkey.h"
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")

namespace ak {

constexpr char kAuRepoApi[] = "https://api.github.com/repos/ankhcore/AnkhCore/releases?per_page=30";   // the list: /releases/latest never returns a Beta (pre-release)
constexpr char kAuInstallerAsset[] = "AnkhCore_Installer.exe";
constexpr char kAuPackAsset[] = "AnkhCore_Update.ankhcore";   // 4.0.1.2: changed components (mods, themes ...), cumulative since the full package
constexpr char kAuSigAsset[] = "AnkhCore_Update.sig";          // 4.0.1.2: the owner's signature over the tag and the SHA-256 of both
constexpr uint64_t kAuMaxInstallerBytes = 4ull * 1024 * 1024 * 1024;

// ---- version
struct AuVersion { int p[4] = {0, 0, 0, 0}; bool ok = false; };
// "v2.13.0", "2.13.0.0", "2.13" -> 2.13.0.0. Anything else (a pre-release suffix, letters, more than four parts) is not a version.
inline AuVersion AuParseVersion(const std::string& in) {
    AuVersion v; size_t i = 0; if (i < in.size() && (in[i] == 'v' || in[i] == 'V')) ++i;
    int part = 0; bool digit = false; long cur = 0;
    for (; i <= in.size(); ++i) {
        const char ch = i < in.size() ? in[i] : '.';
        if (ch >= '0' && ch <= '9') { digit = true; cur = cur * 10 + (ch - '0'); if (cur > 99999) return {}; }
        else if (ch == '.') { if (!digit || part > 3) return {}; v.p[part++] = static_cast<int>(cur); cur = 0; digit = false; if (i == in.size()) break; }
        else return {};
    }
    v.ok = part >= 1 && part <= 4;
    return v.ok ? v : AuVersion{};
}
inline int AuCompare(const AuVersion& a, const AuVersion& b) { for (int i = 0; i < 4; ++i) if (a.p[i] != b.p[i]) return a.p[i] < b.p[i] ? -1 : 1; return 0; }

// ---- url policy
inline bool AuHostAllowed(const std::string& url) {
    static const char* pre = "https://"; if (url.compare(0, 8, pre) != 0) return false;
    size_t e = url.find_first_of("/?#", 8); std::string host = url.substr(8, e == std::string::npos ? std::string::npos : e - 8);
    if (host.find('@') != std::string::npos || host.find(':') != std::string::npos || host.empty()) return false;   // no credentials, no port tricks
    for (char& ch : host) ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
    static const char* ok[] = {"api.github.com", "github.com", "objects.githubusercontent.com", "release-assets.githubusercontent.com"};
    for (const char* h : ok) if (host == h) return true;
    return false;
}

// ---- release
struct AuRelease { std::string tag; AuVersion version; std::string assetUrl; std::string sha256; uint64_t size = 0; std::string notes;
                   std::string packUrl, packSha; uint64_t packSize = 0; std::string sigUrl; };
enum class AuStatus { NoRelease, UpToDate, Available, Invalid, NetworkError };
struct AuCheckResult { AuStatus status = AuStatus::NetworkError; AuRelease rel; std::wstring message; };

inline bool AuValidHex64(const std::string& h) { if (h.size() != 64) return false; for (char ch : h) if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'))) return false; return true; }

// One release object of the GitHub API. Drafts are always refused; a pre-release is refused unless `allowPre` (the Beta channel).
// Returns false with `why` when it cannot be trusted.
inline bool AuParseReleaseObj(const JVal& r, bool allowPre, AuRelease& out, std::wstring& why) {
    if (!r.Is(JVal::Obj)) { why = L"The release information is not valid."; return false; }
    const JVal* tag = r.Get("tag_name"); if (!tag || !tag->Is(JVal::Str)) { why = L"The release has no version tag."; return false; }
    if (const JVal* f = r.Get("draft"); f && f->Is(JVal::Bool) && f->b) { why = L"The release is a draft; it is ignored."; return false; }
    if (const JVal* f = r.Get("prerelease"); !allowPre && f && f->Is(JVal::Bool) && f->b) { why = L"The release is a Beta; this version follows full releases only."; return false; }
    out = AuRelease{}; out.tag = tag->s; out.version = AuParseVersion(tag->s);
    if (!out.version.ok) { why = L"The release tag is not a version number."; return false; }
    if (const JVal* b = r.Get("body"); b && b->Is(JVal::Str)) out.notes = b->s.substr(0, 4000);
    const JVal* as = r.Get("assets"); if (!as || !as->Is(JVal::Arr)) { why = L"The release has no files."; return false; }
    for (const JVal& a : as->a) {
        const JVal* n = a.Get("name"); if (!n || !n->Is(JVal::Str) || n->s != kAuInstallerAsset) continue;
        const JVal* u = a.Get("browser_download_url"); const JVal* d = a.Get("digest"); const JVal* sz = a.Get("size");
        if (!u || !u->Is(JVal::Str) || !AuHostAllowed(u->s)) { why = L"The installer's address is not an allowed GitHub address."; return false; }
        if (!d || !d->Is(JVal::Str) || d->s.compare(0, 7, "sha256:") != 0 || !AuValidHex64(d->s.substr(7))) { why = L"GitHub published no SHA-256 for the installer, so it will not be installed."; return false; }
        uint64_t bytes = 0; if (!sz || !sz->AsUInt(bytes) || bytes == 0 || bytes > kAuMaxInstallerBytes) { why = L"The installer has an invalid size."; return false; }
        out.assetUrl = u->s; out.sha256 = d->s.substr(7); out.size = bytes;
        for (const JVal& x : as->a) {   // 4.0.1.2: the optional update pack and the signature
            const JVal* xn = x.Get("name"); const JVal* xu = x.Get("browser_download_url");
            if (!xn || !xn->Is(JVal::Str) || !xu || !xu->Is(JVal::Str)) continue;
            if (xn->s == kAuSigAsset) { if (AuHostAllowed(xu->s)) out.sigUrl = xu->s; continue; }
            if (xn->s != kAuPackAsset) continue;
            const JVal* xd = x.Get("digest"); const JVal* xs = x.Get("size"); uint64_t pb = 0;
            if (!AuHostAllowed(xu->s) || !xd || !xd->Is(JVal::Str) || xd->s.compare(0, 7, "sha256:") != 0 || !AuValidHex64(xd->s.substr(7)) || !xs || !xs->AsUInt(pb) || pb == 0 || pb > kAuMaxInstallerBytes) { why = L"The update pack of this release cannot be checked, so the release is not installed."; return false; }
            out.packUrl = xu->s; out.packSha = xd->s.substr(7); out.packSize = pb;
        }
        return true;
    }
    why = L"The release does not contain " + Utf8ToW(kAuInstallerAsset) + L"."; return false;
}
// The list of releases (newest first as GitHub sends it, but the order is not trusted): the highest valid version wins.
// Beta channel (a Beta build, 3.0.x): any non-draft release, Beta or full, so 3.0 -> 3.0.1 -> ... -> 3.1 (the first full release).
// Full channel: full releases only. `any` tells "there was at least one release" (for the honest "no release yet" message).
inline bool AuPickRelease(const std::string& json, bool beta, AuRelease& best, bool& any, std::wstring& why) {
    JVal r; any = false;
    if (!JsonParse(json, r) || !r.Is(JVal::Arr)) { any = true; why = L"The release information is not valid."; return false; }   // not a list: an error, not "no release yet"
    bool have = false; std::wstring lastWhy;
    for (const JVal& o : r.a) {
        any = true; AuRelease x; std::wstring w;
        if (!AuParseReleaseObj(o, beta, x, w)) { lastWhy = w; continue; }
        if (!have || AuCompare(x.version, best.version) > 0) { best = x; have = true; }
    }
    if (!have) why = lastWhy.empty() ? L"There is no release for this version to follow." : lastWhy;
    return have;
}

// ---- backend (injected: mock in tests, WinHTTP in the app)
struct AuBackend {
    std::function<bool(const std::string& url, int& status, std::string& body)> getText;                 // small GET (the release JSON)
    std::function<bool(const std::string& url, const std::wstring& dest, uint64_t maxBytes)> download;    // GET to a file
    std::function<std::string(const std::wstring& path)> sha256File;
    // 4.0.1.2, optional: a download that continues a partial file and reports (done, total)
    std::function<bool(const std::string& url, const std::wstring& dest, uint64_t size, const std::function<void(uint64_t, uint64_t)>&)> resume;
};

inline AuCheckResult AuCheck(const AuBackend& be, const AuVersion& current, bool betaChannel = false) {
    AuCheckResult r; int status = 0; std::string body;
    if (!AuHostAllowed(kAuRepoApi) || !be.getText || !be.getText(kAuRepoApi, status, body)) { r.status = AuStatus::NetworkError; r.message = L"Could not reach GitHub."; return r; }
    if (status == 404) { r.status = AuStatus::NoRelease; r.message = L"No AnkhCore release has been published on GitHub yet."; return r; }
    if (status != 200) { r.status = AuStatus::NetworkError; r.message = L"GitHub answered with status " + std::to_wstring(status) + L"."; return r; }
    std::wstring why; bool any = false;
    if (!AuPickRelease(body, betaChannel, r.rel, any, why)) {
        if (!any) { r.status = AuStatus::NoRelease; r.message = L"No AnkhCore release has been published on GitHub yet."; }
        else { r.status = AuStatus::Invalid; r.message = why; }
        return r;
    }
    if (AuCompare(r.rel.version, current) > 0) { r.status = AuStatus::Available; r.message = L"AnkhCore " + Utf8ToW(r.rel.tag) + L" is available."; }
    else { r.status = AuStatus::UpToDate; r.message = L"AnkhCore is up to date."; }
    return r;
}

// Downloads the installer to `dest` and verifies its SHA-256. On any failure the file is deleted. Never launches anything.
inline bool AuDownloadVerified(const AuBackend& be, const AuRelease& rel, const std::wstring& dest, std::wstring& why) {
    if (!AuHostAllowed(rel.assetUrl) || !AuValidHex64(rel.sha256) || rel.size == 0 || rel.size > kAuMaxInstallerBytes) { why = L"The release data is not valid."; return false; }
    if (!be.download || !be.sha256File || !be.download(rel.assetUrl, dest, kAuMaxInstallerBytes)) { DeleteFileW(dest.c_str()); why = L"The download failed."; return false; }
    if (be.sha256File(dest) != rel.sha256) { DeleteFileW(dest.c_str()); why = L"The downloaded file does not match the SHA-256 GitHub published. It was deleted and not installed."; return false; }
    return true;
}

// 4.0.1.2: one file of an update. A partial file (<dest>.part) is continued; the result is kept only when its SHA-256 matches.
inline bool AuFetch(const AuBackend& be, const std::string& url, const std::string& sha, uint64_t size, const std::wstring& dest,
                    const std::function<void(uint64_t, uint64_t)>& progress, std::wstring& why) {
    if (!AuHostAllowed(url) || !AuValidHex64(sha) || size == 0 || size > kAuMaxInstallerBytes || !be.sha256File) { why = L"The release data is not valid."; return false; }
    if (GetFileAttributesW(dest.c_str()) != INVALID_FILE_ATTRIBUTES && be.sha256File(dest) == sha) { if (progress) progress(size, size); return true; }   // already here and whole
    const std::wstring part = dest + L".part";
    const bool got = be.resume ? be.resume(url, part, size, progress) : (be.download && be.download(url, part, kAuMaxInstallerBytes));
    if (!got) { if (!be.resume) DeleteFileW(part.c_str()); why = be.resume ? L"The download stopped. What arrived is kept: try again and it continues." : L"The download failed."; return false; }
    if (be.sha256File(part) != sha) { DeleteFileW(part.c_str()); why = L"The downloaded file does not match the SHA-256 GitHub published. It was deleted and not installed."; return false; }
    if (!MoveFileExW(part.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING)) { why = L"The downloaded file could not be saved."; return false; }
    return true;
}
// 4.0.1.2: everything an update needs, into `dir`: the installer, the update pack when the release has one (saved as Core.ankhcore
// beside it, which Setup unpacks), and the owner's signature, which must match. On any refusal nothing is left to run.
inline bool AuDownloadUpdate(const AuBackend& be, const AuRelease& rel, const std::wstring& dir, const uint8_t* pub,
                             const std::function<void(uint64_t, uint64_t)>& progress, std::wstring& why) {
    const std::wstring inst = dir + L"\\AnkhCore_Installer.exe", pack = dir + L"\\Core.ankhcore", sig = dir + L"\\AnkhCore_Update.sig";
    if (rel.sigUrl.empty()) { why = L"This release is not signed by AnkhCore, so it will not be installed."; return false; }
    const uint64_t total = rel.size + rel.packSize;
    if (!AuFetch(be, rel.assetUrl, rel.sha256, rel.size, inst, [&](uint64_t d, uint64_t) { if (progress) progress(d, total); }, why)) return false;
    if (rel.packUrl.empty()) DeleteFileW(pack.c_str());
    else if (!AuFetch(be, rel.packUrl, rel.packSha, rel.packSize, pack, [&](uint64_t d, uint64_t) { if (progress) progress(rel.size + d, total); }, why)) return false;
    std::string text;
    DeleteFileW(sig.c_str());
    if (!AuHostAllowed(rel.sigUrl) || !be.download || !be.download(rel.sigUrl, sig, 4096)) { why = L"The signature of the update could not be downloaded."; return false; }
    { HANDLE f = CreateFileW(sig.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
      if (f != INVALID_HANDLE_VALUE) { char b[512]; DWORD n = 0; if (ReadFile(f, b, sizeof(b), &n, nullptr)) text.assign(b, n); CloseHandle(f); } }
    if (!AuVerify(pub, AuSigText(rel.tag, rel.sha256, rel.packSha), text)) {
        DeleteFileW(inst.c_str()); DeleteFileW(pack.c_str()); DeleteFileW(sig.c_str());
        why = L"The update is not signed with AnkhCore's key. It was deleted and not installed."; return false;
    }
    return true;
}

// ---- live backend (WinHTTP; only the app calls this)
inline bool AuHttpGet(const std::string& url, int& status, std::string* body, HANDLE file, uint64_t maxBytes,
                      uint64_t from = 0, const std::function<void(uint64_t)>* onBytes = nullptr) {
    const std::wstring w = Utf8ToW(url); URL_COMPONENTSW uc{}; wchar_t host[256]{}, path[2048]{};
    uc.dwStructSize = sizeof(uc); uc.lpszHostName = host; uc.dwHostNameLength = 255; uc.lpszUrlPath = path; uc.dwUrlPathLength = 2047;
    if (!WinHttpCrackUrl(w.c_str(), 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) return false;
    HINTERNET s = WinHttpOpen(L"AnkhCore-Updater", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0), c = nullptr, q = nullptr; bool ok = false;
    if (s) { WinHttpSetTimeouts(s, 15000, 15000, 30000, 60000); c = WinHttpConnect(s, host, uc.nPort, 0); }
    if (c) q = WinHttpOpenRequest(c, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (q) {
        std::wstring hdr = L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";
        if (from) hdr += L"Range: bytes=" + std::to_wstring(from) + L"-\r\n";
        if (WinHttpSendRequest(q, hdr.c_str(), static_cast<DWORD>(-1), nullptr, 0, 0, 0) && WinHttpReceiveResponse(q, nullptr)) {
            DWORD sc = 0, len = sizeof(sc); WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &sc, &len, nullptr);
            status = static_cast<int>(sc); ok = true; uint64_t total = from;
            if (sc == 200 && from) { if (!file || SetFilePointer(file, 0, nullptr, FILE_BEGIN) != 0 || !SetEndOfFile(file)) ok = false; total = 0; }   // the server ignored the range: start again
            if (ok && (sc == 200 || (sc == 206 && from))) for (;;) {
                DWORD avail = 0; if (!WinHttpQueryDataAvailable(q, &avail)) { ok = false; break; } if (!avail) break;
                std::array<char, 32 * 1024> buf;
                const DWORD count = std::min<DWORD>(avail, static_cast<DWORD>(buf.size()));
                DWORD got = 0;
                if (!WinHttpReadData(q, buf.data(), count, &got) || !got) { ok = false; break; }
                total += got; if (total > maxBytes) { ok = false; break; }
                if (body) body->append(buf.data(), got);
                if (file) { DWORD wr = 0; if (!WriteFile(file, buf.data(), got, &wr, nullptr) || wr != got) { ok = false; break; } }
                if (onBytes && *onBytes) (*onBytes)(total);
            }
        }
    }
    if (q) WinHttpCloseHandle(q); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    return ok;
}
inline AuBackend AuLiveBackend() {
    AuBackend b;
    b.getText = [](const std::string& url, int& status, std::string& body) { return AuHostAllowed(url) && AuHttpGet(url, status, &body, nullptr, 2u * 1024 * 1024); };
    b.download = [](const std::string& url, const std::wstring& dest, uint64_t maxBytes) {
        if (!AuHostAllowed(url)) return false;
        HANDLE f = CreateFileW(dest.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
        int st = 0; const bool ok = AuHttpGet(url, st, nullptr, f, maxBytes) && st == 200; CloseHandle(f); return ok;
    };
    b.sha256File = [](const std::wstring& p) { return Sha256File(p); };
    b.resume = [](const std::string& url, const std::wstring& dest, uint64_t size, const std::function<void(uint64_t, uint64_t)>& progress) {
        if (!AuHostAllowed(url)) return false;
        HANDLE f = CreateFileW(dest.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER have{};
        if (!GetFileSizeEx(f, &have)) { CloseHandle(f); return false; }
        if (static_cast<uint64_t>(have.QuadPart) > size) {
            if (!SetEndOfFile(f)) { CloseHandle(f); return false; }
            have.QuadPart = 0;
        }
        bool ok = static_cast<uint64_t>(have.QuadPart) == size;
        if (!ok) {
            LARGE_INTEGER zero{};
            if (!SetFilePointerEx(f, zero, nullptr, FILE_END)) { CloseHandle(f); return false; }
            const std::function<void(uint64_t)> on = [&](uint64_t d) { if (progress) progress(d, size); };
            int st = 0; ok = AuHttpGet(url, st, nullptr, f, size, static_cast<uint64_t>(have.QuadPart), &on) && (st == 200 || st == 206);
        }
        LARGE_INTEGER now{};
        ok = ok && GetFileSizeEx(f, &now) && static_cast<uint64_t>(now.QuadPart) == size && FlushFileBuffers(f);
        CloseHandle(f);
        return ok;
    };
    return b;
}

}  // namespace ak
