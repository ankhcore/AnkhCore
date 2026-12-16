// omega_live.h - Live state & bridges for Anubis Omega 3 (message variety + unified notify),
// Omega 4 (thermal engine), Omega 5 (PC performance advisor), and Omega 6 (preferences, feedback learning, self-meter).
#pragma once
#include <psapi.h>

ak::AnubisMsgEngine g_omegaMsg;
ak::UnifiedNotifyQueue g_omegaNotify;
ak::ThermalTracker g_cpuThermal, g_gpuThermal;
ak::FeedbackMemory g_feedback;
bool g_feedbackLoaded = false;

inline ak::OmegaPrefs OmegaReadPrefs() {
    ak::OmegaPrefs p;
    p.notifyPos = Cfg().Int(L"anubis.notifyPos", 0, 0, 1) == 0 ? ak::NotifyPos::TopCentre : ak::NotifyPos::BottomRight;
    const int h = Cfg().Int(L"anubis.humor", 2, 0, 2);
    p.humor = h == 0 ? ak::AnubisHumor::Serious : h == 2 ? ak::AnubisHumor::Witty : ak::AnubisHumor::Friendly;
    p.quietHoursEnabled = Cfg().Bool(L"anubis.quietEnabled", false);
    p.quietStartHour = Cfg().Int(L"anubis.quietStart", 23, 0, 23);
    p.quietEndHour = Cfg().Int(L"anubis.quietEnd", 8, 0, 23);
    return p;
}

inline bool OmegaIsQuietNow() {
    const ak::OmegaPrefs p = OmegaReadPrefs();
    if (!p.quietHoursEnabled) return false;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    return p.IsQuietAt(static_cast<int>(st.wHour));
}

inline std::wstring OmegaFeedbackPath() { return DataDir() + L"\\anubis_feedback.tsv"; }
inline void OmegaFeedbackLoad() {
    if (g_feedbackLoaded) return;
    g_feedbackLoaded = true;
    const std::string raw = ReadText(OmegaFeedbackPath());
    if (!raw.empty()) g_feedback.Parse(Utf8ToW(raw));
}
inline void OmegaFeedbackSave() {
    if (kTestBuild && !InTestArea(OmegaFeedbackPath())) return;
    const std::string s = WToUtf8(g_feedback.Serialize());
    WriteAtomic(OmegaFeedbackPath(), reinterpret_cast<const uint8_t*>(s.data()), s.size());
}
inline void OmegaRecordFeedback(const std::wstring& category, bool accepted) {
    OmegaFeedbackLoad();
    g_feedback.Record(category, accepted);
    OmegaFeedbackSave();
}

inline ak::SelfMeterReading OmegaReadSelfMeter() {
    ak::SelfMeterReading r{};
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        r.workingSetMb = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
        r.valid = true;
    }
    return r;
}

inline std::wstring OmegaPcAdvisorText() {
    ak::PcSpecs sp{};
    sp.cpuCores = static_cast<int>(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
    if (sp.cpuCores <= 0) sp.cpuCores = 4;
    MEMORYSTATUSEX ms{sizeof(ms)};
    if (GlobalMemoryStatusEx(&ms)) {
        sp.ramGb = static_cast<int>((ms.ullTotalPhys + (512ULL << 20)) >> 30);
    }
    sp.vramMb = (g_read.gpuVramUsed > 0 && g_read.gpuVramLoad > 1.0) ? static_cast<int>(g_read.gpuVramUsed * 100.0 / g_read.gpuVramLoad) : 4096;
    sp.hasSsd = true;
    const ak::PcProfileAdvice adv = ak::ClassifyPcProfile(sp);
    std::wstring out = L"تقييم جهازك: " + adv.tierName + L"\n";
    out += L"• المعالج: " + std::to_wstring(sp.cpuCores) + L" نواة منطقية | الرام: " + std::to_wstring(sp.ramGb) + L" GB\n";
    out += adv.summaryAr + L"\n";
    out += L"• استهلاك AnkhCore الحالي: " + ak::FormatSelfMeter(OmegaReadSelfMeter());
    return out;
}
