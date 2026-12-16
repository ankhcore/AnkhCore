// file_tasks.h - carries out a folder plan the person approved, and takes it back.
// Rules: move only (never delete a file), never overwrite, write the journal line before each move, say what really happened.
// The journal is UTF-16 text: "M|from|to" for a file that is about to move, "D|folder" for a folder this run created, "X|from|to" for a move that did not happen (undo leaves those alone). '|' cannot be in a Windows path.
#pragma once
#include <windows.h>
#include <atomic>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace ak {

struct FileTaskResult { int moved = 0, failed = 0; bool cancelled = false, journalFailed = false; };

inline bool FileTaskAppend(HANDLE h, const std::wstring& line) {
    const std::wstring s = line + L"\r\n";
    DWORD n = 0; const DWORD bytes = static_cast<DWORD>(s.size() * sizeof(wchar_t));
    return WriteFile(h, s.data(), bytes, &n, nullptr) && n == bytes && FlushFileBuffers(h);
}
inline std::wstring FileTaskParent(const std::wstring& p) { const size_t at = p.find_last_of(L"\\/"); return at == std::wstring::npos ? L"" : p.substr(0, at); }

// moves: (from, to) pairs. stop: asked before each file; what has moved stays in the journal and can be undone.
inline FileTaskResult FileTaskRun(const std::vector<std::pair<std::wstring, std::wstring>>& moves, const std::wstring& journal,
                                  const std::function<bool()>& stop = {}) {
    FileTaskResult r;
    HANDLE h = CreateFileW(journal.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) { r.journalFailed = true; return r; }
    for (const auto& m : moves) {
        if (stop && stop()) { r.cancelled = true; break; }
        const std::wstring dir = FileTaskParent(m.second);
        if (GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES) {
            if (!FileTaskAppend(h, L"D|" + dir)) { r.journalFailed = true; break; }
            CreateDirectoryW(dir.c_str(), nullptr);
        }
        if (!FileTaskAppend(h, L"M|" + m.first + L"|" + m.second)) { r.journalFailed = true; break; }   // no record, no move
        const bool ok = MoveFileExW(m.first.c_str(), m.second.c_str(), 0) &&   // 0: fails if the target exists, and never copies across drives
            GetFileAttributesW(m.second.c_str()) != INVALID_FILE_ATTRIBUTES && GetFileAttributesW(m.first.c_str()) == INVALID_FILE_ATTRIBUTES;
        if (ok) ++r.moved; else { ++r.failed; if (!FileTaskAppend(h, L"X|" + m.first + L"|" + m.second)) { r.journalFailed = true; break; } }
    }
    CloseHandle(h);
    return r;
}

// Puts back what the journal says moved, newest first. A file whose old place is taken again is left where it is and counted as failed.
inline FileTaskResult FileTaskUndo(const std::wstring& journal) {
    FileTaskResult r;
    HANDLE h = CreateFileW(journal.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) { r.journalFailed = true; return r; }
    LARGE_INTEGER size{}; std::wstring text; DWORD n = 0;
    if (GetFileSizeEx(h, &size) && size.QuadPart > 0 && size.QuadPart < (64 << 20)) {
        text.resize(static_cast<size_t>(size.QuadPart) / sizeof(wchar_t));
        if (!ReadFile(h, text.data(), static_cast<DWORD>(text.size() * sizeof(wchar_t)), &n, nullptr)) text.clear();
    }
    CloseHandle(h);
    std::vector<std::wstring> lines; size_t a = 0;
    for (size_t e; (e = text.find(L"\r\n", a)) != std::wstring::npos; a = e + 2) lines.push_back(text.substr(a, e - a));
    std::set<std::wstring> skip;
    for (size_t i = lines.size(); i-- > 0;) {
        const std::wstring& line = lines[i];
        if (line.rfind(L"D|", 0) == 0) { RemoveDirectoryW(line.c_str() + 2); continue; }   // only succeeds when empty
        const size_t bar = line.find(L'|', 2);
        if (line.rfind(L"X|", 0) == 0) { skip.insert(line.substr(2)); continue; }
        if (line.rfind(L"M|", 0) != 0 || bar == std::wstring::npos || skip.count(line.substr(2))) continue;
        const std::wstring from = line.substr(2, bar - 2), to = line.substr(bar + 1);
        if (GetFileAttributesW(to.c_str()) == INVALID_FILE_ATTRIBUTES) continue;   // it never moved, or the person moved it since
        if (MoveFileExW(to.c_str(), from.c_str(), 0)) ++r.moved; else ++r.failed;
    }
    if (!r.failed) DeleteFileW(journal.c_str());
    return r;
}

}  // namespace ak
