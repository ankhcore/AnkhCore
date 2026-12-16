#pragma once
// F18: Section-scoped Settings Reset (pre-confirmation diff, isolates other sections, never resets personal data).
#include <string>
#include <vector>
#include "nav_model.h"
#include "settings.h"

namespace ak {

struct ResetDiffItem {
    std::wstring key;
    std::wstring labelEn;
    std::wstring labelAr;
    std::wstring currentVal;
    std::wstring defaultVal;
};

struct SectionResetSpec {
    std::wstring key;
    std::wstring labelEn;
    std::wstring labelAr;
    char type; // 'b', 'i', 's'
    std::wstring defVal;
};

inline bool IsPersonalProtectedKey(const std::wstring& key) {
    return key == L"palette.pins" ||
           key.rfind(L"anubis.history", 0) == 0 ||
           key.rfind(L"anubis.notes", 0) == 0 ||
           key.rfind(L"anubis.mem", 0) == 0 ||
           key.rfind(L"clipboard.", 0) == 0 ||
           key.rfind(L"backup.", 0) == 0 ||
           key.rfind(L"user.", 0) == 0;
}

inline std::vector<SectionResetSpec> SectionResetSpecs(SettingsTopic topic, bool isBetaBuild = false) {
    switch (topic) {
        case SettingsTopic::Essentials:
            return {
                {L"ui.arabic", L"Interface language (Arabic)", L"لغة الواجهة (العربية)", 'b', L"false"},
                {L"labs.portableLooks", L"Experimental appearance presets", L"المظاهر التجريبية", 'b', L"true"},
                {L"dashboard.simple", L"Simple dashboard", L"اللوحة المبسطة", 'b', L"false"}
            };
        case SettingsTopic::Monitoring:
            return {
                {L"anubis.healthTime", L"Automatic health scan schedule", L"جدول الفحص التلقائي", 's', L"periodic"}
            };
        case SettingsTopic::Updates:
            return {
                {L"updates.betaFeed", L"Beta update channel", L"قناة التحديثات التجريبية", 'b', isBetaBuild ? L"true" : L"false"}
            };
        default:
            return {};
    }
}

inline std::vector<ResetDiffItem> BuildSectionResetPlan(SettingsTopic topic, Settings& cfg, bool isBetaBuild = false) {
    std::vector<ResetDiffItem> diffs;
    for (const auto& spec : SectionResetSpecs(topic, isBetaBuild)) {
        if (IsPersonalProtectedKey(spec.key)) continue;
        std::wstring cur;
        if (spec.type == 'b') cur = cfg.Bool(spec.key, spec.defVal == L"true") ? L"true" : L"false";
        else if (spec.type == 'i') cur = std::to_wstring(cfg.Int(spec.key, _wtoi(spec.defVal.c_str()), -999999, 999999));
        else cur = cfg.Str(spec.key, spec.defVal);

        if (cur != spec.defVal) {
            diffs.push_back({spec.key, spec.labelEn, spec.labelAr, cur, spec.defVal});
        }
    }
    return diffs;
}

inline std::wstring FormatSectionResetPreview(const std::vector<ResetDiffItem>& diffs, bool arabic) {
    if (diffs.empty()) {
        return arabic ? L"كل إعدادات هذا القسم على الوضع الافتراضي بالفعل."
                      : L"All settings in this section are already at their defaults.";
    }
    std::wstring msg = arabic
        ? L"سيتم إرجاع القيم التالية فقط إلى الوضع الافتراضي (لن تتأثر الأقسام الأخرى أو بياناتك الشخصية مثل المفضلة وذاكرة أنوبيس):\n\n"
        : L"Only the following settings will revert to defaults (other sections and personal data like Favorites and Anubis notes stay untouched):\n\n";
    for (const auto& d : diffs) {
        msg += L"\x2022 " + (arabic ? d.labelAr : d.labelEn) + L": " + d.currentVal + L" \u2192 " + d.defaultVal + L"\n";
    }
    return msg;
}

struct ResetCfgEntry {
    std::wstring key;
    char type = 's';
    std::wstring value;
    bool absent = false;
};

inline bool ApplySectionReset(SettingsTopic topic, Settings& cfg, bool isBetaBuild = false) {
    std::vector<ResetCfgEntry> entries;
    for (const auto& spec : SectionResetSpecs(topic, isBetaBuild)) {
        if (IsPersonalProtectedKey(spec.key)) continue;
        entries.push_back({spec.key, spec.type, spec.defVal, false});
    }
    if (entries.empty()) return true;
    return cfg.RestoreEntries(entries);
}

}  // namespace ak
