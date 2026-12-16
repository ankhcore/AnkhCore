#pragma once
// F19: Verified Restart Indicator (distinguishes App, Explorer, and Windows restarts with evidence/reason;
// never requests a restart without operation-result evidence, and never auto-restarts).
#include <string>

namespace ak {

enum class RestartKind {
    None = 0,
    App = 1,
    Explorer = 2,
    Windows = 3
};

struct RestartRequirement {
    RestartKind kind = RestartKind::None;
    std::wstring reasonEn;
    std::wstring reasonAr;
    std::wstring source;
    bool verified = false;

    bool Needed() const { return verified && kind != RestartKind::None; }
};

struct RestartSignals {
    bool updateChannelChanged = false;
    bool gpuPreferenceChanged = false;
    bool explorerRestartSuggested = false;
    bool explorerOpSucceeded = false;
    bool windowsRestartSuggested = false;
    bool windowsOpSucceeded = false;
    std::wstring windowsReasonEn;
    std::wstring windowsReasonAr;
    std::wstring explorerReasonEn;
    std::wstring explorerReasonAr;
};

// Computes the highest-priority verified restart requirement from actual operation results.
// Priority: Windows > Explorer > App > None.
inline RestartRequirement ComputeRestartRequirement(const RestartSignals& sig) {
    if (sig.windowsRestartSuggested && sig.windowsOpSucceeded) {
        return {
            RestartKind::Windows,
            sig.windowsReasonEn.empty() ? L"System files or session hooks changed and require a Windows restart to take effect." : sig.windowsReasonEn,
            sig.windowsReasonAr.empty() ? L"تم تعديل ملفات النظام أو خطافات الجلسة وتتطلب إعادة تشغيل ويندوز لتفعيلها." : sig.windowsReasonAr,
            L"system_op",
            true
        };
    }
    if (sig.explorerRestartSuggested && sig.explorerOpSucceeded) {
        return {
            RestartKind::Explorer,
            sig.explorerReasonEn.empty() ? L"Shell-facing changes were applied; restart Windows Explorer to refresh the desktop and taskbar." : sig.explorerReasonEn,
            sig.explorerReasonAr.empty() ? L"تم تطبيق تغييرات على واجهة النظام؛ أعد تشغيل مستكشف ويندوز لتحديث شريط المهام وسطح المكتب." : sig.explorerReasonAr,
            L"shell_op",
            true
        };
    }
    if (sig.updateChannelChanged) {
        return {
            RestartKind::App,
            L"Update channel preference changed; restart AnkhCore to apply the new feed.",
            L"تم تغيير قناة التحديثات؛ أعد تشغيل عنخ كور لتطبيق القناة الجديدة.",
            L"updates.betaFeed",
            true
        };
    }
    if (sig.gpuPreferenceChanged) {
        return {
            RestartKind::App,
            L"Graphics adapter preference changed; restart AnkhCore to recreate the rendering surface.",
            L"تم تغيير تفضيل بطاقة الرسوميات؛ أعد تشغيل عنخ كور لإعادة إنشاء سطح العرض.",
            L"appearance.gpuHigh",
            true
        };
    }
    return {};
}

inline std::wstring RestartKindLabel(RestartKind k, bool arabic) {
    switch (k) {
        case RestartKind::App:      return arabic ? L"إعادة تشغيل عنخ كور" : L"Restart AnkhCore";
        case RestartKind::Explorer: return arabic ? L"إعادة تشغيل مستكشف ويندوز" : L"Restart Explorer";
        case RestartKind::Windows:  return arabic ? L"إعادة تشغيل ويندوز" : L"Restart Windows";
        default:                    return L"";
    }
}

}  // namespace ak
