#pragma once
#include "base.h"

namespace ak {

struct FolderInspectLargestFile {
    std::wstring path;
    uint64_t bytes = 0;
    FILETIME modified{};
};
struct FolderInspectTypeCount {
    uint64_t files = 0, bytes = 0;
};
struct FolderInspectResult {
    bool validRoot = false, canceled = false, depthLimited = false;
    uint64_t files = 0, bytes = 0, skippedReparse = 0, inaccessibleFolders = 0;
    FILETIME latestModified{};
    std::wstring latestPath;
    std::map<std::wstring, FolderInspectTypeCount> byType;
    std::vector<FolderInspectLargestFile> largest;
};
struct FolderInspectPending { std::wstring path; unsigned depth = 0; };

inline FolderInspectResult FolderInspect(const std::wstring& root, unsigned maxDepth,
                                         const std::atomic<bool>* cancel = nullptr, size_t maxItems = 200000) {
    FolderInspectResult result;
    const DWORD rootAttr = GetFileAttributesW(root.c_str());
    if (rootAttr == INVALID_FILE_ATTRIBUTES || !(rootAttr & FILE_ATTRIBUTE_DIRECTORY) || (rootAttr & FILE_ATTRIBUTE_REPARSE_POINT)) return result;
    result.validRoot = true;
    std::vector<FolderInspectPending> pending{{root, 0}};
    size_t visited = 0;
    while (!pending.empty()) {
        if (cancel && cancel->load()) { result.canceled = true; break; }
        auto dir = std::move(pending.back()); pending.pop_back();
        WIN32_FIND_DATAW data{};
        HANDLE find = FindFirstFileW((dir.path + L"\\*").c_str(), &data);
        if (find == INVALID_HANDLE_VALUE) { ++result.inaccessibleFolders; continue; }
        do {
            if (++visited > maxItems) { result.canceled = true; break; }
            if (cancel && cancel->load()) { result.canceled = true; break; }
            if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..")) continue;
            const std::wstring path = dir.path + L"\\" + data.cFileName;
            if (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { ++result.skippedReparse; continue; }
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (dir.depth < maxDepth) pending.push_back({path, dir.depth + 1});
                else result.depthLimited = true;
                continue;
            }
            const uint64_t size = (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
            ++result.files; result.bytes += size;
            const size_t dot = path.find_last_of(L'.'), slash = path.find_last_of(L"\\/");
            std::wstring ext = dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash) || dot + 1 >= path.size()
                ? L"[no extension]" : Lower(path.substr(dot + 1));
            auto& type = result.byType[ext]; ++type.files; type.bytes += size;
            if (CompareFileTime(&data.ftLastWriteTime, &result.latestModified) > 0) { result.latestModified = data.ftLastWriteTime; result.latestPath = path; }
            result.largest.push_back({path, size, data.ftLastWriteTime});
            std::sort(result.largest.begin(), result.largest.end(), [](const auto& a, const auto& b) { return a.bytes > b.bytes; });
            if (result.largest.size() > 20) result.largest.resize(20);
        } while (FindNextFileW(find, &data));
        FindClose(find);
        if (result.canceled) break;
    }
    return result;
}

inline std::wstring FolderInspectFormatTime(const FILETIME& ft) {
    SYSTEMTIME utc{}, local{};
    if (!FileTimeToSystemTime(&ft, &utc) || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) return L"unknown";
    wchar_t text[32]{};
    swprintf_s(text, L"%04u-%02u-%02u %02u:%02u:%02u", local.wYear, local.wMonth, local.wDay, local.wHour, local.wMinute, local.wSecond);
    return text;
}

inline std::wstring FolderInspectReport(const FolderInspectResult& r, bool arabic) {
    if (!r.validRoot) return arabic ? L"تعذر فتح المجلد أو أنه رابط/نقطة إعادة توجيه." : L"Folder is unreadable or is a reparse point.";
    std::wstring out = arabic ? L"تقرير فحص المجلد (بيانات الملفات فقط)\r\n" : L"Folder inspection (file metadata only)\r\n";
    out += (arabic ? L"الملفات: " : L"Files: ") + std::to_wstring(r.files) + (arabic ? L"؛ الحجم: " : L"; total bytes: ") + std::to_wstring(r.bytes) + L"\r\n";
    out += (arabic ? L"الأعداد حسب النوع:\r\n" : L"By file type:\r\n");
    for (const auto& row : r.byType) out += row.first + L": " + std::to_wstring(row.second.files) + L" files, " + std::to_wstring(row.second.bytes) + L" bytes\r\n";
    out += arabic ? L"أكبر الملفات:\r\n" : L"Largest files:\r\n";
    for (const auto& file : r.largest) out += file.path + L" — " + std::to_wstring(file.bytes) + L" bytes\r\n";
    if (!r.latestPath.empty()) out += (arabic ? L"أحدث تعديل: " : L"Latest modification: ") + r.latestPath + L" — " + FolderInspectFormatTime(r.latestModified) + L"\r\n";
    if (r.skippedReparse) out += (arabic ? L"تم تجاوز الروابط: " : L"Reparse points skipped: ") + std::to_wstring(r.skippedReparse) + L"\r\n";
    if (r.inaccessibleFolders) out += (arabic ? L"مجلدات تعذر قراءتها: " : L"Inaccessible folders: ") + std::to_wstring(r.inaccessibleFolders) + L"\r\n";
    if (r.depthLimited) out += arabic ? L"وصل الفحص إلى حد العمق المحدد.\r\n" : L"The requested depth limit was reached.\r\n";
    if (r.canceled) out += arabic ? L"أُلغي الفحص؛ التقرير جزئي.\r\n" : L"Inspection canceled; report is partial.\r\n";
    return out;
}

} // namespace ak
