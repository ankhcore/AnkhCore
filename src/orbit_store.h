// AnkhCore Quick Orbit — atomic JSON persistence & migration-safe store (%APPDATA%\AnkhCore\quick_orbit.json).
#pragma once
#include "orbit_owner_default.h"
#include "orbit_model.h"
#include "json_min.h"
#include "settings.h"

namespace ak {

inline std::wstring OrbitJsonEsc(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 8);
    for (wchar_t c : s) {
        if (c == L'\\') out += L"\\\\";
        else if (c == L'"') out += L"\\\"";
        else if (c == L'\n') out += L"\\n";
        else if (c == L'\r') out += L"\\r";
        else if (c == L'\t') out += L"\\t";
        else out += c;
    }
    return out;
}

inline std::wstring OrbitConfigPath() {
    return kTestBuild ? DataDir() + L"\\quick_orbit.json" : KnownFolder(FOLDERID_RoamingAppData) + L"\\AnkhCore\\quick_orbit.json";
}

inline std::string OrbitSerializeConfig(const OrbitConfig& cfg) {
    std::wstring o = L"{\r\n";
    o += L"  \"version\": 1,\r\n";
    o += L"  \"enabled\": " + std::wstring(cfg.enabled ? L"true" : L"false") + L",\r\n";
    o += L"  \"triggerKind\": " + std::to_wstring(static_cast<int>(cfg.trigger.kind)) + L",\r\n";
    o += L"  \"triggerVk\": " + std::to_wstring(cfg.trigger.vk) + L",\r\n";
    o += L"  \"triggerMods\": " + std::to_wstring(cfg.trigger.mods) + L",\r\n";
    {   // 4.1.0.7: the extra shortcuts, "kind:vk:mods" separated by commas
        std::wstring m;
        for (const auto& t : cfg.moreTriggers) m += (m.empty() ? L"" : L",") + std::to_wstring(static_cast<int>(t.kind)) + L":" + std::to_wstring(t.vk) + L":" + std::to_wstring(t.mods);
        o += L"  \"moreTriggers\": \"" + m + L"\",\r\n";
    }
    o += L"  \"activationMode\": " + std::to_wstring(static_cast<int>(cfg.activationMode)) + L",\r\n";
    o += L"  \"activeProfileId\": \"" + OrbitJsonEsc(cfg.activeProfileId) + L"\",\r\n";
    o += L"  \"clampToScreen\": " + std::wstring(cfg.clampToScreen ? L"true" : L"false") + L",\r\n";
    o += L"  \"centerDeadzone\": " + std::to_wstring(cfg.centerDeadzone) + L",\r\n";
    o += L"  \"appearance\": {\r\n";
    o += L"    \"menuRadius\": " + std::to_wstring(cfg.appearance.menuRadius) + L",\r\n";
    o += L"    \"buttonSize\": " + std::to_wstring(cfg.appearance.buttonSize) + L",\r\n";
    o += L"    \"ringGap\": " + std::to_wstring(cfg.appearance.ringGap) + L",\r\n";
    o += L"    \"bgOpacity\": " + std::to_wstring(cfg.appearance.bgOpacity) + L",\r\n";
    o += L"    \"goldIntensity\": " + std::to_wstring(cfg.appearance.goldIntensity) + L",\r\n";
    o += L"    \"iconSize\": " + std::to_wstring(cfg.appearance.iconSize) + L",\r\n";
    o += L"    \"animSpeed\": " + std::to_wstring(cfg.appearance.animSpeed) + L",\r\n";
    o += L"    \"showLabels\": " + std::wstring(cfg.appearance.showLabels ? L"true" : L"false") + L",\r\n";
    o += L"    \"subtleRotation\": " + std::wstring(cfg.appearance.subtleRotation ? L"true" : L"false") + L"\r\n";
    o += L"  },\r\n";
    o += L"  \"actions\": [\r\n";
    for (size_t i = 0; i < cfg.actions.size(); ++i) {
        const auto& a = cfg.actions[i];
        o += L"    {\"id\": \"" + OrbitJsonEsc(a.id) + L"\", \"name\": \"" + OrbitJsonEsc(a.name) + L"\", \"desc\": \"" + OrbitJsonEsc(a.desc) +
             L"\", \"category\": \"" + OrbitJsonEsc(a.category) + L"\", \"icon\": \"" + OrbitJsonEsc(a.icon) +
             L"\", \"kind\": " + std::to_wstring(static_cast<int>(a.kind)) +
             L", \"target\": \"" + OrbitJsonEsc(a.target) + L"\", \"args\": \"" + OrbitJsonEsc(a.args) +
             L"\", \"vk\": " + std::to_wstring(a.vk) + L", \"mods\": " + std::to_wstring(a.mods) +
             L", \"pageId\": " + std::to_wstring(a.pageId) + L", \"builtIn\": " + (a.builtIn ? L"true" : L"false") + L"}";
        o += (i + 1 < cfg.actions.size()) ? L",\r\n" : L"\r\n";
    }
    o += L"  ],\r\n";
    o += L"  \"profiles\": [\r\n";
    for (size_t pi = 0; pi < cfg.profiles.size(); ++pi) {
        const auto& p = cfg.profiles[pi];
        o += L"    {\"id\": \"" + OrbitJsonEsc(p.id) + L"\", \"name\": \"" + OrbitJsonEsc(p.name) + L"\", \"rootMenuId\": \"" + OrbitJsonEsc(p.rootMenuId) + L"\", \"menus\": [\r\n";
        for (size_t mi = 0; mi < p.menus.size(); ++mi) {
            const auto& m = p.menus[mi];
            o += L"      {\"id\": \"" + OrbitJsonEsc(m.id) + L"\", \"name\": \"" + OrbitJsonEsc(m.name) + L"\", \"actionIds\": [";
            for (size_t ai = 0; ai < m.actionIds.size(); ++ai) {
                o += L"\"" + OrbitJsonEsc(m.actionIds[ai]) + L"\"";
                if (ai + 1 < m.actionIds.size()) o += L", ";
            }
            o += L"]}";
            o += (mi + 1 < p.menus.size()) ? L",\r\n" : L"\r\n";
        }
        o += L"    ]}";
        o += (pi + 1 < cfg.profiles.size()) ? L",\r\n" : L"\r\n";
    }
    o += L"  ]\r\n}\r\n";
    return WToUtf8(o);
}

inline bool OrbitDeserializeConfig(const std::string& utf8, OrbitConfig& out) {
    JVal root;
    if (!JsonParse(utf8, root) || !root.Is(JVal::Obj)) return false;
    OrbitConfig cfg = OrbitDefaultConfig();
    auto getBool = [](const JVal& obj, const char* k, bool def) {
        const JVal* v = obj.Get(k); return (v && v->Is(JVal::Bool)) ? v->b : def;
    };
    auto getInt = [](const JVal& obj, const char* k, int def, int lo, int hi) {
        const JVal* v = obj.Get(k);
        if (!v || !v->Is(JVal::Num)) return def;
        return std::clamp(static_cast<int>(v->n), lo, hi);
    };
    auto getStr = [](const JVal& obj, const char* k, const std::wstring& def) {
        const JVal* v = obj.Get(k); return (v && v->Is(JVal::Str)) ? Utf8ToW(v->s) : def;
    };
    cfg.enabled = getBool(root, "enabled", cfg.enabled);
    cfg.trigger.kind = static_cast<OrbitTriggerKind>(getInt(root, "triggerKind", static_cast<int>(cfg.trigger.kind), 0, 2));
    cfg.trigger.vk = static_cast<UINT>(getInt(root, "triggerVk", static_cast<int>(cfg.trigger.vk), 0, 255));
    cfg.trigger.mods = static_cast<UINT>(getInt(root, "triggerMods", static_cast<int>(cfg.trigger.mods), 0, 15));
    // 4.1.0.7 (owner): the middle button is the Orbit's own; the old Mouse 4 default becomes the middle button
    if (cfg.trigger.kind == OrbitTriggerKind::Mouse && cfg.trigger.vk == VK_XBUTTON1 && cfg.trigger.mods == 0) cfg.trigger.vk = VK_MBUTTON;
    {
        const std::wstring m = getStr(root, "moreTriggers", L"");
        size_t p = 0;
        while (p < m.size() && cfg.moreTriggers.size() < 7) {
            size_t e = m.find(L',', p); if (e == std::wstring::npos) e = m.size();
            int k = 0, v = 0, md = 0;
            if (swscanf_s(m.substr(p, e - p).c_str(), L"%d:%d:%d", &k, &v, &md) == 3 && k >= 1 && k <= 2 && v > 0 && v < 256)
                cfg.moreTriggers.push_back({static_cast<OrbitTriggerKind>(k), static_cast<UINT>(v), static_cast<UINT>(md & 15)});
            p = e + 1;
        }
    }
    cfg.activationMode = static_cast<OrbitActivationMode>(getInt(root, "activationMode", static_cast<int>(cfg.activationMode), 0, 2));
    cfg.activeProfileId = getStr(root, "activeProfileId", cfg.activeProfileId);
    cfg.clampToScreen = getBool(root, "clampToScreen", cfg.clampToScreen);
    cfg.centerDeadzone = getInt(root, "centerDeadzone", cfg.centerDeadzone, 10, 60);
    if (const JVal* ap = root.Get("appearance"); ap && ap->Is(JVal::Obj)) {
        cfg.appearance.menuRadius = getInt(*ap, "menuRadius", cfg.appearance.menuRadius, 50, 260);
        cfg.appearance.buttonSize = getInt(*ap, "buttonSize", cfg.appearance.buttonSize, 38, 84);
        cfg.appearance.ringGap = getInt(*ap, "ringGap", cfg.appearance.ringGap, 0, 40);
        cfg.appearance.bgOpacity = getInt(*ap, "bgOpacity", cfg.appearance.bgOpacity, 40, 100);
        cfg.appearance.goldIntensity = getInt(*ap, "goldIntensity", cfg.appearance.goldIntensity, 0, 100);
        cfg.appearance.iconSize = getInt(*ap, "iconSize", cfg.appearance.iconSize, 14, 32);
        cfg.appearance.animSpeed = getInt(*ap, "animSpeed", cfg.appearance.animSpeed, 50, 200);
        cfg.appearance.showLabels = getBool(*ap, "showLabels", cfg.appearance.showLabels);
        cfg.appearance.subtleRotation = getBool(*ap, "subtleRotation", cfg.appearance.subtleRotation);
    }
    if (const JVal* acts = root.Get("actions"); acts && acts->Is(JVal::Arr) && !acts->a.empty()) {
        std::vector<OrbitAction> parsed;
        for (const auto& item : acts->a) {
            if (!item.Is(JVal::Obj)) continue;
            OrbitAction a;
            a.id = getStr(item, "id", L"");
            if (a.id.empty()) continue;
            a.name = getStr(item, "name", a.id);
            a.desc = getStr(item, "desc", L"");
            a.category = getStr(item, "category", L"Custom");
            a.icon = getStr(item, "icon", L"\xE734");
            a.kind = static_cast<OrbitActionKind>(getInt(item, "kind", 0, 0, 40));
            a.target = getStr(item, "target", L"");
            a.args = getStr(item, "args", L"");
            a.vk = static_cast<UINT>(getInt(item, "vk", 0, 0, 255));
            a.mods = static_cast<UINT>(getInt(item, "mods", 0, 0, 15));
            a.pageId = getInt(item, "pageId", 0, 0, PageCount - 1);
            a.builtIn = getBool(item, "builtIn", false);
            parsed.push_back(std::move(a));
        }
        // Merge any new built-in actions from future AnkhCore updates without losing custom ones
        for (const auto& defAct : OrbitDefaultActions()) {
            bool found = false;
            for (const auto& p : parsed) if (p.id == defAct.id) { found = true; break; }
            if (!found) parsed.push_back(defAct);
        }
        if (!parsed.empty()) cfg.actions = std::move(parsed);
    }
    if (const JVal* profs = root.Get("profiles"); profs && profs->Is(JVal::Arr) && !profs->a.empty()) {
        std::vector<OrbitProfile> parsedProfs;
        for (const auto& po : profs->a) {
            if (!po.Is(JVal::Obj)) continue;
            OrbitProfile p;
            p.id = getStr(po, "id", L"");
            if (p.id.empty()) continue;
            p.name = getStr(po, "name", p.id);
            p.rootMenuId = getStr(po, "rootMenuId", L"main");
            if (const JVal* ms = po.Get("menus"); ms && ms->Is(JVal::Arr)) {
                for (const auto& mo : ms->a) {
                    if (!mo.Is(JVal::Obj)) continue;
                    OrbitMenu m;
                    m.id = getStr(mo, "id", L"main");
                    m.name = getStr(mo, "name", m.id);
                    if (const JVal* ids = mo.Get("actionIds"); ids && ids->Is(JVal::Arr)) {
                        for (const auto& idv : ids->a) {
                            if (idv.Is(JVal::Str)) m.actionIds.push_back(Utf8ToW(idv.s));
                        }
                    }
                    p.menus.push_back(std::move(m));
                }
            }
            if (!p.menus.empty()) parsedProfs.push_back(std::move(p));
        }
        if (!parsedProfs.empty()) cfg.profiles = std::move(parsedProfs);
    }
    out = std::move(cfg);
    return true;
}

class OrbitStore {
public:
    static OrbitStore& Get() { static OrbitStore s; return s; }
    OrbitConfig& Cfg() { return cfg_; }
    const OrbitConfig& Cfg() const { return cfg_; }

    void Load(const std::wstring& pathOverride = L"") {
        const std::wstring p = pathOverride.empty() ? OrbitConfigPath() : pathOverride;
        const std::string text = ReadText(p);
        if (text.empty() || !OrbitDeserializeConfig(text, cfg_)) {
            if (kTestBuild || !OrbitDeserializeConfig(kOrbitOwnerDefault, cfg_)) cfg_ = OrbitDefaultConfig();
        }
    }
    bool Save(const std::wstring& pathOverride = L"") const {
        const std::wstring p = pathOverride.empty() ? OrbitConfigPath() : pathOverride;
        const std::wstring dir = DirOf(p);
        if (!kTestBuild || InTestArea(p)) SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
        const std::string data = OrbitSerializeConfig(cfg_);
        return WriteAtomic(p, reinterpret_cast<const uint8_t*>(data.data()), data.size());
    }
    void ResetToDefaults(const std::wstring& pathOverride = L"") {
        cfg_ = OrbitDefaultConfig();
        Save(pathOverride);
    }
private:
    OrbitConfig cfg_ = OrbitDefaultConfig();
};

}  // namespace ak
