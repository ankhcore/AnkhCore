// AnkhCore — Smart Thermal Curve & Spike Filter (Pure Policy Engine)
// Standalone module (zero conflict with eng_fan.h / eng_fanguard.h).
// Smooths transient 1-2s CPU temperature spikes (EMA), applies hysteresis,
// and pre-ramps fans smoothly when sustained thermal climb is detected.
#pragma once
#include "base.h"

namespace ak {

enum class SmartFanProfile {
    Silent = 0,
    Balanced = 1,
    Gaming = 2
};

struct ThermalSample {
    float cpuTempC = 45.0f;
    float gpuTempC = 40.0f;
    float cpuLoadPct = 10.0f;
    float dtSec = 1.0f;
};

struct SmartFanDecision {
    int targetPercent = 30;       // 0..100
    bool safetyOverride = false;  // true if >= criticalTempC
    bool preRamping = false;      // true if rapid climb detected
    float smoothedTempC = 45.0f;
};

class SmartFanPredictor {
public:
    void SetProfile(SmartFanProfile p) { profile_ = p; }
    SmartFanProfile Profile() const { return profile_; }

    void Reset() {
        initialized_ = false;
        emaTempC_ = 45.0f;
        prevEmaTempC_ = 45.0f;
        lastOutputPct_ = 30;
    }

    SmartFanDecision Evaluate(const ThermalSample& sample) {
        SmartFanDecision out{};
        const float maxTemp = (std::max)(sample.cpuTempC, sample.gpuTempC);

        // 1. Hard safety override: never delay at critical temperatures
        if (maxTemp >= kCriticalTempC) {
            emaTempC_ = maxTemp;
            prevEmaTempC_ = maxTemp;
            initialized_ = true;
            lastOutputPct_ = 100;
            out.targetPercent = 100;
            out.safetyOverride = true;
            out.smoothedTempC = maxTemp;
            return out;
        }

        const float dt = (sample.dtSec > 0.05f && sample.dtSec < 10.0f) ? sample.dtSec : 1.0f;

        // 2. Exponential Moving Average (EMA) to ignore brief 1-2s spikes
        if (!initialized_) {
            emaTempC_ = maxTemp;
            prevEmaTempC_ = maxTemp;
            initialized_ = true;
        } else {
            prevEmaTempC_ = emaTempC_;
            const float alpha = (maxTemp > emaTempC_) ? 0.25f : 0.15f; // ramp up slightly faster than down
            emaTempC_ = (alpha * maxTemp) + ((1.0f - alpha) * emaTempC_);
        }

        // 3. Predictive pre-ramp if temperature is climbing fast under load
        const float rateCPerSec = (emaTempC_ - prevEmaTempC_) / dt;
        float effectiveTemp = emaTempC_;
        if (rateCPerSec >= 1.5f && sample.cpuLoadPct >= 50.0f) {
            effectiveTemp += 5.0f;
            out.preRamping = true;
        }

        int desired = CurvePercent(effectiveTemp, profile_);

        // 4. Hysteresis & slew-rate limiting (avoid noisy fan hunting)
        if (desired < lastOutputPct_) {
            // Require at least 4% drop before stepping down
            if ((lastOutputPct_ - desired) < 4) {
                desired = lastOutputPct_;
            } else {
                // Step down gently (max 5% per tick)
                desired = (std::max)(desired, lastOutputPct_ - 5);
            }
        } else if (desired > lastOutputPct_) {
            // Step up smoothly (max 12% per tick)
            desired = (std::min)(desired, lastOutputPct_ + 12);
        }

        lastOutputPct_ = desired;
        out.targetPercent = desired;
        out.smoothedTempC = emaTempC_;
        return out;
    }

private:
    static constexpr float kCriticalTempC = 90.0f;

    static int CurvePercent(float tempC, SmartFanProfile p) {
        // Base points: (40C, 55C, 70C, 82C)
        int p40 = 20, p55 = 35, p70 = 60, p82 = 88;
        if (p == SmartFanProfile::Silent) {
            p40 = 15; p55 = 25; p70 = 48; p82 = 78;
        } else if (p == SmartFanProfile::Gaming) {
            p40 = 35; p55 = 52; p70 = 78; p82 = 100;
        }

        auto lerp = [](float t, float t0, float t1, int v0, int v1) -> int {
            if (t <= t0) return v0;
            if (t >= t1) return v1;
            const float f = (t - t0) / (t1 - t0);
            return static_cast<int>(v0 + f * (v1 - v0) + 0.5f);
        };

        if (tempC <= 40.0f) return p40;
        if (tempC <= 55.0f) return lerp(tempC, 40.0f, 55.0f, p40, p55);
        if (tempC <= 70.0f) return lerp(tempC, 55.0f, 70.0f, p55, p70);
        if (tempC <= 82.0f) return lerp(tempC, 70.0f, 82.0f, p70, p82);
        return lerp(tempC, 82.0f, kCriticalTempC, p82, 100);
    }

    SmartFanProfile profile_ = SmartFanProfile::Balanced;
    bool initialized_ = false;
    float emaTempC_ = 45.0f;
    float prevEmaTempC_ = 45.0f;
    int lastOutputPct_ = 30;
};

} // namespace ak
