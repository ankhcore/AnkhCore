// eng_net_inspector.h - 4.0: Port Hunter & Per-App Connection Map (TCP/UDP ports -> PID + process name).
#pragma once
#include "base.h"
#include <iphlpapi.h>
#include <psapi.h>
#include <sstream>
#include <string>
#include <vector>

namespace ak {

struct NetPortEntry {
    bool isTcp = true;
    uint16_t localPort = 0;
    uint16_t remotePort = 0;
    std::wstring remoteIp;
    std::wstring state;
    DWORD pid = 0;
    std::wstring procName;
};

inline std::wstring TcpStateName(DWORD st) {
    switch (st) {
        case MIB_TCP_STATE_LISTEN:     return L"LISTEN";
        case MIB_TCP_STATE_ESTAB:      return L"ESTABLISHED";
        case MIB_TCP_STATE_TIME_WAIT:  return L"TIME_WAIT";
        case MIB_TCP_STATE_CLOSE_WAIT: return L"CLOSE_WAIT";
        case MIB_TCP_STATE_SYN_SENT:   return L"SYN_SENT";
        default:                       return L"OTHER";
    }
}

inline std::wstring ProcNameForPid(DWORD pid) {
    if (pid == 0) return L"System Idle";
    if (pid == 4) return L"System";
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return L"PID " + std::to_wstring(pid);
    wchar_t buf[MAX_PATH]{};
    DWORD sz = MAX_PATH;
    std::wstring name;
    if (QueryFullProcessImageNameW(h, 0, buf, &sz)) name = NameOf(buf);
    else name = L"PID " + std::to_wstring(pid);
    CloseHandle(h);
    return name;
}

inline std::vector<NetPortEntry> EnumActiveTcpPorts(uint16_t filterPort = 0) {
    std::vector<NetPortEntry> out;
    HMODULE hIp = LoadLibraryW(L"iphlpapi.dll");
    if (!hIp) return out;
    using FnGetTcp = DWORD(WINAPI*)(PVOID, PDWORD, BOOL, ULONG, TCP_TABLE_CLASS, ULONG);
    auto fn = reinterpret_cast<FnGetTcp>(GetProcAddress(hIp, "GetExtendedTcpTable"));
    if (!fn) { FreeLibrary(hIp); return out; }

    DWORD sz = 0;
    fn(nullptr, &sz, TRUE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
    if (sz == 0) { FreeLibrary(hIp); return out; }
    std::vector<BYTE> buf(sz);
    if (fn(buf.data(), &sz, TRUE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) == NO_ERROR) {
        const auto* tbl = reinterpret_cast<const MIB_TCPTABLE_OWNER_PID*>(buf.data());
        for (DWORD i = 0; i < tbl->dwNumEntries; ++i) {
            const auto& row = tbl->table[i];
            const uint16_t lp = static_cast<uint16_t>(((row.dwLocalPort & 0xFF) << 8) | ((row.dwLocalPort >> 8) & 0xFF));
            if (filterPort != 0 && lp != filterPort) continue;
            const uint16_t rp = static_cast<uint16_t>(((row.dwRemotePort & 0xFF) << 8) | ((row.dwRemotePort >> 8) & 0xFF));
            const DWORD ra = row.dwRemoteAddr;
            wchar_t ip[32]{};
            std::swprintf(ip, 32, L"%u.%u.%u.%u", ra & 0xFF, (ra >> 8) & 0xFF, (ra >> 16) & 0xFF, (ra >> 24) & 0xFF);
            NetPortEntry e;
            e.isTcp = true;
            e.localPort = lp;
            e.remotePort = rp;
            e.remoteIp = ip;
            e.state = TcpStateName(row.dwState);
            e.pid = row.dwOwningPid;
            e.procName = ProcNameForPid(row.dwOwningPid);
            out.push_back(std::move(e));
        }
    }
    FreeLibrary(hIp);
    return out;
}

inline std::wstring FormatPortReport(uint16_t port, const std::vector<NetPortEntry>& entries) {
    if (entries.empty()) {
        return L"البورت " + std::to_wstring(port) + L" فاضي حالياً (مفيش أي عملية حاجزاه على TCP).";
    }
    std::wstring s = L"العمليات المرتبطة بالبورت " + std::to_wstring(port) + L":\n";
    const size_t limit = std::min<size_t>(entries.size(), 8);
    for (size_t i = 0; i < limit; ++i) {
        const auto& e = entries[i];
        s += L"• " + e.procName + L" (PID " + std::to_wstring(e.pid) + L") — " + e.state;
        if (e.state != L"LISTEN" && e.remotePort > 0) s += L" -> " + e.remoteIp + L":" + std::to_wstring(e.remotePort);
        s += L"\n";
    }
    return s;
}

// Extracts a port number from queries like "مين حاجز بورت 8080؟" or "port 3000"
inline uint16_t ExtractPortFromQuery(const std::wstring& q) {
    const std::wstring lo = Lower(q);
    if (lo.find(L"port") == std::wstring::npos && lo.find(L"بورت") == std::wstring::npos && lo.find(L"منفذ") == std::wstring::npos) return 0;
    for (size_t i = 0; i < lo.size(); ++i) {
        if (lo[i] >= L'0' && lo[i] <= L'9') {
            int val = 0;
            while (i < lo.size() && lo[i] >= L'0' && lo[i] <= L'9') {
                val = val * 10 + (lo[i] - L'0');
                ++i;
            }
            if (val > 0 && val <= 65535) return static_cast<uint16_t>(val);
        }
    }
    return 0;
}

}  // namespace ak
