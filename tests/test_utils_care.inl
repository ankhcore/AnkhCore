// Smart Cleaner and AutoCare tests. Everything happens inside the test folder; the Recycle Bin, running programs and Windows
// Update are replaced by stand-ins. No scheduled task is registered (the definition is only validated).

static void Age(const std::wstring& rel, int days) {
    HANDLE f = CreateFileW(P(rel).c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    FILETIME now; GetSystemTimeAsFileTime(&now);
    uint64_t t = ((static_cast<uint64_t>(now.dwHighDateTime) << 32) | now.dwLowDateTime) - static_cast<uint64_t>(days) * 864000000000ull;
    FILETIME ft{ static_cast<DWORD>(t), static_cast<DWORD>(t >> 32) };
    SetFileTime(f, nullptr, nullptr, &ft); CloseHandle(f);
}
static std::set<std::wstring> g_running;
static bool g_update = false;
static int g_binEmptied = 0;
static CleanEnv TestEnv() {
    CleanEnv e = LiveCleanEnv();
    e.guard = {};
    e.guard.neverUnder = { P(L"care\\Documents") };
    e.guard.windows = P(L"care\\Windows");
    e.guard.windowsAllowed = { P(L"care\\Windows\\Temp") };
    e.customRoots = {};
    e.running = [](const std::wstring& exe) { return g_running.count(exe) > 0; };
    e.updateActive = [] { return g_update; };
    e.binQuery = [](uint64_t& bytes, uint64_t& items) { bytes = 1000; items = 2; };
    e.binEmpty = [] { ++g_binEmptied; return true; };
    return e;
}
static CleanCategory Cat(const wchar_t* id, CleanClass cls, const std::wstring& rel, int age = 0) {
    CleanCategory c; c.id = id; c.title = id; c.cls = cls; c.roots = { P(rel) }; c.minAgeDays = age;
    return c;
}
static void CleanerTests() {
    const CleanGuard sys = SystemCleanGuard();
    auto refused = [&](const std::wstring& p) { return !CleanRootProblem(p, sys).empty(); };
    Check(refused(WinDir()) && refused(SysDir()) && refused(WinDir() + L"\\Prefetch") && refused(L"C:\\") &&
          refused(KnownFolder(FOLDERID_Profile)) && refused(KnownFolder(FOLDERID_LocalAppData)) && refused(KnownFolder(FOLDERID_Documents)) &&
          refused(KnownFolder(FOLDERID_Downloads) + L"\\sub") && refused(KnownFolder(FOLDERID_ProgramFiles) + L"\\x"), "the real protected folders are refused");
    Check(!refused(WinDir() + L"\\Temp") && !refused(KnownFolder(FOLDERID_LocalAppData) + L"\\Temp") && !refused(KnownFolder(FOLDERID_LocalAppData) + L"\\D3DSCache"), "the intended cache folders are allowed");
    bool allOk = true; size_t safeCount = 0;
    for (const auto& c : DefaultCleanCategories()) {
        for (const auto& root : c.roots) allOk = allOk && !refused(FullPath(root));
        safeCount += c.cls == CleanClass::Safe;
        if (c.id == L"recycle" || c.id == L"shader" || c.id == L"wucache" || c.id == L"dumps") allOk = allOk && c.cls == CleanClass::Review;
    }
    Check(allOk && safeCount >= 4, "every built-in category passes the guard; shader, update, dump and bin items need approval");

    Put(L"care\\temp\\old.tmp", "0123456789"); Put(L"care\\temp\\deep\\er\\old2.tmp", "01234"); Put(L"care\\temp\\new.tmp", "new");
    Put(L"care\\temp\\keep\\mine.tmp", "excluded"); Put(L"care\\temp\\busy.tmp", "busy"); Put(L"care\\temp\\changes.tmp", "before");
    for (const wchar_t* f : { L"care\\temp\\old.tmp", L"care\\temp\\deep\\er\\old2.tmp", L"care\\temp\\keep\\mine.tmp", L"care\\temp\\busy.tmp", L"care\\temp\\changes.tmp" }) Age(f, 5);
    SetFileAttributesW(P(L"care\\temp\\old.tmp").c_str(), FILE_ATTRIBUTE_READONLY);
    Put(L"care\\cache\\a.bin", "cache"); Put(L"care\\shader\\s.bin", "shader"); Put(L"care\\Documents\\thesis.docx", "precious");
    Put(L"care\\Windows\\Temp\\w.tmp", "w"); Put(L"care\\Windows\\System32\\k.dll", "kernel");
    std::vector<CleanCategory> cats{ Cat(L"temp", CleanClass::Safe, L"care\\temp", 1), Cat(L"browser", CleanClass::Safe, L"care\\cache"),
                                     Cat(L"shader", CleanClass::Review, L"care\\shader"), Cat(L"bad", CleanClass::Safe, L"care\\Documents"),
                                     Cat(L"system", CleanClass::Safe, L"care\\Windows\\System32"), Cat(L"wintemp", CleanClass::Safe, L"care\\Windows\\Temp") };
    cats[1].blockers = { L"browser.exe" }; cats[5].blockedByUpdate = true;
    { CleanCategory bin; bin.id = L"recycle"; bin.title = L"bin"; bin.kind = CleanKind::RecycleBin; bin.cls = CleanClass::Safe; cats.push_back(bin); }
    const CleanEnv env = TestEnv();
    const std::set<std::wstring> exclude{ Lower(P(L"care\\temp\\keep")) };
    g_running = { L"browser.exe" }; g_update = true;
    CleanScan s = SmartScan(cats, exclude, env);
    const CleanResultCategory* t = s.Find(L"temp");
    Check(t && t->count == 4 && t->tooNew == 1 && t->excluded == 1 && t->bytes == 25, "scan: age rule, excluded folder, size");
    Check(s.Find(L"browser")->blocked.find(L"browser.exe") != std::wstring::npos && !s.Find(L"wintemp")->blocked.empty(), "a running program and Windows Update block their categories");
    Check(s.Find(L"bad")->files.empty() && s.Find(L"bad")->refusedRoots.size() == 1 && s.Find(L"system")->files.empty() && s.Find(L"system")->refusedRoots.size() == 1,
          "protected folders are not even listed, whatever a category says");
    Check(s.Find(L"recycle")->category.cls == CleanClass::Review && s.Find(L"recycle")->bytes == 1000, "the Recycle Bin is always REVIEW");
    Check(s.Bytes(CleanClass::Safe) == 25 && Has(L"care\\temp\\old.tmp"), "potential space counts only what can be cleaned now; the scan removes nothing");

    HANDLE busy = CreateFileW(P(L"care\\temp\\busy.tmp").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    Put(L"care\\temp\\changes.tmp", "after the scan");
    Put(L"care\\temp\\later.tmp", "appeared after the scan");
    CleanReportOut r = SmartClean(s, { L"temp", L"browser", L"shader", L"recycle", L"bad", L"system" }, {}, env);
    CloseHandle(busy);
    const CleanDoneCategory& d = r.categories[0];
    Check(d.deleted == 2 && d.bytes == 15 && d.inUse == 1 && d.changed == 1, "clean: read-only removed; in-use and changed files stay");
    Check(!Has(L"care\\temp\\old.tmp") && !Has(L"care\\temp\\deep") && Has(L"care\\temp") && Has(L"care\\temp\\new.tmp") && Has(L"care\\temp\\later.tmp") &&
          Has(L"care\\temp\\keep\\mine.tmp") && Has(L"care\\temp\\busy.tmp"), "only scanned files go; emptied sub-folders go, the root stays");
    Check(Has(L"care\\shader\\s.bin") && Has(L"care\\cache\\a.bin") && g_binEmptied == 0 && Has(L"care\\Documents\\thesis.docx") && Has(L"care\\Windows\\System32\\k.dll"),
          "unapproved REVIEW, blocked and protected items are untouched");
    r = SmartClean(s, { L"shader", L"recycle" }, { L"shader", L"recycle" }, env);
    Check(!Has(L"care\\shader\\s.bin") && g_binEmptied == 1 && r.bytes == 1006, "approved REVIEW items are cleaned");
    g_running.clear(); g_update = false;
    s = SmartScan(cats, exclude, env);
    g_running = { L"browser.exe" };
    r = SmartClean(s, { L"browser" }, {}, env);
    Check(Has(L"care\\cache\\a.bin") && !r.categories[0].skippedWhy.empty(), "a browser opened after the scan stops the cleaning");
    g_running.clear();

    // The attack an elevated cleaner must survive: a folder is swapped for a junction between the scan and the delete.
    Put(L"care\\swap\\sub\\victim.txt", "same size"); Put(L"care\\Documents\\victim.txt", "same size");
    Age(L"care\\swap\\sub\\victim.txt", 5);
    const CleanScan sw = SmartScan({ Cat(L"swap", CleanClass::Safe, L"care\\swap") }, {}, env);
    {
        HANDLE a = CreateFileW(P(L"care\\Documents\\victim.txt").c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        FILETIME ft{ static_cast<DWORD>(sw.categories[0].files[0].mtime), static_cast<DWORD>(sw.categories[0].files[0].mtime >> 32) };
        SetFileTime(a, nullptr, nullptr, &ft); CloseHandle(a);
    }
    DeleteFileW(P(L"care\\swap\\sub\\victim.txt").c_str()); RemoveDirectoryW(P(L"care\\swap\\sub").c_str());
    Check(MakeJunction(P(L"care\\swap\\sub"), P(L"care\\Documents")), "test junction");
    r = SmartClean(sw, { L"swap" }, {}, env);
    Check(Has(L"care\\Documents\\victim.txt") && r.deleted == 0 && r.categories[0].failed == 1, "a swapped-in junction cannot redirect a delete");
    Check(MakeJunction(P(L"care\\rootlink"), P(L"care\\Documents")), "second test junction");
    const CleanScan linked = SmartScan({ Cat(L"linked", CleanClass::Safe, L"care\\rootlink") }, {}, env);
    Check(linked.categories[0].files.empty() && linked.categories[0].refusedRoots.size() == 1, "a category folder that is a link is refused");

    Put(L"care\\mine\\a.log", "log"); Put(L"care\\mine\\b.txt", "text"); Age(L"care\\mine\\a.log", 3); Age(L"care\\mine\\b.txt", 3);
    CleanCategory rule = Cat(L"rule", CleanClass::Safe, L"care\\mine"); rule.custom = true;
    Check(!CustomRuleProblem(rule, {}).empty(), "a custom rule must narrow what it removes");
    rule.patterns = { L"*.*" }; Check(!CustomRuleProblem(rule, {}).empty(), "a catch-all pattern is refused");
    rule.patterns = { L"*.log" };
    const CleanScan cs = SmartScan({ rule }, {}, env);
    Check(cs.categories[0].category.cls == CleanClass::Review && cs.categories[0].count == 1, "a custom rule is REVIEW even if it says Safe");
    ProtectedRoots no; no.trees = { P(L"care\\mine") };
    Check(!CustomRuleProblem(rule, no).empty(), "a custom rule cannot point at a protected folder");
    CleanCategory docs = rule; docs.roots = { P(L"care\\Documents") };
    Check(CustomRuleProblem(rule, {}, &env.guard).empty() && !CustomRuleProblem(docs, {}, &env.guard).empty(), "a rule for a user folder is refused when it is written");

    std::atomic<bool> stop{ true };
    const CleanScan cut = SmartScan(cats, {}, env, &stop);
    Check(cut.cancelled && SmartClean(cut, { L"temp" }, {}, env).deleted == 0, "a cancelled scan cleans nothing");
    Put(L"care\\many\\1", "1"); Put(L"care\\many\\2", "2");
    const CleanScan many = SmartScan({ Cat(L"many", CleanClass::Safe, L"care\\many") }, {}, env);
    r = SmartClean(many, { L"many" }, {}, env, &stop);
    Check(r.cancelled && r.deleted == 0 && Has(L"care\\many\\1"), "cleanup cancellation");

    const std::wstring history = P(L"care\\history.txt");
    CleanSnapshot before; before.time = 5; before.afterCleaning = true; before.bytes[L"temp"] = 100ull << 20;
    Check(SaveSnapshot(history, before) && LoadSnapshots(history).size() == 1 && LoadSnapshots(history)[0].bytes.at(L"temp") == (100ull << 20), "snapshot history");
    CleanScan grown; CleanResultCategory g; g.category = Cat(L"temp", CleanClass::Safe, L"care\\temp"); g.bytes = 2ull << 30; grown.categories.push_back(g);
    const auto ins = CleanInsights(LoadSnapshots(history), grown, 100, 5);
    Check(ins.size() == 3 && ins[0].categoryId == L"temp" && ins[0].text.find(L"since the last cleaning") != std::wstring::npos, "growth, reclaimable space and a full drive are reported");
    grown.categories[0].bytes = 120ull << 20;
    Check(CleanInsights(LoadSnapshots(history), grown, 100, 50).empty(), "no advice without a measured reason");
}

static void AutoCareTests() {
    AutoCareConfig c;
    AutoCareConditions x; x.now = 1000 * 24 * kHourTicks;
    Check(!c.enabled && c.mode == CareMode::Manual && AutoCareGate(c, x).decision == CareDecision::Disabled, "off by default");
    c.enabled = true; c.schedule = CareSchedule::Daily;
    Check(AutoCareGate(c, x).decision == CareDecision::Run, "never run: due");
    x.lastRun = x.now - 2 * kHourTicks;
    Check(AutoCareGate(c, x).decision == CareDecision::NotDue, "run two hours ago: not due");
    x.lastRun = x.now - 90 * 24 * kHourTicks;
    Check(AutoCareGate(c, x).decision == CareDecision::Run, "a missed run is still due");
    x.lastRun = x.now + 500 * kHourTicks;
    Check(AutoCareGate(c, x).decision == CareDecision::Run, "a clock set back does not block it");
    x.lastRun = x.now - 3 * 24 * kHourTicks; c.schedule = CareSchedule::Weekly;
    Check(AutoCareGate(c, x).decision == CareDecision::NotDue, "weekly interval");
    c.schedule = CareSchedule::EveryNDays; c.everyDays = 3;
    Check(AutoCareGate(c, x).decision == CareDecision::Run, "custom interval");
    auto postponed = [&](const std::function<void(AutoCareConditions&)>& set) { AutoCareConditions y = x; set(y); return AutoCareGate(c, y).decision == CareDecision::Postpone; };
    Check(postponed([](auto& y) { y.cpuPercent = 90; }) && postponed([](auto& y) { y.updateActive = true; }) &&
          postponed([](auto& y) { y.busyScreen = true; }) && postponed([](auto& y) { y.onBattery = true; }), "postponed for CPU, updates, full screen and battery");
    c.onlyOnPower = false;
    Check(postponed([](auto& y) { y.onBattery = true; y.batteryPercent = 20; }) && !postponed([](auto& y) { y.onBattery = true; y.batteryPercent = 80; }), "low battery");
    c.paused = true;
    Check(AutoCareGate(c, x).decision == CareDecision::Disabled, "pause");
    AutoCareConditions now = x; now.runNow = true; now.busyScreen = true;
    Check(AutoCareGate(c, now).decision == CareDecision::Run, "Run now works while paused");
    now.updateActive = true;
    Check(AutoCareGate(c, now).decision == CareDecision::Postpone, "Run now still waits for Windows Update");
    c.paused = false;

    Put(L"care\\auto\\safe\\f", "safe file"); Put(L"care\\auto\\review\\r", "review file"); Put(L"care\\auto\\other\\o", "not enabled");
    const std::vector<CleanCategory> cats{ Cat(L"safe", CleanClass::Safe, L"care\\auto\\safe"), Cat(L"review", CleanClass::Review, L"care\\auto\\review"), Cat(L"other", CleanClass::Safe, L"care\\auto\\other") };
    const CleanEnv env = TestEnv();
    const std::wstring log = P(L"care\\auto\\log.txt");
    c.categories = { L"safe", L"review" };
    c.mode = CareMode::Manual;
    AutoCareRun run = RunAutoCare(c, x, cats, {}, env, log, 100, 50);
    Check(run.ran && run.action.clean.empty() && Has(L"care\\auto\\safe\\f"), "manual mode only reports");
    c.mode = CareMode::Smart;
    run = RunAutoCare(c, x, cats, {}, env, log, 100, 50);
    Check(run.ran && run.action.clean.empty() && Has(L"care\\auto\\safe\\f"), "smart mode waits until cleaning is worth it");
    const CleanScan scan = SmartScan(cats, {}, env);
    Check(AutoCareChoose(c, scan, 100, 5).clean == std::set<std::wstring>{ L"safe" }, "smart mode cleans when the drive is nearly full");
    c.mode = CareMode::Silent;
    run = RunAutoCare(c, x, cats, {}, env, log, 100, 50);
    Check(run.ran && !Has(L"care\\auto\\safe\\f") && Has(L"care\\auto\\review\\r") && Has(L"care\\auto\\other\\o"), "silent mode cleans only enabled SAFE items, never REVIEW");
    AutoCareConditions busyCpu = x; busyCpu.cpuPercent = 99;
    run = RunAutoCare(c, busyCpu, cats, {}, env, log, 100, 50);
    const std::string text = Get(L"care\\auto\\log.txt");
    Check(!run.ran && text.find("postponed") != std::string::npos && text.find("AutoCare") != std::string::npos && text.find("1 removed") != std::string::npos, "every action is recorded");

    const std::vector<uint8_t> me = CurrentUserSid();
    LPWSTR sidText = nullptr; ConvertSidToStringSidW(const_cast<uint8_t*>(me.data()), &sidText);
    const std::wstring sid = sidText; LocalFree(sidText);
    // Windows itself checks each definition; nothing is registered.
    ITaskService* service = nullptr;
    VARIANT empty; VariantInit(&empty);
    if (SUCCEEDED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService, reinterpret_cast<void**>(&service))) &&
        SUCCEEDED(service->Connect(empty, empty, empty, empty))) {
        bool valid = true;
        for (CareSchedule s : { CareSchedule::Daily, CareSchedule::Weekly, CareSchedule::Monthly, CareSchedule::EveryNDays, CareSchedule::WhenIdle, CareSchedule::AtStartup }) {
            c.schedule = s;
            ITaskDefinition* def = nullptr;
            BSTR xml = SysAllocString(AutoCareTaskXml(c, L"C:\\Program Files\\Ankh & <Core>\\AnkhCore.exe", sid).c_str());
            const bool ok = SUCCEEDED(service->NewTask(0, &def)) && SUCCEEDED(def->put_XmlText(xml));
            if (!ok) std::printf("FAIL  task definition for schedule %d\n", static_cast<int>(s));
            valid = valid && ok;
            SysFreeString(xml);
            if (def) def->Release();
        }
        Check(valid, "Windows accepts the task definition for every schedule");
    } else Check(false, "Task Scheduler could not be reached");
    if (service) service->Release();
    const std::wstring xml = AutoCareTaskXml(c, L"x.exe", sid);
    Check(xml.find(L"<StartWhenAvailable>true") != std::wstring::npos && xml.find(L"IgnoreNew") != std::wstring::npos && xml.find(L"--autocare") != std::wstring::npos, "missed runs, single instance");
    const int cpu = SampleCpuPercent(200);
    Check(cpu >= 0 && cpu <= 100, "processor load can be read");
}
