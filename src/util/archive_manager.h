// AnkhCore 3.1 utilities - Archive Manager, on top of the 7-Zip command line (7z.exe + 7z.dll).
// Why not Windows' tar.exe: on this development PC it crashes on file names outside the system code page (Arabic).
// Safety: every entry name is checked before extracting; extraction goes into a fresh staging folder on the destination drive;
// nothing is ever overwritten; an archive containing links or unsafe paths is refused as a whole.
#pragma once
#include "util_core.h"

namespace ak::util {

inline std::wstring BundledSevenZip() { return ExecutableDir() + L"\\7-Zip\\7z.exe"; }
// One argument for 7-Zip. It splits its own command line: quotes group, a backslash is an ordinary character, and there is
// no way to pass a quote. Windows names cannot hold one; passwords that do are refused (see PasswordProblem).
inline std::wstring QuoteArg(const std::wstring& a) { return L"\"" + a + L"\""; }
inline std::wstring PasswordProblem(const std::wstring& password) {
    for (wchar_t c : password)
        if (c == L'"' || c < 32) return L"A password with a double quote cannot be used here.";
    return {};
}
struct SevenZipRun { bool started = false, cancelled = false; DWORD code = 0; std::string output; };
// Runs 7z hidden with no keyboard input (a password prompt fails instead of hanging); cancel ends it.
inline SevenZipRun RunSevenZip(const std::wstring& exe, const std::wstring& args, const std::atomic<bool>* cancel = nullptr) {
    SevenZipRun r;
    if (kTestBuild) { TestRefused(L"run " + NameOf(exe)); return r; }
    wchar_t temp[MAX_PATH]; GetTempPathW(MAX_PATH, temp);
    wchar_t log[MAX_PATH]; if (!GetTempFileNameW(temp, L"a7z", 0, log)) return r;
    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE out = CreateFileW(log, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    HANDLE in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    std::wstring cmd = QuoteArg(exe) + L" " + args;
    STARTUPINFOW si{ sizeof(si) };
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    si.hStdOutput = out; si.hStdError = out; si.hStdInput = in;
    PROCESS_INFORMATION pi{};
    if (out != INVALID_HANDLE_VALUE && in != INVALID_HANDLE_VALUE &&
        CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        r.started = true;
        while (WaitForSingleObject(pi.hProcess, 50) != WAIT_OBJECT_0)
            if (Cancelled(cancel)) { TerminateProcess(pi.hProcess, 255); WaitForSingleObject(pi.hProcess, 10000); r.cancelled = true; break; }
        GetExitCodeProcess(pi.hProcess, &r.code);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (in != INVALID_HANDLE_VALUE) CloseHandle(in);
    std::vector<uint8_t> bytes;
    if (ReadAll(log, bytes)) r.output.assign(bytes.begin(), bytes.end());
    DeleteFileW(log);
    return r;
}

struct ArcEntry { std::wstring path; uint64_t size = 0; bool folder = false, link = false, encrypted = false; };
struct ArcListing {
    std::wstring error;
    std::vector<ArcEntry> entries;
    uint64_t bytes = 0;
    bool encrypted = false, needsPassword = false;
};
// Why an entry must not be written to disk. Empty = safe.
inline std::wstring UnsafeEntryReason(const ArcEntry& e) {
    if (e.link) return L"it contains a link, which can point outside the destination";
    const std::wstring p = Slashes(e.path);
    if (p.empty()) return L"it contains an entry without a name";
    if (p[0] == L'\\') return L"it contains an absolute path";
    // A "." part means "this folder" (tar writes "./name"); it leads nowhere else. ".." and every other odd part stay refused.
    size_t names = 0;
    for (const auto& part : Split(p, L'\\')) {
        if (part == L".") continue;
        if (!ValidFileName(part)) return L"it contains an unsafe path: " + e.path;
        ++names;
    }
    return names || e.folder ? std::wstring() : L"it contains an unsafe path: " + e.path;
}
// Reads the `7z l -slt` report.
inline std::vector<ArcEntry> ParseSevenZipList(const std::wstring& text) {
    std::vector<ArcEntry> out;
    bool body = false;
    for (auto line : Split(text, L'\n')) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line == L"----------") { body = true; continue; }
        if (!body) continue;
        const size_t eq = line.find(L" = ");
        if (eq == std::wstring::npos) continue;
        const std::wstring key = line.substr(0, eq), value = line.substr(eq + 3);
        if (key == L"Path") { ArcEntry e; e.path = value; out.push_back(e); continue; }
        if (out.empty()) continue;
        ArcEntry& e = out.back();
        if (key == L"Size") e.size = _wcstoui64(value.c_str(), nullptr, 10);
        else if (key == L"Folder") e.folder = e.folder || value == L"+";
        else if (key == L"Encrypted") e.encrypted = value == L"+";
        else if ((key == L"Symbolic Link" || key == L"Hard Link") && !value.empty()) e.link = true;
        else if (key == L"Attributes" || key == L"Mode") {
            if (!value.empty() && value[0] == L'D') e.folder = true;
            // Unix mode text such as "lrwxrwxrwx", alone or after the Windows attribute letters.
            for (const auto& token : Split(value, L' ')) if (token.size() == 10 && token[0] == L'l') e.link = true;
        }
    }
    return out;
}
inline std::wstring PasswordArg(const std::wstring& password) { return QuoteArg(L"-p" + password); }
inline bool IsUtf8Bytes(const std::string& s) {
    return s.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0) > 0;
}
// A ZIP name without the "UTF-8" mark has no stated encoding. 7-Zip then guesses from the system that made the file and gets
// Windows' own tar.exe wrong (it writes the OEM code page but says "Unix": accented names come out garbled, with no error).
// So the names are looked at: valid UTF-8 -> read as UTF-8, otherwise as this PC's OEM code page. 0 = nothing to decide
// (not a ZIP, only plain ASCII or marked names, or the directory cannot be read).
inline UINT ZipNameCodePage(const std::wstring& archive, UINT oemCodePage = GetOEMCP()) {
    HANDLE f = CreateFileW(Long(archive).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER size{}; GetFileSizeEx(f, &size);
    auto read = [&](uint64_t at, size_t n, std::vector<uint8_t>& out) {
        if (at > static_cast<uint64_t>(size.QuadPart) || n > static_cast<uint64_t>(size.QuadPart) - at) return false;
        LARGE_INTEGER p{}; p.QuadPart = static_cast<LONGLONG>(at);
        out.resize(n); DWORD got = 0;
        return SetFilePointerEx(f, p, nullptr, FILE_BEGIN) && (!n || (ReadFile(f, out.data(), static_cast<DWORD>(n), &got, nullptr) && got == n));
    };
    auto le = [](const uint8_t* p, int bytes) { uint64_t v = 0; for (int i = bytes; i-- > 0;) v = (v << 8) | p[i]; return v; };
    UINT result = 0;
    std::vector<uint8_t> tail, directory;
    const size_t tailSize = static_cast<size_t>(std::min<uint64_t>(size.QuadPart, 65557));
    const uint64_t tailAt = static_cast<uint64_t>(size.QuadPart) - tailSize;
    if (tailSize >= 22 && read(tailAt, tailSize, tail)) {
        for (size_t i = tail.size() - 22 + 1; i-- > 0;) {
            if (le(&tail[i], 4) != 0x06054b50) continue;
            uint64_t cdSize = le(&tail[i + 12], 4), cdAt = le(&tail[i + 16], 4);
            if (cdSize == 0xFFFFFFFFu || cdAt == 0xFFFFFFFFu) {   // ZIP64: the real numbers are in another record
                std::vector<uint8_t> locator, record;
                if (tailAt + i < 20 || !read(tailAt + i - 20, 20, locator) || le(locator.data(), 4) != 0x07064b50 ||
                    !read(le(&locator[8], 8), 56, record) || le(record.data(), 4) != 0x06064b50) break;
                cdSize = le(&record[40], 8); cdAt = le(&record[48], 8);
            }
            if (cdSize > (64u << 20) || !read(cdAt, static_cast<size_t>(cdSize), directory)) break;
            bool nonAscii = false, allUtf8 = true;
            for (size_t p = 0; p + 46 <= directory.size() && le(&directory[p], 4) == 0x02014b50;) {
                const uint64_t flags = le(&directory[p + 8], 2), name = le(&directory[p + 28], 2), extra = le(&directory[p + 30], 2), comment = le(&directory[p + 32], 2);
                if (p + 46 + name > directory.size()) break;
                const std::string raw(reinterpret_cast<const char*>(&directory[p + 46]), static_cast<size_t>(name));
                bool high = false; for (unsigned char c : raw) high |= c > 127;
                if (high && !(flags & 0x800)) { nonAscii = true; allUtf8 = allUtf8 && IsUtf8Bytes(raw); }
                p += static_cast<size_t>(46 + name + extra + comment);
            }
            if (nonAscii) result = allUtf8 ? CP_UTF8 : oemCodePage;
            break;
        }
    }
    CloseHandle(f);
    return result;
}
// Used for listing, testing and extracting alike, so the safety check sees exactly the names that will be written.
inline std::wstring ZipNameArg(const std::wstring& archive) {
    const UINT cp = ZipNameCodePage(archive);
    return cp ? L"-mcp=" + std::to_wstring(cp) + L" " : std::wstring();
}
inline ArcListing ListArchive(const std::wstring& sevenZip, const std::wstring& archive, const std::wstring& password = {}, const std::atomic<bool>* cancel = nullptr) {
    ArcListing r;
    if (!FileExists(sevenZip)) { r.error = L"The archive engine (7-Zip) is missing."; return r; }
    r.error = PasswordProblem(password);
    if (!r.error.empty()) return r;
    const std::wstring a = FullPath(archive);
    if (a.empty() || !FileExists(Long(a))) { r.error = L"The archive does not exist."; return r; }
    const SevenZipRun run = RunSevenZip(sevenZip, L"l -slt -sccUTF-8 " + ZipNameArg(a) + PasswordArg(password) + L" -- " + QuoteArg(a), cancel);
    if (!run.started) { r.error = L"The archive engine could not be started."; return r; }
    if (run.cancelled) { r.error = L"Cancelled."; return r; }
    const std::wstring text = Utf8ToW(run.output);
    if (run.code > 1) {
        r.needsPassword = Lower(text).find(L"password") != std::wstring::npos;
        r.error = r.needsPassword ? (password.empty() ? L"The archive needs a password." : L"The password is wrong, or the archive is damaged.")
                                  : L"The archive is damaged or its format is not supported.";
        return r;
    }
    r.entries = ParseSevenZipList(text);
    for (const auto& e : r.entries) { r.bytes += e.size; r.encrypted = r.encrypted || e.encrypted; }
    return r;
}
// Reads every file inside and checks it.
inline std::wstring TestArchive(const std::wstring& sevenZip, const std::wstring& archive, const std::wstring& password = {}, const std::atomic<bool>* cancel = nullptr) {
    const ArcListing l = ListArchive(sevenZip, archive, password, cancel);
    if (!l.error.empty()) return l.error;
    if (l.encrypted && password.empty()) return L"The archive needs a password.";
    const SevenZipRun run = RunSevenZip(sevenZip, L"t -bd " + ZipNameArg(FullPath(archive)) + PasswordArg(password) + L" -- " + QuoteArg(FullPath(archive)), cancel);
    if (run.cancelled) return L"Cancelled.";
    if (!run.started || run.code != 0) return l.encrypted ? L"The check failed: wrong password or damaged archive." : L"The check failed: the archive is damaged.";
    return {};
}
// Deletes a folder this module created. Links are removed as links; their targets are never entered.
inline void RemoveOwnTree(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(Long(JoinPath(dir, L"*")).c_str(), &fd);
    if (f != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            const std::wstring p = JoinPath(dir, n);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(Long(p).c_str(), fd.dwFileAttributes & ~FILE_ATTRIBUTE_READONLY);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) RemoveDirectoryW(Long(p).c_str()); else RemoveOwnTree(p);
            } else DeleteFileW(Long(p).c_str());
        } while (FindNextFileW(f, &fd));
        FindClose(f);
    }
    RemoveDirectoryW(Long(dir).c_str());
}
inline bool TreeHasLinks(const std::wstring& dir) {
    WalkOptions w; w.includeHidden = true; w.includeSystem = true;
    return Walk(dir, w, [](const WalkFile&) {}).links != 0;
}
struct ExtractResult {
    std::wstring error, folder;      // folder = where the files went
    size_t files = 0, renamed = 0;
    bool cancelled = false, needsPassword = false;
};
inline std::wstring ArchiveStem(const std::wstring& name) {
    std::wstring stem, ext; SplitName(name, stem, ext);
    if (EndsWithI(stem, L".tar")) stem.resize(stem.size() - 4);
    return ValidFileName(stem) ? stem : std::wstring(L"Extracted");
}
inline bool IsCompressedTar(const std::wstring& name) {
    for (const wchar_t* e : { L".tar.gz", L".tgz", L".tar.bz2", L".tar.xz" }) if (EndsWithI(name, e)) return true;
    return false;
}
// Checks the listing, then unpacks into the empty folder `into`.
inline std::wstring ExtractChecked(const std::wstring& sevenZip, const std::wstring& archive, const std::wstring& into,
                                   const std::wstring& password, const std::atomic<bool>* cancel, bool* needsPassword) {
    const ArcListing l = ListArchive(sevenZip, archive, password, cancel);
    if (needsPassword) *needsPassword = l.needsPassword;
    if (!l.error.empty()) return l.error;
    if (l.encrypted && password.empty()) { if (needsPassword) *needsPassword = true; return L"The archive needs a password."; }
    if (l.entries.size() > 500000) return L"The archive holds too many files.";
    for (const auto& e : l.entries) {
        const std::wstring why = UnsafeEntryReason(e);
        if (!why.empty()) return L"Nothing was extracted because " + why + L".";
    }
    ULARGE_INTEGER avail{};
    if (GetDiskFreeSpaceExW(Long(into).c_str(), &avail, nullptr, nullptr) && l.bytes + (64ull << 20) > avail.QuadPart)
        return L"There is not enough free space: " + FormatBytes(l.bytes) + L" is needed.";
    const SevenZipRun run = RunSevenZip(sevenZip, L"x -y -bd -aou " + ZipNameArg(archive) + PasswordArg(password) + L" " + QuoteArg(L"-o" + into) + L" -- " + QuoteArg(archive), cancel);
    if (run.cancelled) return L"Cancelled.";
    if (!run.started || run.code != 0) return l.encrypted ? L"Extraction failed: wrong password or damaged archive." : L"Extraction failed: the archive is damaged.";
    if (TreeHasLinks(into)) return L"Nothing was kept because the archive created a link.";
    return {};
}
// `separateFolder`: a new folder named after the archive. Otherwise the files are merged into `destination`; a name that
// already exists there gets a number.
inline ExtractResult ExtractArchive(const std::wstring& sevenZip, const std::wstring& archive, const std::wstring& destination, bool separateFolder,
                                    const ProtectedRoots& roots, const std::wstring& password = {}, const std::atomic<bool>* cancel = nullptr) {
    ExtractResult r;
    const std::wstring src = FullPath(archive), dest = FullPath(destination);
    if (dest.empty()) { r.error = L"The destination is not valid."; return r; }
    for (const auto& t : roots.trees) if (IsUnder(dest, t)) { r.error = L"Archives are not extracted into Windows or program folders."; return r; }
    if (kTestBuild && !InTestArea(JoinPath(dest, L"x"))) { TestRefused(L"extract into " + dest); r.error = L"Refused in the test build."; return r; }
    if (!MakeDirs(dest, nullptr)) { r.error = L"The destination folder could not be created."; return r; }
    const std::wstring real = RealPath(dest);
    for (const auto& t : roots.trees) if (real.empty() || IsUnder(real, t)) { r.error = L"Archives are not extracted into Windows or program folders."; return r; }
    const std::wstring stage = JoinPath(real, L".ankh-extract-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    if (!CreateDirectoryW(Long(stage).c_str(), nullptr)) { r.error = L"A temporary folder could not be created in the destination."; return r; }
    std::wstring content = JoinPath(stage, L"files");
    CreateDirectoryW(Long(content).c_str(), nullptr);
    r.error = ExtractChecked(sevenZip, src, content, password, cancel, &r.needsPassword);
    // name.tar.gz holds one .tar: unpack that too, with the same checks.
    if (r.error.empty() && IsCompressedTar(NameOf(src))) {
        const auto inner = ListDir(content, false);
        if (inner.size() == 1 && ListDir(content, true).empty()) {
            const std::wstring second = JoinPath(stage, L"tar");
            CreateDirectoryW(Long(second).c_str(), nullptr);
            r.error = ExtractChecked(sevenZip, JoinPath(content, inner[0]), second, password, cancel, nullptr);
            content = second;
        }
    }
    if (r.error.empty()) {
        WalkOptions w; w.includeHidden = true; w.includeSystem = true;
        std::vector<std::wstring> files, dirs;
        Walk(content, w, [&](const WalkFile& f) { files.push_back(f.path); }, nullptr, [&](const std::wstring& d) { dirs.push_back(d); });
        r.files = files.size();
        if (separateFolder) {
            r.folder = UniquePath(real, ArchiveStem(NameOf(src)));
            if (r.folder.empty() || !MoveFileExW(Long(content).c_str(), Long(r.folder).c_str(), 0)) { r.error = L"The extracted folder could not be put in place."; r.folder.clear(); r.files = 0; }
        } else {
            r.folder = real; r.files = 0;
            auto target = [&](const std::wstring& p) { return JoinPath(real, p.substr(content.size() + 1)); };
            std::sort(dirs.begin(), dirs.end());
            for (const auto& d : dirs) {
                const std::wstring to = target(d);
                if (!MakeDirs(to, nullptr) || !SamePath(RealPath(to), to)) { r.error = L"A folder with this name is a file or a link: " + to; break; }
            }
            for (size_t i = 0; r.error.empty() && i < files.size(); ++i) {
                const std::wstring want = target(files[i]);
                const std::wstring to = UniquePath(ParentOf(want), NameOf(want));
                if (to.empty() || !MoveFileExW(Long(files[i]).c_str(), Long(to).c_str(), 0)) { r.error = L"Some files could not be put in place."; break; }
                ++r.files; if (!SamePath(to, want)) ++r.renamed;
            }
        }
    }
    r.cancelled = r.error == L"Cancelled.";
    RemoveOwnTree(stage);
    return r;
}
enum class ArcFormat { Zip, SevenZ, Tar };
struct CompressResult { std::wstring error, archive; bool cancelled = false; };
// `sources`: files and folders. The archive gets a new name if one exists.
inline CompressResult CreateArchive(const std::wstring& sevenZip, const std::vector<std::wstring>& sources, const std::wstring& outputDir, const std::wstring& name,
                                    ArcFormat format, const std::wstring& password = {}, const std::atomic<bool>* cancel = nullptr) {
    CompressResult r;
    if (!FileExists(sevenZip)) { r.error = L"The archive engine (7-Zip) is missing."; return r; }
    if (sources.empty()) { r.error = L"Choose files or folders to compress."; return r; }
    r.error = PasswordProblem(password);
    if (!r.error.empty()) return r;
    if (format == ArcFormat::Tar && !password.empty()) { r.error = L"A TAR archive cannot have a password."; return r; }
    const wchar_t* ext = format == ArcFormat::Zip ? L".zip" : format == ArcFormat::SevenZ ? L".7z" : L".tar";
    if (!ValidFileName(name + ext)) { r.error = L"The archive name is not valid."; return r; }
    const std::wstring dir = FullPath(outputDir);
    if (dir.empty()) { r.error = L"The output folder is not valid."; return r; }
    if (kTestBuild && !InTestArea(JoinPath(dir, L"x"))) { TestRefused(L"create an archive in " + dir); r.error = L"Refused in the test build."; return r; }
    std::wstring list;
    std::set<std::wstring> names;
    for (const auto& s : sources) {
        const std::wstring full = FullPath(s);
        if (full.empty() || !PathTaken(full) || IsDriveRoot(full)) { r.error = L"A source cannot be used: " + s; return r; }
        if (!names.insert(Lower(NameOf(full))).second) { r.error = L"Two sources have the same name: " + NameOf(full); return r; }
        if ((GetFileAttributesW(Long(full).c_str()) & FILE_ATTRIBUTE_DIRECTORY) && IsUnder(dir, full)) { r.error = L"The archive cannot be created inside a folder being compressed."; return r; }
        list += L" " + QuoteArg(full);
    }
    if (!MakeDirs(dir, nullptr)) { r.error = L"The output folder could not be created."; return r; }
    const std::wstring temp = UniquePath(dir, name + L".ankh-packing" + ext);
    std::wstring args = std::wstring(L"a -bd -t") + (ext + 1);
    if (!password.empty()) args += L" " + PasswordArg(password) + (format == ArcFormat::SevenZ ? L" -mhe=on" : L" -mem=AES256");
    // -snl keeps a link as a link instead of packing whatever it points to.
    args += L" -snl -- " + QuoteArg(temp) + list;
    const SevenZipRun run = RunSevenZip(sevenZip, args, cancel);
    if (run.cancelled) { r.cancelled = true; r.error = L"Cancelled."; }
    else if (!run.started || run.code > 1) r.error = L"The archive could not be created.";
    else if (run.code == 1) r.error = L"Some files could not be read (they may be in use), so no archive was created.";
    if (r.error.empty()) {
        r.archive = UniquePath(dir, name + ext);
        if (r.archive.empty() || !MoveFileExW(Long(temp).c_str(), Long(r.archive).c_str(), 0)) { r.error = L"The archive could not be saved."; r.archive.clear(); }
    }
    if (!r.error.empty()) DeleteFileW(Long(temp).c_str());
    return r;
}

}  // namespace ak::util
