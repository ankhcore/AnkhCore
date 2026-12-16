#include "base.h"
#include "orbit_model.h"
#include "orbit_store.h"
#include "orbit_math.h"
#include "orbit_hotkey.h"
#include <cstdio>
#include <cmath>

using namespace ak;

static int g_pass = 0, g_fail = 0;
static void Check(bool ok, const char* msg) {
    if (ok) ++g_pass;
    else { ++g_fail; std::printf("FAIL: %s\n", msg); }
}

int wmain() {
    const auto slots = OrbitComputeSlots(200.f, 200.f, 4, 100.f);
    Check(slots.size() == 4 && std::abs(slots[0].x - 200.f) < 0.1f && std::abs(slots[0].y - 100.f) < 0.1f, "slot 0 centered at top");
    Check(OrbitHitTestSector(200.f, 200.f, 200.f, 200.f, 4, 25.f, 150.f) == -1, "center deadzone returns -1");
    Check(OrbitHitTestSector(200.f, 120.f, 200.f, 200.f, 4, 25.f, 150.f) == 0, "top sector selects 0");
    Check(OrbitHitTestSector(280.f, 200.f, 200.f, 200.f, 4, 25.f, 150.f) == 1, "right sector selects 1");
    const RECT wa{0, 0, 1920, 1040};
    const OrbitPlacement cl = OrbitClampPlacement({10, 10}, 400, wa, true);
    Check(cl.winX == 0 && cl.winY == 0, "clamps to top-left edge");
    Check(OrbitFormatShortcut({OrbitTriggerKind::Mouse, VK_XBUTTON1, 0}) == L"Mouse 4 (Back)", "formats Mouse 4");
    Check(OrbitFormatShortcut({OrbitTriggerKind::Keyboard, VK_SPACE, MOD_CONTROL | MOD_SHIFT}) == L"Ctrl + Shift + Space", "formats Ctrl+Shift+Space");
    Check(!OrbitDetectConflict({OrbitTriggerKind::Keyboard, 'K', MOD_CONTROL}).empty(), "detects Ctrl+K conflict");
    Check(OrbitDetectConflict({OrbitTriggerKind::Mouse, VK_XBUTTON2, 0}).empty(), "Mouse 5 has no conflict");

    OrbitConfig c0 = OrbitDefaultConfig();
    c0.trigger = {OrbitTriggerKind::Keyboard, 'Q', MOD_ALT};
    c0.appearance.menuRadius = 192;
    OrbitConfig c1;
    Check(OrbitDeserializeConfig(OrbitSerializeConfig(c0), c1) && c1.trigger == c0.trigger && c1.appearance.menuRadius == 192 && !c1.profiles.empty(), "JSON round-trip");

    const OrbitShortcut packed = OrbitHookManager::UnpackShortcut(
        static_cast<LPARAM>(((MOD_CONTROL | MOD_ALT) << 16) | (static_cast<UINT>(OrbitTriggerKind::Mouse) << 12) | (VK_XBUTTON2 & 0xFFF)));
    Check(packed.kind == OrbitTriggerKind::Mouse && packed.vk == VK_XBUTTON2 && packed.mods == (MOD_CONTROL | MOD_ALT), "pack/unpack shortcut");

    std::printf("%s (%d passed, %d failed)\n", g_fail ? "FAILED" : "ALL PASSED", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
