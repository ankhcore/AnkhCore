// AnkhCore 2027 — Smart Context Profiles Engine (Gaming / Battery / Focus / Default).
// Evaluates active system context with priority + hysteresis cooldown so alt-tabbing does not flap profiles.
// Pure evaluator + Win32 probe; unit-tested in tests/test_base.cpp.
#pragma once
#include "base.h"
#include <string>
#include <vector>

namespace ak {

enum class ContextMode {
    Default = 0,
    Gaming = 1,
    Battery = 2,
    Focus = 3,
    Creative, Streaming, Cinema, Silent, Custom, Count,
};

inline const wchar_t* ContextModeName(ContextMode m) {
    switch (m) {
        case ContextMode::Gaming:  return L"Gaming";
        case ContextMode::Battery: return L"Battery Saver";
        case ContextMode::Focus:   return L"Focus / Work";
        case ContextMode::Creative: return L"Creative";
        case ContextMode::Streaming: return L"Streaming";
        case ContextMode::Cinema: return L"Cinema";
        case ContextMode::Silent: return L"Silent";
        case ContextMode::Custom: return L"Custom";
        default: return L"Default";
    }
}

struct ContextSignals {
    bool onBattery = false;
    int batteryPercent = 100;
    bool fullscreenApp = false;
    std::wstring foregroundExe;
    int localMinute = -1;
};

struct ContextRuleConfig {
    bool autoEnabled = false;   // opt-in
    int batteryThresholdPct = 95;
    uint64_t hysteresisSec = 8;
    std::wstring gamingExes = L"";
    std::wstring focusExes = L"Code.exe,devenv.exe,figma.exe,Photoshop.exe,Resolve.exe";
    bool pauseClipboardInGaming = true;
    bool suppressToastsInGaming = true;
    bool reduceMotionOnBattery = true;
    bool customPause = false, customQuiet = true, customCalm = false;
    std::wstring customExes;
    std::wstring creativeExes, streamingExes, cinemaExes, silentExes;
    int customStart = -1, customEnd = -1;
    bool calmGaming = false, quietBattery = false;
};

struct ContextProfileEffects {
    ContextMode active = ContextMode::Default;
    bool manualLocked = false;
    bool pauseClipboard = false;
    bool suppressToasts = false;
    bool reduceMotion = false;
};

inline bool ContextExeInList(const std::wstring& exe, const std::wstring& csv) {
    if (exe.empty() || csv.empty()) return false;
    const std::wstring t = Lower(exe);
    for (const auto& item : Split(csv, L',')) {
        const auto begin = item.find_first_not_of(L" \t");
        if (begin == std::wstring::npos) continue;
        const std::wstring p = Lower(item.substr(begin,item.find_last_not_of(L" \t")-begin+1));
        if (!p.empty() && p == t) return true;
    }
    return false;
}

inline int ProfileMinute(const std::wstring& t) {
    if (t.size() != 5 || t[2] != L':') return -1;
    for (int i : {0,1,3,4}) if (t[i] < L'0' || t[i] > L'9') return -1;
    int h = (t[0]-L'0')*10 + t[1]-L'0', m = (t[3]-L'0')*10 + t[4]-L'0';
    return h < 24 && m < 60 ? h*60+m : -1;
}
// The proactive health scan is read-only. Manual scans always remain available.
inline bool AutoHealthDue(unsigned tick, const std::wstring& when, int minute, int today, int lastDay) {
    if (when == L"periodic") return tick >= 180 && (tick - 180) % (4 * 3600) == 0;
    const int target = ProfileMinute(when);
    return target >= 0 && today > 0 && today != lastDay && minute == target;
}
inline bool InProfileWindow(int now, int start, int end) {
    if (now < 0 || start < 0 || end < 0 || now >= 1440 || start >= 1440 || end >= 1440 || start == end) return false;
    return start < end ? now >= start && now < end : now >= start || now < end;
}
inline ContextMode ContextClassifySignals(const ContextSignals& sig, const ContextRuleConfig& cfg) {
    if (!cfg.autoEnabled) return ContextMode::Default;
    // Explicit privacy choices take precedence over a fullscreen/game heuristic.
    if (ContextExeInList(sig.foregroundExe,cfg.silentExes)) return ContextMode::Silent;
    if (ContextExeInList(sig.foregroundExe,cfg.streamingExes)) return ContextMode::Streaming;
    if (InProfileWindow(sig.localMinute, cfg.customStart, cfg.customEnd)) return ContextMode::Custom;
    if (ContextExeInList(sig.foregroundExe, cfg.customExes)) return ContextMode::Custom;
    if (sig.fullscreenApp && ContextExeInList(sig.foregroundExe,cfg.cinemaExes)) return ContextMode::Cinema;
    if (ContextExeInList(sig.foregroundExe,cfg.creativeExes)) return ContextMode::Creative;
    if (sig.fullscreenApp || ContextExeInList(sig.foregroundExe, cfg.gamingExes)) {
        return ContextMode::Gaming;
    }
    if (sig.onBattery && sig.batteryPercent >= 0 && sig.batteryPercent <= 100 && sig.batteryPercent <= cfg.batteryThresholdPct) {
        return ContextMode::Battery;
    }
    if (ContextExeInList(sig.foregroundExe, cfg.focusExes)) {
        return ContextMode::Focus;
    }
    return ContextMode::Default;
}

inline bool ProfileAllowsToast(bool quiet, bool error) { return !quiet || error; }
inline bool ProfilePausesClipboard(bool paused, const ContextProfileEffects& effects) {
    return paused || effects.pauseClipboard;
}

class ContextEngine {
public:
    void SetManualLock(bool locked, ContextMode mode) {
        manualLocked_ = locked;
        if (!locked) { active_ = pending_ = ContextMode::Default; pendingSinceSec_ = 0; }
        if (locked) {
            active_ = mode;
            pending_ = mode;
            pendingSinceSec_ = 0;
        }
    }

    ContextMode CycleManual(uint64_t nowSec) {
        const int next = (static_cast<int>(active_) + 1) % static_cast<int>(ContextMode::Count);
        SetManualLock(next != 0, static_cast<ContextMode>(next));
        lastSwitchSec_ = nowSec;
        return active_;
    }

    ContextMode Update(const ContextSignals& sig, const ContextRuleConfig& cfg, uint64_t nowSec) {
        if (manualLocked_) return active_;
        const ContextMode desired = ContextClassifySignals(sig, cfg);
        if (desired == active_) {
            pending_ = active_;
            pendingSinceSec_ = 0;
            return active_;
        }
        // Apply privacy restrictions immediately. Keep them on during brief focus changes.
        if (desired == ContextMode::Streaming || desired == ContextMode::Silent ||
            !cfg.autoEnabled || cfg.hysteresisSec == 0) {
            active_ = pending_ = desired;
            lastSwitchSec_ = nowSec;
            pendingSinceSec_ = 0;
            return active_;
        }
        if (pending_ != desired || nowSec < pendingSinceSec_) {
            pending_ = desired;
            pendingSinceSec_ = nowSec;
            return active_;
        }
        if (nowSec >= pendingSinceSec_ && (nowSec - pendingSinceSec_) >= cfg.hysteresisSec) {
            active_ = desired;
            pendingSinceSec_ = 0;
            lastSwitchSec_ = nowSec;
        }
        return active_;
    }

    ContextProfileEffects CurrentEffects(const ContextRuleConfig& cfg) const {
        ContextProfileEffects ef;
        ef.active = active_;
        ef.manualLocked = manualLocked_;
        if (active_ == ContextMode::Gaming) {
            ef.reduceMotion = cfg.calmGaming;
            ef.pauseClipboard = cfg.pauseClipboardInGaming;
            ef.suppressToasts = cfg.suppressToastsInGaming;
        } else if (active_ == ContextMode::Battery) {
            ef.suppressToasts = cfg.quietBattery;
            ef.reduceMotion = cfg.reduceMotionOnBattery;
        } else if (active_ == ContextMode::Custom) {
            ef.pauseClipboard = cfg.customPause;
            ef.suppressToasts = cfg.customQuiet;
            ef.reduceMotion = cfg.customCalm;
        } else if (active_ == ContextMode::Streaming || active_ == ContextMode::Silent) {
            ef.pauseClipboard = ef.suppressToasts = true;
            ef.reduceMotion = active_ == ContextMode::Silent;
        } else if (active_ == ContextMode::Creative || active_ == ContextMode::Cinema) {
            ef.reduceMotion = true;
            ef.suppressToasts = active_ == ContextMode::Cinema;
        } else if (active_ == ContextMode::Focus) {
            ef.suppressToasts = true;
        }
        return ef;
    }

    ContextMode Active() const { return active_; }
    bool IsManualLocked() const { return manualLocked_; }

private:
    ContextMode active_ = ContextMode::Default;
    ContextMode pending_ = ContextMode::Default;
    uint64_t pendingSinceSec_ = 0;
    uint64_t lastSwitchSec_ = 0;
    bool manualLocked_ = false;
};

inline ContextSignals ProbeLiveContextSignals() {
    ContextSignals s;
    SYSTEMTIME local{}; GetLocalTime(&local); s.localMinute = local.wHour*60 + local.wMinute;
    SYSTEM_POWER_STATUS pwr{};
    if (GetSystemPowerStatus(&pwr)) {
        s.onBattery = (pwr.ACLineStatus == 0);
        s.batteryPercent = pwr.BatteryLifePercent <= 100 ? pwr.BatteryLifePercent : -1;
    }
    QUERY_USER_NOTIFICATION_STATE ns{};
    if (SUCCEEDED(SHQueryUserNotificationState(&ns))) {
        s.fullscreenApp = (ns == QUNS_RUNNING_D3D_FULL_SCREEN || (ns == QUNS_BUSY && BusyIsRealFullScreen()));
    }
    if (HWND fg = GetForegroundWindow()) {
        DWORD pid = 0;
        GetWindowThreadProcessId(fg, &pid);
        if (pid) {
            if (HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
                wchar_t buf[MAX_PATH]{};
                DWORD len = MAX_PATH;
                if (QueryFullProcessImageNameW(hp, 0, buf, &len) && len > 0) {
                    s.foregroundExe = NameOf(std::wstring(buf, len));
                }
                CloseHandle(hp);
            }
        }
    }
    return s;
}

inline ContextEngine& CtxEngine() {
    static ContextEngine e;
    return e;
}

} // namespace ak
