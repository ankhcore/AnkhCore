// eng_hunter.h - 3.9.0: Process Hunter, the pure part. Point at a window, learn what is behind it.
//
// What this file decides (no Windows call is made here, so it is unit-tested with fabricated data):
//   * the process tree around one process (its ancestors and its descendants);
//   * whether a process starts with Windows (a Run-key entry that names its file);
//   * a process's GPU use from Windows' per-process "GPU Engine" counters;
//   * the EVIDENCE list: signs worth a look, each stated as what was seen. It is not an antivirus and never says "safe" or "virus": it says
//     which checks ran, which did not, and what was found. A check that could not run is "not checked", never "fine".
//   * which processes may be closed politely (the same protection classes as the Process Manager: ordinary applications only).
// The live probes (window under the pointer, signature, hash, services, Defender) are in hunter_live.h; every change goes through
// ProcMayChange / ProcApplyChange of the Process Manager, so nothing here can touch a protected process.
#pragma once
#include "eng_procintel.h"
#include "gpu_util.h"
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ak {

enum class HunterSig { NotChecked = -1, Unsigned = 0, Valid = 1, Problem = 2 };
// The words of the signature check (util::CheckSignature) turned into one state. "No embedded signature" is NOT proof of anything:
// Windows' own files are often signed through a catalogue, which this check does not read.
inline HunterSig HunterSigFrom(const std::wstring& state) {
    if (state == L"Valid") return HunterSig::Valid;
    if (state == L"No embedded signature") return HunterSig::Unsigned;
    if (state.empty() || state == L"Not verified") return HunterSig::NotChecked;
    return HunterSig::Problem;   // broken digest, distrusted, untrusted root, expired
}

struct HunterNote { int level = 0; std::wstring text; };   // 0 information, 1 worth a look, 2 several signs / a strong sign

struct HunterCard {
    ProcEntry e;
    bool found = false;                  // the process was still there when the card was made
    DWORD parentPid = 0; std::wstring parentName;
    std::vector<std::pair<DWORD, std::wstring>> children;
    HunterSig sig = HunterSig::NotChecked; std::wstring sigState, publisher, description;
    std::wstring sha256;                 // empty: not computed (or the file could not be read)
    std::wstring startupWhere;           // "HKCU\Run" ...; empty: not found in the Run keys
    bool startupChecked = false;
    std::vector<std::wstring> services;  // services this process hosts
    bool servicesChecked = false;
    double cpu = -1; int gpu = -1;       // percent; -1 not available
    uint64_t ram = 0;
    std::wstring windowTitle;            // the window that was pointed at
};

// ---------------------------------------------------------------- the tree
struct HunterTreeLine { DWORD pid = 0; std::wstring name; int depth = 0; bool target = false; };
// Ancestors (oldest first, at most 6 steps), the process itself, then its descendants (depth 4, at most 40 lines). A pid that is its own
// ancestor (pid reuse can make a loop) is never visited twice.
inline std::vector<HunterTreeLine> HunterTree(const std::vector<ProcRaw>& raw, DWORD pid) {
    std::map<DWORD, const ProcRaw*> by;
    for (const ProcRaw& r : raw) by[r.pid] = &r;
    std::vector<HunterTreeLine> out;
    if (!by.count(pid)) return out;
    std::vector<const ProcRaw*> up;
    std::set<DWORD> seen{pid};
    for (const ProcRaw* p = by[pid]; up.size() < 6;) {
        auto it = by.find(p->ppid);
        if (p->ppid == 0 || it == by.end() || seen.count(p->ppid)) break;
        // a parent that started AFTER its child is a reused id, not a parent
        p = it->second; seen.insert(p->pid); up.push_back(p);
    }
    int depth = 0;
    for (size_t i = up.size(); i-- > 0;) out.push_back({up[i]->pid, up[i]->name, depth++, false});
    out.push_back({pid, by[pid]->name, depth, true});
    std::map<DWORD, std::vector<const ProcRaw*>> kids;
    for (const ProcRaw& r : raw) if (r.ppid && r.pid != r.ppid) kids[r.ppid].push_back(&r);
    std::set<DWORD> visited = seen;   // ancestors too: a loop never lists anyone twice
    struct Walk { const std::map<DWORD, std::vector<const ProcRaw*>>& kids; std::set<DWORD>& visited; std::vector<HunterTreeLine>& out;
        void Go(DWORD p, int d) {
            if (d > 4) return;
            auto it = kids.find(p); if (it == kids.end()) return;
            for (const ProcRaw* k : it->second) {
                if (out.size() >= 40 + 7 || visited.count(k->pid)) continue;
                visited.insert(k->pid); out.push_back({k->pid, k->name, d + 1, false}); Go(k->pid, d + 1);
            }
        } };
    Walk{kids, visited, out}.Go(pid, depth);
    return out;
}
// The direct parent and children, for the card's summary line.
inline void HunterRelatives(const std::vector<ProcRaw>& raw, DWORD pid, HunterCard& c) {
    c.parentPid = 0; c.parentName.clear(); c.children.clear();
    const ProcRaw* me = nullptr;
    for (const ProcRaw& r : raw) if (r.pid == pid) me = &r;
    if (!me) return;
    for (const ProcRaw& r : raw) {
        if (r.pid == me->ppid && r.pid != pid) { c.parentPid = r.pid; c.parentName = r.name; }
        if (r.ppid == pid && r.pid != pid) c.children.push_back({r.pid, r.name});
    }
}

// ---------------------------------------------------------------- start-up registration
inline std::wstring HunterNormPath(std::wstring p) {
    p.erase(std::remove(p.begin(), p.end(), L'"'), p.end());
    std::replace(p.begin(), p.end(), L'/', L'\\');
    return Lower(p);
}
// entries: (where, command line of the entry). A match = the command names this very file. A bare file name is NOT a match (two programs can share one).
inline std::wstring HunterStartupMatch(const std::wstring& imagePath, const std::vector<std::pair<std::wstring, std::wstring>>& entries) {
    const std::wstring me = HunterNormPath(imagePath);
    if (me.size() < 4) return {};
    for (const auto& en : entries) if (HunterNormPath(en.second).find(me) != std::wstring::npos) return en.first;
    return {};
}

// ---------------------------------------------------------------- GPU
// The per-process share of the GPU, the way Task Manager adds it: for each engine type the processes' instances are summed, the busiest type counts.
// -1: no instance names this process (a process that does not use the GPU has none; "not available" and "0" are told apart by the caller).
inline int HunterGpuFor(const std::vector<GpuCounterSample>& samples, DWORD pid) {
    const std::wstring key = L"pid_" + std::to_wstring(pid) + L"_";
    std::map<std::wstring, double> byType; bool any = false;
    for (const GpuCounterSample& s : samples) {
        const std::wstring lo = Lower(s.instance);
        if (lo.compare(0, key.size(), key) != 0) continue;
        const size_t t = lo.rfind(L"engtype_");
        byType[t == std::wstring::npos ? std::wstring() : lo.substr(t)] += s.value; any = true;
    }
    if (!any) return -1;
    double best = 0; for (const auto& kv : byType) best = std::max(best, kv.second);
    return static_cast<int>(std::min(100.0, best) + 0.5);
}

// ---------------------------------------------------------------- evidence
inline bool HunterUserWritable(const std::wstring& imagePath, std::wstring* area = nullptr) {
    const std::wstring p = HunterNormPath(imagePath);
    static const std::pair<const wchar_t*, const wchar_t*> k[] = {
        {L"\\appdata\\local\\temp\\", L"the Temp folder"}, {L"\\downloads\\", L"the Downloads folder"}, {L"\\users\\public\\", L"the Public folder"},
        {L"\\appdata\\roaming\\", L"AppData\\Roaming"}, {L"\\appdata\\local\\", L"AppData\\Local"}, {L"\\$recycle.bin\\", L"the Recycle Bin"}, {L"\\programdata\\", L"ProgramData"}};
    for (const auto& e : k) if (p.find(e.first) != std::wstring::npos) { if (area) *area = e.second; return true; }
    return false;
}
inline bool HunterIsCoreName(const std::wstring& lowName) {
    static const wchar_t* const core[] = {L"svchost.exe", L"lsass.exe", L"csrss.exe", L"services.exe", L"winlogon.exe", L"smss.exe", L"wininit.exe", L"explorer.exe", L"taskhostw.exe", L"dwm.exe", L"conhost.exe", L"spoolsv.exe"};
    for (const wchar_t* c : core) if (lowName == c) return true;
    return false;
}
// What was seen, in order of weight. `systemRoot`: the Windows folder (C:\Windows).
inline std::vector<HunterNote> HunterEvidence(const HunterCard& c, const std::wstring& systemRoot) {
    std::vector<HunterNote> n;
    const std::wstring path = HunterNormPath(c.e.raw.path), name = Lower(c.e.raw.name), root = HunterNormPath(systemRoot);
    if (c.e.raw.path.empty()) n.push_back({1, L"The program's file could not be read (it may be protected, elevated or already gone)."});
    std::wstring area; const bool writable = !c.e.raw.path.empty() && HunterUserWritable(c.e.raw.path, &area);
    if (!c.e.raw.path.empty() && HunterIsCoreName(name) && !root.empty() && path.compare(0, root.size(), root) != 0)
        n.push_back({2, L"It uses the name of a Windows component (" + c.e.raw.name + L") but its file is not in the Windows folder."});
    if (c.sig == HunterSig::Problem) n.push_back({2, L"Its digital signature is not valid: " + c.sigState + L"."});
    if (c.sig == HunterSig::Unsigned && writable) n.push_back({2, L"It has no embedded signature and runs from " + area + L"."});
    else if (c.sig == HunterSig::Unsigned && c.publisher.empty()) n.push_back({1, L"It has no embedded signature and no publisher name (Windows' own files can show this: they are signed through a catalogue)."});
    else if (writable && c.sig != HunterSig::Valid) n.push_back({1, L"It runs from " + area + L"."});
    if (!c.startupWhere.empty()) n.push_back({writable && c.sig != HunterSig::Valid ? 1 : 0, L"It starts with Windows: " + c.startupWhere + L"."});
    std::stable_sort(n.begin(), n.end(), [](const HunterNote& a, const HunterNote& b) { return a.level > b.level; });
    return n;
}
inline int HunterLevel(const std::vector<HunterNote>& n) { int m = 0; for (const auto& x : n) m = std::max(m, x.level); return m; }
// Which checks did NOT run: the card says so instead of implying they passed.
inline std::vector<std::wstring> HunterNotChecked(const HunterCard& c) {
    std::vector<std::wstring> v;
    if (c.sig == HunterSig::NotChecked) v.push_back(L"signature");
    if (c.sha256.empty()) v.push_back(L"file hash");
    if (!c.startupChecked) v.push_back(L"start-up entries");
    if (!c.servicesChecked) v.push_back(L"services");
    return v;
}
inline std::wstring HunterVerdictText(int level, bool anyNotChecked) {
    if (level >= 2) return L"Several signs worth checking (listed below). This is not proof of anything: look at them before you act.";
    if (level == 1) return L"One thing worth a look (below).";
    return anyNotChecked ? L"No warning signs in the checks that ran. Some checks did not run (listed below); that does not mean they are fine."
                         : L"No warning signs in these checks. This is not an antivirus scan: use \"Ask Defender\" for that.";
}

// ---------------------------------------------------------------- actions
// A polite close (WM_CLOSE to the program's own windows) is allowed for the same processes the Manager may end: ordinary applications.
inline bool HunterMayClose(const ProcEntry& e, DWORD selfPid, std::wstring* why = nullptr) {
    const ProcDecision d = ProcMayChange(e, ProcAction::Terminate, 0, selfPid);
    if (!d.allowed && why) *why = d.reason;
    return d.allowed;
}
// Windhawk and AnkhCore's own helpers are never the target of "Hunt": it would only confuse (and the guard refuses them anyway).
inline bool HunterIsSelfTree(const std::vector<ProcRaw>& raw, DWORD pid, DWORD selfPid) {
    std::set<DWORD> seen;
    for (DWORD p = pid; p && !seen.count(p); ) {
        if (p == selfPid) return true;
        seen.insert(p);
        DWORD next = 0; for (const ProcRaw& r : raw) if (r.pid == p) next = r.ppid;
        p = next;
    }
    return false;
}

}  // namespace ak
