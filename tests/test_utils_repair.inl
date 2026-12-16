// Self Repair tests. No real tool, service or restore point: a stand-in computer records what a repair tried to do.
// (The update cache test renames real folders, inside the test folder only.)

struct FakePc {
    bool admin = true, pointWorks = true, busy = false, restartPending = false, startKeepsRunning = true;
    std::vector<std::pair<DWORD, std::wstring>> dism, sfc;     // answers, in order
    size_t dismAt = 0, sfcAt = 0;
    DWORD otherCode = 0;
    std::map<std::wstring, RepairServiceState> services;
    std::set<std::wstring> cannotStop, cannotStart;
    std::vector<std::wstring> calls;
    std::atomic<bool>* cancelDuringCheck = nullptr;
    bool Did(const wchar_t* part) const { for (const auto& c : calls) if (c.find(part) != std::wstring::npos) return true; return false; }
    RepairServiceState State(bool running, bool disabled = false) { RepairServiceState s; s.exists = true; s.running = running; s.stopped = !running; s.disabled = disabled; return s; }
    RepairEnv Env() {
        RepairEnv e;
        e.elevated = [this] { return admin; };
        e.run = [this](const std::wstring& exe, const std::wstring& args, const std::atomic<bool>* cancel) {
            calls.push_back(exe + L" " + args);
            RepairToolRun r; r.started = true;
            if (cancelDuringCheck && cancel) { r.cancelled = true; return r; }
            auto next = [&](std::vector<std::pair<DWORD, std::wstring>>& q, size_t& at) { if (at < q.size()) { r.code = q[at].first; r.output = q[at].second; ++at; } else r.started = false; };
            if (exe == L"Dism.exe") next(dism, dismAt); else if (exe == L"sfc.exe") next(sfc, sfcAt); else r.code = otherCode;
            return r;
        };
        e.restorePoint = [this](const std::wstring&, std::wstring& why) { calls.push_back(L"restorepoint"); if (!pointWorks) why = L"System Protection is turned off."; return pointWorks; };
        e.service = [this](const std::wstring& n) { const auto at = services.find(n); return at == services.end() ? RepairServiceState{} : at->second; };
        e.startService = [this](const std::wstring& n) {
            calls.push_back(L"start " + n);
            if (cannotStart.count(n)) return std::wstring(L"It did not start.");
            services[n] = State(startKeepsRunning); return std::wstring();
        };
        e.stopService = [this](const std::wstring& n) {
            calls.push_back(L"stop " + n);
            if (cannotStop.count(n)) return std::wstring(L"It did not stop in time.");
            services[n] = State(false); return std::wstring();
        };
        e.settle = [] {};
        e.updateActive = [this] { return busy; };
        e.pendingRestart = [this] { return restartPending; };
        e.network = [this](const std::wstring& what, std::wstring& detail) { calls.push_back(L"net " + what); detail = what; return what == L"adapter" || otherCode == 0; };
        e.historyFile = P(L"repair\\history.txt");
        return e;
    }
};
static void RepairTests() {
    const std::wstring healthy = L"No component store corruption detected.", repairable = L"The component store is repairable.", restored = L"The restore operation completed successfully.";
    const std::wstring sfcClean = L"Windows Resource Protection did not find any integrity violations.", sfcFixed = L"Windows Resource Protection found corrupt files and successfully repaired them.",
                       sfcStuck = L"Windows Resource Protection found corrupt files but was unable to fix some of them.", sfcBad = L"Windows Resource Protection found integrity violations.";
    const RepairConsent yes{ true, false };
    bool complete = true;
    for (const auto& p : RepairProcedures()) complete = complete && !p.explanation.empty() && !p.changes.empty() && !p.protection.empty() && (p.level == RepairLevel::Diagnose || !p.ifItFails.empty()) && (p.level < RepairLevel::Controlled || p.restorePoint);
    Check(complete, "every procedure explains itself; level 2 and 3 are protected and have recovery steps");

    FakePc pc; pc.dism = { { 0, repairable }, { 0, restored }, { 0, healthy } };
    RepairResult r = RunRepair(L"dism.restorehealth", {}, pc.Env());
    Check(r.status == RepairStatus::Refused && pc.calls.empty(), "no confirmation: nothing runs");
    pc.admin = false;
    Check(RunRepair(L"dism.restorehealth", yes, pc.Env()).status == RepairStatus::Refused && pc.calls.empty(), "administrator restrictions");
    pc.admin = true;
    r = RunRepair(L"dism.restorehealth", yes, pc.Env());
    Check(r.status == RepairStatus::Fixed && r.recovery.empty() && pc.calls.size() == 4 && pc.calls[0].find(L"ScanHealth") != std::wstring::npos && pc.calls[1] == L"restorepoint" &&
          pc.calls[2].find(L"RestoreHealth") != std::wstring::npos && pc.calls[3].find(L"ScanHealth") != std::wstring::npos, "a successful repair: confirm the damage, protect, repair, verify");
    pc = FakePc{}; pc.dism = { { 0, healthy } };
    Check(RunRepair(L"dism.restorehealth", yes, pc.Env()).status == RepairStatus::NotNeeded && !pc.Did(L"RestoreHealth") && !pc.Did(L"restorepoint"), "the problem is checked again first");
    pc = FakePc{}; pc.dism = { { 0x800f081f, L"Error" } };
    Check(RunRepair(L"dism.restorehealth", yes, pc.Env()).status == RepairStatus::Refused && !pc.Did(L"RestoreHealth"), "an unconfirmed diagnosis is not repaired");
    pc = FakePc{}; pc.dism = { { 0, repairable }, { 0x800f081f, L"Error: the source files could not be found." } };
    r = RunRepair(L"dism.restorehealth", yes, pc.Env());
    Check(r.status == RepairStatus::Failed && !r.recovery.empty(), "a failed repair gives recovery steps");
    pc = FakePc{}; pc.dism = { { 0, repairable }, { 0, restored }, { 0, repairable } };
    Check(RunRepair(L"dism.restorehealth", yes, pc.Env()).status == RepairStatus::Failed, "'success' is not believed when the check afterwards still finds damage");
    pc = FakePc{}; pc.dism = { { 0, repairable }, { 0, restored } };
    Check(RunRepair(L"dism.restorehealth", yes, pc.Env()).status == RepairStatus::DoneUnverified, "an impossible check is 'not verified'");
    pc = FakePc{}; pc.pointWorks = false; pc.dism = { { 0, repairable } };
    r = RunRepair(L"dism.restorehealth", yes, pc.Env());
    Check(r.status == RepairStatus::Refused && !pc.Did(L"RestoreHealth") && r.protectionNote.find(L"turned off") != std::wstring::npos, "no protection, no repair");
    pc = FakePc{}; pc.pointWorks = false; pc.dism = { { 0, repairable }, { 0, restored }, { 0, healthy } };
    r = RunRepair(L"dism.restorehealth", { true, true }, pc.Env());
    Check(r.status == RepairStatus::Fixed && r.protectionNote.find(L"you chose to continue") != std::wstring::npos, "going on without a restore point needs its own consent, and is recorded");

    pc = FakePc{}; pc.sfc = { { 0, sfcFixed }, { 0, sfcClean } };
    Check(RunRepair(L"sfc.scannow", yes, pc.Env()).status == RepairStatus::Fixed && pc.Did(L"/verifyonly"), "SFC repair is verified");
    pc = FakePc{}; pc.restartPending = true; pc.sfc = { { 0, sfcFixed } };
    Check(RunRepair(L"sfc.scannow", yes, pc.Env()).status == RepairStatus::NeedsRestart && !pc.Did(L"/verifyonly"), "restart requirement");
    pc = FakePc{}; pc.sfc = { { 0, sfcStuck } };
    Check(RunRepair(L"sfc.scannow", yes, pc.Env()).status == RepairStatus::Failed, "SFC could not repair");
    pc = FakePc{}; pc.sfc = { { 0, sfcFixed }, { 0, sfcBad } };
    Check(RunRepair(L"sfc.scannow", yes, pc.Env()).status == RepairStatus::Failed, "still damaged after SFC");
    pc = FakePc{}; pc.sfc = { { 0, L"نتيجة بلغة أخرى" } };
    Check(RunRepair(L"sfc.scannow", yes, pc.Env()).status == RepairStatus::DoneUnverified, "an unreadable result is never 'fixed'");

    // Cancellation.
    std::atomic<bool> stop{ true };
    pc = FakePc{}; pc.dism = { { 0, repairable } };
    Check(RunRepair(L"dism.restorehealth", yes, pc.Env(), &stop).status == RepairStatus::Cancelled && pc.calls.empty(), "cancelled before it starts");
    stop = false; pc.cancelDuringCheck = &stop;
    Check(RunRepair(L"dism.restorehealth", yes, pc.Env(), &stop).status == RepairStatus::Cancelled && !pc.Did(L"RestoreHealth"), "cancelled during the check");

    // Services.
    pc = FakePc{}; pc.services[L"Svc"] = pc.State(false);
    Check(RunRepair(L"service.start:Svc", yes, pc.Env()).status == RepairStatus::Fixed, "start a service");
    Check(RunRepair(L"service.start:Svc", yes, pc.Env()).status == RepairStatus::NotNeeded, "already running");
    pc.services[L"Off"] = pc.State(false, true);
    Check(RunRepair(L"service.start:Off", yes, pc.Env()).status == RepairStatus::Refused && !pc.Did(L"start Off") && RunRepair(L"service.start:Nope", yes, pc.Env()).status == RepairStatus::Refused, "disabled and unknown services are left alone");
    pc.services[L"Crashy"] = pc.State(false); pc.startKeepsRunning = false;
    r = RunRepair(L"service.start:Crashy", yes, pc.Env());
    Check(r.status == RepairStatus::Failed && r.notes.back().find(L"stopped again") != std::wstring::npos, "a service that stops again was not fixed");

    // Checks and small repairs.
    pc = FakePc{};
    r = RunRepair(L"chkdsk.scan:C:", {}, pc.Env());
    Check(r.status == RepairStatus::Checked && pc.calls.size() == 1 && pc.calls[0] == L"chkdsk.exe C: /scan", "a check needs no confirmation and uses /scan only");
    pc.otherCode = 3;
    Check(RunRepair(L"chkdsk.scan:C:", {}, pc.Env()).status == RepairStatus::Failed && RunRepair(L"chkdsk.scan:\"& x", {}, pc.Env()).status == RepairStatus::Refused, "chkdsk errors; nothing but a drive letter is passed on");
    pc = FakePc{};
    Check(RunRepair(L"dns.flush", yes, pc.Env()).status == RepairStatus::DoneUnverified, "a flush cannot be verified, and says so");
    r = RunRepair(L"network.diagnose", {}, pc.Env());
    Check(r.status == RepairStatus::Checked && r.notes.size() == 3, "network check");
    pc = FakePc{}; pc.services[L"wuauserv"] = pc.State(false, true); pc.services[L"bits"] = pc.State(true);
    r = RunRepair(L"windowsupdate.diagnose", {}, pc.Env());
    bool disabledSeen = false, missingSeen = false;
    for (const auto& n : r.notes) { disabledSeen |= n.find(L"DISABLED") != std::wstring::npos; missingSeen |= n.find(L"cryptsvc: MISSING") != std::wstring::npos; }
    Check(r.status == RepairStatus::Checked && disabledSeen && missingSeen && !pc.Did(L"start ") && !pc.Did(L"stop "), "update check changes nothing");

    // The update cache: real folders in the test area, stand-in services.
    Put(L"repair\\wu\\Download\\pkg\\a.cab", "old download");
    auto cacheEnv = [&](FakePc& f) { RepairEnv e = f.Env(); e.updateDownloadDir = P(L"repair\\wu\\Download"); return e; };
    auto fresh = [] { FakePc f; f.services[L"wuauserv"] = f.State(true); f.services[L"bits"] = f.State(true); return f; };
    pc = fresh(); pc.busy = true;
    Check(RunRepair(L"windowsupdate.cache", yes, cacheEnv(pc)).status == RepairStatus::Refused && !pc.Did(L"stop "), "not while updates install");
    pc = fresh(); pc.cannotStop = { L"bits" };
    r = RunRepair(L"windowsupdate.cache", yes, cacheEnv(pc));
    Check(r.status == RepairStatus::Failed && Has(L"repair\\wu\\Download\\pkg\\a.cab") && pc.services[L"wuauserv"].running && pc.Did(L"start wuauserv"), "a service that will not stop: nothing changes and the others come back");
    pc = fresh();
    {
        HANDLE busyFile = CreateFileW(P(L"repair\\wu\\Download\\pkg\\a.cab").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        r = RunRepair(L"windowsupdate.cache", yes, cacheEnv(pc));
        CloseHandle(busyFile);
        Check(r.status == RepairStatus::Failed && pc.services[L"wuauserv"].running && pc.services[L"bits"].running && Has(L"repair\\wu\\Download\\pkg\\a.cab"), "a folder in use: services restarted, nothing changed");
    }
    pc = fresh();
    r = RunRepair(L"windowsupdate.cache", yes, cacheEnv(pc));
    Check(r.status == RepairStatus::DoneUnverified && !r.setAside.empty() && Has(L"repair\\wu\\Download") && !Has(L"repair\\wu\\Download\\pkg") && PathTaken(r.setAside + L"\\pkg\\a.cab") &&
          pc.services[L"wuauserv"].running && pc.services[L"bits"].running, "cache rebuilt, old one kept, services running again");
    Check(!RestoreUpdateCache(P(L"repair\\wu"), cacheEnv(pc)).empty(), "only a folder this repair set aside can be restored");
    Check(RestoreUpdateCache(r.setAside, cacheEnv(pc)).empty() && Get(L"repair\\wu\\Download\\pkg\\a.cab") == "old download" && pc.services[L"bits"].running, "rollback puts the old cache back");

    // Planning and dependencies.
    DsFindings found;
    DsAdd(found, L"a", DsArea::Services, DsSeverity::Warning, true, L"a", L"e", L"a", L"service.start:Svc");
    DsAdd(found, L"b", DsArea::Integrity, DsSeverity::Warning, true, L"b", L"e", L"a", L"sfc.scannow");
    DsAdd(found, L"c", DsArea::Integrity, DsSeverity::Warning, true, L"c", L"e", L"a", L"dism.restorehealth");
    DsAdd(found, L"d", DsArea::Security, DsSeverity::Warning, true, L"d", L"e", L"a", L"settings.security");
    DsAdd(found, L"e", DsArea::Integrity, DsSeverity::Warning, true, L"e", L"e", L"a", L"sfc.scannow");
    const auto plan = PlanRepairs(found);
    Check(plan.size() == 3 && plan[0] == L"dism.restorehealth" && plan[1] == L"sfc.scannow", "one plan: no doubles, no page links, the store first");
    bool known = true;
    for (const wchar_t* id : { L"dism.restorehealth", L"sfc.scannow", L"chkdsk.scan", L"service.start:x", L"windowsupdate.diagnose" }) known = known && FindRepair(id) != nullptr;
    Check(known && RepairIsNavigation(L"settings.security") && RepairIsNavigation(L"cleaner.open") && RepairIsNavigation(L"registrycare.open") && RepairIsNavigation(L"restart"), "every repair DeepScan names exists");
    pc = FakePc{}; pc.dism = { { 0, repairable }, { 1, L"Error" } }; pc.services[L"Svc"] = pc.State(false);
    const auto results = RunRepairPlan({ L"service.start:Svc", L"sfc.scannow", L"dism.restorehealth" }, { { L"dism.restorehealth", yes }, { L"sfc.scannow", yes }, { L"service.start:Svc", yes } }, pc.Env());
    Check(results.size() == 3 && results[0].status == RepairStatus::Failed && results[1].status == RepairStatus::Skipped && !pc.Did(L"sfc.exe") && results[2].status == RepairStatus::Fixed,
          "a failed repair stops what depends on it, not the rest");
    pc = FakePc{};
    Check(RunRepairPlan({ L"sfc.scannow" }, {}, pc.Env())[0].status == RepairStatus::Refused && pc.calls.empty(), "a plan runs nothing that was not confirmed");
    const std::string log = Get(L"repair\\history.txt");
    Check(log.find("Repair the Windows component store") != std::string::npos && log.find("Fixed (verified)") != std::string::npos && log.find("Not started") != std::string::npos && log.find("Skipped") != std::string::npos, "every attempt is in the repair journal");
}

// `--repair-checks`: the two check-only procedures on this computer. Changes nothing.
static int RepairChecksThisComputer() {
    for (const wchar_t* id : { L"network.diagnose", L"windowsupdate.diagnose" }) {
        const RepairResult r = RunRepair(id, {}, LiveRepairEnv(L""));
        std::printf("%ls: %ls\n", r.title.c_str(), RepairStatusName(r.status));
        for (const auto& n : r.notes) std::printf("    %ls\n", n.c_str());
    }
    return 0;
}
