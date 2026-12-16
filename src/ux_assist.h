#pragma once
#include <string>
#include <vector>

// Items 85, 88, 89: Natural Language Navigation (Arabic/English),
// Contextual Help System, and Accessibility Metadata for custom Direct2D controls.

namespace ankh_ux {

// 85: Natural Language Navigation
enum class NavTarget {
    None = -1,
    Dashboard = 0,
    PtahMods = 1,
    Themes = 2,
    Anubis = 3,
    SystemCare = 4,
    Privacy = 5,
    Support = 6,
    Timeline = 7,
    Settings = 8
};

struct NavMatch {
    NavTarget target = NavTarget::None;
    std::wstring titleAr;
    std::wstring titleEn;
    int confidence = 0; // 0..100
};

inline NavMatch ResolveNaturalNav(const std::wstring& query) {
    auto hasAny = [&](std::initializer_list<const wchar_t*> words) {
        for (const wchar_t* w : words) {
            if (query.find(w) != std::wstring::npos) return true;
        }
        return false;
    };

    if (hasAny({L"مود", L"بتاح", L"mods", L"ptah", L"windhawk", L"taskbar"})) {
        return {NavTarget::PtahMods, L"مودات بتاح", L"Ptah Mods", 92};
    }
    if (hasAny({L"ثيم", L"شكل", L"الوان", L"ألوان", L"theme", L"look", L"frost", L"ثلج"})) {
        return {NavTarget::Themes, L"الثيمات والمظهر", L"Themes & Looks", 90};
    }
    if (hasAny({L"انوبيس", L"أنوبيس", L"صوت", L"شخصية", L"anubis", L"voice", L"chat"})) {
        return {NavTarget::Anubis, L"أنوبيس", L"Anubis AI", 92};
    }
    if (hasAny({L"خصوصية", L"privacy", L"تتبع", L"مسح البيانات"})) {
        return {NavTarget::Privacy, L"الخصوصية", L"Privacy", 92};
    }
    if (hasAny({L"دعم", L"مشكلة", L"تقرير", L"support", L"health", L"صحة"})) {
        return {NavTarget::Support, L"الدعم وصحة المكونات", L"Support & Health", 88};
    }
    if (hasAny({L"تراجع", L"تغييرات", L"سجل", L"timeline", L"undo", L"snapshot"})) {
        return {NavTarget::Timeline, L"الخط الزمني والتراجع", L"Change Timeline", 90};
    }
    if (hasAny({L"بطء", L"تنظيف", L"رام", L"مروحة", L"fan", L"clean", L"care", L"slow"})) {
        return {NavTarget::SystemCare, L"العناية بالنظام", L"System Care", 86};
    }
    if (hasAny({L"اعداد", L"إعداد", L"settings", L"update", L"تحديث"})) {
        return {NavTarget::Settings, L"الإعدادات", L"Settings", 88};
    }
    if (hasAny({L"رئيسية", L"لوحة", L"home", L"dashboard", L"scan"})) {
        return {NavTarget::Dashboard, L"اللوحة الرئيسية", L"Dashboard", 90};
    }
    return {};
}

// 88: Contextual Help System
struct ContextualHelpEntry {
    NavTarget page = NavTarget::Dashboard;
    std::wstring summaryAr;
    std::wstring summaryEn;
    std::wstring shortcutHint;
};

inline ContextualHelpEntry GetContextualHelp(NavTarget page) {
    switch (page) {
        case NavTarget::PtahMods:
            return {page, L"أدر مودات بتاح بأمان مع حماية الأعطال التلقائية واستعادة آخر وضع سليم.",
                    L"Manage Ptah mods safely with automatic crash guard and last-good recovery.", L"Ctrl+K"};
        case NavTarget::Themes:
            return {page, L"جرّب الثيمات الثمانية أو صدّر وشارك مظهرك الحالي بكود وصورة.",
                    L"Try the 8 built-in themes or export and share your look with a code.", L"Ctrl+K"};
        case NavTarget::Anubis:
            return {page, L"اسأل أنوبيس بالعامية المصرية عن حالة جهازك أو اطلب تنفيذ إجراء بمعاينة وتراجع.",
                    L"Ask Anubis in Egyptian Arabic or English about PC health with safe preview & undo.", L"Esc / Ctrl+L"};
        case NavTarget::Timeline:
            return {page, L"راجع كل التغييرات السابقة وقارن قبل وبعد مع إمكانية التراجع الفوري.",
                    L"Review past changes, compare before/after snapshots, and undo safely.", L"Ctrl+Z"};
        default:
            return {page, L"اضغط على دائرة الفحص في المنتصف لفحص سريع، أو افتح لوحة الأوامر للبحث.",
                    L"Click the center Scan circle for a quick check, or open Command Palette to search.", L"Ctrl+K"};
    }
}

// 89: Accessibility Metadata for custom Direct2D controls
struct D2DAccessibleMeta {
    std::wstring controlId;
    std::wstring role;
    std::wstring labelAr;
    std::wstring labelEn;
    std::wstring shortcut;
};

inline const std::vector<D2DAccessibleMeta>& CoreAccessibleControls() {
    static const std::vector<D2DAccessibleMeta> kControls = {
        {L"dash.scan_circle", L"Button", L"بدء الفحص السريع", L"Start Quick Scan", L"Enter"},
        {L"dash.snow_toggle", L"ToggleButton", L"تبديل تأثير الثلج الشتوي", L"Toggle Winter Snow Effect", L""},
        {L"hdr.anubis_btn", L"Button", L"فتح نافذة أنوبيس", L"Open Anubis Assistant", L""},
        {L"hdr.cmd_palette", L"Button", L"فتح لوحة الأوامر السريعة", L"Open Command Palette", L"Ctrl+K"},
        {L"hdr.settings_btn", L"Button", L"فتح الإعدادات", L"Open Settings", L""}
    };
    return kControls;
}

} // namespace ankh_ux
