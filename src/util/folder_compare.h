// AnkhCore 3.1 utilities - Folder Compare, with an optional "copy what is missing" step. It never overwrites and never deletes.
#pragma once
#include "duplicate_finder.h"

namespace ak::util {

enum class CmpState { OnlyA, OnlyB, Same, Different, Unreadable };
struct CmpEntry {
    std::wstring rel;                // path below the two folders
    CmpState state = CmpState::Same;
    uint64_t sizeA = 0, sizeB = 0, timeA = 0, timeB = 0;
};
struct CmpOptions {
    bool byContent = true;           // false = size and modified time only (faster, less certain)
    bool includeHidden = true;
    std::vector<std::wstring> excludedFolders;
};
struct CmpReport {
    std::wstring error, rootA, rootB;
    std::vector<CmpEntry> files;                     // sorted by relative path
    std::vector<std::wstring> dirsOnlyA, dirsOnlyB;  // relative
    size_t onlyA = 0, onlyB = 0, same = 0, different = 0, unreadable = 0;
    WalkStats walkA, walkB;
    bool byContent = true;
};
inline CmpReport CompareFolders(const std::wstring& a, const std::wstring& b, const CmpOptions& o, const std::atomic<bool>* cancel = nullptr) {
    CmpReport r;
    r.byContent = o.byContent;
    r.rootA = RealPath(FullPath(a)); r.rootB = RealPath(FullPath(b));
    if (r.rootA.empty() || r.rootB.empty() || !DirExists(Long(r.rootA)) || !DirExists(Long(r.rootB))) { r.error = L"Both folders must exist."; return r; }
    if (IsUnder(r.rootA, r.rootB) || IsUnder(r.rootB, r.rootA)) { r.error = L"Choose two separate folders: one must not be inside the other."; return r; }
    struct Side { std::map<std::wstring, std::pair<std::wstring, WalkFile>> files; std::map<std::wstring, std::wstring> dirs; };
    auto scan = [&](const std::wstring& root, Side& s, WalkStats& st) {
        auto rel = [&](const std::wstring& p) { return p.substr(root.size() + (root.back() == L'\\' ? 0 : 1)); };
        WalkOptions w; w.includeHidden = o.includeHidden; w.excludedFolders = o.excludedFolders;
        st = Walk(root, w, [&](const WalkFile& f) { s.files[Lower(rel(f.path))] = { rel(f.path), f }; }, cancel,
                  [&](const std::wstring& d) { s.dirs[Lower(rel(d))] = rel(d); });
    };
    Side sa, sb;
    scan(r.rootA, sa, r.walkA);
    if (!r.walkA.cancelled) scan(r.rootB, sb, r.walkB);
    if (r.walkA.cancelled || r.walkB.cancelled) { r.error = L"Cancelled."; return r; }
    for (const auto& kv : sa.dirs) if (!sb.dirs.count(kv.first)) r.dirsOnlyA.push_back(kv.second);
    for (const auto& kv : sb.dirs) if (!sa.dirs.count(kv.first)) r.dirsOnlyB.push_back(kv.second);
    std::map<std::wstring, CmpEntry> all;
    for (const auto& kv : sa.files) {
        CmpEntry e; e.rel = kv.second.first; e.state = CmpState::OnlyA;
        e.sizeA = kv.second.second.size; e.timeA = kv.second.second.mtime;
        all[kv.first] = e;
    }
    for (const auto& kv : sb.files) {
        auto at = all.find(kv.first);
        if (at == all.end()) {
            CmpEntry e; e.rel = kv.second.first; e.state = CmpState::OnlyB;
            e.sizeB = kv.second.second.size; e.timeB = kv.second.second.mtime;
            all[kv.first] = e; continue;
        }
        CmpEntry& e = at->second;
        e.sizeB = kv.second.second.size; e.timeB = kv.second.second.mtime;
        if (Cancelled(cancel)) { r.error = L"Cancelled."; return r; }
        if (e.sizeA != e.sizeB) e.state = CmpState::Different;
        else if (!o.byContent) {
            // FAT and many network shares keep write times only to 2 seconds.
            const uint64_t gap = e.timeA > e.timeB ? e.timeA - e.timeB : e.timeB - e.timeA;
            e.state = gap <= 20000000ull ? CmpState::Same : CmpState::Different;
        } else {
            std::string ha, hb;
            const HashStatus x = HashFile(JoinPath(r.rootA, e.rel), 0, ha, cancel);
            const HashStatus y = x == HashStatus::Ok ? HashFile(JoinPath(r.rootB, kv.second.first), 0, hb, cancel) : x;
            if (x == HashStatus::Cancelled || y == HashStatus::Cancelled) { r.error = L"Cancelled."; return r; }
            e.state = x != HashStatus::Ok || y != HashStatus::Ok ? CmpState::Unreadable : ha == hb ? CmpState::Same : CmpState::Different;
        }
    }
    for (auto& kv : all) {
        switch (kv.second.state) {
            case CmpState::OnlyA: ++r.onlyA; break;
            case CmpState::OnlyB: ++r.onlyB; break;
            case CmpState::Same: ++r.same; break;
            case CmpState::Different: ++r.different; break;
            default: ++r.unreadable; break;
        }
        r.files.push_back(std::move(kv.second));
    }
    return r;
}
struct CopyPlanItem { std::wstring from, to; uint64_t size = 0; };
// The preview of a synchronisation: only the files that one side is missing. Files that differ are left for the user to decide.
inline std::vector<CopyPlanItem> PlanCopyMissing(const CmpReport& r, bool aToB) {
    std::vector<CopyPlanItem> plan;
    if (!r.error.empty()) return plan;
    for (const auto& e : r.files)
        if (e.state == (aToB ? CmpState::OnlyA : CmpState::OnlyB))
            plan.push_back({ JoinPath(aToB ? r.rootA : r.rootB, e.rel), JoinPath(aToB ? r.rootB : r.rootA, e.rel), aToB ? e.sizeA : e.sizeB });
    return plan;
}
struct CopyResult { size_t copied = 0; uint64_t bytes = 0; bool cancelled = false; std::vector<OpIssue> skipped; };
inline CopyResult ExecuteCopy(const std::vector<CopyPlanItem>& plan, const ProtectedRoots& roots, const std::atomic<bool>* cancel = nullptr,
                              const std::function<void(size_t done, size_t total)>& progress = {}) {
    CopyResult r;
    struct Ctx { const std::atomic<bool>* cancel; };
    Ctx ctx{ cancel };
    const LPPROGRESS_ROUTINE tick = [](LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD, HANDLE, HANDLE, LPVOID p) -> DWORD {
        return Cancelled(static_cast<Ctx*>(p)->cancel) ? PROGRESS_CANCEL : PROGRESS_CONTINUE;
    };
    for (size_t i = 0; i < plan.size(); ++i) {
        if (Cancelled(cancel)) { r.cancelled = true; break; }
        const CopyPlanItem& c = plan[i];
        const std::wstring dir = ParentOf(c.to);
        std::wstring why;
        for (const auto& t : roots.trees) if (IsUnder(dir, t)) why = L"The destination is a Windows or program folder.";
        if (kTestBuild && !InTestArea(c.to)) { TestRefused(L"copy to " + c.to); why = L"Refused in the test build."; }
        if (why.empty() && PathTaken(c.to)) why = L"A file with this name now exists. Nothing was overwritten.";
        if (why.empty() && !MakeDirs(dir, nullptr)) why = L"The destination folder could not be created.";
        // A junction placed below the destination must not send the copy somewhere else.
        if (why.empty() && !SamePath(RealPath(dir), dir)) why = L"The destination folder is a link to another place.";
        if (why.empty() && !CopyFileExW(Long(c.from).c_str(), Long(c.to).c_str(), tick, &ctx, nullptr, COPY_FILE_FAIL_IF_EXISTS)) {
            if (GetLastError() == ERROR_REQUEST_ABORTED) { r.cancelled = true; break; }   // Windows removes the partial copy
            why = L"Windows could not copy the file (error " + std::to_wstring(GetLastError()) + L").";
        }
        if (why.empty()) { ++r.copied; r.bytes += c.size; } else r.skipped.push_back({ c.from, why });
        if (progress) progress(i + 1, plan.size());
    }
    return r;
}

}  // namespace ak::util
