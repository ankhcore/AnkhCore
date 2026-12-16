#pragma once
// What a mods/settings update is about to overwrite, so that all of it can be put back together.
// Record every file and registry key first, then change them. The record is on disk (index.txt) and survives the process.
#include "base.h"
#include <filesystem>

namespace ak {

class UpdateTxn {
    std::wstring dir_;
    std::string index_;
    int next_ = 0;
    bool Append(const std::string& line) {
        index_ += line + "\n";
        return WriteAtomic(dir_ + L"\\index.txt", reinterpret_cast<const uint8_t*>(index_.data()), index_.size());
    }
public:
    // dir must not exist yet: an earlier record is never reused.
    bool Begin(const std::wstring& dir) {
        std::error_code ec;
        if (std::filesystem::exists(dir, ec) || ec) return false;
        std::filesystem::create_directories(dir, ec);
        dir_ = dir; index_.clear(); next_ = 0;
        return !ec && Append("v1");
    }
    const std::wstring& Dir() const { return dir_; }
    bool SaveFile(const std::wstring& path) {
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
            const DWORD e = GetLastError();
            if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return false;
            return Append("N\t" + WToUtf8(path));
        }
        const std::wstring copy = L"f" + std::to_wstring(next_++);
        return CopyFileW(path.c_str(), (dir_ + L"\\" + copy).c_str(), TRUE) && Append("F\t" + WToUtf8(path) + "\t" + WToUtf8(copy));
    }
    // Copies root\sub (values and subkeys) under root\store, which must be empty or new.
    bool SaveKey(HKEY root, const std::wstring& sub, const std::wstring& store) {
        HKEY from = nullptr, to = nullptr;
        LONG rc = RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &from);
        const bool absent = rc == ERROR_FILE_NOT_FOUND;
        if (absent) rc = ERROR_SUCCESS;
        if (!rc) {
            const LONG cleared = RegDeleteKeyExW(root, store.c_str(), KEY_WOW64_64KEY, 0);
            if (cleared != ERROR_SUCCESS && cleared != ERROR_FILE_NOT_FOUND) {   // it has subkeys
                HKEY old = nullptr;
                if (!RegOpenKeyExW(root, store.c_str(), 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, &old)) { rc = RegDeleteTreeW(old, nullptr); RegCloseKey(old); }
            }
        }
        if (!rc && !absent) {
            rc = RegCreateKeyExW(root, store.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, nullptr, &to, nullptr);
            if (!rc) rc = RegCopyTreeW(from, nullptr, to);
        }
        if (to) RegCloseKey(to);
        if (from) RegCloseKey(from);
        if (rc) return false;
        return Append(std::string(absent ? "A" : "K") + "\t" + std::to_string(reinterpret_cast<uintptr_t>(root) & 0xffffffffu) + "\t" + WToUtf8(sub) + "\t" + WToUtf8(store));
    }
    static bool Same(const std::wstring& a, const std::wstring& b) {
        std::vector<uint8_t> x, y;
        return ReadAll(a, x) && ReadAll(b, y) && x == y;
    }
    // Puts everything back. false when any single item could not be restored; the others are still attempted.
    static bool Restore(const std::wstring& dir) {
        const std::string text = ReadText(dir + L"\\index.txt");
        if (text.rfind("v1\n", 0) != 0) return false;
        bool ok = true;
        for (const auto& line : Split(Utf8ToW(text.substr(3)), L'\n')) {
            const auto c = Split(line, L'\t');
            if (c.empty() || c[0].empty()) continue;
            if (c[0] == L"N" && c.size() == 2) ok &= DeleteFileW(c[1].c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
            else if (c[0] == L"F" && c.size() == 3) ok &= Same(dir + L"\\" + c[2], c[1]) || CopyFileW((dir + L"\\" + c[2]).c_str(), c[1].c_str(), FALSE) != 0;   // a loaded DLL that never changed needs no write
            else if ((c[0] == L"K" || c[0] == L"A") && c.size() == 4) {
                const HKEY root = reinterpret_cast<HKEY>(static_cast<LONG_PTR>(static_cast<LONG>(std::stoul(c[1]))));
                HKEY now = nullptr, was = nullptr;
                LONG rc = RegOpenKeyExW(root, c[2].c_str(), 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, &now);
                if (c[0] == L"A") {   // the key did not exist
                    if (!rc) { rc = RegDeleteTreeW(now, nullptr); RegCloseKey(now); if (!rc) rc = RegDeleteKeyExW(root, c[2].c_str(), KEY_WOW64_64KEY, 0); }
                    ok &= rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND;
                    continue;
                }
                if (rc == ERROR_FILE_NOT_FOUND) rc = RegCreateKeyExW(root, c[2].c_str(), 0, nullptr, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, nullptr, &now, nullptr);
                if (!rc) rc = RegOpenKeyExW(root, c[3].c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &was);   // never clear the live key without the copy in hand
                if (!rc) rc = RegDeleteTreeW(now, nullptr);
                if (!rc) rc = RegCopyTreeW(was, nullptr, now);
                if (was) RegCloseKey(was);
                if (now) RegCloseKey(now);
                ok &= rc == ERROR_SUCCESS;
            } else ok = false;
        }
        return ok;
    }
    static void Discard(const std::wstring& dir) { std::error_code ec; std::filesystem::remove_all(dir, ec); }
};

}  // namespace ak
