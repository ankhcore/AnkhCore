#pragma once
#include "eng_folder_inspect.h"

namespace ak {

struct FolderOrganizeMove { std::wstring from, to, extension; };
struct FolderOrganizePlan { bool validRoot = false; std::wstring refusal; std::vector<FolderOrganizeMove> moves; };

inline std::wstring FolderPlanCanonical(const std::wstring& path) {
    wchar_t full[32768]{}; const DWORD n = GetFullPathNameW(path.c_str(), static_cast<DWORD>(std::size(full)), full, nullptr);
    if (!n || n >= std::size(full)) return {};
    std::wstring out(full, n); while (out.size() > 3 && (out.back() == L'\\' || out.back() == L'/')) out.pop_back();
    return Lower(out);
}
inline bool FolderPlanUnder(const std::wstring& path, const std::wstring& parent) {
    if (parent.empty()) return false;
    const auto p = FolderPlanCanonical(path), root = FolderPlanCanonical(parent);
    return !p.empty() && (p == root || (p.size() > root.size() && p.compare(0, root.size(), root) == 0 && (p[root.size()] == L'\\' || p[root.size()] == L'/')));
}
inline std::wstring FolderPlanExtension(const std::wstring& name) {
    const size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot == 0 || dot + 1 == name.size()) return L"[no extension]";
    return Lower(name.substr(dot + 1));
}
inline std::wstring FolderPlanFolderName(const std::wstring& extension) {
    if (extension == L"[no extension]") return L"_NoExtension";
    std::wstring out;
    for (wchar_t c : extension) if (iswalnum(c) || c == L'-' || c == L'_') out += c; else out += L'_';
    if (out.empty()) out = L"_Other";
    if (out.size() > 32) out.resize(32);
    return out;
}

// Build a flat dry-run plan from immediate files only. It does not create folders or move anything.
inline FolderOrganizePlan FolderBuildOrganizePlan(const std::wstring& root, const std::atomic<bool>* cancel = nullptr) {
    FolderOrganizePlan plan;
    const DWORD attr = GetFileAttributesW(root.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY) || (attr & FILE_ATTRIBUTE_REPARSE_POINT)) {
        plan.refusal = L"The selected folder is missing, unreadable, or a reparse point."; return plan;
    }
    wchar_t win[MAX_PATH]{}, programFiles[MAX_PATH]{}, programFilesX86[MAX_PATH]{}, volume[MAX_PATH]{};
    GetWindowsDirectoryW(win, MAX_PATH); GetEnvironmentVariableW(L"ProgramFiles", programFiles, MAX_PATH);
    GetEnvironmentVariableW(L"ProgramFiles(x86)", programFilesX86, MAX_PATH); GetVolumePathNameW(root.c_str(), volume, MAX_PATH);
    const auto canonical = FolderPlanCanonical(root), volumeRoot = FolderPlanCanonical(volume);
    if (canonical.empty() || canonical == volumeRoot) { plan.refusal = L"Drive roots cannot be organized."; return plan; }
    for (const wchar_t* protectedPath : {win, programFiles, programFilesX86}) if (*protectedPath && FolderPlanUnder(root, protectedPath)) {
        plan.refusal = L"Windows and Program Files folders cannot be organized."; return plan;
    }
    plan.validRoot = true;
    WIN32_FIND_DATAW data{}; HANDLE find = FindFirstFileW((root + L"\\*").c_str(), &data);
    if (find == INVALID_HANDLE_VALUE) { plan.validRoot = false; plan.refusal = L"The selected folder cannot be enumerated."; return plan; }
    std::set<std::wstring> reserved;
    do {
        if (cancel && cancel->load()) { plan.validRoot = false; plan.refusal = L"Planning was canceled; no plan is available."; plan.moves.clear(); break; }
        if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..") ||
            (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) continue;
        const std::wstring from = root + L"\\" + data.cFileName;
        const std::wstring extension = FolderPlanExtension(data.cFileName);
        const std::wstring folder = root + L"\\" + FolderPlanFolderName(extension);
        std::wstring filename = data.cFileName;
        const size_t dot = filename.find_last_of(L'.');
        const std::wstring stem = dot == std::wstring::npos || dot == 0 ? filename : filename.substr(0, dot);
        const std::wstring suffix = dot == std::wstring::npos || dot == 0 ? L"" : filename.substr(dot);
        std::wstring to = folder + L"\\" + filename;
        for (unsigned serial = 2; GetFileAttributesW(to.c_str()) != INVALID_FILE_ATTRIBUTES || reserved.count(Lower(to)); ++serial)
            to = folder + L"\\" + stem + L" (" + std::to_wstring(serial) + L")" + suffix;
        reserved.insert(Lower(to));
        plan.moves.push_back({from, to, extension});
    } while (FindNextFileW(find, &data));
    FindClose(find);
    return plan;
}

inline std::wstring FolderOrganizePlanText(const FolderOrganizePlan& plan, bool arabic) {
    if (!plan.validRoot) return plan.refusal.empty() ? (arabic ? L"تعذر إنشاء الخطة." : L"Could not build the plan.") : plan.refusal;
    std::wstring out = arabic ? L"معاينة تنظيم فقط — لم تُنقل أي ملفات:\r\n" : L"Dry-run organization preview — no files moved:\r\n";
    for (const auto& move : plan.moves) out += L"[" + move.extension + L"] " + move.from + L" -> " + move.to + L"\r\n";
    if (plan.moves.empty()) out += arabic ? L"لا توجد ملفات مباشرة للتخطيط.\r\n" : L"No immediate files to plan.\r\n";
    return out;
}

} // namespace ak
