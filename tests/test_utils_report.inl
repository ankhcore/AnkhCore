// Intelligence report tests: the score rules, saved reports, comparison, ignore list and export.

static DsFinding Fnd(const wchar_t* id, DsArea area, DsSeverity sev, bool confirmed, const wchar_t* check, const wchar_t* repair = L"") {
    DsFinding f; f.id = id; f.area = area; f.severity = sev; f.confirmed = confirmed; f.title = id; f.evidence = L"e"; f.advice = L"a"; f.check = check; f.repair = repair;
    return f;
}
static DsReport CleanScanOfEverything() {
    DsReport r;
    int i = 0;
    for (DsArea a : kHealthAreas) r.checks.push_back({ L"c" + std::to_wstring(i++), L"check", a, true, L"" });
    return r;
}
static void ReportTests() {
    DsReport scan = CleanScanOfEverything();
    HealthReport r = BuildHealthReport(scan, {}, NowFileTime());
    bool allHealthy = true; for (const auto& s : r.sections) allHealthy &= s.state == SectionState::Healthy;
    Check(r.score == 100 && r.headline == L"No problems found" && r.breakdown.empty() && r.sections.size() == 7 && allHealthy, "a healthy system");

    scan.findings = { Fnd(L"a", DsArea::Storage, DsSeverity::Critical, true, L"c1"), Fnd(L"b", DsArea::Security, DsSeverity::Warning, true, L"c5"),
                      Fnd(L"c", DsArea::Performance, DsSeverity::Warning, false, L"c6"), Fnd(L"d", DsArea::Drivers, DsSeverity::Notice, true, L"c2") };
    r = BuildHealthReport(scan, {}, NowFileTime());
    Check(r.score == 100 - 25 - 5 - 2 && r.critical == 1 && r.warnings == 2 && r.notices == 1 && r.breakdown.size() == 3, "the score is exactly the listed deductions");
    Check(r.headline == L"Needs immediate attention" && r.Findings()[0].id == L"a", "the headline follows the worst finding");
    Check(r.Section(DsArea::Drivers)->state == SectionState::Notice && r.Section(DsArea::Integrity)->state == SectionState::Healthy, "section states");
    DsReport many = CleanScanOfEverything();
    for (int i = 0; i < 20; ++i) many.findings.push_back(Fnd((L"s" + std::to_wstring(i)).c_str(), DsArea::Services, DsSeverity::Warning, true, L"c3"));
    r = BuildHealthReport(many, {}, 1);
    Check(r.score == 85 && r.breakdown.size() == 1 && r.breakdown[0].find(L"add up to 100") != std::wstring::npos, "one section is limited, and the report says so");

    const HealthReport quiet = BuildHealthReport(scan, { L"a", L"b" }, 1);
    Check(quiet.score == 98 && quiet.ignored.size() == 2 && quiet.headline == L"Needs attention", "ignored findings do not count, and stay listed as ignored");
    const std::wstring ignoreFile = P(L"report\\ignored.txt");
    Check(SaveIgnoredFindings(ignoreFile, { L"x\ty", L"service.failed.a|b" }) && LoadIgnoredFindings(ignoreFile) == std::set<std::wstring>{ L"x\ty", L"service.failed.a|b" }, "ignore list round trip");

    DsReport part = CleanScanOfEverything();
    part.checks.push_back({ L"dism", L"DISM", DsArea::Integrity, false, L"Administrator rights are needed." });
    part.checks[3].ran = false;
    r = BuildHealthReport(part, {}, 1);
    Check(r.score == 100 && r.Section(DsArea::Integrity)->state == SectionState::PartlyChecked && r.Section(DsArea::Services)->state == SectionState::NotChecked &&
          r.scoreNote.find(L"6 of 8") != std::wstring::npos, "what was not checked is never shown as healthy");
    for (size_t i = 0; i < 5; ++i) part.checks[i].ran = false;
    r = BuildHealthReport(part, {}, 1);
    Check(r.score == -1 && r.headline == L"Not enough was checked", "no score on too little evidence");
    DsReport cut = CleanScanOfEverything(); cut.cancelled = true;
    Check(BuildHealthReport(cut, {}, 1).score == -1, "no score for a cancelled scan");
    Check(BuildHealthReport(DsReport{}, {}, 1).score == -1, "no score without checks");

    // History and comparison.
    DsReport before = CleanScanOfEverything();
    before.findings = { Fnd(L"gone", DsArea::Storage, DsSeverity::Warning, true, L"c1"), Fnd(L"stays", DsArea::Storage, DsSeverity::Warning, true, L"c1"),
                        Fnd(L"grows", DsArea::Services, DsSeverity::Notice, true, L"c3"), Fnd(L"unseen", DsArea::Drivers, DsSeverity::Warning, true, L"c2") };
    before.findings[1].evidence = L"line one\nline\ttwo \\ back <b>&\"'";
    before.findings[1].title = L"\x0645\x0634\x0643\x0644\x0629";
    DsReport now = CleanScanOfEverything();
    now.checks[2].ran = false;
    now.findings = { before.findings[1], Fnd(L"grows", DsArea::Services, DsSeverity::Warning, true, L"c3"), Fnd(L"new", DsArea::Security, DsSeverity::Warning, true, L"c5") };
    const HealthChanges ch = CompareScans(before, now);
    Check(ch.fresh.size() == 1 && ch.worse.size() == 1 && ch.unchanged == 1 && ch.resolved.size() == 1 && ch.resolved[0].id == L"gone", "changes between scans");
    Check(ch.notRechecked.size() == 1 && ch.notRechecked[0].id == L"unseen", "a finding is not 'resolved' when its check did not run");

    const std::wstring dir = P(L"report\\history");
    const std::wstring first = SaveScan(dir, before, 1000, 3);
    const SavedScan back = LoadScan(first);
    Check(back.valid && back.time == 1000 && back.registryLeftovers == 3 && back.scan.checks.size() == 7 && back.scan.findings.size() == 4 &&
          back.scan.findings[1].evidence == before.findings[1].evidence && back.scan.findings[1].title == before.findings[1].title && back.scan.findings[3].check == L"c2", "saved scans come back exactly");
    SaveScan(dir, now, 2000, -1);
    auto list = ListSavedScans(dir);
    Check(list.size() == 2 && list[0].time == 2000 && list[1].time == 1000, "previous reports, newest first");
    for (int i = 0; i < 4; ++i) SaveScan(dir, now, 3000 + i, -1, 3);
    Check(ListDir(dir, false, L"health-*.ankhscan").size() == 3, "old reports are trimmed");
    const std::string whole = SerializeScan(before, 5, 0);
    Check(!ParseScan(whole.substr(0, whole.size() / 2)).valid && !ParseScan("junk").valid, "a damaged report is not used");

    // Export.
    now.checks[2].whyNot = L"<script>alert(1)</script>";
    now.findings[0].title = L"<img src=x onerror=alert(1)>";
    now.findings.push_back(Fnd(L"fix", DsArea::Integrity, DsSeverity::Warning, true, L"c0", L"sfc.scannow"));
    const HealthReport full = BuildHealthReport(now, {}, NowFileTime(), 2);
    const std::string html = ExportHealthHtml(full, &ch), text = ExportHealthText(full, &ch);
    Check(html.find("<script") == std::string::npos && html.find("<img") == std::string::npos && html.find("&lt;img src=x") != std::string::npos && html.find("&lt;script&gt;") != std::string::npos,
          "text from the system cannot become page code");
    Check(html.find("http://") == std::string::npos && html.find("https://") == std::string::npos && html.find("default-src 'none'") != std::string::npos, "the exported page loads nothing from outside");
    Check(html.find("Recommended repairs") != std::string::npos && html.find("Repair protected Windows files") != std::string::npos && html.find("Registry status") != std::string::npos &&
          html.find("NOT CHECKED") != std::string::npos, "all report sections");
    Check(text.find("score ") != std::string::npos && text.find("Not checked: check") != std::string::npos && text.find("Since the previous scan: 1 new") != std::string::npos, "text export");
}

// `--report <folder>`: a real report of this computer (read-only), written as HTML into that folder.
static int ReportThisComputer(const wchar_t* folder) {
    g_root = FullPath(folder);
    const DsReport scan = RunDeepScan(LiveProbes(DsOptions{}));
    const RegScanReport reg = ScanRegistry(LiveRegEnv());
    const HealthReport r = BuildHealthReport(scan, {}, NowFileTime(), static_cast<int>(reg.findings.size()));
    std::printf("%ls | score %d | %ls\n", r.headline.c_str(), r.score, r.scoreNote.c_str());
    for (const auto& b : r.breakdown) std::printf("  %ls\n", b.c_str());
    for (const auto& s : r.sections) std::printf("  %-18ls %ls (%zu)\n", SectionStateName(s.state), DsAreaName(s.area), s.findings.size());
    printf("critical %zu, warnings %zu, notices %zu, registry leftovers %d\n", r.critical, r.warnings, r.notices, r.registryLeftovers);
    for (const auto& id : PlanRepairs(r.Findings())) printf("  suggested repair: %ls\n", id.c_str());
    const std::string html = ExportHealthHtml(r);
    MakeDirs(g_root, nullptr);
    return WriteAll(JoinPath(g_root, L"sample-health-report.html"), reinterpret_cast<const uint8_t*>(html.data()), html.size()) ? 0 : 1;
}
