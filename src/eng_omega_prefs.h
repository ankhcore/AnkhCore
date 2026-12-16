// eng_omega_prefs.h - Omega 6: Preferences (quiet hours, humor, notify position), feedback learning, and self-meter.
#pragma once
#include "eng_notify.h"
#include "base.h"
#include <algorithm>
#include <map>
#include <sstream>
#include <string>

namespace ak {

struct OmegaPrefs {
    NotifyPos notifyPos = NotifyPos::TopCentre;
    AnubisHumor humor = AnubisHumor::Friendly;
    bool quietHoursEnabled = false;
    int quietStartHour = 23;   // 0..23
    int quietEndHour = 8;      // 0..23

    bool IsQuietAt(int hour24) const {
        if (!quietHoursEnabled) return false;
        const int h = std::clamp(hour24, 0, 23);
        const int s = std::clamp(quietStartHour, 0, 23);
        const int e = std::clamp(quietEndHour, 0, 23);
        if (s == e) return false;
        if (s < e) return h >= s && h < e;
        return h >= s || h < e;   // overnight (e.g. 23 -> 8)
    }
};

struct FeedbackStats {
    int accepted = 0;
    int rejected = 0;
};

// Tracks which advice categories the user accepts or rejects; suppresses categories rejected >= 3 times with 0 accepts.
class FeedbackMemory {
public:
    void Record(const std::wstring& category, bool accepted) {
        if (category.empty()) return;
        auto& st = stats_[category];
        if (accepted) ++st.accepted;
        else ++st.rejected;
    }

    bool ShouldSuppress(const std::wstring& category) const {
        auto it = stats_.find(category);
        if (it == stats_.end()) return false;
        return it->second.rejected >= 3 && it->second.accepted == 0;
    }

    FeedbackStats Get(const std::wstring& category) const {
        auto it = stats_.find(category);
        return it == stats_.end() ? FeedbackStats{} : it->second;
    }

    void Clear() { stats_.clear(); }
    const std::map<std::wstring, FeedbackStats>& All() const { return stats_; }

    std::wstring Serialize() const {
        std::wstring out;
        for (const auto& kv : stats_) {
            out += kv.first + L"\t" + std::to_wstring(kv.second.accepted) + L"\t" + std::to_wstring(kv.second.rejected) + L"\n";
        }
        return out;
    }

    void Parse(const std::wstring& text) {
        stats_.clear();
        std::wistringstream ss(text);
        std::wstring line;
        while (std::getline(ss, line)) {
            if (line.empty()) continue;
            const size_t t1 = line.find(L'\t');
            const size_t t2 = (t1 == std::wstring::npos) ? std::wstring::npos : line.find(L'\t', t1 + 1);
            if (t1 == std::wstring::npos || t2 == std::wstring::npos) continue;
            const std::wstring cat = line.substr(0, t1);
            const int acc = std::max(0, _wtoi(line.substr(t1 + 1, t2 - t1 - 1).c_str()));
            const int rej = std::max(0, _wtoi(line.substr(t2 + 1).c_str()));
            if (!cat.empty()) stats_[cat] = {acc, rej};
        }
    }

private:
    std::map<std::wstring, FeedbackStats> stats_;
};

struct SelfMeterReading {
    double workingSetMb = 0.0;
    bool valid = false;
};

inline std::wstring FormatSelfMeter(const SelfMeterReading& r) {
    if (!r.valid) return L"Not measured";
    wchar_t buf[64]{};
    std::swprintf(buf, 64, L"%.1f MB RAM", r.workingSetMb);
    return buf;
}

}  // namespace ak
