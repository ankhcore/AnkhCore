// eng_actions.h - Anubis Omega 2: the Action Registry, the pure part. Everything Anubis can DO is one entry here, as data.
//
// An action has an id, a name, a description, the parameters it takes and the rule each parameter must pass, what permission it needs, how risky it
// is, how it is executed, what result to expect, how to undo it, and what is written to the operation history. The language model (or the plain-speech
// parser) can only NAME a registered action; the parameters are validated here before anything runs; an unknown id or a parameter that does not pass
// is refused. No action runs a command line that came from text: the executors are the app's own functions (see actions_live.h).
// Pure (no Windows calls), so each rule is unit-tested.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ak {

enum class ActRisk { None = 0, Low, Medium, High };               // None: only reads or says something
enum class ActPerm { Free, Confirm, Admin };                      // Confirm: the person is asked first; Admin: needs the elevated app
enum class ActUndo { NotNeeded, Reversible, Manual };             // Reversible: the app keeps what it needs to put it back; Manual: how to undo is explained
enum class ActParamType { Text, ModId, OnOff, Number };

struct ActParam { std::wstring name; ActParamType type = ActParamType::Text; bool required = true; int minV = 0, maxV = 0; };
struct ActionDef {
    std::wstring id, nameEn, nameAr, description;
    std::vector<ActParam> params;
    ActPerm perm = ActPerm::Free;
    ActRisk risk = ActRisk::None;
    ActUndo undo = ActUndo::NotNeeded;
    std::wstring executor;       // the app function that runs it (documentation + a test checks it is named)
    std::wstring expected;       // what the person should see when it worked
    std::wstring rollback;       // how it is undone
    bool changes = false;        // does it change anything on this PC
    bool offline = true;         // runs without the internet
};

inline const std::vector<ActionDef>& ActionRegistry() {
    static const std::vector<ActionDef> v = {
        {L"device_window", L"Device report", L"تقرير الجهاز", L"Sampled GPU load, component energy and network variation.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Sampled GPU load, component energy and network variation or a coverage notice.", L"", false, true},
        {L"startup_impact", L"Startup impact", L"تأثير بدء التشغيل", L"Slow startup applications recorded by Windows.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Slow startup applications recorded by Windows or a coverage notice.", L"", false, true},
        {L"driver_health", L"Device status codes", L"حالة التعريفات", L"Device Manager problem codes, including disabled devices.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Device Manager problem codes, including disabled devices or a coverage notice.", L"", false, true},
        {L"crash_window", L"Crash history", L"سجل الأعطال", L"Pressure readings during the five minutes before each event.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Pressure readings during the five minutes before each event or a coverage notice.", L"", false, true},
        {L"service_tree", L"Service dependencies", L"تبعيات خدمة", L"Service dependency tree up to four levels.",
         {{L"service",ActParamType::Text,true,1,256}}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Service dependency tree up to four levels or a coverage notice.", L"", false, true},
        {L"ai_usage", L"AI usage", L"استهلاك الذكاء", L"Per-provider session latency, success, reported tokens and cost.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Per-provider session latency, success, reported tokens and cost or a coverage notice.", L"", false, true},
        {L"capability_health", L"Capability signature", L"تحقق من القدرات", L"Signature and schema status of the shipped capability file.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Signature and schema status of the shipped capability file or a coverage notice.", L"", false, true},
        {L"windhawk_mod", L"Turn a Ptah mod on or off", L"تشغيل أو إيقاف مود في Ptah", L"Enables or disables one installed Ptah mod through the Ptah command line, then reads the state back.",
         {{L"mod", ActParamType::ModId, true, 0, 0}, {L"mode", ActParamType::OnOff, true, 0, 0}}, ActPerm::Free, ActRisk::Low, ActUndo::Reversible,
         L"AnubisRunWh (windhawk-cli mod enable/disable)", L"The mod's state read back equals the request; a \"put it back\" reply is offered.", L"The same action with the opposite mode (offered right after).", true, true},
        {L"ram_clean", L"Free memory", L"تفضية الرام", L"Trims what programs hold in memory (working sets). Closes nothing.",
         {}, ActPerm::Free, ActRisk::Low, ActUndo::NotNeeded, L"RamTrimWorkingSets", L"The available memory before and after; no claim of a gain when there is none.", L"Not needed: Windows gives the memory back to a program when it needs it.", true, true},
        {L"ram_status", L"Memory status", L"حالة الرام", L"Says how much memory is used and which programs use most.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"RamNow + RamReadTopUsers", L"Percent used and the top programs.", L"", false, true},
        {L"health_scan", L"Scan this PC", L"فحص الجهاز", L"Reads the state of the PC and lists what needs attention. Changes nothing.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisScanQuiet", L"A summary of what was found.", L"", false, true},
        {L"device_status", L"Device status", L"حالة الجهاز", L"Says the PC's status right now (CPU, internet, last scan result) instantly, with no new scan.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisDeviceStatusText", L"An instant one-line status.", L"", false, true},
        {L"disk_space_status", L"Disk space status", L"مساحة التخزين", L"Says how much free space is left on the system drive right now, from the last reading. No new scan.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisDiskSpaceText", L"An instant free/total line.", L"", false, true},
        {L"clear_chat", L"Clear Anubis chat", L"تنضيف شات أنوبيس", L"Clears the Anubis chat history and starts a fresh conversation. Nothing on the PC changes.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"clear_chat", L"The chat view is empty again.", L"", false, true},
        {L"dismiss_popup", L"Dismiss Anubis card", L"تجاهل كارت أنوبيس", L"Closes the small Anubis card on the screen right now. The chat history and anything else stay as they are.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"dismiss_popup", L"The on-screen card disappears.", L"", false, true},
        {L"cpu_guard_report", L"CPU heat guard report", L"تقرير حارس حرارة المعالج", L"Says what the CPU heat guard last did and why (or its current state) instantly, from the last reading. No new scan, nothing changes.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"cpu_guard_report", L"A line about the guard's last change or current cap.", L"", false, true},
        {L"clean_safe", L"Clean the safe junk files", L"تنضيف الملفات الزايدة الآمنة", L"Cleans what the last scan found safe to clean. Asks first; what is removed goes through the System Care rules.",
         {}, ActPerm::Confirm, ActRisk::Medium, ActUndo::Manual, L"AnubisCleanSafe (CareFixAllSafe)", L"The space freed and the items cleaned.", L"Files go to the recycle area or the quarantine of System Care where that applies; see the Care report.", true, true},
        {L"detective", L"Why is my PC slow?", L"ليه الجهاز بطيء", L"Reads memory, drive space, temperature, windows that do not answer and critical services; lists Confirmed, Probable and Unverified findings.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"DetectiveText", L"Findings with their evidence, and what could not be checked.", L"", false, true},
        {L"hunter", L"Process Hunter", L"صائد العمليات", L"Pick any window to inspect the program, signature, SHA-256 and startup behind it.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"HunterPickStart", L"Opens Process Manager with evidence for the picked window.", L"", false, true},
        {L"pc_advisor", L"Performance Advisor", L"مستشار أداء الجهاز", L"Classifies the PC hardware tier, recommends visual-effect presets and reports AnkhCore self-usage.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"OmegaPcAdvisorText", L"Tier classification, recommendation and AnkhCore memory.", L"", false, true},
        {L"wh_setting", L"Change a Ptah mod setting", L"تعديل إعداد مود بتاح", L"Updates one setting of an installed Ptah mod via CLI with read-back verification and rollback.",
         {{L"mod", ActParamType::ModId, true, 1, 80}, {L"key", ActParamType::Text, true, 1, 80}, {L"value", ActParamType::Text, true, 1, 160}},
         ActPerm::Free, ActRisk::Low, ActUndo::Reversible, L"AnubisRunWhSetting", L"The setting is written, read back and verified.", L"Restores the previous setting value.", true, true},
        {L"port_hunter", L"Port & Connection Inspector", L"مفتش المنافذ والاتصالات", L"Lists processes holding TCP ports or connections (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"EnumActiveTcpPorts", L"Listening/active ports with owning PID and program name.", L"", false, true},
        {L"crash_detective", L"Crash & Event Detective", L"محلل الأعطال وسجل الأحداث", L"Reads recent Windows Application/System crash events and uptime (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"RunCrashDetectiveLive", L"Recent AppCrash/Kernel-Power findings.", L"", false, true},
        {L"wh_conflicts", L"Ptah Conflict Check", L"فحص تعارضات مودات بتاح", L"Checks enabled Ptah mods for known overlapping targets (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"DetectWindhawkConflicts", L"Potential overlaps and recommendations.", L"", false, true},
        {L"health_trends", L"Predictive Health Trends", L"تحليل الاتجاهات الصحية", L"Summarizes multi-day temperature, disk and battery health trends (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnalyzeHealthTrends", L"Multi-day trend summary.", L"", false, true},
        {L"app_setting", L"Change an AnkhCore preference", L"تعديل إعداد في عنخ كور", L"Changes a reversible AnkhCore UI preference (clock format, quiet hours, theme, tone) with inline Undo.",
         {{L"key", ActParamType::Text, true, 1, 40}, {L"value", ActParamType::Text, true, 1, 80}},
         ActPerm::Free, ActRisk::Low, ActUndo::Reversible, L"AnubisAct(AppSetting)", L"Preference updated and applied.", L"Restores the previous preference value.", true, true},
        {L"screen_read", L"What is on my screen?", L"إيه اللي على الشاشة", L"Reads the control names of the window behind AnkhCore through UI Automation. No field text, no screenshot.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"ScreenSpeechNow", L"The buttons and messages found.", L"", false, true},
        {L"memory_remember", L"Remember a note", L"افتكر ملاحظة", L"Stores one note the person dictated, on this PC only. Secrets are refused.",
         {{L"text", ActParamType::Text, true, 1, 300}}, ActPerm::Free, ActRisk::Low, ActUndo::Reversible, L"AnubisMemoryHandle (MemAdd)", L"The note appears in Settings > Anubis AI > Memory.", L"\"forget ...\" or the Forget button.", true, true},
        {L"memory_forget", L"Forget notes", L"نسيان ملاحظات", L"Deletes the notes that contain the given words (or all of them).",
         {{L"text", ActParamType::Text, false, 0, 300}}, ActPerm::Free, ActRisk::Low, ActUndo::Manual, L"AnubisMemoryHandle (MemForget)", L"The number of notes removed.", L"A deleted note is gone; the person can tell Anubis again.", true, true},
        {L"profile_apply", L"Apply a work profile", L"تطبيق Profile شغل", L"Sets the Dashboard cards and Anubis / Watch switches of the chosen profile. Shows the exact list and asks first.",
         {{L"profile", ActParamType::Text, true, 1, 32}}, ActPerm::Confirm, ActRisk::Low, ActUndo::Reversible, L"ProfileApply", L"The profile is marked active.", L"\"Undo the last profile\" puts every value back.", true, true},
    };
    return v;
}
inline const ActionDef* ActionFind(const std::wstring& id) { for (const auto& a : ActionRegistry()) if (a.id == id) return &a; return nullptr; }

// ---------------------------------------------------------------- parameter validation
inline bool ActionModIdOk(const std::wstring& s) {   // a Windhawk mod id: letters, digits, @ . _ - only
    if (s.empty() || s.size() > 80) return false;
    for (wchar_t c : s) { const bool ok = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'@' || c == L'.' || c == L'_' || c == L'-'; if (!ok) return false; }
    return s.find(L"..") == std::wstring::npos;
}
// Empty string: valid. Otherwise why the request is refused.
inline std::wstring ActionValidate(const std::wstring& id, const std::map<std::wstring, std::wstring>& params) {
    const ActionDef* a = ActionFind(id);
    if (!a) return L"unknown action";
    for (const auto& p : a->params) {
        const auto it = params.find(p.name);
        if (it == params.end() || it->second.empty()) { if (p.required) return L"missing parameter: " + p.name; continue; }
        const std::wstring& v = it->second;
        switch (p.type) {
        case ActParamType::ModId: if (!ActionModIdOk(v)) return L"not a valid mod id: " + p.name; break;
        case ActParamType::OnOff: if (v != L"on" && v != L"off") return L"expected on or off: " + p.name; break;
        case ActParamType::Number: { for (wchar_t c : v) if (c < L'0' || c > L'9') return L"expected a number: " + p.name; const long long n = std::stoll(v.substr(0, 9)); if (n < p.minV || n > p.maxV) return L"out of range: " + p.name; break; }
        case ActParamType::Text: if (static_cast<int>(v.size()) > (p.maxV ? p.maxV : 300)) return L"too long: " + p.name; for (wchar_t c : v) if (c < 32 && c != L'\t') return L"control character in: " + p.name; break;
        }
    }
    for (const auto& kv : params) { bool known = false; for (const auto& p : a->params) known = known || p.name == kv.first; if (!known) return L"unexpected parameter: " + kv.first; }
    return {};
}
inline const wchar_t* ActRiskName(ActRisk r) { return r == ActRisk::None ? L"No change" : r == ActRisk::Low ? L"Low risk" : r == ActRisk::Medium ? L"Medium risk" : L"High risk"; }

// ---------------------------------------------------------------- what is said before a change (Egyptian Arabic)
inline std::wstring ActionExplainAr(const ActionDef& a, const std::wstring& what) {
    std::wstring t = L"هعمل: " + a.nameAr + (what.empty() ? L"" : L" (" + what + L")") + L".\n";
    t += L"النتيجة المتوقعة: " + a.expected + L"\n";
    t += a.undo == ActUndo::Reversible ? L"لو مش عاجبك تقدر ترجّعه: " + a.rollback : a.undo == ActUndo::Manual ? L"الرجوع فيه: " + a.rollback : std::wstring(L"مفيش تغيير يتطلب رجوع.");
    return t;
}

// ---------------------------------------------------------------- the operation history
struct ActRecord { uint64_t when = 0; std::wstring id, summary; bool ok = false; };   // when: seconds since 1970
constexpr size_t kActHistoryMax = 300;
inline std::wstring ActOneLine(std::wstring s, size_t max) { for (auto& c : s) if (c == L'\n' || c == L'\r' || c == L'\t') c = L' '; if (s.size() > max) s.resize(max); return s; }
inline void ActHistoryAdd(std::vector<ActRecord>& h, uint64_t when, const std::wstring& id, bool ok, const std::wstring& summary) {
    h.push_back({when, id, ActOneLine(summary, 240), ok});
    if (h.size() > kActHistoryMax) h.erase(h.begin(), h.begin() + static_cast<std::ptrdiff_t>(h.size() - kActHistoryMax));
}
inline std::wstring ActHistorySerialize(const std::vector<ActRecord>& h) {
    std::wstring s; for (const auto& r : h) s += std::to_wstring(r.when) + L"\t" + r.id + L"\t" + (r.ok ? L"1" : L"0") + L"\t" + ActOneLine(r.summary, 240) + L"\n";
    return s;
}
inline std::vector<ActRecord> ActHistoryParse(const std::wstring& s) {
    std::vector<ActRecord> v; size_t at = 0;
    while (at < s.size()) {
        size_t e = s.find(L'\n', at); if (e == std::wstring::npos) e = s.size();
        std::wstring line = s.substr(at, e - at); at = e + 1; if (!line.empty() && line.back() == L'\r') line.pop_back();
        const size_t a = line.find(L'\t'); if (a == std::wstring::npos || a == 0 || a > 12) continue;
        const size_t b = line.find(L'\t', a + 1); if (b == std::wstring::npos) continue;
        const size_t c = line.find(L'\t', b + 1); if (c == std::wstring::npos) continue;
        bool digits = true; for (size_t i = 0; i < a; ++i) digits = digits && line[i] >= L'0' && line[i] <= L'9';
        if (!digits) continue;
        ActRecord r; r.when = std::stoull(line.substr(0, a)); r.id = line.substr(a + 1, b - a - 1); r.ok = line.substr(b + 1, c - b - 1) == L"1"; r.summary = line.substr(c + 1);
        if (r.id.empty() || r.id.size() > 40) continue;
        v.push_back(r);
    }
    if (v.size() > kActHistoryMax) v.erase(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(v.size() - kActHistoryMax));
    return v;
}

}  // namespace ak
