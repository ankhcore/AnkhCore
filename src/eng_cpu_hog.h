// eng_cpu_hog.h - 3.8.1: "this program is eating the processor". Pure: it is fed samples and says when one program has stayed
// above the limit long enough to be worth mentioning, once, and not again for a while.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ak {

struct CpuHogSample { unsigned long pid = 0; std::wstring name; double pct = 0; };   // pct of the whole processor, 0..100
struct CpuHogRules { double limitPct = 40.0; uint64_t holdMs = 60000; uint64_t quietMs = 30 * 60000; uint64_t maxGapMs = 25000; };

class CpuHogTracker {
public:
    explicit CpuHogTracker(CpuHogRules r = {}) : r_(r) {}
    // Returns the busiest program that has now been above the limit for holdMs without a break (pid 0: nothing to say).
    CpuHogSample Feed(const std::vector<CpuHogSample>& samples, uint64_t nowMs) {
        if (last_ && nowMs - last_ > r_.maxGapMs) since_.clear();   // the PC slept or sampling stopped: no run is carried over
        last_ = nowMs;
        std::map<unsigned long, std::pair<std::wstring, uint64_t>> next;
        CpuHogSample worst;
        for (const auto& s : samples) {
            if (s.pct < r_.limitPct) continue;
            const auto it = since_.find(s.pid);
            const uint64_t from = it != since_.end() && it->second.first == s.name ? it->second.second : nowMs;
            next[s.pid] = {s.name, from};
            if (nowMs - from < r_.holdMs) continue;
            const auto told = told_.find(s.name);
            if (told != told_.end() && nowMs - told->second < r_.quietMs) continue;
            if (s.pct > worst.pct) worst = s;
        }
        since_.swap(next);
        if (worst.pid) told_[worst.name] = nowMs;
        return worst;
    }
private:
    CpuHogRules r_;
    uint64_t last_ = 0;
    std::map<unsigned long, std::pair<std::wstring, uint64_t>> since_;
    std::map<std::wstring, uint64_t> told_;
};

}  // namespace ak
