// eng_swzip.h - zip files with names in any language, for the software backup (eng_swpack.h).
//
// Why not tar.exe: it takes its command line and reads names through the system code page. With 1252, one Arabic name makes `tar -c` crash
// (0xC0000005, empty file) and makes `tar -t/-x` fail. Windows' own archiveint.dll is the engine inside tar.exe; called in-process it takes UTF-16
// paths, and its name conversions follow the C locale of the Universal CRT, which can be set to UTF-8 for one thread only. Nothing new is shipped.
//
// The functions are declared here from libarchive's public API (the Windows SDK has no header for the system copy).
//
// Old sets (made by 3.0.4 through tar.exe) have no UTF-8 flag and store names in the OEM code page of the PC that made them (é is 0x82, not 0xE9),
// so unflagged names are read as OEM. New sets store UTF-8 with the zip UTF-8 flag.
#pragma once
#include <functional>
#include "base.h"

namespace ak {

struct SwzApi {
    using A = void; using E = void;                                    // struct archive, struct archive_entry (opaque)
    A* (*read_new)(); int (*read_free)(A*); int (*read_support_format_zip_seekable)(A*); int (*read_set_options)(A*, const char*);
    int (*read_open_filename_w)(A*, const wchar_t*, size_t); int (*read_next_header)(A*, E**); intptr_t (*read_data)(A*, void*, size_t);
    A* (*write_new)(); int (*write_free)(A*); int (*write_close)(A*); int (*write_set_format_zip)(A*); int (*write_set_options)(A*, const char*);
    int (*write_open_filename_w)(A*, const wchar_t*); int (*write_header)(A*, E*); intptr_t (*write_data)(A*, const void*, size_t); int (*write_finish_entry)(A*);
    E* (*entry_new)(); void (*entry_free)(E*); E* (*entry_clear)(E*);
    void (*entry_copy_pathname_w)(E*, const wchar_t*); const char* (*entry_pathname_utf8)(E*);
    void (*entry_set_size)(E*, long long); void (*entry_set_filetype)(E*, unsigned); void (*entry_set_perm)(E*, unsigned short); void (*entry_set_mtime)(E*, long long, long);
    unsigned short (*entry_filetype)(E*); const char* (*entry_hardlink)(E*); long long (*entry_mtime)(E*); int (*entry_mtime_is_set)(E*);
    wchar_t* (*crt_wsetlocale)(int, const wchar_t*); int (*crt_configthreadlocale)(int);
    bool ok = false;
};
inline const SwzApi& SwzLoad() {
    static const SwzApi api = [] {
        SwzApi a;
        const HMODULE lib = LoadLibraryExW(L"archiveint.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);   // System32 only: never a copy next to the app
        const HMODULE crt = LoadLibraryExW(L"ucrtbase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!lib || !crt) return a;
        bool all = true;
        const auto get = [&](HMODULE m, auto& fn, const char* name) { fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(reinterpret_cast<void*>(GetProcAddress(m, name))); if (!fn) all = false; };
#define SWZ(f) get(lib, a.f, "archive_" #f)
        SWZ(read_new); SWZ(read_free); SWZ(read_support_format_zip_seekable); SWZ(read_set_options); SWZ(read_open_filename_w); SWZ(read_next_header); SWZ(read_data);
        SWZ(write_new); SWZ(write_free); SWZ(write_close); SWZ(write_set_format_zip); SWZ(write_set_options); SWZ(write_open_filename_w); SWZ(write_header); SWZ(write_data); SWZ(write_finish_entry);
        SWZ(entry_new); SWZ(entry_free); SWZ(entry_clear); SWZ(entry_copy_pathname_w); SWZ(entry_pathname_utf8); SWZ(entry_set_size); SWZ(entry_set_filetype); SWZ(entry_set_perm);
        SWZ(entry_set_mtime); SWZ(entry_filetype); SWZ(entry_hardlink); SWZ(entry_mtime); SWZ(entry_mtime_is_set);
#undef SWZ
        get(crt, a.crt_wsetlocale, "_wsetlocale"); get(crt, a.crt_configthreadlocale, "_configthreadlocale");
        a.ok = all;
        return a; }();
    return api;
}

constexpr int kSwzOk = 0, kSwzEof = 1;                 // ARCHIVE_OK, ARCHIVE_EOF
constexpr unsigned kSwzTypeMask = 0170000, kSwzFile = 0100000, kSwzDir = 0040000;

// UTF-8 as the C locale of THIS thread only, in the CRT archiveint.dll uses; both settings are put back on the way out.
struct SwzUtf8Scope {
    const SwzApi& a; int oldMode = 0; std::wstring old; bool ok = false;
    explicit SwzUtf8Scope(const SwzApi& api) : a(api) {
        constexpr int kEnablePerThread = 1, kLcCtype = 2;
        oldMode = a.crt_configthreadlocale(kEnablePerThread);
        if (oldMode == -1) return;
        if (const wchar_t* cur = a.crt_wsetlocale(kLcCtype, nullptr)) old = cur;
        ok = a.crt_wsetlocale(kLcCtype, L".UTF-8") != nullptr;
    }
    ~SwzUtf8Scope() { if (oldMode == -1) return; if (!old.empty()) a.crt_wsetlocale(2, old.c_str()); a.crt_configthreadlocale(oldMode); }
    SwzUtf8Scope(const SwzUtf8Scope&) = delete; SwzUtf8Scope& operator=(const SwzUtf8Scope&) = delete;
};

// "\\?\C:\..." : no MAX_PATH limit, and Windows takes every name literally (no device names, no trimming of dots and spaces).
inline std::wstring SwzLongPath(const std::wstring& p) {
    if (p.compare(0, 4, L"\\\\?\\") == 0) return p;
    const DWORD n = GetFullPathNameW(p.c_str(), 0, nullptr, nullptr); if (!n) return p;
    std::wstring f(n, 0); const DWORD got = GetFullPathNameW(p.c_str(), n, f.data(), nullptr); if (!got || got >= n) return p; f.resize(got);
    if (f.compare(0, 2, L"\\\\") == 0) return L"\\\\?\\UNC\\" + f.substr(2);
    return L"\\\\?\\" + f;
}

// Zips everything under srcDir. skip(rel) leaves a file, or a folder with all it holds, out. Junctions and symbolic links are never followed.
// 0 = complete, 1 = written but some files or folders could not be read, 99 = failed (the zip is removed).
inline int SwzCreate(const std::wstring& srcDir, const std::wstring& zip, const std::function<bool(const std::wstring&)>& skip) {
    const SwzApi& a = SwzLoad(); if (!a.ok) return 99;
    const SwzUtf8Scope utf8(a); if (!utf8.ok) return 99;
    const std::wstring root = SwzLongPath(srcDir), out = SwzLongPath(zip);
    DeleteFileW(out.c_str());                                          // a failed run never leaves an older zip behind
    const DWORD rootAttr = GetFileAttributesW(root.c_str()); if (rootAttr == INVALID_FILE_ATTRIBUTES || !(rootAttr & FILE_ATTRIBUTE_DIRECTORY)) return 99;
    void* w = a.write_new(); void* e = a.entry_new();
    bool fatal = !w || !e || a.write_set_format_zip(w) != kSwzOk || a.write_set_options(w, "zip:hdrcharset=UTF-8") != kSwzOk || a.write_open_filename_w(w, zip.c_str()) != kSwzOk;
    bool partial = false; std::vector<char> buf(1u << 20);

    const auto header = [&](const std::wstring& rel, unsigned type, uint64_t size, const FILETIME& ft) {
        std::wstring n = rel; for (auto& c : n) if (c == L'\\') c = L'/';
        if (type == kSwzDir) n += L'/';
        if (Utf8ToW(WToUtf8(n)) != n) { partial = true; return false; }                               // a name that is not valid UTF-16 cannot be stored faithfully
        a.entry_clear(e); a.entry_set_filetype(e, type); a.entry_set_perm(e, type == kSwzDir ? 0755 : 0644); a.entry_set_size(e, static_cast<long long>(size));
        const long long t = static_cast<long long>((static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime);
        a.entry_set_mtime(e, (t - 116444736000000000ll) / 10000000ll, 0);
        a.entry_copy_pathname_w(e, n.c_str());                // UTF-16 in: the engine's own UTF-8 setter refuses surrogate pairs (emoji)
        if (a.write_header(w, e) != kSwzOk) { fatal = true; return false; }
        return true;
    };
    std::function<void(const std::wstring&, const std::wstring&, int)> walk = [&](const std::wstring& dir, const std::wstring& rel, int depth) {
        if (depth > 200) { partial = true; return; }
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) { if (GetLastError() != ERROR_FILE_NOT_FOUND) partial = true; return; }
        do {
            const std::wstring n = fd.cFileName; if (n == L"." || n == L"..") continue;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(fd.dwReserved0)) continue;
            const std::wstring r = rel.empty() ? n : rel + L"\\" + n, full = dir + L"\\" + n;
            if (skip && skip(r)) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (header(r, kSwzDir, 0, fd.ftLastWriteTime)) walk(full, r, depth + 1); continue; }
            if (_wcsicmp(full.c_str(), out.c_str()) == 0) continue;                                   // never the zip into itself
            const HANDLE f = CreateFileW(full.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
            if (f == INVALID_HANDLE_VALUE) { partial = true; continue; }
            LARGE_INTEGER sz{}; DWORD got = 0;
            // the first block is read before the entry is started, so a file that is locked is simply left out
            if (!GetFileSizeEx(f, &sz) || !ReadFile(f, buf.data(), static_cast<DWORD>(std::min<uint64_t>(sz.QuadPart, buf.size())), &got, nullptr)) { partial = true; CloseHandle(f); continue; }
            if (header(r, kSwzFile, static_cast<uint64_t>(sz.QuadPart), fd.ftLastWriteTime)) {
                uint64_t left = static_cast<uint64_t>(sz.QuadPart);
                while (left && !fatal) {
                    if (!got && (!ReadFile(f, buf.data(), static_cast<DWORD>(std::min<uint64_t>(left, buf.size())), &got, nullptr) || !got)) { fatal = true; break; }   // cut or locked half-way: a broken copy must never be restored
                    const DWORD use = static_cast<DWORD>(std::min<uint64_t>(got, left));
                    if (a.write_data(w, buf.data(), use) != static_cast<intptr_t>(use)) fatal = true;
                    left -= use; got = 0;
                }
                if (!fatal && a.write_finish_entry(w) != kSwzOk) fatal = true;
            }
            CloseHandle(f);
        } while (!fatal && FindNextFileW(h, &fd));
        FindClose(h);
    };
    if (!fatal) walk(root, L"", 0);
    if (w) { if (a.write_close(w) != kSwzOk) fatal = true; a.write_free(w); }
    if (e) a.entry_free(e);
    if (fatal) { DeleteFileW(out.c_str()); return 99; }
    return partial ? 1 : 0;
}

struct SwzEntry { std::string name; bool dir = false, file = false; long long mtime = 0; bool hasMtime = false; };   // neither dir nor file: a link or another special entry

// Walks the entries of a zip. each() gets a reader for the entry's content; returning false stops the walk and fails it.
// Any warning or error of the engine (damaged directory, bad checksum, a name that cannot be converted) fails the walk.
inline bool SwzRead(const std::wstring& zip, const std::function<bool(const SwzEntry&, const std::function<intptr_t(void*, size_t)>&)>& each) {
    const SwzApi& a = SwzLoad(); if (!a.ok) return false;
    const SwzUtf8Scope utf8(a); if (!utf8.ok) return false;
    void* r = a.read_new(); if (!r) return false;
    const std::string oem = "zip:hdrcharset=CP" + std::to_string(GetOEMCP());
    bool ok = a.read_support_format_zip_seekable(r) == kSwzOk && (GetOEMCP() == CP_UTF8 || a.read_set_options(r, oem.c_str()) == kSwzOk) && a.read_open_filename_w(r, zip.c_str(), 1u << 16) == kSwzOk;
    while (ok) {
        void* e = nullptr; const int rc = a.read_next_header(r, &e);
        if (rc == kSwzEof) break;
        const char* n = rc == kSwzOk && e ? a.entry_pathname_utf8(e) : nullptr;
        if (!n || !*n) { ok = false; break; }
        SwzEntry it; it.name = n; const unsigned t = a.entry_filetype(e) & kSwzTypeMask; const bool hard = a.entry_hardlink(e) != nullptr;
        it.dir = !hard && t == kSwzDir; it.file = !hard && t == kSwzFile;
        it.hasMtime = a.entry_mtime_is_set(e) != 0; it.mtime = a.entry_mtime(e);
        ok = each(it, [&](void* p, size_t cap) { return a.read_data(r, p, cap); });
    }
    a.read_free(r);
    return ok;
}

// Extracts into destDir. relOf turns a stored name into a safe relative path ("" = the root entry, nothing to do) or returns false to refuse the
// whole archive. Links and special entries are not created (the restore never copied them either), so no write can be led outside destDir.
inline bool SwzExtract(const std::wstring& zip, const std::wstring& destDir, const std::function<bool(const std::string&, std::wstring&)>& relOf) {
    const std::wstring root = SwzLongPath(destDir);
    std::vector<char> buf(1u << 20);
    const auto makeDirs = [&](const std::wstring& rel) {
        for (size_t i = 0; i <= rel.size(); ++i) if (i == rel.size() || rel[i] == L'\\') if (!CreateDirectoryW((root + L"\\" + rel.substr(0, i)).c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
        return true; };
    return SwzRead(zip, [&](const SwzEntry& it, const std::function<intptr_t(void*, size_t)>& read) {
        std::wstring rel; if (!relOf(it.name, rel)) return false;
        if (rel.empty() || (!it.dir && !it.file)) return true;
        // a character Windows cannot have in a name becomes "_", as tar.exe did: 3.0.4 sets hold "?" where the OEM code page had no such letter
        for (auto& c : rel) if (c < 32 || wcschr(L"<>\"|?*", c)) c = L'_';
        if (it.dir) return makeDirs(rel);
        const size_t cut = rel.find_last_of(L'\\'); if (cut != std::wstring::npos && !makeDirs(rel.substr(0, cut))) return false;
        const std::wstring path = root + L"\\" + rel;
        const HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        bool ok = true;
        for (;;) {
            const intptr_t got = read(buf.data(), buf.size()); if (got == 0) break;
            DWORD wrote = 0; if (got < 0 || !WriteFile(f, buf.data(), static_cast<DWORD>(got), &wrote, nullptr) || wrote != static_cast<DWORD>(got)) { ok = false; break; }
        }
        if (ok && it.hasMtime) {                       // the restore keeps a live file that is newer than the backed-up one, so the time must survive
            const uint64_t t = static_cast<uint64_t>(it.mtime * 10000000ll + 116444736000000000ll); const FILETIME ft{static_cast<DWORD>(t), static_cast<DWORD>(t >> 32)};
            SetFileTime(f, nullptr, nullptr, &ft);
        }
        CloseHandle(f);
        return ok;
    });
}

}  // namespace ak
