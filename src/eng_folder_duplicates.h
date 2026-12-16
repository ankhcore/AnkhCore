#pragma once
#include "eng_folder_inspect.h"
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

namespace ak {

struct FolderDuplicateGroup { uint64_t bytes = 0; std::wstring sha256; std::vector<std::wstring> paths; };
struct FolderDuplicateResult { bool validRoot = false, canceled = false; uint64_t candidates = 0, unreadable = 0; std::vector<FolderDuplicateGroup> groups; };

inline bool FolderDuplicateHashFile(const std::wstring& path, BCRYPT_ALG_HANDLE algorithm,
                                    uint64_t expectedSize, std::wstring& digest, const std::atomic<bool>* cancel) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    FILE_ATTRIBUTE_TAG_INFO tag{};
    if (!GetFileInformationByHandleEx(file, FileAttributeTagInfo, &tag, sizeof(tag)) ||
        (tag.FileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) { CloseHandle(file); return false; }
    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(file, &fileSize) || fileSize.QuadPart < 0 || static_cast<uint64_t>(fileSize.QuadPart) != expectedSize) { CloseHandle(file); return false; }

    DWORD objectBytes = 0, hashBytes = 0, got = 0;
    bool ok = BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objectBytes), sizeof(objectBytes), &got, 0) >= 0 &&
              BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashBytes), sizeof(hashBytes), &got, 0) >= 0;
    std::vector<UCHAR> object(objectBytes), hash(hashBytes);
    BCRYPT_HASH_HANDLE state = nullptr;
    if (ok) ok = BCryptCreateHash(algorithm, &state, object.data(), objectBytes, nullptr, 0, 0) >= 0;
    std::vector<UCHAR> buffer(64u << 10); DWORD read = 0;
    while (ok && !(cancel && cancel->load())) {
        if (!ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr)) { ok = false; break; }
        if (!read) break;
        ok = BCryptHashData(state, buffer.data(), read, 0) >= 0;
    }
    if (cancel && cancel->load()) ok = false;
    if (ok) ok = BCryptFinishHash(state, hash.data(), hashBytes, 0) >= 0;
    if (state) BCryptDestroyHash(state);
    CloseHandle(file);
    if (!ok) return false;
    static constexpr wchar_t digits[] = L"0123456789abcdef";
    digest.clear(); digest.reserve(hash.size() * 2);
    for (UCHAR byte : hash) { digest.push_back(digits[byte >> 4]); digest.push_back(digits[byte & 15]); }
    return true;
}

inline FolderDuplicateResult FolderFindDuplicates(const std::wstring& root, unsigned maxDepth,
                                                   const std::atomic<bool>* cancel = nullptr, size_t maxItems = 200000) {
    FolderDuplicateResult result;
    const DWORD attr = GetFileAttributesW(root.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY) || (attr & FILE_ATTRIBUTE_REPARSE_POINT)) return result;
    result.validRoot = true;
    std::map<uint64_t, std::vector<std::wstring>> bySize;
    std::vector<FolderInspectPending> pending{{root, 0}}; size_t visited = 0;
    while (!pending.empty()) {
        if (cancel && cancel->load()) { result.canceled = true; break; }
        auto dir = std::move(pending.back()); pending.pop_back();
        WIN32_FIND_DATAW data{}; HANDLE find = FindFirstFileW((dir.path + L"\\*").c_str(), &data);
        if (find == INVALID_HANDLE_VALUE) continue;
        do {
            if (++visited > maxItems || (cancel && cancel->load())) { result.canceled = true; break; }
            if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..") || (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            const std::wstring path = dir.path + L"\\" + data.cFileName;
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (dir.depth < maxDepth) pending.push_back({path, dir.depth + 1}); continue; }
            const uint64_t size = (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
            bySize[size].push_back(path); ++result.candidates;
        } while (FindNextFileW(find, &data));
        FindClose(find); if (result.canceled) break;
    }
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) { result.unreadable = result.candidates; return result; }
    for (const auto& bucket : bySize) {
        if (bucket.second.size() < 2) continue;
        std::map<std::wstring, std::vector<std::wstring>> byHash;
        for (const auto& path : bucket.second) {
            if (cancel && cancel->load()) { result.canceled = true; break; }
            std::wstring digest;
            if (!FolderDuplicateHashFile(path, algorithm, bucket.first, digest, cancel)) {
                if (cancel && cancel->load()) result.canceled = true; else ++result.unreadable;
                if (result.canceled) break;
                continue;
            }
            byHash[digest].push_back(path);
        }
        for (auto& group : byHash) if (group.second.size() > 1) result.groups.push_back({bucket.first, group.first, std::move(group.second)});
        if (result.canceled) break;
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return result;
}

inline std::wstring FolderDuplicateReport(const FolderDuplicateResult& result, bool arabic) {
    if (!result.validRoot) return arabic ? L"المجلد غير صالح أو رابط." : L"Folder is invalid or is a reparse point.";
    std::wstring out = arabic ? L"مجموعات الملفات المتطابقة (SHA-256):\r\n" : L"Duplicate file groups (SHA-256):\r\n";
    if (result.groups.empty() && !result.canceled) out += arabic ? L"لم يُعثر على ملفات متطابقة.\r\n" : L"No duplicate files were found.\r\n";
    for (const auto& group : result.groups) {
        out += std::to_wstring(group.bytes) + L" bytes — SHA-256 " + group.sha256 + L"\r\n";
        for (const auto& path : group.paths) out += L"  " + path + L"\r\n";
    }
    if (result.unreadable) out += (arabic ? L"تعذر حساب hash لبعض الملفات: " : L"Files that could not be hashed: ") + std::to_wstring(result.unreadable) + L"\r\n";
    if (result.canceled) out += arabic ? L"أُلغي البحث؛ النتائج جزئية.\r\n" : L"Search canceled; results are partial.\r\n";
    return out;
}

} // namespace ak
