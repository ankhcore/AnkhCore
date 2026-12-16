// eng_thermal.h - Omega 4: Thermal Engine (per-model CPU/GPU limits, 4-state machine, hysteresis, read-only; never touches fans).
#pragma once
#include "base.h"
#include <algorithm>
#include <cstdint>
#include <string>

namespace ak {

enum class ThermalState { Normal = 0, Elevated = 1, High = 2, Critical = 3 };
enum class ThermalEvent { None = 0, EnteredElevated, EnteredHigh, EnteredCritical, Recovered };

struct ThermalLimits {
    int elevatedC = 80;
    int highC = 90;
    int criticalC = 97;
    int hysteresisC = 4;
    bool fromModelTable = false;
    std::wstring source;
};

inline ThermalLimits ThermalLimitsFor(bool isGpu, const std::wstring& modelName) {
    const std::wstring lo = Lower(modelName);
    if (isGpu) {
        if (lo.find(L"rtx 40") != std::wstring::npos || lo.find(L"rtx 50") != std::wstring::npos ||
            lo.find(L"rtx 30") != std::wstring::npos || lo.find(L"rtx 20") != std::wstring::npos ||
            lo.find(L"gtx 16") != std::wstring::npos) {
            return {76, 83, 90, 4, true, L"NVIDIA GeForce thermal table"};
        }
        if (lo.find(L"radeon rx") != std::wstring::npos || lo.find(L"arc ") != std::wstring::npos) {
            return {78, 86, 94, 4, true, L"Discrete GPU thermal table"};
        }
        return {78, 85, 92, 4, false, L"Conservative generic GPU limits"};
    }
    // CPU models
    if (lo.find(L"ryzen") != std::wstring::npos) {
        if (lo.find(L"7000") != std::wstring::npos || lo.find(L"9000") != std::wstring::npos || lo.find(L"x3d") != std::wstring::npos) {
            return {82, 91, 95, 4, true, L"AMD Ryzen TjMax table"};
        }
        return {80, 89, 95, 4, true, L"AMD Ryzen mobile/desktop table"};
    }
    if (lo.find(L"core") != std::wstring::npos || lo.find(L"intel") != std::wstring::npos || lo.find(L"xeon") != std::wstring::npos) {
        if (lo.find(L"13") != std::wstring::npos || lo.find(L"14") != std::wstring::npos || lo.find(L"ultra") != std::wstring::npos) {
            return {82, 92, 99, 4, true, L"Intel Core 13/14/Ultra table"};
        }
        return {80, 90, 97, 4, true, L"Intel Core thermal table"};
    }
    return {80, 90, 97, 4, false, L"Conservative generic CPU limits"};
}

// 4-state thermal tracker with hold durations and hysteresis. Missing/out-of-range readings (<=0 or >150) are ignored.
class ThermalTracker {
public:
    ThermalState State() const { return state_; }

    ThermalEvent Feed(double tempC, const ThermalLimits& lim, uint64_t nowMs) {
        if (tempC < 1.0 || tempC > 150.0) {
            hasSince_ = false;
            return ThermalEvent::None;
        }
        ThermalState raw = ThermalState::Normal;
        if (tempC >= lim.criticalC) raw = ThermalState::Critical;
        else if (tempC >= lim.highC) raw = ThermalState::High;
        else if (tempC >= lim.elevatedC) raw = ThermalState::Elevated;

        // Apply hysteresis when stepping down
        if (static_cast<int>(raw) < static_cast<int>(state_)) {
            const int clearBelow = (state_ == ThermalState::Critical ? lim.criticalC : state_ == ThermalState::High ? lim.highC : lim.elevatedC) - lim.hysteresisC;
            if (tempC > clearBelow) {
                hasSince_ = false;
                return ThermalEvent::None;
            }
        }

        if (raw == state_) {
            hasSince_ = false;
            return ThermalEvent::None;
        }
        if (pending_ != raw || !hasSince_ || nowMs < last_) {
            pending_ = raw;
            since_ = nowMs;
            hasSince_ = true;
        }
        last_ = nowMs;

        const uint64_t hold = (raw == ThermalState::Critical) ? 5000
                            : (raw == ThermalState::High)     ? 10000
                            : (raw == ThermalState::Elevated) ? 15000
                                                              : 20000;
        if (nowMs - since_ < hold) return ThermalEvent::None;

        const ThermalState prev = state_;
        state_ = raw;
        hasSince_ = false;
        if (state_ == ThermalState::Critical) return ThermalEvent::EnteredCritical;
        if (state_ == ThermalState::High && static_cast<int>(prev) < static_cast<int>(ThermalState::High)) return ThermalEvent::EnteredHigh;
        if (state_ == ThermalState::Elevated && prev == ThermalState::Normal) return ThermalEvent::EnteredElevated;
        if (state_ == ThermalState::Normal && prev != ThermalState::Normal) return ThermalEvent::Recovered;
        return ThermalEvent::None;
    }

    void Reset() { state_ = ThermalState::Normal; pending_ = ThermalState::Normal; since_ = 0; last_ = 0; hasSince_ = false; }

private:
    ThermalState state_ = ThermalState::Normal;
    ThermalState pending_ = ThermalState::Normal;
    uint64_t since_ = 0;
    uint64_t last_ = 0;
    bool hasSince_ = false;
};

}  // namespace ak
