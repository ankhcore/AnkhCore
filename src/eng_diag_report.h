#pragma once
#include "redact.h"

namespace ak {

// Pure report builder: callers may preview this string before choosing to share it.
inline std::string DiagReportBuild(const std::wstring& version, const std::string& logUtf8,
                                   const RedactIdentity& identity) {
    constexpr size_t kMaxLogBytes = 1u << 20;
    std::string tail = logUtf8;
    if (tail.size() > kMaxLogBytes) tail.erase(0, tail.size() - kMaxLogBytes);
    // Avoid beginning with a partial UTF-8 line when taking the bounded tail.
    if (const size_t firstLine = tail.find('\n'); firstLine != std::string::npos && logUtf8.size() > tail.size())
        tail.erase(0, firstLine + 1);
    tail = RedactText(std::move(tail), identity);
    std::string report = "AnkhCore diagnostic report\r\nVersion: " + WToUtf8(version) +
        "\r\nLog excerpt: last 1 MiB maximum; personal data and credentials redacted.\r\n\r\n";
    report += tail;
    return report;
}

inline std::string DiagReportReadLogTail(const std::wstring& path, size_t maxBytes = 1u << 20) {
    maxBytes = std::min<size_t>(maxBytes, 1u << 20);
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0) { CloseHandle(file); return {}; }
    const DWORD count = static_cast<DWORD>(std::min<LONGLONG>(size.QuadPart, maxBytes));
    LARGE_INTEGER offset{}; offset.QuadPart = size.QuadPart - count;
    if (!SetFilePointerEx(file, offset, nullptr, FILE_BEGIN)) { CloseHandle(file); return {}; }
    std::string data(count, '\0'); DWORD got = 0;
    const BOOL ok = ReadFile(file, data.data(), count, &got, nullptr);
    CloseHandle(file);
    if (!ok) return {};
    data.resize(got);
    if (size.QuadPart > count) {
        const size_t nl = data.find('\n');
        if (nl != std::string::npos) data.erase(0, nl + 1);
    }
    return data;
}

inline std::string DiagReportBuildLive() {
    return DiagReportBuild(kVersionLabel, DiagReportReadLogTail(LogPath()), CurrentIdentity());
}

} // namespace ak
