// profiles_live.h - 3.9.0: work profiles, the live part: read and write the few settings a profile may touch, ask first, keep the way back.
// The list and the rules are in eng_profiles.h (tested). Included from app.cpp before the context-profile page that shows it.
#pragma once
#include "eng_profiles.h"
#include "game_boost.h"

inline std::wstring ProfileRead(const std::wstring& key, wchar_t type) {
    if (type == L's') return Cfg().Str(key, L"");
    const bool def = key == L"dashboard.boardOn" ? (ActiveTheme().layout == ThemeLayout::AetherTopDock || ActiveTheme().layout == ThemeLayout::VersaIsland) : true;
    return Cfg().Bool(key, def) ? L"1" : L"0";
}
inline void ProfileWrite(const std::wstring& key, wchar_t type, const std::wstring& value) {
    if (!ak::ProfileKeyAllowed(key)) return;
    if (type == L's') Cfg().SetStr(key, value); else Cfg().SetBool(key, value == L"1");
}
inline wchar_t ProfileTypeOf(const std::wstring& key) { return key == L"dashboard.board" ? L's' : L'b'; }

inline void ProfileUndo();
inline void ProfileApply(const std::wstring& id) {
    const ak::WorkProfile* p = ak::WorkProfileById(id);
    if (!p || TestGuard(L"Apply a work profile")) return;
    if (id == L"gaming" && GameBoostActive()) { ProfileUndo(); return; }
    const auto plan = ak::ProfilePlan(*p, ProfileRead);
    const bool boost = id == L"gaming";
    const bool noChanges = !boost && plan.empty();
    std::wstring what = L"The " + p->name + L" profile will change these AnkhCore settings:\n";
    for (const auto& c : plan) what += L"\n\x2022 " + c.label;
    if (boost) {
        std::wstring names; int n = 0;
        for (const auto& app : BoostHeavyApps()) if (!BoostKept(app.exe) && ++n <= 10) names += (names.empty() ? L"" : L", ") + app.exe;
        what = L"Game Mode will:\n\n\x2022 Close the Sidebar\n\x2022 Close heavy background programs" + (names.empty() ? std::wstring() : L": " + names) +
               L"\n\x2022 Pause background services (updates, indexing, printing and the like)" +
               (Cfg().Bool(L"boost.pauseMods", true) ? std::wstring(L"\n\x2022 Pause the visual mods (Explorer light, window animations, wobbly windows, mouse trail)") : std::wstring()) +
               L"\n\x2022 High performance, Windows Game Mode, no pop-ups"
               L"\n\nSave your work first. Press the game button again and everything comes back."
               L"\nTo keep a program open: Context profiles page. This is asked once.";
    }
    else what += L"\n\nNothing else is touched: no fan, security, service or Windows setting. You can undo it right after.";
    if (!noChanges && !(boost && Cfg().Bool(L"boost.asked", false)) && !Confirm(what, L"Apply")) return;
    if (boost) {
        GameBoostStart();
        if (!GameBoostActive()) {
            AddToast(L"Game Mode could not start. See Activity for details.", col::warn, 0);
            return;
        }
        Cfg().SetBool(L"boost.asked", true);
    } else {
        GameBoostStop();
        if (GameBoostActive()) { AddToast(L"Game Mode restore is incomplete. Use the game button to retry.", col::warn, 0); return; }
        if (noChanges) {
            AddToast(p->name + L" is already how things are set.", col::accent, 0);
            Cfg().SetStr(L"profile.active", id);
            Cfg().Save();
            InvalidateRect(g_wnd, nullptr, FALSE);
            return;
        }
    }
    Cfg().SetStr(L"profile.undo", ak::ProfileUndoText(plan));
    Cfg().SetStr(L"profile.undoName", p->name);
    for (const auto& c : plan) ProfileWrite(c.key, c.type, c.to);
    Cfg().SetStr(L"profile.active", id);
    Cfg().Save();
    ActNote(L"profile_apply", true, p->name + L": " + std::to_wstring(plan.size()) + L" setting(s) changed");
    AddToast(boost ? std::wstring(L"Game Mode on. Press the game button again to go back.") : p->name + L" profile applied.", col::accent, 0);
    InvalidateRect(g_wnd, nullptr, FALSE);
}
inline bool ProfileCanUndo() { return !Cfg().Str(L"profile.undo", L"").empty() || GameBoostActive(); }
inline void ProfileUndo() {
    if (TestGuard(L"Undo a work profile")) return;
    GameBoostStop();
    if (GameBoostActive()) { AddToast(L"Game Mode restore is incomplete. Press the game button to retry.", col::warn, 0); return; }
    for (const auto& u : ak::ProfileUndoParse(Cfg().Str(L"profile.undo", L""))) ProfileWrite(u.key, ProfileTypeOf(u.key), u.value);
    Cfg().SetStr(L"profile.undo", L""); Cfg().SetStr(L"profile.undoName", L""); Cfg().SetStr(L"profile.active", L"");
    Cfg().Save();
    AddToast(L"The settings are back as they were.", col::accent, 0);
    InvalidateRect(g_wnd, nullptr, FALSE);
}

// The section on the Context profiles page.
inline void ProfilesSection(Ctx& c) {
    Section(c, L"Work profiles", L"Gaming, Development, Content creation, Maintenance and Silent. A profile sets which Dashboard cards show and how much Anubis speaks up; Gaming also boosts the PC. You see the exact list and confirm first; fans and security are never changed, and you can undo it.");
    const std::wstring active = Cfg().Str(L"profile.active", L"");
    for (const auto& p : ak::WorkProfiles()) {
        const std::wstring id = p.id;
        RowSpec r; r.icon = id == L"gaming" ? L"\xE7FC" : id == L"development" ? L"\xE943" : id == L"creation" ? L"\xE70F" : id == L"maintenance" ? L"\xE90F" : L"\xE7ED";
        r.title = p.name + (active == id ? L"  (active)" : L""); r.desc = p.summary;
        const bool off = id == L"gaming" && GameBoostActive();
        r.buttons = {{off ? L"Turn off" : active == id ? L"Active" : L"Apply\x2026", active == id ? Btn::Secondary : Btn::Primary, off || active != id, [id] { ProfileApply(id); }}};
        Row(c, r);
    }
    if (ProfileCanUndo()) {
        RowSpec r; r.icon = L"\xE7A7"; r.title = L"Undo the last profile"; r.desc = L"Puts back what " + Cfg().Str(L"profile.undoName", L"the profile") + L" changed.";
        r.buttons = {{L"Undo", Btn::Secondary, true, [] { ProfileUndo(); }}};
        Row(c, r);
    }
    {   // 4.1.5.6 (owner): the visual mods pause for the game too
        RowSpec r; r.icon = L"\xE7FC"; r.title = L"Pause the visual mods while playing";
        r.desc = L"Explorer light, Anubis window animations, wobbly windows and the mouse trail switch off with Game Mode and come back after it.";
        r.toggle = Cfg().Bool(L"boost.pauseMods", true) ? 1 : 0;
        r.onToggle = [] { Cfg().SetBool(L"boost.pauseMods", !Cfg().Bool(L"boost.pauseMods", true)); Cfg().Save(); InvalidateRect(g_wnd, nullptr, FALSE); };
        Row(c, r);
    }
    Section(c, L"Game Mode: keep these open", L"Game Mode closes heavy background programs. Mark the ones it must leave alone. Launchers, voice chat, drivers and antivirus are always left alone.");
    static std::vector<BoostApp> s_apps; static ULONGLONG s_at = 0;
    if (!s_at || GetTickCount64() - s_at > 5000) { s_apps = BoostHeavyApps(); s_at = GetTickCount64(); }
    std::vector<std::wstring> names;
    for (const auto& a : s_apps) names.push_back(a.exe);
    const std::wstring kept = Cfg().Str(L"boost.keep", L"");
    for (size_t at = 0; (at = kept.find(L'|', at)) != std::wstring::npos;) {
        const size_t end = kept.find(L'|', at + 1); if (end == std::wstring::npos) break;
        const std::wstring exe = kept.substr(at + 1, end - at - 1); at = end + 1;
        if (!exe.empty() && std::find(names.begin(), names.end(), exe) == names.end()) names.push_back(exe);
    }
    if (names.empty()) Para(c, L"No heavy program is running now.", c.u.f.small, col::sub);
    for (const auto& exe : names) {
        const bool keep = BoostKept(exe);
        RowSpec r; r.icon = keep ? L"\xE72E" : L"\xE711"; r.title = exe; r.desc = keep ? L"Stays open in Game Mode." : L"Closed by Game Mode, reopened afterwards.";
        r.buttons = {{keep ? L"Let it close" : L"Keep open", keep ? Btn::Secondary : Btn::Primary, true, [exe, keep] { BoostKeep(exe, !keep); InvalidateRect(g_wnd, nullptr, FALSE); }}};
        Row(c, r);
    }
}
