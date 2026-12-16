// AnkhCore 3.1 System Care - Self Repair. Turns a DeepScan finding into a known procedure and runs it by one rule:
//   check the problem is still there -> explain -> confirm -> protect -> repair -> CHECK THE RESULT -> record.
// "Fixed" is said only when a check made after the repair shows it. A tool's own "success" without such a check is reported as
// done but not verified. A failed repair stops the repairs that depend on it and says how to recover.
// No service's start type, no security setting and no boot or disk structure is changed here.
#pragma once
#include "deep_scan.h"
#include <ws2tcpip.h>
#include <iphlpapi.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")

namespace ak::util {

enum class RepairLevel { Diagnose = 0, Safe = 1, Controlled = 2, Advanced = 3 };
inline const wchar_t* RepairLevelName(RepairLevel l) {
    return l == RepairLevel::Diagnose ? L"Check only" : l == RepairLevel::Safe ? L"Level 1 - Safe repair" : l == RepairLevel::Controlled ? L"Level 2 - Controlled repair" : L"Level 3 - Advanced repair";
}
enum class RepairStatus {
    Fixed,            // checked after the repair: the problem is gone
    DoneUnverified,   // the tool reported success, but no check can confirm the effect
    Checked,          // a check-only procedure ran; see the notes
    NotNeeded,        // the problem was not there any more
    NeedsRestart,     // finish by restarting, then scan again
    Failed,
    Refused,          // not started: no confirmation, no rights, no protection, or the diagnosis could not be confirmed
    Cancelled,
    Skipped           // an earlier repair it depends on did not succeed
};
inline const wchar_t* RepairStatusName(RepairStatus s) {
    static const wchar_t* n[] = { L"Fixed (verified)", L"Done, not verified", L"Checked", L"Nothing to repair", L"Restart needed", L"Failed", L"Not started", L"Cancelled", L"Skipped" };
    return n[static_cast<int>(s)];
}
struct RepairProc {
    std::wstring id, title, category;
    RepairLevel level = RepairLevel::Safe;
    std::wstring explanation, changes, protection, ifItFails;
    bool needsAdmin = false, restorePoint = false, mayNeedRestart = false;
};
// "service.start:<name>" shares one procedure.
inline std::wstring RepairBaseId(const std::wstring& id) { return id.substr(0, id.find(L':')); }
inline std::wstring RepairArgument(const std::wstring& id) { const size_t c = id.find(L':'); return c == std::wstring::npos ? std::wstring() : id.substr(c + 1); }
inline const std::vector<RepairProc>& RepairProcedures() {
    static const std::vector<RepairProc> v = [] {
        std::vector<RepairProc> p;
        auto add = [&](const wchar_t* id, const wchar_t* title, const wchar_t* category, RepairLevel level, bool admin, bool point, bool restart,
                       const wchar_t* explanation, const wchar_t* changes, const wchar_t* protection, const wchar_t* ifItFails) {
            p.push_back({ id, title, category, level, explanation, changes, protection, ifItFails, admin, point, restart });
        };
        add(L"dism.restorehealth", L"Repair the Windows component store", L"Windows integrity", RepairLevel::Advanced, true, true, true,
            L"Windows keeps a store of its own files that other repairs copy from.", L"Runs DISM RestoreHealth. It can download files from Windows Update and take 30 minutes or more. It is not interrupted once started.",
            L"A System Restore point first.", L"Check the internet connection and Windows Update, restart, and try again. If it still fails, an in-place repair installation of Windows keeps your files and programs.");
        add(L"sfc.scannow", L"Repair protected Windows files", L"Windows integrity", RepairLevel::Controlled, true, true, true,
            L"Replaces damaged Windows files with good copies from the component store.", L"Runs SFC ScanNow. It is not interrupted once started.",
            L"A System Restore point first.", L"Repair the component store (DISM RestoreHealth), restart, then run this again. Details are in C:\\Windows\\Logs\\CBS\\CBS.log.");
        add(L"chkdsk.scan", L"Check a drive for file system errors", L"File system", RepairLevel::Diagnose, true, false, false,
            L"Looks for errors while the drive stays in use.", L"Runs CHKDSK /scan. It does not take the drive offline.",
            L"None needed.", L"If errors are found, back up your files first, then run \"chkdsk <drive> /f\" from an administrator prompt; it may need a restart.");
        add(L"service.start", L"Start a stopped service", L"Services", RepairLevel::Safe, true, false, false,
            L"Starts a service that should be running. Its settings are not changed.", L"Starts the service.",
            L"None needed: stopping it again returns things to how they are now.", L"The service's own error is in the System log. Repair or reinstall the program it belongs to.");
        add(L"dns.flush", L"Clear the DNS cache", L"Network", RepairLevel::Safe, false, false, false,
            L"Windows remembers website addresses; a stale entry can stop a site from opening.", L"Runs ipconfig /flushdns. Addresses are looked up again.",
            L"None needed.", L"Restart the computer and the router.");
        add(L"network.diagnose", L"Check the network", L"Network", RepairLevel::Diagnose, false, false, false,
            L"Checks for a connected adapter, a gateway and working name lookup.", L"Changes nothing. It looks up one Microsoft test address.",
            L"None needed.", L"");
        add(L"windowsupdate.diagnose", L"Check Windows Update", L"Windows Update", RepairLevel::Diagnose, false, false, false,
            L"Checks the services, free space and restart state Windows Update depends on.", L"Changes nothing.", L"None needed.", L"");
        add(L"windowsupdate.cache", L"Rebuild the Windows Update download cache", L"Windows Update", RepairLevel::Controlled, true, true, true,
            L"A damaged download cache can make the same update fail again and again.",
            L"Stops Windows Update and BITS, sets the download folder aside under a new name, and starts the services again. Nothing is deleted.",
            L"The old folder is kept and can be put back; also a System Restore point.", L"The old download folder is put back automatically if a step fails.");
        return p;
    }();
    return v;
}
inline const RepairProc* FindRepair(const std::wstring& id) {
    for (const auto& p : RepairProcedures()) if (p.id == RepairBaseId(id)) return &p;
    return nullptr;
}
// Ids DeepScan uses that open a page or give advice instead of running something.
inline bool RepairIsNavigation(const std::wstring& id) { return id == L"settings.security" || id == L"cleaner.open" || id == L"registrycare.open" || id == L"restart"; }

// ---------------------------------------------------------------- what a repair may do to the computer
struct RepairToolRun { bool started = false, cancelled = false; DWORD code = 0; std::wstring output; };
struct RepairServiceState { bool exists = false, running = false, disabled = false, stopped = false; };
struct RepairEnv {
    std::function<bool()> elevated;
    std::function<RepairToolRun(const std::wstring& exe, const std::wstring& args, const std::atomic<bool>* cancel)> run;
    std::function<bool(const std::wstring& description, std::wstring& why)> restorePoint;
    std::function<RepairServiceState(const std::wstring& name)> service;
    std::function<std::wstring(const std::wstring& name)> startService, stopService;   // "" = reached the wanted state
    std::function<void()> settle;                                                     // a pause before checking that a started service stays up
    std::function<bool()> updateActive, pendingRestart;
    std::function<bool(const std::wstring& adapterCheck, std::wstring& detail)> network;   // "adapter" or "lookup"
    std::wstring updateDownloadDir;
    std::wstring historyFile;
};
struct RepairResult {
    std::wstring id, title, recovery, protectionNote;
    RepairStatus status = RepairStatus::Refused;
    std::vector<std::wstring> notes;
    std::wstring setAside;        // windowsupdate.cache: where the old folder is now
    bool Succeeded() const { return status == RepairStatus::Fixed || status == RepairStatus::DoneUnverified || status == RepairStatus::Checked || status == RepairStatus::NotNeeded; }
};
struct RepairConsent { bool confirmed = false, withoutRestorePoint = false; };   // the second one is a separate, explicit "go on anyway"

namespace repair_detail {
inline bool Tool(const RepairEnv& env, const std::wstring& exe, const std::wstring& args, RepairToolRun& run, RepairResult& r, const std::atomic<bool>* cancel) {
    run = env.run(exe, args, cancel);
    if (run.cancelled) { r.status = RepairStatus::Cancelled; r.notes.push_back(L"Cancelled during a check; nothing was repaired."); return false; }
    if (!run.started) { r.status = RepairStatus::Failed; r.notes.push_back(NameOf(exe) + L" could not be started."); return false; }
    return true;
}
inline DsToolVerdict Dism(const RepairToolRun& t) { return ParseDism(t.code, t.output); }
const wchar_t* const kDism = L"Dism.exe";
const wchar_t* const kDismCheck = L"/Online /English /Cleanup-Image /ScanHealth";
const wchar_t* const kDismRestore = L"/Online /English /Cleanup-Image /RestoreHealth";
}

// Step 6 onwards of the workflow, for one procedure. The restore point is made only once the diagnosis is confirmed.
inline RepairResult RunRepair(const std::wstring& id, const RepairConsent& consent, const RepairEnv& env, const std::atomic<bool>* cancel = nullptr) {
    using namespace repair_detail;
    RepairResult r; r.id = id;
    const RepairProc* p = FindRepair(id);
    if (!p) { r.title = id; r.notes.push_back(L"There is no repair procedure with this name."); return r; }
    r.title = p->title; r.recovery = p->ifItFails;
    const std::wstring argument = RepairArgument(id);
    auto finish = [&](RepairStatus s, const std::wstring& note = {}) {
        r.status = s;
        if (!note.empty()) r.notes.push_back(note);
        if (r.Succeeded() && s != RepairStatus::Checked) r.recovery.clear();
        std::wstring line = NowText(true) + L"  Repair  " + r.title + (argument.empty() ? L"" : L" (" + argument + L")") + L": " + RepairStatusName(s);
        for (const auto& n : r.notes) line += L" | " + n;
        if (!r.protectionNote.empty()) line += L" | " + r.protectionNote;
        if (!env.historyFile.empty()) AppendLine(env.historyFile, ReplaceText(ReplaceText(line, L"\r", L" ", true), L"\n", L" ", true));
        return r;
    };
    if (p->level != RepairLevel::Diagnose && !consent.confirmed) return finish(RepairStatus::Refused, L"It needs your confirmation.");
    if (p->needsAdmin && !(env.elevated && env.elevated())) return finish(RepairStatus::Refused, L"Administrator rights are needed.");
    if (Cancelled(cancel)) return finish(RepairStatus::Cancelled, L"Cancelled before it started.");
    // Called by each repair after its diagnosis is confirmed and before its first change.
    auto protect = [&]() {
        if (!p->restorePoint) return true;
        std::wstring why;
        if (env.restorePoint && env.restorePoint(L"AnkhCore: before " + p->title, why)) { r.protectionNote = L"A System Restore point was made."; return true; }
        if (consent.withoutRestorePoint) { r.protectionNote = L"No System Restore point (" + why + L"); you chose to continue."; return true; }
        r.protectionNote = L"No System Restore point: " + why;
        return false;
    };
    const wchar_t* const noPoint = L"A restore point could not be made, so nothing was changed. You can choose to continue without one.";

    if (p->id == L"dism.restorehealth") {
        RepairToolRun t;
        if (!Tool(env, kDism, kDismCheck, t, r, cancel)) return finish(r.status);
        const DsToolVerdict before = Dism(t);
        if (before == DsToolVerdict::Healthy) return finish(RepairStatus::NotNeeded, L"DISM found no damage.");
        if (before == DsToolVerdict::Unrepairable) return finish(RepairStatus::Refused, L"DISM says the store cannot be repaired this way.");
        if (before != DsToolVerdict::Repairable) return finish(RepairStatus::Refused, L"The damage could not be confirmed, so nothing was changed.");
        if (!protect()) return finish(RepairStatus::Refused, noPoint);
        if (Cancelled(cancel)) return finish(RepairStatus::Cancelled, L"Cancelled before the repair started.");
        if (!Tool(env, kDism, kDismRestore, t, r, nullptr)) return finish(r.status);
        const DsToolVerdict outcome = Dism(t);
        if (outcome != DsToolVerdict::Repaired) return finish(RepairStatus::Failed, L"DISM did not report a completed repair (code " + std::to_wstring(t.code) + L").");
        if (!Tool(env, kDism, kDismCheck, t, r, nullptr)) return finish(RepairStatus::DoneUnverified, L"DISM reported a repair, but the check afterwards could not run.");
        if (Dism(t) == DsToolVerdict::Healthy) return finish(RepairStatus::Fixed, L"A new scan finds no damage.");
        return finish(RepairStatus::Failed, L"A new scan still reports damage.");
    }
    if (p->id == L"sfc.scannow") {
        // ScanNow checks and repairs in one pass, so a separate check before it would only double the wait.
        if (!protect()) return finish(RepairStatus::Refused, noPoint);
        if (Cancelled(cancel)) return finish(RepairStatus::Cancelled, L"Cancelled before the repair started.");
        RepairToolRun t;
        if (!Tool(env, L"sfc.exe", L"/scannow", t, r, nullptr)) return finish(r.status);
        const DsToolVerdict outcome = ParseSfc(t.output);
        if (outcome == DsToolVerdict::Healthy) return finish(RepairStatus::NotNeeded, L"SFC found no damaged files.");
        if (outcome == DsToolVerdict::PendingRestart) return finish(RepairStatus::NeedsRestart, L"A repair is already waiting for a restart.");
        if (outcome == DsToolVerdict::Unrepairable) return finish(RepairStatus::Failed, L"SFC could not repair some files.");
        if (outcome != DsToolVerdict::Repaired) return finish(RepairStatus::DoneUnverified, L"SFC's result could not be understood.");
        if (env.pendingRestart && env.pendingRestart()) return finish(RepairStatus::NeedsRestart, L"SFC repaired files. Restart, then scan again to confirm.");
        if (!Tool(env, L"sfc.exe", L"/verifyonly", t, r, nullptr)) return finish(RepairStatus::DoneUnverified, L"SFC reported a repair, but the check afterwards could not run.");
        const DsToolVerdict after = ParseSfc(t.output);
        if (after == DsToolVerdict::Healthy) return finish(RepairStatus::Fixed, L"A new check finds no damaged files.");
        if (after == DsToolVerdict::PendingRestart) return finish(RepairStatus::NeedsRestart, L"Restart, then scan again to confirm.");
        return finish(after == DsToolVerdict::Corrupt || after == DsToolVerdict::Unrepairable ? RepairStatus::Failed : RepairStatus::DoneUnverified, L"The check after the repair did not come back clean.");
    }
    if (p->id == L"chkdsk.scan") {
        const std::wstring drive = argument.empty() ? WinDir().substr(0, 2) : argument.substr(0, 2);
        if (drive.size() != 2 || !iswalpha(drive[0]) || drive[1] != L':') return finish(RepairStatus::Refused, L"That is not a drive.");
        RepairToolRun t;
        if (!Tool(env, L"chkdsk.exe", drive + L" /scan", t, r, cancel)) return finish(r.status);
        // chkdsk's exit codes do not depend on the display language.
        if (t.code == 0) return finish(RepairStatus::Checked, L"No file system errors on " + drive + L".");
        if (t.code == 1 || t.code == 2) return finish(RepairStatus::Checked, L"CHKDSK reports something to clean up or correct on " + drive + L" (code " + std::to_wstring(t.code) + L"). Back up, then follow the instructions.");
        return finish(RepairStatus::Failed, L"CHKDSK could not complete the check or found errors it did not fix (code " + std::to_wstring(t.code) + L").");
    }
    if (p->id == L"service.start") {
        if (argument.empty()) return finish(RepairStatus::Refused, L"No service was named.");
        const RepairServiceState s = env.service(argument);
        if (!s.exists) return finish(RepairStatus::Refused, L"There is no service called " + argument + L".");
        if (s.running) return finish(RepairStatus::NotNeeded, L"The service is already running.");
        if (s.disabled) return finish(RepairStatus::Refused, L"The service is disabled. AnkhCore does not change how services start.");
        const std::wstring why = env.startService(argument);
        if (!why.empty()) return finish(RepairStatus::Failed, why);
        if (env.settle) env.settle();
        if (!env.service(argument).running) return finish(RepairStatus::Failed, L"It started and then stopped again.");
        return finish(RepairStatus::Fixed, L"The service is running and stayed running.");
    }
    if (p->id == L"dns.flush") {
        RepairToolRun t;
        if (!Tool(env, L"ipconfig.exe", L"/flushdns", t, r, cancel)) return finish(r.status);
        return t.code == 0 ? finish(RepairStatus::DoneUnverified, L"Windows reported that the cache was cleared.") : finish(RepairStatus::Failed, L"ipconfig reported an error.");
    }
    if (p->id == L"network.diagnose") {
        std::wstring detail;
        const bool adapter = env.network(L"adapter", detail);
        r.notes.push_back(detail);
        if (!adapter) return finish(RepairStatus::Checked, L"Check the cable or Wi-Fi first.");
        const bool lookup = env.network(L"lookup", detail);
        r.notes.push_back(detail);
        return finish(RepairStatus::Checked, lookup ? L"The basics work." : L"Connected, but names cannot be looked up: try clearing the DNS cache, or another DNS server.");
    }
    if (p->id == L"windowsupdate.diagnose") {
        for (const wchar_t* name : { L"wuauserv", L"bits", L"cryptsvc" }) {
            const RepairServiceState s = env.service(name);
            r.notes.push_back(std::wstring(name) + L": " + (!s.exists ? L"MISSING" : s.disabled ? L"DISABLED - updates cannot work" : s.running ? L"running" : L"stopped (it starts when needed)"));
        }
        r.notes.push_back(env.pendingRestart && env.pendingRestart() ? L"A restart is waiting: restart before anything else." : L"No restart is waiting.");
        ULARGE_INTEGER avail{};
        if (!env.updateDownloadDir.empty() && GetDiskFreeSpaceExW(env.updateDownloadDir.substr(0, 3).c_str(), &avail, nullptr, nullptr))
            r.notes.push_back(L"Free space on the system drive: " + FormatBytes(avail.QuadPart));
        return finish(RepairStatus::Checked);
    }
    if (p->id == L"windowsupdate.cache") {
        const std::wstring dir = env.updateDownloadDir;
        if (dir.empty() || !DirExists(Long(dir))) return finish(RepairStatus::Refused, L"The download folder was not found.");
        if (!SamePath(RealPath(dir), FullPath(dir))) return finish(RepairStatus::Refused, L"The download folder is a link to another place.");
        if (env.updateActive && env.updateActive()) return finish(RepairStatus::Refused, L"Windows is installing updates. Wait for it to finish.");
        if (env.pendingRestart && env.pendingRestart()) return finish(RepairStatus::Refused, L"Restart first: an update is waiting to finish.");
        for (const wchar_t* name : { L"wuauserv", L"bits" }) if (env.service(name).disabled) return finish(RepairStatus::Refused, std::wstring(name) + L" is disabled.");
        if (!protect()) return finish(RepairStatus::Refused, noPoint);
        if (Cancelled(cancel)) return finish(RepairStatus::Cancelled, L"Cancelled before anything was stopped.");
        if (kTestBuild && !InTestArea(dir)) { TestRefused(L"rebuild the update cache"); return finish(RepairStatus::Refused, L"Refused in the test build."); }
        std::vector<std::wstring> wasRunning;
        for (const wchar_t* name : { L"wuauserv", L"bits" }) if (env.service(name).running) wasRunning.push_back(name);
        // From here the services are started again whatever happens.
        auto restart = [&] {
            for (const auto& name : wasRunning) {
                const std::wstring why = env.startService(name);
                if (!why.empty()) r.notes.push_back(name + L" could not be started again: " + why + L" It starts after a restart.");
            }
        };
        for (const wchar_t* name : { L"wuauserv", L"bits" }) {
            const std::wstring why = env.stopService(name);
            if (!why.empty() || !env.service(name).stopped) { restart(); return finish(RepairStatus::Failed, std::wstring(name) + L" could not be stopped, so nothing was changed. " + why); }
        }
        const std::wstring aside = UniquePath(ParentOf(dir), NameOf(dir) + L".ankhcore-old");
        if (aside.empty() || !MoveFileExW(Long(dir).c_str(), Long(aside).c_str(), 0)) { restart(); return finish(RepairStatus::Failed, L"The folder is in use, so nothing was changed."); }
        if (!CreateDirectoryW(Long(dir).c_str(), nullptr)) {
            const bool back = MoveFileExW(Long(aside).c_str(), Long(dir).c_str(), 0) != 0;
            restart();
            return finish(RepairStatus::Failed, back ? L"A new folder could not be made; the old one was put back." : L"A new folder could not be made. The old one is at " + aside + L".");
        }
        r.setAside = aside;
        restart();
        r.notes.push_back(L"The old downloads are kept in " + aside + L". Delete it once updates work.");
        // Whether the failing update now installs can only be seen by running Windows Update.
        return finish(RepairStatus::DoneUnverified, L"The cache was rebuilt. Run Windows Update to see whether the update installs.");
    }
    return finish(RepairStatus::Refused, L"This procedure is not implemented.");
}
// Puts the set-aside download folder back (the rollback of windowsupdate.cache). The newer folder is kept too, under another name.
inline std::wstring RestoreUpdateCache(const std::wstring& setAside, const RepairEnv& env) {
    const std::wstring dir = env.updateDownloadDir;
    if (dir.empty() || !DirExists(Long(setAside)) || !SamePath(ParentOf(setAside), ParentOf(dir)) || !StartsWith(Lower(NameOf(setAside)), Lower(NameOf(dir) + L".ankhcore-old").c_str()))
        return L"That is not a folder this repair set aside.";
    if (!(env.elevated && env.elevated())) return L"Administrator rights are needed.";
    std::vector<std::wstring> wasRunning;
    for (const wchar_t* name : { L"wuauserv", L"bits" }) {
        if (env.service(name).running) wasRunning.push_back(name);
        if (!env.stopService(name).empty()) { for (const auto& n : wasRunning) env.startService(n); return std::wstring(name) + L" could not be stopped."; }
    }
    std::wstring why;
    const std::wstring newer = UniquePath(ParentOf(dir), NameOf(dir) + L".ankhcore-new");
    if (DirExists(Long(dir)) && !MoveFileExW(Long(dir).c_str(), Long(newer).c_str(), 0)) why = L"The current folder is in use.";
    else if (!MoveFileExW(Long(setAside).c_str(), Long(dir).c_str(), 0)) { MoveFileExW(Long(newer).c_str(), Long(dir).c_str(), 0); why = L"The old folder could not be put back."; }
    for (const auto& n : wasRunning) env.startService(n);
    return why;
}

// ---------------------------------------------------------------- several repairs
// The component store is repaired before the files that are copied from it.
inline int RepairOrder(const std::wstring& id) { return id == L"dism.restorehealth" ? 0 : id == L"sfc.scannow" ? 1 : 2; }
inline std::vector<std::wstring> PlanRepairs(const DsFindings& findings) {
    std::vector<std::wstring> ids;
    for (const auto& f : findings)
        if (!f.repair.empty() && !RepairIsNavigation(f.repair) && FindRepair(f.repair) && std::find(ids.begin(), ids.end(), f.repair) == ids.end()) ids.push_back(f.repair);
    std::stable_sort(ids.begin(), ids.end(), [](const std::wstring& a, const std::wstring& b) { return RepairOrder(a) < RepairOrder(b); });
    return ids;
}
inline std::vector<RepairResult> RunRepairPlan(std::vector<std::wstring> ids, const std::map<std::wstring, RepairConsent>& consents, const RepairEnv& env,
                                               const std::atomic<bool>* cancel = nullptr, const std::function<void(size_t, size_t, const std::wstring&)>& progress = {}) {
    std::stable_sort(ids.begin(), ids.end(), [](const std::wstring& a, const std::wstring& b) { return RepairOrder(a) < RepairOrder(b); });
    std::vector<RepairResult> out;
    bool storeNotRepaired = false;
    for (size_t i = 0; i < ids.size(); ++i) {
        const RepairProc* p = FindRepair(ids[i]);
        if (progress) progress(i, ids.size(), p ? p->title : ids[i]);
        RepairResult r;
        if (ids[i] == L"sfc.scannow" && storeNotRepaired) {
            r.id = ids[i]; r.title = p->title; r.status = RepairStatus::Skipped; r.recovery = p->ifItFails;
            r.notes.push_back(L"The component store was not repaired, and this repair copies from it.");
            if (!env.historyFile.empty()) AppendLine(env.historyFile, NowText(true) + L"  Repair  " + r.title + L": Skipped");
        } else {
            const auto c = consents.find(ids[i]);
            r = RunRepair(ids[i], c == consents.end() ? RepairConsent{} : c->second, env, cancel);
        }
        if (ids[i] == L"dism.restorehealth") storeNotRepaired = !(r.status == RepairStatus::Fixed || r.status == RepairStatus::NotNeeded);
        out.push_back(std::move(r));
    }
    return out;
}

// ---------------------------------------------------------------- the live environment
inline RepairServiceState LiveServiceState(const std::wstring& name) {
    RepairServiceState s;
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) return s;
    if (SC_HANDLE h = OpenServiceW(scm, name.c_str(), SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG)) {
        s.exists = true;
        SERVICE_STATUS st{};
        if (QueryServiceStatus(h, &st)) { s.running = st.dwCurrentState == SERVICE_RUNNING; s.stopped = st.dwCurrentState == SERVICE_STOPPED; }
        DWORD n = 0; QueryServiceConfigW(h, nullptr, 0, &n);
        std::vector<uint8_t> b(n);
        if (n && QueryServiceConfigW(h, reinterpret_cast<QUERY_SERVICE_CONFIGW*>(b.data()), n, &n)) s.disabled = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(b.data())->dwStartType == SERVICE_DISABLED;
        CloseServiceHandle(h);
    }
    CloseServiceHandle(scm);
    return s;
}
// Starts or stops and waits up to 60 s. Never changes the service's configuration.
inline std::wstring LiveServiceControl(const std::wstring& name, bool start) {
    if (kTestBuild) { TestRefused((start ? L"start service " : L"stop service ") + name); return L"Refused in the test build."; }
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) return L"The service manager could not be opened.";
    std::wstring why;
    SC_HANDLE h = OpenServiceW(scm, name.c_str(), SERVICE_QUERY_STATUS | (start ? SERVICE_START : SERVICE_STOP));
    if (!h) why = GetLastError() == ERROR_ACCESS_DENIED ? L"Access denied." : L"The service could not be opened.";
    else {
        const DWORD wanted = start ? SERVICE_RUNNING : SERVICE_STOPPED;
        SERVICE_STATUS st{};
        const BOOL ok = start ? StartServiceW(h, 0, nullptr) : ControlService(h, SERVICE_CONTROL_STOP, &st);
        const DWORD e = ok ? 0 : GetLastError();
        if (e && e != (start ? ERROR_SERVICE_ALREADY_RUNNING : ERROR_SERVICE_NOT_ACTIVE)) why = L"Windows refused (error " + std::to_wstring(e) + L").";
        else {
            for (int i = 0; i < 240 && QueryServiceStatus(h, &st) && st.dwCurrentState != wanted; ++i) {
                if (start && st.dwCurrentState == SERVICE_STOPPED && i > 8) break;
                Sleep(250);
            }
            if (!QueryServiceStatus(h, &st) || st.dwCurrentState != wanted)
                why = start ? L"It did not start" + (st.dwWin32ExitCode ? L" (error " + std::to_wstring(st.dwWin32ExitCode) + L")." : std::wstring(L" in time.")) : std::wstring(L"It did not stop in time.");
        }
        CloseServiceHandle(h);
    }
    CloseServiceHandle(scm);
    return why;
}
inline bool LiveNetworkCheck(const std::wstring& what, std::wstring& detail) {
    if (what == L"adapter") {
        ULONG size = 32768;
        std::vector<uint8_t> buf(size);
        ULONG rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data()), &size);
        if (rc == ERROR_BUFFER_OVERFLOW) { buf.resize(size); rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data()), &size); }
        if (rc != NO_ERROR) { detail = L"The network adapters could not be read."; return false; }
        for (auto* a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data()); a; a = a->Next)
            if (a->OperStatus == IfOperStatusUp && a->IfType != IF_TYPE_SOFTWARE_LOOPBACK && a->FirstGatewayAddress) { detail = std::wstring(L"Connected adapter with a gateway: ") + a->FriendlyName; return true; }
        detail = L"No connected adapter has a gateway.";
        return false;
    }
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) { detail = L"Networking could not be started."; return false; }
    ADDRINFOW* result = nullptr;
    const bool ok = GetAddrInfoW(L"www.msftconnecttest.com", nullptr, nullptr, &result) == 0;
    if (result) FreeAddrInfoW(result);
    WSACleanup();
    detail = ok ? L"Name lookup works." : L"Name lookup failed.";
    return ok;
}
inline RepairEnv LiveRepairEnv(const std::wstring& historyFile) {
    RepairEnv e;
    e.elevated = [] { return IsElevated(); };
    e.run = [](const std::wstring& exe, const std::wstring& args, const std::atomic<bool>* cancel) {
        const SevenZipRun x = RunSevenZip(SysDir() + L"\\" + exe, args, cancel);   // the shared hidden, cancellable runner
        return RepairToolRun{ x.started, x.cancelled, x.code, DecodeToolOutput(x.output) };
    };
    e.restorePoint = [](const std::wstring& description, std::wstring& why) { return CreateRestorePoint(description, why); };
    e.service = LiveServiceState;
    e.startService = [](const std::wstring& n) { return LiveServiceControl(n, true); };
    e.stopService = [](const std::wstring& n) { return LiveServiceControl(n, false); };
    e.settle = [] { Sleep(5000); };
    e.updateActive = WindowsUpdateActive;
    e.pendingRestart = [] { return PendingReboot(); };
    e.network = LiveNetworkCheck;
    e.updateDownloadDir = WinDir() + L"\\SoftwareDistribution\\Download";
    e.historyFile = historyFile;
    return e;
}

}  // namespace ak::util
