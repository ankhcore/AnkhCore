#pragma once
#include "base.h"
#include <algorithm>
#include <string>
#include <vector>

namespace ak {
struct StartupReadItem {
    std::wstring name, source, mode;
    int measuredBootMs = -1; // populated only when Diagnostics-Performance event 101 has a matching entry
    std::wstring currentState; // services only; an observed state, not a start configuration
};

inline const wchar_t* StartupImpactLabel(int ms, bool ar) {
    if (ms < 0) return ar ? L"غير مقاس" : L"not measured";
    if (ms >= 2000) return ar ? L"مرتفع" : L"high";
    if (ms >= 500) return ar ? L"متوسط" : L"medium";
    return ar ? L"منخفض" : L"low";
}

// Pure renderer: measuredBootMs must come from actual boot-performance events;
// an absent event is reported as unknown rather than estimated.
inline std::wstring StartupReadReport(const std::vector<StartupReadItem>& items, bool ar) {
    if (items.empty()) return ar ? L"لم تُعثر على عناصر بدء تشغيل أو خدمات قابلة للقراءة." : L"No readable startup items or services were found.";
    std::wstring out = ar ? L"العناصر والخدمات التي تبدأ مع Windows:\r\n" : L"Windows startup items and services:\r\n";
    for (const auto& item : items) {
        out += item.name + L" — " + item.source + L" — " + item.mode + L" — ";
        if (!item.currentState.empty()) out += (ar ? L"الحالة: " : L"state: ") + item.currentState + L" — ";
        out += ar ? L"تأثير الإقلاع: " : L"Boot impact: ";
        out += StartupImpactLabel(item.measuredBootMs, ar);
        if (item.measuredBootMs >= 0) out += L" (" + std::to_wstring(item.measuredBootMs) + L" ms)";
        out += L"\r\n";
    }
    return out;
}

inline std::wstring StartupReadXmlValue(const std::wstring& xml, const wchar_t* key) {
    const size_t p = xml.find(key);
    if (p == std::wstring::npos) return {};
    const size_t a = xml.find(L'>', p), b = xml.find(L'<', a == std::wstring::npos ? p : a + 1);
    return a == std::wstring::npos || b == std::wstring::npos ? std::wstring() : xml.substr(a + 1, b - a - 1);
}

inline void StartupReadAttachImpact(std::vector<StartupReadItem>& items,
                                    const std::vector<std::pair<std::wstring, int>>& measured) {
    for (auto& item : items) for (const auto& m : measured)
        if (!m.first.empty() && Lower(item.name) == Lower(m.first) && m.second >= 0) { item.measuredBootMs = m.second; break; }
}

inline std::vector<std::pair<std::wstring, int>> StartupReadBootMetricsLive() {
    std::wstring xml;
    const std::wstring query = L"qe Microsoft-Windows-Diagnostics-Performance/Operational /q:\"*[System[EventID=101]]\" /c:12 /rd:true /f:xml";
    const DWORD rc = RunCapture(SysDir() + L"\\wevtutil.exe", query, [&](const std::wstring& line) {
        if (xml.size() < 262144) xml += line;
    }, 5000, true);
    std::vector<std::pair<std::wstring, int>> out;
    if (rc != 0) return out;
    for (size_t at = 0; (at = xml.find(L"<Event", at)) != std::wstring::npos;) {
        const size_t end = xml.find(L"</Event>", at);
        if (end == std::wstring::npos) break;
        const std::wstring event = xml.substr(at, end - at);
        std::wstring name = StartupReadXmlValue(event, L"Name='Name'");
        if (name.empty()) name = StartupReadXmlValue(event, L"Name=\"Name\"");
        const std::wstring value = StartupReadXmlValue(event, L"TotalTime");
        wchar_t* tail = nullptr;
        const long ms = value.empty() ? -1 : wcstol(value.c_str(), &tail, 10);
        if (!name.empty() && tail && tail != value.c_str() && !*tail && ms >= 0 && ms <= 600000)
            out.emplace_back(std::move(name), static_cast<int>(ms));
        at = end + 8;
    }
    return out;
}

inline void StartupReadRunKey(HKEY root, const wchar_t* path, const wchar_t* source, std::vector<StartupReadItem>& out) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, path, 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS) return;
    for (DWORD i = 0;; ++i) {
        wchar_t name[512]{}; DWORD nameLen = static_cast<DWORD>(std::size(name));
        BYTE command[4096]{}; DWORD bytes = sizeof(command), type = 0;
        const LONG rc = RegEnumValueW(key, i, name, &nameLen, nullptr, &type, command, &bytes);
        if (rc == ERROR_NO_MORE_ITEMS) break;
        if (rc != ERROR_SUCCESS || !nameLen || (type != REG_SZ && type != REG_EXPAND_SZ)) continue;
        // Keep the command private: some startup commands contain user paths or arguments.
        out.push_back({name, source, L"Run key", -1});
    }
    RegCloseKey(key);
}

inline std::vector<StartupReadItem> StartupReadCollectLive() {
    std::vector<StartupReadItem> out;
    constexpr wchar_t run[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    StartupReadRunKey(HKEY_CURRENT_USER, run, L"Current user", out);
    StartupReadRunKey(HKEY_LOCAL_MACHINE, run, L"All users", out);

    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE | SC_MANAGER_CONNECT);
    if (!scm) { StartupReadAttachImpact(out, StartupReadBootMetricsLive()); return out; }
    DWORD needed = 0, count = 0, resume = 0;
    std::vector<BYTE> buf(64 * 1024);
    BOOL pageOk = FALSE;
    do {
        needed = count = 0;
        pageOk = EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                                       buf.data(), static_cast<DWORD>(buf.size()), &needed, &count, &resume, nullptr);
        const DWORD enumError = pageOk ? ERROR_SUCCESS : GetLastError();
        auto* rows = reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
        for (DWORD i = 0; i < count; ++i) {
            SC_HANDLE service = OpenServiceW(scm, rows[i].lpServiceName, SERVICE_QUERY_CONFIG);
            if (!service) continue;
            DWORD bytesNeeded = 0;
            std::vector<BYTE> configBuf(4096);
            auto* cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(configBuf.data());
            bool ok = QueryServiceConfigW(service, cfg, static_cast<DWORD>(configBuf.size()), &bytesNeeded) != FALSE;
            if (!ok && GetLastError() == ERROR_INSUFFICIENT_BUFFER && bytesNeeded) {
                configBuf.resize(bytesNeeded); cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(configBuf.data());
                ok = QueryServiceConfigW(service, cfg, static_cast<DWORD>(configBuf.size()), &bytesNeeded) != FALSE;
            }
            if (ok) {
                const DWORD start = cfg->dwStartType;
                const wchar_t* mode = start == SERVICE_AUTO_START ? L"Automatic" : start == SERVICE_BOOT_START ? L"Boot" :
                    start == SERVICE_SYSTEM_START ? L"System" : start == SERVICE_DISABLED ? L"Disabled" : start == SERVICE_DEMAND_START ? L"Manual" : L"Unknown";
                const DWORD state = rows[i].ServiceStatusProcess.dwCurrentState;
                const wchar_t* stateName = state == SERVICE_RUNNING ? L"Running" : state == SERVICE_STOPPED ? L"Stopped" :
                    state == SERVICE_PAUSED ? L"Paused" : state == SERVICE_START_PENDING ? L"Start pending" :
                    state == SERVICE_STOP_PENDING ? L"Stop pending" : state == SERVICE_CONTINUE_PENDING ? L"Continue pending" :
                    state == SERVICE_PAUSE_PENDING ? L"Pause pending" : L"Unknown";
                out.push_back({rows[i].lpDisplayName && *rows[i].lpDisplayName ? rows[i].lpDisplayName : rows[i].lpServiceName,
                               L"Service", mode, -1, stateName});
            }
            CloseServiceHandle(service);
        }
        if (!pageOk && enumError == ERROR_MORE_DATA && needed > buf.size()) buf.resize(needed);
        else if (!pageOk && enumError != ERROR_MORE_DATA) break;
    } while (!pageOk);
    CloseServiceHandle(scm);
    StartupReadAttachImpact(out, StartupReadBootMetricsLive());
    return out;
}
}
