// settings_2_model.h - Unified Master-Detail Settings 2.0 model (Simple vs Advanced + Live Search).
// Keeps 100% backward compatibility with existing SettingsTopic & settings.json keys.
#pragma once
#include "eng_anubis_skills.h"
#include "nav_model.h"
#include <string>
#include <vector>

namespace ak {

enum class Settings2Complexity {
    Simple = 0,    // Default: Language, Appearance, Performance Tier, Anubis Voice, Updates
    Advanced = 1   // Full controls: Sampling intervals, Engine options, Error log, Support bundle, Backups
};

struct Settings2Entry {
    std::wstring id;
    SettingsTopic topic;
    Settings2Complexity minLevel = Settings2Complexity::Simple;
    std::wstring titleEn;
    std::wstring titleAr;
    std::wstring descEn;
    std::wstring descAr;
    std::wstring keywords;   // bilingual search keywords
    int targetPage = -1;     // optional legacy page id for in-frame embedding
    std::wstring anchorId;
};

inline const std::vector<Settings2Entry>& GetSettings2Catalog() {
    static const std::vector<Settings2Entry> kEntries = {
        {L"ess.lang", SettingsTopic::Essentials, Settings2Complexity::Simple,
         L"Language", L"لغة البرنامج",
         L"Switch between Arabic and English interface.", L"التبديل بين الواجهة العربية والإنجليزية.",
         L"language arabic english عربي انجليزي لغه", -1, L"ess.lang"},

        {L"ess.appearance", SettingsTopic::Essentials, Settings2Complexity::Simple,
         L"Appearance & Material", L"المظهر والزجاج",
         L"Window material, blur, glow, motion and color profile.", L"خامة النوافذ، الضبابية، التوهج، الحركة وملف الألوان.",
         L"appearance material glass acrylic blur glow theme مظهر زجاج شفافيه ثيم", PAppMaterial, L""},

        {L"ess.perftier", SettingsTopic::Essentials, Settings2Complexity::Simple,
         L"Performance Tier", L"وضع الأداء",
         L"Switch between Full, Balanced, Light and Gaming modes.", L"التبديل بين الوضع الكامل والمتوازن والخفيف والألعاب.",
         L"performance gaming tier fast وضع الاداء العاب سريع", -1, L"ess.perftier"},

        {L"ess.startup", SettingsTopic::Essentials, Settings2Complexity::Simple,
         L"Startup & Tray", L"بدء التشغيل",
         L"Start with Windows and minimize to system tray.", L"التشغيل مع ويندوز والتصغير بجانب الساعة.",
         L"startup tray boot windows تشغيل مع ويندوز", PStartup, L""},

        {L"ess.hotkeys", SettingsTopic::Essentials, Settings2Complexity::Advanced,
         L"Global Hotkeys & Orbit", L"الاختصارات السريعة",
         L"Customize global keyboard shortcuts and Quick Orbit.", L"تخصيص اختصارات الكيبورد و Quick Orbit.",
         L"hotkey shortcut keyboard orbit اختصار كيبورد", PQuickOrbit, L""},

        {L"ess.dashmode", SettingsTopic::Essentials, Settings2Complexity::Simple,
         L"Dashboard Layout", L"تخطيط الرئيسية",
         L"Simple, Full, or Modular Dashboard mode.", L"اختيار الوضع البسيط أو الكامل أو المعياري للرئيسية.",
         L"dashboard modular layout رئيسيه تخطيط", -1, L"ess.dashmode"},

        {L"anubis.voice", SettingsTopic::Anubis, Settings2Complexity::Simple,
         L"Anubis Voice & Replies", L"صوت وردود أنوبيس",
         L"Voice mode (Always, Quick-Summon, Silent) and AI provider.", L"وضع الصوت ومزود الذكاء الاصطناعي لأنوبيس.",
         L"anubis voice tts speech gemini انوبيس صوت رد", -1, L"anubis.voice"},

        {L"anubis.behavior", SettingsTopic::Anubis, Settings2Complexity::Advanced,
         L"Anubis Memory & Alerts", L"ذاكرة وتنبيهات أنوبيس",
         L"Manage proactive alerts, memory and behavior rules.", L"إدارة التنبيهات التلقائية وذاكرة أنوبيس وسلوكه.",
         L"anubis memory alerts proactive ذاكره تنبيهات", -1, L"anubis.behavior"},

        {L"mon.desktop", SettingsTopic::Monitoring, Settings2Complexity::Simple,
         L"Desktop Monitors & Sidebar", L"مراقب سطح المكتب",
         L"Configure desktop sidebar and mini resource monitor.", L"ضبط الشريط الجانبي ومراقب الموارد المصغر.",
         L"monitor sidebar cpu gpu ram مراقب شريط جانبي", PDesktop, L""},

        {L"mon.sampling", SettingsTopic::Monitoring, Settings2Complexity::Advanced,
         L"Sampling & Thresholds", L"فترات الفحص والتنبيه",
         L"Sampling interval, history size and alert thresholds.", L"تحديد فترات القياس وحدود التنبيهات.",
         L"sampling interval threshold health فحص قياس", PMonPrefs, L""},

        {L"upd.ankhcore", SettingsTopic::Updates, Settings2Complexity::Simple,
         L"AnkhCore Updates", L"تحديثات عنخ كور",
         L"Check for new AnkhCore versions and release channel.", L"فحص التحديثات الجديدة واختيار قناة البيتا أو المستقرة.",
         L"update beta stable version تحديث اصدار بيتا", PAbout, L""},

        {L"upd.apps", SettingsTopic::Updates, Settings2Complexity::Advanced,
         L"Installed App Updates", L"تحديثات البرامج",
         L"Check for updates to installed applications.", L"فحص تحديثات البرامج المثبتة على الجهاز.",
         L"apps winget uniget تحديث برامج", PAppsUpdates, L""},

        {L"sup.backup", SettingsTopic::Support, Settings2Complexity::Advanced,
         L"Backup & Recovery", L"النسخ الاحتياطي والاستعادة",
         L"Create restore points and manage configuration backups.", L"إنشاء نقاط استعادة وإدارة النسخ الاحتياطي.",
         L"backup restore recovery نسخ احتياطي استعاده", PBackup, L""},

        {L"sup.logs", SettingsTopic::Support, Settings2Complexity::Advanced,
         L"Activity, Errors & Support", L"السجلات والدعم الفني",
         L"View error logs and export troubleshooting bundle.", L"مراجعة سجل الأخطاء وتصدير حزمة الدعم.",
         L"log error support bundle سجل اخطاء دعم", PErrLog, L""},
    };
    return kEntries;
}

inline std::vector<Settings2Entry> SearchSettings2(
    const std::wstring& rawQuery,
    Settings2Complexity complexity,
    int topicFilter = -1)
{
    const std::wstring q = AnubisNorm(rawQuery);
    std::vector<Settings2Entry> out;
    for (const auto& e : GetSettings2Catalog()) {
        if (q.empty() && complexity == Settings2Complexity::Simple && e.minLevel == Settings2Complexity::Advanced) {
            continue;  // In Simple mode without search, keep only essential customer options
        }
        if (topicFilter >= 0 && static_cast<int>(e.topic) != topicFilter && q.empty()) {
            continue;
        }
        if (!q.empty()) {
            const std::wstring hay = AnubisNorm(e.titleEn + L" " + e.titleAr + L" " + e.descEn + L" " + e.descAr + L" " + e.keywords);
            if (hay.find(q) == std::wstring::npos) continue;
        }
        out.push_back(e);
    }
    return out;
}

}  // namespace ak
