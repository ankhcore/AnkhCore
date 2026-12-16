// AnkhCore 3.1 System Care - Intelligence Reports: one explainable health report from a DeepScan, its history and export.
//
// THE SCORE, in full:
//   start at 100; for every finding that is not ignored take away
//       Critical  confirmed 25, potential 12
//       Warning   confirmed  5, potential  2
//       Notice    nothing
//   one section can never take away more than its limit (integrity, storage, security 30; services, start-up, drivers 15;
//   performance 10), so many small entries of one kind cannot sink the whole score.
//   No score is given when fewer than half of the checks ran. A section that was not fully checked is never shown as healthy.
//   The headline word follows the worst finding, not the number.
#pragma once
#include "self_repair.h"

namespace ak::util {

inline int HealthPenalty(const DsFinding& f) {
    if (f.severity == DsSeverity::Critical) return f.confirmed ? 25 : 12;
    if (f.severity == DsSeverity::Warning) return f.confirmed ? 5 : 2;
    return 0;
}
inline int HealthAreaLimit(DsArea a) {
    return a == DsArea::Integrity || a == DsArea::Storage || a == DsArea::Security ? 30 : a == DsArea::Performance ? 10 : 15;
}
constexpr DsArea kHealthAreas[] = { DsArea::Integrity, DsArea::Storage, DsArea::Drivers, DsArea::Services, DsArea::Startup, DsArea::Security, DsArea::Performance };
enum class SectionState { Critical, Warning, Notice, Healthy, PartlyChecked, NotChecked };
inline const wchar_t* SectionStateName(SectionState s) {
    static const wchar_t* n[] = { L"CRITICAL", L"WARNING", L"NOTICE", L"HEALTHY", L"NOT FULLY CHECKED", L"NOT CHECKED" };
    return n[static_cast<int>(s)];
}
struct HealthSection {
    DsArea area = DsArea::Performance;
    SectionState state = SectionState::NotChecked;
    std::vector<DsFinding> findings;
    std::vector<DsCheck> checks;
    int penalty = 0, penaltyBeforeLimit = 0;
};
struct HealthReport {
    uint64_t time = 0;                  // FILETIME ticks
    std::wstring when;
    std::vector<HealthSection> sections;
    int score = -1;                     // -1 = too little was checked
    std::wstring headline, scoreNote;
    std::vector<std::wstring> breakdown;      // every deduction, in words
    std::vector<DsFinding> ignored;
    size_t checksRun = 0, checksTotal = 0, critical = 0, warnings = 0, notices = 0;
    int registryLeftovers = -1;         // from Registry Care; -1 = not scanned. Leftover entries do not affect the score.
    bool cancelled = false;
    DsFindings Findings() const {
        DsFindings all;
        for (const auto& s : sections) all.insert(all.end(), s.findings.begin(), s.findings.end());
        std::stable_sort(all.begin(), all.end(), [](const DsFinding& a, const DsFinding& b) { return a.severity != b.severity ? a.severity > b.severity : a.confirmed > b.confirmed; });
        return all;
    }
    const HealthSection* Section(DsArea a) const { for (const auto& s : sections) if (s.area == a) return &s; return nullptr; }
};
inline HealthReport BuildHealthReport(const DsReport& scan, const std::set<std::wstring>& ignore, uint64_t time, int registryLeftovers = -1) {
    HealthReport r;
    r.time = time; r.when = FormatFileDate(time, L"yyyy-MM-dd HH:mm");
    r.cancelled = scan.cancelled; r.registryLeftovers = registryLeftovers;
    r.checksTotal = scan.checks.size(); r.checksRun = scan.checks.size() - scan.NotChecked();
    int total = 0;
    for (DsArea area : kHealthAreas) {
        HealthSection s; s.area = area;
        // A check belongs to its own section; a finding to the section it is about (the System log feeds several).
        for (const auto& c : scan.checks) if (c.area == area) s.checks.push_back(c);
        for (const auto& f : scan.findings) {
            if (f.area != area) continue;
            if (ignore.count(f.id)) { r.ignored.push_back(f); continue; }
            s.findings.push_back(f);
            s.penaltyBeforeLimit += HealthPenalty(f);
            (f.severity == DsSeverity::Critical ? r.critical : f.severity == DsSeverity::Warning ? r.warnings : r.notices)++;
        }
        s.penalty = std::min(s.penaltyBeforeLimit, HealthAreaLimit(area));
        total += s.penalty;
        size_t ran = 0;
        for (const auto& c : s.checks) ran += c.ran;
        bool critical = false, warning = false;
        for (const auto& f : s.findings) { critical |= f.severity == DsSeverity::Critical; warning |= f.severity == DsSeverity::Warning; }
        s.state = critical ? SectionState::Critical : warning ? SectionState::Warning : !s.findings.empty() ? SectionState::Notice
                : s.checks.empty() || !ran ? SectionState::NotChecked : ran < s.checks.size() ? SectionState::PartlyChecked : SectionState::Healthy;
        if (s.penalty)
            r.breakdown.push_back(std::wstring(DsAreaName(area)) + L": -" + std::to_wstring(s.penalty) +
                                  (s.penaltyBeforeLimit > s.penalty ? L" (limit for this section; the findings add up to " + std::to_wstring(s.penaltyBeforeLimit) + L")" : std::wstring()));
        r.sections.push_back(std::move(s));
    }
    const std::wstring coverage = std::to_wstring(r.checksRun) + L" of " + std::to_wstring(r.checksTotal) + L" checks ran.";
    if (r.cancelled || !r.checksTotal || r.checksRun * 2 < r.checksTotal) {
        r.headline = r.cancelled ? L"Scan not finished" : L"Not enough was checked";
        r.scoreNote = L"No score: " + coverage;
        r.breakdown.clear();
    } else {
        r.score = std::max(0, 100 - total);
        r.headline = r.critical ? L"Needs immediate attention" : r.warnings ? L"Needs attention" : L"No problems found";
        r.scoreNote = coverage + (r.checksRun < r.checksTotal ? L" What was not checked is not counted either way." : L"");
    }
    return r;
}

// ---------------------------------------------------------------- saved reports
inline std::wstring ReportEscape(const std::wstring& s) {
    std::wstring o;
    for (wchar_t c : s) { if (c == L'\\') o += L"\\\\"; else if (c == L'\t') o += L"\\t"; else if (c == L'\n') o += L"\\n"; else if (c != L'\r') o += c; }
    return o;
}
inline std::wstring ReportUnescape(const std::wstring& s) {
    std::wstring o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != L'\\' || i + 1 == s.size()) { o += s[i]; continue; }
        const wchar_t n = s[++i];
        o += n == L't' ? L'\t' : n == L'n' ? L'\n' : n;
    }
    return o;
}
// The scan itself is saved; the report (with the ignore list of the moment) is rebuilt from it.
inline std::string SerializeScan(const DsReport& scan, uint64_t time, int registryLeftovers) {
    std::wstring s = L"ANKHSCAN\t1\t" + std::to_wstring(time) + L"\t" + std::to_wstring(registryLeftovers) + L"\t" + (scan.cancelled ? L"1" : L"0") + L"\n";
    for (const auto& c : scan.checks)
        s += L"C\t" + ReportEscape(c.id) + L"\t" + std::to_wstring(static_cast<int>(c.area)) + L"\t" + (c.ran ? L"1" : L"0") + L"\t" + ReportEscape(c.title) + L"\t" + ReportEscape(c.whyNot) + L"\n";
    for (const auto& f : scan.findings)
        s += L"F\t" + ReportEscape(f.id) + L"\t" + std::to_wstring(static_cast<int>(f.area)) + L"\t" + std::to_wstring(static_cast<int>(f.severity)) + L"\t" + (f.confirmed ? L"1" : L"0") + L"\t" +
             ReportEscape(f.title) + L"\t" + ReportEscape(f.evidence) + L"\t" + ReportEscape(f.advice) + L"\t" + ReportEscape(f.repair) + L"\t" + ReportEscape(f.check) + L"\n";
    s += L"END\t" + std::to_wstring(scan.checks.size() + scan.findings.size()) + L"\n";
    return WToUtf8(s);
}
struct SavedScan { bool valid = false; std::wstring path; uint64_t time = 0; int registryLeftovers = -1; DsReport scan; };
inline SavedScan ParseScan(const std::string& data) {
    SavedScan out;
    bool header = false, ended = false;
    for (const auto& line : Split(Utf8ToW(data), L'\n')) {
        const auto f = Split(line, L'\t');
        if (f.size() == 5 && f[0] == L"ANKHSCAN" && f[1] == L"1") { header = true; out.time = _wcstoui64(f[2].c_str(), nullptr, 10); out.registryLeftovers = _wtoi(f[3].c_str()); out.scan.cancelled = f[4] == L"1"; }
        else if (f.size() == 6 && f[0] == L"C") {
            const int area = _wtoi(f[2].c_str());
            if (area < 0 || area > static_cast<int>(DsArea::Performance)) return {};
            out.scan.checks.push_back({ ReportUnescape(f[1]), ReportUnescape(f[4]), static_cast<DsArea>(area), f[3] == L"1", ReportUnescape(f[5]) });
        } else if (f.size() == 10 && f[0] == L"F") {
            const int area = _wtoi(f[2].c_str()), sev = _wtoi(f[3].c_str());
            if (area < 0 || area > static_cast<int>(DsArea::Performance) || sev < 0 || sev > static_cast<int>(DsSeverity::Critical)) return {};
            out.scan.findings.push_back({ ReportUnescape(f[1]), static_cast<DsArea>(area), static_cast<DsSeverity>(sev), f[4] == L"1", ReportUnescape(f[5]), ReportUnescape(f[6]), ReportUnescape(f[7]), ReportUnescape(f[8]), ReportUnescape(f[9]) });
        } else if (f.size() == 2 && f[0] == L"END") ended = static_cast<size_t>(_wtoi(f[1].c_str())) == out.scan.checks.size() + out.scan.findings.size();
    }
    out.valid = header && ended;
    return out;
}
// Returns the file's path, or "" if it could not be saved. Keeps the newest `keep` reports (only its own files are removed).
inline std::wstring SaveScan(const std::wstring& dir, const DsReport& scan, uint64_t time, int registryLeftovers, size_t keep = 50) {
    if (!MakeDirs(dir, nullptr)) return {};
    std::wstring path = NewJournalPath(dir, L"health");
    path = path.substr(0, path.find_last_of(L'.')) + L".ankhscan";
    path = UniquePath(dir, NameOf(path));
    const std::string data = SerializeScan(scan, time, registryLeftovers);
    if (path.empty() || !WriteAtomic(Long(path), reinterpret_cast<const uint8_t*>(data.data()), data.size())) return {};
    const std::vector<std::wstring> all = ListDir(dir, false, L"health-*.ankhscan");
    if (keep && all.size() > keep)
        for (size_t i = 0; i < all.size() - keep; ++i) { const std::wstring old = JoinPath(dir, all[i]); if (!kTestBuild || InTestArea(old)) DeleteFileW(Long(old).c_str()); }
    return path;
}
inline SavedScan LoadScan(const std::wstring& path) {
    std::vector<uint8_t> raw;
    SavedScan s;
    if (ReadAll(Long(path), raw)) s = ParseScan(std::string(raw.begin(), raw.end()));
    s.path = path;
    return s;
}
// Newest first.
inline std::vector<SavedScan> ListSavedScans(const std::wstring& dir) {
    std::vector<SavedScan> out;
    for (const auto& n : ListDir(dir, false, L"health-*.ankhscan")) { SavedScan s = LoadScan(JoinPath(dir, n)); if (s.valid) out.push_back(std::move(s)); }
    std::sort(out.begin(), out.end(), [](const SavedScan& a, const SavedScan& b) { return a.time != b.time ? a.time > b.time : a.path > b.path; });
    return out;
}

// ---------------------------------------------------------------- what changed
struct HealthChanges {
    std::vector<DsFinding> fresh, resolved, worse, better, notRechecked;
    size_t unchanged = 0;
};
// A finding counts as gone only if the check that found it ran again; otherwise it is "not rechecked".
inline HealthChanges CompareScans(const DsReport& before, const DsReport& now) {
    HealthChanges c;
    std::map<std::wstring, const DsFinding*> old, current;
    for (const auto& f : before.findings) old[f.id] = &f;
    for (const auto& f : now.findings) current[f.id] = &f;
    std::set<std::wstring> ran;
    for (const auto& k : now.checks) if (k.ran) ran.insert(k.id);
    for (const auto& kv : current) {
        const auto at = old.find(kv.first);
        if (at == old.end()) c.fresh.push_back(*kv.second);
        else if (kv.second->severity > at->second->severity) c.worse.push_back(*kv.second);
        else if (kv.second->severity < at->second->severity) c.better.push_back(*kv.second);
        else ++c.unchanged;
    }
    for (const auto& kv : old)
        if (!current.count(kv.first)) (ran.count(kv.second->check) ? c.resolved : c.notRechecked).push_back(*kv.second);
    return c;
}

// ---------------------------------------------------------------- ignored findings (one id per line)
inline std::set<std::wstring> LoadIgnoredFindings(const std::wstring& file) {
    std::set<std::wstring> s;
    std::vector<uint8_t> raw;
    if (ReadAll(Long(file), raw))
        for (const auto& line : Split(Utf8ToW(std::string(raw.begin(), raw.end())), L'\n'))
            if (!line.empty()) s.insert(ReportUnescape(line));
    return s;
}
inline bool SaveIgnoredFindings(const std::wstring& file, const std::set<std::wstring>& ids) {
    std::wstring text;
    for (const auto& id : ids) text += ReportEscape(id) + L"\n";
    const std::string u = WToUtf8(text);
    return MakeDirs(ParentOf(file), nullptr) && WriteAtomic(Long(file), reinterpret_cast<const uint8_t*>(u.data()), u.size());
}

// ---------------------------------------------------------------- export (a local file the user chooses to keep or share)
inline std::wstring HtmlText(const std::wstring& s) {
    std::wstring o;
    for (wchar_t c : s) o += c == L'&' ? L"&amp;" : c == L'<' ? L"&lt;" : c == L'>' ? L"&gt;" : c == L'"' ? L"&quot;" : c == L'\'' ? L"&#39;" : std::wstring(1, c);
    return o;
}
inline std::string ExportHealthText(const HealthReport& r, const HealthChanges* changes = nullptr) {
    std::wstring s = L"AnkhCore health report  " + r.when + L"\r\n" + r.headline + (r.score >= 0 ? L"  -  score " + std::to_wstring(r.score) + L"/100" : std::wstring()) + L"\r\n" + r.scoreNote + L"\r\n";
    for (const auto& b : r.breakdown) s += L"  " + b + L"\r\n";
    if (changes) s += L"Since the previous scan: " + std::to_wstring(changes->fresh.size()) + L" new, " + std::to_wstring(changes->resolved.size()) + L" gone, " +
                      std::to_wstring(changes->worse.size()) + L" worse, " + std::to_wstring(changes->notRechecked.size()) + L" not rechecked.\r\n";
    for (const auto& sec : r.sections) {
        s += L"\r\n[" + std::wstring(SectionStateName(sec.state)) + L"] " + DsAreaName(sec.area) + L"\r\n";
        for (const auto& f : sec.findings)
            s += L"  " + std::wstring(DsSeverityName(f.severity)) + (f.confirmed ? L" (confirmed) " : L" (potential) ") + f.title + L"\r\n      " + f.evidence + L"\r\n      " + f.advice + L"\r\n";
        for (const auto& c : sec.checks) if (!c.ran) s += L"  Not checked: " + c.title + L" - " + c.whyNot + L"\r\n";
    }
    if (r.registryLeftovers >= 0) s += L"\r\nRegistry Care: " + std::to_wstring(r.registryLeftovers) + L" leftover entries (they do not affect the score).\r\n";
    if (!r.ignored.empty()) s += L"\r\nIgnored findings: " + std::to_wstring(r.ignored.size()) + L"\r\n";
    return "\xEF\xBB\xBF" + WToUtf8(s);
}
// One self-contained page: no scripts, no links, nothing loaded from outside.
inline std::string ExportHealthHtml(const HealthReport& r, const HealthChanges* changes = nullptr) {
    std::wstring s = L"<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; style-src 'unsafe-inline'\">"
        L"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>AnkhCore health report</title><style>"
        L"body{background:#0d0d0f;color:#e9e6dd;font:14px/1.5 'Segoe UI',sans-serif;max-width:860px;margin:24px auto;padding:0 16px}h1{color:#d9b25f;font-weight:600}"
        L"section{background:#17171a;border:1px solid #2a2a2f;border-radius:10px;padding:12px 16px;margin:12px 0}h2{font-size:16px;margin:0 0 6px}"
        L".tag{font-size:11px;border-radius:4px;padding:1px 6px;margin-right:6px;border:1px solid}.CRITICAL{color:#ff6b6b}.WARNING{color:#e8b64c}.NOTICE{color:#7fb4ff}.HEALTHY{color:#6fcf97}.NOT{color:#9a9a9a}"
        L".f{border-top:1px solid #2a2a2f;padding:8px 0;overflow-wrap:anywhere}.m{color:#a8a59d}.score{font-size:40px;color:#d9b25f}</style></head><body>";
    s += L"<h1>AnkhCore health report</h1><p class=\"m\">" + HtmlText(r.when) + L"</p><section><h2>" + HtmlText(r.headline) + L"</h2>";
    if (r.score >= 0) s += L"<div class=\"score\">" + std::to_wstring(r.score) + L"<span class=\"m\">/100</span></div>";
    s += L"<p class=\"m\">" + HtmlText(r.scoreNote) + L"</p>";
    for (const auto& b : r.breakdown) s += L"<div class=\"m\">" + HtmlText(b) + L"</div>";
    if (changes) s += L"<p>Since the previous scan: " + std::to_wstring(changes->fresh.size()) + L" new, " + std::to_wstring(changes->resolved.size()) + L" gone, " + std::to_wstring(changes->worse.size()) + L" worse, " +
                      std::to_wstring(changes->notRechecked.size()) + L" not rechecked.</p>";
    s += L"</section>";
    for (const auto& sec : r.sections) {
        const std::wstring state = SectionStateName(sec.state);
        s += L"<section><h2><span class=\"tag " + state.substr(0, state.find(L' ')) + L"\">" + state + L"</span>" + HtmlText(DsAreaName(sec.area)) + L"</h2>";
        for (const auto& f : sec.findings)
            s += L"<div class=\"f\"><span class=\"tag " + std::wstring(DsSeverityName(f.severity)) + L"\">" + DsSeverityName(f.severity) + L"</span><b>" + HtmlText(f.title) + L"</b> <span class=\"m\">" +
                 (f.confirmed ? L"confirmed" : L"potential") + L"</span><div>" + HtmlText(f.evidence) + L"</div><div class=\"m\">" + HtmlText(f.advice) + L"</div></div>";
        for (const auto& c : sec.checks) if (!c.ran) s += L"<div class=\"f m\">Not checked: " + HtmlText(c.title) + L" &ndash; " + HtmlText(c.whyNot) + L"</div>";
        s += L"</section>";
    }
    if (r.registryLeftovers >= 0) s += L"<section><h2>Registry status</h2><div>" + std::to_wstring(r.registryLeftovers) + L" leftover entries found by Registry Care. They do not affect the score.</div></section>";
    const auto repairs = PlanRepairs(r.Findings());
    if (!repairs.empty()) {
        s += L"<section><h2>Recommended repairs</h2>";
        for (const auto& id : repairs) {
            const RepairProc* p = FindRepair(id);
            s += L"<div class=\"f\"><b>" + HtmlText(p->title) + L"</b>" + (RepairArgument(id).empty() ? std::wstring() : L" (" + HtmlText(RepairArgument(id)) + L")") + L" <span class=\"m\">" + RepairLevelName(p->level) + L"</span></div>";
        }
        s += L"<p class=\"m\">Nothing is repaired without your confirmation.</p></section>";
    }
    if (!r.ignored.empty()) s += L"<p class=\"m\">Ignored findings: " + std::to_wstring(r.ignored.size()) + L"</p>";
    return WToUtf8(s + L"</body></html>");
}

}  // namespace ak::util
