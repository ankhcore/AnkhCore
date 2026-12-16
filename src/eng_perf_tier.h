// eng_perf_tier.h - 4.0.3.5: the Gaming Performance Tier ladder, the pure part.
//
// Four tiers, each one turning off more than the one above it, so the lowest tier frees the most resources for a game:
//   Full (everything on) -> Balanced (glow + mouse trail off) -> Light (+ window/taskbar animations off) -> Gaming (+ transparency and glass off).
// This only decides WHICH mods and appearance settings belong to each tier; it never calls Windhawk or writes a setting itself.
// uxtheme-hook is left alone on every tier: it is plumbing other visual mods depend on, not a visual flourish by itself.
#pragma once
#include <string>
#include <vector>

namespace ak {

enum class PerfTier { Full = 0, Balanced = 1, Light = 2, Gaming = 3 };

inline std::wstring PerfTierName(PerfTier t) {
    switch (t) {
    case PerfTier::Full: return L"Full";
    case PerfTier::Balanced: return L"Balanced";
    case PerfTier::Light: return L"Light";
    case PerfTier::Gaming: return L"Gaming";
    }
    return L"Full";
}
inline std::wstring PerfTierDesc(PerfTier t) {
    switch (t) {
    case PerfTier::Full: return L"Every mod and visual effect stays as you set it.";
    case PerfTier::Balanced: return L"Turns off the mouse trail and the Explorer reveal glow.";
    case PerfTier::Light: return L"Also turns off window, taskbar and animation mods.";
    case PerfTier::Gaming: return L"Also turns off transparency and glass, and switches AnkhCore's own window to a plain, opaque look, so the game gets the resources.";
    }
    return {};
}

// Mods this ladder is allowed to touch, grouped by the tier at which they first turn off. uxtheme-hook is deliberately absent.
inline const std::vector<std::wstring>& PerfTierModsOffAtBalanced() {
    static const std::vector<std::wstring> v = {L"mouse-trail", L"explorer-reveal-glow"};
    return v;
}
inline const std::vector<std::wstring>& PerfTierModsOffAtLight() {
    static const std::vector<std::wstring> v = {L"anubis-windows-animations", L"wobbly-windows", L"taskbar-dock-animation-plus",
                                                  L"file-explorer-content-animation", L"winui-context-menu-animation", L"dynamic-island-for-windows"};
    return v;
}
inline const std::vector<std::wstring>& PerfTierModsOffAtGaming() {
    static const std::vector<std::wstring> v = {L"ankhcore-acrylic-tuner", L"translucent-windows"};
    return v;
}
// Every mod id this ladder may ever turn on or off, across all tiers (for diffing against the installed list).
inline const std::vector<std::wstring>& PerfTierAllModIds() {
    static const std::vector<std::wstring> v = [] {
        std::vector<std::wstring> out;
        for (const auto& l : {PerfTierModsOffAtBalanced(), PerfTierModsOffAtLight(), PerfTierModsOffAtGaming()})
            for (const auto& id : l) out.push_back(id);
        return out;
    }();
    return v;
}
// The mods that must be OFF at tier `t` (cumulative: each tier includes everything the tiers above it turn off).
inline std::vector<std::wstring> PerfTierOffMods(PerfTier t) {
    std::vector<std::wstring> out;
    if (t >= PerfTier::Balanced) for (const auto& id : PerfTierModsOffAtBalanced()) out.push_back(id);
    if (t >= PerfTier::Light) for (const auto& id : PerfTierModsOffAtLight()) out.push_back(id);
    if (t >= PerfTier::Gaming) for (const auto& id : PerfTierModsOffAtGaming()) out.push_back(id);
    return out;
}
inline bool PerfTierModShouldBeOff(PerfTier t, const std::wstring& modId) {
    const std::vector<std::wstring> off = PerfTierOffMods(t);
    for (const auto& id : off) if (id == modId) return true;
    return false;
}

// What a mod's enabled switch should become for tier `t`, for one mod actually installed (bareId = the mod's short id, no "local@" prefix).
// Returns false when this ladder has no opinion about that mod (it must be left exactly as it is).
inline bool PerfTierWantsMod(PerfTier t, const std::wstring& bareId, bool& wantEnabled) {
    bool known = false;
    for (const auto& id : PerfTierAllModIds()) if (id == bareId) { known = true; break; }
    if (!known) return false;
    wantEnabled = !PerfTierModShouldBeOff(t, bareId);
    return true;
}

// The appearance settings the Gaming tier dials down, and back to what the person had, when leaving it. Values are appearance.* config ints.
struct PerfTierAppearance { int material = 2 /*MatSolid*/, blur = 0, glow = 0, motion = 2 /*MotionOff*/, bgOpacity = 100, bgBlur = 0; };
inline PerfTierAppearance PerfTierGamingAppearance() { return PerfTierAppearance{}; }

}  // namespace ak
