#pragma once
#include <string>
#include <vector>
#include <windows.h>

// All files are staged beside the destination first. Publish the manifest last.
// Retain backups on rollback failure so a locked target cannot destroy the previous bytes.
class ResourceBatch {
    struct Entry { std::wstring path, staged, previous; bool existed; };
    std::vector<Entry> items;
    const std::wstring suffix = L".ankh-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
        std::to_wstring(GetCurrentThreadId()) + L"-" + std::to_wstring(GetTickCount64());
public:
    ResourceBatch() = default;
    ResourceBatch(const ResourceBatch&) = delete;
    ResourceBatch& operator=(const ResourceBatch&) = delete;
    ~ResourceBatch() { for (const auto& e : items) DeleteFileW(e.staged.c_str()); }
    bool Stage(const std::wstring& path, const void* bytes, DWORD size) {
        if (!bytes || !size) return false;
        const auto attr = GetFileAttributesW(path.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES && GetLastError() != ERROR_FILE_NOT_FOUND) return false;
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) return false;
        Entry e{path, path+suffix+L".new", path+suffix+L".old", attr != INVALID_FILE_ATTRIBUTES};
        const HANDLE f = CreateFileW(e.staged.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        const bool ok = WriteFile(f, bytes, size, &written, nullptr) && written == size && FlushFileBuffers(f);
        CloseHandle(f);
        items.push_back(e);
        return ok;
    }
    template<class Verify, class OnFailure>
    bool Commit(Verify verify, OnFailure report) {
        size_t done = 0;
        for (const auto& e : items) {
            if (e.existed && !CopyFileW(e.path.c_str(), e.previous.c_str(), TRUE)) break;
            const DWORD flags = MOVEFILE_WRITE_THROUGH | (e.existed ? MOVEFILE_REPLACE_EXISTING : 0);
            if (!MoveFileExW(e.staged.c_str(), e.path.c_str(), flags)) {
                if (e.existed) DeleteFileW(e.previous.c_str());
                break;
            }
            ++done;
        }
        if (done == items.size() && verify()) {
            for (const auto& e : items) if (e.existed) DeleteFileW(e.previous.c_str());
            return true;
        }
        while (done) {
            const auto& e = items[--done];
            if (e.existed) {
                if (!MoveFileExW(e.previous.c_str(), e.path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) report(e.previous);
            } else if (!DeleteFileW(e.path.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) report(e.path);
        }
        return false;
    }
};
