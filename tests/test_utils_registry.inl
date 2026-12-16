// Registry Care tests. Real registry calls, only under HKCU\Software\AnkhCore-UtilTests\<pid>, with their own change journal.

static std::wstring RT() { return L"Software\\AnkhCore-UtilTests\\" + std::to_wstring(GetCurrentProcessId()); }
static void RSet(const std::wstring& key, const std::wstring& name, DWORD type, const void* data, size_t size) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, (RT() + L"\\" + key).c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExW(k, name.c_str(), 0, type, static_cast<const BYTE*>(data), static_cast<DWORD>(size));
    RegCloseKey(k);
}
static void RStr(const std::wstring& key, const std::wstring& name, const std::wstring& v, DWORD type = REG_SZ) { RSet(key, name, type, v.c_str(), (v.size() + 1) * 2); }
static void RNum(const std::wstring& key, const std::wstring& name, DWORD v) { RSet(key, name, REG_DWORD, &v, 4); }
static bool RKey(const std::wstring& key) {
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, (RT() + L"\\" + key).c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    RegCloseKey(k);
    return true;
}
static RegValue RVal(const std::wstring& key, const std::wstring& name) { return RegGet(HKEY_CURRENT_USER, RT() + L"\\" + key, name); }
static void RApp(const std::wstring& id, const std::wstring& command, const std::wstring& location = L"", const std::wstring& icon = L"") {
    RStr(L"Uninstall\\" + id, L"DisplayName", id);
    RStr(L"Uninstall\\" + id, L"UninstallString", command);
    if (!location.empty()) RStr(L"Uninstall\\" + id, L"InstallLocation", location);
    if (!icon.empty()) RStr(L"Uninstall\\" + id, L"DisplayIcon", icon);
}
static const RegFinding* RFind(const RegScanReport& r, const wchar_t* name) {
    for (const auto& f : r.findings) if (f.name == name) return &f;
    return nullptr;
}
static RegEnv TestRegEnv() {
    RegEnv e = LiveRegEnv();
    e.windowsDir = P(L"regfs\\Windows");
    e.locations = { { RegIssueKind::Uninstall, HKEY_CURRENT_USER, RT() + L"\\Uninstall", KEY_WOW64_64KEY },
                    { RegIssueKind::Startup, HKEY_CURRENT_USER, RT() + L"\\Run", KEY_WOW64_64KEY },
                    { RegIssueKind::AppPath, HKEY_CURRENT_USER, RT() + L"\\AppPaths", KEY_WOW64_64KEY } };
    return e;
}
static void RegistryTests() {
    Check(ExtractExePath(L"\"C:\\A B\\u.exe\" /S") == L"C:\\A B\\u.exe" && ExtractExePath(L"C:\\Program Files\\App\\unins000.exe /SILENT") == L"C:\\Program Files\\App\\unins000.exe" &&
          ExtractExePath(L"C:\\a\\x.exe.config\\y.exe,0") == L"C:\\a\\x.exe.config\\y.exe" && ExtractExePath(L"something --flag").empty() && ExtractExePath(L"\"unfinished").empty(), "command line parsing");
    Check(IsHostProgram(L"C:\\Windows\\System32\\RunDll32.exe") && !IsHostProgram(L"C:\\x\\app.exe"), "host programs are recognised");
    wchar_t freeLetter = 0;
    for (wchar_t c = L'Z'; c > L'D' && !freeLetter; --c) if (GetDriveTypeW((std::wstring(1, c) + L":\\").c_str()) == DRIVE_NO_ROOT_DIR) freeLetter = c;
    Check(CheckTarget(L"\\\\server\\share\\a.exe") == TargetState::Unverifiable && CheckTarget(L"a.exe") == TargetState::Unverifiable &&
          CheckTarget(L"%NOPE%\\a.exe") == TargetState::Unverifiable && (!freeLetter || CheckTarget(std::wstring(1, freeLetter) + L":\\App\\a.exe") == TargetState::Unverifiable) &&
          CheckTarget(P(L"regfs\\none\\a.exe")) == TargetState::Missing, "network, relative and absent-drive paths are never called missing");

    RegDeleteTreeW(HKEY_CURRENT_USER, RT().c_str());
    JournalPathOverride() = P(L"reg\\journal.txt");
    MakeDirs(P(L"reg"), nullptr);
    Put(L"regfs\\alive\\app.exe", "x"); Put(L"regfs\\leftfiles\\data.bin", "x"); Put(L"regfs\\Windows\\keep.txt", "x");
    MakeDirs(P(L"regfs\\emptydir"), nullptr);
    const std::wstring gone = P(L"regfs\\gone");
    RApp(L"GoneApp", L"\"" + gone + L"\\unins.exe\" /S", gone, gone + L"\\app.exe,0");
    RApp(L"OnlyUninstaller", gone + L"\\unins.exe");
    RApp(L"HealthyApp", P(L"regfs\\alive\\app.exe"));
    RApp(L"FilesRemain", gone + L"\\unins.exe", P(L"regfs\\leftfiles"));
    RApp(L"IconRemains", gone + L"\\unins.exe", L"", P(L"regfs\\alive\\app.exe"));
    RApp(L"MsiApp", L"MsiExec.exe /X{0000-1111}");
    RApp(L"InstallerManaged", gone + L"\\unins.exe"); RNum(L"Uninstall\\InstallerManaged", L"WindowsInstaller", 1);
    RApp(L"Component", gone + L"\\unins.exe"); RNum(L"Uninstall\\Component", L"SystemComponent", 1);
    RApp(L"ViaHost", L"rundll32.exe " + gone + L"\\x.dll,Uninstall");
    RApp(L"OnNetwork", L"\\\\server\\share\\unins.exe");
    RApp(L"InWindows", P(L"regfs\\Windows\\missing.exe"));
    RStr(L"Run", L"GoneStart", L"\"" + gone + L"\\updater.exe\" /background");
    RStr(L"Run", L"UpdatingStart", P(L"regfs\\alive\\renamed.exe"));
    RStr(L"Run", L"GoodStart", P(L"regfs\\alive\\app.exe") + L" -tray");
    RStr(L"Run", L"ScriptStart", L"cmd.exe /c " + gone + L"\\run.bat");
    RStr(L"AppPaths\\gone.exe", L"", gone + L"\\gone.exe");
    RStr(L"AppPaths\\alive.exe", L"", P(L"regfs\\alive\\app.exe"));

    const RegEnv env = TestRegEnv();
    RegScanReport s = ScanRegistry(env);
    Check(s.findings.size() == 5 && RFind(s, L"GoneApp") && RFind(s, L"OnlyUninstaller") && RFind(s, L"GoneStart") && RFind(s, L"UpdatingStart") && RFind(s, L"gone.exe"),
          "only provably gone programs are reported");
    Check(RFind(s, L"GoneApp") && RFind(s, L"GoneApp")->highConfidence && !RFind(s, L"OnlyUninstaller")->highConfidence, "a missing uninstaller alone is not high confidence");
    Check(RFind(s, L"GoneStart")->highConfidence && !RFind(s, L"UpdatingStart")->highConfidence && RFind(s, L"gone.exe")->highConfidence, "startup and path confidence");
    Check(s.installerManaged == 2 && s.unverifiable == 3 && !RFind(s, L"GoneApp")->reason.empty() && !RFind(s, L"GoneApp")->currentValue.empty(), "skipped entries are counted; findings explain themselves");
    Check(RKey(L"Uninstall\\GoneApp") && RVal(L"Run", L"GoneStart").exists, "the scan changes nothing");

    // Every value type, sub-keys, a name with a line break, and a key with its own permission list.
    const wchar_t multi[] = L"one\0two\0"; const uint8_t bin[] = { 0, 1, 2, 255 }; const uint64_t q = 0x1122334455667788ull;
    RSet(L"Uninstall\\GoneApp", L"Multi", REG_MULTI_SZ, multi, sizeof(multi));
    RSet(L"Uninstall\\GoneApp", L"Binary", REG_BINARY, bin, sizeof(bin));
    RSet(L"Uninstall\\GoneApp", L"Quad", REG_QWORD, &q, 8);
    RStr(L"Uninstall\\GoneApp", L"odd\tname\n", L"%TEMP%\\x", REG_EXPAND_SZ);
    RStr(L"Uninstall\\GoneApp", L"", L"default value");
    RStr(L"Uninstall\\GoneApp\\Sub\\Deeper", L"inner", L"v");
    {
        std::vector<uint8_t> me = CurrentUserSid(); LPWSTR t = nullptr; ConvertSidToStringSidW(me.data(), &t);
        PSECURITY_DESCRIPTOR sd = nullptr;
        ConvertStringSecurityDescriptorToSecurityDescriptorW((std::wstring(L"D:P(A;CI;KA;;;") + t + L")(A;CI;KR;;;WD)").c_str(), SDDL_REVISION_1, &sd, nullptr);
        HKEY k = nullptr; RegOpenKeyExW(HKEY_CURRENT_USER, (RT() + L"\\Uninstall\\GoneApp").c_str(), 0, WRITE_DAC, &k);
        RegSetKeySecurity(k, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, sd);
        RegCloseKey(k); LocalFree(sd); LocalFree(t);
    }
    std::vector<RegKeyData> original; std::wstring why;
    Check(CaptureKey(HKEY_CURRENT_USER, RT() + L"\\Uninstall\\GoneApp", KEY_WOW64_64KEY, original, why) && original.size() == 3, "the whole key is captured");
    s = ScanRegistry(env);
    std::vector<RegFinding> pick{ *RFind(s, L"GoneApp"), *RFind(s, L"GoneStart"), *RFind(s, L"gone.exe") };
    const std::wstring backups = P(L"reg\\backups");
    Check(!CleanRegistry(pick, false, backups, env).error.empty() && RKey(L"Uninstall\\GoneApp"), "nothing happens without a confirmation");
    RegFinding outside = pick[0]; outside.keyPath = RT() + L"\\Elsewhere\\X";
    RStr(L"Elsewhere\\X", L"keep", L"1");
    RegFinding tooBroad = pick[0]; tooBroad.keyPath = RT() + L"\\Uninstall";
    RegFinding deeper = pick[0]; deeper.keyPath = pick[0].keyPath + L"\\Sub";
    const RegCleanResult denied = CleanRegistry({ outside, tooBroad, deeper }, true, backups, env);
    Check(!denied.error.empty() && denied.skipped.size() == 3 && RKey(L"Elsewhere\\X") && RKey(L"Uninstall\\GoneApp\\Sub"), "protected locations: only direct entries of listed keys can change");
    RegFinding sys; sys.kind = RegIssueKind::Uninstall; sys.root = HKEY_LOCAL_MACHINE; sys.keyPath = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip";
    Check(!RegChangeAllowed(LiveRegEnv(), sys.kind, sys.root, sys.view, sys.keyPath, false) &&
          !RegChangeAllowed(LiveRegEnv(), RegIssueKind::Startup, HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, L"SYSTEM\\Setup", true), "system areas of the real registry cannot be targeted");

    const RegCleanResult c = CleanRegistry(pick, true, backups, env);
    Check(c.error.empty() && c.removed == 3 && c.skipped.empty() && !RKey(L"Uninstall\\GoneApp") && !RVal(L"Run", L"GoneStart").exists && !RKey(L"AppPaths\\gone.exe"), "selected entries are removed");
    Check(RKey(L"Uninstall\\HealthyApp") && RVal(L"Run", L"GoodStart").exists && RKey(L"Uninstall\\OnlyUninstaller"), "everything else stays");
    const RegBackup b = ReadRegBackup(c.backupPath);
    Check(b.valid && b.id == c.backupId && b.entries.size() == 3 && b.entries[0].keys == original && ListRegBackups(backups).size() == 1, "the backup verifies and is listed with its id");
    const auto journal = JournalLoad();
    Check(journal.size() == 3 && journal[0].group == L"Registry Care" && journal[0].kind == kRegCareJournalKind && journal[1].op == journal[0].id, "recorded in AnkhCore's change journal as one operation");

    // Selective restore, then the rest through the normal Undo.
    const RegRestoreResult one = RestoreRegBackup(c.backupPath, { 1 }, env);
    Check(one.error.empty() && one.restored == 1 && RVal(L"Run", L"GoneStart").exists && !RKey(L"Uninstall\\GoneApp"), "selective restore");
    RegisterRegistryCareUndo(env);
    const UndoCount u = JournalUndoEx([](const JEntry& e) { return e.kind == kRegCareJournalKind; });
    std::vector<RegKeyData> after;
    CaptureKey(HKEY_CURRENT_USER, RT() + L"\\Uninstall\\GoneApp", KEY_WOW64_64KEY, after, why);
    Check(u.picked == 3 && u.undone == 3 && RKey(L"AppPaths\\gone.exe"), "full rollback through the normal Undo");
    bool sameValues = after.size() == original.size();
    for (size_t i = 0; sameValues && i < after.size(); ++i) sameValues = after[i].rel == original[i].rel && after[i].values == original[i].values;
    Check(sameValues, "every value type and sub-key comes back exactly");
    Check(!after.empty() && after[0].sddl.find(L"D:P") != std::wstring::npos && after[0].sddl.find(L";;;WD)") != std::wstring::npos, "the key's own permissions come back");
    const RegRestoreResult twice = RestoreRegBackup(c.backupPath, {}, env);
    Check(twice.alreadyThere == 3 && twice.failed.empty(), "restoring again changes nothing");
    RStr(L"Run", L"GoneStart", L"a different program now");
    const RegRestoreResult clash = RestoreRegBackup(c.backupPath, { 1 }, env);
    Check(clash.failed.size() == 1 && RegStr(HKEY_CURRENT_USER, RT() + L"\\Run", L"GoneStart") == L"a different program now", "restore never overwrites a newer value");

    // A damaged backup is refused.
    std::vector<uint8_t> raw; ReadAll(c.backupPath, raw);
    raw[raw.size() / 2] = raw[raw.size() / 2] == 'a' ? 'b' : 'a';
    const std::wstring bad = P(L"reg\\backups\\registry-damaged.regbackup");
    WriteAll(bad, raw.data(), raw.size());
    Check(!ReadRegBackup(bad).valid && !RestoreRegBackup(bad, {}, env).error.empty(), "a damaged backup is detected and not used");
    raw.resize(raw.size() / 2); WriteAll(bad, raw.data(), raw.size());
    Check(!ReadRegBackup(bad).valid, "a cut-off backup is detected");

    // Changes between the scan and the removal.
    RStr(L"Run", L"GoneStart", gone + L"\\updater.exe");
    s = ScanRegistry(env);
    RegFinding start = *RFind(s, L"GoneStart"), only = *RFind(s, L"OnlyUninstaller");
    RStr(L"Run", L"GoneStart", gone + L"\\other.exe");
    Put(L"regfs\\gone\\unins.exe", "installed again");
    const RegCleanResult late = CleanRegistry({ start, only }, true, backups, env);
    Check(late.removed == 0 && late.skipped.size() == 2 && RKey(L"Uninstall\\OnlyUninstaller") && RVal(L"Run", L"GoneStart").exists, "a changed or reinstalled entry is not removed");
    DeleteFileW(P(L"regfs\\gone\\unins.exe").c_str());
    const RegCleanResult noBackup = CleanRegistry({ only }, true, P(L"regfs\\alive\\app.exe") + L"\\sub", env);
    Check(!noBackup.error.empty() && RKey(L"Uninstall\\OnlyUninstaller"), "no backup, no removal");

    // A registry link planted inside an entry must not be followed.
    std::vector<uint8_t> me = CurrentUserSid(); LPWSTR sidText = nullptr; ConvertSidToStringSidW(me.data(), &sidText);
    const std::wstring target = std::wstring(L"\\Registry\\User\\") + sidText + L"\\" + RT() + L"\\Elsewhere";
    LocalFree(sidText);
    HKEY link = nullptr;
    const bool made = RegCreateKeyExW(HKEY_CURRENT_USER, (RT() + L"\\Uninstall\\OnlyUninstaller\\Link").c_str(), 0, nullptr, REG_OPTION_CREATE_LINK, KEY_ALL_ACCESS | KEY_CREATE_LINK, nullptr, &link, nullptr) == ERROR_SUCCESS &&
                      RegSetValueExW(link, L"SymbolicLinkValue", 0, REG_LINK, reinterpret_cast<const BYTE*>(target.data()), static_cast<DWORD>(target.size() * 2)) == ERROR_SUCCESS;
    Check(made, "test registry link");
    if (made) {
        s = ScanRegistry(env);
        const RegFinding* f = RFind(s, L"OnlyUninstaller");
        const RegCleanResult linked = CleanRegistry({ f ? *f : only }, true, backups, env);
        Check(linked.removed == 0 && RKey(L"Uninstall\\OnlyUninstaller") && RegStr(HKEY_CURRENT_USER, RT() + L"\\Elsewhere\\X", L"keep") == L"1", "a key holding a registry link is left alone");
        using NtDeleteKeyFn = LONG(WINAPI*)(HANDLE);
        if (auto del = reinterpret_cast<NtDeleteKeyFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtDeleteKey"))) del(link);
    }
    if (link) RegCloseKey(link);
    std::atomic<bool> stop{ true };
    Check(ScanRegistry(env, &stop).cancelled, "registry scan cancel");

    RegDeleteTreeW(HKEY_CURRENT_USER, RT().c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER, RT().c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\AnkhCore-UtilTests");   // only succeeds when empty
    UndoHandlers().erase(kRegCareJournalKind);
    JournalPathOverride().clear();
}
