// eng_profiles.h - 3.9.0: work profiles (Gaming, Development, Content Creation, Maintenance, Silent), the pure part.
//
// A profile is a short, visible list of AnkhCore's own settings: which cards the Dashboard shows, and how much Anubis speaks up. Nothing else.
// It never touches fans, security, services, processes or Windows settings, and it never applies by itself: the person sees the exact list of
// changes, confirms, and can undo it (the previous values are kept). The keys it may write are a closed list, checked by a test.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "dash_model.h"

namespace ak {

struct ProfileSetting { std::wstring key; wchar_t type = L'b'; std::wstring value; std::wstring label; };   // type: b bool ("1"/"0"), s string
struct WorkProfile { std::wstring id, name, summary; std::vector<ProfileSetting> set; };
struct ProfileChange { std::wstring key; wchar_t type = L'b'; std::wstring from, to, label; };

// The only settings a profile may write.
inline bool ProfileKeyAllowed(const std::wstring& k) {
    static const wchar_t* const ok[] = {L"dashboard.board", L"dashboard.boardOn", L"anubis.proactive", L"watch.ram", L"watch.disk", L"watch.temp", L"watch.hung", L"watch.service"};
    for (const wchar_t* o : ok) if (k == o) return true;
    return false;
}

inline const std::vector<WorkProfile>& WorkProfiles() {
    static const std::vector<WorkProfile> v = [] {
        auto board = [](std::vector<DashItem> items) { return ProfileSetting{L"dashboard.board", L's', DashBoardText(items), L"Dashboard cards"}; };
        auto on = [](const wchar_t* key, bool b, const wchar_t* label) { return ProfileSetting{key, L'b', b ? L"1" : L"0", label}; };
        std::vector<WorkProfile> p;
        p.push_back({L"gaming", L"Gaming", L"Game boost: high performance, Game Mode, no pop-ups, background work paused. Readings first. Anubis does not speak about background programs or services while you play; memory, drive and temperature alerts stay on.",
                     {board({{DbTelemetry, 2}, {DbCircle, 1}, {DbMonitors, 3}, {DbAnubis, 3}}), on(L"dashboard.boardOn", true, L"Use the widget Dashboard"), on(L"watch.hung", false, L"Watch: programs that do not answer"), on(L"watch.service", false, L"Watch: Windows services")}});
        p.push_back({L"development", L"Development", L"Anubis and the quick workspace up front, with the live readings and the slow-PC check beside them.",
                     {board({{DbAnubis, 2}, {DbCircle, 1}, {DbQuick, 1}, {DbTelemetry, 2}, {DbDetective, 2}, {DbMonitors, 3}}), on(L"dashboard.boardOn", true, L"Use the widget Dashboard"), on(L"anubis.proactive", true, L"Anubis speaks up on his own")}});
        p.push_back({L"creation", L"Content creation", L"Studio tools, connected devices and the readings that matter while rendering or editing.",
                     {board({{DbStudio, 1}, {DbDevices, 2}, {DbTelemetry, 2}, {DbCircle, 1}, {DbAnubis, 3}, {DbMonitors, 3}}), on(L"dashboard.boardOn", true, L"Use the widget Dashboard"), on(L"watch.temp", true, L"Watch: CPU temperature"), on(L"watch.ram", true, L"Watch: memory")}});
        p.push_back({L"maintenance", L"Maintenance", L"The scan, the slow-PC check and Anubis in front; every Watch item on.",
                     {board({{DbHealth, 1}, {DbDetective, 2}, {DbAnubis, 2}, {DbQuick, 1}, {DbDevices, 2}, {DbMonitors, 3}}), on(L"dashboard.boardOn", true, L"Use the widget Dashboard"), on(L"anubis.proactive", true, L"Anubis speaks up on his own"),
                      on(L"watch.ram", true, L"Watch: memory"), on(L"watch.disk", true, L"Watch: drive space"), on(L"watch.temp", true, L"Watch: CPU temperature"), on(L"watch.hung", true, L"Watch: programs that do not answer"), on(L"watch.service", true, L"Watch: Windows services")}});
        p.push_back({L"silent", L"Silent", L"A quiet Dashboard, and Anubis does not pop up cards by himself. Readings still update; nothing is hidden from the pages.",
                     {board({{DbTelemetry, 2}, {DbCircle, 1}}), on(L"dashboard.boardOn", true, L"Use the widget Dashboard"), on(L"anubis.proactive", false, L"Anubis speaks up on his own")}});
        return p;
    }();
    return v;
}
inline const WorkProfile* WorkProfileById(const std::wstring& id) { for (const auto& p : WorkProfiles()) if (p.id == id) return &p; return nullptr; }

// What would change: only the settings whose value differs from what is there now. `read(key, type)` returns the current value as text.
inline std::vector<ProfileChange> ProfilePlan(const WorkProfile& p, const std::function<std::wstring(const std::wstring&, wchar_t)>& read) {
    std::vector<ProfileChange> out;
    for (const auto& s : p.set) {
        if (!ProfileKeyAllowed(s.key)) continue;
        const std::wstring now = read(s.key, s.type);
        if (now != s.value) out.push_back({s.key, s.type, now, s.value, s.label});
    }
    return out;
}
// The way back: "key=old|key=old" (values never contain | or =).
inline std::wstring ProfileUndoText(const std::vector<ProfileChange>& ch) {
    std::wstring t; for (const auto& c : ch) { if (!t.empty()) t += L"|"; t += c.key + L"=" + c.from; }
    return t;
}
struct ProfileUndoItem { std::wstring key, value; };
inline std::vector<ProfileUndoItem> ProfileUndoParse(const std::wstring& t) {
    std::vector<ProfileUndoItem> v; size_t at = 0;
    while (at <= t.size() && !t.empty()) {
        size_t end = t.find(L'|', at); if (end == std::wstring::npos) end = t.size();
        const std::wstring part = t.substr(at, end - at); at = end + 1;
        const size_t eq = part.find(L'=');
        if (eq != std::wstring::npos && eq > 0 && ProfileKeyAllowed(part.substr(0, eq))) v.push_back({part.substr(0, eq), part.substr(eq + 1)});
        if (end >= t.size()) break;
    }
    return v;
}

}  // namespace ak
