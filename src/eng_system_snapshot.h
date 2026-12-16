#pragma once
#include "eng_startup_read.h"
#include "eng_procintel.h"
#include <sstream>

namespace ak {

struct SystemSnapshotProcess {
    DWORD pid = 0;
    std::wstring name;
    uint64_t workingSet = 0;
    uint64_t startTime100ns = 0;
};

struct SystemSnapshot {
    std::vector<StartupReadItem> startupAndServices;
    std::vector<SystemSnapshotProcess> topProcesses;
    uint64_t capturedFileTime = 0;
};

struct SystemSnapshotEvent { std::wstring type, detail; };

inline SystemSnapshot SystemSnapshotBuild(const std::vector<StartupReadItem>& startup,
                                         const std::vector<ProcRaw>& processes, size_t topCount = 10) {
    SystemSnapshot snapshot;
    snapshot.startupAndServices = startup;
    for (const auto& p : processes) snapshot.topProcesses.push_back({p.pid, p.name, p.workingSet, p.startTime100ns});
    std::stable_sort(snapshot.topProcesses.begin(), snapshot.topProcesses.end(), [](const auto& a, const auto& b) {
        return a.workingSet > b.workingSet;
    });
    if (snapshot.topProcesses.size() > topCount) snapshot.topProcesses.resize(topCount);
    return snapshot;
}

// One on-demand read of startup entries, services, and process working sets. No writes or controls.
inline SystemSnapshot SystemSnapshotCollectLive(size_t topCount = 10) {
    auto snapshot = SystemSnapshotBuild(StartupReadCollectLive(), ProcCollectLive(), topCount);
    FILETIME now{}; GetSystemTimeAsFileTime(&now);
    snapshot.capturedFileTime = (static_cast<uint64_t>(now.dwHighDateTime) << 32) | now.dwLowDateTime;
    return snapshot;
}

inline std::wstring SystemSnapshotText(const SystemSnapshot& snapshot) {
    std::wstring out = L"Read-only system snapshot\r\n\r\n";
    out += L"Startup items and services:\r\n" + StartupReadReport(snapshot.startupAndServices, false);
    out += L"\r\nTop processes by working set:\r\n";
    if (snapshot.topProcesses.empty()) out += L"No readable processes.\r\n";
    for (const auto& p : snapshot.topProcesses) {
        out += p.name + L" (PID " + std::to_wstring(p.pid) + L") — " +
            std::to_wstring((p.workingSet + (1u << 19)) / (1u << 20)) + L" MiB\r\n";
    }
    return out;
}

inline std::wstring SystemSnapshotCompare(const SystemSnapshot& before, const SystemSnapshot& after) {
    std::wstring out = L"Snapshot comparison (read-only)\r\n";
    auto startupKey = [](const StartupReadItem& x) { return Lower(x.source + L"|" + x.name); };
    std::set<std::wstring> beforeStartup, afterStartup;
    std::map<std::wstring, const StartupReadItem*> beforeStartupRows;
    for (const auto& x : before.startupAndServices) { beforeStartup.insert(startupKey(x)); beforeStartupRows[startupKey(x)] = &x; }
    for (const auto& x : after.startupAndServices) afterStartup.insert(startupKey(x));
    for (const auto& x : after.startupAndServices) {
        const auto key = startupKey(x); const auto old = beforeStartupRows.find(key);
        if (old == beforeStartupRows.end()) out += L"Added startup/service: " + x.name + L" (" + x.source + L")\r\n";
        else if (old->second->mode != x.mode || old->second->measuredBootMs != x.measuredBootMs)
            out += L"Changed startup/service: " + x.name + L" (" + old->second->mode + L" → " + x.mode + L")\r\n";
    }
    for (const auto& x : before.startupAndServices) if (!afterStartup.count(startupKey(x)))
        out += L"Removed startup/service: " + x.name + L" (" + x.source + L")\r\n";

    auto processKey = [](const SystemSnapshotProcess& p) { return std::to_wstring(p.pid) + L"|" + std::to_wstring(p.startTime100ns); };
    std::map<std::wstring, const SystemSnapshotProcess*> beforeProcesses, afterProcesses;
    for (const auto& p : before.topProcesses) beforeProcesses[processKey(p)] = &p;
    for (const auto& p : after.topProcesses) afterProcesses[processKey(p)] = &p;
    for (const auto& p : after.topProcesses) {
        const auto key = processKey(p); const auto old = beforeProcesses.find(key);
        if (old == beforeProcesses.end()) out += L"Entered top processes: " + p.name + L" (PID " + std::to_wstring(p.pid) + L")\r\n";
        else if (old->second->workingSet != p.workingSet) {
            const auto a = old->second->workingSet, b = p.workingSet;
            out += L"Memory changed: " + p.name + L" (PID " + std::to_wstring(p.pid) + L") " +
                std::to_wstring(a >> 20) + L" → " + std::to_wstring(b >> 20) + L" MiB\r\n";
        }
    }
    for (const auto& p : before.topProcesses) if (!afterProcesses.count(processKey(p)))
        out += L"Left top processes: " + p.name + L" (PID " + std::to_wstring(p.pid) + L")\r\n";
    if (out == L"Snapshot comparison (read-only)\r\n") out += L"No differences in captured entries.\r\n";
    return out;
}

inline std::vector<SystemSnapshotEvent> SystemSnapshotEvents(const SystemSnapshot& before, const SystemSnapshot& after) {
    std::vector<SystemSnapshotEvent> events;
    auto key = [](const StartupReadItem& x) { return Lower(x.source + L"|" + x.name); };
    std::map<std::wstring, const StartupReadItem*> oldServices, newServices, oldStartup, newStartup;
    for (const auto& x : before.startupAndServices) (x.source == L"Service" ? oldServices : oldStartup)[key(x)] = &x;
    for (const auto& x : after.startupAndServices) (x.source == L"Service" ? newServices : newStartup)[key(x)] = &x;
    for (const auto& row : newServices) {
        const auto old = oldServices.find(row.first);
        if (old != oldServices.end() && old->second->currentState == L"Running" && row.second->currentState == L"Stopped")
            events.push_back({L"service_stopped", row.second->name + L" stopped"});
    }
    for (const auto& row : newStartup) if (!oldStartup.count(row.first))
        events.push_back({L"startup_added", row.second->name + L" was added to startup"});

    auto processKey = [](const SystemSnapshotProcess& p) { return std::to_wstring(p.pid) + L"|" + std::to_wstring(p.startTime100ns); };
    std::map<std::wstring, const SystemSnapshotProcess*> oldProcesses, newProcesses;
    for (const auto& p : before.topProcesses) oldProcesses[processKey(p)] = &p;
    for (const auto& p : after.topProcesses) newProcesses[processKey(p)] = &p;
    constexpr uint64_t kHighUse = 1ull << 30;
    for (const auto& row : newProcesses) {
        const auto old = oldProcesses.find(row.first);
        if (old != oldProcesses.end() && old->second->workingSet >= kHighUse && row.second->workingSet >= kHighUse)
            events.push_back({L"sustained_high_memory", row.second->name + L" (PID " + std::to_wstring(row.second->pid) + L") stayed above 1 GiB working set"});
    }
    return events;
}

inline std::wstring SystemSnapshotEventsText(const std::vector<SystemSnapshotEvent>& events) {
    if (events.empty()) return L"No system changes detected.";
    std::wstring out;
    for (const auto& e : events) out += e.type + L": " + e.detail + L"\r\n";
    return out;
}

namespace snapshotdetail {
inline std::string HexEncode(const std::wstring& value) {
    static constexpr char digits[] = "0123456789abcdef";
    const auto bytes = WToUtf8(value); std::string out; out.reserve(bytes.size() * 2);
    for (unsigned char c : bytes) { out.push_back(digits[c >> 4]); out.push_back(digits[c & 15]); }
    return out;
}
inline bool HexDecode(const std::string& value, std::wstring& out) {
    auto digit = [](char c) -> int { if (c >= '0' && c <= '9') return c - '0'; if (c >= 'a' && c <= 'f') return c - 'a' + 10; if (c >= 'A' && c <= 'F') return c - 'A' + 10; return -1; };
    if (value.size() % 2) return false;
    std::string bytes; bytes.reserve(value.size() / 2);
    for (size_t i = 0; i < value.size(); i += 2) { const int a = digit(value[i]), b = digit(value[i + 1]); if (a < 0 || b < 0) return false; bytes.push_back(static_cast<char>((a << 4) | b)); }
    out = Utf8ToW(bytes); return true;
}
inline std::vector<std::string> Split(const std::string& line) {
    std::vector<std::string> fields; size_t at = 0;
    for (;;) { const size_t end = line.find('\t', at); fields.push_back(line.substr(at, end == std::string::npos ? end : end - at)); if (end == std::string::npos) break; at = end + 1; }
    return fields;
}
inline bool Number(const std::string& s, uint64_t& value) { if (s.empty()) return false; char* end = nullptr; const auto n = _strtoui64(s.c_str(), &end, 10); if (!end || *end) return false; value = n; return true; }
}

inline std::string SystemSnapshotSerialize(const SystemSnapshot& snapshot) {
    std::string out = "R3SNAP\t1\t" + std::to_string(snapshot.capturedFileTime) + "\n";
    for (const auto& x : snapshot.startupAndServices)
        out += "S\t" + snapshotdetail::HexEncode(x.name) + "\t" + snapshotdetail::HexEncode(x.source) + "\t" +
            snapshotdetail::HexEncode(x.mode) + "\t" + std::to_string(x.measuredBootMs) + "\t" + snapshotdetail::HexEncode(x.currentState) + "\n";
    for (const auto& p : snapshot.topProcesses)
        out += "P\t" + std::to_string(p.pid) + "\t" + std::to_string(p.startTime100ns) + "\t" +
            std::to_string(p.workingSet) + "\t" + snapshotdetail::HexEncode(p.name) + "\n";
    return out;
}

inline bool SystemSnapshotDeserialize(const std::string& data, SystemSnapshot& snapshot) {
    if (data.size() > (256u << 10)) return false;
    SystemSnapshot parsed; bool header = false;
    for (size_t at = 0; at < data.size();) {
        size_t end = data.find('\n', at); if (end == std::string::npos) end = data.size();
        auto f = snapshotdetail::Split(data.substr(at, end - at)); at = end + 1;
        if (!header) { if (f.size() != 3 || f[0] != "R3SNAP" || f[1] != "1" || !snapshotdetail::Number(f[2], parsed.capturedFileTime)) return false; header = true; continue; }
        if (f[0] == "S" && f.size() == 6) {
            StartupReadItem x; uint64_t ms = 0;
            if (!snapshotdetail::HexDecode(f[1], x.name) || !snapshotdetail::HexDecode(f[2], x.source) || !snapshotdetail::HexDecode(f[3], x.mode) ||
                !snapshotdetail::Number(f[4], ms) || !snapshotdetail::HexDecode(f[5], x.currentState)) return false;
            x.measuredBootMs = static_cast<int64_t>(ms); parsed.startupAndServices.push_back(std::move(x));
        } else if (f[0] == "P" && f.size() == 5) {
            uint64_t pid = 0, start = 0, memory = 0; std::wstring name;
            if (!snapshotdetail::Number(f[1], pid) || pid > MAXDWORD || !snapshotdetail::Number(f[2], start) || !snapshotdetail::Number(f[3], memory) || !snapshotdetail::HexDecode(f[4], name)) return false;
            parsed.topProcesses.push_back({static_cast<DWORD>(pid), std::move(name), memory, start});
        } else return false;
    }
    if (!header) return false;
    snapshot = std::move(parsed); return true;
}

inline std::wstring SystemSnapshotPath() { return DataDir() + L"\\Anubis\\system-snapshot.tsv"; }
inline bool SystemSnapshotReadPrevious(SystemSnapshot& snapshot) {
    std::vector<uint8_t> bytes;
    if (!ReadAll(SystemSnapshotPath(), bytes) || bytes.size() > (256u << 10)) return false;
    return SystemSnapshotDeserialize(std::string(bytes.begin(), bytes.end()), snapshot);
}

struct SystemSnapshotCaptureResult { bool captured = false; std::vector<SystemSnapshotEvent> events; };
// Captures at most once every 15 minutes by default. The only write is a compact atomic file in AnkhCore's data folder.
inline SystemSnapshotCaptureResult SystemSnapshotCaptureIfDue(uint64_t intervalMs = 15u * 60u * 1000u) {
    SystemSnapshot previous;
    const bool hasPrevious = SystemSnapshotReadPrevious(previous);
    FILETIME now{}; GetSystemTimeAsFileTime(&now);
    const uint64_t nowFt = (static_cast<uint64_t>(now.dwHighDateTime) << 32) | now.dwLowDateTime;
    constexpr uint64_t kTicksPerMs = 10000;
    if (hasPrevious && nowFt >= previous.capturedFileTime && nowFt - previous.capturedFileTime < intervalMs * kTicksPerMs) return {};
    auto current = SystemSnapshotCollectLive();
    SystemSnapshotCaptureResult result; result.captured = true;
    if (hasPrevious) result.events = SystemSnapshotEvents(previous, current);
    const auto bytes = SystemSnapshotSerialize(current);
    EnsureDir(DataDir() + L"\\Anubis");
    if (!WriteAtomic(SystemSnapshotPath(), reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size())) result.captured = false;
    if (result.captured) {
        const auto eventText = WToUtf8(SystemSnapshotEventsText(result.events));
        WriteAtomic(DataDir() + L"\\Anubis\\system-snapshot-events.txt",
                    reinterpret_cast<const uint8_t*>(eventText.data()), eventText.size());
    }
    return result;
}

} // namespace ak
