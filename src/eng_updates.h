#pragma once
#include "eng_wua_com.h"

namespace ak {

struct WindowsUpdateStatus {
    bool querySucceeded = false, restartKnown = false, restartRequired = false;
    std::wstring error, note;
    std::vector<WuUpdate> pending;
};

inline WindowsUpdateStatus WindowsUpdateBuildStatus(const WuSearchResult& search, bool restartKnown, bool restartRequired) {
    WindowsUpdateStatus status; status.querySucceeded = search.ok; status.restartKnown = restartKnown;
    status.restartRequired = restartRequired; status.error = search.err.text; status.note = search.note;
    if (search.ok) for (const auto& update : search.updates)
        if (update.state == WuState::Available || update.state == WuState::Downloaded) status.pending.push_back(update);
    return status;
}

inline std::pair<bool, bool> WindowsUpdateRestartIndicators() {
    constexpr wchar_t cbs[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\RebootPending";
    constexpr wchar_t wu[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WindowsUpdate\\Auto Update\\RebootRequired";
    constexpr wchar_t session[] = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager";
    bool known = true;
    const auto keyState = [&](const wchar_t* path) {
        HKEY h = nullptr; const LONG rc = RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_READ | KEY_WOW64_64KEY, &h);
        if (rc == ERROR_SUCCESS) { RegCloseKey(h); return 1; }
        if (rc == ERROR_ACCESS_DENIED) known = false;
        return 0;
    };
    bool pending = keyState(cbs) != 0 || keyState(wu) != 0;
    HKEY h = nullptr; const LONG rc = RegOpenKeyExW(HKEY_LOCAL_MACHINE, session, 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &h);
    if (rc == ERROR_ACCESS_DENIED) known = false;
    else if (rc == ERROR_SUCCESS) {
        DWORD type = 0, bytes = 0; const LONG query = RegQueryValueExW(h, L"PendingFileRenameOperations", nullptr, &type, nullptr, &bytes);
        if (query == ERROR_SUCCESS && bytes) pending = true;
        else if (query != ERROR_FILE_NOT_FOUND) known = false;
        RegCloseKey(h);
    } else if (rc != ERROR_FILE_NOT_FOUND && rc != ERROR_PATH_NOT_FOUND) known = false;
    return {known, pending};
}

// Windows Update search is metadata-only but can contact Microsoft's update service; call it off the UI thread.
inline WindowsUpdateStatus WindowsUpdateCollectLive() {
    WuaProvider provider;
    const WuSearchResult search = provider.Search();
    const auto reboot = WindowsUpdateRestartIndicators();
    return WindowsUpdateBuildStatus(search, reboot.first, reboot.second);
}

inline std::wstring WindowsUpdateStatusText(const WindowsUpdateStatus& status, bool arabic) {
    std::wstring out = arabic ? L"تحديثات Windows المعلقة:\r\n" : L"Pending Windows updates:\r\n";
    if (!status.querySucceeded) out += (arabic ? L"تعذر الاستعلام: " : L"Search failed: ") + status.error + L"\r\n";
    else if (status.pending.empty()) out += arabic ? L"لا توجد تحديثات غير مثبتة في نتيجة Windows Update.\r\n" : L"No uninstalled updates were returned by Windows Update.\r\n";
    for (const auto& update : status.pending) {
        out += update.title;
        if (!update.kb.empty()) out += L" — " + update.kb;
        out += L" — " + std::wstring(WuStateLabel(update.state)) + L" — " + WuSizeText(update) + L"\r\n";
    }
    if (!status.note.empty()) out += status.note + L"\r\n";
    out += (arabic ? L"إعادة تشغيل مطلوبة: " : L"Restart required: ");
    out += !status.restartKnown ? (arabic ? L"غير معروفة" : L"Unknown") : status.restartRequired ? (arabic ? L"نعم" : L"Yes") : (arabic ? L"لا توجد علامة معلقة" : L"No pending indicator");
    out += L"\r\n";
    return out;
}

} // namespace ak
