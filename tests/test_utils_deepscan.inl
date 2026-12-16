// DeepScan tests: the judging rules with healthy, broken and unreadable systems. The live run is `--deepscan`.

static size_t Count(const DsFindings& f, DsSeverity s) { size_t n = 0; for (const auto& x : f) n += x.severity == s; return n; }
static bool HasId(const DsFindings& f, const wchar_t* part) { for (const auto& x : f) if (x.id.find(part) != std::wstring::npos) return true; return false; }
static DsEvent Ev(const wchar_t* provider, DWORD id, std::vector<std::wstring> values = {}) {
    DsEvent e; e.provider = provider; e.id = id; e.time = L"2026-11-20T10:00:00Z"; e.values = std::move(values);
    return e;
}
static void DeepScanTests() {
    // Integrity: only what the tool really said.
    Check(ParseDism(0, L"No component store corruption detected.\r\nThe operation completed successfully.") == DsToolVerdict::Healthy &&
          ParseDism(0, L"The component store is repairable.") == DsToolVerdict::Repairable && ParseDism(0, L"The component store cannot be repaired.") == DsToolVerdict::Unrepairable &&
          ParseDism(0, L"The restore operation completed successfully.") == DsToolVerdict::Repaired && ParseDism(740, L"Error: 740") == DsToolVerdict::NeedsAdmin &&
          ParseDism(0x800f081f, L"Error: 0x800f081f") == DsToolVerdict::Unknown && ParseDism(1, L"No component store corruption detected.") == DsToolVerdict::Unknown, "DISM results");
    Check(ParseSfc(L"Windows Resource Protection did not find any integrity violations.") == DsToolVerdict::Healthy &&
          ParseSfc(L"Windows Resource Protection found integrity violations.") == DsToolVerdict::Corrupt &&
          ParseSfc(L"Windows Resource Protection found corrupt files but was unable to fix some of them.") == DsToolVerdict::Unrepairable &&
          ParseSfc(L"Windows Resource Protection found corrupt files and successfully repaired them.") == DsToolVerdict::Repaired &&
          ParseSfc(L"There is a system repair pending which requires reboot") == DsToolVerdict::PendingRestart &&
          ParseSfc(L"You must be an administrator running a console session") == DsToolVerdict::NeedsAdmin && ParseSfc(L"نتيجة بلغة أخرى") == DsToolVerdict::Unknown, "SFC results");
    const std::wstring wide = L"Windows Resource Protection did not find any integrity violations.";
    Check(ParseSfc(DecodeToolOutput(std::string(reinterpret_cast<const char*>(wide.data()), wide.size() * 2))) == DsToolVerdict::Healthy && DecodeToolOutput("plain") == L"plain", "tool output encodings");
    DsFindings f; std::wstring why;
    Check(JudgeIntegrity(L"dism.check", DsToolVerdict::Healthy, f, why) && f.empty(), "a healthy system gives no finding");
    Check(!JudgeIntegrity(L"sfc", DsToolVerdict::Unknown, f, why) && !why.empty() && f.empty() && !JudgeIntegrity(L"sfc", DsToolVerdict::NeedsAdmin, f, why), "an unclear result is 'not checked', never healthy or broken");
    JudgeIntegrity(L"dism.scan", DsToolVerdict::Repairable, f, why); JudgeIntegrity(L"sfc", DsToolVerdict::Unrepairable, f, why);
    Check(f.size() == 2 && f[0].repair == L"dism.restorehealth" && f[1].severity == DsSeverity::Critical, "detected corruption maps to a repair or a warning");

    // Services.
    const std::wstring win = L"C:\\Windows";
    Check(ResolveServiceBinary(L"\\SystemRoot\\System32\\drv.exe -k", win) == L"C:\\Windows\\System32\\drv.exe" && ResolveServiceBinary(L"system32\\x.exe", win) == L"C:\\Windows\\system32\\x.exe" &&
          ResolveServiceBinary(L"\"D:\\Apps\\My App\\svc.exe\" /run", win) == L"D:\\Apps\\My App\\svc.exe" && ResolveServiceBinary(L"\\??\\C:\\a\\b.exe", win) == L"C:\\a\\b.exe" &&
          ResolveServiceBinary(L"nonsense", win).empty(), "service paths");
    auto svc = [](const wchar_t* name) { DsService s; s.name = name; s.autoStart = true; s.running = true; s.binaryState = TargetState::Present; return s; };
    DsService stopped = svc(L"StoppedCleanly"); stopped.running = false;
    DsService never = svc(L"NeverStarted"); never.running = false; never.exitCode = 1077;
    DsService trigger = svc(L"Trigger"); trigger.running = false; trigger.exitCode = 5; trigger.triggerStart = true;
    DsService manual = svc(L"Manual"); manual.autoStart = false; manual.running = false; manual.exitCode = 5;
    DsService user = svc(L"PerUser"); user.running = false; user.perUser = true; user.exitCode = 5;
    Check(JudgeServices({ svc(L"Fine"), stopped, never, trigger, manual, user }).empty(), "stopped on purpose is not a failure");
    DsService failed = svc(L"Failed"); failed.running = false; failed.exitCode = ERROR_SERVICE_SPECIFIC_ERROR; failed.serviceExitCode = 7;
    DsService noFile = svc(L"NoFile"); noFile.binaryState = TargetState::Missing; noFile.binary = L"C:\\x\\gone.exe";
    DsService unreadable = svc(L"Unreadable"); unreadable.binaryState = TargetState::Unverifiable;
    DsService dep = svc(L"Dep"); dep.missingDeps = { L"Ghost" };
    DsService off = svc(L"Off"); off.disabled = true; off.autoStart = false; off.running = false; off.binaryState = TargetState::Missing;
    f = JudgeServices({ failed, noFile, unreadable, dep, off });
    Check(f.size() == 3 && HasId(f, L"service.failed.failed") && HasId(f, L"service.binary.nofile") && HasId(f, L"service.dependency.dep"), "failed, missing and broken services");
    Check(f[0].evidence.find(L"service code 7") != std::wstring::npos && f[0].repair == L"service.start:Failed", "evidence and repair");

    // Events.
    const DsEvent parsed = ParseEventXml(L"<Event><System><Provider Name='Service Control Manager' Guid='{x}'/><EventID Qualifiers='49152'>7031</EventID><TimeCreated SystemTime='2026-11-20T10:00:00.1Z'/></System>"
                                         L"<EventData><Data Name='param1'>My &amp; Service</Data><Data Name='empty'/><Data Name='param2'>2</Data></EventData></Event>");
    Check(parsed.provider == L"Service Control Manager" && parsed.id == 7031 && parsed.data.at(L"param1") == L"My & Service" && parsed.values.size() == 2 && parsed.time.substr(0, 10) == L"2026-11-20", "event parsing");
    Check(JudgeSystemEvents({}).empty() && JudgeSystemEvents({ Ev(L"Something Else", 7031, { L"x" }), Ev(L"disk", 99) }).empty(), "a quiet log gives nothing");
    std::vector<DsEvent> log{ parsed, Ev(L"Service Control Manager", 7034, { L"My & Service" }), Ev(L"Service Control Manager", 7000, { L"My & Service" }),
                              Ev(L"Service Control Manager", 7009, { L"30000", L"Slow One" }), Ev(L"Microsoft-Windows-Kernel-Power", 41), Ev(L"Ntfs", 55), Ev(L"disk", 153) };
    f = JudgeSystemEvents(log);
    bool repeated = false, once = false;
    for (const auto& x : f) { if (x.id == L"events.service.my & service") repeated = x.severity == DsSeverity::Warning; if (x.id == L"events.service.slow one") once = x.severity == DsSeverity::Notice; }
    Check(f.size() == 5 && repeated && once && HasId(f, L"boot.unexpected") && Count(f, DsSeverity::Critical) == 1, "repeated failures, crashes and file system damage");
    for (const auto& x : f) if (x.id == L"disk.io") Check(!x.confirmed, "retried disk operations are only 'potential'");
    // Cases the first run on a real computer got wrong.
    DsEvent onF = Ev(L"Ntfs", 55); onF.data = { { L"DriveName", L"F:" } };
    DsEventContext here; here.fixedDrives = { L"c:", L"d:" }; here.serviceNames = { { L"mssql$x", L"SQL Server (X)" } };
    f = JudgeSystemEvents({ onF }, here);
    Check(f.size() == 1 && f[0].severity == DsSeverity::Notice && f[0].title.find(L"F:") != std::wstring::npos && f[0].repair.empty(), "damage on a drive that is not connected is not an alarm");
    DsEvent onC = onF; onC.data[L"DriveName"] = L"C:";
    f = JudgeSystemEvents({ onC }, here);
    Check(f.size() == 1 && f[0].severity == DsSeverity::Critical && f[0].repair == L"chkdsk.scan", "damage on a connected drive is critical");
    f = JudgeSystemEvents({ Ev(L"Service Control Manager", 7024, { L"MSSQL$X" }), Ev(L"Service Control Manager", 7024, { L"SQL Server (X)" }), Ev(L"Service Control Manager", 7000, { L"mssql$x" }) }, here);
    Check(f.size() == 1 && f[0].severity == DsSeverity::Warning && f[0].title.find(L"SQL Server (X)") != std::wstring::npos, "one service under two names is one finding");
    auto upd = [](DWORD id, const wchar_t* title, const wchar_t* time) { DsEvent e = Ev(L"Microsoft-Windows-WindowsUpdateClient", id); e.data = { { L"updateTitle", title } }; e.time = time; return e; };
    f = JudgeSystemEvents({ upd(20, L"Driver 1", L"2026-11-10"), upd(19, L"Driver 1", L"2026-11-12"), upd(19, L"Driver 2", L"2026-11-01"), upd(20, L"Driver 2", L"2026-11-02"),
                            upd(20, L"9MSMLRH6LZF3-Microsoft.WindowsNotepad", L"2026-11-15") });
    bool stillFailing = false, storeNote = false;
    for (const auto& x : f) { stillFailing |= x.id == L"update.failed.driver 2" && x.severity == DsSeverity::Warning; storeNote |= x.id.find(L"notepad") != std::wstring::npos && x.severity == DsSeverity::Notice && x.repair.empty(); }
    Check(f.size() == 2 && stillFailing && storeNote, "an update that installed later is not reported; a Store app is only a note");
    Check(ParseWmiBool(L"-1") == 1 && ParseWmiBool(L"True") == 1 && ParseWmiBool(L"1") == 1 && ParseWmiBool(L"0") == 0 && ParseWmiBool(L"") == -1, "WMI yes/no, as Windows actually returns it");
    {
        DriverEntry unanswered; unanswered.deviceName = L"C"; unanswered.signKnown = false;
        Check(JudgeDriverSignatures({ unanswered }).empty() && !DriverFilterMatches(unanswered, 2), "no answer is not 'unsigned'");
        const std::vector<DriverEntry> real = EnumSignedDrivers();
        size_t signedCount = 0; for (const auto& d : real) signedCount += d.isSigned;
        Check(!real.empty() && signedCount > 0, "this computer's signed drivers are read as signed");
    }

    DsEvent slow = Ev(L"p", 101); slow.data = { { L"FriendlyName", L"Heavy App" }, { L"DegradationTime", L"5200" } };
    DsEvent quick = Ev(L"p", 101); quick.data = { { L"FriendlyName", L"Light App" }, { L"DegradationTime", L"300" } };
    f = JudgeBootDelays({ slow, quick });
    Check(f.size() == 1 && f[0].evidence.find(L"5 s") != std::wstring::npos, "start-up impact comes from Windows' measurement");

    // Storage, drivers, security, performance: healthy and unhealthy.
    Check(JudgeVolumes({ { L"C:\\", 1000, 500, true }, { L"D:\\", 1000, 60, false } }).empty() && JudgeDisks({ { L"0", L"SSD", 0, 40, 3, 0 }, { L"1", L"X", -1, -1, -1, 0 } }).empty() &&
          JudgeDevices({ { L"a", L"Fine", L"", 0 }, { L"b", L"Unplugged", L"", 45 } }).empty(), "healthy storage and devices");
    f = JudgeVolumes({ { L"C:\\", 1000, 30, true }, { L"E:\\", 1000, 10, false } });
    Check(f.size() == 2 && f[0].severity == DsSeverity::Critical && f[1].severity == DsSeverity::Notice, "full drives");
    f = JudgeDisks({ { L"0", L"Bad SSD", 2, 75, 90, 4 } });
    Check(f.size() == 4 && Count(f, DsSeverity::Critical) == 1 && Count(f, DsSeverity::Warning) == 2, "unhealthy drive");
    f = JudgeDevices({ { L"a", L"Off", L"", 22 }, { L"b", L"NoDriver", L"", 28 }, { L"c", L"Broken", L"", 43 } });
    Check(f.size() == 3 && f[0].severity == DsSeverity::Notice && Count(f, DsSeverity::Warning) == 2, "device problems; a disabled device is only a note");
    DriverEntry good; good.deviceName = L"A"; good.isSigned = true; good.version = L"1.0"; good.date = L"2006-06-21";
    DriverEntry unsignedDriver = good; unsignedDriver.deviceName = L"B"; unsignedDriver.isSigned = false;
    f = JudgeDriverSignatures({ good, unsignedDriver, unsignedDriver });
    Check(f.size() == 1 && !f[0].confirmed && f[0].severity == DsSeverity::Notice, "an old driver is not a problem; an unsigned one is a note");
    DsSecurity secure{ 0, 0, 0, 0, 1, false };
    Check(JudgeSecurity(secure).empty() && JudgeSecurity(DsSecurity{}).empty(), "good or unknown security gives no finding");
    DsSecurity weak{ 2, 2, 3, 2, 0, true };
    f = JudgeSecurity(weak);
    Check(f.size() == 6 && Count(f, DsSeverity::Critical) == 1 && Count(f, DsSeverity::Warning) == 2, "security problems");
    DsPerf calm; calm.cpu = 10; calm.memory = 55; calm.commit = 50; calm.totalMemory = 1000; calm.topProcessBytes = 100; calm.uptimeMs = 3600000;
    DsPerf strained; strained.cpu = 97; strained.memory = 95; strained.commit = 93; strained.totalMemory = 1000; strained.topProcessBytes = 600; strained.topProcess = L"x.exe";
    f = JudgePerformance(strained);
    bool allPotential = true; for (const auto& x : f) allPotential = allPotential && !x.confirmed;
    Check(JudgePerformance(calm).empty() && f.size() == 4 && allPotential, "one measurement is only ever 'potential'");

    // The runner: failures and cancellation never read as healthy.
    std::vector<DsProbe> probes{
        { L"ok", L"ok", DsArea::Storage, [](DsFindings& out, std::wstring&, const std::atomic<bool>*) { DsAdd(out, L"n", DsArea::Storage, DsSeverity::Notice, true, L"n", L"e", L"a"); DsAdd(out, L"c", DsArea::Storage, DsSeverity::Critical, true, L"c", L"e", L"a"); return true; } },
        { L"denied", L"denied", DsArea::Startup, [](DsFindings& out, std::wstring& w, const std::atomic<bool>*) { DsAdd(out, L"half", DsArea::Startup, DsSeverity::Warning, true, L"h", L"e", L"a"); w = L"Access denied."; return false; } },
        { L"throws", L"throws", DsArea::Drivers, [](DsFindings&, std::wstring&, const std::atomic<bool>*) -> bool { throw std::runtime_error("x"); } } };
    DsReport rep = RunDeepScan(probes);
    Check(rep.checks.size() == 3 && rep.NotChecked() == 2 && rep.findings.size() == 2 && rep.findings[0].severity == DsSeverity::Critical, "diagnostic failures are 'not checked'; the worst finding comes first");
    Check(rep.checks[1].whyNot == L"Access denied." && !rep.checks[2].whyNot.empty(), "the reason is kept");
    std::atomic<bool> stop{ false };
    rep = RunDeepScan(probes, &stop, [&](size_t, size_t, const std::wstring&) { stop = true; });
    Check(rep.cancelled && rep.NotChecked() == 3 && rep.findings.empty(), "cancel: nothing is reported as checked");
}

// `--deepscan`: the real, read-only scan of this computer, printed.
static int DeepScanThisComputer() {
    const DsReport r = RunDeepScan(LiveProbes(DsOptions{}));
    for (const auto& c : r.checks)
        std::printf("%-12s %ls%ls%ls\n", c.ran ? "checked" : "NOT CHECKED", c.title.c_str(), c.ran ? L"" : L" - ", c.ran ? L"" : c.whyNot.c_str());
    std::printf("\n%zu finding(s)\n", r.findings.size());
    for (const auto& f : r.findings)
        std::printf("%-8ls %-9s %ls | %ls\n         %ls\n", DsSeverityName(f.severity), f.confirmed ? "confirmed" : "potential", DsAreaName(f.area), f.title.c_str(), f.evidence.c_str());
    return 0;
}
