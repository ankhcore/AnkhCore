#include "../src/file_tasks.h"
#include <cstdio>

static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static void Make(const std::wstring& p, const char* s) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD n; WriteFile(h, s, static_cast<DWORD>(strlen(s)), &n, nullptr); CloseHandle(h);
}

int main() {
    wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t);
    const std::wstring root = std::wstring(t) + L"ankh_ft_" + std::to_wstring(GetCurrentProcessId());
    CreateDirectoryW(root.c_str(), nullptr);
    Make(root + L"\\a.jpg", "one"); Make(root + L"\\b.jpg", "two"); CreateDirectoryW((root + L"\\jpg").c_str(), nullptr); Make(root + L"\\jpg\\b.jpg", "old");
    int fail = 0;
    auto check = [&](bool ok, int line) { if (!ok) { std::printf("FAIL line %d\n", line); ++fail; } };
    const std::wstring j = root + L"\\journal.txt";
    // b.jpg collides on purpose: it must not overwrite
    const ak::FileTaskResult r = ak::FileTaskRun({{root + L"\\a.jpg", root + L"\\jpg\\a.jpg"}, {root + L"\\b.jpg", root + L"\\jpg\\b.jpg"}}, j);
    check(r.moved == 1 && r.failed == 1, __LINE__);
    check(Exists(root + L"\\b.jpg") && Exists(root + L"\\jpg\\a.jpg"), __LINE__);
    const ak::FileTaskResult u = ak::FileTaskUndo(j);
    check(u.moved == 1 && u.failed == 0, __LINE__);
    check(Exists(root + L"\\a.jpg") && Exists(root + L"\\b.jpg") && Exists(root + L"\\jpg\\b.jpg"), __LINE__);
    // cancel before the first file: nothing moves
    const ak::FileTaskResult c = ak::FileTaskRun({{root + L"\\a.jpg", root + L"\\x\\a.jpg"}}, j, [] { return true; });
    check(c.cancelled && c.moved == 0 && Exists(root + L"\\a.jpg"), __LINE__);
    DeleteFileW((root + L"\\a.jpg").c_str()); DeleteFileW((root + L"\\b.jpg").c_str()); DeleteFileW((root + L"\\jpg\\b.jpg").c_str()); DeleteFileW(j.c_str());
    RemoveDirectoryW((root + L"\\jpg").c_str()); RemoveDirectoryW(root.c_str());
    std::printf(fail ? "FAILED %d\n" : "OK\n", fail);
    return fail;
}
