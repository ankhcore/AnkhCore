// Fan speed limits (minimum + maximum) with staged thermal safety. Pure logic: no hardware, no clock of its own
// (the caller passes the time and a reading number), so every rule is unit-tested in tests\test_base.cpp.
//
// The maximum is a limit against short Turbo spikes, never against sustained heat:
//   * normal: the speed follows the average temperature of the last 10 s, inside [minimum, maximum], ramped;
//   * 97 C or more for 20 s without a break: the maximum is lifted and the fans go to 100% (owner decision 2026-12-01).
//     One reading below 97 C, or a gap in the readings, starts the 20 s again: a moving temperature never lifts it;
//   * the maximum comes back only after the temperature stayed below 82 C for 30 s;
//   * 95 C or more after 60 s at 100%: the fans are handed back to the BIOS (until the PC cooled down);
//   * no temperature reading for 10 s: the fans are handed back to the BIOS (until readings return).
#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <utility>

namespace ak {

constexpr int kFanCapMinPct = 40, kFanCapNoLimit = 100;
constexpr double kFanCriticalTempC = 97.0, kFanReleaseTempC = 82.0, kFanGiveUpTempC = 95.0;
constexpr uint64_t kFanAverageMs = 10000, kFanSustainMs = 20000, kFanReleaseMs = 30000, kFanGiveUpMs = 60000,
                   kFanNoReadingMs = 10000, kFanRampStepMs = 2500;
// 3.8.1 smoothing. Below kFanHurryTempC the speed glides: small steps, a change must be worth it before the fans move, and
// they only slow down after the demand stayed lower for a while (a laptop's temperature swings every few seconds).
// At kFanHurryTempC or more, or with the maximum lifted, the speed rises as fast as before.
constexpr int kFanRampUpPct = 10, kFanHysteresisPct = 5, kFanSoftUpPct = 3, kFanSoftDownPct = 2;
constexpr double kFanHurryTempC = 88.0;
constexpr uint64_t kFanSoftUpMs = 1000, kFanSoftDownMs = 1500, kFanDownHoldMs = 6000;

enum class FanCapAction {
    Wait,       // nothing to send (no reading yet, or a short gap: the last command stays)
    Send,       // hold the fans at pct
    HandBack    // the BIOS must have the fans (sent once or repeatedly: the caller acts on the change)
};
enum class FanCapReason { Normal, Lifted, Critical, TooHot, NoReading };

struct FanCapDecision {
    FanCapAction action = FanCapAction::Wait;
    int pct = 0;
    FanCapReason reason = FanCapReason::Normal;
};

struct FanCapState {
    std::deque<std::pair<uint64_t, double>> samples;   // (time, temperature) of the last 10 s
    uint64_t lastSeq = 0, lastValidMs = 0, lastStepMs = 0;
    uint64_t startMs = 0;                              // first tick without any reading yet
    bool started = false, haveReading = false, lifted = false;
    FanCapReason handedBack = FanCapReason::Normal;    // TooHot or NoReading while the BIOS has the fans
    uint64_t hotSinceMs = 0, coolSinceMs = 0, giveUpSinceMs = 0;
    bool hot = false, cool = false, giveUp = false;
    int current = 0;                                   // the speed last decided (0 = none yet)
    int moving = 0;                                    // +1 / -1 while a ramp is on its way to the target
    bool lower = false; uint64_t lowerSinceMs = 0;     // since when the wanted speed has been below the current one
};

inline int FanCapClampMin(int pct) { return std::clamp(pct, kFanCapMinPct, 100); }
inline int FanCapClampMax(int maxPct, int minPct) { return std::clamp(maxPct, FanCapClampMin(minPct), kFanCapNoLimit); }

// The temperature curve (the same one as 2.8.7 without its instant override): 55 C = 40% ... 85 C = 100%.
inline int FanCapCurvePct(double tempC) {
    if (tempC >= 85.0) return 100;
    if (tempC >= 55.0) return 40 + static_cast<int>(((tempC - 55.0) / 30.0) * 55.0 + 0.5);
    return kFanCapMinPct;
}

// The speed for the first command after "Apply" (no history yet): always inside the limits (one reading lifts nothing).
inline int FanCapInitialPct(int minPct, int maxPct, double tempC) {
    return std::clamp(FanCapCurvePct(tempC), FanCapClampMin(minPct), FanCapClampMax(maxPct, minPct));
}

// tempC <= 0 means "no reading". seq changes when the reading is a new one: the same reading seen twice counts once.
inline FanCapDecision FanCapTick(FanCapState& s, int minPct, int maxPct, double tempC, uint64_t seq, uint64_t nowMs) {
    const int lo = FanCapClampMin(minPct), hi = FanCapClampMax(maxPct, minPct);
    FanCapDecision d;
    const bool valid = tempC > 0.0 && tempC < 150.0;   // NaN fails both

    if (!valid) {
        // nothing is ever sent without a temperature; after 10 s without one (also at start-up) the BIOS gets the fans
        s.hot = false;   // the 20 s at 97 C must be unbroken readings
        if (!s.started) { s.started = true; s.startMs = nowMs; }
        if (s.handedBack != FanCapReason::Normal || nowMs - (s.haveReading ? s.lastValidMs : s.startMs) >= kFanNoReadingMs) {
            if (s.handedBack == FanCapReason::Normal) s.handedBack = FanCapReason::NoReading;
            s.samples.clear(); s.current = 0; s.hot = s.cool = s.giveUp = false;
            d.action = FanCapAction::HandBack; d.reason = s.handedBack;
        }
        return d;
    }

    const bool fresh = !s.haveReading || seq != s.lastSeq;
    if (s.haveReading && nowMs - s.lastValidMs > 5000) s.hot = false;   // nobody was looking (sleep, a stalled app)
    s.haveReading = true; s.lastSeq = seq; s.lastValidMs = nowMs;
    if (s.handedBack == FanCapReason::NoReading) { s.handedBack = FanCapReason::Normal; s.lifted = false; }

    if (fresh) {
        s.samples.push_back({nowMs, tempC});
        while (!s.samples.empty() && nowMs - s.samples.front().first > kFanAverageMs) s.samples.pop_front();
    }

    if (tempC >= kFanCriticalTempC) { if (!s.hot) { s.hot = true; s.hotSinceMs = nowMs; } } else s.hot = false;
    if (tempC < kFanReleaseTempC) { if (!s.cool) { s.cool = true; s.coolSinceMs = nowMs; } } else s.cool = false;

    if (s.handedBack == FanCapReason::TooHot) {   // the BIOS keeps the fans until the PC really cooled down
        if (!(s.cool && nowMs - s.coolSinceMs >= kFanReleaseMs)) { d.action = FanCapAction::HandBack; d.reason = FanCapReason::TooHot; return d; }
        s.handedBack = FanCapReason::Normal; s.lifted = false; s.current = 0; s.giveUp = false;
        s.samples.clear(); s.samples.push_back({nowMs, tempC});
    }

    const bool critical = s.hot && nowMs - s.hotSinceMs >= kFanSustainMs;   // held at 97 C or more the whole time
    if (critical) s.lifted = true;
    else if (s.lifted && s.cool && nowMs - s.coolSinceMs >= kFanReleaseMs) s.lifted = false;

    double sum = 0; for (const auto& p : s.samples) sum += p.second;
    const double average = s.samples.empty() ? tempC : sum / static_cast<double>(s.samples.size());
    const int top = s.lifted ? 100 : hi;
    // once lifted, older cool readings in the average must not slow the fans while it is still hot
    int target = critical ? 100 : std::clamp(FanCapCurvePct(s.lifted ? std::max(average, tempC) : average), lo, top);

    if (s.current == 0 || critical) { s.current = target; s.lastStepMs = nowMs; s.moving = 0; s.lower = false; }
    else if (s.current > top) { s.current = top; s.lastStepMs = nowMs; s.moving = 0; }   // the maximum is a limit at once when it is back or lowered
    else if (s.current < lo) { s.current = lo; s.lastStepMs = nowMs; s.moving = 0; }
    else {
        if (target < s.current) { if (!s.lower) { s.lower = true; s.lowerSinceMs = nowMs; } } else s.lower = false;
        const int want = target > s.current ? 1 : target < s.current ? -1 : 0;
        if (want != s.moving) {   // a new ramp starts only for a change worth hearing, or to reach a limit
            const bool worth = std::abs(target - s.current) >= kFanHysteresisPct || target == lo || target == top;
            s.moving = want != 0 && worth ? want : 0;
        }
        const bool hurry = s.lifted || tempC >= kFanHurryTempC;
        if (s.moving > 0) {
            if (nowMs - s.lastStepMs >= (hurry ? kFanRampStepMs : kFanSoftUpMs)) {
                s.current = std::min(target, s.current + (hurry ? kFanRampUpPct : kFanSoftUpPct)); s.lastStepMs = nowMs;
            }
        } else if (s.moving < 0 && nowMs - s.lowerSinceMs >= kFanDownHoldMs && nowMs - s.lastStepMs >= kFanSoftDownMs) {
            s.current = std::max(target, s.current - kFanSoftDownPct); s.lastStepMs = nowMs;
        }
    }

    if (s.current >= 100 && tempC >= kFanGiveUpTempC) {
        if (!s.giveUp) { s.giveUp = true; s.giveUpSinceMs = nowMs; }
        else if (nowMs - s.giveUpSinceMs >= kFanGiveUpMs) {
            s.handedBack = FanCapReason::TooHot; s.current = 0; s.cool = false; s.hot = false;
            d.action = FanCapAction::HandBack; d.reason = FanCapReason::TooHot; return d;
        }
    } else s.giveUp = false;

    d.action = FanCapAction::Send; d.pct = s.current;
    d.reason = critical ? FanCapReason::Critical : s.lifted ? FanCapReason::Lifted : FanCapReason::Normal;
    return d;
}

}  // namespace ak
