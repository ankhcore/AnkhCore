// eng_advisor.h - Omega 5: PC performance profile classifier + visual-effects advisor + honest before/after measurement.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace ak {

enum class PcPerfTier { Budget = 0, Balanced = 1, Workstation = 2, GamingEnthusiast = 3 };

struct PcSpecs {
    int cpuCores = 4;
    int ramGb = 8;
    int vramMb = 2048;
    bool hasSsd = true;
};

struct PcProfileAdvice {
    PcPerfTier tier = PcPerfTier::Balanced;
    std::wstring tierName;
    std::wstring summaryAr;
    std::wstring recommendedMotion;   // "full", "reduced", "off"
    bool recommendBlur = true;
    bool recommendHeavyMods = true;
};

inline PcProfileAdvice ClassifyPcProfile(const PcSpecs& s) {
    int score = 0;
    if (s.cpuCores >= 12) score += 3;
    else if (s.cpuCores >= 8) score += 2;
    else if (s.cpuCores >= 6) score += 1;

    if (s.ramGb >= 32) score += 3;
    else if (s.ramGb >= 16) score += 2;
    else if (s.ramGb >= 8) score += 1;

    if (s.vramMb >= 8192) score += 3;
    else if (s.vramMb >= 4096) score += 2;
    else if (s.vramMb >= 2048) score += 1;

    if (!s.hasSsd) score = std::max(0, score - 2);

    if (score >= 8) {
        return {PcPerfTier::GamingEnthusiast, L"High-End / Gaming",
                L"جهازك إمكانياته عالية؛ تقدر تشغل كل تأثيرات الأنيميشن والزجاج والـ 3D بسلاسة.",
                L"full", true, true};
    }
    if (score >= 5) {
        return {PcPerfTier::Workstation, L"Performance / Workstation",
                L"أداء ممتاز للمونتاج والبرمجة؛ كل الميزات مناسبة مع الحفاظ على استهلاك متوازن.",
                L"full", true, true};
    }
    if (score >= 3) {
        return {PcPerfTier::Balanced, L"Balanced",
                L"جهازك متوازن؛ يُنصح بتقليل التأثيرات الثقيلة أثناء الألعاب أو المهام الثقيلة.",
                L"reduced", true, false};
    }
    return {PcPerfTier::Budget, L"Efficiency / Light",
            L"لأفضل استجابة على جهازك، يُفضل وضع الحركة الخفيف أو إيقاف الشفافية الثقيلة.",
            L"off", false, false};
}

struct PerfSample {
    double cpuPct = -1.0;
    double gpuPct = -1.0;
    double ramMb = -1.0;
};

enum class PerfCompareKind { Unknown = 0, Estimate = 1 };

struct PerfCompareResult {
    PerfCompareKind kind = PerfCompareKind::Unknown;
    double cpuDeltaPct = 0.0;
    double gpuDeltaPct = 0.0;
    double ramDeltaMb = 0.0;
    std::wstring label;
};

// Honest before/after comparison: never invents precision. Marks "unknown" if samples are missing or noisy.
inline PerfCompareResult ComparePerfWindows(const std::vector<PerfSample>& before, const std::vector<PerfSample>& after) {
    PerfCompareResult r{};
    if (before.size() < 3 || after.size() < 3) {
        r.kind = PerfCompareKind::Unknown;
        r.label = L"unknown (not enough samples)";
        return r;
    }
    auto avg = [](const std::vector<PerfSample>& v, double PerfSample::*field, bool& valid, double& spread) {
        double sum = 0, mn = 1e9, mx = -1e9;
        int n = 0;
        for (const auto& s : v) {
            const double val = s.*field;
            if (val < 0.0) continue;
            sum += val;
            mn = std::min(mn, val);
            mx = std::max(mx, val);
            ++n;
        }
        valid = (n >= 3);
        spread = valid ? (mx - mn) : 0.0;
        return valid ? (sum / n) : 0.0;
    };
    bool okB = false, okA = false;
    double spB = 0, spA = 0;
    const double cpuB = avg(before, &PerfSample::cpuPct, okB, spB);
    const double cpuA = avg(after, &PerfSample::cpuPct, okA, spA);
    if (!okB || !okA || spB > 35.0 || spA > 35.0) {
        r.kind = PerfCompareKind::Unknown;
        r.label = L"unknown (system load too noisy)";
        return r;
    }
    bool gOkB = false, gOkA = false, rOkB = false, rOkA = false;
    double gSp = 0, rSp = 0;
    const double gpuB = avg(before, &PerfSample::gpuPct, gOkB, gSp);
    const double gpuA = avg(after, &PerfSample::gpuPct, gOkA, gSp);
    const double ramB = avg(before, &PerfSample::ramMb, rOkB, rSp);
    const double ramA = avg(after, &PerfSample::ramMb, rOkA, rSp);

    r.kind = PerfCompareKind::Estimate;
    r.cpuDeltaPct = cpuA - cpuB;
    r.gpuDeltaPct = (gOkB && gOkA) ? (gpuA - gpuB) : 0.0;
    r.ramDeltaMb = (rOkB && rOkA) ? (ramA - ramB) : 0.0;
    r.label = L"estimate";
    return r;
}

}  // namespace ak
