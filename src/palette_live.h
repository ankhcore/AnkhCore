#pragma once
// Command palette state, user shortcuts and action dispatch. Included inside the app namespace.
struct CmdPaletteState {
    bool active = false;
    std::wstring query;
    int sel = 0;
} g_cmdPal;
inline std::wstring g_settingHighlightId;
inline uint64_t g_settingHighlightUntil = 0;
inline bool g_settingScrollPending = false;
inline void FocusSettingOption(SettingsTopic topic, const std::wstring& anchorId) {
    g_settingHighlightId = anchorId;
    g_settingHighlightUntil = GetTickCount64() + 5000;
    g_settingScrollPending = true;
    ShowSettingsTopic(topic);
    NavOpenSettings();
}
bool CmdPaletteOpen() { return g_cmdPal.active; }
void CmdOpenPalette() {
    if (g_dlg.active) return;
    g_cmdPal.active = !g_cmdPal.active;
    g_cmdPal.query.clear();
    g_cmdPal.sel = 0;
    InvalidateRect(g_wnd, nullptr, FALSE);
}
std::wstring CmdIdentity(const CmdEntry& e) {
    return std::to_wstring(static_cast<int>(e.kind)) + L"." + std::to_wstring(e.id);
}
void TogglePinCommand(const CmdEntry& e) {
    if (g_selftest) return;
    auto pins = CmdParsePins(Cfg().Str(L"palette.pins", L""));
    CmdTogglePinList(pins, CmdIdentity(e));
    Cfg().SetStr(L"palette.pins", CmdFormatPins(pins));
    Cfg().Save();
}
bool MovePinCommand(const CmdEntry& e, int delta) {
    if (g_selftest) return false;
    auto pins = CmdParsePins(Cfg().Str(L"palette.pins", L""));
    if (!CmdMovePinList(pins, CmdIdentity(e), delta)) return false;
    Cfg().SetStr(L"palette.pins", CmdFormatPins(pins));
    Cfg().Save();
    return true;
}
void RememberCommand(const CmdEntry& e, bool pin) {
    if (pin) TogglePinCommand(e);   // Manual pins only; no automatic usage tracking (AG3)
}
std::vector<CmdEntry> BuildCmdEntries() {
    std::vector<CmdEntry> out;
    out.reserve(PageCount + 12);
    for (int i = 0; i < PageCount; ++i) {
        const int par = NavParent(i);
        const std::wstring sep = arabicUi ? L"  \u2039  " : L"  \u203A  ";
        const std::wstring navPath = par >= 0 ? UiLabel(kPageName[par]) + sep + UiLabel(kPageName[i]) : UiLabel(kPageName[i]);
        const std::wstring sub = par >= 0 ? UiLabel(kPageName[par]) + sep + UiLabel(kPageSub[i]) : UiLabel(kPageSub[i]);
        const std::wstring catKw = AnkhCatalogKeywordsForPage(i);
        CmdEntry ce{CmdKind::Page, i, kPageName[i], sub, std::wstring(kPageName[i]) + L" " + kPageSub[i] + (catKw.empty() ? L"" : L" " + catKw), kPageIcon[i]};
        ce.path = navPath;
        out.push_back(std::move(ce));
    }
    // Theme quick-switch actions (all 7 layout-switching themes!)
    out.push_back({CmdKind::Action, 100, L"Theme: Switch to Anubis HUD (J.A.R.V.I.S. Command Center)", L"Top horizontal command bar, bottom HUD dock, center holographic core & laser corner brackets", L"theme hud anubis jarvis cyber neon style look", L"\xE771"});
    out.push_back({CmdKind::Action, 101, L"Theme: Switch to Aether Glass (Top Pill Dock)", L"Floating frosted-glass top pill navigation bar & translucent aqua-violet crystal cards", L"theme aether glass top dock pill dribbble", L"\xE771"});
    out.push_back({CmdKind::Action, 102, L"Theme: Switch to Versa Glass (Floating Island)", L"Detached floating left glass sidebar island & sapphire-lavender translucent cards", L"theme versa glass floating island dribbble", L"\xE771"});
    out.push_back({CmdKind::Action, 103, L"Theme: Switch to Executive Dark (Icon Dock)", L"Compact left icon dock + horizontal top sub-tab bar in matte carbon obsidian", L"theme executive dark behance carbon indigo", L"\xE771"});
    out.push_back({CmdKind::Action, 104, L"Theme: Switch to Futuristic Sci-Fi (Cockpit)", L"45-degree chamfered polygon cards + right-hand live telemetry cockpit dock", L"theme futuristic scifi cockpit chamfered polygon", L"\xE771"});
    out.push_back({CmdKind::Action, 105, L"Theme: Switch to Neutral Windows Glass", L"Dark graphite, translucent charcoal cards and subtle silver rims", L"theme neutral graphite silver glass look", L"\xE771"});
    out.push_back({CmdKind::Action, 106, L"Theme: Switch to Classic AnkhCore", L"Original deep-navy acrylic look with neon cyan-blue accents", L"theme classic blue neon look", L"\xE771"});
    out.push_back({CmdKind::Action, 117, L"Theme: Switch to Obsidian 2075", L"Deep obsidian glass, turquoise primary accent, and pharaonic gold rim", L"theme obsidian 2075 modern turquoise gold glass look مظهر اوبسيديان", L"\xE771"});
    out.push_back({CmdKind::Action, 107, L"Toggle Desktop Sidebar", L"Show or hide the live desktop hardware monitoring sidebar", L"sidebar widget desktop monitor toggle", L"\xE9D9"});
    out.push_back({CmdKind::Action, 108, L"Toggle Mini Monitor", L"Show or hide the floating mini telemetry readout", L"mini monitor floating widget toggle", L"\xE78B"});
    out.push_back({CmdKind::Action, 109, L"Create System Restore Point", L"Create a Windows System Restore point before major changes", L"restore point backup recovery create", L"\xE81C"});
    out.push_back({CmdKind::Action, 110, L"Open Quick Bar", L"Search the clipboard history and AnkhCore commands", L"quick bar search clipboard launcher", L"\xE721"});
    out.push_back({CmdKind::Action, 111, L"Open Quick Orbit", L"Show the radial wheel at the cursor", L"orbit radial wheel cursor", L"\xE734"});
    out.push_back({CmdKind::Action, 112, L"Pause or Resume the Clipboard History", L"Pause or resume recording", L"clipboard pause privacy", L"\xE72E"});
    out.push_back({CmdKind::Action, 113, L"Next Context Profile", L"Cycle all profiles", L"context profile gaming battery focus streaming cinema creative silent custom", L"\xE7F4"});
    out.push_back({CmdKind::Action, 114, L"Save the Open Programs as a Workspace", L"Open them again later in one click", L"workspace snapshot save apps", L"\xE737"});
    out.push_back({CmdKind::Action, 115, L"Scan the Storage Radar", L"Which folders grew since the last scan", L"storage radar disk growth", L"\xEDA2"});
    for (const CmdEntry& s : CmdSkillEntries()) out.push_back(s);   // 3.9.0: the jobs Anubis runs himself
    out.push_back({CmdKind::Action, 116, L"Ask Anubis", L"The AnkhCore assistant, in Arabic or English", L"anubis ai assistant ask help \x0623\x0646\x0648\x0628\x064A\x0633", L"\xE99A"});
    for (const auto& category : kSettingsCategories) {
        std::wstring keys = std::wstring(L"settings preferences إعدادات ") + category.about;
        for (const auto& link : kSettingsLinks)
            if (link.category == category.id) keys += L" " + std::wstring(link.title) + L" " + link.desc;
        if (category.id == SettingsTopic::Essentials) keys += L" English Arabic language simple dashboard اللغة العربية";
        if (category.id == SettingsTopic::Support) keys += L" health center restart diagnostics Thoth repair CPU فحص إصلاح تحوت";
        if (category.id == SettingsTopic::Updates) keys += L" stable beta channel what's new تحديث";
        if (category.id == SettingsTopic::Privacy) keys += L" clipboard history browser الخصوصية الحافظة";
        out.push_back({CmdKind::Action,200+int(category.id),category.title,UiLabel(category.about),keys+L" "+UiLabel(category.title),kPageIcon[PSettings]});
    }
    // F15: Individual searchable settings options (open section, scroll, highlight without changing value)
    auto addSetting = [&](int id, SettingsTopic topic, const wchar_t* anchor, const wchar_t* title, const wchar_t* desc, const wchar_t* kw) {
        CmdEntry se;
        se.kind = CmdKind::Setting;
        se.id = id;
        se.title = title;
        se.subtitle = desc;
        se.keywords = std::wstring(kw) + L" settings اعدادات إعدادات";
        se.icon = kPageIcon[PSettings];
        se.settingTopic = static_cast<int>(topic);
        se.settingAnchor = anchor;
        const std::wstring sep = arabicUi ? L"  \u2039  " : L"  \u203A  ";
        se.path = UiLabel(L"Settings") + sep + UiLabel(kSettingsCategories[static_cast<int>(topic)].title);
        out.push_back(std::move(se));
    };
    addSetting(1, SettingsTopic::Essentials, L"ess.lang", L"Interface language (Arabic / English)", L"Switch display language without losing preferences", L"language arabic english عربي انجليزي لغة الواجهة");
    addSetting(2, SettingsTopic::Essentials, L"ess.labs", L"Experimental appearance presets", L"Show the eight presets and portable .anktheme files", L"experimental presets looks themes المظاهر التجريبية ثيمات");
    addSetting(3, SettingsTopic::Essentials, L"ess.welcome", L"Setup guide", L"Re-run the initial goal selection tour", L"welcome setup guide tour جولة البداية الترحيب");
    addSetting(4, SettingsTopic::Essentials, L"ess.dashmode", L"Dashboard layout (Simple / Full)", L"Choose between the simple and full dashboard", L"simple full dashboard لوحة مبسطة كاملة");
    addSetting(5, SettingsTopic::Essentials, L"ess.hotkeys", L"Keyboard shortcuts", L"Customize global hotkeys, detect conflicts, or restore defaults", L"hotkey shortcut keyboard اختصارات لوحة المفاتيح اختصار");
    addSetting(6, SettingsTopic::Essentials, L"ess.reset", L"Reset Essentials section", L"Preview defaults before resetting Essentials settings", L"reset defaults essentials استعادة افتراضيات الاساسيات");
    addSetting(7, SettingsTopic::Monitoring, L"mon.health", L"Automatic health scan schedule", L"Configure 4-hour periodic, daily, or manual health scans", L"health scan schedule automatic فحص تلقائي صحة");
    addSetting(8, SettingsTopic::Monitoring, L"mon.reset", L"Reset Monitoring section", L"Preview defaults before resetting Monitoring settings", L"reset defaults monitoring استعادة المراقبة");
    addSetting(9, SettingsTopic::Updates, L"upd.channel", L"Update channel (Stable / Beta)", L"Choose release channel; takes effect on restart", L"update channel stable beta قناة التحديثات بيتا مستقر");
    addSetting(10, SettingsTopic::Updates, L"upd.tour", L"What's new tour", L"Interactive tour of recent features", L"whats new tour release ما الجديد جولة");
    addSetting(11, SettingsTopic::Privacy, L"priv.local", L"Local data & clipboard privacy", L"Manage clipboard recording, Anubis notes, and online answers", L"privacy clipboard data notes الخصوصية الحافظة بيانات");
    addSetting(12, SettingsTopic::Support, L"sup.reset", L"Reset one group", L"Preview and reset Appearance, Dashboard, Sidebar, Mini, or Navigation", L"reset group support استعادة مجموعة الدعم");
    addSetting(13, SettingsTopic::Favorites, L"fav.list", L"Pinned favorites (Tools & Settings)", L"View, reorder, or remove all pinned tools and settings", L"favorites pinned tools settings المفضلة المثبتة ادوات");
    const auto pins = CmdParsePins(Cfg().Str(L"palette.pins", L""));
    for (auto& e : out) {
        if (arabicUi) { e.keywords += L" " + e.title; e.title = UiLabel(e.title); }
        if (e.path.empty()) {
            const std::wstring sep = arabicUi ? L"  \u2039  " : L"  \u203A  ";
            if (e.kind == CmdKind::Skill) e.path = UiLabel(L"Anubis AI") + sep + e.title;
            else if (e.id >= 200 && e.id < 210) e.path = UiLabel(L"Settings") + sep + e.title;
            else e.path = e.title;
        }
        const auto id = CmdIdentity(e);
        const auto a = std::find(pins.begin(), pins.end(), id);
        if (a != pins.end()) {
            e.pinned = true;
            e.shortcutRank = 3000 - int(a - pins.begin());
            e.subtitle = (arabicUi ? L"مثبّت  |  " : L"Pinned  |  ") + e.path + L"  \x00B7  " + e.subtitle;
        } else {
            e.subtitle = e.path + L"  \x00B7  " + e.subtitle;
        }
    }
    return out;
}
void OpenGlobalQuickBar(HWND returnTo = nullptr);
void ToggleClipboardPause();
void CycleContextProfile();
void SaveWorkspaceNow(const std::wstring& name);
void ScanStorageRadar();
void CmdExecute(const CmdEntry& e) {
    g_cmdPal.active = false;
    if (e.kind == CmdKind::Page) {
        if (e.id == PSettings) NavOpenSettings();
        else NavGo(e.id);
    } else if (e.kind == CmdKind::Setting) {
        if (e.settingTopic >= 0 && e.settingTopic < static_cast<int>(std::size(kSettingsCategories))) {
            FocusSettingOption(static_cast<SettingsTopic>(e.settingTopic), e.settingAnchor);
        } else {
            NavOpenSettings();
        }
    } else if (e.kind == CmdKind::Skill) {
        const auto& ids = CmdSkillTaskIds();
        if (e.id >= 0 && e.id < static_cast<int>(ids.size())) { ShowMainWindow(); AnubisRunTask(ids[e.id]); }
    } else if (e.kind == CmdKind::Action) {
        for (const auto& category : kSettingsCategories) {
            if (e.id == 200+int(category.id)) {
                ShowSettingsTopic(category.id); NavOpenSettings(); return;
            }
        }
        auto applyT = [](const wchar_t* tid) {
            SnapshotLookForUndo(L"Switch theme");
            ApplyTheme(tid); Cfg().SetStr(L"appearance.theme", tid); Cfg().Save();
            ApplyMaterial(g_wnd);
            if (g_sidebar) SbRender(); if (g_mini) MiniRender();
        };
        switch (e.id) {
            case 100: applyT(L"anubis-hud"); AddToast(L"Theme switched to Anubis HUD (J.A.R.V.I.S.)", col::accent, 0); break;
            case 101: applyT(L"aether-glass"); AddToast(L"Theme switched to Aether Glass (Top Dock)", col::accent, 0); break;
            case 102: applyT(L"versa-glass"); AddToast(L"Theme switched to Versa Glass (Floating Island)", col::accent, 0); break;
            case 103: applyT(L"behance-dark"); AddToast(L"Theme switched to Executive Dark (Icon Dock)", col::accent, 0); break;
            case 104: applyT(L"futuristic-scifi"); AddToast(L"Theme switched to Futuristic Sci-Fi (Cockpit)", col::accent, 0); break;
            case 105: applyT(L"neutral-glass"); AddToast(L"Theme switched to Neutral Windows Glass", col::accent, 0); break;
            case 106: applyT(L"classic"); AddToast(L"Theme switched to Classic AnkhCore", col::accent, 0); break;
            case 107: ToggleSidebar(!g_sidebarOn); break;
            case 108: ToggleMini(!g_miniOn); break;
            case 109: FindingDo(FindingAct::CreateRestorePoint); break;
            case 110: OpenGlobalQuickBar(); break;
            case 111: OrbitOverlay::Get().OpenAtCursor(OrbitStore::Get().Cfg(), g_anim.level); break;
            case 112: ToggleClipboardPause(); break;
            case 113: CycleContextProfile(); break;
            case 114: SaveWorkspaceNow(L""); break;
            case 115: NavGo(PStorageRadar); ScanStorageRadar(); break;
            case 116: OpenAnubisPrompt(); break;
            case 117: applyT(L"obsidian-2075"); AddToast(L"Theme switched to Obsidian 2075", col::accent, 0); break;
            default: break;
        }
    }
    InvalidateRect(g_wnd, nullptr, FALSE);
}
