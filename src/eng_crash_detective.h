// eng_crash_detective.h - 4.0: Crash & Event Log Detective + Boot Profiler (pure parser + live wevtutil reader).
#pragma once
#include "base.h"
#include <sstream>
#include <string>
#include <vector>

namespace ak {

struct CrashFinding {
    std::wstring when;
    std::wstring source;
    int eventId = 0;
    std::wstring summary;
};

struct BootTiming {
    bool valid = false;
    int totalMs = 0;
    int mainPathMs = 0;
    int postBootMs = 0;
};

// Parses simple wevtutil /f:text output blocks for Event ID, Date, Source, and Task/Description lines.
inline std::vector<CrashFinding> ParseCrashEventText(const std::wstring& txt, size_t maxItems = 5) {
    std::vector<CrashFinding> out;
    std::wistringstream ss(txt);
    std::wstring line;
    CrashFinding cur{};
    bool inEvt = false;
    auto flush = [&] {
        if (inEvt && cur.eventId > 0 && out.size() < maxItems) out.push_back(cur);
        cur = CrashFinding{};
        inEvt = false;
    };
    while (std::getline(ss, line)) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.rfind(L"Event[", 0) == 0) {
            flush();
            inEvt = true;
            continue;
        }
        if (!inEvt) continue;
        auto valAfter = [&](const wchar_t* prefix, std::wstring& dst) {
            if (line.find(prefix) != std::wstring::npos) {
                const size_t c = line.find(L':');
                if (c != std::wstring::npos) {
                    dst = line.substr(c + 1);
                    while (!dst.empty() && dst.front() == L' ') dst.erase(dst.begin());
                    return true;
                }
            }
            return false;
        };
        std::wstring tmp;
        if (valAfter(L"Log Name:", tmp)) {}
        else if (valAfter(L"Source:", tmp)) cur.source = tmp;
        else if (valAfter(L"Date:", tmp)) cur.when = tmp;
        else if (valAfter(L"Event ID:", tmp)) cur.eventId = _wtoi(tmp.c_str());
        else if (cur.summary.empty() && line.find(L"Faulting application") != std::wstring::npos) cur.summary = line;
        else if (cur.summary.empty() && line.find(L"Description:") != std::wstring::npos) {}
        else if (cur.summary.empty() && !line.empty() && line[0] != L' ' && line.find(L':') == std::wstring::npos) cur.summary = line;
    }
    flush();
    return out;
}

inline BootTiming ParseBootEventText(const std::wstring& txt) {
    BootTiming bt{};
    auto extractMs = [&](const wchar_t* key) -> int {
        const size_t p = txt.find(key);
        if (p == std::wstring::npos) return 0;
        const size_t c = txt.find(L':', p);
        if (c == std::wstring::npos) return 0;
        return _wtoi(txt.c_str() + c + 1);
    };
    bt.totalMs = extractMs(L"BootTime");
    if (bt.totalMs <= 0) bt.totalMs = extractMs(L"Boot Duration");
    bt.mainPathMs = extractMs(L"MainPathBootTime");
    bt.postBootMs = extractMs(L"BootPostBootTime");
    bt.valid = bt.totalMs > 0;
    return bt;
}

inline std::wstring RunCrashDetectiveLive() {
    std::wstring out, appBuf, sysBuf;
    const std::wstring wevt = SysDir() + L"\\wevtutil.exe";
    RunCapture(wevt, L"qe Application /q:\"*[System[(EventID=1000 or EventID=1002)]]\" /c:4 /rd:true /f:text", [&](const std::wstring& l) { appBuf += l + L"\n"; }, 8000, true);
    RunCapture(wevt, L"qe System /q:\"*[System[(EventID=41 or EventID=1001 or EventID=6008)]]\" /c:3 /rd:true /f:text", [&](const std::wstring& l) { sysBuf += l + L"\n"; }, 8000, true);
    const auto appCrashes = ParseCrashEventText(appBuf, 4);
    const auto sysCrashes = ParseCrashEventText(sysBuf, 3);

    if (appCrashes.empty() && sysCrashes.empty()) {
        out = L"سجل الأعطال الأخير نضيف — مفيش أي انهيار برامج (AppCrash) أو إعادة تشغيل مفاجئة (Kernel-Power 41) مسجلة مؤخراً.";
    } else {
        out = L"آخر الأحداث المسجلة في سجل الأعطال:\n";
        for (const auto& f : sysCrashes) {
            out += L"• [System ID " + std::to_wstring(f.eventId) + L"] " + f.when + L" (" + f.source + L")\n";
        }
        for (const auto& f : appCrashes) {
            out += L"• [App ID " + std::to_wstring(f.eventId) + L"] " + f.when + (f.summary.empty() ? L"" : L" — " + f.summary) + L"\n";
        }
    }
    const ULONGLONG upMin = GetTickCount64() / 60000ULL;
    out += L"\n• وقت تشغيل الويندوز الحالي (Uptime): " + std::to_wstring(upMin) + L" دقيقة.";
    return out;
}

}  // namespace ak
