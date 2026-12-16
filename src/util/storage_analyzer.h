// AnkhCore 3.1 utilities - Storage Analyzer: where the space went. Reads only; it never deletes or moves anything.
#pragma once
#include "file_architect.h"
#include <queue>

namespace ak::util {

struct StorFile { std::wstring path; uint64_t size = 0, mtime = 0; };
struct StorFolder { std::wstring path; uint64_t bytes = 0, files = 0; };   // includes everything below
struct StorType { std::wstring key; uint64_t bytes = 0, files = 0; };
struct StorOptions {
    size_t topCount = 100;            // how many files each list keeps
    int oldDays = 365;                // "old" = not modified for this long
    bool includeHidden = true;
};
struct StorReport {
    std::wstring error, root;
    uint64_t bytes = 0, files = 0, folders = 0;
    uint64_t driveTotal = 0, driveFree = 0;
    std::vector<StorFile> largest, oldest, recent;     // oldest = the LARGEST of the old files
    uint64_t oldBytes = 0, oldFiles = 0;
    std::vector<StorFolder> allFolders;                // largest first
    std::vector<StorType> byExtension, byCategory;     // largest first
    WalkStats walk;                                    // walk.denied > 0 means the totals are lower than the truth
};
// The direct sub-folders of `parent`, largest first (for drilling down without scanning again).
inline std::vector<StorFolder> ChildFolders(const StorReport& r, const std::wstring& parent) {
    std::vector<StorFolder> out;
    for (const auto& f : r.allFolders)
        if (!SamePath(f.path, parent) && SamePath(ParentOf(f.path), parent)) out.push_back(f);
    return out;
}
// Keeps the `max` best items without holding every file in memory.
class TopFiles {
public:
    TopFiles(size_t max, bool bySize) : max_(max), bySize_(bySize) {}
    void Add(const StorFile& f) {
        if (!max_) return;
        if (items_.size() < max_) { items_.push_back(f); std::push_heap(items_.begin(), items_.end(), Greater()); }
        else if (Key(f) > Key(items_.front())) {
            std::pop_heap(items_.begin(), items_.end(), Greater()); items_.back() = f; std::push_heap(items_.begin(), items_.end(), Greater());
        }
    }
    std::vector<StorFile> Take() {
        std::sort(items_.begin(), items_.end(), Greater());
        return std::move(items_);
    }
private:
    uint64_t Key(const StorFile& f) const { return bySize_ ? f.size : f.mtime; }
    std::function<bool(const StorFile&, const StorFile&)> Greater() const {
        const bool s = bySize_;
        return [s](const StorFile& a, const StorFile& b) { return (s ? a.size : a.mtime) > (s ? b.size : b.mtime); };
    }
    std::vector<StorFile> items_;
    size_t max_; bool bySize_;
};
inline uint64_t NowFileTime() {
    FILETIME ft; GetSystemTimeAsFileTime(&ft);
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}
// Any folder or drive may be measured, Windows included. `progress` gets the running file count now and then.
inline StorReport AnalyzeStorage(const std::wstring& folder, const StorOptions& o, const std::atomic<bool>* cancel = nullptr,
                                 const std::function<void(uint64_t files, uint64_t bytes)>& progress = {}) {
    StorReport r;
    r.root = RealPath(FullPath(folder));
    if (r.root.empty() || !DirExists(Long(r.root))) { r.error = L"The folder does not exist."; return r; }
    ULARGE_INTEGER avail{}, total{}, free{};
    if (GetDiskFreeSpaceExW(Long(JoinPath(r.root, L"")).c_str(), &avail, &total, &free)) { r.driveTotal = total.QuadPart; r.driveFree = free.QuadPart; }

    std::map<std::wstring, StorFolder> folders;      // key = lower-case path; own files only until the roll-up
    folders[Lower(r.root)] = { r.root, 0, 0 };
    std::map<std::wstring, StorType> ext, cat;
    std::map<std::wstring, std::wstring> categoryOf;
    std::wstring otherName = L"Other";
    for (const auto& c : DefaultArchCategories()) for (const auto& e : c.exts) categoryOf[e] = c.folder;
    TopFiles largest(o.topCount, true), oldest(o.topCount, true), recent(o.topCount, false);
    const uint64_t oldLine = NowFileTime() - static_cast<uint64_t>(std::max(o.oldDays, 0)) * 864000000000ull;

    WalkOptions w; w.includeHidden = o.includeHidden; w.includeSystem = true;
    r.walk = Walk(r.root, w, [&](const WalkFile& f) {
        const StorFile s{ f.path, f.size, f.mtime };
        r.bytes += f.size; ++r.files;
        StorFolder& own = folders[Lower(ParentOf(f.path))];
        if (own.path.empty()) own.path = ParentOf(f.path);
        own.bytes += f.size; ++own.files;
        const std::wstring e = ExtOf(f.name);
        StorType& te = ext[e]; te.key = e; te.bytes += f.size; ++te.files;
        const auto at = categoryOf.find(e);
        const std::wstring cn = at == categoryOf.end() ? otherName : at->second;
        StorType& tc = cat[cn]; tc.key = cn; tc.bytes += f.size; ++tc.files;
        largest.Add(s); recent.Add(s);
        if (f.mtime < oldLine) { oldest.Add(s); r.oldBytes += f.size; ++r.oldFiles; }
        if (progress && r.files % 2000 == 0) progress(r.files, r.bytes);
    }, cancel, [&](const std::wstring& d) { folders[Lower(d)].path = d; ++r.folders; });
    if (r.walk.cancelled) { r.error = L"Cancelled."; return r; }

    // Roll sizes up: longest paths first, each added to its parent.
    std::vector<StorFolder*> order;
    for (auto& kv : folders) order.push_back(&kv.second);
    std::sort(order.begin(), order.end(), [](const StorFolder* a, const StorFolder* b) { return a->path.size() > b->path.size(); });
    for (StorFolder* f : order) {
        if (SamePath(f->path, r.root)) continue;
        auto up = folders.find(Lower(ParentOf(f->path)));
        if (up != folders.end()) { up->second.bytes += f->bytes; up->second.files += f->files; }
    }
    for (auto& kv : folders) r.allFolders.push_back(kv.second);
    std::sort(r.allFolders.begin(), r.allFolders.end(), [](const StorFolder& a, const StorFolder& b) { return a.bytes != b.bytes ? a.bytes > b.bytes : a.path.size() < b.path.size(); });
    auto sorted = [](std::map<std::wstring, StorType>& m) {
        std::vector<StorType> v;
        for (auto& kv : m) v.push_back(kv.second);
        std::sort(v.begin(), v.end(), [](const StorType& a, const StorType& b) { return a.bytes > b.bytes; });
        return v;
    };
    r.byExtension = sorted(ext); r.byCategory = sorted(cat);
    r.largest = largest.Take(); r.oldest = oldest.Take(); r.recent = recent.Take();
    return r;
}

}  // namespace ak::util
