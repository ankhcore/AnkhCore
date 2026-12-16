// The saved history behind "why was my PC slow yesterday" (eng_slow_log.h).
#include <cstdio>
#include "eng_slow_log.h"
using namespace ak;

int g_failed = 0;
void Check(bool ok, const char* what) { if (!ok) ++g_failed; printf("%s %s\n", ok ? "ok  " : "FAIL", what); }

int main() {
    const int64_t t = 1000000;
    SlowLog log;
    bool ended = false;
    for (int i = 0; i <= 40; ++i) log.Push(t + i, 96, 40);
    Check(log.Read(t, t + 100).episodes.size() == 1, "a run still going is already visible after 30 s");
    ended = log.Push(t + 41, 10, 40);
    Check(ended, "the end of a sustained run is reported");
    SlowWindow w = log.Read(t, t + 100);
    Check(w.episodes.size() == 1 && w.episodes[0].peak == 96 && !w.episodes[0].ram && w.covered == 41, "one CPU episode, 41 s covered");
    for (int i = 100; i <= 120; ++i) log.Push(t + i, 95, 40);
    log.Push(t + 121, 5, 40);
    Check(log.Read(t + 90, t + 200).episodes.empty(), "a 20 s spike is not kept");
    for (int i = 200; i <= 220; ++i) log.Push(t + i, 99, 40);
    for (int i = 300; i <= 320; ++i) log.Push(t + i, 99, 40);
    Check(log.Read(t + 190, t + 400).episodes.empty(), "a gap is never bridged into a long run");
    Check(log.Read(t + 5000, t + 6000).covered == 0, "nothing measured, nothing claimed");

    SlowLog again;
    again.Parse(log.Serialize());
    Check(again.Read(t, t + 400).covered == log.Read(t, t + 400).covered && again.Read(t, t + 100).episodes.size() == 1, "saved and read back");
    again.Parse("garbage\nE 1 2\nE -5 9 200 0\n");
    Check(again.Read(0, t * 2).episodes.empty(), "a damaged file is ignored");
    log.Push(t + 8 * 86400, 10, 10);
    Check(log.Read(0, t + 1000).episodes.empty(), "older than 7 days is dropped");
    log.Clear();
    Check(log.Serialize().empty(), "clear leaves nothing");
    Check(SlowAnswer({}, true).find(L"مفيش قراءات") != std::wstring::npos, "no data is said plainly");

    printf("%d failed\n", g_failed);
    return g_failed ? 1 : 0;
}
