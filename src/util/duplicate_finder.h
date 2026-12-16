// AnkhCore 3.1 utilities - Duplicate Finder: identical contents only (size, then SHA-256). Never deletes: duplicates go to a quarantine that can be restored.
#pragma once
#include "util_core.h"
#include <bcrypt.h>

namespace ak::util {

enum class HashStatus { Ok, InUse, Denied, Failed, Cancelled };
// SHA-256 of the first `limit` bytes (0 = the whole file). A file someone has open for writing counts as in use.
inline HashStatus HashFile(const std::wstring& path, uint64_t limit, std::string& out, const std::atomic<bool>* cancel = nullptr) {
    out.clear();
    HANDLE f = CreateFileW(Long(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        const DWORD e = GetLastError();
        return e == ERROR_SHARING_VIOLATION ? HashStatus::InUse : e == ERROR_ACCESS_DENIED ? HashStatus::Denied : HashStatus::Failed;
    }
    HashStatus st = HashStatus::Failed;
    BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE hash = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 && BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) >= 0) {
        std::vector<uint8_t> buf(1u << 18);
        uint64_t done = 0;
        for (;;) {
            if (Cancelled(cancel)) { st = HashStatus::Cancelled; break; }
            const uint64_t left = limit ? limit - done : buf.size();
            DWORD got = 0;
            if (!ReadFile(f, buf.data(), static_cast<DWORD>(std::min<uint64_t>(left, buf.size())), &got, nullptr)) {
                if (GetLastError() == ERROR_LOCK_VIOLATION) st = HashStatus::InUse;
                break;
            }
            if (got && BCryptHashData(hash, buf.data(), got, 0) < 0) break;
            done += got;
            if (!got || (limit && done >= limit)) {
                UCHAR digest[32];
                if (BCryptFinishHash(hash, digest, 32, 0) >= 0) { out.assign(reinterpret_cast<char*>(digest), 32); st = HashStatus::Ok; }
                break;
            }
        }
    }
    if (hash) BCryptDestroyHash(hash);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(f);
    return st;
}
inline std::wstring HashHex(const std::string& digest) { return Hex(reinterpret_cast<const uint8_t*>(digest.data()), digest.size()); }

struct DupOptions {
    uint64_t minSize = 1;            // empty files are never reported
    bool includeHidden = false;
    std::vector<std::wstring> excludedFolders;
    std::set<std::wstring> excludedExts;
};
struct DupFile { std::wstring path; FileStamp stamp; };
struct DupGroup {
    uint64_t size = 0;
    std::string hash;
    std::vector<DupFile> files;      // two or more, oldest first (the suggested original)
    uint64_t Reclaimable() const { return files.empty() ? 0 : size * (files.size() - 1); }
};
struct DupReport {
    std::wstring error;
    std::vector<DupGroup> groups;    // biggest waste first
    size_t scanned = 0, inUse = 0, unreadable = 0, hardLinks = 0;
    uint64_t reclaimable = 0;
    WalkStats walk;
    bool cancelled = false;
};
inline DupReport FindDuplicates(const std::vector<std::wstring>& folders, const DupOptions& o, const ProtectedRoots& roots,
                                const std::atomic<bool>* cancel = nullptr, const std::function<void(size_t done, size_t total)>& progress = {}) {
    DupReport r;
    std::map<uint64_t, std::vector<std::wstring>> bySize;
    std::set<std::wstring> seenPaths;
    for (const auto& folder : folders) {
        const std::wstring real = RealPath(FullPath(folder));
        if (real.empty() || !DirExists(Long(real))) { r.error = L"The folder does not exist: " + folder; return r; }
        // A whole drive may be scanned (the protected trees inside it are skipped), but not a protected folder itself.
        for (const auto& t : roots.trees)
            if (IsUnder(real, t)) { r.error = L"Windows and program folders are not scanned: " + t; return r; }
        WalkOptions w;
        w.includeHidden = o.includeHidden; w.skipCloudOnly = true; w.excludedExts = o.excludedExts;
        w.excludedFolders = o.excludedFolders; w.protectedRoots = roots;
        const WalkStats s = Walk(real, w, [&](const WalkFile& f) {
            if (f.size >= std::max<uint64_t>(o.minSize, 1) && seenPaths.insert(Lower(f.path)).second) { bySize[f.size].push_back(f.path); ++r.scanned; }
        }, cancel);
        r.walk.denied += s.denied; r.walk.links += s.links; r.walk.hidden += s.hidden; r.walk.system += s.system;
        r.walk.excluded += s.excluded; r.walk.cloud += s.cloud; r.walk.protectedDirs += s.protectedDirs;
        if (s.cancelled) { r.cancelled = true; return r; }
    }
    size_t total = 0, done = 0;
    for (const auto& kv : bySize) if (kv.second.size() > 1) total += kv.second.size();
    constexpr uint64_t kHead = 1u << 16;
    for (const auto& kv : bySize) {
        if (kv.second.size() < 2) continue;
        std::map<std::string, std::vector<DupFile>> byHead;
        std::set<std::pair<uint32_t, uint64_t>> ids;
        for (const auto& path : kv.second) {
            if (Cancelled(cancel)) { r.cancelled = true; r.groups.clear(); r.reclaimable = 0; return r; }
            if (progress) progress(++done, total);
            DupFile d; d.path = path; d.stamp = StampOf(path);
            if (!d.stamp.ok || d.stamp.size != kv.first) { ++r.unreadable; continue; }
            // Two names of one file (a hard link) take no extra space and are not duplicates.
            if (d.stamp.id && !ids.insert({ d.stamp.volume, d.stamp.id }).second) { ++r.hardLinks; continue; }
            std::string head;
            const HashStatus hs = HashFile(path, kHead, head, cancel);
            if (hs == HashStatus::Cancelled) { r.cancelled = true; r.groups.clear(); r.reclaimable = 0; return r; }
            if (hs == HashStatus::InUse) { ++r.inUse; continue; }
            if (hs != HashStatus::Ok) { ++r.unreadable; continue; }
            byHead[head].push_back(std::move(d));
        }
        for (auto& hk : byHead) {
            if (hk.second.size() < 2) continue;
            std::map<std::string, std::vector<DupFile>> byFull;
            for (auto& d : hk.second) {
                std::string full = hk.first;
                if (kv.first > kHead) {
                    const HashStatus hs = HashFile(d.path, 0, full, cancel);
                    if (hs == HashStatus::Cancelled) { r.cancelled = true; r.groups.clear(); r.reclaimable = 0; return r; }
                    if (hs == HashStatus::InUse) { ++r.inUse; continue; }
                    if (hs != HashStatus::Ok) { ++r.unreadable; continue; }
                }
                byFull[full].push_back(d);
            }
            for (auto& fk : byFull) {
                if (fk.second.size() < 2) continue;
                DupGroup g; g.size = kv.first; g.hash = fk.first; g.files = fk.second;
                std::sort(g.files.begin(), g.files.end(), [](const DupFile& a, const DupFile& b) {
                    return a.stamp.mtime != b.stamp.mtime ? a.stamp.mtime < b.stamp.mtime
                         : a.path.size() != b.path.size() ? a.path.size() < b.path.size() : _wcsicmp(a.path.c_str(), b.path.c_str()) < 0;
                });
                r.reclaimable += g.Reclaimable();
                r.groups.push_back(std::move(g));
            }
        }
    }
    std::sort(r.groups.begin(), r.groups.end(), [](const DupGroup& a, const DupGroup& b) { return a.Reclaimable() > b.Reclaimable(); });
    return r;
}
// The quarantine sits on the same drive as the file, so moving there is instant and cannot half-copy.
inline std::wstring DefaultQuarantineRoot(const std::wstring& file) { return file.substr(0, 3) + L"AnkhCore Quarantine"; }

struct QuarantineResult {
    std::wstring error;              // non-empty = nothing was moved
    std::wstring journalPath;        // UndoJournal() puts the files back
    size_t moved = 0;
    uint64_t bytes = 0;
    bool cancelled = false;
    std::vector<OpIssue> skipped;
};
// `selected[g]` holds the indexes of group g to move. At least one file of every group must stay, and a file is moved only after
// one of the files that stay has just been re-read and still matches it.
inline QuarantineResult QuarantineDuplicates(const std::vector<DupGroup>& groups, const std::vector<std::set<size_t>>& selected,
                                             const std::wstring& journalDir, const std::function<std::wstring(const std::wstring&)>& quarantineRootFor,
                                             const ProtectedRoots& roots, const std::atomic<bool>* cancel = nullptr) {
    QuarantineResult r;
    size_t count = 0;
    if (selected.size() != groups.size()) { r.error = L"The selection does not match the results."; return r; }
    for (size_t g = 0; g < groups.size(); ++g) {
        if (selected[g].empty()) continue;
        if (*selected[g].rbegin() >= groups[g].files.size()) { r.error = L"The selection does not match the results."; return r; }
        if (selected[g].size() >= groups[g].files.size()) { r.error = L"Keep at least one copy in every group. All copies of " + NameOf(groups[g].files[0].path) + L" are selected."; return r; }
        count += selected[g].size();
    }
    if (!count) { r.error = L"No file is selected."; return r; }
    Journal j;
    if (!MakeDirs(journalDir, nullptr)) { r.error = L"The history folder could not be created, so nothing was moved."; return r; }
    r.journalPath = NewJournalPath(journalDir, L"quarantine");
    if (!j.Create(r.journalPath, L"Quarantine " + std::to_wstring(count) + L" duplicate files")) { r.error = L"The journal could not be created, so nothing was moved."; return r; }
    std::wstring batch = NameOf(r.journalPath);
    batch = batch.substr(0, batch.find_last_of(L'.'));
    for (size_t g = 0; g < groups.size(); ++g) {
        for (size_t i : selected[g]) {
            if (Cancelled(cancel)) { r.cancelled = true; return r; }
            const DupFile& d = groups[g].files[i];
            const std::wstring dir = ParentOf(d.path);
            bool isProtected = false;
            for (const auto& t : roots.trees) isProtected = isProtected || IsUnder(dir, t);
            if (isProtected) { r.skipped.push_back({ d.path, L"It is in a Windows or program folder." }); continue; }
            std::string now;
            const HashStatus hs = HashFile(d.path, 0, now, cancel);
            if (hs == HashStatus::Cancelled) { r.cancelled = true; return r; }
            if (hs != HashStatus::Ok) { r.skipped.push_back({ d.path, hs == HashStatus::InUse ? L"The file is in use." : L"The file could not be read." }); continue; }
            if (now != groups[g].hash) { r.skipped.push_back({ d.path, L"The file changed after the scan." }); continue; }
            bool keptMatches = false;
            for (size_t k = 0; k < groups[g].files.size() && !keptMatches; ++k) {
                if (selected[g].count(k)) continue;
                const FileStamp ks = StampOf(groups[g].files[k].path);
                std::string other;
                keptMatches = ks.ok && !OneFileOnDisk(ks, d.stamp) && !SamePath(groups[g].files[k].path, d.path) &&
                              HashFile(groups[g].files[k].path, 0, other, cancel) == HashStatus::Ok && other == now;
            }
            if (!keptMatches) { r.skipped.push_back({ d.path, L"No unchanged copy remains, so this one stays." }); continue; }
            const std::wstring to = UniquePath(JoinPath(JoinPath(quarantineRootFor(d.path), batch), std::to_wstring(g + 1)), NameOf(d.path));
            const std::wstring why = to.empty() ? std::wstring(L"No free name was found.") : JournaledMove(j, d.path, to);
            if (why.empty()) { ++r.moved; r.bytes += groups[g].size; } else r.skipped.push_back({ d.path, why });
        }
    }
    return r;
}
// A spreadsheet must not run a file name as a formula.
inline std::wstring CsvField(std::wstring s) {
    if (!s.empty() && wcschr(L"=+-@", s[0])) s.insert(s.begin(), L'\'');
    std::wstring out = L"\"";
    for (wchar_t c : s) { if (c == L'"') out += L'"'; out += c; }
    return out + L"\"";
}
inline std::string DuplicateReportCsv(const DupReport& r) {
    std::wstring out = L"Group,Size in bytes,SHA-256,Path\r\n";
    for (size_t g = 0; g < r.groups.size(); ++g)
        for (const auto& f : r.groups[g].files)
            out += std::to_wstring(g + 1) + L"," + std::to_wstring(r.groups[g].size) + L"," + HashHex(r.groups[g].hash) + L"," + CsvField(f.path) + L"\r\n";
    return "\xEF\xBB\xBF" + WToUtf8(out);   // the mark lets Excel read Arabic and other names correctly
}

}  // namespace ak::util
