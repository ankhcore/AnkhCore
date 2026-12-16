// eng_smart_rules.h - 4.0: Anubis Smart Rules & Context-Aware Quick Orbit profile selector (pure, unit-tested).
#pragma once
#include "base.h"
#include <string>
#include <vector>

namespace ak {

struct SmartRule {
    std::wstring id;
    std::wstring processExe;      // lowercase exe name, e.g. "code.exe"
    std::wstring workProfileId;   // e.g. "development", "gaming", "content"
    bool enabled = true;
};

inline std::vector<SmartRule> DefaultSmartRules() {
    return {
        {L"dev_vscode", L"code.exe", L"development", true},
        {L"dev_vs",     L"devenv.exe", L"development", true},
        {L"content_obs",L"obs64.exe", L"content", true},
    };
}

inline const SmartRule* MatchSmartRule(const std::vector<SmartRule>& rules, const std::wstring& exeName) {
    const std::wstring lo = Lower(exeName);
    if (lo.empty()) return nullptr;
    for (const auto& r : rules) {
        if (r.enabled && Lower(r.processExe) == lo) return &r;
    }
    return nullptr;
}

// Context-Aware Quick Orbit: suggests the best Orbit profile id for the foreground process.
inline std::wstring ContextOrbitProfileForExe(const std::wstring& exeName) {
    const std::wstring lo = Lower(exeName);
    if (lo == L"obs64.exe" || lo == L"photoshop.exe" || lo == L"resolve.exe" || lo == L"adobe premiere pro.exe") {
        return L"creator";
    }
    if (lo == L"snippingtool.exe" || lo == L"sharex.exe") {
        return L"capture";
    }
    if (lo == L"taskmgr.exe" || lo == L"mmc.exe" || lo == L"wt.exe" || lo == L"powershell.exe" || lo == L"cmd.exe") {
        return L"system";
    }
    return L"productivity";
}

}  // namespace ak
