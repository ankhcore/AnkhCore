// AnkhCore 2.9.5 (Task 3), values of 3.1.0: the default settings profile of a NEW installation.
// It is the portable part of the owner's settings (theme, glass, dashboard monitors, Sidebar, mini widget look, navigation layout) and nothing else:
// no user names, paths, displays, positions, device or hardware identifiers, no personal lists, and NO FAN SETTINGS (fan control stays the person's own choice).
// It is applied once, only when the settings file has no appearance or Sidebar values yet, and only to keys that are still missing.
// An existing user's settings are never touched; the marker "appearance.profile" is written either way so the decision is made once.
#pragma once
#include <cstdlib>
#include <string>
#include <vector>

namespace ak {

struct ProfileEntry { const wchar_t* key; char type; const wchar_t* value; };   // type: 'i' integer, 'b' boolean, 's' string

inline const std::vector<ProfileEntry>& AppearanceProfile() {
    static const std::vector<ProfileEntry> p = {
        // window look: theme and glass
        {L"appearance.theme", 's', L"aether-glass"}, {L"appearance.material", 'i', L"4"}, {L"appearance.tint", 'i', L"25"}, {L"appearance.blur", 'i', L"2"},
        {L"appearance.glow", 'i', L"2"}, {L"appearance.motion", 'i', L"0"}, {L"appearance.bgOpacity", 'i', L"19"}, {L"appearance.bgBlur", 'i', L"6"},
        {L"appearance.clearBg", 'i', L"0"}, {L"appearance.clearBlur", 'i', L"0"}, {L"appearance.clearFrost", 'i', L"0"}, {L"appearance.cardTint", 'i', L"20"},
        {L"appearance.cardColor", 'i', L"329743"}, {L"appearance.frostedOnBattery", 'b', L"false"}, {L"appearance.widgetGlass", 'b', L"false"},
        {L"appearance.glassDefaults28", 'b', L"true"}, {L"candy.bgBlur", 'i', L"0"}, {L"candy.bgOpacity", 'i', L"100"},
        // navigation layout
        {L"nav.layout", 'i', L"2"}, {L"nav.compact", 'b', L"false"}, {L"nav.open", 'i', L"-1"},
        {L"nav.hub", 'b', L"true"}, {L"nav.hubPos", 'i', L"1"}, {L"nav.hubSize", 'i', L"1"}, {L"nav.hubIcon", 'i', L"0"}, {L"nav.hubRingStyle", 'i', L"0"}, {L"nav.hubRingColor", 'i', L"0"}, {L"nav.hubThick", 'i', L"1"},
        {L"nav.hubGap", 'i', L"1"}, {L"nav.hubSpeed", 'i', L"1"}, {L"nav.hubRing", 's', L"0,2,4,6,7"}, {L"nav.hubChips", 's', L"0,2"}, {L"nav.hubChipsRight", 's', L"4,3"}, {L"nav.hubDia", 'i', L"80"}, {L"nav.hubClick", 'i', L"0"}, {L"nav.hubLock", 'b', L"false"}, {L"nav.hubHidden", 's', L""}, {L"nav.hubOrder", 's', L""}, {L"nav.hubPins", 's', L""},
        {L"appearance.inactive", 'i', L"0"}, {L"appearance.inactivePct", 'i', L"50"},
        // dashboard monitors (3.0.5)
        {L"dashboard.monitors", 'i', L"0"}, {L"dashboard.careAdded", 'b', L"true"}, {L"dashboard.layout", 's', L"0,0,3,2,2,-1,0;6,0,2,3,9,-1,0;10,3,2,3,-1,-1,1;3,0,3,4,9,-1,0;8,0,2,2,0,-1,1;0,2,3,2,1,-1,3;0,4,2,2,-1,-1,0;2,4,2,2,-1,-1,2;4,4,2,2,9,-1,0;6,3,2,3,9,-1,0;8,2,2,4,15,-1,0;10,0,2,3,12,-1,0;0,0,6,4,-1,-1,0;"},
        {L"dashboard.board", 's', L"7:2,5:1,0:1,1:1,4:1,2:1"}, {L"dashboard.boardOn", 'b', L"true"}, {L"dashboard.circular", 'b', L"true"}, {L"dashboard.caps", 's', L"1,3,5,7,0,2"}, {L"dashboard.anubisCard", 'b', L"true"}, {L"dashboard.monStyle", 'i', L"6"}, {L"dashboard.monCols", 'i', L"6"}, {L"dashboard.monPos", 'i', L"0"},
        {L"dashboard.cardShape", 'i', L"0"}, {L"dashboard.cardSize", 'i', L"1"}, {L"dashboard.colorMode", 'i', L"0"}, {L"dashboard.monOrder", 's', L""},
        // Sidebar: look and behaviour (not the display, the import marker or the previous layer)
        {L"sidebar.layout", 'i', L"2"}, {L"sidebar.levels", 's', L"cpu:2,gpu:1,mem:1,storage:1,net:2,fans:0"},
        {L"sidebar.styles", 's', L"cpu:3,gpu:3,mem:3,storage:3,net:3,fans:1"}, {L"sidebar.sections", 's', L"cpu,gpu,mem,storage,net,fans"},
        {L"sidebar.spacing", 'i', L"0"}, {L"sidebar.fontScale", 'i', L"100"}, {L"sidebar.width", 'i', L"200"}, {L"sidebar.heightPct", 'i', L"100"},
        {L"sidebar.valign", 'i', L"0"}, {L"sidebar.opacity", 'i', L"50"}, {L"sidebar.background", 'i', L"2"}, {L"sidebar.tint", 'i', L"90"}, {L"sidebar.cardOpacity", 'i', L"80"}, {L"sidebar.cardTint", 'i', L"80"},
        {L"sidebar.accent", 'i', L"44799"}, {L"sidebar.accent2", 'i', L"16747069"}, {L"sidebar.textColor", 'i', L"-1"}, {L"sidebar.tintColor", 'i', L"-1"},
        {L"sidebar.glow", 'i', L"1"}, {L"sidebar.animate", 'i', L"1"}, {L"sidebar.preset", 'i', L"0"}, {L"sidebar.enabled", 'b', L"true"},
        {L"sidebar.autoHide", 'i', L"1"}, {L"sidebar.clickThrough", 'b', L"true"}, {L"sidebar.locked", 'i', L"1"}, {L"sidebar.edge", 'i', L"1"},
        {L"sidebar.reserve", 'b', L"false"}, {L"sidebar.layer", 'i', L"3"},
        // Sidebar saved layouts
        {L"sidebar.profile.1", 's', L"sidebar.layout=1|sidebar.levels=cpu:2,gpu:1,mem:1,storage:1,net:2,fans:0|sidebar.styles=cpu:1,gpu:1,mem:1,storage:0,net:0,fans:1|sidebar.sections=cpu,gpu,mem,storage,net,fans|sidebar.spacing=1|sidebar.fontScale=100|sidebar.width=230|sidebar.heightPct=100|sidebar.valign=0|sidebar.opacity=80|sidebar.background=2|sidebar.tint=60|sidebar.accent=-1|sidebar.accent2=-1|sidebar.textColor=-1|sidebar.tintColor=-1|sidebar.glow=2|sidebar.animate=1"},
        {L"sidebar.profile.2", 's', L"sidebar.layout=1|sidebar.levels=cpu:2,gpu:1,mem:1,storage:1,net:2,fans:0|sidebar.styles=cpu:1,gpu:1,mem:1,storage:0,net:0,fans:1|sidebar.sections=cpu,gpu,mem,storage,net,fans|sidebar.spacing=1|sidebar.fontScale=100|sidebar.width=230|sidebar.heightPct=100|sidebar.valign=0|sidebar.opacity=80|sidebar.background=2|sidebar.tint=60|sidebar.accent=-1|sidebar.accent2=-1|sidebar.textColor=-1|sidebar.tintColor=-1|sidebar.glow=2|sidebar.animate=1"},
        {L"sidebar.profile.3", 's', L"sidebar.layout=1|sidebar.levels=cpu:2,gpu:1,mem:1,storage:1,net:2,fans:0|sidebar.styles=cpu:1,gpu:1,mem:1,storage:0,net:0,fans:1|sidebar.sections=cpu,gpu,mem,storage,net,fans|sidebar.spacing=1|sidebar.fontScale=100|sidebar.width=230|sidebar.heightPct=100|sidebar.valign=0|sidebar.opacity=80|sidebar.background=2|sidebar.tint=60|sidebar.accent=-1|sidebar.accent2=-1|sidebar.textColor=-1|sidebar.tintColor=-1|sidebar.glow=2|sidebar.animate=1"},
        // mini widget look (not its position, not whether it is on)
        {L"mini.accent", 'i', L"2282478"}, {L"mini.background", 'i', L"2"}, {L"mini.glow", 'i', L"2"}, {L"mini.graphs", 'b', L"true"},
        {L"mini.clickThrough", 'b', L"false"}, {L"mini.layer", 'i', L"1"}, {L"mini.layout", 'i', L"0"}, {L"mini.metrics", 'i', L"255"}, {L"mini.opacity", 'i', L"75"},
        {L"mini.scale", 'i', L"125"},
        // monitoring, alerts, wallpaper slideshow, backup choice, Windhawk page layout
        {L"alert.cpu.crit.enabled", 'b', L"true"}, {L"alert.cpu.crit.threshold", 'i', L"99"}, {L"alert.cpu.warn.threshold", 'i', L"93"},
        {L"monitor.historyMin", 'i', L"15"}, {L"monitor.intervalSec", 'i', L"1"}, {L"monitoring.autoStart", 'b', L"true"}, {L"profile.active", 'i', L"0"},
        {L"wallpaper.intervalMin", 'i', L"360"}, {L"wallpaper.shuffle", 'b', L"true"}, {L"backup.kind", 'i', L"1"},
        {L"wh.cat.effects", 'b', L"true"}, {L"wh.cat.explorer", 'b', L"true"}, {L"wh.cat.system", 'b', L"true"}, {L"wh.cat.taskbar", 'b', L"true"}, {L"wh.cat.transparency", 'b', L"true"},
    };
    return p;
}

inline bool StartsWithKey(const std::wstring& k, const wchar_t* prefix) { return k.rfind(prefix, 0) == 0; }

// A settings file is "fresh" when nobody has chosen any look yet (a 2.2 migration alone only brings wallpaper and similar values).
template <class Cfg> bool AppearanceSettingsAreFresh(Cfg& cfg) {
    // only a look the person chose counts as an existing user; monitoring, alert and slideshow values (a 2.2 migration brings some) do not
    for (const auto& e : AppearanceProfile()) if ((StartsWithKey(e.key, L"appearance.") || StartsWithKey(e.key, L"sidebar.") || StartsWithKey(e.key, L"mini.") || StartsWithKey(e.key, L"nav.")) && cfg.Has(e.key)) return false;
    return true;
}

// Returns how many values were written. 0 when the profile was decided before, or when this is an existing user's file.
template <class Cfg> int ApplyAppearanceProfileOnce(Cfg& cfg) {
    if (cfg.Has(L"appearance.profile")) return 0;
    const bool fresh = AppearanceSettingsAreFresh(cfg);
    int n = 0;
    if (fresh) {
        for (const auto& e : AppearanceProfile()) {
            if (cfg.Has(e.key)) continue;   // defaults never overwrite a value that exists
            if (e.type == 'b') cfg.SetBool(e.key, std::wstring(e.value) == L"true");
            else if (e.type == 's') cfg.SetStr(e.key, e.value);
            else cfg.SetInt(e.key, _wtoi(e.value));
            ++n;
        }
        // 4.2.5 (owner): a new install also has Anubis as the owner has him - witty, always speaking, Gemini's voice (with the person's own key)
        if (!cfg.Has(L"anubis.humor")) cfg.SetInt(L"anubis.humor", 2);
        if (!cfg.Has(L"anubis.voice")) cfg.SetInt(L"anubis.voice", 2);
        if (!cfg.Has(L"anubis.voiceProvider")) cfg.SetStr(L"anubis.voiceProvider", L"gemini");
    }
    cfg.SetStr(L"appearance.profile", fresh ? L"4.0-new-install" : L"4.0-existing-kept");
    return n;
}

// "Restore default appearance": the window look of the profile is written again over whatever is there. Navigation, Sidebar and widgets are not touched.
template <class Cfg> void RestoreDefaultAppearanceValues(Cfg& cfg) {
    for (const auto& e : AppearanceProfile()) {
        if (!StartsWithKey(e.key, L"appearance.") && !StartsWithKey(e.key, L"candy.")) continue;
        if (e.type == 'b') cfg.SetBool(e.key, std::wstring(e.value) == L"true");
        else if (e.type == 's') cfg.SetStr(e.key, e.value);
        else cfg.SetInt(e.key, _wtoi(e.value));
    }
}

}  // namespace ak
