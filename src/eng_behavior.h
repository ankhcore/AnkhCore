#pragma once
#include "eng_procintel.h"

namespace ak {
struct BehaviorSignal { DWORD pid = 0; std::wstring image, evidence; unsigned confidence = 0; };
inline bool BehaviorUnderPath(std::wstring path, const wchar_t* root) {
    std::transform(path.begin(), path.end(), path.begin(), towlower);
    std::wstring r(root); std::transform(r.begin(), r.end(), r.begin(), towlower);
    return !r.empty() && path.find(r) == 0;
}
inline std::vector<BehaviorSignal> BehaviorScan(const std::vector<ProcRaw>& processes,
        const std::vector<std::wstring>& startupImages, const std::vector<std::pair<DWORD,DWORD>>& expectedParents,
        const std::wstring& tempRoot, const std::wstring& appDataRoot) {
    std::vector<BehaviorSignal> out;
    for (const auto& p : processes) {
        std::wstring ev; unsigned score = 0;
        if (!p.path.empty() && (BehaviorUnderPath(p.path, tempRoot.c_str()) || BehaviorUnderPath(p.path, appDataRoot.c_str()))) {
            ev += L"process image runs from Temp/AppData; "; score += 45;
        }
        for (const auto& s : startupImages) if (!s.empty() && Lower(s) == Lower(p.path)) { ev += L"image also has a startup entry; "; score += 30; break; }
        bool parentExpected = expectedParents.empty();
        for (const auto& pair : expectedParents) if (pair.first == p.pid && pair.second == p.ppid) { parentExpected = true; break; }
        if (!parentExpected) { ev += L"parent PID is outside the supplied expected-parent list; "; score += 25; }
        if (score) out.push_back({p.pid, p.path, ev, std::min(score, 100u)});
    }
    return out;
}
inline std::wstring BehaviorReportText(const std::vector<BehaviorSignal>& signals) {
    std::wstring out = L"Behavior indicators for review (not a malware verdict):\r\n";
    for (const auto& s : signals) out += L"PID " + std::to_wstring(s.pid) + L" — " + s.image + L" — " + s.evidence + L"confidence " + std::to_wstring(s.confidence) + L"%\r\n";
    return out;
}
}
