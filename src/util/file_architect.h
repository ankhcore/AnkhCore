// AnkhCore 3.1 utilities - File Architect: sort the files of a folder into category sub-folders. Preview first, journaled, undoable.
#pragma once
#include "util_core.h"

namespace ak::util {

struct ArchCategory {
    std::wstring id, folder;          // `folder` is the user-editable destination name
    std::set<std::wstring> exts;      // lower case, no dot
    bool enabled = true;
};
inline std::vector<ArchCategory> DefaultArchCategories() {
    return {
        { L"images", L"Images", { L"jpg", L"jpeg", L"png", L"webp", L"bmp", L"gif", L"svg", L"tif", L"tiff", L"ico" } },
        { L"videos", L"Videos", { L"mp4", L"mkv", L"avi", L"mov", L"wmv", L"webm" } },
        { L"audio", L"Audio", { L"mp3", L"wav", L"flac", L"aac", L"ogg", L"m4a" } },
        { L"documents", L"Documents", { L"pdf", L"doc", L"docx", L"xls", L"xlsx", L"ppt", L"pptx", L"txt", L"rtf", L"csv" } },
        { L"archives", L"Archives", { L"zip", L"rar", L"7z", L"tar", L"gz" } },
        { L"applications", L"Applications", { L"exe", L"msi", L"msix" } },
        { L"development", L"Development", { L"cs", L"cpp", L"h", L"py", L"js", L"ts", L"html", L"css", L"json", L"xml", L"sql" } },
        { L"fonts", L"Fonts", { L"ttf", L"otf", L"woff", L"woff2", L"fon" } },
        { L"shortcuts", L"Shortcuts", { L"lnk", L"url" } },
        { L"other", L"Other", {} },   // everything no other category claims
    };
}
struct ArchOptions {
    bool recursive = false;
    bool includeHidden = false;
    std::vector<std::wstring> excludedFolders;
    std::set<std::wstring> excludedExts;
    std::vector<ArchCategory> categories = DefaultArchCategories();   // a user's custom extension rule = an extension added to one category
};
struct ArchItem {
    std::wstring from, to, categoryId;
    FileStamp stamp;
    bool renamed = false;   // the name was changed to avoid a conflict
};
struct ArchCount { std::wstring categoryId, folder; size_t files = 0; uint64_t bytes = 0; };
struct ArchPlan {
    std::wstring error;               // non-empty = no plan
    std::wstring root;
    std::vector<ArchItem> items;
    std::vector<ArchCount> counts;    // only categories that got files
    uint64_t bytes = 0;
    size_t alreadySorted = 0, leftAlone = 0;
    WalkStats walk;
};
inline std::wstring ValidateArchCategories(const std::vector<ArchCategory>& cats) {
    std::set<std::wstring> exts;
    for (const auto& c : cats) {
        if (!c.enabled) continue;
        if (!ValidFileName(c.folder)) return L"\"" + c.folder + L"\" is not a valid folder name.";
        for (const auto& e : c.exts)
            if (!exts.insert(Lower(e)).second) return L"The extension ." + e + L" is in two categories.";
    }
    return {};
}
// Desktop/folder bookkeeping files and half-finished downloads stay where they are.
inline bool ArchLeaveAlone(const std::wstring& name) {
    const std::wstring n = Lower(name);
    if (n == L"desktop.ini" || n == L"thumbs.db" || StartsWith(name, L"~$")) return true;
    const std::wstring e = ExtOf(name);
    return e == L"crdownload" || e == L"part" || e == L"partial" || e == L"download" || e == L"tmp";
}
// Reads only.
inline ArchPlan PlanOrganize(const std::wstring& folder, const ArchOptions& o, const ProtectedRoots& roots, const std::atomic<bool>* cancel = nullptr) {
    ArchPlan p;
    p.error = ValidateArchCategories(o.categories);
    if (p.error.empty()) p.error = CheckWorkFolder(folder, roots, &p.root);
    if (!p.error.empty()) return p;
    const ArchCategory* other = nullptr;
    for (const auto& c : o.categories) if (c.id == L"other") other = &c;

    std::vector<WalkFile> files;
    WalkOptions w;
    w.recursive = o.recursive; w.includeHidden = o.includeHidden; w.excludedExts = o.excludedExts; w.protectedRoots = roots;
    w.excludedFolders = o.excludedFolders;
    // With sub-folders on, the destination folders themselves are not re-sorted.
    for (const auto& c : o.categories) if (c.enabled) w.excludedFolders.push_back(JoinPath(p.root, c.folder));
    p.walk = Walk(p.root, w, [&](const WalkFile& f) { files.push_back(f); }, cancel);
    if (p.walk.cancelled) { p.error = L"Cancelled."; return p; }
    std::sort(files.begin(), files.end(), [](const WalkFile& a, const WalkFile& b) { return _wcsicmp(a.path.c_str(), b.path.c_str()) < 0; });

    std::set<std::wstring> reserved;
    std::map<std::wstring, size_t> countAt;
    for (const auto& f : files) {
        if (Cancelled(cancel)) { p.error = L"Cancelled."; p.items.clear(); return p; }
        if (ArchLeaveAlone(f.name)) { ++p.leftAlone; continue; }
        const std::wstring ext = ExtOf(f.name);
        const ArchCategory* cat = nullptr;
        bool claimed = false;
        for (const auto& c : o.categories)
            if (c.exts.count(ext)) { claimed = true; if (c.enabled) cat = &c; break; }
        // A file of a switched-off category stays put; it does not fall through to "Other".
        if (!claimed && other && other->enabled) cat = other;
        if (!cat) { ++p.leftAlone; continue; }
        const std::wstring destDir = JoinPath(p.root, cat->folder);
        if (SamePath(ParentOf(f.path), destDir)) { ++p.alreadySorted; continue; }
        const DWORD destAttr = GetFileAttributesW(Long(destDir).c_str());
        if (destAttr != INVALID_FILE_ATTRIBUTES && (!(destAttr & FILE_ATTRIBUTE_DIRECTORY) || (destAttr & FILE_ATTRIBUTE_REPARSE_POINT))) {
            p.error = L"\"" + cat->folder + L"\" already exists and is a file or a link. Choose another folder name.";
            p.items.clear(); return p;
        }
        ArchItem it;
        it.from = f.path; it.categoryId = cat->id;
        it.to = UniquePath(destDir, f.name, reserved);
        it.stamp = StampOf(f.path);
        if (it.to.empty() || !it.stamp.ok) { ++p.leftAlone; continue; }
        it.renamed = !SamePath(NameOf(it.to), f.name);
        reserved.insert(Lower(it.to));
        auto at = countAt.find(cat->id);
        if (at == countAt.end()) { at = countAt.emplace(cat->id, p.counts.size()).first; p.counts.push_back({ cat->id, cat->folder }); }
        ++p.counts[at->second].files; p.counts[at->second].bytes += it.stamp.size;
        p.bytes += it.stamp.size;
        p.items.push_back(std::move(it));
    }
    return p;
}
struct ArchResult {
    std::wstring error;          // non-empty = nothing was attempted
    std::wstring journalPath;
    size_t moved = 0;
    bool cancelled = false;      // what was already moved stays moved, and can be undone
    std::vector<OpIssue> skipped;
};
inline ArchResult ExecuteOrganize(const ArchPlan& plan, const std::wstring& journalDir, const std::atomic<bool>* cancel = nullptr,
                                  const std::function<void(size_t done, size_t total)>& progress = {}) {
    ArchResult r;
    if (!plan.error.empty()) { r.error = plan.error; return r; }
    if (plan.items.empty()) { r.error = L"There is nothing to organize."; return r; }
    Journal j;
    if (!MakeDirs(journalDir, nullptr)) { r.error = L"The history folder could not be created, so nothing was moved."; return r; }
    r.journalPath = NewJournalPath(journalDir, L"organize");
    if (!j.Create(r.journalPath, L"Organize " + plan.root)) { r.error = L"The undo journal could not be created, so nothing was moved."; return r; }
    for (size_t i = 0; i < plan.items.size(); ++i) {
        if (Cancelled(cancel)) { r.cancelled = true; break; }
        const ArchItem& it = plan.items[i];
        // The destination may have been taken since the preview: pick the next free name instead of failing or overwriting.
        const std::wstring to = PathTaken(it.to) ? UniquePath(ParentOf(it.to), NameOf(it.from)) : it.to;
        const std::wstring why = to.empty() ? std::wstring(L"No free name was found.") : JournaledMove(j, it.from, to, &it.stamp);
        if (why.empty()) ++r.moved; else r.skipped.push_back({ it.from, why });
        if (progress) progress(i + 1, plan.items.size());
    }
    return r;
}

}  // namespace ak::util
