// AnkhCore 3.1 System Care - AutoCare. No service and no background loop: a Windows scheduled task starts AnkhCore, which asks
// this file whether to run, cleans only what is allowed, records it and exits. It never changes the registry.
#pragma once
#include "smart_cleaner.h"

namespace ak::util {

enum class CareMode { Manual, Silent, Smart };            // Manual = scan and report only
enum class CareSchedule { Daily, Weekly, Monthly, EveryNDays, WhenIdle, AtStartup };
struct AutoCareConfig {
    bool enabled = false, paused = false;                 // off until the user turns it on
    CareMode mode = CareMode::Manual;
    CareSchedule schedule = CareSchedule::Weekly;
    int everyDays = 3, hour = 14, minute = 0;
    std::set<std::wstring> categories;                    // what the user allowed it to clean (SAFE ones only take effect)
    bool onlyOnPower = true;
    int minBatteryPercent = 40;                           // used when battery runs are allowed
    int maxCpuPercent = 50;
    uint64_t smartThresholdBytes = 500ull << 20;          // Smart mode cleans once this much can be freed, or the drive is nearly full
};
struct AutoCareConditions {
    uint64_t now = 0, lastRun = 0;                        // FILETIME ticks; lastRun = last completed run (0 = never)
    int cpuPercent = -1;                                  // -1 = unknown
    bool onBattery = false;
    int batteryPercent = -1;
    bool updateActive = false, busyScreen = false;        // busyScreen = full screen, a game or a presentation
    bool runNow = false;                                  // the user pressed "Run now"
};
enum class CareDecision { Run, NotDue, Disabled, Postpone };
struct CareGate { CareDecision decision = CareDecision::Disabled; std::wstring reason; };
constexpr uint64_t kHourTicks = 36000000000ull;
inline uint64_t AutoCareInterval(const AutoCareConfig& c) {
    const uint64_t day = 24 * kHourTicks;
    switch (c.schedule) {                                 // a few hours short, so a run slightly earlier than last time still counts
        case CareSchedule::Weekly: return 7 * day - 12 * kHourTicks;
        case CareSchedule::Monthly: return 27 * day;
        case CareSchedule::EveryNDays: return static_cast<uint64_t>(std::clamp(c.everyDays, 1, 365)) * day - 4 * kHourTicks;
        default: return 20 * kHourTicks;                  // daily, idle, startup: at most once a day
    }
}
// A missed run is simply still due the next time the task starts.
inline CareGate AutoCareGate(const AutoCareConfig& c, const AutoCareConditions& x) {
    auto postpone = [](const std::wstring& why) { return CareGate{ CareDecision::Postpone, why }; };
    if (!x.runNow) {
        if (!c.enabled) return { CareDecision::Disabled, L"AutoCare is off." };
        if (c.paused) return { CareDecision::Disabled, L"AutoCare is paused." };
        // A clock set back must not block AutoCare forever.
        if (x.lastRun && x.now >= x.lastRun && x.now - x.lastRun < AutoCareInterval(c)) return { CareDecision::NotDue, L"The next run is not due yet." };
    }
    if (x.updateActive) return postpone(L"Windows is installing updates.");
    if (!x.runNow) {
        if (x.busyScreen) return postpone(L"A full-screen program or presentation is open.");
        if (x.cpuPercent > c.maxCpuPercent) return postpone(L"The processor is busy (" + std::to_wstring(x.cpuPercent) + L"%).");
        if (x.onBattery && c.onlyOnPower) return postpone(L"The computer is running on battery.");
        if (x.onBattery && x.batteryPercent >= 0 && x.batteryPercent < c.minBatteryPercent) return postpone(L"The battery is low.");
    }
    return { CareDecision::Run, L"" };
}
struct AutoCareAction { std::set<std::wstring> clean; std::wstring summary; };
// What may be removed without asking: only SAFE categories the user switched on. REVIEW items (the Recycle Bin and custom rules
// included) are reported, never removed.
inline AutoCareAction AutoCareChoose(const AutoCareConfig& c, const CleanScan& scan, uint64_t driveTotal, uint64_t driveFree) {
    AutoCareAction a;
    if (scan.cancelled) { a.summary = L"The scan was not finished, so nothing was removed."; return a; }
    if (c.mode == CareMode::Manual) { a.summary = L"Scan only. Open AnkhCore to review and clean."; return a; }
    uint64_t bytes = 0;
    for (const auto& r : scan.categories)
        if (r.category.cls == CleanClass::Safe && !r.category.custom && r.blocked.empty() && !r.files.empty() && c.categories.count(r.category.id)) {
            a.clean.insert(r.category.id); bytes += r.bytes;
        }
    if (c.mode == CareMode::Smart && bytes < c.smartThresholdBytes && !(driveTotal && driveFree * 10 < driveTotal)) {
        a.clean.clear();
        a.summary = L"Only " + FormatBytes(bytes) + L" could be freed: not worth cleaning yet.";
        return a;
    }
    a.summary = a.clean.empty() ? L"There was nothing to clean." : FormatBytes(bytes) + L" selected for cleaning.";
    return a;
}
struct AutoCareRun {
    CareGate gate;
    bool ran = false;
    CleanScan scan;
    AutoCareAction action;
    CleanReportOut report;
};
// One AutoCare run. Every outcome, including "postponed", is written to the history file.
inline AutoCareRun RunAutoCare(const AutoCareConfig& config, const AutoCareConditions& conditions, const std::vector<CleanCategory>& categories,
                               const std::set<std::wstring>& exclusions, const CleanEnv& env, const std::wstring& historyFile,
                               uint64_t driveTotal, uint64_t driveFree, const std::atomic<bool>* cancel = nullptr) {
    AutoCareRun r;
    r.gate = AutoCareGate(config, conditions);
    if (r.gate.decision != CareDecision::Run) {
        if (r.gate.decision == CareDecision::Postpone) AppendLine(historyFile, NowText(true) + L"  AutoCare  postponed - " + r.gate.reason);
        return r;
    }
    r.scan = SmartScan(categories, exclusions, env, cancel);
    r.action = AutoCareChoose(config, r.scan, driveTotal, driveFree);
    AppendLine(historyFile, NowText(true) + L"  AutoCare  " + r.action.summary);
    if (!r.action.clean.empty()) {
        r.report = SmartClean(r.scan, r.action.clean, {}, env, cancel);   // no REVIEW approvals, ever
        LogCleanReport(historyFile, r.report, L"AutoCare");
    }
    r.ran = !r.scan.cancelled && !r.report.cancelled;     // only a completed run moves the schedule on
    return r;
}

// ---------------------------------------------------------------- live conditions
inline int SampleCpuPercent(DWORD ms = 1000) {
    auto read = [](uint64_t& idle, uint64_t& all) {
        FILETIME i, k, u;
        if (!GetSystemTimes(&i, &k, &u)) return false;
        auto v = [](const FILETIME& f) { return (static_cast<uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
        idle = v(i); all = v(k) + v(u);
        return true;
    };
    uint64_t i0, a0, i1, a1;
    if (!read(i0, a0)) return -1;
    Sleep(ms);
    if (!read(i1, a1) || a1 <= a0) return -1;
    return static_cast<int>(100 - std::min<uint64_t>(100, (i1 - i0) * 100 / (a1 - a0)));
}
inline AutoCareConditions LiveCareConditions(uint64_t lastRun) {
    AutoCareConditions x;
    FILETIME f; GetSystemTimeAsFileTime(&f);
    x.now = (static_cast<uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime;
    x.lastRun = lastRun;
    x.cpuPercent = SampleCpuPercent();
    SYSTEM_POWER_STATUS p{};
    if (GetSystemPowerStatus(&p)) {
        x.onBattery = p.ACLineStatus == 0;
        x.batteryPercent = p.BatteryLifePercent <= 100 ? p.BatteryLifePercent : -1;
    }
    x.updateActive = WindowsUpdateActive();
    QUERY_USER_NOTIFICATION_STATE s;
    if (SUCCEEDED(SHQueryUserNotificationState(&s))) x.busyScreen = s == QUNS_BUSY || s == QUNS_RUNNING_D3D_FULL_SCREEN || s == QUNS_PRESENTATION_MODE;
    return x;
}

// ---------------------------------------------------------------- the scheduled task
inline std::wstring XmlText(const std::wstring& s) {
    std::wstring o;
    for (wchar_t c : s) o += c == L'&' ? L"&amp;" : c == L'<' ? L"&lt;" : c == L'>' ? L"&gt;" : c == L'"' ? L"&quot;" : std::wstring(1, c);
    return o;
}
// Task Scheduler definition for `exe --autocare`. The task starts a missed run when the computer is available again, never runs
// two at once and, if AnkhCore reports "postponed" (a non-zero exit code), tries again 30 minutes later, three times.
inline std::wstring AutoCareTaskXml(const AutoCareConfig& c, const std::wstring& exe, const std::wstring& userSid) {
    wchar_t start[40];
    swprintf(start, 40, L"2026-01-01T%02d:%02d:00", std::clamp(c.hour, 0, 23), std::clamp(c.minute, 0, 59));
    auto calendar = [&](const std::wstring& by) { return L"<CalendarTrigger><StartBoundary>" + std::wstring(start) + L"</StartBoundary>" + by + L"</CalendarTrigger>"; };
    std::wstring trigger;
    switch (c.schedule) {
        case CareSchedule::Daily: trigger = calendar(L"<ScheduleByDay><DaysInterval>1</DaysInterval></ScheduleByDay>"); break;
        case CareSchedule::EveryNDays: trigger = calendar(L"<ScheduleByDay><DaysInterval>" + std::to_wstring(std::clamp(c.everyDays, 1, 365)) + L"</DaysInterval></ScheduleByDay>"); break;
        case CareSchedule::Weekly: trigger = calendar(L"<ScheduleByWeek><DaysOfWeek><Friday /></DaysOfWeek><WeeksInterval>1</WeeksInterval></ScheduleByWeek>"); break;
        case CareSchedule::Monthly:
            trigger = calendar(L"<ScheduleByMonth><DaysOfMonth><Day>1</Day></DaysOfMonth><Months><January /><February /><March /><April /><May /><June /><July /><August /><September /><October /><November /><December /></Months></ScheduleByMonth>");
            break;
        case CareSchedule::WhenIdle: trigger = L"<IdleTrigger />"; break;
        case CareSchedule::AtStartup: trigger = L"<LogonTrigger><UserId>" + XmlText(userSid) + L"</UserId><Delay>PT5M</Delay></LogonTrigger>"; break;
    }
    const std::wstring battery = c.onlyOnPower ? L"true" : L"false";
    return L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
           L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
           L"<RegistrationInfo><Description>AnkhCore AutoCare</Description></RegistrationInfo>"
           L"<Triggers>" + trigger + L"</Triggers>"
           L"<Principals><Principal id=\"Author\"><UserId>" + XmlText(userSid) + L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals>"
           L"<Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>"
           L"<DisallowStartIfOnBatteries>" + battery + L"</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>" + battery + L"</StopIfGoingOnBatteries>"
           L"<StartWhenAvailable>true</StartWhenAvailable><RunOnlyIfNetworkAvailable>false</RunOnlyIfNetworkAvailable>"
           L"<Enabled>" + (c.enabled && !c.paused ? L"true" : L"false") + L"</Enabled>"
           L"<ExecutionTimeLimit>PT1H</ExecutionTimeLimit><Priority>7</Priority>"
           L"<RestartOnFailure><Interval>PT30M</Interval><Count>3</Count></RestartOnFailure></Settings>"
           L"<Actions Context=\"Author\"><Exec><Command>" + XmlText(exe) + L"</Command><Arguments>--autocare</Arguments></Exec></Actions></Task>";
}

}  // namespace ak::util
