#include "ui_ar.h"
#include "theme.h"
#include "material.h"
#include "portable_look.h"
#include "sidebar_layout.h"
#include "cmd_palette.h"
#include "window_place.h"
#include "effects_preview.h"
#include "settings_reset.h"
#include "restart_state.h"
#include "hotkeys_model.h"
#include <cassert>
#include <vector>

using namespace ak;

static COLORREF BlendRgb(COLORREF fg, COLORREF bg, int pct) {
    return RGB(
        (GetRValue(fg) * pct + GetRValue(bg) * (100 - pct)) / 100,
        (GetGValue(fg) * pct + GetGValue(bg) * (100 - pct)) / 100,
        (GetBValue(fg) * pct + GetBValue(bg) * (100 - pct)) / 100
    );
}

int main() {
    // 1. Arabic mixed-text & dictionary coverage (Item 60)
    arabicUi = true;
    assert(UiArabicText(UiLabel(L"Dashboard")));
    assert(!UiArabicText(L"AnkhCore_TEST"));
    assert(UiArabicText(L"AnkhCore عنخ كور"));
    assert(UiArabicText(L"30 ثانية"));
    assert(UiArabicText(L"CPU المعالج"));
    assert(UiArabicText(UiLabel(L"Anubis HUD (J.A.R.V.I.S.)")));
    assert(UiArabicText(UiLabel(L"Material")));
    assert(UiArabicText(UiLabel(L"Previous")));
    assert(UiArabicText(UiLabel(L"Try it")));
    assert(UiArabicText(UiLabel(L"Start over")));
    arabicUi = false;
    assert(!UiArabicText(L"لوحة التحكم"));

    // 2. 8 Appearance Presets: contrast, fallback, and semantic states (Items 17-24)
    struct PresetCheck { const wchar_t* name; PortableLook look; };
    const PresetCheck presets[] = {
        {L"Ankh Original", {L"aether-glass", MatClear, 25, 2, 0x05080f, 20, 0, 2, 30, 60, 14, 0}},
        {L"Pharaoh Gold",  {L"anubis-hud", MatClear, 50, 2, 0x241807, 64, 0, 2, 38, 62, 14, 0}},
        {L"Nile Glass",    {L"versa-glass", MatClear, 32, 2, 0x125375, 42, 0, 2, 30, 60, 14, 0}},
        {L"Obsidian",      {L"behance-dark", MatClear, 80, 1, 0x080a0f, 78, 1, 1, 45, 70, 12, 0}},
        {L"Horus",         {L"neutral-glass", MatClear, 48, 2, 0x3b3322, 46, 1, 2, 32, 60, 14, 0}},
        {L"Cyber Egypt",   {L"futuristic-scifi", MatClear, 42, 2, 0x1d1e54, 48, 0, 2, 30, 60, 14, 0}},
        {L"Pure Windows",  {L"windows-glass", MatAcrylic, 55, 1, -1, 0, 1, 1, 30, 60, 14, 0}},
        {L"Performance",   {L"classic", MatSolid, 92, 0, -1, 0, 2, 0, 100, 0, 0, 1}}
    };
    for (const auto& p : presets) {
        assert(p.look.Valid());
        const ThemeSpec ts = ThemeById(p.look.id);
        assert(ThemeContrastRatio(ts.text, ts.panel) >= 7.0);
        assert(ThemeContrastRatio(ts.sub, ts.panel) >= 4.5);
        assert(ThemeContrastRatio(ts.ok, ts.panel) >= 4.5);
        assert(ThemeContrastRatio(ts.warn, ts.panel) >= 4.5);
        assert(ThemeContrastRatio(ts.err, ts.panel) >= 4.5);
        if (p.look.color >= 0 && p.look.strength >= 50) {
            const COLORREF cardRgb = RGB((p.look.color >> 16) & 0xFF, (p.look.color >> 8) & 0xFF, p.look.color & 0xFF);
            const COLORREF onWhiteBase = BlendRgb(ts.bg, RGB(255, 255, 255), p.look.clearBg);
            const COLORREF onWhiteCard = BlendRgb(cardRgb, onWhiteBase, p.look.strength);
            assert(ThemeContrastRatio(ts.text, onWhiteCard) >= 4.5);
        }
    }

    // Transparency disabled / Windows 10 fallback (Items 19, 23)
    assert(ResolveMaterial({MatClear, false, false, false, false, true, 26100}) == MatSolid);
    assert(ResolveMaterial({MatAcrylic, false, false, false, false, true, 26100}) == MatSolid);
    assert(ResolveMaterial({MatAcrylic, true, false, false, false, true, 19045}) == MatWallpaper);
    assert(ResolveMaterial({MatAcrylic, true, false, false, false, true, 26100}) == MatAcrylic);

    // 3. Multi-monitor drop target with negative coordinates (Item 58)
    const std::vector<SbRect> works = {
        {0, 0, 1920, 1040},         // primary
        {-1920, -200, 0, 840},      // left monitor (negative X & Y)
        {0, -1080, 1920, -40}       // top monitor (negative Y)
    };
    const SbDrop dLeft = SbDropTarget(works, -1800, 300, 500, 100);
    assert(dLeft.monitor == 1 && dLeft.edge == 0 && dLeft.posPct >= 0 && dLeft.posPct <= 100);
    const SbDrop dRightOnNeg = SbDropTarget(works, -100, 300, 500, 100);
    assert(dRightOnNeg.monitor == 1 && dRightOnNeg.edge == 1);
    const SbDrop dTop = SbDropTarget(works, 1800, -800, 500, 100);
    assert(dTop.monitor == 2 && dTop.edge == 1 && dTop.posPct >= 0 && dTop.posPct <= 100);

    // 4. AG2: Bilingual synonym search (بطء / تهنيج / lag / كراش) & path
    const auto skills = CmdSkillEntries();
    assert(!CmdFilter(skills, L"بطء").empty());
    assert(!CmdFilter(skills, L"تهنيج").empty());
    assert(!CmdFilter(skills, L"lag").empty());
    assert(!CmdFilter(skills, L"كراش").empty());
    assert(CmdFilter(skills, L"تهنيج").front().id == 4);   // "Why is my PC slow?"

    // 5. AG3: Local manual pin list (parse, toggle, reorder, remove, max 6)
    std::vector<std::wstring> pins = CmdParsePins(L"0.1,0.2,0.3");
    assert(pins.size() == 3);
    assert(CmdMovePinList(pins, L"0.2", -1) && pins[0] == L"0.2" && pins[1] == L"0.1");
    assert(CmdMovePinList(pins, L"0.2", 1) && pins[0] == L"0.1" && pins[1] == L"0.2");
    assert(!CmdMovePinList(pins, L"0.1", -1));   // already first
    assert(!CmdTogglePinList(pins, L"0.2"));     // removes 0.2
    assert(CmdFormatPins(pins) == L"0.1,0.3");
    for (int k = 10; k < 18; ++k) CmdTogglePinList(pins, L"0." + std::to_wstring(k));
    assert(pins.size() == kMaxLocalPins);

    // 6. AG6: Window placement clamping on monitor disconnect / DPI change
    const RECT work1{0, 0, 1920, 1032};
    const RECT stranded{2200, 100, 3400, 900};   // disconnected right monitor
    const RECT c1 = ClampWindowRectToWorkArea(stranded, work1, 1040, 680);
    assert(c1.left >= work1.left && c1.right <= work1.right && c1.top >= work1.top && c1.bottom <= work1.bottom);
    assert((c1.right - c1.left) == 1200 && (c1.bottom - c1.top) == 800);

    const RECT negWork{-1920, -100, 0, 980};
    const RECT cNeg = ClampWindowRectToWorkArea(RECT{-2500, -300, -1300, 500}, negWork, 1040, 680);
    assert(cNeg.left == -1920 && cNeg.top == -100 && (cNeg.right - cNeg.left) == 1200);

    const RECT smallWork{0, 0, 1000, 640};
    const RECT cSmall = ClampWindowRectToWorkArea(RECT{0, 0, 1600, 960}, smallWork, 1040, 680);
    assert(cSmall.left == 0 && cSmall.top == 0 && cSmall.right == 1000 && cSmall.bottom == 640);

    // 7. F15 & F16 & F20: Settings search, fallback for unavailable results, unified favorites & unavailable pin detection
    std::vector<CmdEntry> catalog = skills;
    catalog.push_back({CmdKind::Page, PSettings, L"Settings", L"Preferences", L"settings", L"\xE713"});
    catalog.push_back({CmdKind::Action, 116, L"Ask Anubis", L"Assistant", L"anubis", L"\xE99A"});
    CmdEntry langSet{CmdKind::Setting, 1, L"Interface language (Arabic / English)", L"Switch language", L"language عربي english", L"\xE713"};
    langSet.settingTopic = static_cast<int>(SettingsTopic::Essentials);
    langSet.settingAnchor = L"ess.lang";
    catalog.push_back(langSet);
    const auto setHits = CmdFilter(catalog, L"عربي");
    assert(!setHits.empty() && setHits.front().kind == CmdKind::Setting && setHits.front().settingAnchor == L"ess.lang");
    assert(CmdFilter(catalog, L"xyznonexistent999").empty());
    const auto fallbacks = CmdFallbackEntries(catalog, true);
    assert(fallbacks.size() >= 2);

    const auto unifiedPins = CmdParsePins(L"4.1,3.4,0.9999");
    const auto resolvedPins = CmdResolvePins(catalog, unifiedPins);
    assert(resolvedPins.size() == 3);
    assert(resolvedPins[0].kind == CmdKind::Setting && resolvedPins[0].available);
    assert(resolvedPins[1].kind == CmdKind::Skill && resolvedPins[1].available);
    assert(!resolvedPins[2].available); // unavailable pin distinguished from empty

    // 8. F17: Effects preview before/after + cancel without write + non-simulatable notes
    EffectsPreviewState fx;
    EffectsPreviewSnapshot initialSnap{MatAcrylic, 30, 60, 14, -1, 0};
    fx.Begin(initialSnap);
    assert(fx.active && !fx.HasChanges());
    fx.after.material = MatClear;
    fx.after.cardColor = 0x241807;
    fx.after.cardTint = 64;
    assert(fx.HasChanges());
    fx.Cancel();
    assert(!fx.active && fx.after == initialSnap);
    const auto notesOff = EffectsNonSimulatableNotes({MatAcrylic, false, false, false, false, true, 26100}, initialSnap);
    assert(notesOff.size() >= 2 && !notesOff[0].ar.empty() && !notesOff[0].en.empty());

    // 9. F18: Section reset preview, isolation of other sections & personal data protection
    Settings& cfg = Settings::Get();
    assert(cfg.LoadFromText(L"{\"ui.arabic\": true, \"anubis.healthTime\": \"off\", \"updates.betaFeed\": true, \"palette.pins\": \"3.4,4.1\", \"anubis.history.last\": \"keep_me\"}"));
    const auto plan = BuildSectionResetPlan(SettingsTopic::Essentials, cfg, false);
    assert(plan.size() == 1 && plan[0].key == L"ui.arabic");
    const std::wstring previewTxt = FormatSectionResetPreview(plan, true);
    assert(previewTxt.find(L"true") != std::wstring::npos && previewTxt.find(L"false") != std::wstring::npos);
    // Simulate isolated reset in memory (without touching disk)
    assert(cfg.Str(L"anubis.healthTime", L"") == L"off");
    assert(cfg.Str(L"palette.pins", L"") == L"3.4,4.1");
    assert(cfg.Str(L"anubis.history.last", L"") == L"keep_me");
    assert(IsPersonalProtectedKey(L"palette.pins"));
    assert(IsPersonalProtectedKey(L"anubis.history.last"));

    // 10. F19: Verified restart indicator (App vs Explorer vs Windows; no unverified restart)
    assert(!ComputeRestartRequirement({}).Needed());
    assert(!ComputeRestartRequirement({false, false, true, false, false, false}).Needed()); // unverified/failed op
    const auto rApp = ComputeRestartRequirement({true, false, false, false, false, false});
    assert(rApp.Needed() && rApp.kind == RestartKind::App && !rApp.reasonAr.empty());
    const auto rExp = ComputeRestartRequirement({false, false, true, true, false, false});
    assert(rExp.Needed() && rExp.kind == RestartKind::Explorer && !rExp.reasonEn.empty());
    const auto rWin = ComputeRestartRequirement({false, false, true, true, true, true});
    assert(rWin.Needed() && rWin.kind == RestartKind::Windows);

    // 11. F21: Hotkeys customization, conflict detection, rollback on Windows rejection & RTL isolation
    auto hks = DefaultHotkeyBindings();
    hks[0].registered = true;
    const std::wstring rtlKey = HotkeyFormat(hks[0].mods, hks[0].vk, true);
    assert(!rtlKey.empty() && rtlKey.front() == L'\u2066' && rtlKey.back() == L'\u2069');
    UINT pm = 0, pk = 0;
    assert(HotkeyParse(HotkeySerialize(MOD_CONTROL | MOD_ALT, 'K'), pm, pk) && pm == (MOD_CONTROL | MOD_ALT) && pk == 'K');
    // Conflict with slot 1 (Quick Bar: Ctrl+Shift+Space)
    const auto cRes = HotkeyApplyWithRollback(hks, 0, MOD_CONTROL | MOD_SHIFT, VK_SPACE, [](UINT, UINT) { return true; }, [] {});
    assert(!cRes.ok && !cRes.rolledBack);
    // Windows rejects new shortcut -> rolls back to Ctrl+Alt+A
    bool restoredOld = false;
    const auto rRes = HotkeyApplyWithRollback(hks, 0, MOD_CONTROL | MOD_ALT, 'Z',
        [&](UINT, UINT vk) { if (vk == 'Z') return false; restoredOld = (vk == 'A'); return true; }, [] {});
    assert(!rRes.ok && rRes.rolledBack && restoredOld && hks[0].vk == 'A' && hks[0].registered);
    // Windows accepts new shortcut
    const auto okRes = HotkeyApplyWithRollback(hks, 0, MOD_CONTROL | MOD_ALT, 'K', [](UINT, UINT) { return true; }, [] {});
    assert(okRes.ok && hks[0].vk == 'K' && hks[0].registered);

    return 0;
}
