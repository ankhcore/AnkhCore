#pragma once
#include "eng_system_snapshot.h"
#include "eng_health_trends.h"

namespace ak {
struct PredictiveTrend { std::wstring kind, subject, evidence; unsigned confidence = 0; };
struct PredictiveTrendReport { std::vector<PredictiveTrend> findings; std::wstring summary; };

// Uses only supplied saved snapshots. Repeated observations are evidence, not a claim of imminent failure.
inline PredictiveTrendReport AnalyzeSavedTrends(const std::vector<SystemSnapshot>& snapshots,
                                                const std::vector<HealthSnapshot>& health) {
    PredictiveTrendReport r;
    if (snapshots.size() >= 3) {
        std::map<std::wstring, unsigned> stopped, observed;
        std::map<std::wstring, std::vector<uint64_t>> memory;
        for (const auto& s : snapshots) {
            for (const auto& x : s.startupAndServices) if (x.source == L"Service") {
                ++observed[x.name]; if (x.currentState == L"Stopped") ++stopped[x.name];
            }
            std::set<std::wstring> seen;
            for (const auto& p : s.topProcesses) if (seen.insert(Lower(p.name)).second) memory[Lower(p.name)].push_back(p.workingSet);
        }
        for (const auto& x : stopped) if (x.second >= 2) {
            const unsigned n = observed[x.first];
            r.findings.push_back({L"service_stops", x.first, std::to_wstring(x.second) + L" stopped observations across " + std::to_wstring(snapshots.size()) + L" saved snapshots", n ? (100 * x.second / n) : 0});
        }
        for (const auto& x : memory) if (x.second.size() >= 3 && x.second[0] > 0 && x.second[1] >= x.second[0] * 11 / 10 && x.second[2] >= x.second[1] * 11 / 10)
            r.findings.push_back({L"memory_rising", x.first, L"working set (MiB): " + std::to_wstring(x.second[0] >> 20) + L" → " + std::to_wstring(x.second[1] >> 20) + L" → " + std::to_wstring(x.second[2] >> 20), 75});
    }
    const auto h = AnalyzeHealthTrends(health);
    if (h.risingCpuTemp) r.findings.push_back({L"cpu_temperature_rising", L"CPU", L"peak temperature rose over three saved daily readings", 70});
    if (h.hotDisk) r.findings.push_back({L"disk_temperature", L"Disk", L"latest saved disk temperature: " + std::to_wstring(health.back().diskTempC) + L" C", 70});
    if (h.lowBatteryHealth) r.findings.push_back({L"battery_health", L"Battery", L"latest saved health: " + std::to_wstring(health.back().batteryHealthPct) + L"%", 80});
    r.summary = r.findings.empty() ? L"No repeated warning pattern in the saved snapshots; data may be insufficient." : L"Repeated observations found in saved snapshots; review the evidence. This does not predict hardware failure.";
    return r;
}
inline std::wstring PredictiveTrendReportText(const PredictiveTrendReport& r) {
    std::wstring out = r.summary + L"\r\n";
    for (const auto& f : r.findings) out += f.kind + L" — " + f.subject + L" — " + f.evidence + L" — confidence " + std::to_wstring(f.confidence) + L"%\r\n";
    return out;
}
}
