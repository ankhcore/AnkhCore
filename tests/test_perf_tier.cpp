// Standalone unit test for eng_perf_tier.h (pure, no Windows calls). Mirrors tools/test_modknow.cmd's build pattern.
#include "../src/eng_perf_tier.h"
#include <cassert>
#include <cstdio>
#include <set>

using namespace ak;

static int g_pass = 0, g_fail = 0;
static void Chk(bool cond, const char* what) {
    if (cond) { ++g_pass; return; }
    ++g_fail; std::printf("FAIL: %s\n", what);
}

int main() {
    // Full: nothing is off.
    Chk(PerfTierOffMods(PerfTier::Full).empty(), "Full tier forces nothing off");

    // Each tier strictly contains everything the one above it turns off, plus more.
    {
        const auto full = PerfTierOffMods(PerfTier::Full), bal = PerfTierOffMods(PerfTier::Balanced),
                    light = PerfTierOffMods(PerfTier::Light), gaming = PerfTierOffMods(PerfTier::Gaming);
        auto subsetOf = [](const std::vector<std::wstring>& a, const std::vector<std::wstring>& b) {
            for (const auto& x : a) { bool found = false; for (const auto& y : b) found = found || x == y; if (!found) return false; }
            return true;
        };
        Chk(subsetOf(full, bal), "Full subset of Balanced");
        Chk(subsetOf(bal, light), "Balanced subset of Light");
        Chk(subsetOf(light, gaming), "Light subset of Gaming");
        Chk(bal.size() < light.size() && light.size() < gaming.size(), "each tier turns off strictly more than the one before");
    }

    // uxtheme-hook is never touched by any tier.
    for (PerfTier t : {PerfTier::Full, PerfTier::Balanced, PerfTier::Light, PerfTier::Gaming}) {
        bool want = true;
        Chk(!PerfTierWantsMod(t, L"uxtheme-hook", want), "uxtheme-hook is left alone");
    }

    // A mod this ladder does not know about is left alone at every tier.
    {
        bool want = true;
        Chk(!PerfTierWantsMod(PerfTier::Gaming, L"some-unrelated-mod", want), "an unknown mod is left alone");
    }

    // Known mods: the right on/off state at each tier.
    {
        bool want = true;
        Chk(PerfTierWantsMod(PerfTier::Full, L"mouse-trail", want) && want, "mouse-trail on at Full");
        Chk(PerfTierWantsMod(PerfTier::Balanced, L"mouse-trail", want) && !want, "mouse-trail off at Balanced");
        Chk(PerfTierWantsMod(PerfTier::Light, L"mouse-trail", want) && !want, "mouse-trail stays off at Light");
        Chk(PerfTierWantsMod(PerfTier::Balanced, L"wobbly-windows", want) && want, "wobbly-windows still on at Balanced");
        Chk(PerfTierWantsMod(PerfTier::Light, L"wobbly-windows", want) && !want, "wobbly-windows off at Light");
        Chk(PerfTierWantsMod(PerfTier::Light, L"translucent-windows", want) && want, "translucent-windows still on at Light");
        Chk(PerfTierWantsMod(PerfTier::Gaming, L"translucent-windows", want) && !want, "translucent-windows off at Gaming");
        Chk(PerfTierWantsMod(PerfTier::Gaming, L"ankhcore-acrylic-tuner", want) && !want, "ankhcore-acrylic-tuner off at Gaming");
    }

    // No duplicate ids across the ladder's known-mod list (each mod belongs to exactly one tier boundary).
    {
        std::set<std::wstring> seen;
        bool dup = false;
        for (const auto& id : PerfTierAllModIds()) { if (!seen.insert(id).second) dup = true; }
        Chk(!dup, "no mod id appears twice in the ladder");
    }

    std::printf(g_fail ? "FAIL (%d passed, %d failed)\n" : "OK (%d passed)\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
