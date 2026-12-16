#include "portable_look.h"
#include <cassert>
int main() {
    // Round-trip ANKTHEME2 with all 12 bounded fields
    PortableLook a{L"anubis-hud", 4, 40, 2, 0xaabbcc, 25, 0, 3, 35, 65, 18, 1}, b{};
    assert(PortableLook::Decode(a.Encode(), b) && a.Encode() == b.Encode());
    assert(b.id == a.id && b.glow == 3 && b.clearBg == 35 && b.clearFrost == 65 && b.clearBlur == 18 && b.lightEffects == 1);

    // Backward compatibility: ANKTHEME1 (7 fields) decodes cleanly with safe defaults for new fields
    PortableLook v1{L"versa-glass", 4, 32, 2, 0x125375, 38, 0}, v1Out{};
    assert(PortableLook::Decode(v1.EncodeV1(), v1Out));
    assert(v1Out.id == L"versa-glass" && v1Out.material == 4 && v1Out.tint == 32 && v1Out.color == 0x125375);
    assert(v1Out.glow == 2 && v1Out.clearBg == 30 && v1Out.clearFrost == 60 && v1Out.clearBlur == 14 && v1Out.lightEffects == 0);

    // Rejection of corrupted, trailing, unknown, out-of-range, and oversized payloads
    assert(!PortableLook::Decode(a.Encode() + "extra", b));
    assert(!PortableLook::Decode(v1.EncodeV1() + "extra", b));
    assert(!PortableLook::Decode("ANKTHEME1 unknown 0 55 0 0 0 0", b));
    assert(!PortableLook::Decode("ANKTHEME1 classic 0 55 0 0 0 3", b));
    assert(!PortableLook::Decode("ANKTHEME2 classic 2 92 0 -1 0 2 4 100 0 0 0", b));   // glow > 3
    assert(!PortableLook::Decode("ANKTHEME2 classic 2 92 0 -1 0 2 0 101 0 0 0", b));   // clearBg > 100
    assert(!PortableLook::Decode("ANKTHEME2 classic 2 92 0 -1 0 2 0 100 0 41 0", b));  // clearBlur > 40
    assert(!PortableLook::Decode("ANKTHEME2 classic 2 92 0 -1 0 2 0 100 0 0 2", b));   // lightEffects > 1
    assert(!PortableLook::Decode("ANKTHEME2 classic 2 92 0 -1 0 2 0 100", b));         // truncated
    assert(!PortableLook::Decode("ANKTHEME3 classic 2 92 0 -1 0 2 0 100 0 0 0", b));   // unsupported future version
    assert(!PortableLook::Decode(std::string(300, 'x'), b));
    assert(b.id == a.id);   // failed Decode must not clobber destination
    return 0;
}
