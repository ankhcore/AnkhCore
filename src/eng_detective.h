// eng_detective.h - 3.9.0: System Detective, the pure part. "Why does my PC feel slow?" answered from measurements, never from a guess.
//
// Every finding carries a level and its evidence:
//   Confirmed  - a measurement says it directly (memory is at 93%, and chrome.exe holds 31% of it).
//   Probable   - the measurements point to it but do not prove it (hot and busy together: throttling is likely).
//   Unverified - a hypothesis worth a look that nothing measured supports yet. Always labelled so, never worded as a fact.
// A reading that could not be taken goes to "not checked"; it is never "fine". With nothing found the answer says so about what WAS checked.
// Nothing here changes anything; a finding only points to the page that shows more.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "eng_anubis_egy.h"   // AnubisAddr(): the rotating Egyptian term of address, shared with the rest of the engine

namespace ak {

enum class DetLevel { Confirmed = 0, Probable, Unverified };
inline const wchar_t* DetLevelName(DetLevel l) { return l == DetLevel::Confirmed ? L"Confirmed" : l == DetLevel::Probable ? L"Probable" : L"Unverified"; }

struct DetProc { std::wstring name; uint64_t bytes = 0; };
struct DetFacts {
    double cpu = -1, ram = -1;                 // percent, -1 = no reading
    double diskFreePct = -1;                   // free space of the system drive, -1 = unknown
    double cpuTemp = -1;                       // Celsius; -1 = no sensor reading
    uint64_t ramTotal = 0, uptimeMs = 0;
    std::vector<DetProc> topMemory;            // biggest first
    int hungWindows = -1;                      // -1 = not checked
    std::vector<std::wstring> hungNames;
    std::vector<std::wstring> servicesDown;
    bool servicesChecked = false;
};

struct DetFinding {
    std::wstring id;
    DetLevel level = DetLevel::Unverified;
    std::wstring title;
    std::vector<std::wstring> evidence;
    int page = -1;                             // the page that shows more (the app maps the id), -1 none
    std::wstring pageId;                       // "procmgr" "storage" "monitor" "services"
};
struct DetReport {
    std::vector<DetFinding> findings;
    std::vector<std::wstring> notChecked;
};

inline std::wstring DetPct(double v) { return std::to_wstring(static_cast<int>(v + .5)) + L"%"; }
inline std::wstring DetMB(uint64_t b) { return std::to_wstring(b >> 20) + L" MB"; }

inline DetReport DetectiveAnalyze(const DetFacts& f) {
    DetReport r;
    auto add = [&](const wchar_t* id, DetLevel l, std::wstring title, std::vector<std::wstring> ev, const wchar_t* pageId) {
        DetFinding d; d.id = id; d.level = l; d.title = std::move(title); d.evidence = std::move(ev); d.pageId = pageId; r.findings.push_back(std::move(d));
    };

    // ---- memory
    if (f.ram < 0 || f.ramTotal == 0) r.notChecked.push_back(L"Memory use");
    else if (f.ram >= 85) {
        const DetProc* big = f.topMemory.empty() ? nullptr : &f.topMemory[0];
        const double share = big && f.ramTotal ? 100.0 * static_cast<double>(big->bytes) / static_cast<double>(f.ramTotal) : 0;
        if (big && share >= 20) add(L"ram.one", DetLevel::Confirmed, L"One program holds a large part of the memory",
                                    {L"Memory in use: " + DetPct(f.ram), big->name + L" holds " + DetMB(big->bytes) + L" (" + DetPct(share) + L" of all memory)"}, L"procmgr");
        else {
            std::vector<std::wstring> ev{L"Memory in use: " + DetPct(f.ram)};
            for (size_t i = 0; i < f.topMemory.size() && i < 3; ++i) ev.push_back(f.topMemory[i].name + L": " + DetMB(f.topMemory[i].bytes));
            if (f.topMemory.empty()) r.notChecked.push_back(L"Which programs hold the memory");
            add(L"ram.many", DetLevel::Probable, L"Memory is nearly full, spread over several programs", ev, L"procmgr");
        }
    }
    // ---- drive space
    if (f.diskFreePct < 0) r.notChecked.push_back(L"System drive space");
    else if (f.diskFreePct < 10) add(L"disk.low", DetLevel::Confirmed, L"The system drive is almost full",
                                     {L"Free space: " + DetPct(f.diskFreePct) + L" (Windows needs room for updates and its swap file)"}, L"storage");
    // ---- processor and temperature
    if (f.cpu < 0) r.notChecked.push_back(L"Processor load");
    if (f.cpuTemp < 0) r.notChecked.push_back(L"CPU temperature (no sensor reading)");
    if (f.cpu >= 85 && f.cpuTemp >= 90)
        add(L"cpu.hot", DetLevel::Probable, L"The processor is busy and hot: it may be slowing itself down",
            {L"Load: " + DetPct(f.cpu), L"Temperature: " + std::to_wstring(static_cast<int>(f.cpuTemp + .5)) + L" \x00B0" L"C", L"Throttling itself was not measured"}, L"monitor");
    else if (f.cpu >= 85)
        add(L"cpu.busy", DetLevel::Unverified, L"The processor is busy, but which program is not measured here",
            {L"Load: " + DetPct(f.cpu), L"Look at the busiest programs in the Process Manager to find out"}, L"procmgr");
    else if (f.cpuTemp >= 90 && f.cpu >= 0 && f.cpu < 40)
        add(L"cpu.coolingguess", DetLevel::Unverified, L"Hot at a low load: cooling or airflow may be the cause (a guess)",
            {L"Temperature: " + std::to_wstring(static_cast<int>(f.cpuTemp + .5)) + L" \x00B0" L"C at a load of " + DetPct(f.cpu), L"Nothing measured shows why"}, L"monitor");
    // ---- windows that do not answer
    if (f.hungWindows < 0) r.notChecked.push_back(L"Programs that do not answer");
    else if (f.hungWindows > 0) {
        std::vector<std::wstring> ev{std::to_wstring(f.hungWindows) + L" window(s) are not answering"};
        for (size_t i = 0; i < f.hungNames.size() && i < 4; ++i) ev.push_back(f.hungNames[i]);
        add(L"hung", DetLevel::Confirmed, L"A program is not answering", ev, L"procmgr");
    }
    // ---- services
    if (!f.servicesChecked) r.notChecked.push_back(L"Critical Windows services");
    else if (!f.servicesDown.empty()) {
        std::vector<std::wstring> ev;
        for (const auto& s : f.servicesDown) ev.push_back(s + L" is stopped but should start with Windows");
        add(L"svc", DetLevel::Confirmed, L"An important Windows service is stopped", ev, L"services");
    }
    // ---- a long session with a full memory: likely, not proven
    if (f.uptimeMs > 14ull * 24 * 3600 * 1000 && f.ram >= 80)
        add(L"uptime", DetLevel::Probable, L"The PC has not restarted for a long time and memory is high",
            {L"Up for " + std::to_wstring(f.uptimeMs / (24ull * 3600 * 1000)) + L" days", L"Memory in use: " + DetPct(f.ram), L"A restart often helps, but it was not shown to be the cause"}, L"");

    std::stable_sort(r.findings.begin(), r.findings.end(), [](const DetFinding& a, const DetFinding& b) { return static_cast<int>(a.level) < static_cast<int>(b.level); });
    return r;
}

// One honest line for the top of the card.
inline std::wstring DetHeadline(const DetReport& r) {
    if (r.findings.empty())
        return r.notChecked.empty() ? L"Nothing was found in what was checked."
                                    : L"Nothing was found in what could be checked. " + std::to_wstring(r.notChecked.size()) + L" item(s) could not be checked.";
    int c = 0, p = 0, u = 0;
    for (const auto& d : r.findings) (d.level == DetLevel::Confirmed ? c : d.level == DetLevel::Probable ? p : u)++;
    return std::to_wstring(c) + L" confirmed, " + std::to_wstring(p) + L" probable, " + std::to_wstring(u) + L" unverified.";
}

// What Anubis says (Egyptian Arabic): the level is always spoken, a guess is never worded as a fact.
inline std::wstring DetEnglish(const DetReport& report) {
    std::wstring text=report.findings.empty() ? L"No clear cause in the measurements available." : L"Local checks:";
    for (const auto& finding: report.findings) {
        text += L"\n" + std::wstring(DetLevelName(finding.level)) + L": " + finding.title;
        for (const auto& detail:finding.evidence) text += L"\n  - " + detail;
    }
    if (!report.notChecked.empty()) {
        text += L"\nNot checked: ";
        for (size_t i=0;i<report.notChecked.size();++i) text += (i ? L", " : L"") + report.notChecked[i];
    }
    return text + L"\nNo settings changed.";
}
inline std::wstring DetSpeech(const DetReport& r) {
    if (r.findings.empty()) return L"فحصت اللي أقدر أقيسه ومالقيتش حاجة واضحة بتبطّأ الجهاز" + AnubisAddr() + L". ده مش معناه إنه سليم 100%، معناه إن القياسات اللي معايا مفيهاش مشكلة." + (r.notChecked.empty() ? std::wstring() : L" وفيه حاجات ماقدرتش أقيسها: " + r.notChecked[0] + (r.notChecked.size() > 1 ? L" وغيرها." : L"."));
    std::wstring s = L"دي نتيجة الفحص" + AnubisAddr() + L":\n";
    for (const auto& d : r.findings) {
        const wchar_t* tag = d.level == DetLevel::Confirmed ? L"✅ مؤكد" : d.level == DetLevel::Probable ? L"🟡 محتمل" : L"❔ تخمين لسه ماتأكدش";
        s += std::wstring(tag) + L": " + d.title + L"\n";
        for (const auto& e : d.evidence) s += L"   - " + e + L"\n";
    }
    if (!r.notChecked.empty()) { s += L"ماقدرتش أقيس: "; for (size_t i = 0; i < r.notChecked.size(); ++i) s += (i ? L"، " : L"") + r.notChecked[i]; s += L"\n"; }
    s += L"ما غيّرتش أي حاجة. تحب أفتح لك الصفحة المناسبة؟";
    return s;
}

}  // namespace ak
