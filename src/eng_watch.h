// eng_watch.h - 3.9.0: Anubis Watch, the pure part. What is worth saying, and how often.
//
// Watch only OBSERVES and TALKS. It never ends a program, changes a setting or touches the fans: every card it raises only offers to show
// something (the Process Hunter, System Care, the services list). The readings come from the app (RAM, drive space, temperature, windows that
// do not answer, stopped services); this file decides when a reading is worth a word:
//   * a condition must HOLD for a while (a spike is not a problem; a gap in readings or a sleep starts the count again);
//   * one alert per episode, and the same alert is not repeated for a quiet period even if the condition comes and goes;
//   * a reading that is not there is "no reading", never "all fine" and never an alert.
// Pure (no Windows calls), so every rule is unit-tested.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "eng_anubis_egy.h"   // AnubisAddr(): the rotating Egyptian term of address, shared with the rest of the engine

namespace ak {

enum class WatchKind { Ram = 0, Disk, Temp, Hung, Service, Cpu, ProcHunter };

struct WatchRules {
    bool ram = true, disk = true, temp = true, hung = true, service = true, procHunter = true;
    int ramPct = 90;          // in use, percent
    int diskFreePct = 10;     // free space of the system drive, percent
    int tempC = 90;           // CPU temperature, Celsius
    int quietMin = 30;        // the same alert is not repeated sooner than this
};
inline WatchRules WatchClamp(WatchRules r) {
    r.ramPct = std::clamp(r.ramPct, 70, 99);
    r.diskFreePct = std::clamp(r.diskFreePct, 3, 30);
    r.tempC = std::clamp(r.tempC, 70, 105);
    r.quietMin = std::clamp(r.quietMin, 5, 720);
    return r;
}
// How long each condition must hold before it is worth a word.
inline uint64_t WatchHoldMs(WatchKind k) {
    switch (k) {
    case WatchKind::Ram: return 60000;      // a minute above the limit
    case WatchKind::Disk: return 30000;
    case WatchKind::Temp: return 30000;
    case WatchKind::Hung: return 15000;     // a window that has not answered for 15 s
    case WatchKind::Service: return 20000;
    case WatchKind::Cpu: return 60000;
    case WatchKind::ProcHunter: return 0;   // a one-shot sign, not a condition that needs to hold
    }
    return 60000;
}

// Hold + once per episode + quiet period. `key` names one thing (e.g. "ram", "hung:1234", "svc:WinDefend").
class WatchGate {
public:
    explicit WatchGate(uint64_t maxGapMs = 25000) : maxGap_(maxGapMs) {}
    // active: the condition is true in this reading. Returns true exactly when an alert should be shown.
    bool Feed(const std::string& key, bool active, uint64_t holdMs, uint64_t quietMs, uint64_t nowMs) {
        St& s = st_[key];
        if (!active) { s.since = 0; s.fired = false; return false; }
        if (s.since == 0 || nowMs < s.last || nowMs - s.last > maxGap_) s.since = nowMs;   // a gap or a clock jump starts the count again
        s.last = nowMs;
        if (s.fired || nowMs - s.since < holdMs) return false;
        if (s.quietUntil && nowMs < s.quietUntil) return false;
        s.fired = true; s.quietUntil = nowMs + quietMs;
        return true;
    }
    // Forget entries that were not seen for a long time (a closed program's key must not live forever).
    void Sweep(uint64_t nowMs) { for (auto it = st_.begin(); it != st_.end();) it = (it->second.last && nowMs - it->second.last > 3600000ull && !it->second.fired) ? st_.erase(it) : std::next(it); }
    size_t Size() const { return st_.size(); }
private:
    struct St { uint64_t since = 0, last = 0, quietUntil = 0; bool fired = false; };
    std::map<std::string, St> st_;
    uint64_t maxGap_;
};

// ---------------------------------------------------------------- the conditions
inline bool WatchRamHigh(int usedPct, int limit) { return usedPct >= 0 && usedPct >= limit; }
// total 0 = the size of the drive is not known: no judgement.
inline bool WatchDiskLow(uint64_t freeBytes, uint64_t totalBytes, int limitPct) { return totalBytes > 0 && freeBytes * 100 < totalBytes * static_cast<uint64_t>(limitPct); }
// A reading outside 1..150 C is a sensor fault, not a temperature: no alert from it.
inline bool WatchTempHigh(double c, int limit) { return c >= 1.0 && c <= 150.0 && c >= limit; }
// Auto-start services whose loss hurts: stopped is not normal for these.
inline const std::vector<std::wstring>& WatchCriticalServices() {
    static const std::vector<std::wstring> v = {L"WinDefend", L"mpssvc", L"EventLog", L"Winmgmt", L"Dnscache", L"Dhcp", L"Audiosrv", L"BFE"};
    return v;
}
// startType: SERVICE_AUTO_START = 2; state: SERVICE_STOPPED = 1.
inline bool WatchServiceDown(unsigned startType, unsigned state) { return startType == 2 && state == 1; }

struct WatchHung { unsigned long pid = 0; std::wstring name; };
// One entry per process, never AnkhCore itself.
inline std::vector<WatchHung> WatchHungUnique(const std::vector<WatchHung>& in, unsigned long selfPid) {
    std::vector<WatchHung> out;
    for (const auto& h : in) {
        if (!h.pid || h.pid == selfPid) continue;
        bool dup = false; for (const auto& o : out) dup = dup || o.pid == h.pid;
        if (!dup) out.push_back(h);
    }
    return out;
}
inline std::string WatchKey(WatchKind k, const std::wstring& what = std::wstring()) {
    std::string s = std::to_string(static_cast<int>(k));
    for (wchar_t c : what) s += c < 128 ? static_cast<char>(c) : '?';
    return s;
}

// ---------------------------------------------------------------- what he says (Egyptian Arabic; English names keep their order inside the sentence)
inline std::wstring WatchText(WatchKind k, const std::wstring& a, int n) {
    const std::wstring ltr = L"\x200E";
    switch (k) {
    case WatchKind::Ram: return L"الرام عدّت " + std::to_wstring(n) + L"% بقالها شوية" + AnubisAddr() + L" 🧠 فيه برنامج أو أكتر بياكل كتير. تحب أفضّي اللي أقدر عليه من غير ما أقفل حاجة؟";
    case WatchKind::Disk: return L"مساحة درايف النظام قربت تخلص" + AnubisAddr() + L" 💾 فاضل بس " + ltr + a + ltr + L" (" + std::to_wstring(n) + L"%). الأحسن نبص على اللي واخد المساحة.";
    case WatchKind::Temp: return L"حرارة المعالج " + std::to_wstring(n) + L"° وثابتة" + AnubisAddr() + L" 🌡️ ما غيّرتش أي حاجة في المراوح، بس اتأكد من التهوية والبرنامج اللي شغال.";
    case WatchKind::Hung: return ltr + a + ltr + L" مش بيرد بقاله شوية" + AnubisAddr() + L" 🧊 ممكن يفوق لوحده. ما قفلتوش، تحب نبص عليه؟";
    case WatchKind::Service: return L"خدمة ويندوز مهمة واقفة: " + ltr + a + ltr + L" ⚠️ الخدمات دي المفروض تشتغل مع الويندوز. ما غيّرتش حاجة، تقدر تبص عليها.";
    case WatchKind::Cpu: return L"المعالج مشغول" + AnubisAddr() + L" 🔥";
    }
    return {};
}

}  // namespace ak
