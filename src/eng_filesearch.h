#pragma once
#include "base.h"
#include <algorithm>

namespace ak {
struct FileSearchHit { std::wstring path, excerpt; };
struct FileSearchLimits { size_t maxFiles = 5000; uint64_t maxBytesPerFile = 1024 * 1024; uint64_t maxTotalBytes = 32ull * 1024 * 1024; };
struct FileSearchIndex {
    std::vector<std::pair<std::wstring,std::wstring>> documents; // path, decoded text; session memory only
    uint64_t bytesIndexed = 0;
    void Clear() { documents.clear(); bytesIndexed = 0; }
};
inline bool FileSearchSupported(const std::wstring& path) {
    const auto p = path.find_last_of(L'.'); if (p == std::wstring::npos) return false;
    std::wstring ext = path.substr(p); std::transform(ext.begin(), ext.end(), ext.begin(), towlower);
    static const wchar_t* exts[] = {L".txt",L".md",L".csv",L".h",L".hpp",L".c",L".cpp",L".cc",L".cs",L".py",L".js",L".ts",L".json",L".xml",L".ini",L".yaml",L".yml"};
    for (auto e : exts) if (ext == e) return true; return false;
}
inline bool FileSearchReadUtf8(const std::wstring& path, uint64_t cap, std::wstring& text, uint64_t& bytesRead) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{}; bool ok = GetFileSizeEx(h, &size) && size.QuadPart >= 0 && static_cast<uint64_t>(size.QuadPart) <= cap;
    std::string raw; if (ok) { raw.resize(static_cast<size_t>(size.QuadPart)); DWORD n=0; ok = raw.empty() || (ReadFile(h, raw.data(), static_cast<DWORD>(raw.size()), &n, nullptr) && n == raw.size()); }
    CloseHandle(h); if (!ok) return false;
    bytesRead = raw.size(); if (raw.size() >= 3 && (unsigned char)raw[0]==0xef && (unsigned char)raw[1]==0xbb && (unsigned char)raw[2]==0xbf) raw.erase(0,3);
    if (raw.size() > INT_MAX) return false;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.data(), static_cast<int>(raw.size()), nullptr, 0);
    if (n > 0) { text.resize(n); MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.data(), static_cast<int>(raw.size()), text.data(), n); }
    else { text.assign(raw.begin(), raw.end()); }
    return true;
}
inline size_t FileSearchIndexFolder(FileSearchIndex& index, const std::wstring& root, const FileSearchLimits& lim = {}) {
    std::vector<std::wstring> pending{root}; size_t added=0;
    while (!pending.empty() && index.documents.size() < lim.maxFiles && index.bytesIndexed < lim.maxTotalBytes) {
        auto dir = std::move(pending.back()); pending.pop_back(); WIN32_FIND_DATAW fd{};
        HANDLE f = FindFirstFileW((dir + L"\\*").c_str(), &fd); if (f == INVALID_HANDLE_VALUE) continue;
        do { if (!wcscmp(fd.cFileName,L".") || !wcscmp(fd.cFileName,L"..")) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
            const auto path = dir + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) pending.push_back(path);
            else if (FileSearchSupported(path) && index.documents.size() < lim.maxFiles) {
                std::wstring text; uint64_t bytes=0; const auto cap=std::min(lim.maxBytesPerFile, lim.maxTotalBytes-index.bytesIndexed);
                if (FileSearchReadUtf8(path, cap, text, bytes)) { index.documents.emplace_back(path,std::move(text)); index.bytesIndexed+=bytes; ++added; }
            }
        } while (FindNextFileW(f,&fd)); FindClose(f);
    }
    return added;
}
inline std::vector<FileSearchHit> FileSearchQuery(const FileSearchIndex& index, const std::wstring& query, size_t maxHits=100) {
    std::vector<FileSearchHit> out; if (query.empty()) return out;
    std::wstring needle=query; std::transform(needle.begin(),needle.end(),needle.begin(),towlower);
    for (const auto& d:index.documents) { std::wstring hay=d.second; std::transform(hay.begin(),hay.end(),hay.begin(),towlower); size_t at=hay.find(needle); if(at==std::wstring::npos) continue;
        size_t a=d.second.rfind(L'\n',at); a=a==std::wstring::npos?0:a+1; size_t b=d.second.find(L'\n',at); if(b==std::wstring::npos)b=d.second.size();
        out.push_back({d.first,d.second.substr(a,std::min<size_t>(b-a,500))}); if(out.size()>=maxHits) break;
    } return out;
}
}
