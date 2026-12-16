// eng_health_trends.h - 4.0: Predictive Health & multi-day hardware trend tracking (CPU/GPU temp, SSD wear, battery).
#pragma once
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace ak {

struct HealthSnapshot {
    std::wstring day;           // YYYY-MM-DD
    int cpuPeakC = -1;
    int gpuPeakC = -1;
    int diskTempC = -1;
    int batteryHealthPct = -1;
};

struct HealthTrendReport {
    bool risingCpuTemp = false;
    bool lowBatteryHealth = false;
    bool hotDisk = false;
    std::wstring summaryAr;
};

inline std::wstring SerializeHealthTrends(const std::vector<HealthSnapshot>& v) {
    std::wstring out;
    for (const auto& s : v) {
        out += s.day + L"\t" + std::to_wstring(s.cpuPeakC) + L"\t" + std::to_wstring(s.gpuPeakC) +
               L"\t" + std::to_wstring(s.diskTempC) + L"\t" + std::to_wstring(s.batteryHealthPct) + L"\n";
    }
    return out;
}

inline std::vector<HealthSnapshot> ParseHealthTrends(const std::wstring& txt) {
    std::vector<HealthSnapshot> out;
    std::wistringstream ss(txt);
    std::wstring line;
    while (std::getline(ss, line)) {
        if (line.empty()) continue;
        std::vector<std::wstring> cols;
        size_t start = 0;
        while (start <= line.size()) {
            const size_t tab = line.find(L'\t', start);
            if (tab == std::wstring::npos) { cols.push_back(line.substr(start)); break; }
            cols.push_back(line.substr(start, tab - start));
            start = tab + 1;
        }
        if (cols.size() < 5 || cols[0].empty()) continue;
        out.push_back({cols[0], _wtoi(cols[1].c_str()), _wtoi(cols[2].c_str()), _wtoi(cols[3].c_str()), _wtoi(cols[4].c_str())});
    }
    return out;
}

inline HealthTrendReport AnalyzeHealthTrends(const std::vector<HealthSnapshot>& v) {
    HealthTrendReport r{};
    if (v.empty()) {
        r.summaryAr = L"لسه مفيش بيانات كافية على مدار الأيام لتحليل الاتجاهات التنبؤية.";
        return r;
    }
    const auto& latest = v.back();
    if (latest.batteryHealthPct >= 0 && latest.batteryHealthPct < 65) r.lowBatteryHealth = true;
    if (latest.diskTempC >= 55) r.hotDisk = true;
    if (v.size() >= 3) {
        const size_t n = v.size();
        if (v[n - 3].cpuPeakC > 0 && v[n - 2].cpuPeakC > v[n - 3].cpuPeakC && v[n - 1].cpuPeakC >= v[n - 2].cpuPeakC + 5) {
            r.risingCpuTemp = true;
        }
    }
    if (!r.risingCpuTemp && !r.lowBatteryHealth && !r.hotDisk) {
        r.summaryAr = L"الاتجاهات الصحية مستقرة خلال " + std::to_wstring(v.size()) + L" يوم/أيام مسجلة.";
    } else {
        if (r.risingCpuTemp) r.summaryAr += L"• ملاحظة تنبؤية: ذروة حرارة المعالج في تصاعد مستمر خلال آخر 3 أيام.\n";
        if (r.hotDisk) r.summaryAr += L"• حرارة القرص مرتفعة (" + std::to_wstring(latest.diskTempC) + L"°C).\n";
        if (r.lowBatteryHealth) r.summaryAr += L"• صحة البطارية انخفضت إلى " + std::to_wstring(latest.batteryHealthPct) + L"%.\n";
    }
    return r;
}

}  // namespace ak
