#pragma once
// Component state rows for the Health Center. Pure text and arithmetic; the callers read the state.
#include <windows.h>
#include <string>
#include <vector>

namespace ak {

enum class CompState { Ok, Problem, Off, Unknown, Missing };   // Missing: optional and not installed; Off: switched off; Problem: damaged or not working

struct ComponentRow {
    std::wstring name;
    CompState state = CompState::Unknown;
    std::wstring detail, source, checked;
    std::vector<std::wstring> dependencies; // Item 57: explicit component dependencies
};

inline const wchar_t* CompStateText(CompState s) {
    return s == CompState::Ok ? L"Working" : s == CompState::Problem ? L"Problem" : s == CompState::Off ? L"Off" : s == CompState::Missing ? L"Not installed (optional)" : L"Unknown";
}

inline std::wstring ComponentDependenciesText(const ComponentRow& r) {
    if (r.dependencies.empty()) return L"No dependencies";
    std::wstring text = L"Requires: ";
    for (size_t i = 0; i < r.dependencies.size(); ++i) {
        if (i) text += L", ";
        text += r.dependencies[i];
    }
    return text;
}

// Item 57 + A6: a component is only healthy if its own state AND all required dependencies are Ok
inline bool CanOperate(CompState self, const std::vector<CompState>& depStates) {
    if (self != CompState::Ok) return false;
    for (CompState d : depStates) {
        if (d != CompState::Ok) return false;
    }
    return true;
}

// A component the person switched off, or one whose state is not known, is never restarted.
inline bool CanRestart(CompState s) { return s == CompState::Ok || s == CompState::Problem; }

inline std::wstring ComponentLine(const ComponentRow& r) {
    std::wstring line = r.name + L"  |  " + CompStateText(r.state);
    if (!r.detail.empty()) line += L"  |  " + r.detail;
    if (!r.dependencies.empty()) line += L"  |  " + ComponentDependenciesText(r);
    line += L"  |  source: " + (r.source.empty() ? std::wstring(L"none") : r.source);
    line += L"  |  checked " + (r.checked.empty() ? std::wstring(L"never") : r.checked);
    return line;
}

struct UsageSample { DWORD id = 0; ULONGLONG born = 0, tickMs = 0, cpu100ns = 0; };

// CPU share of the whole PC between two samples of the same process; negative when the two cannot be compared.
inline double UsageCpu(const UsageSample& before, const UsageSample& now, DWORD cores, double& seconds) {
    seconds = 0;
    if (!cores || before.id != now.id || before.born != now.born || now.tickMs <= before.tickMs || now.cpu100ns < before.cpu100ns) return -1;
    seconds = (now.tickMs - before.tickMs) / 1000.0;
    return (now.cpu100ns - before.cpu100ns) / (100000.0 * seconds * cores);
}

inline std::wstring UsageText(const UsageSample& before, const UsageSample& now, DWORD cores, ULONGLONG privateBytes, ULONGLONG workingSet) {
    double seconds = 0;
    const double cpu = UsageCpu(before, now, cores, seconds);
    wchar_t cpuText[96];
    if (cpu < 0) swprintf(cpuText, 96, L"CPU: check again to measure");
    else swprintf(cpuText, 96, L"CPU %.2f%% over %.0f s", cpu, seconds);
    return std::wstring(cpuText) + L"  |  private " + std::to_wstring(privateBytes / 1048576) + L" MiB  |  working set " +
           std::to_wstring(workingSet / 1048576) + L" MiB (includes shared pages)";
}

}  // namespace ak
