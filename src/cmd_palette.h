// AnkhCore 3.0.4 — Global Command Palette (Ctrl+K) pure index & fuzzy matcher (unit-tested in tests/test_base.cpp).
// Indexes all 42 pages (nav_model.h), Settings links, Quick Actions, and caller-supplied dynamic items (e.g. Tweaks & Themes).
#pragma once
#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>
#include "nav_model.h"
#include "eng_ankh_catalog.h"

namespace ak {

enum class CmdKind { Page = 0, Action = 1, Tweak = 2, Skill = 3, Setting = 4 };   // Skill (3.9.0): Anubis jobs; Setting (F15): individual settings options

struct CmdEntry {
    CmdKind kind = CmdKind::Page;
    int id = 0;                 // Page enum value, action id, or setting item id
    std::wstring title;
    std::wstring subtitle;
    std::wstring keywords;
    const wchar_t* icon = L"\xE80F";
    int shortcutRank = 0;
    std::wstring path;          // Navigation path (e.g. "Monitor > System Monitor")
    bool pinned = false;
    int settingTopic = -1;      // SettingsTopic index for CmdKind::Setting
    std::wstring settingAnchor; // Anchor ID to scroll & highlight without changing value
    bool available = true;      // False when a pinned/indexed target is currently unavailable
};

inline std::wstring CmdLower(const std::wstring& s) {
    return AnkhNormAr(s);
}

inline std::wstring CmdExpandQuery(const std::wstring& q) {
    const std::wstring n = CmdLower(q);
    if (n.empty()) return n;
    struct SynGroup { const wchar_t* trigger; const wchar_t* extra; };
    static const SynGroup groups[] = {
        {L"بطء", L" slow بطيء تهنيج lag"},
        {L"بطيء", L" slow بطء تهنيج lag"},
        {L"تهنيج", L" slow lag freeze بطء تقيل"},
        {L"تقيل", L" slow lag تهنيج بطء"},
        {L"lag", L" slow بطء تهنيج تقيل"},
        {L"slow", L" بطء تهنيج تقيل lag"},
        {L"freeze", L" تهنيج تعليق crash بطء"},
        {L"كراش", L" crash اعطال خطا"},
        {L"انهيار", L" crash اعطال خطا"},
        {L"اعطال", L" crash error خطا"},
        {L"مساحة", L" space storage disk تنظيف"},
        {L"تخزين", L" storage space disk"},
        {L"حرارة", L" temp thermal fan مروحة"},
        {L"مروحة", L" fan thermal حرارة"},
        {L"شبكة", L" network net internet ping"},
        {L"بينج", L" ping network نت"},
        {L"تحديث", L" update updates"},
        {L"مظهر", L" theme appearance look"},
        {L"ثيم", L" theme appearance مظهر"},
        {L"نسخة", L" backup restore recovery"},
        {L"استعادة", L" restore recovery backup"}
    };
    std::wstring out = n;
    for (const auto& g : groups) {
        if (n.find(g.trigger) != std::wstring::npos) out += g.extra;
    }
    return out;
}

inline std::vector<std::wstring> CmdTokens(const std::wstring& q) {
    std::vector<std::wstring> out;
    std::wstring cur;
    for (wchar_t ch : CmdLower(q)) {
        if (ch == L' ' || ch == L'\t') {
            if (!cur.empty()) { out.push_back(cur); cur.clear(); }
        } else {
            cur.push_back(ch);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

// Scores an entry against query tokens (matching either literal tokens or bilingual synonym expansion).
inline int CmdScore(const CmdEntry& e, const std::vector<std::wstring>& tokens) {
    if (tokens.empty()) {
        if (e.shortcutRank) return e.shortcutRank;
        if (e.kind == CmdKind::Page && e.id == PDashboard) return 1000;
        if (e.kind == CmdKind::Page && (e.id == PSystemCare || e.id == PSoftBackup || e.id == PAppearance || e.id == PWindhawk || e.id == PFan || e.id == PAppsUpdates)) return 900 - e.id;
        if (e.kind == CmdKind::Action) return 820 - e.id;
        return 500 - e.id;
    }
    const std::wstring tl = CmdLower(e.title);
    const std::wstring sl = CmdLower(e.subtitle);
    const std::wstring kl = CmdLower(e.keywords);
    const std::wstring pl = CmdLower(e.path);
    int total = 0;
    for (const auto& tk : tokens) {
        int s = 0;
        const size_t pt = tl.find(tk);
        if (pt == 0) s = 120;
        else if (pt != std::wstring::npos) s = 85;
        const size_t pk = kl.find(tk);
        if (pk != std::wstring::npos) s = std::max(s, 70);
        const size_t pp = pl.find(tk);
        if (pp != std::wstring::npos) s = std::max(s, 55);
        const size_t ps = sl.find(tk);
        if (ps != std::wstring::npos) s = std::max(s, 45);
        if (s == 0) {
            // Check expanded synonyms for this token (OR match across synonym group)
            const auto syms = CmdTokens(CmdExpandQuery(tk));
            for (const auto& sy : syms) {
                if (tl.find(sy) != std::wstring::npos || kl.find(sy) != std::wstring::npos || sl.find(sy) != std::wstring::npos) {
                    s = 50;
                    break;
                }
            }
        }
        if (s == 0) return 0;
        total += s;
    }
    if (e.kind == CmdKind::Page || e.kind == CmdKind::Setting) total += 10;
    return total;
}

// Pure local pin-list helpers (no automatic usage tracking; explicit user pins only, max 6).
constexpr size_t kMaxLocalPins = 6;
inline std::vector<std::wstring> CmdParsePins(const std::wstring& raw) {
    std::vector<std::wstring> out;
    size_t i = 0;
    while (i <= raw.size()) {
        size_t j = raw.find(L',', i);
        if (j == std::wstring::npos) j = raw.size();
        const std::wstring item = raw.substr(i, j - i);
        if (!item.empty() && std::find(out.begin(), out.end(), item) == out.end()) out.push_back(item);
        i = j + 1;
    }
    if (out.size() > kMaxLocalPins) out.resize(kMaxLocalPins);
    return out;
}
inline std::wstring CmdFormatPins(const std::vector<std::wstring>& pins) {
    std::wstring out;
    for (const auto& p : pins) {
        if (p.empty()) continue;
        if (!out.empty()) out += L',';
        out += p;
    }
    return out;
}
inline bool CmdTogglePinList(std::vector<std::wstring>& pins, const std::wstring& id) {
    if (id.empty()) return false;
    const auto it = std::find(pins.begin(), pins.end(), id);
    if (it != pins.end()) {
        pins.erase(it);
        return false; // unpinned
    }
    pins.insert(pins.begin(), id);
    if (pins.size() > kMaxLocalPins) pins.resize(kMaxLocalPins);
    return true; // pinned
}
inline bool CmdMovePinList(std::vector<std::wstring>& pins, const std::wstring& id, int delta) {
    const auto it = std::find(pins.begin(), pins.end(), id);
    if (it == pins.end() || delta == 0) return false;
    const size_t idx = static_cast<size_t>(it - pins.begin());
    const int target = static_cast<int>(idx) + (delta < 0 ? -1 : 1);
    if (target < 0 || target >= static_cast<int>(pins.size())) return false;
    std::swap(pins[idx], pins[static_cast<size_t>(target)]);
    return true;
}

inline std::vector<CmdEntry> CmdFilter(const std::vector<CmdEntry>& all, const std::wstring& query, size_t maxResults = 7) {
    const auto tokens = CmdTokens(query);
    struct Hit { int score; size_t idx; };
    std::vector<Hit> hits;
    for (size_t i = 0; i < all.size(); ++i) {
        const int sc = CmdScore(all[i], tokens);
        if (sc > 0) hits.push_back({sc, i});
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.score > b.score; });
    std::vector<CmdEntry> out;
    const size_t n = std::min(maxResults, hits.size());
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) out.push_back(all[hits[i].idx]);
    return out;
}

// F15/F20: Fallback suggestions when a search query matches no available item.
inline std::vector<CmdEntry> CmdFallbackEntries(const std::vector<CmdEntry>& all, bool arabic) {
    std::vector<CmdEntry> out;
    auto pushById = [&](CmdKind k, int id) {
        for (const auto& e : all) {
            if (e.kind == k && e.id == id) { out.push_back(e); return; }
        }
    };
    pushById(CmdKind::Page, PSettings);
    pushById(CmdKind::Action, 116); // Ask Anubis
    pushById(CmdKind::Page, PDashboard);
    if (out.empty() && !all.empty()) out.push_back(all.front());
    (void)arabic;
    return out;
}

// F16/F20: Resolve pinned identities (tools + settings) from the shared AG3 storage.
// Unknown/removed pin IDs are returned with available=false so the UI can explain and let the user remove them.
inline std::vector<CmdEntry> CmdResolvePins(const std::vector<CmdEntry>& all, const std::vector<std::wstring>& pins) {
    std::vector<CmdEntry> out;
    out.reserve(pins.size());
    for (const auto& pid : pins) {
        if (pid.empty()) continue;
        bool found = false;
        for (const auto& e : all) {
            const std::wstring eid = std::to_wstring(static_cast<int>(e.kind)) + L"." + std::to_wstring(e.id);
            if (eid == pid) {
                CmdEntry copy = e;
                copy.pinned = true;
                out.push_back(std::move(copy));
                found = true;
                break;
            }
        }
        if (!found) {
            CmdEntry missing;
            const size_t dot = pid.find(L'.');
            if (dot != std::wstring::npos) {
                missing.kind = static_cast<CmdKind>(_wtoi(pid.substr(0, dot).c_str()));
                missing.id = _wtoi(pid.substr(dot + 1).c_str());
            }
            missing.title = pid;
            missing.available = false;
            missing.pinned = true;
            out.push_back(std::move(missing));
        }
    }
    return out;
}

// 3.9.0: the jobs Anubis runs in the background, as palette entries. The id is an index into CmdSkillTaskIds(); the executor passes the task
// id to the same validated runner Anubis uses. Never a shell command, never free text.
inline const std::vector<std::wstring>& CmdSkillTaskIds() {
    static const std::vector<std::wstring> v = {L"ram_clean", L"ram_status", L"health_scan", L"clean_safe", L"detective", L"hunter", L"pc_advisor", L"port_hunter", L"crash_detective", L"wh_conflicts", L"health_trends"};
    return v;
}
inline std::vector<CmdEntry> CmdSkillEntries() {
    return {
        {CmdKind::Skill, 0, L"Free memory (RAM)", L"Anubis trims what programs hold, in the background; nothing is closed", L"ram memory free clean fix رام فضي تفضية تسريع anubis", L"\xE950"},
        {CmdKind::Skill, 1, L"Memory status", L"How much memory is used and by which programs", L"ram memory status usage who رام استهلاك ذاكرة anubis", L"\xE950"},
        {CmdKind::Skill, 2, L"Scan this PC", L"Anubis checks for problems; reads only, changes nothing", L"scan check health problems فحص كشف مشاكل anubis", L"\xE9D9"},
        {CmdKind::Skill, 3, L"Clean safe junk files", L"What the last scan found safe to clean; Anubis asks first", L"clean junk temp cleanup نظف تنظيف تنضيف مخلفات anubis", L"\xE74D"},
        {CmdKind::Skill, 4, L"Why is my PC slow?", L"System Detective: confirmed, probable and unverified causes", L"slow lag laggy detective why diagnose freezing بطيء بطئ تهنيج تقيل anubis", L"\xE9D9"},
        {CmdKind::Skill, 5, L"Process Hunter (Pick a Window)", L"Point at any window to see the program, signature and startup behind it", L"hunter process window inspect صائد عمليات نافذة مين ورا البرنامج anubis", L"\xE721"},
        {CmdKind::Skill, 6, L"PC Performance Advisor & Self-Meter", L"Hardware tier recommendation and AnkhCore's own memory usage", L"advisor tier performance self meter تقييم جهازي مستشار الاداء استهلاك عنخ anubis", L"\xE9D2"},
        {CmdKind::Skill, 7, L"Port & Connection Inspector", L"See which programs hold listening TCP ports", L"port ports socket tcp network بورت منفذ منافذ شبكة اتصالات anubis", L"\xE968"},
        {CmdKind::Skill, 8, L"Crash & Event Detective", L"Check recent AppCrash and unexpected reboot events", L"crash reboot bluescreen event log اعطال كراش فصل قفل ليه anubis", L"\xE7BA"},
        {CmdKind::Skill, 9, L"Ptah Mod Conflict Check", L"Detect overlapping Ptah mods", L"windhawk conflict overlap تعارض مودات ويندهاوك anubis بتاح ptah", L"\xE771"},
        {CmdKind::Skill, 10, L"Predictive Health Trends", L"Multi-day temperature, disk and battery trend summary", L"trends predictive health smart battery حرارة بطارية هارد توقعات anubis", L"\xE9CA"},
    };
}

inline int CmdMoveSelection(int cur, int delta, int count) {
    if (count <= 0) return 0;
    int next = (cur + delta) % count;
    if (next < 0) next += count;
    return next;
}

}  // namespace ak
