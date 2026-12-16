// power_pages.h - 3.3 "Power Tools": clipboard history, Quick Bar, context profiles, storage radar, workspaces and the startup watchdog.
// Included from app.cpp (it draws with the app's own rows and uses its globals). The engines are the eng_*.h headers.
// Everything that records in the background, takes a system-wide shortcut or changes behaviour by itself is OFF until the person turns it on.
#pragma once

ClipboardListener g_clipListener;
GlobalQuickBar g_quickBar;
constexpr int kQuickBarHotkeyId = 9101;
constexpr UINT_PTR kContextTimer = 0x4358;
bool g_quickBarHotkeyOn = false;
int g_clipKindFilter = -1;   // -1 = all, otherwise ClipboardKind
bool g_clipPinnedOnly = false;
std::wstring g_clipQuery;
int g_clipShown = 40;
std::mutex g_powerMx;
std::vector<RadarGrowthDelta> g_radarGrowth;
bool g_radarCompared = false;
WatchdogDiff g_wdDiff;
bool g_wdChecked = false;

void CmdExecute(const CmdEntry& e);
std::vector<CmdEntry> BuildCmdEntries();

inline bool ClipRecordingEnabled() { return Cfg().Bool(L"clipboard.enabled", false); }
inline ClipboardPolicy ClipboardPolicyFromCfg() {
    ClipboardPolicy p;
    p.textRetentionDays = Cfg().Int(L"clipboard.textRetentionDays", 30, 0, 3650);
    p.imageRetentionDays = Cfg().Int(L"clipboard.imageRetentionDays", 30, 0, 3650);
    p.maxTextItems = static_cast<size_t>(Cfg().Int(L"clipboard.maxTextItems", 5000, 100, 100000));
    p.maxImageBytes = static_cast<uint64_t>(Cfg().Int(L"clipboard.maxImageMB", 200, 10, 4096)) * 1024ULL * 1024ULL;
    return p;
}
inline ContextRuleConfig ContextRulesFromCfg() {
    ContextRuleConfig r;
    r.autoEnabled = Cfg().Bool(L"context.auto", false);
    r.pauseClipboardInGaming = Cfg().Bool(L"context.pauseClipboard", true);
    r.suppressToastsInGaming = Cfg().Bool(L"context.quietToasts", true);
    r.reduceMotionOnBattery = Cfg().Bool(L"context.calmOnBattery", true);
    r.calmGaming = Cfg().Bool(L"context.calmGaming", false);
    r.quietBattery = Cfg().Bool(L"context.quietBattery", false);
    if (Cfg().Bool(L"context.daily", false)) {
        r.customStart = ProfileMinute(Cfg().Str(L"context.start", L"22:00"));
        r.customEnd = ProfileMinute(Cfg().Str(L"context.end", L"07:00"));
    }
    r.customPause = Cfg().Bool(L"context.customPause", false);
    r.customQuiet = Cfg().Bool(L"context.customQuiet", true);
    r.customCalm = Cfg().Bool(L"context.customCalm", false);
    r.customExes = Cfg().Str(L"context.customExes", L"");
    r.creativeExes = Cfg().Str(L"context.creativeExes",L"");
    r.cinemaExes = Cfg().Str(L"context.cinemaExes",L"");
    r.streamingExes = Cfg().Str(L"context.streamingExes",L"");
    r.silentExes = Cfg().Str(L"context.silentExes",L"");
    r.focusExes = Cfg().Str(L"context.focusExes", r.focusExes);
    r.gamingExes = Cfg().Str(L"context.gamingExes", r.gamingExes);
    return r;
}
inline ContextProfileEffects ContextEffectsNow() { return CtxEngine().CurrentEffects(ContextRulesFromCfg()); }
void ApplyContextEffects() {
    const ContextProfileEffects ef = ContextEffectsNow();
    g_profileQuiet = ef.suppressToasts;
    g_profileCalm = ef.reduceMotion;
    UpdateMotion();
}

// Starts or stops the listener, the shortcut and the profile timer to match the settings. The scripted walk never takes any of them.
void PowerSync(HWND h) {
    if (!h) return;
    if (ClipRecordingEnabled() && !g_selftest) g_clipListener.Start(h); else g_clipListener.Stop();
    const bool wantKey = Cfg().Bool(L"quickbar.hotkey", false) && !g_selftest;
    if (wantKey && !g_quickBarHotkeyOn) {
        UINT mods = MOD_CONTROL | MOD_SHIFT, vk = VK_SPACE;
        HotkeyParse(Cfg().Str(L"hotkey.quickbar", L""), mods, vk);
        g_quickBarHotkeyOn = RegisterHotKey(h, kQuickBarHotkeyId, mods | MOD_NOREPEAT, vk) != FALSE;
    } else if (!wantKey && g_quickBarHotkeyOn) { UnregisterHotKey(h, kQuickBarHotkeyId); g_quickBarHotkeyOn = false; }
    if (Cfg().Bool(L"context.auto", false)) SetTimer(h, kContextTimer, 2000, nullptr); else {
        KillTimer(h, kContextTimer);
        if (!CtxEngine().IsManualLocked()) { CtxEngine() = ContextEngine(); ApplyContextEffects(); }
    }
}
void PowerStart(HWND h) {
    if (ClipRecordingEnabled()) { ClipStore().Load(); ClipStore().RunAutoCleanup(ClipNowUnixSec(), ClipboardPolicyFromCfg()); }
    PowerSync(h);
}
void PowerStop(HWND h) {
    g_clipListener.Stop();
    g_quickBar.Hide();
    if (g_quickBarHotkeyOn) { UnregisterHotKey(h, kQuickBarHotkeyId); g_quickBarHotkeyOn = false; }
    KillTimer(h, kContextTimer);
}
std::wstring WorkSelection(const WorkspaceProfile& ws) {
    return std::to_wstring(ws.id) + L"-" + std::to_wstring(ws.createdAt);
}
// Only a deliberate click on Focus launches the selected workspace. Automatic detection never starts programs.
void StartFocusWorkspace() {
    if (kTestBuild || g_selftest) return;
    const auto key = Cfg().Str(L"context.workSelection",L"");
    if (key.empty()) return;
    for (const auto& ws : WsStore().LoadAll()) {
        if (WorkSelection(ws) != key) continue;
        std::wstring message = L"Open the missing programs from " + ws.name + L"?";
        for (const auto& a : ws.apps) message += L"\n" + a.exeName;
        if (!Confirm(message,L"Focus workspace",false)) return;
        int running = 0, failed = 0;
        WorkspaceStore::RestoreProfile(ws,&running,&failed);
        if (failed) AddToast(L"Some workspace programs could not start.",col::err,0);
        break;
    }
}
void PowerContextTick(HWND h) {
    if (CtxEngine().IsManualLocked()) return;
    const ContextMode before = CtxEngine().Active();
    if (CtxEngine().Update(ProbeLiveContextSignals(), ContextRulesFromCfg(), ClipNowUnixSec()) != before) {
        LogI(std::wstring(L"Context profile: ") + ContextModeName(CtxEngine().Active()));
        ApplyContextEffects();
        InvalidateRect(h, nullptr, FALSE);
    }
}
void PowerClipboardUpdate(HWND h) {
    // A clipboard event can precede the next two-second foreground poll.
    if (ClipRecordingEnabled() && Cfg().Bool(L"context.auto",false) && !CtxEngine().IsManualLocked()) {
        const auto rules=ContextRulesFromCfg();
        if (!rules.streamingExes.empty() || !rules.silentExes.empty()) PowerContextTick(h);
    }
    const uint64_t id = g_clipListener.OnClipboardUpdate(
        ClipStore(), ClipboardPolicyFromCfg(), ClipRecordingEnabled(),
        PrivacyOn() || ProfilePausesClipboard(Cfg().Bool(L"clipboard.paused", false),ContextEffectsNow()), 0,
        Cfg().Bool(L"clipboard.captureImages", true), Cfg().Str(L"clipboard.blacklist", kDefaultClipboardBlacklist));
    if (id && g_page == PClipboard) InvalidateRect(h, nullptr, FALSE);
}

void ToggleClipboardPause() {
    if (!ClipRecordingEnabled()) { AddToast(L"The clipboard history is off. Turn it on in Power Tools > Clipboard History.", col::warn, 0); return; }
    const bool paused = !Cfg().Bool(L"clipboard.paused", false);
    Cfg().SetBool(L"clipboard.paused", paused); Cfg().Save();
    AddToast(paused ? L"Clipboard recording paused" : L"Clipboard recording resumed", paused ? col::warn : col::ok, 0);
    InvalidateRect(g_wnd, nullptr, FALSE);
}
void CycleContextProfile() {
    const ContextMode m = CtxEngine().CycleManual(ClipNowUnixSec());
    g_profileQuiet = false;   // the confirmation itself must be seen
    AddToast(std::wstring(L"Context profile: ") + ContextModeName(m) + (CtxEngine().IsManualLocked() ? L" (locked)" : L""), col::accent, 0);
    ApplyContextEffects();
    InvalidateRect(g_wnd, nullptr, FALSE);
}
void OpenGlobalQuickBar(HWND returnTo) {
    if (ClipRecordingEnabled()) ClipStore().Load();
    static ClipboardStore empty(DataDir() + L"\\Clipboard-off");   // with the history off, only commands are searched
    g_quickBar.Toggle(GetModuleHandleW(nullptr), returnTo, ClipRecordingEnabled() ? &ClipStore() : &empty, &g_clipListener,
        BuildCmdEntries(), [](const CmdEntry& ce) {
            ShowWindow(g_wnd, SW_SHOW);
            if (IsIconic(g_wnd)) ShowWindow(g_wnd, SW_RESTORE);
            SetForegroundWindow(g_wnd);
            CmdExecute(ce);
        }, col::accent, col::bg);
}
void SaveWorkspaceNow(const std::wstring& name) {
    const auto apps = WorkspaceCaptureLiveWindows();
    if (apps.empty()) { AddToast(L"No program windows were found to save.", col::warn, 0); return; }
    if (!WsStore().SaveProfile(name.empty() ? L"Workspace " + NowText() : name, apps, ClipNowUnixSec())) {
        AddToast(L"Workspace could not be saved.", col::err, 0); return;
    }
    AddToast(L"Workspace saved: " + std::to_wstring(apps.size()) + L" program(s)", col::ok, 0);
    InvalidateRect(g_wnd, nullptr, FALSE);
}
void ScanStorageRadar() {
    RunOp(L"Storage radar scan", [] {   // large folders: never on the window's own thread
        const auto prev = RadarStore().LoadAll();
        const auto cur = RadarStore().ScanAndRecord(ClipNowUnixSec());
        std::lock_guard<std::mutex> l(g_powerMx);
        g_radarGrowth = RadarComputeGrowth(prev.empty() ? RadarSnapshot{} : prev.back(), cur);
        g_radarCompared = !prev.empty();
        return true;
    });
}

void PowerToggleRow(Ctx& c, const wchar_t* icon, const wchar_t* title, const wchar_t* desc, const wchar_t* key, bool def) {
    const bool on = Cfg().Bool(key, def);
    RowSpec r; r.icon = icon; r.title = title; r.desc = desc; r.toggle = on ? 1 : 0;
    r.onToggle = [key, on] { Cfg().SetBool(key, !on); Cfg().Save(); PowerSync(g_wnd); ApplyContextEffects(); InvalidateRect(g_wnd, nullptr, FALSE); };
    Row(c, r);
}

void PageClipboard(Ctx& c, const Cache&) {
    const bool on = ClipRecordingEnabled(), paused = Cfg().Bool(L"clipboard.paused", false) || PrivacyOn();
    if (PrivacyOn()) {
        Para(c, arabicUi ? L"\xE72E  وضع الخصوصية مفعّل — حفظ سجل الحافظة متوقف مؤقتاً."
                         : L"\xE72E  Privacy Mode is active — clipboard history recording is paused.", c.u.f.small, col::warn);
    }
    {
        RowSpec r; r.icon = L"\xE77F"; r.title = L"Keep a clipboard history";
        r.desc = L"What you copy is saved on this PC, encrypted for your Windows account. Programs that mark their content as private (password managers) and the programs on the exclusion list are skipped; that cannot cover every sensitive text.";
        r.chips.push_back({!on ? L"Off" : paused ? L"Paused" : L"Recording", !on ? col::faint : paused ? col::warn : col::ok});
        r.toggle = on ? 1 : 0;
        r.onToggle = [on] {
            if (!on && !Confirm(L"Keep a history of what you copy?\n\nIt is saved on this PC, encrypted for your Windows account, until it is cleaned. Text you copy can be sensitive. You can pause, clean or turn it off at any time.", L"Clipboard history", false)) return;
            Cfg().SetBool(L"clipboard.enabled", !on); Cfg().Save();
            if (!on) ClipStore().Load();
            PowerSync(g_wnd); InvalidateRect(g_wnd, nullptr, FALSE);
        };
        Row(c, r);
    }
    PowerToggleRow(c, L"\xE721", L"Quick Bar shortcut: Ctrl + Shift + Space", L"Search the history and AnkhCore commands from any program. While this is on, other programs do not receive this shortcut.", L"quickbar.hotkey", false);
    if (Cfg().Bool(L"quickbar.hotkey", false) && !g_quickBarHotkeyOn && !g_selftest) Para(c, L"Windows refused the shortcut: another program already uses Ctrl + Shift + Space.", c.u.f.small, col::warn);
    Buttons(c, {{L"Open Quick Bar", Btn::Primary, true, [] { OpenGlobalQuickBar(); }}});
    if (!on) return;
    if (ClipStore().Unreadable()) { Para(c, L"A saved history exists that this Windows account cannot open. It is left untouched and nothing new is recorded.", c.u.f.small, col::err); return; }
    PowerToggleRow(c, L"\xEB9F", L"Also keep copied pictures", L"Screenshots and copied images, up to 200 MB in total.", L"clipboard.captureImages", true);
    auto days = [&](const wchar_t* label, const wchar_t* key) {
        const int cur = Cfg().Int(key, 30, 0, 3650);
        std::vector<ChipOpt> v;
        for (const auto& o : std::initializer_list<std::pair<const wchar_t*, int>>{{L"7 days", 7}, {L"30 days", 30}, {L"90 days", 90}, {L"180 days", 180}, {L"Until I clean it", 0}})
            v.push_back({o.first, cur == o.second, [key, d = o.second] { Cfg().SetInt(key, d); Cfg().Save(); ClipStore().RunAutoCleanup(ClipNowUnixSec(), ClipboardPolicyFromCfg()); InvalidateRect(g_wnd, nullptr, FALSE); }});
        Chips(c, label, v);
    };
    days(L"Keep text for", L"clipboard.textRetentionDays");
    days(L"Keep pictures", L"clipboard.imageRetentionDays");
    auto ask = [](const wchar_t* what, ClipboardClearMode mode) {
        if (!Confirm(std::wstring(what) + L" Pinned items stay. This cannot be undone.", L"Clean the history", true)) return;
        const size_t n = ClipStore().ClearManual(mode, ClipNowUnixSec(), 30);
        AddToast(L"Removed " + std::to_wstring(n) + L" item(s)", col::ok, 0);
        InvalidateRect(g_wnd, nullptr, FALSE);
    };
    Buttons(c, {{paused ? L"Resume recording" : L"Pause recording", paused ? Btn::Primary : Btn::Secondary, true, [] { ToggleClipboardPause(); }},
                {L"Excluded programs\x2026", Btn::Secondary, true, [] {
                    std::wstring t = Cfg().Str(L"clipboard.blacklist", kDefaultClipboardBlacklist);
                    if (PromptText(L"Excluded programs", L"Program file names, separated by commas. Nothing copied from them is saved.", t)) { Cfg().SetStr(L"clipboard.blacklist", t); Cfg().Save(); } }},
                {L"Clean older than 30 days", Btn::Secondary, true, [ask] { ask(L"Remove items older than 30 days?", ClipboardClearMode::UnpinnedOlderThanDays); }},
                {L"Clean all", Btn::Danger, true, [ask] { ask(L"Remove the whole history?", ClipboardClearMode::UnpinnedAll); }}});

    const auto st = ClipStore().Stats();
    Section(c, L"History", std::to_wstring(st.totalItems) + L" saved  \x00B7  " + std::to_wstring(st.pinnedItems) + L" pinned  \x00B7  " + std::to_wstring(st.imageItems) + L" pictures (" + FormatBytes(st.totalImageBytes) + L")");
    auto filter = [](const wchar_t* label, int kind, bool pinned) {
        return ChipOpt{label, g_clipKindFilter == kind && g_clipPinnedOnly == pinned, [kind, pinned] { g_clipKindFilter = kind; g_clipPinnedOnly = pinned; g_clipShown = 40; InvalidateRect(g_wnd, nullptr, FALSE); }};
    };
    Chips(c, L"Show", {filter(L"All", -1, false), filter(L"Pinned", -1, true), filter(L"Text", static_cast<int>(ClipboardKind::Text), false), filter(L"Links", static_cast<int>(ClipboardKind::Url), false),
                       filter(L"Pictures", static_cast<int>(ClipboardKind::Image), false)});
    std::vector<BtnSpec> search = {{g_clipQuery.empty() ? L"Search\x2026" : L"Search: " + g_clipQuery.substr(0, 40), Btn::Secondary, true, [] { std::wstring q = g_clipQuery; if (PromptText(L"Search the history", L"Words to look for.", q)) { g_clipQuery = q; g_clipShown = 40; InvalidateRect(g_wnd, nullptr, FALSE); } }}};
    if (!g_clipQuery.empty()) search.push_back({L"Clear search", Btn::Ghost, true, [] { g_clipQuery.clear(); InvalidateRect(g_wnd, nullptr, FALSE); }});
    Buttons(c, search);
    const auto items = ClipStore().Search(g_clipQuery, g_clipKindFilter, g_clipPinnedOnly, static_cast<size_t>(g_clipShown) + 1);
    if (items.empty()) { StatePanel(c, L"\xE77F", L"Nothing to show", L"Copied text, links and pictures appear here."); return; }
    for (size_t i = 0; i < items.size() && i < static_cast<size_t>(g_clipShown); ++i) {
        const ClipboardEntry it = items[i];
        RowSpec r;
        r.icon = it.kind == ClipboardKind::Image ? L"\xEB9F" : it.kind == ClipboardKind::Url ? L"\xE71B" : L"\xE77F";
        r.title = it.preview.empty() ? L"(empty)" : it.preview;
        r.desc = (it.sourceApp.empty() ? std::wstring(L"Unknown program") : it.sourceApp) + (it.copyCount > 1 ? L"  \x00B7  copied " + std::to_wstring(it.copyCount) + L" times" : L"");
        if (it.pinned) r.chips.push_back({L"Pinned", col::accent});
        r.buttons = {{L"Copy", Btn::Primary, true, [it] {
                          const bool ok = it.kind == ClipboardKind::Image ? ClipWritePngWithGuard(g_wnd, ClipStore().ImageBytes(it), &g_clipListener) : ClipWriteTextWithGuard(g_wnd, it.text, &g_clipListener);
                          AddToast(ok ? L"Copied" : L"Could not copy it (the clipboard was busy or the item cannot be read).", ok ? col::ok : col::err, 0); }},
                     {it.pinned ? L"Unpin" : L"Pin", Btn::Secondary, true, [it] { ClipStore().SetPinned(it.id, !it.pinned); InvalidateRect(g_wnd, nullptr, FALSE); }},
                     {L"Delete", Btn::Ghost, true, [it] { ClipStore().DeleteItem(it.id); InvalidateRect(g_wnd, nullptr, FALSE); }}};
        Row(c, r);
    }
    if (items.size() > static_cast<size_t>(g_clipShown)) Buttons(c, {{L"Show more", Btn::Secondary, true, [] { g_clipShown += 40; InvalidateRect(g_wnd, nullptr, FALSE); }}});
}

void PageContextProfiles(Ctx& c, const Cache&) {
    ProfilesSection(c);   // 3.9.0: work profiles
    const ContextMode cur = CtxEngine().Active();
    const bool locked = CtxEngine().IsManualLocked(), autoOn = Cfg().Bool(L"context.auto", false);
    Section(c, L"Context profiles", L"A profile for gaming, for battery and for work. It changes only what is listed below. Fan settings are never changed.");
    PowerToggleRow(c, L"\xE7F4", L"Switch profiles automatically", L"Checked every 2 seconds. Silent and Streaming apply on detection. Other changes take 8 seconds. Lock Streaming manually to keep it active across programs.", L"context.auto", false);
    auto pick = [&](const wchar_t* label, ContextMode m) { return ChipOpt{label, locked && cur == m, [m] { CtxEngine().SetManualLock(true, m); ApplyContextEffects(); if (m == ContextMode::Focus) StartFocusWorkspace(); InvalidateRect(g_wnd, nullptr, FALSE); }}; };
    Chips(c, L"Profile", {ChipOpt{autoOn ? L"Automatic" : L"None", !locked, [] { CtxEngine().SetManualLock(false, ContextMode::Default); if (!Cfg().Bool(L"context.auto", false)) CtxEngine() = ContextEngine(); ApplyContextEffects(); InvalidateRect(g_wnd, nullptr, FALSE); }},
                          pick(L"Gaming", ContextMode::Gaming), pick(L"Battery Saver", ContextMode::Battery), pick(L"Focus", ContextMode::Focus)});
    Chips(c, L"Media", {pick(L"Creative", ContextMode::Creative), pick(L"Streaming", ContextMode::Streaming), pick(L"Cinema", ContextMode::Cinema)});
    Chips(c, L"Other", {pick(L"Silent", ContextMode::Silent), pick(L"Custom", ContextMode::Custom)});
    { RowSpec r; r.icon = L"\xE9D9"; r.title = std::wstring(L"Now: ") + ContextModeName(cur); r.desc = locked ? L"Chosen by you; it stays until you pick another." : autoOn ? L"Chosen automatically." : L"Automatic switching is off."; Row(c, r); }
    Section(c, L"Media profiles", L"Creative reduces motion. Cinema also silences normal AnkhCore alerts. Streaming pauses clipboard history and silences normal alerts. Silent does all three. These settings do not hide your screen or silence Windows.");
    Section(c, L"Custom profile", L"With automatic switching on, these programs take priority over full screen and battery rules.");
    PowerToggleRow(c, L"\xE72E", L"Pause clipboard history", L"While Custom is active.", L"context.customPause", false);
    PowerToggleRow(c, L"\xE7ED", L"Silence normal alerts", L"Errors are still shown.", L"context.customQuiet", true);
    PowerToggleRow(c, L"\xEBA6", L"Reduce motion", L"Use calmer AnkhCore animations.", L"context.customCalm", false);
    PowerToggleRow(c, L"\xE823", L"Daily Custom schedule", L"Needs automatic switching. Uses local time, including overnight ranges. A manually locked profile wins.", L"context.daily", false);
    const std::wstring start = Cfg().Str(L"context.start", L"22:00"), end = Cfg().Str(L"context.end", L"07:00");
    Buttons(c, {{L"Edit hours  " + start + L" - " + end, Btn::Secondary, true, [start,end] {
        std::wstring t = start + L"-" + end;
        if (g_selftest || !PromptText(L"Daily Custom profile", L"Enter 24-hour time, e.g. 22:00-07:00", t)) return;
        if (t.size() != 11 || t[5]!=L'-' || ProfileMinute(t.substr(0,5)) < 0 || ProfileMinute(t.substr(6)) < 0 || t.substr(0,5)==t.substr(6)) {
            AddToast(L"Choose two different valid times.", col::warn, 0); return;
        }
        Cfg().SetStr(L"context.start", t.substr(0,5)); Cfg().SetStr(L"context.end", t.substr(6)); Cfg().Save();
        InvalidateRect(g_wnd, nullptr, FALSE);
    }}});
    Section(c, L"What a profile does");
    PowerToggleRow(c, L"\xEBA6", L"Gaming: reduce motion", L"Reduce AnkhCore animation work during play.", L"context.calmGaming", false);
    PowerToggleRow(c, L"\xE7ED", L"Battery Saver: silence normal alerts", L"Errors remain visible.", L"context.quietBattery", false);
    PowerToggleRow(c, L"\xE72E", L"Gaming: pause the clipboard history", L"Nothing is recorded while Gaming is active.", L"context.pauseClipboard", true);
    PowerToggleRow(c, L"\xE7ED", L"Gaming and Focus: no pop-up messages", L"AnkhCore's own pop-ups are held back. Errors are always shown.", L"context.quietToasts", true);
    PowerToggleRow(c, L"\xEBA6", L"Battery Saver: calmer motion", L"AnkhCore's animations are reduced.", L"context.calmOnBattery", true);
    auto list = [](const wchar_t* label, const wchar_t* key, const std::wstring& def) {
        return BtnSpec{label, Btn::Secondary, true, [key, def, label] { std::wstring t = Cfg().Str(key, def); if (PromptText(label, L"Program file names, separated by commas.", t)) { Cfg().SetStr(key, t); Cfg().Save(); InvalidateRect(g_wnd, nullptr, FALSE); } }};
    };
    Section(c, L"Automatic program rules", L"Manual lock wins. Silent and Streaming take priority over Custom, then fullscreen Cinema, Creative, Gaming, Battery and Focus. Rules use the foreground program only.");
    Buttons(c, {list(L"Creative programs...", L"context.creativeExes", L""), list(L"Cinema players...", L"context.cinemaExes", L"")});
    Buttons(c, {list(L"Streaming programs...", L"context.streamingExes", L""), list(L"Silent programs...", L"context.silentExes", L"")});
    Buttons(c, {list(L"Custom programs...", L"context.customExes", L"")});
    Buttons(c, {list(L"Games\x2026", L"context.gamingExes", ContextRuleConfig{}.gamingExes), list(L"Work programs\x2026", L"context.focusExes", ContextRuleConfig{}.focusExes)});
}

void PageStorageRadar(Ctx& c, const Cache&) {
    Section(c, L"Storage radar", L"Measures the folders that usually grow (caches, temporary files and the like) and compares them with the previous scan, to show why the system drive filled up. Nothing is deleted here.");
    Buttons(c, {{L"Scan and compare", Btn::Primary, !g_busy, [] { ScanStorageRadar(); }}, {L"Open System Care", Btn::Secondary, true, [] { NavGo(PSystemCare); }}});
    std::lock_guard<std::mutex> l(g_powerMx);
    if (g_radarGrowth.empty()) { StatePanel(c, L"\xEDA2", L"No scan in this session yet", L"The first scan records a starting point. Changes show from the second scan on."); return; }
    if (!g_radarCompared) Para(c, L"This was the first scan: it is the starting point.", c.u.f.small, col::sub);
    for (const auto& d : g_radarGrowth) {
        RowSpec r; r.icon = L"\xE8B7"; r.title = d.path;
        r.desc = d.category + L"  \x00B7  now " + FormatBytes(d.newBytes);
        if (g_radarCompared) { r.right = (d.deltaBytes >= 0 ? L"+" : L"-") + FormatBytes(static_cast<uint64_t>(d.deltaBytes >= 0 ? d.deltaBytes : -d.deltaBytes)); r.rightColor = d.deltaBytes > (256LL << 20) ? col::warn : col::accent; }
        Row(c, r);
    }
}

// The bridge sends only a local workspace identifier. The user chooses what to save or open inside Thoth.
void OpenWorkspaceTabs(const WorkspaceProfile& ws) {
    if (TestGuard(L"Workspace tabs")) return;
    const auto key = std::to_string(ws.id) + "-" + std::to_string(ws.createdAt);
    const auto h = g_wnd;
    std::thread([key,h] {
        const auto browser = ak::BrowserVoiceBrowser();
        std::string reply;
        const bool ok = !browser.empty() && ak::BrowserSend(browser, "{\"type\":\"toolkit\",\"id\":\"ws" +
            std::to_string(GetTickCount64()) + "\",\"command\":\"workspace-tabs\",\"workspace\":\"" + key + "\"}",
            reply, {}, 6000) && reply.find("\"ok\":true") != std::string::npos;
        auto message = new std::wstring(ok ? L"Workspace tabs opened in " + Utf8ToW(browser) :
            L"Open a browser with Thoth 0.8.5 or newer and try again.");
        if (!PostMessageW(h, WM_RESNOTE, ok ? 0 : 1, reinterpret_cast<LPARAM>(message))) delete message;
    }).detach();
}
void PageWorkspaces(Ctx& c, const Cache&) {
    Section(c, L"Workspaces", L"Save the programs that are open now and open them again later in one click. Programs already running are left alone; window positions are not moved. They open with your normal rights, never as administrator.");
    Buttons(c, {{L"Save the open programs\x2026", Btn::Primary, true, [] { std::wstring name = L"My work"; if (PromptText(L"Save workspace", L"A name for it.", name)) SaveWorkspaceNow(name); }}});
    Para(c, L"Tabs opens a connected browser to save or reopen a window in Thoth. Addresses stay in that browser. Deleting a workspace leaves its saved sessions in Thoth.", c.u.f.small, col::sub);
    const auto list = WsStore().LoadAll();
    if (list.empty()) { StatePanel(c, L"\xE737", L"No saved workspaces", L"Open the programs you work with, then save them."); return; }
    for (const auto& ws : list) {
        std::wstring names;
        for (const auto& a : ws.apps) { if (!names.empty()) names += L", "; names += a.exeName; if (names.size() > 140) { names += L"\x2026"; break; } }
        RowSpec r; r.icon = L"\xE737"; r.title = ws.name; r.desc = names;
        r.chips.push_back({std::to_wstring(ws.apps.size()) + L" program(s)", col::sub});
        r.buttons = {{L"Open", Btn::Primary, true, [ws] {
                          if (TestGuard(L"Open workspace")) return;
                          int running = 0, failed = 0;
                          const int n = WorkspaceStore::RestoreProfile(ws, &running, &failed);
                          AddToast(L"Opened " + std::to_wstring(n) + L", already running " + std::to_wstring(running) + (failed ? L", could not open " + std::to_wstring(failed) : L""), failed ? col::warn : col::ok, 0); }},
                     {L"Tabs", Btn::Secondary, true, [ws] { OpenWorkspaceTabs(ws); }},
                     {L"Delete", Btn::Secondary, true, [id = ws.id] { if (Confirm(L"Delete this workspace?", L"Delete workspace", true)) { WsStore().DeleteProfile(id); InvalidateRect(g_wnd, nullptr, FALSE); } }}};
        Row(c, r);
        const auto key = WorkSelection(ws);
        const bool linked = Cfg().Str(L"context.workSelection",L"") == key;
        Buttons(c, {{linked ? L"Unlink from Focus" : L"Offer when I select Focus", Btn::Secondary, true, [key,linked] {
            Cfg().SetStr(L"context.workSelection", linked ? L"" : key); Cfg().Save();
            InvalidateRect(g_wnd,nullptr,FALSE);
        }}});
    }
}

void PageWatchdog(Ctx& c, const Cache&) {
    Section(c, L"Startup watchdog", L"Compares what starts with Windows (the Run registry keys and the Startup folders) with the list you accepted, and shows what was added. It checks when you press the button. Scheduled tasks and services are not covered.");
    Buttons(c, {{L"Check now", Btn::Primary, true, [] { g_wdDiff = WdStore().CheckAgainstBaseline(WatchdogProbeLive()); g_wdChecked = true; InvalidateRect(g_wnd, nullptr, FALSE); }},
                {L"Accept the current list", Btn::Secondary, true, [] {
                    if (!Confirm(L"Accept everything that starts with Windows now as the known list?", L"Startup watchdog", false)) return;
                    WdStore().SaveBaseline(WatchdogProbeLive()); g_wdDiff = {}; g_wdChecked = true; InvalidateRect(g_wnd, nullptr, FALSE); }},
                {L"Manage startup programs", Btn::Secondary, true, [] { NavGo(PStartup); }}});
    if (g_wdDiff.added.empty()) {
        StatePanel(c, L"\xE72E", g_wdChecked ? L"Nothing new" : L"Not checked yet", g_wdChecked ? L"No additions compared with the accepted list. The first check only records that list." : L"Press Check now.");
        return;
    }
    for (const auto& e : g_wdDiff.added) {
        RowSpec r; r.icon = L"\xE7BA"; r.title = e.name; r.desc = e.source + L"  \x00B7  " + e.command; r.chips.push_back({L"New", col::warn});
        Row(c, r);
    }
}
