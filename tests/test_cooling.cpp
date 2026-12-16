// The typed orders for fans and the CPU heat guard (src/anubis_cooling.h). Text is as AnubisNorm gives it.
#include <cstdio>
#include "../src/anubis_cooling.h"

int g_fail = 0;
void Chk(const wchar_t* t, CoolingOrder::Kind kind, int value = 0) {
    const CoolingOrder o = ParseCoolingOrder(t);
    if (o.kind != kind || o.value != value) { ++g_fail; wprintf(L"FAIL kind=%d value=%d\n", static_cast<int>(o.kind), o.value); }
}
int main() {
    Chk(L"خلي المراوح 70", CoolingOrder::FanSet, 70);
    Chk(L"سرعه المراوح ٥٥%", CoolingOrder::FanSet, 55);
    Chk(L"خلي المروحه هاديه", CoolingOrder::FanSet, 40);
    Chk(L"set fans to balanced", CoolingOrder::FanSet, 55);
    Chk(L"رجع المراوح للبيوس", CoolingOrder::FanAuto);
    Chk(L"سرعه المراوح كام", CoolingOrder::None);
    Chk(L"المراوح صوتها عالي", CoolingOrder::None);
    Chk(L"ليه المراوح شغاله 100", CoolingOrder::None);
    Chk(L"حارس المعالج 80", CoolingOrder::GuardLimit, 80);
    Chk(L"اقفل حارس المعالج", CoolingOrder::GuardOff);
    Chk(L"شغل حارس الحراره", CoolingOrder::GuardOn);
    Chk(L"turn on cpu guard", CoolingOrder::GuardOn);
    Chk(L"حارس المعالج", CoolingOrder::None);
    Chk(L"افتح كروم", CoolingOrder::None);
    if (g_fail) return 1;
    wprintf(L"PASS: cooling orders\n");
    return 0;
}
