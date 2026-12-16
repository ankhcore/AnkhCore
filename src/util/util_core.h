// AnkhCore 3.1 utilities - shared safe file operations: path guards, directory walking, and journaled moves with undo.
// No UI in here. Rules every utility relies on:
//   - a file is only ever MOVED inside one volume (atomic, contents and metadata untouched) and never onto an existing name;
//   - every move is written to a journal and flushed BEFORE it happens, so a crash leaves a journal that can still be undone;
//   - undo moves a file back only when it is the very same file (volume + file id), unchanged in size and write time;
//   - junctions and symbolic links are never followed or moved.
#pragma once
#include "../base.h"
#include <atomic>
#include <ctime>

namespace ak::util {

// ---------------------------------------------------------------- paths
// \\?\ form, so paths longer than MAX_PATH work.
inline std::wstring Long(const std::wstring& p) {
    if (StartsWith(p, L"\\\\?\\")) return p;
    if (StartsWith(p, L"\\\\")) return L"\\\\?\\UNC\\" + p.substr(2);
    return L"\\\\?\\" + p;
}
inline std::wstring Unlong(const std::wstring& p) {
    if (StartsWith(p, L"\\\\?\\UNC\\")) return L"\\\\" + p.substr(8);
    if (StartsWith(p, L"\\\\?\\")) return p.substr(4);
    return p;
}
inline std::wstring TrimSlash(std::wstring p) {
    while (p.size() > 3 && p.back() == L'\\') p.pop_back();
    return p;
}
// Absolute path without "..", forward slashes or a trailing slash (a drive root keeps it: "C:\").
inline std::wstring FullPath(const std::wstring& p) {
    if (p.empty()) return {};
    std::wstring s = Slashes(p);
    if (s.size() == 2 && s[1] == L':') s += L'\\';
    std::vector<wchar_t> buf(32768);
    const DWORD n = GetFullPathNameW(s.c_str(), static_cast<DWORD>(buf.size()), buf.data(), nullptr);
    if (!n || n >= buf.size()) return {};
    return TrimSlash(std::wstring(buf.data(), n));
}
// Where an EXISTING file or folder really is, with every junction, link and short (8.3) name resolved. Empty if it cannot be opened.
inline std::wstring RealPath(const std::wstring& p) {
    HANDLE h = CreateFileW(Long(p).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    std::vector<wchar_t> buf(32768);
    const DWORD n = GetFinalPathNameByHandleW(h, buf.data(), static_cast<DWORD>(buf.size()), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    CloseHandle(h);
    if (!n || n >= buf.size()) return {};
    return TrimSlash(Unlong(std::wstring(buf.data(), n)));
}
inline bool SamePath(const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }
// True when `path` is `root` itself or anywhere below it.
inline bool IsUnder(const std::wstring& path, const std::wstring& root) {
    if (root.empty() || path.size() < root.size() || _wcsnicmp(path.c_str(), root.c_str(), root.size()) != 0) return false;
    return path.size() == root.size() || root.back() == L'\\' || path[root.size()] == L'\\';
}
inline std::wstring JoinPath(const std::wstring& dir, const std::wstring& name) {
    return !dir.empty() && dir.back() == L'\\' ? dir + name : dir + L"\\" + name;
}
inline std::wstring ParentOf(const std::wstring& p) {
    const std::wstring d = DirOf(p);
    return d.size() == 2 && d[1] == L':' ? d + L"\\" : d;
}
inline bool IsDriveRoot(const std::wstring& p) { return p.size() == 3 && p[1] == L':' && p[2] == L'\\'; }

struct ProtectedRoots {
    std::vector<std::wstring> trees;   // the folder and everything below it
    std::vector<std::wstring> exact;   // only the folder itself (its contents are the user's)
};
inline ProtectedRoots SystemProtectedRoots() {
    ProtectedRoots r;
    auto add = [](std::vector<std::wstring>& v, const std::wstring& p) { if (!p.empty()) v.push_back(TrimSlash(p)); };
    add(r.trees, WinDir());
    add(r.trees, KnownFolder(FOLDERID_ProgramFiles));
    add(r.trees, KnownFolder(FOLDERID_ProgramFilesX86));
    add(r.trees, KnownFolder(FOLDERID_ProgramData));
    const std::wstring profile = KnownFolder(FOLDERID_Profile);
    if (!profile.empty()) {
        add(r.exact, profile);
        add(r.exact, ParentOf(profile));
        add(r.trees, profile + L"\\AppData");
    }
    const std::wstring drive = WinDir().substr(0, 3);
    for (const wchar_t* n : { L"$Recycle.Bin", L"System Volume Information", L"Recovery", L"Boot", L"EFI" }) add(r.trees, drive + n);
    return r;
}
// Why a folder must not be reorganised, renamed in or cleaned out as a whole. Empty = allowed. `path` must be a FullPath / RealPath.
inline std::wstring ProtectedReason(const std::wstring& path, const ProtectedRoots& roots) {
    if (path.empty()) return L"The path is not valid.";
    if (IsDriveRoot(path)) return L"A whole drive cannot be changed. Choose a folder on it.";
    for (const auto& t : roots.trees)
        if (IsUnder(path, t)) return L"This is a Windows or program folder: " + t;
    for (const auto& e : roots.exact)
        if (SamePath(path, e)) return L"This folder holds the whole user profile. Choose a folder inside it.";
    for (const auto& t : roots.trees)
        if (IsUnder(t, path)) return L"This folder contains a Windows or program folder: " + t;
    return {};
}
// The check a utility runs on a folder the user picked: it must exist, and its REAL location must not be protected (a junction cannot bypass the rule).
inline std::wstring CheckWorkFolder(const std::wstring& folder, const ProtectedRoots& roots, std::wstring* real = nullptr) {
    const std::wstring full = FullPath(folder);
    const DWORD a = full.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(Long(full).c_str());
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) return L"The folder does not exist.";
    const std::wstring r = RealPath(full);
    if (r.empty()) return L"The folder cannot be opened.";
    if (real) *real = r;
    return ProtectedReason(r, roots);
}

// ---------------------------------------------------------------- file names
inline bool ValidFileName(const std::wstring& n) {
    if (n.empty() || n.size() > 255 || n == L"." || n == L"..") return false;
    if (n.back() == L'.' || n.back() == L' ') return false;
    for (wchar_t c : n)
        if (c < 32 || wcschr(L"<>:\"/\\|?*", c)) return false;
    std::wstring stem = Lower(n.substr(0, n.find(L'.')));
    while (!stem.empty() && stem.back() == L' ') stem.pop_back();
    if (stem == L"con" || stem == L"prn" || stem == L"aux" || stem == L"nul") return false;
    if (stem.size() == 4 && (StartsWith(stem, L"com") || StartsWith(stem, L"lpt")) && stem[3] >= L'1' && stem[3] <= L'9') return false;
    return true;
}
// "photo.tar.gz" -> {"photo.tar", ".gz"}; ".gitignore" -> {".gitignore", ""}.
inline void SplitName(const std::wstring& name, std::wstring& stem, std::wstring& ext) {
    const size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot == 0) { stem = name; ext.clear(); }
    else { stem = name.substr(0, dot); ext = name.substr(dot); }
}
// Extension without the dot, lower case.
inline std::wstring ExtOf(const std::wstring& name) {
    std::wstring stem, ext; SplitName(name, stem, ext);
    return ext.empty() ? ext : Lower(ext.substr(1));
}
inline bool PathTaken(const std::wstring& p) { return GetFileAttributesW(Long(p).c_str()) != INVALID_FILE_ATTRIBUTES; }
// "name.ext", then "name (2).ext", "name (3).ext"... free on disk and not in `reserved` (lower-case full paths).
inline std::wstring UniquePath(const std::wstring& dir, const std::wstring& name, const std::set<std::wstring>& reserved = {}) {
    std::wstring stem, ext; SplitName(name, stem, ext);
    for (int i = 1; i < 10000; ++i) {
        const std::wstring p = JoinPath(dir, i == 1 ? name : stem + L" (" + std::to_wstring(i) + L")" + ext);
        if (!reserved.count(Lower(p)) && !PathTaken(p)) return p;
    }
    return {};
}

// ---------------------------------------------------------------- file identity
struct FileStamp {
    bool ok = false;
    uint64_t size = 0, mtime = 0, id = 0;
    uint32_t volume = 0, attributes = 0, links = 0;
};
// Only NTFS and ReFS keep a file's id across a rename. FAT, exFAT and many network shares derive it from where the
// directory entry sits, so there it is stored as 0 ("unknown"): undo then relies on size and write time.
inline bool StableIdFileSystem(const std::wstring& fs) { return _wcsicmp(fs.c_str(), L"NTFS") == 0 || _wcsicmp(fs.c_str(), L"ReFS") == 0; }
inline FileStamp StampOf(const std::wstring& path) {
    FileStamp s;
    HANDLE h = CreateFileW(Long(path).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) return s;
    BY_HANDLE_FILE_INFORMATION i{};
    if (GetFileInformationByHandle(h, &i)) {
        s.ok = true;
        s.size = (static_cast<uint64_t>(i.nFileSizeHigh) << 32) | i.nFileSizeLow;
        s.mtime = (static_cast<uint64_t>(i.ftLastWriteTime.dwHighDateTime) << 32) | i.ftLastWriteTime.dwLowDateTime;
        s.id = (static_cast<uint64_t>(i.nFileIndexHigh) << 32) | i.nFileIndexLow;
        s.volume = i.dwVolumeSerialNumber;
        s.attributes = i.dwFileAttributes;
        s.links = i.nNumberOfLinks;
        wchar_t fs[32]{};
        if (!GetVolumeInformationByHandleW(h, nullptr, 0, nullptr, nullptr, nullptr, fs, 32) || !StableIdFileSystem(fs)) s.id = 0;
    }
    CloseHandle(h);
    return s;
}
inline bool SameContentStamp(const FileStamp& a, const FileStamp& b) { return a.ok && b.ok && a.size == b.size && a.mtime == b.mtime; }
inline bool SameFileStamp(const FileStamp& a, const FileStamp& b) { return SameContentStamp(a, b) && a.id == b.id && a.volume == b.volume; }
inline bool OneFileOnDisk(const FileStamp& a, const FileStamp& b) { return a.id && a.id == b.id && a.volume == b.volume; }

// ---------------------------------------------------------------- walking
constexpr DWORD kAttrRecallOnDataAccess = 0x00400000;   // cloud "online-only" file: reading it would download it
struct WalkFile {
    std::wstring path, name;
    uint64_t size = 0, mtime = 0;
    DWORD attributes = 0;
};
struct WalkOptions {
    bool recursive = true;
    bool includeHidden = false;
    bool skipCloudOnly = false;
    bool includeSystem = false;                  // only for read-only measuring: no utility changes system files
    std::vector<std::wstring> excludedFolders;   // a full path, or just a folder name
    std::set<std::wstring> excludedExts;         // lower case, no dot
    ProtectedRoots protectedRoots;               // sub-folders under these trees are not entered
};
struct WalkStats { size_t denied = 0, links = 0, hidden = 0, system = 0, excluded = 0, cloud = 0, protectedDirs = 0; bool cancelled = false; };
inline bool Cancelled(const std::atomic<bool>* c) { return c && c->load(); }

// Calls onFile for every ordinary file (and onDir for every folder entered). Never follows junctions or links; system files are always left out.
inline WalkStats Walk(const std::wstring& root, const WalkOptions& o, const std::function<void(const WalkFile&)>& onFile,
                      const std::atomic<bool>* cancel = nullptr, const std::function<void(const std::wstring&)>& onDir = {}) {
    WalkStats st;
    std::vector<std::wstring> pending{ root };
    while (!pending.empty()) {
        const std::wstring dir = pending.back(); pending.pop_back();
        WIN32_FIND_DATAW fd;
        HANDLE f = FindFirstFileExW(Long(JoinPath(dir, L"*")).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (f == INVALID_HANDLE_VALUE) { if (GetLastError() == ERROR_ACCESS_DENIED) ++st.denied; continue; }
        do {
            if (Cancelled(cancel)) { st.cancelled = true; break; }
            const std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            const DWORD a = fd.dwFileAttributes;
            const bool isDir = (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
            // Only name surrogates (junctions, symbolic links) are "links"; cloud and dedup reparse points are ordinary files and folders.
            if ((a & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(fd.dwReserved0)) { ++st.links; continue; }
            if ((a & FILE_ATTRIBUTE_SYSTEM) && !o.includeSystem) { ++st.system; continue; }
            if ((a & FILE_ATTRIBUTE_HIDDEN) && !o.includeHidden) { ++st.hidden; continue; }
            const std::wstring path = JoinPath(dir, n);
            if (isDir) {
                if (!o.recursive) continue;
                bool skip = false;
                for (const auto& x : o.excludedFolders)
                    if (x.find(L'\\') != std::wstring::npos ? SamePath(path, FullPath(x)) : _wcsicmp(n.c_str(), x.c_str()) == 0) { skip = true; break; }
                if (skip) { ++st.excluded; continue; }
                for (const auto& t : o.protectedRoots.trees)
                    if (IsUnder(path, t)) { skip = true; break; }
                if (skip) { ++st.protectedDirs; continue; }
                if (onDir) onDir(path);
                pending.push_back(path);
            } else {
                if (o.skipCloudOnly && (a & (kAttrRecallOnDataAccess | FILE_ATTRIBUTE_OFFLINE))) { ++st.cloud; continue; }
                if (!o.excludedExts.empty() && o.excludedExts.count(ExtOf(n))) { ++st.excluded; continue; }
                WalkFile w;
                w.path = path; w.name = n; w.attributes = a;
                w.size = (static_cast<uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
                w.mtime = (static_cast<uint64_t>(fd.ftLastWriteTime.dwHighDateTime) << 32) | fd.ftLastWriteTime.dwLowDateTime;
                onFile(w);
            }
        } while (FindNextFileW(f, &fd));
        FindClose(f);
        if (st.cancelled) break;
    }
    return st;
}

// ---------------------------------------------------------------- journal
// UTF-8, one record per line, fields split by TAB (Windows names cannot hold TAB or line breaks):
//   J <title>                                   header
//   D <folder>                                  a folder the operation created
//   M <from> <to> <size> <mtime> <fileId> <vol>  a move, written before it happens
//   U <move index>                              that move was undone
class Journal {
public:
    ~Journal() { Close(); }
    bool Create(const std::wstring& path, const std::wstring& title) {
        if (kTestBuild && !InTestArea(path)) { TestRefused(L"write " + path); return false; }
        h_ = CreateFileW(Long(path).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        return h_ != INVALID_HANDLE_VALUE && Line(L"J\t" + title);
    }
    bool Append(const std::wstring& path) {
        if (kTestBuild && !InTestArea(path)) { TestRefused(L"write " + path); return false; }
        h_ = CreateFileW(Long(path).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        return h_ != INVALID_HANDLE_VALUE;
    }
    bool Line(const std::wstring& s) {
        if (h_ == INVALID_HANDLE_VALUE) return false;
        const std::string u = WToUtf8(s) + "\n";
        DWORD wrote = 0;
        return WriteFile(h_, u.data(), static_cast<DWORD>(u.size()), &wrote, nullptr) && wrote == u.size() && FlushFileBuffers(h_);
    }
    void Close() { if (h_ != INVALID_HANDLE_VALUE) CloseHandle(h_); h_ = INVALID_HANDLE_VALUE; }
private:
    HANDLE h_ = INVALID_HANDLE_VALUE;
};
struct JournalMove { std::wstring from, to; FileStamp stamp; bool undone = false; };
struct JournalData {
    bool ok = false;
    std::wstring title;
    std::vector<std::wstring> createdDirs;
    std::vector<JournalMove> moves;
};
inline JournalData ReadJournal(const std::wstring& path) {
    JournalData d;
    std::vector<uint8_t> raw;
    if (!ReadAll(Long(path), raw)) return d;
    const std::string text(raw.begin(), raw.end());
    size_t a = 0;
    while (a < text.size()) {
        const size_t b = text.find('\n', a);
        if (b == std::string::npos) break;   // an unfinished last line (power cut) is ignored: its move never started
        const auto f = Split(Utf8ToW(text.substr(a, b - a)), L'\t');
        a = b + 1;
        if (f.size() == 2 && f[0] == L"J") { d.title = f[1]; d.ok = true; }
        else if (f.size() == 2 && f[0] == L"D") d.createdDirs.push_back(f[1]);
        else if (f.size() == 7 && f[0] == L"M") {
            JournalMove m; m.from = f[1]; m.to = f[2];
            m.stamp.ok = true;
            m.stamp.size = _wcstoui64(f[3].c_str(), nullptr, 10);
            m.stamp.mtime = _wcstoui64(f[4].c_str(), nullptr, 10);
            m.stamp.id = _wcstoui64(f[5].c_str(), nullptr, 10);
            m.stamp.volume = static_cast<uint32_t>(wcstoul(f[6].c_str(), nullptr, 10));
            d.moves.push_back(m);
        } else if (f.size() == 2 && f[0] == L"U") {
            const size_t i = static_cast<size_t>(_wcstoui64(f[1].c_str(), nullptr, 10));
            if (i < d.moves.size()) d.moves[i].undone = true;
        }
    }
    return d;
}

// Creates `dir` (and its parents), journaling each folder that did not exist.
inline bool MakeDirs(const std::wstring& dir, Journal* j) {
    const DWORD a = GetFileAttributesW(Long(dir).c_str());
    if (a != INVALID_FILE_ATTRIBUTES) return (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
    const std::wstring parent = ParentOf(dir);
    if (parent == dir || !MakeDirs(parent, j)) return false;
    if (kTestBuild && !InTestArea(dir)) { TestRefused(L"create folder " + dir); return false; }
    if (j && !j->Line(L"D\t" + dir)) return false;
    return CreateDirectoryW(Long(dir).c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

// One journaled move. `expect` (optional) is the stamp seen at preview time: a file changed since then is not touched.
// Returns an empty string on success, otherwise why the file stayed where it was.
inline std::wstring JournaledMove(Journal& j, const std::wstring& from, const std::wstring& to, const FileStamp* expect = nullptr) {
    if (kTestBuild && (!InTestArea(from) || !InTestArea(to))) { TestRefused(L"move " + from); return L"Refused in the test build."; }
    const FileStamp s = StampOf(from);
    if (!s.ok) return L"The file is no longer there.";
    if (s.attributes & FILE_ATTRIBUTE_DIRECTORY) return L"A folder was found where a file was expected.";
    if (expect && !SameContentStamp(*expect, s)) return L"The file changed after the preview.";
    if (PathTaken(to) && !SamePath(from, to)) return L"The destination name is already taken.";
    if (!MakeDirs(ParentOf(to), &j)) return L"The destination folder could not be created.";
    if (!j.Line(L"M\t" + from + L"\t" + to + L"\t" + std::to_wstring(s.size) + L"\t" + std::to_wstring(s.mtime) + L"\t" +
                std::to_wstring(s.id) + L"\t" + std::to_wstring(s.volume)))
        return L"The journal could not be written, so nothing was moved.";
    // No REPLACE_EXISTING (never overwrites) and no COPY_ALLOWED (never copy-and-delete across drives).
    if (!MoveFileExW(Long(from).c_str(), Long(to).c_str(), 0)) {
        const DWORD e = GetLastError();
        if (e == ERROR_ACCESS_DENIED) return L"Access denied.";
        if (e == ERROR_SHARING_VIOLATION) return L"The file is in use.";
        if (e == ERROR_NOT_SAME_DEVICE) return L"The destination is on another drive.";
        return L"Windows could not move the file (error " + std::to_wstring(e) + L").";
    }
    return {};
}

struct OpIssue { std::wstring path, reason; };
struct UndoReport {
    bool journalOk = false, cancelled = false;
    size_t restored = 0, alreadyUndone = 0;
    std::vector<OpIssue> skipped;
};
// Walks the journal backwards. A move is reversed only if the file at `to` is the same unchanged file and `from` is free.
inline UndoReport UndoJournal(const std::wstring& journalPath, const std::atomic<bool>* cancel = nullptr) {
    UndoReport r;
    const JournalData d = ReadJournal(journalPath);
    if (!d.ok) return r;
    Journal j;
    if (!j.Append(journalPath)) return r;
    r.journalOk = true;
    for (size_t k = d.moves.size(); k-- > 0;) {
        if (Cancelled(cancel)) { r.cancelled = true; return r; }
        const JournalMove& m = d.moves[k];
        if (m.undone) { ++r.alreadyUndone; continue; }
        const FileStamp now = StampOf(m.to);
        if (!now.ok) {
            // The move never happened (the file is still at its origin): nothing to reverse and nothing to report.
            if (SameFileStamp(m.stamp, StampOf(m.from))) continue;
            r.skipped.push_back({ m.to, L"The file is no longer there." }); continue;
        }
        if (!SameFileStamp(m.stamp, now)) {
            if (SameFileStamp(m.stamp, StampOf(m.from))) continue;
            r.skipped.push_back({ m.to, L"The file was changed or replaced after the operation." }); continue;
        }
        if (PathTaken(m.from) && !SamePath(m.from, m.to)) { r.skipped.push_back({ m.to, L"Another file now uses the original name." }); continue; }
        if (!MakeDirs(ParentOf(m.from), nullptr) || !MoveFileExW(Long(m.to).c_str(), Long(m.from).c_str(), 0)) {
            r.skipped.push_back({ m.to, L"Windows could not move the file back." }); continue;
        }
        j.Line(L"U\t" + std::to_wstring(k));
        ++r.restored;
    }
    // Only folders the operation made, and only while they are empty (RemoveDirectory refuses anything else).
    for (size_t k = d.createdDirs.size(); k-- > 0;) RemoveDirectoryW(Long(d.createdDirs[k]).c_str());
    return r;
}
// A new journal file name that sorts by time: <dir>\<prefix>-20261128-101500-123.journal
inline std::wstring NewJournalPath(const std::wstring& dir, const wchar_t* prefix) {
    SYSTEMTIME t; GetLocalTime(&t);
    wchar_t b[96];
    swprintf(b, 96, L"%ls-%04u%02u%02u-%02u%02u%02u-%03u.journal", prefix, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    return UniquePath(dir, b);
}

}  // namespace ak::util
