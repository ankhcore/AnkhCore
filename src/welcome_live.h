#pragma once
#include "wake_and_bundles.h"

bool g_betaFeed = kIsBetaBuild;
inline ankh_bundles::WakeAnubisModel g_wakeModel;
bool g_welcomeHome = false;
enum class WelcomeGoal { Monitor = 0, Customize = 1, Fix = 2 };
struct WelcomeDraft {
    int step = 0;
    bool simple = false;
    int motion = MotionFull;
    bool originalArabic = false;
    int focus = 0;   // 0..2 goal cards, 3 language toggle, 4 skip
};
WelcomeDraft g_welcome;
void UpdateMotion();
bool g_whatsNew = false;
void WhatsNewCard(Ctx& c);
void NavGo(int page);
void BeginWelcome() {
    g_welcome = {0, Cfg().Bool(L"dashboard.simple", false),
                 Cfg().Int(L"appearance.motion", MotionFull, MotionFull, MotionOff), arabicUi, 0};
    g_welcomeHome = true;
    g_scroll[PDashboard] = 0;
}
void SetSimpleHome(bool enabled) {
    if (!Cfg().RestoreEntries(std::vector<LookUndoEntry>{{L"dashboard.simple", 'b', enabled ? L"true" : L"false"}})) {
        AddToast(arabicUi ? L"تعذّر حفظ اختيار اللوحة." : L"Could not save the dashboard choice.", col::err, 0);
        return;
    }
    if (g_welcomeHome) g_welcome.simple = enabled;
    InvalidateRect(g_wnd, nullptr, FALSE);
}
void FinishWelcome(bool apply) {
    std::vector<LookUndoEntry> changes{{L"guide.pending", 'b', L"false"}, {L"guide.version", 's', kVersion}};
    if (apply) {
        changes.push_back({L"dashboard.simple", 'b', g_welcome.simple ? L"true" : L"false"});
        changes.push_back({L"appearance.motion", 'i', std::to_wstring(g_welcome.motion)});
        changes.push_back({L"ui.arabic", 'b', arabicUi ? L"true" : L"false"});
    }
    if (!Cfg().RestoreEntries(changes)) {
        AddToast(arabicUi ? L"تعذّر حفظ الإعدادات." : L"Could not save settings.", col::err, 0);
        return;
    }
    if (!apply) arabicUi = g_welcome.originalArabic;
    g_welcomeHome = false;
    UpdateMotion();
    g_scroll[PDashboard] = 0;
    InvalidateRect(g_wnd, nullptr, FALSE);
}
inline void SelectWelcomeGoal(WelcomeGoal goal) {
    // Only adjust dashboard.simple when user explicitly picks Monitor; preserve existing preferences otherwise.
    if (goal == WelcomeGoal::Monitor) g_welcome.simple = true;
    FinishWelcome(true);
    if (goal == WelcomeGoal::Customize) NavGo(PAppearance);
    else if (goal == WelcomeGoal::Fix) NavGo(PSystemCare);
    else NavGo(PDashboard);
}
inline bool WelcomeKey(WPARAM w) {
    if (!g_welcomeHome) return false;
    if (w == VK_ESCAPE) {
        FinishWelcome(false);
        return true;
    }
    if (w == VK_UP || w == VK_LEFT) {
        g_welcome.focus = (g_welcome.focus + 4) % 5;
        InvalidateRect(g_wnd, nullptr, FALSE);
        return true;
    }
    if (w == VK_DOWN || w == VK_RIGHT || w == VK_TAB) {
        g_welcome.focus = (g_welcome.focus + 1) % 5;
        InvalidateRect(g_wnd, nullptr, FALSE);
        return true;
    }
    if (w == VK_RETURN || w == VK_SPACE) {
        if (g_welcome.focus == 0) SelectWelcomeGoal(WelcomeGoal::Monitor);
        else if (g_welcome.focus == 1) SelectWelcomeGoal(WelcomeGoal::Customize);
        else if (g_welcome.focus == 2) SelectWelcomeGoal(WelcomeGoal::Fix);
        else if (g_welcome.focus == 3) { arabicUi = !arabicUi; InvalidateRect(g_wnd, nullptr, FALSE); }
        else FinishWelcome(false);
        return true;
    }
    return false;
}
void WelcomePage(Ctx& c) {
    const auto label = [](const wchar_t* en, const wchar_t* ar) { return arabicUi ? ar : en; };
    Section(c, label(L"Welcome to AnkhCore", L"أهلًا بك في عنخ كور"),
            label(L"Pick what you want to do first, or skip to keep your current setup.",
                  L"اختر هدفك الآن للبدء فورًا، أو تخطَّ للاحتفاظ بإعداداتك الحالية."));

    struct GoalCard {
        WelcomeGoal goal;
        const wchar_t* icon;
        const wchar_t* enTitle;
        const wchar_t* arTitle;
        const wchar_t* enDesc;
        const wchar_t* arDesc;
    };
    static const GoalCard goals[] = {
        {WelcomeGoal::Monitor, L"\xE9D9", L"Monitor PC", L"مراقبة الجهاز",
         L"Open the simple dashboard with live CPU, GPU, memory and alerts.",
         L"افتح اللوحة المبسطة مع القراءات الحية للمعالج والرسوميات والذاكرة والتنبيهات."},
        {WelcomeGoal::Customize, L"\xE790", L"Customize Windows", L"تخصيص ويندوز والمظهر",
         L"Switch themes, glass materials, wallpapers, icons and Arabic/English UI.",
         L"بدّل الثيمات وخامات الزجاج والخلفيات والأيقونات ولغة الواجهة."},
        {WelcomeGoal::Fix, L"\xE90F", L"Fix a Problem", L"حل مشكلة بالجهاز",
         L"Run system diagnostics, safe cleanup and repair tools.",
         L"افحص الجهاز، نظّف الملفات الآمنة، واستخدم أدوات الإصلاح."}
    };

    const int gap = c.S(12);
    const int cardH = c.S(86);
    for (int i = 0; i < 3; ++i) {
        const auto& g = goals[i];
        RECT r{c.x, c.y, c.x + c.w, c.y + cardH};
        const bool hov = c.Hover(r);
        const bool foc = (g_welcome.focus == i);
        Round(c.dc, r, c.S(20), foc ? col::accentDeep : hov ? col::panel2 : col::panel,
              (foc || hov) ? col::accent : col::border);
        if (foc) {
            RECT inner{r.left + c.S(2), r.top + c.S(2), r.right - c.S(2), r.bottom - c.S(2)};
            Outline(c.dc, inner, c.S(18), col::accent);
        }
        const int iconSz = c.S(40);
        const int iconX = arabicUi ? (r.right - c.S(18) - iconSz) : (r.left + c.S(18));
        RECT ib{iconX, r.top + (cardH - iconSz) / 2, iconX + iconSz, r.top + (cardH + iconSz) / 2};
        Round(c.dc, ib, c.S(14), col::overlay, col::accent);
        Text(c.dc, g.icon, ib, c.u.f.iconBig, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        const int tx0 = arabicUi ? (r.left + c.S(18)) : (ib.right + c.S(14));
        const int tx1 = arabicUi ? (ib.left - c.S(14)) : (r.right - c.S(18));
        const UINT align = arabicUi ? (DT_RTLREADING | DT_RIGHT) : DT_LEFT;
        Text(c.dc, label(g.enTitle, g.arTitle), RECT{tx0, r.top + c.S(14), tx1, r.top + c.S(38)},
             c.u.f.h2, col::text, align | DT_SINGLELINE | DT_END_ELLIPSIS);
        Text(c.dc, label(g.enDesc, g.arDesc), RECT{tx0, r.top + c.S(40), tx1, r.bottom - c.S(10)},
             c.u.f.small, col::sub, align | DT_WORDBREAK | DT_END_ELLIPSIS);

        const WelcomeGoal chosen = g.goal;
        c.Hit(r, [chosen] { SelectWelcomeGoal(chosen); });
        c.y += cardH + gap;
    }

    // N4: "صحّي أنوبيس" — zero-setup features first + 2 optional checkboxes
    {
        Para(c, label(g_wakeModel.readyNowTitleEn.c_str(), g_wakeModel.readyNowTitleAr.c_str()), c.u.f.h2, col::accent);
        const auto& feats = arabicUi ? g_wakeModel.zeroSetupFeaturesAr : g_wakeModel.zeroSetupFeaturesEn;
        for (const auto& f : feats) {
            Para(c, (L"\x2022  " + f).c_str(), c.u.f.small, col::sub);
        }
        const int optH = c.S(46);
        for (size_t i = 0; i < g_wakeModel.optionalSteps.size(); ++i) {
            auto& opt = g_wakeModel.optionalSteps[i];
            RECT orr{c.x, c.y, c.x + c.w, c.y + optH};
            const bool hov = c.Hover(orr);
            Round(c.dc, orr, c.S(12), hov ? col::panel2 : col::panel, opt.checked ? col::accent : col::border);
            const int boxSz = c.S(18);
            const int bx = arabicUi ? (orr.right - c.S(14) - boxSz) : (orr.left + c.S(14));
            RECT chk{bx, orr.top + (optH - boxSz) / 2, bx + boxSz, orr.top + (optH + boxSz) / 2};
            Round(c.dc, chk, c.S(5), opt.checked ? col::accent : col::overlay, col::accent);
            if (opt.checked) Text(c.dc, L"\x2713", chk, c.u.f.small, col::bg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            const int tx0 = arabicUi ? (orr.left + c.S(12)) : (chk.right + c.S(10));
            const int tx1 = arabicUi ? (chk.left - c.S(10)) : (orr.right - c.S(12));
            const UINT align = arabicUi ? (DT_RTLREADING | DT_RIGHT) : DT_LEFT;
            Text(c.dc, label(opt.titleEn.c_str(), opt.titleAr.c_str()), RECT{tx0, orr.top + c.S(6), tx1, orr.top + c.S(25)},
                 c.u.f.small, col::text, align | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(c.dc, label(opt.descEn.c_str(), opt.descAr.c_str()), RECT{tx0, orr.top + c.S(25), tx1, orr.bottom - c.S(4)},
                 c.u.f.tiny, col::faint, align | DT_SINGLELINE | DT_END_ELLIPSIS);
            c.Hit(orr, [i] {
                auto& o = g_wakeModel.optionalSteps[i];
                o.checked = !o.checked;
                Cfg().SetBool((L"welcome.opt." + o.id).c_str(), o.checked);
                InvalidateRect(g_wnd, nullptr, FALSE);
            });
            c.y += optH + c.S(6);
        }
    }

    Buttons(c, {
        {arabicUi ? L"English" : L"العربية", g_welcome.focus == 3 ? Btn::Primary : Btn::Secondary, true,
         [] { arabicUi = !arabicUi; InvalidateRect(g_wnd, nullptr, FALSE); }},
        {label(L"Skip for now", L"تخطّي الآن"), g_welcome.focus == 4 ? Btn::Primary : Btn::Secondary, true,
         [] { FinishWelcome(false); }}
    });
    Para(c, label(L"Arrows / Tab to move  \x00B7  Enter to open  \x00B7  Esc to skip  \x00B7  Replay anytime in Settings > Essentials",
                  L"الأسهم أو Tab للتنقل  \x00B7  Enter للفتح  \x00B7  Esc للتخطّي  \x00B7  إعادة الجولة من الإعدادات > الأساسيات"),
         c.u.f.tiny, col::faint);
}
