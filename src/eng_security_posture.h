#pragma once
#include "base.h"
#include <netfw.h>

namespace ak {

struct SecurityCheck { bool known = false, enabled = false; };
struct SecurityPosture {
    std::wstring defenderService;
    SecurityCheck defenderRealtime;
    std::map<std::wstring, SecurityCheck> firewall;
    SecurityCheck uac, secureBoot, restartPending;
    std::wstring uacPromptBehavior;
};

inline std::wstring SecurityServiceState(const wchar_t* name) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) return L"Unknown";
    SC_HANDLE service = OpenServiceW(scm, name, SERVICE_QUERY_STATUS);
    if (!service) { const DWORD error = GetLastError(); CloseServiceHandle(scm); return error == ERROR_SERVICE_DOES_NOT_EXIST ? L"Not installed" : L"Unknown"; }
    SERVICE_STATUS_PROCESS status{}; DWORD bytes = 0;
    const bool ok = QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO, reinterpret_cast<BYTE*>(&status), sizeof(status), &bytes) != FALSE;
    CloseServiceHandle(service); CloseServiceHandle(scm);
    if (!ok) return L"Unknown";
    return status.dwCurrentState == SERVICE_RUNNING ? L"Running" : status.dwCurrentState == SERVICE_STOPPED ? L"Stopped" : L"Transitioning";
}

inline std::map<std::wstring, SecurityCheck> SecurityFirewallRead() {
    std::map<std::wstring, SecurityCheck> result{{L"Domain", {}}, {L"Private", {}}, {L"Public", {}}};
    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INetFwPolicy2* policy = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&policy)))) {
        const std::pair<const wchar_t*, NET_FW_PROFILE_TYPE2> profiles[] = {{L"Domain", NET_FW_PROFILE2_DOMAIN}, {L"Private", NET_FW_PROFILE2_PRIVATE}, {L"Public", NET_FW_PROFILE2_PUBLIC}};
        for (const auto& profile : profiles) {
            VARIANT_BOOL enabled = VARIANT_FALSE;
            if (SUCCEEDED(policy->get_FirewallEnabled(profile.second, &enabled))) result[profile.first] = {true, enabled == VARIANT_TRUE};
        }
        policy->Release();
    }
    if (init == S_OK || init == S_FALSE) CoUninitialize();
    return result;
}

inline SecurityPosture SecurityPostureCollectLive() {
    SecurityPosture report;
    report.defenderService = SecurityServiceState(L"WinDefend");
    constexpr wchar_t defenderKey[] = L"SOFTWARE\\Microsoft\\Windows Defender\\Real-Time Protection";
    const DWORD unknown = 0xFFFFFFFFu;
    const DWORD disabled = RegDword(HKEY_LOCAL_MACHINE, defenderKey, L"DisableRealtimeMonitoring", unknown);
    if (disabled != unknown) report.defenderRealtime = {true, disabled == 0};
    report.firewall = SecurityFirewallRead();

    constexpr wchar_t uacKey[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System";
    const auto luaValue = RegGet(HKEY_LOCAL_MACHINE, uacKey, L"EnableLUA");
    if (luaValue.exists && luaValue.type == REG_DWORD && luaValue.data.size() >= sizeof(DWORD))
        report.uac = {true, *reinterpret_cast<const DWORD*>(luaValue.data.data()) != 0};
    const auto prompt = RegGet(HKEY_LOCAL_MACHINE, uacKey, L"ConsentPromptBehaviorAdmin");
    if (prompt.exists && prompt.type == REG_DWORD && prompt.data.size() >= sizeof(DWORD))
        report.uacPromptBehavior = std::to_wstring(*reinterpret_cast<const DWORD*>(prompt.data.data()));

    DWORD secureBoot = 0;
    SetLastError(ERROR_SUCCESS);
    const DWORD secureBootBytes = GetFirmwareEnvironmentVariableW(L"SecureBoot", L"{8BE4DF61-93CA-11D2-AA0D-00E098032B8C}", &secureBoot, sizeof(secureBoot));
    if (secureBootBytes == sizeof(secureBoot)) report.secureBoot = {true, secureBoot != 0};

    bool pending = false, known = true;
    for (const auto& item : {std::pair<const wchar_t*, const wchar_t*>{L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\RebootPending", L""},
                             {L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WindowsUpdate\\Auto Update\\RebootRequired", L""},
                             {L"SYSTEM\\CurrentControlSet\\Control\\Session Manager", L"PendingFileRenameOperations"}}) {
        HKEY key = nullptr; const LONG open = RegOpenKeyExW(HKEY_LOCAL_MACHINE, item.first, 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key);
        if (open == ERROR_ACCESS_DENIED) { known = false; continue; }
        if (open == ERROR_SUCCESS) {
            if (*item.second) { DWORD type = 0, bytes = 0; const LONG query = RegQueryValueExW(key, item.second, nullptr, &type, nullptr, &bytes); if (query == ERROR_SUCCESS && bytes) pending = true; else if (query != ERROR_FILE_NOT_FOUND) known = false; }
            else pending = true;
            RegCloseKey(key);
        } else if (open != ERROR_FILE_NOT_FOUND && open != ERROR_PATH_NOT_FOUND) known = false;
    }
    report.restartPending = {known, pending};
    return report;
}

inline std::wstring SecurityCheckText(SecurityCheck check, bool arabic) {
    if (!check.known) return arabic ? L"غير معروفة" : L"Unknown";
    return check.enabled ? (arabic ? L"مفعّل" : L"Enabled") : (arabic ? L"متوقف" : L"Disabled");
}
inline std::wstring SecurityPostureText(const SecurityPosture& report, bool arabic) {
    std::wstring out = arabic ? L"فحص أمان للقراءة فقط:\r\n" : L"Read-only security status:\r\n";
    out += (arabic ? L"خدمة Microsoft Defender: " : L"Microsoft Defender service: ") + report.defenderService + L"\r\n";
    out += (arabic ? L"الحماية اللحظية: " : L"Real-time protection setting: ") + SecurityCheckText(report.defenderRealtime, arabic) + L"\r\n";
    for (const auto& profile : report.firewall)
        out += (arabic ? L"جدار الحماية " : L"Firewall ") + profile.first + L": " + SecurityCheckText(profile.second, arabic) + L"\r\n";
    out += L"UAC: " + SecurityCheckText(report.uac, arabic);
    if (!report.uacPromptBehavior.empty()) out += (arabic ? L"؛ سلوك مطالبة المدير: " : L"; administrator prompt behavior: ") + report.uacPromptBehavior;
    out += L"\r\n";
    out += (arabic ? L"Secure Boot: " : L"Secure Boot: ") + SecurityCheckText(report.secureBoot, arabic) + L"\r\n";
    out += (arabic ? L"إعادة تشغيل معلقة: " : L"Restart pending: ");
    out += !report.restartPending.known ? (arabic ? L"غير معروفة" : L"Unknown") : report.restartPending.enabled ? (arabic ? L"مطلوبة" : L"Pending") : (arabic ? L"غير مطلوبة حسب المؤشرات" : L"No pending indicator");
    out += L"\r\n";
    return out;
}

} // namespace ak
