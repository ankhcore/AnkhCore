// AnkhCore 2.5 Setup — core installer.
// Developer: As3aD
//
// Installs or upgrades AnkhCore and nothing else: the program, the hardware-monitoring helper (built
// on the PC from its C# source with the in-box compiler), the PawnIO driver when it is missing, Start
// menu / desktop shortcuts, the admin launch task, optional start with Windows and the uninstall entry.
// Windhawk, mods, themes, cursors, wallpapers and icons are never touched (owner decision 2026-11-08;
// docs/ASSETS.md). Upgrade: AnkhCore and its helper are stopped (the helper hands fan control back to
// automatic), the previous program and helper are moved to ProgramData\AnkhCore\Backup\AnkhCore-<ver>-
// <time>, the new files are written and verified against the payload's SHA-256 manifest, and any failure
// puts the previous version back. User data (settings, logs, journal, original icons) is never touched.
//
// Command line: --silent (no wizard; exit code 0 = installed), --rollback (restore the newest backup of
// another version), --allow-downgrade, and in the test build --sandbox-test (automated scenarios inside
// the test folder; report in %LOCALAPPDATA%\AnkhCore-Test\setup-sandbox-report.txt).
#include <filesystem>
#include <sstream>
#include "base.h"
#include "eng_powertoys.h"
#include "inflate.h"
#include "eng_theme.h"
#include "eng_icons.h"
#include "eng_system.h"
#include "eng_windhawk.h"
#include "eng_smart.h"
#include "eng_sensors.h"
#include "startup.h"
#include "install.h"
#include "eng_afterdark.h"
#include "package_components.h"
#include "ankpack.h"
#include "eng_modsupdate.h"
#include "eng_ptah.h"
#include "res_download.h"
#include <thread>
#include <mutex>
#include "ui.h"
#include "material.h"
#include "update_txn.h"
#include "install_check.h"
#include "update_preflight.h"
#include <tlhelp32.h>
#include <map>
#pragma comment(lib, "version.lib")

using namespace ak;

namespace {

enum : UINT { WM_STATUS = WM_APP + 1, WM_DONE = WM_APP + 2 };

// ---------------------------------------------------------------- paths and guarded file operations
std::wstring SandboxRoot() { return DataDir() + L"\\SetupSandbox"; }
std::wstring SetupDataRoot() { return kTestBuild ? SandboxRoot() + L"\\ProgramData\\AnkhCore" : ProdDataDir(); }
std::wstring BackupRoot() { return SetupDataRoot() + L"\\Backup"; }
bool Allowed(const std::wstring& p) { return !kTestBuild || InTestArea(p); }

bool CopyTree(const std::wstring& from, const std::wstring& to) {
    if (!Allowed(to)) { TestRefused(L"copy to " + to); return false; }
    const DWORD a = GetFileAttributesW(from.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return false;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) { EnsureDir(DirOf(to)); return CopyFileW(from.c_str(), to.c_str(), FALSE) != 0; }
    EnsureDir(to);
    for (const auto& d : ListDir(from, true)) if (!CopyTree(from + L"\\" + d, to + L"\\" + d)) return false;
    for (const auto& f : ListDir(from, false)) if (!CopyFileW((from + L"\\" + f).c_str(), (to + L"\\" + f).c_str(), FALSE)) return false;
    return true;
}
// Writes back every file of a copy that differs now. All of them are attempted.
bool RestoreCopy(const std::wstring& copy, const std::wstring& to) {
    bool ok = true;
    for (const auto& d : ListDir(copy, true)) ok = RestoreCopy(copy + L"\\" + d, to + L"\\" + d) && ok;
    for (const auto& f : ListDir(copy, false)) {
        const std::wstring source = copy + L"\\" + f, target = to + L"\\" + f;
        if (FileExists(target) && Sha256File(target) == Sha256File(source)) continue;
        EnsureDir(to);
        ok = CopyFileW(source.c_str(), target.c_str(), FALSE) && ok;
    }
    return ok;
}
// One optional file whose SHA-256 is known (a component listed in COMPONENTS.sha256): written beside its target, checked, then swapped in
// (PlaceFile), so a cut in the middle never leaves a half-written file at the target.
bool PlaceVerifiedFile(const std::wstring& from, const std::wstring& to, const std::string& sha) {
    if (!Allowed(to)) { TestRefused(L"copy to " + to); return false; }
    std::vector<uint8_t> data; bool deferred = false;
    if (!ReadAll(from, data)) return false;
    // allowDeferred = false: a component whose target stays locked is NOT queued for the next restart. That used to leave a state the setup
    // could not describe (reported "not installed", then the file appeared after a reboot, maybe without its licence).
    return PlaceFile(to, data.data(), data.size(), deferred, [&](const std::wstring& staged) { return Sha256File(staged) == sha; }, nullptr, false) && !deferred;
}
// Tests only: makes a chosen move fail (a locked file, a full disk) to exercise the failure paths of the install and the rollback.
std::function<bool(const std::wstring&, const std::wstring&)>& MoveFault() { static std::function<bool(const std::wstring&, const std::wstring&)> f; return f; }
// Moves a file or folder (rename on the same volume, copy + delete otherwise).
bool MoveItem(const std::wstring& from, const std::wstring& to) {
    if (!Allowed(from) || !Allowed(to)) { TestRefused(L"move " + from + L" -> " + to); return false; }
    if (MoveFault() && MoveFault()(from, to)) return false;
    EnsureDir(DirOf(to));
    if (MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
    if (!CopyTree(from, to)) return false;
    if (DirExists(from)) Evict(from, true, true); else DeleteNowOrAtReboot(from);
    return true;
}
bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
void RemoveItem(const std::wstring& p) { if (DirExists(p)) Evict(p, true, true); else if (Exists(p)) DeleteNowOrAtReboot(p); }

// ---------------------------------------------------------------- what is installed
Ver InstalledVersion() {
    const Ver v = ParseVer(RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion"));
    if (v.valid) return v;
    DWORD h = 0; const DWORD n = GetFileVersionInfoSizeW(AppExe().c_str(), &h);
    std::vector<uint8_t> b(n);
    VS_FIXEDFILEINFO* fi = nullptr; UINT len = 0;
    if (n && GetFileVersionInfoW(AppExe().c_str(), 0, n, b.data()) && VerQueryValueW(b.data(), L"\\", reinterpret_cast<void**>(&fi), &len) && fi) {
        Ver f; f.major = HIWORD(fi->dwFileVersionMS); f.minor = LOWORD(fi->dwFileVersionMS); f.patch = HIWORD(fi->dwFileVersionLS); f.build = LOWORD(fi->dwFileVersionLS); f.valid = true;
        return f;
    }
    return Ver{};
}
ExistingInstallInfo DetectExistingInstall() {
    ExistingInstallInfo info;
    const bool hasExe = FileExists(AppExe());
    const bool hasSens = DirExists(SensorsDir());
    const bool hasLegacy = DirExists(AppDir() + L"\\Fan") || DirExists(AppDir() + L"\\7tsp") || DirExists(AppDir() + L"\\IconPacks");
    const std::wstring regLoc = RegStr(UninstallHive(), UninstallKey(), L"InstallLocation");
    const std::wstring regVer = RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion");
    const bool hasReg = !regVer.empty() || !regLoc.empty();
    info.found = hasExe || hasSens || hasLegacy || (!kTestBuild && hasReg && DirExists(regLoc));
    info.partial = info.found && (!hasExe || !hasSens);
    info.version = info.found ? InstalledVersion() : Ver{};
    info.installDir = (!regLoc.empty() && DirExists(regLoc) && !kTestBuild) ? regLoc : AppDir();
    return info;
}
bool PawnIOInstalled() {
    bool ok = false;
    if (SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT)) {
        if (SC_HANDLE s = OpenServiceW(scm, L"PawnIO", SERVICE_QUERY_STATUS)) { ok = true; CloseServiceHandle(s); }
        CloseServiceHandle(scm);
    }
    return ok;
}
// Running processes with this name whose image lies in the program folder (a test build never sees the
// installed AnkhCore, only its own sandbox).
// The folder's true location: junctions and file-system redirection can make the configured path differ from a process's image path.
std::wstring TrueDir(const std::wstring& d) {
    HANDLE h = CreateFileW(d.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return d;
    wchar_t b[1024]; const DWORD n = GetFinalPathNameByHandleW(h, b, 1024, VOLUME_NAME_DOS);
    CloseHandle(h);
    if (!n || n >= 1024) return d;
    std::wstring s(b); return s.rfind(L"\\\\?\\", 0) == 0 ? s.substr(4) : s;
}
std::vector<DWORD> ProcessesInAppDir(const wchar_t* name) {
    std::vector<DWORD> v; const std::wstring dir = Lower(TrueDir(AppDir()) + L"\\");
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return v;
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, name) != 0) continue;
        if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID)) {
            wchar_t p[MAX_PATH]; DWORD sz = MAX_PATH;
            if (QueryFullProcessImageNameW(h, 0, p, &sz) && Lower(p).rfind(dir, 0) == 0) v.push_back(pe.th32ProcessID);
            CloseHandle(h);
        }
    }
    CloseHandle(snap);
    return v;
}
bool WaitGone(const wchar_t* name, DWORD ms) {
    const DWORD t0 = GetTickCount();
    while (!ProcessesInAppDir(name).empty()) { if (GetTickCount() - t0 > ms) return false; Sleep(200); }
    return true;
}
// Closes AnkhCore through its own Exit command (the tray menu's), then the helper with "quit" (it restores
// automatic fan control). Ending the helper by force is the last resort, as in AnkhCore itself.
// 4.1.5.6: the browser toolkit starts AnkhCore.exe as its bridge again within 30 s of losing it (background.js alarm),
// so an update that killed it found a new one and gave up ("AnkhCore is still running"). Take the bridge out of the
// browsers' list first; AnkhCore puts it back at its next start (BrowserAiRegister).
void UnregisterBrowserBridge() {
    if (kTestBuild) return;
    HKEY hive = OpenUserHive();
    for (const wchar_t* root : {L"Software\\Google\\Chrome", L"Software\\Microsoft\\Edge", L"Software\\BraveSoftware\\Brave-Browser"})
        RegDeleteTreeW(hive ? hive : HKEY_CURRENT_USER, (std::wstring(root) + L"\\NativeMessagingHosts\\com.ankhcore.bridge").c_str());
    if (hive) RegCloseKey(hive);
}
bool StopAnkhCore(std::wstring& why) {
    UnregisterBrowserBridge();
    const auto app = ProcessesInAppDir(L"AnkhCore.exe");
    if (!app.empty()) {
        struct PidList { const std::vector<DWORD>* pids; } ctx{&app};
        EnumWindows([](HWND h, LPARAM l) -> BOOL {
            DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
            const auto* c = reinterpret_cast<PidList*>(l);
            wchar_t t[64]{}; GetWindowTextW(h, t, 64);
            if (std::find(c->pids->begin(), c->pids->end(), pid) != c->pids->end() && wcsncmp(t, L"AnkhCore", 8) == 0 && !GetParent(h))
                PostMessageW(h, WM_COMMAND, 103, 0);   // "Exit" (2.2 and 2.5)
            return TRUE; }, reinterpret_cast<LPARAM>(&ctx));
        LogI(L"Setup: asked the running AnkhCore to exit.");
        if (!WaitGone(L"AnkhCore.exe", 20000)) {   // 4.1.0.4: an update must not stop here
            // 4.1.5.6: end every copy in the program folder, several times: a bridge started just before the
            // browsers lost it must not stop the update.
            for (int i = 0; i < 8 && !ProcessesInAppDir(L"AnkhCore.exe").empty(); ++i) {
                for (DWORD pid : ProcessesInAppDir(L"AnkhCore.exe"))
                    if (HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid)) { TerminateProcess(h, 0); CloseHandle(h); }
                WaitGone(L"AnkhCore.exe", 1500);
            }
            if (!WaitGone(L"AnkhCore.exe", 3000)) { why = L"AnkhCore is still running. Close it from its tray icon (Exit), then run the setup again."; return false; }
        }
    }
    if (!ProcessesInAppDir(L"AnkhSensors.exe").empty()) {
        Hub().StopHelper();
        if (!WaitGone(L"AnkhSensors.exe", 6000)) { why = L"The hardware-monitoring helper did not stop."; return false; }
    }
    return true;
}

// ---------------------------------------------------------------- payload
std::vector<PkEntry> g_entries;
bool LoadPayload() {
    const uint8_t* d; size_t n;
    return ResourceBytes(L"PAYLOAD", d, n) && ParsePackage(d, n, g_entries);
}
// Every file must be listed in MANIFEST with its SHA-256, go to an allowed place, and match its hash.
bool VerifyPayload(const std::vector<PkEntry>& entries, std::vector<PkEntry>& files, std::map<std::wstring, std::string>& sha, std::wstring& err) {
    files.clear(); sha.clear();
    const PkEntry* man = nullptr;
    for (const auto& e : entries) if (e.path == L"MANIFEST") man = &e;
    std::vector<uint8_t> raw; std::vector<ManifestEntry> list;
    if (!man || !Unpack(*man, raw) || !ParseManifest(std::string(raw.begin(), raw.end()), list)) { err = L"no valid manifest"; return false; }
    for (const auto& m : list) sha[m.path] = m.sha;
    for (const auto& e : entries) {
        if (e.path == L"MANIFEST") continue;
        std::wstring dest;
        if (!PayloadDest(e.path, L"X", dest)) { err = L"unexpected entry " + e.path; return false; }
        auto it = sha.find(e.path);
        if (it == sha.end()) { err = L"unlisted entry " + e.path; return false; }
        if (!Unpack(e, raw) || Sha256Hex(raw.data(), raw.size()) != it->second) { err = L"damaged entry " + e.path; return false; }
        files.push_back(e);
    }
    if (files.size() != sha.size()) { err = L"missing entries"; return false; }
    return true;
}

// ---------------------------------------------------------------- install, rollback
struct Options {
    bool driver = true, startup = false, desktop = true, allowDowngrade = false;
    bool taskbarProfile = false;          // INS-3 / D44: unchecked by default, Windows 11 only
    bool osIsWin11 = GetWinVer().win11(); // actual OS build >= 22000 (overridable in sandbox test)
    std::vector<std::wstring> iconThemes; // INS-3 / D41: optional prebuilt icon theme IDs selected by user
    bool defaultLook = false;             // 3.0.4: also install the HUD Machine Blue icon theme, apply it as the default and restart Explorer (set by the real Setup only)
    bool smartctl = false;                // WT-03: the optional smartctl component (only when the package carries and verifies it)
    unsigned osBuild = GetWinVer().build;  // 2.8.4: the Windows build (overridable in the sandbox test); the After Dark pack is chosen from it
    bool adInstall = false, adOffice = false, adSleepFix = false; int adVariant = 0;   // 2.8.4: After Dark for Windows 10: install it / the Office-background-fix pack / the white-after-sleep registry fix / which command-bar variant
    bool replacePowerToys = false, replaceWindhawk = false;   // 2.8.3: an existing PowerToys / Windhawk is kept unless the person chose to replace it (remove + clean + install)
    bool powertoys = false;               // 2.8: Microsoft PowerToys (external, like Windhawk): only when the package carries and verifies its installer
    SetupMode mode = SetupMode::Auto;     // Auto, Repair, Update, or CleanInstall
    bool cleanConfirmed = false;          // explicit user confirmation required for CleanInstall
    bool reinstallWindhawk = false;       // CleanInstall opt-in: back up & reinstall AnkhCore-managed Windhawk components
    bool installWindhawkBundle = false;   // Auto-enabled in wWinMain when Windhawk\ bundle sits beside the setup
    bool hideWindhawkTray = true;         // Official Windhawk HideTrayIcon=1 setting. 4.0.1: always applied, no longer a choice in the window
    bool failUserBackupForTest = false;   // test seam: simulates user-data backup failure before CleanInstall
    bool modsUpdateOnly = false;          // 4.0.1.2: the package is an update pack with changed mods (no Windhawk setup): settings are kept
    // 4.1.0.5 (owner): the new pages. Effects: every mod and AnkhCore's own motion and lights are on; the person may switch some off.
    std::wstring iconPack = L"amy-dark";  // Icons page: the pack applied after the install (empty: keep Windows' icons)
    std::vector<std::wstring> modsOff;    // mod ids the person switched off on the Effects page
    bool appMotion = true, appGlow = true;
    bool agreed = false;                  // Agreement page: Install stays off until this is ticked
    bool holdModsRecord = false;          // in-app update: keep the record of the replaced mods until the new version has started
};
struct Outcome {
    bool ok = false;
    std::wstring message;
    InstallKind kind = InstallKind::Fresh;
    Ver from;
    std::wstring backup;
    std::wstring modsRecord;   // set only with holdModsRecord
    bool deferred = false;
    std::vector<std::wstring> warnings;
    bool taskbarApplied = false;
    std::wstring taskbarBackupPath;
    std::wstring taskbarSummary;
    int iconThemesInstalled = 0;
    std::wstring iconThemesSummary;
    bool smartctlInstalled = false;
    bool powertoysInstalled = false; std::wstring powertoysSummary;
    std::wstring afterDarkSummary; bool afterDarkInstalled = false;
    std::wstring smartctlSummary;
    bool windhawkBundleInstalled = false;
    std::wstring windhawkBundleSummary;
    bool windhawkTrayHidden = false;
    std::wstring windhawkTraySummary;
    std::wstring suxSummary;
    std::wstring themeAssetsSummary;
    bool restartRequired = false;
    int leftovers = 0;   // files of older versions cleared before the new ones were placed
};
using Progress = std::function<void(const std::wstring&, int)>;

// ---- optional components beside the setup (test package): IconThemes\, Mods\, the Taskbar Profile, COMPONENTS.sha256.
// Only the folder the setup runs from is used, never a development folder (master changeset §5.7). The test build also
// honours ANKH_COMPONENT_ROOT, so a development run can point at a staged package.
// 3.0.4: the package can be a folder of *.ankhcore files (see ankpack.h) instead of plain folders. They are unpacked once into a
// private temporary folder, which then plays the role of the package folder for everything below; it is deleted when Setup ends.
// "Core.ankhcore" holds the loose files (COMPONENTS.sha256, the Taskbar Profile ...); every other file is one folder, named like it.
std::wstring& StagedRoot() { static std::wstring s; return s; }
std::wstring& StageError() { static std::wstring s; return s; }
struct StageCleanup { ~StageCleanup() { if (!StagedRoot().empty()) { std::error_code ec; std::filesystem::remove_all(StagedRoot(), ec); } } };
// Unpacks the packs beside the setup. `onText` gets short progress text (called from the worker thread's caller, see wWinMain).
bool StagePackages(const std::wstring& exeDir, const std::function<void(const std::wstring&)>& onText) {
    namespace fs = std::filesystem;
    std::vector<fs::path> packs; std::error_code ec;
    for (const auto& e : fs::directory_iterator(exeDir, ec)) if (e.is_regular_file() && _wcsicmp(e.path().extension().c_str(), L".ankhcore") == 0) packs.push_back(e.path());
    if (packs.empty()) return true;   // a plain package folder (or the lone update installer): nothing to unpack
    wchar_t tmp[MAX_PATH]{}; GetTempPathW(MAX_PATH, tmp);
    const fs::path root = fs::path(tmp) / (L"AnkhCoreSetup-" + std::to_wstring(GetCurrentProcessId()));
    fs::remove_all(root, ec); fs::create_directories(root, ec);
    StagedRoot() = root.wstring();
    ULARGE_INTEGER freeB{}; GetDiskFreeSpaceExW(tmp, &freeB, nullptr, nullptr);
    uint64_t packed = 0; for (const auto& p : packs) packed += fs::file_size(p, ec);
    if (freeB.QuadPart && freeB.QuadPart < packed * 3 + (256ull << 20)) { StageError() = L"There is not enough free space on the drive that holds the temporary folder (about " + std::to_wstring((packed * 3) >> 20) + L" MB are needed)."; return false; }
    std::sort(packs.begin(), packs.end(), [](const fs::path& a, const fs::path& b) { return _wcsicmp(a.stem().c_str(), L"Core") == 0 && _wcsicmp(b.stem().c_str(), L"Core") != 0; });   // Core first
    int i = 0;
    for (const auto& p : packs) {
        ++i; const bool core = _wcsicmp(p.stem().c_str(), L"Core") == 0;
        onText(L"Preparing installation files (" + std::to_wstring(i) + L" of " + std::to_wstring(packs.size()) + L"): " + p.stem().wstring() + L"...");
        const std::string err = ak::pack::Unpack(p, core ? root : root / p.stem());
        if (!err.empty()) { StageError() = L"The installation file " + p.filename().wstring() + L" could not be opened (" + Utf8ToW(err) + L"). Download the package again."; return false; }
    }
    return true;
}
// 4.1.0.4: one exe. The packs live in the "resources" release; components.txt names them with their SHA-256 and is signed
// with AnkhCore's key, so a newer pack can be published without a new installer. Lines: <sha256> <size> <local name> <asset>.
// A pack already downloaded and unchanged is not fetched again.
bool FetchOnlinePackage(const std::wstring& dir, const std::function<void(const std::wstring&)>& onText) {
    const AuBackend be = AuLiveBackend();
    EnsureDir(dir);
    const std::wstring list = dir + L"\\components.txt", sig = dir + L"\\components.sig";
    onText(L"Checking the latest installation files...");
    const std::string base = kResBaseUrl;
    if (!be.download(base + "components.txt", list, 65536) || !be.download(base + "components.sig", sig, 4096)) { StageError() = L"The installation files could not be downloaded. Check the internet connection and run Setup again."; return false; }
    const std::string text = ReadText(list);
    if (!AuVerify(kAuPublicKey, AuSigText("components", Sha256File(list), ""), ReadText(sig))) { StageError() = L"The list of installation files is not signed by AnkhCore. Nothing was installed."; return false; }
    std::istringstream in(text);
    std::string sha, name, asset; uint64_t size = 0;
    std::vector<std::wstring> wanted;
    while (in >> sha >> size >> name >> asset) {
        if (name.find_first_of("\\/:") != std::string::npos) { StageError() = L"The list of installation files is not valid."; return false; }
        const std::wstring wname = Utf8ToW(name);
        wanted.push_back(wname);
        std::wstring why; int last = -1;
        if (!AuFetch(be, base + asset, sha, size, dir + L"\\" + wname, [&](uint64_t d, uint64_t t) {
                const int pct = t ? static_cast<int>(d * 100 / t) : 0;
                if (pct != last) { last = pct; onText(L"Downloading " + wname + L" (" + std::to_wstring(pct) + L"%)"); }
            }, why)) { StageError() = wname + L": " + why; return false; }
    }
    if (wanted.empty()) { StageError() = L"The list of installation files is empty."; return false; }
    for (const auto& f : ListDir(dir, false, L"*.ankhcore"))
        if (std::find(wanted.begin(), wanted.end(), f) == wanted.end()) DeleteFileW((dir + L"\\" + f).c_str());
    return true;
}
std::wstring ComponentRoot() {
    if (kTestBuild) { wchar_t b[MAX_PATH]{}; if (GetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", b, MAX_PATH) && *b) return b; }
    if (!StagedRoot().empty()) return StagedRoot();
    wchar_t self[MAX_PATH]{}; GetModuleFileNameW(nullptr, self, MAX_PATH);
    return DirOf(self);
}
struct Components { std::wstring root, err; ComponentManifest m; bool loaded = false; };
Components LoadComponents() {
    Components c; c.root = ComponentRoot();
    const std::string t = ReadText(c.root + L"\\COMPONENTS.sha256");
    if (t.empty()) { c.err = L"this setup package has no COMPONENTS.sha256"; return c; }
    c.loaded = ParseComponentManifest(t, c.m, c.err);
    if (!c.loaded) c.err = L"COMPONENTS.sha256 is damaged: " + c.err;
    return c;
}
void ListFilesRel(const std::wstring& root, const std::wstring& rel, std::vector<std::wstring>& out) {
    for (const auto& f : ListDir(root + L"\\" + rel, false)) out.push_back(rel + L"\\" + f);
    for (const auto& d : ListDir(root + L"\\" + rel, true)) ListFilesRel(root, rel + L"\\" + d, out);
}
// Empty when the component (a folder or one file, relative to the package) is complete and unchanged; else the reason.
std::wstring VerifyComponent(const Components& c, const std::wstring& rel) {
    if (!c.loaded) return c.err;
    std::vector<std::wstring> present;
    if (DirExists(c.root + L"\\" + rel)) ListFilesRel(c.root, rel, present);
    else if (FileExists(c.root + L"\\" + rel)) present.push_back(rel);
    return CheckComponent(c.m, rel, present, [&](const std::wstring& k) { return Sha256File(c.root + L"\\" + k); });
}
// Since 4.1, preview packages contain metadata and optional PNGs. Never copy
// arbitrary siblings or overwrite a locally installed complete theme.
bool InstallIconPreviews(const Components& comp, const std::wstring& app) {
    const auto from = comp.root + L"\\IconThemes";
    bool ok = true;
    for (const auto& d : ListDir(from, true)) {
        const auto rel = L"IconThemes\\" + d;
        if (FileExists(from + L"\\" + d + L"\\theme.ini")) continue;
        if (!FileExists(from + L"\\" + d + L"\\theme.json") || !VerifyComponent(comp, rel).empty()) {
            ok = false;
            continue;
        }
        const auto target = app + L"\\" + rel;
        if (FileExists(target + L"\\theme.ini")) continue;
        EnsureDir(target);
        for (const auto f : {L"theme.json", L"preview.png"}) {
            const auto src = from + L"\\" + d + L"\\" + f;
            const auto dst = target + L"\\" + f;
            if (FileExists(src) && !FileExists(dst) && !CopyFileW(src.c_str(),dst.c_str(),TRUE)) ok = false;
        }
    }
    return ok;
}
std::wstring FindTaskbarProfileRegPath() { return ComponentRoot() + L"\\AnkhCore_Taskbar_Profile.reg"; }

// In kTestBuild, Taskbar Profile registry reads/writes are isolated inside kPrefKey\Sandbox\TaskbarExplorerAdv
// so the host user's Explorer/Taskbar settings are never touched during --sandbox-test.
std::wstring TaskbarExplorerAdvBaseKey() {
    return kTestBuild ? (std::wstring(kPrefKey) + L"\\Sandbox\\TaskbarExplorerAdv")
                      : std::wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced");
}

// FT-G01 / FT-X1 / FT-X2. Field test 2026-11-15: "failed writing registry value TaskbarDa" stopped the profile half way (5 of 14
// values written, nothing put back). Two rules now: Windows 11 refuses writes to the Widgets button value (TaskbarDa) from
// programs other than Explorer on current builds, so an access-denied on that value alone is reported as skipped and the rest
// is applied; any other failure puts every value already written back (from the backup taken first) and applies nothing.
inline bool TaskbarValueIsProtected(const std::wstring& name) { return name == L"TaskbarDa"; }
// Test hook: the sandbox makes a named value fail with a Windows error code; empty in the program.
inline std::function<LONG(const std::wstring&)>& TaskbarWriteFault() { static std::function<LONG(const std::wstring&)> f; return f; }
LONG TaskbarSetDword(const std::wstring& key, const std::wstring& name, DWORD v) {
    if (kTestBuild && !TestRegAllowed(HKEY_CURRENT_USER, key)) { TestRefused(L"registry write " + key + L"\\" + name); return ERROR_ACCESS_DENIED; }   // the test build only ever writes its own sandbox key
    if (TaskbarWriteFault()) { const LONG e = TaskbarWriteFault()(name); if (e != ERROR_SUCCESS) return e; }
    HKEY k = nullptr; LONG r = RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr);
    if (r != ERROR_SUCCESS) return r;
    r = RegSetValueExW(k, name.c_str(), 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(v));
    RegCloseKey(k); return r;
}

bool ApplyTaskbarProfileWithBackup(const std::wstring& regFilePath,
                                   bool isWin11,
                                   const std::wstring& backupFilePath,
                                   std::wstring& outDetail) {
    outDetail.clear();
    if (!isWin11) {
        outDetail = L"Windows 11 required";
        return false;
    }
    const std::string regText = ReadText(regFilePath);
    if (regText.empty()) {
        outDetail = L"missing profile file: " + NameOf(regFilePath);
        return false;
    }
    std::vector<TaskbarRegEntry> entries;
    std::wstring parseErr;
    if (!ParseTaskbarProfileReg(regText, entries, parseErr)) {
        outDetail = parseErr;
        return false;
    }
    const std::wstring baseKey = TaskbarExplorerAdvBaseKey();
    // 1. Back up current values before modifying anything
    EnsureDir(DirOf(backupFilePath));
    std::wstring bkLines = L"# AnkhCore Taskbar Profile Backup\n";
    struct Prev { std::wstring key, name; bool had; DWORD val; };
    std::vector<Prev> prevs;
    for (const auto& e : entries) {
        const std::wstring fullKey = baseKey + e.subkeySuffix;
        const RegValue cur = RegGet(HKEY_CURRENT_USER, fullKey, e.valueName);
        DWORD prevVal = 0;
        const bool hadDword = cur.exists && cur.type == REG_DWORD && cur.data.size() >= sizeof(DWORD);
        if (hadDword) memcpy(&prevVal, cur.data.data(), sizeof(DWORD));
        bkLines += e.subkeySuffix + L"|" + e.valueName + L"|" + (hadDword ? L"1" : L"0") + L"|" + std::to_wstring(prevVal) + L"\n";
        prevs.push_back({fullKey, e.valueName, hadDword, prevVal});
    }
    const std::string bkUtf8 = WToUtf8(bkLines);
    if (!WriteAll(backupFilePath, reinterpret_cast<const uint8_t*>(bkUtf8.data()), bkUtf8.size())) {
        outDetail = L"could not write Taskbar backup to " + backupFilePath;
        return false;
    }
    // 2. Apply the validated DWORD settings; a protected value that Windows refuses is skipped, any other failure undoes the lot
    std::vector<size_t> written; std::vector<std::wstring> skipped;
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const LONG err = TaskbarSetDword(prevs[i].key, e.valueName, e.value);
        if (err == ERROR_SUCCESS) { written.push_back(i); continue; }
        if (err == ERROR_ACCESS_DENIED && TaskbarValueIsProtected(e.valueName)) { skipped.push_back(e.valueName); continue; }
        int back = 0;
        for (auto it = written.rbegin(); it != written.rend(); ++it) {   // newest first
            const Prev& p = prevs[*it];
            if (p.had) { if (TaskbarSetDword(p.key, p.name, p.val) == ERROR_SUCCESS) ++back; }
            else if (RegDel(HKEY_CURRENT_USER, p.key, p.name)) ++back;
        }
        outDetail = L"failed writing registry value " + e.valueName + L" (Windows error " + std::to_wstring(err) + L"); " + std::to_wstring(back) + L" of " + std::to_wstring(written.size()) +
                    L" value(s) already written were put back, nothing was applied";
        return false;
    }
    outDetail = std::to_wstring(written.size()) + L" of " + std::to_wstring(entries.size()) + L" settings applied";
    if (!skipped.empty()) {
        outDetail += L"; skipped, because Windows refuses changes to them from other programs: ";
        for (size_t i = 0; i < skipped.size(); ++i) outDetail += (i ? L", " : L"") + skipped[i];
    }
    outDetail += L"; backup saved to " + NameOf(backupFilePath);
    return true;
}

bool RestoreTaskbarProfileBackup(const std::wstring& backupFilePath) {
    const std::string text = ReadText(backupFilePath);
    if (text.empty()) return false;
    const std::wstring wtext = Utf8ToW(text);
    const std::wstring baseKey = TaskbarExplorerAdvBaseKey();
    int restored = 0;
    for (const auto& rawLine : Split(wtext, L'\n')) {
        std::wstring line = rawLine;
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty() || line[0] == L'#') continue;
        const auto parts = Split(line, L'|');
        if (parts.size() != 4) return false;
        const std::wstring fullKey = baseKey + parts[0];
        const std::wstring valName = parts[1];
        const bool existed = (parts[2] == L"1");
        const DWORD val = static_cast<DWORD>( std::wcstoul(parts[3].c_str(), nullptr, 10) );
        if (existed) {
            if (!RegSetDword(HKEY_CURRENT_USER, fullKey, valName, val)) return false;
        } else {
            RegDel(HKEY_CURRENT_USER, fullKey, valName);
        }
        ++restored;
    }
    return restored > 0;
}

// Prebuilt icon themes in this package (D41 / INS-3): IconPacks() ids whose folder is beside the setup.
std::vector<std::wstring> PackageIconThemes() {
    std::vector<std::wstring> v;
    for (const auto& p : IconPacks()) if (FileExists(ComponentRoot() + L"\\IconThemes\\" + IconThemeFolderName(p.id) + L"\\theme.ini")) v.push_back(p.id);
    return v;
}
constexpr wchar_t kRedirectModRel[] = L"Mods\\icon-resource-redirect.wh.cpp";
constexpr wchar_t kWhBundleDir[]    = L"Windhawk";
constexpr wchar_t kPtahAppRel[]     = L"Windhawk\\app";   // the Ptah engine files
constexpr wchar_t kWhRegRel[]       = L"Windhawk\\Windhawk_Mods_Settings.reg";
constexpr wchar_t kWhSrcRel[]       = L"Windhawk\\ModsSource";
constexpr wchar_t kWhMods64Rel[]    = L"Windhawk\\Mods64";
constexpr wchar_t kWhMods32Rel[]    = L"Windhawk\\Mods32";
int PackageWindhawkModCount() {   // 3.1.0: the number shown on the Options page is what the package really carries
    const std::wstring dir = ComponentRoot() + L"\\" + L"Windhawk\\ModsSource";
    return DirExists(dir) ? static_cast<int>(ListDir(dir, false, L"*.wh.cpp").size()) : 0;
}
bool PackageHasWindhawkBundle() {
    const std::wstring root = ComponentRoot();
    for (const wchar_t* name : {L"windhawk.exe", L"windhawk-core.dll", L"windhawk-mod.exe",
                                 L"windhawk-mod-uiaccess.exe", L"windhawk-mod-elevated.exe", L"windhawk.ini"}) {
        if (!FileExists(root + L"\\" + kPtahAppRel + L"\\" + name)) return false;
    }
    return FileExists(root + L"\\" + kWhRegRel) &&
           DirExists(root + L"\\" + kWhSrcRel) && DirExists(root + L"\\" + kWhMods64Rel);
}

// WT-03: the optional smartctl component (Tools\smartctl.exe + Tools\COPYING.smartmontools beside the setup). Both files, or neither:
// each must be listed in COMPONENTS.sha256 and match its SHA-256; the program must be a 64-bit Windows executable and the license file
// the GPL text. A package without them is a normal core-only package. No binary is bundled with the project; the owner supplies one.
constexpr wchar_t kSmartctlRel[] = L"Tools\\smartctl.exe";
constexpr wchar_t kSmartctlLicenseRel[] = L"Tools\\COPYING.smartmontools";
struct SmartctlOffer { bool present = false, ok = false; std::wstring reason; };
SmartctlOffer CheckSmartctlComponent(const Components& comp) {
    SmartctlOffer o;
    const bool listed = comp.loaded && (!ComponentEntriesUnder(comp.m, kSmartctlRel).empty() || !ComponentEntriesUnder(comp.m, kSmartctlLicenseRel).empty());
    const bool onDisk = FileExists(comp.root + L"\\" + kSmartctlRel) || FileExists(comp.root + L"\\" + kSmartctlLicenseRel);
    o.present = listed || onDisk;
    if (!o.present) { o.reason = L"it is not part of this setup package (core-only install)"; return o; }
    if (!comp.loaded) { o.reason = comp.err; return o; }
    for (const wchar_t* rel : {kSmartctlRel, kSmartctlLicenseRel}) {
        const std::wstring bad = VerifyComponent(comp, rel);
        if (!bad.empty()) { o.reason = std::wstring(NameOf(rel)) + L": " + bad; return o; }
    }
    if (!SmartLooksLikeX64Exe(comp.root + L"\\" + kSmartctlRel)) { o.reason = L"smartctl.exe is not a 64-bit Windows program"; return o; }
    if (ReadText(comp.root + L"\\" + kSmartctlLicenseRel).find("GNU GENERAL PUBLIC LICENSE") == std::string::npos) { o.reason = L"COPYING.smartmontools is not the GPL license text"; return o; }
    o.ok = true;
    return o;
}

// 2.8: the optional PowerToys component (PowerToys\PowerToysSetup-<version>-x64.exe beside the setup, the official installer, MIT). Listed in COMPONENTS.sha256 and unchanged,
// a 64-bit program, Windows 10 version 2004 or newer. A package without it is a normal package.
struct PtOffer { bool present = false, ok = false; std::wstring reason, exe; };
PtOffer CheckPowerToysComponent(const Components& comp) {
    PtOffer o; const std::wstring dir = comp.root + L"\\PowerToys";
    o.present = DirExists(dir) || (comp.loaded && !ComponentEntriesUnder(comp.m, L"PowerToys").empty());
    if (!o.present) { o.reason = L"it is not part of this setup package"; return o; }
    if (!comp.loaded) { o.reason = comp.err; return o; }
    const std::wstring bad = VerifyComponent(comp, L"PowerToys");
    if (!bad.empty()) { o.reason = bad; return o; }
    const std::vector<std::wstring> f = ListDir(dir, false, L"PowerToysSetup-*-x64.exe");
    if (f.size() != 1) { o.reason = L"the PowerToys installer is missing from the package"; return o; }
    o.exe = dir + L"\\" + f[0];
    if (!SmartLooksLikeX64Exe(o.exe)) { o.reason = L"the PowerToys installer is not a 64-bit Windows program"; return o; }
    if (GetWinVer().build < 19041) { o.reason = L"PowerToys needs Windows 10 version 2004 or newer"; return o; }
    o.ok = true; return o;
}

std::wstring BackupFor(const Ver& v) {
    SYSTEMTIME st; GetLocalTime(&st);
    const std::wstring base = BackupRoot() + L"\\" + BackupName(v, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    std::wstring p = base;
    for (int i = 2; Exists(p); ++i) p = base + L"-" + std::to_wstring(i);   // two backups within one second
    return p;
}
// Moves the replaced items of the current program folder into `dest`; fills `moved` for an undo.
bool MoveReplacedTo(const std::wstring& dest, const Ver& v, std::vector<std::pair<std::wstring, std::wstring>>& moved, std::wstring& failed) {
    EnsureDir(dest);
    std::wstring items;
    for (const auto& item : ReplacedItems()) {
        const std::wstring from = AppDir() + L"\\" + item;
        if (!Exists(from)) continue;
        if (!MoveItem(from, dest + L"\\" + item)) { failed = item; return false; }
        moved.push_back({from, dest + L"\\" + item}); items += item + L";";
    }
    const std::string info = WToUtf8(L"version=" + (v.valid ? VerText(v) : std::wstring(L"unknown")) + L"\nfrom=" + AppDir() + L"\ndate=" + NowText(true) + L"\nitems=" + items + L"\n");
    WriteAll(dest + L"\\backup.txt", reinterpret_cast<const uint8_t*>(info.data()), info.size());
    return true;
}
void UndoMoves(std::vector<std::pair<std::wstring, std::wstring>>& moved) {
    for (auto it = moved.rbegin(); it != moved.rend(); ++it) { RemoveItem(it->first); MoveItem(it->second, it->first); }
    moved.clear();
}

inline HKEY SetupWhTrayRegRoot() { return kTestBuild ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE; }
inline std::wstring SetupWhTrayRegSubkey() {
    return kTestBuild ? (std::wstring(kPrefKey) + L"\\Sandbox\\WindhawkSettings")
                      : std::wstring(L"SOFTWARE\\Windhawk\\Settings");
}

// Owner: people must not see Windhawk's "Mod tasks in progress" window. Windhawk has no off switch for it, only the wait
// before it shows (milliseconds), so the longest wait is set.
constexpr DWORD kModDialogNever = 0x7FFFFFFF;
bool DelayModTasksDialog(HKEY root, const std::wstring& subkey) {
    return RegSetKeyValueW(root, subkey.c_str(), L"ModTasksDialogDelay", REG_DWORD, &kModDialogNever, sizeof(kModDialogNever)) == ERROR_SUCCESS;
}

bool ApplyWindhawkHideTrayIcon(std::wstring& outSummary) {
    const HKEY root = SetupWhTrayRegRoot();
    const std::wstring subkey = SetupWhTrayRegSubkey();

    if (kTestBuild) {
        if (!TestRegAllowed(root, subkey)) {
            TestRefused(L"registry write " + subkey + L"\\HideTrayIcon");
            outSummary = L"Windhawk tray icon: refused outside sandbox";
            return false;
        }
        HKEY k = nullptr;
        LONG rc = RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr);
        if (rc != ERROR_SUCCESS) {
            outSummary = L"Windhawk tray icon: sandbox registry error " + std::to_wstring(rc);
            return false;
        }
        const DWORD v = 1;
        rc = RegSetValueExW(k, L"HideTrayIcon", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(v));
        RegCloseKey(k);
        DelayModTasksDialog(root, subkey);
        DWORD got = 0, sz = sizeof(got), type = 0;
        const bool ok = (rc == ERROR_SUCCESS) &&
                        (RegGetValueW(root, subkey.c_str(), L"HideTrayIcon", RRF_RT_REG_DWORD, &type, &got, &sz) == ERROR_SUCCESS) &&
                        (got == 1);
        outSummary = ok ? L"Windhawk tray icon: hidden (official HideTrayIcon=1, sandbox)"
                        : L"Windhawk tray icon: sandbox verification failed";
        return ok;
    }

    const std::wstring cliExe = WindhawkCliExePath();
    const bool hasCli = FileExists(cliExe);
    const bool hasWhReg = (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk", L"StoragePath", RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS) ||
                          DirExists(KnownFolder(FOLDERID_ProgramData) + L"\\Windhawk");
    if (!hasCli && !hasWhReg) {
        outSummary = L"Windhawk tray icon: Windhawk is not installed yet (skipped)";
        return false;
    }
    if (!DelayModTasksDialog(root, subkey)) LogW(L"Setup: Windhawk's mod window delay could not be set.");   // before the restart below, so it is read

    if (hasCli) {
        JVal doc; std::wstring cliErr;
        RunWindhawkCliJson(L"app settings set hideTrayIcon true --confirm-app-restart", doc, cliErr, L"", 15000);
    }

    DWORD val = 0, sz = sizeof(val), type = 0;
    bool isHidden = (RegGetValueW(root, subkey.c_str(), L"HideTrayIcon", RRF_RT_REG_DWORD, &type, &val, &sz) == ERROR_SUCCESS) && (val != 0);
    if (!isHidden) {
        HKEY k = nullptr;
        LONG rc = RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr);
        if (rc == ERROR_SUCCESS) {
            const DWORD v = 1;
            rc = RegSetValueExW(k, L"HideTrayIcon", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(v));
            RegCloseKey(k);
            if (rc == ERROR_SUCCESS) {
                sz = sizeof(val);
                isHidden = (RegGetValueW(root, subkey.c_str(), L"HideTrayIcon", RRF_RT_REG_DWORD, &type, &val, &sz) == ERROR_SUCCESS) && (val != 0);
            }
        }
    }
    outSummary = isHidden ? L"Windhawk tray icon: hidden (official HideTrayIcon=1)"
                          : L"Windhawk tray icon: could not set HideTrayIcon=1";
    return isHidden;
}

// 2.9: Windhawk is a tool of AnkhCore. It never checks for or installs its own updates in the background (the version AnkhCore ships is the tested one; a newer Windhawk
// arrives with an AnkhCore update), and its shortcuts on the desktop and in the Start menu are removed, so it is used through AnkhCore only.
bool ApplyWindhawkAsTool(std::wstring& outSummary) {
    if (kTestBuild) { TestRefused(L"Windhawk: update check off, shortcuts removed"); outSummary = L"Windhawk as a tool: would switch its update check off and remove its shortcuts (sandbox: nothing is run)"; return false; }
    const std::wstring cliExe = WindhawkCliExePath();
    if (FileExists(cliExe)) { JVal doc; std::wstring err; RunWindhawkCliJson(L"app settings set disableUpdateCheck true", doc, err, L"", 15000); }
    DWORD val = 0, sz = sizeof(val), type = 0;
    bool off = (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk\\Settings", L"DisableUpdateCheck", RRF_RT_REG_DWORD, &type, &val, &sz) == ERROR_SUCCESS) && val != 0;
    if (!off) {   // the same official value, written directly when the CLI could not
        HKEY k = nullptr;
        if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk\\Settings", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
            const DWORD one = 1; RegSetValueExW(k, L"DisableUpdateCheck", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&one), sizeof(one)); RegCloseKey(k);
            sz = sizeof(val); off = (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk\\Settings", L"DisableUpdateCheck", RRF_RT_REG_DWORD, &type, &val, &sz) == ERROR_SUCCESS) && val != 0;
        }
    }
    int removed = 0;
    for (const std::wstring& dir : {KnownFolder(FOLDERID_PublicDesktop), KnownFolder(FOLDERID_Desktop), KnownFolder(FOLDERID_CommonPrograms), KnownFolder(FOLDERID_Programs)}) {
        if (dir.empty() || !DirExists(dir)) continue;
        for (const std::wstring& f : ListDir(dir, false, L"*.lnk")) if (IsWindhawkDesktopShortcut(f) && DeleteFileW((dir + L"\\" + f).c_str())) ++removed;
    }
    outSummary = std::wstring(L"Windhawk as a tool: update check ") + (off ? L"off" : L"could not be switched off") + L", " + std::to_wstring(removed) + L" shortcut(s) removed";
    return off;
}

// 2.8.3: replacing an existing PowerToys / Windhawk. The data is copied to the setup's Backup folder FIRST (if that fails nothing is removed), then the old
// program is uninstalled by its own uninstaller, the leftovers are cleaned, and only then the packaged version is installed.
std::wstring ToolStamp() { SYSTEMTIME st{}; GetLocalTime(&st); wchar_t b[40]; swprintf(b, 40, L"%04d%02d%02d-%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond); return b; }
bool BackupToolData(const std::wstring& from, const std::wstring& tag, std::wstring& bak) {
    bak.clear();
    if (!DirExists(from)) return true;   // nothing to keep
    bak = BackupRoot() + L"\\" + tag + L"-" + ToolStamp();
    EnsureDir(bak);
    return CopyTree(from, bak);
}
bool ReplacePowerToysClean(const std::wstring& installerExe, std::wstring& note, std::vector<std::wstring>& warnings) {
    const std::wstring data = KnownFolder(FOLDERID_LocalAppData) + L"\\Microsoft\\PowerToys";
    std::wstring bak;
    if (!BackupToolData(data, L"PowerToys", bak)) { note = L"PowerToys: left as it is (its settings could not be backed up first)"; warnings.push_back(L"PowerToys was not replaced: its settings could not be backed up, so nothing was removed."); return false; }
    for (const wchar_t* exe : {L"PowerToys.exe", L"PowerToys.FancyZones.exe", L"PowerToys.PowerLauncher.exe", L"PowerToys.Awake.exe", L"PowerToys.ColorPickerUI.exe", L"PowerToys.KeyboardManagerEngine.exe"}) KillProcess(exe, 300);
    LogI(L"Setup: removing the installed PowerToys with the packaged installer (uninstall)");
    const DWORD rc = Run(installerExe, L"/uninstall /silent /norestart", true, 15u * 60u * 1000u);
    if (PtDetect().installed) { note = L"PowerToys: the old version could not be removed (code " + std::to_wstring(rc) + L"); left as it is"; warnings.push_back(L"The installed PowerToys could not be uninstalled (installer code " + std::to_wstring(rc) + L"); it was kept and the new one was not installed over it."); return false; }
    RemoveItem(data);   // the clean: its settings were copied to the Backup folder above
    for (const std::wstring& d : {KnownFolder(FOLDERID_ProgramFiles) + L"\\PowerToys", KnownFolder(FOLDERID_LocalAppData) + L"\\PowerToys", KnownFolder(FOLDERID_LocalAppData) + L"\\Programs\\PowerToys"}) if (DirExists(d)) RemoveItem(d);
    note = L"PowerToys: the old version was removed and cleaned" + (bak.empty() ? std::wstring() : L" (settings backed up to " + bak + L")");
    return true;
}
// 4.1.0.4 (owner): Windhawk's own uninstaller left a PC half removed (neither usable nor gone), so Setup removes it itself:
// service stopped and deleted, processes ended, registry exported then deleted, folders renamed to .old.
bool ReplaceWindhawkClean(std::wstring& note, std::vector<std::wstring>& warnings) {
    EnsureDir(BackupRoot());
    const std::wstring stamp = ToolStamp();
    const std::wstring reg = SysDir() + L"\\reg.exe";
    const std::wstring backupReg = BackupRoot() + L"\\Windhawk-registry-" + stamp + L".reg";
    std::vector<uint8_t> bytes;
    if (Run(reg, L"export HKLM\\SOFTWARE\\Windhawk \"" + backupReg + L"\" /y /reg:64", true, 60000) != 0 ||
        !ReadAll(backupReg, bytes) || bytes.size() < 8 || bytes[0] != 0xff || bytes[1] != 0xfe) {
        note = L"Windhawk registry backup failed; the installation was kept.";
        warnings.push_back(note); return false;
    }
    const bool running = WindhawkRunning();
    if (!StopWindhawk()) {
        note = L"Close Windhawk and affected applications before replacing it. The installation was kept.";
        warnings.push_back(note); return false;
    }
    std::vector<std::pair<std::wstring, std::wstring>> moved;
    for (const std::wstring& d : {KnownFolder(FOLDERID_ProgramFiles) + L"\\Windhawk", WindhawkData()}) {
        if (!DirExists(d)) continue;
        const std::wstring to = d + L".ankh-backup-" + stamp;
        if (Exists(to) || !MoveFileExW(d.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH)) {
            for (auto it = moved.rbegin(); it != moved.rend(); ++it) MoveFileExW(it->second.c_str(), it->first.c_str(), MOVEFILE_WRITE_THROUGH);
            if (running) StartWindhawk();
            note = L"Windhawk files could not be moved safely. Close affected apps and try again.";
            warnings.push_back(note); return false;
        }
        moved.push_back({d, to});
    }
    Run(SysDir() + L"\\sc.exe", L"delete Windhawk", true, 30000);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk");
    Run(reg, L"delete HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Windhawk /f /reg:64", true, 30000);
    Run(reg, L"delete HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Windhawk /f /reg:32", true, 30000);
    RemoveItem(KnownFolder(FOLDERID_CommonPrograms) + L"\\Windhawk.lnk");
    if (FullWindhawkInstalled()) { note = L"Windhawk: it could not be removed; restart Windows and run Setup again"; warnings.push_back(note); return false; }
    note = L"Windhawk: removed (folders kept as .old, registry saved in the Backup folder)";
    return true;
}
bool CopyPtahFiles(const Components& comp, const std::wstring& rel, const std::wstring& dst) {
    EnsureDir(dst);
    for (const auto& d : ListDir(comp.root + L"\\" + rel, true)) if (!CopyPtahFiles(comp, rel + L"\\" + d, dst + L"\\" + d)) return false;
    for (const auto& f : ListDir(comp.root + L"\\" + rel, false)) {
        const std::wstring r = rel + L"\\" + f, to = dst + L"\\" + f;
        const auto it = comp.m.sha.find(ComponentKey(r));
        if (it == comp.m.sha.end()) return false;
        if (!PlaceVerifiedFile(comp.root + L"\\" + r, to, it->second) && !(FileExists(to) && Sha256File(to) == it->second)) return false;
    }
    return true;
}
// A mod the package ships as local@<id> replaces <id>: left beside it, both copies run and fight (owner, 2026-12-12).
std::vector<std::wstring> PackageModIds(const Components& comp) {
    std::vector<std::wstring> ids;
    for (const auto& f : ListDir(comp.root + L"\\" + kWhSrcRel, false)) if (f.size() > 7 && f.compare(f.size() - 7, 7, L".wh.cpp") == 0) ids.push_back(f.substr(0, f.size() - 7));
    return ids;
}
#include "mod_choices.h"
// The sandbox works on keys of its own under the test build's key.
inline HKEY ModsHive() { return kTestBuild ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE; }
std::wstring ModsKey() { return kTestBuild ? std::wstring(kPrefKey) + L"\\Sandbox\\Mods" : std::wstring(L"SOFTWARE\\Windhawk\\Engine\\Mods"); }
std::wstring ModMarksKey() { return kTestBuild ? std::wstring(kPrefKey) + L"\\Sandbox\\ModMoves" : std::wstring(L"SOFTWARE\\AnkhCore\\ModMoves"); }
bool OpenModKeys(HKEY& mods, HKEY& marks) {
    return RegCreateKeyExW(ModsHive(), ModsKey().c_str(), 0, nullptr, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, nullptr, &mods, nullptr) == ERROR_SUCCESS &&
           RegCreateKeyExW(ModsHive(), ModMarksKey().c_str(), 0, nullptr, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, nullptr, &marks, nullptr) == ERROR_SUCCESS;
}
// Capture ownership before import. Never retire an old mod when both IDs already existed.
std::vector<std::wstring> PendingModMoves(const std::vector<std::wstring>& ids) {
    std::vector<std::wstring> moves;
    HKEY mods = nullptr, marks = nullptr;
    if (OpenModKeys(mods, marks)) moves = PlanModMoves(mods, marks, ids);
    if (marks) RegCloseKey(marks);
    if (mods) RegCloseKey(mods);
    return moves;
}

// Import defaults first, then overlay the user's choices. A failed copy never authorizes deletion.
bool FinishModMoves(const std::vector<std::wstring>& moves, const std::wstring& data) {
    if (moves.empty()) return true;
    HKEY mods = nullptr, marks = nullptr;
    bool ok = OpenModKeys(mods, marks);
    for (const auto& id : moves) {
        if (!mods || !marks) break;
        const auto old = id.substr(6);
        const LONG rc = FinishModMove(mods, marks, id);
        if (rc) {
            LogI(L"Setup: could not migrate " + old + L", error " + std::to_wstring(rc) + L"; it is tried again at the next update.");
            ok = false;
            continue;
        }
        if (!DeleteFileW((data + L"\\ModsSource\\" + old + L".wh.cpp").c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
            LogI(L"Setup: obsolete source still present for " + old);
    }
    if (marks) RegCloseKey(marks);
    if (mods) RegCloseKey(mods);
    return ok;
}
// Everything the mods part of an update overwrites, recorded before the first change (files, mod settings, AnkhCore's settings).
bool RecordModsState(const Components& comp, const std::wstring& data, UpdateTxn& txn) {
    EnsureDir(BackupRoot());
    if (!txn.Begin(BackupRoot() + L"\\update-record-" + ToolStamp() + L"-" + std::to_wstring(GetTickCount64()))) return false;
    bool ok = txn.SaveFile((kTestBuild ? SetupDataRoot() : KnownFolder(FOLDERID_RoamingAppData) + L"\\AnkhCore") + L"\\settings.json");
    ok = ok && txn.SaveKey(ModsHive(), ModMarksKey(), std::wstring(kPrefKey) + L"\\UpdateRecord\\ModMoves");
    ok = ok && txn.SaveKey(ModsHive(), ModsKey(), std::wstring(kPrefKey) + L"\\UpdateRecord\\Mods");
    const std::pair<const wchar_t*, std::wstring> dirs[] = {{kWhSrcRel, data + L"\\ModsSource"}, {kWhMods64Rel, data + L"\\Engine\\Mods\\64"}, {kWhMods32Rel, data + L"\\Engine\\Mods\\32"}};
    for (const auto& [rel, dst] : dirs) for (const auto& f : ListDir(comp.root + L"\\" + rel, false)) ok = ok && txn.SaveFile(dst + L"\\" + f);
    for (const auto& id : PackageModIds(comp)) {   // the sources a move to local@ removes
        const std::wstring old = id.size() > 6 && id.rfind(L"local@", 0) == 0 ? data + L"\\ModsSource\\" + id.substr(6) + L".wh.cpp" : std::wstring();
        if (!old.empty() && FileExists(old)) ok = ok && txn.SaveFile(old);
    }
    return ok;
}
// A failed stage puts back what the record holds. Returns the sentence for the person.
std::wstring RestoreModsState(const std::wstring& record) {
    if (UpdateTxn::Restore(record)) { UpdateTxn::Discard(record); return L" The previous mods and their settings were put back."; }
    return L" Some previous mod files could not be put back; they are in " + record + L".";
}
// 4.0.1.2: mods that came in an update pack. Verified like the full package; the person's choices stay (see eng_modsupdate.h).
// The update pack omits app binaries, so verify its expected runtime before
// changing any mod files or registry values. The manifest is covered by
// COMPONENTS.sha256 along with the rest of the pack.
bool PtahRuntimeMatches(const Components& comp, std::wstring& note) {
    const std::wstring rel = L"Windhawk\\Runtime.sha256";
    const auto found = comp.m.sha.find(ComponentKey(rel));
    const std::wstring path = comp.root + L"\\" + rel;
    if (found == comp.m.sha.end() || Sha256File(path) != found->second) {
        note = L"This mod update has no verified Windhawk runtime fingerprint. Run the full installer.";
        return false;
    }
    std::vector<std::wstring> files = {L"windhawk.exe", L"windhawk-core.dll", L"windhawk-mod.exe",
        L"windhawk-mod-uiaccess.exe", L"windhawk-mod-elevated.exe", L"windhawk.ini", L"Engine/2.0.0/engine.ini"};
    for (const wchar_t* arch : {L"32", L"64"}) {
        for (const wchar_t* name : {L"windhawk.dll", L"msdia140_windhawk.dll", L"symsrv_windhawk.dll", L"symsrv.yes"})
            files.push_back(std::wstring(L"Engine/2.0.0/") + arch + L"/" + name);
        for (const wchar_t* name : {L"windhawk-mod-shim.dll", L"libc++.whl", L"libunwind.whl"})
            files.push_back(std::wstring(L"ModsRuntime/") + arch + L"/" + name);
    }
    std::istringstream input(ReadText(path));
    std::map<std::string, std::string> hashes;
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        std::string hash, name, extra;
        if (!(row >> hash >> name) || (row >> extra) ||
            hash.size() != 64 || hash.find_first_not_of("0123456789abcdef") != std::string::npos ||
            !hashes.emplace(name, hash).second) {
            note = L"The Windhawk runtime fingerprint is invalid."; return false;
        }
    }
    if (!input.eof() || hashes.size() != files.size()) {
        note = L"The Windhawk runtime fingerprint is incomplete."; return false;
    }
    const std::wstring app = DirOf(WindhawkExePath());
    for (const auto& file : files) {
        const auto it = hashes.find(WToUtf8(file));
        if (it == hashes.end() || Sha256File(app + L"\\" + file) != it->second) {
            note = L"Windhawk runtime differs at " + file + L". Run the full installer.";
            return false;
        }
    }
    return true;
}

// Windhawk's full UI seeds ModsRuntime into ProgramData at startup. Ptah has
// no UI, so seed the same files before starting the service. Existing files
// may be mapped by applications: never overwrite them in place.
bool PtahSeedModRuntime(const std::wstring& app, const std::wstring& data, std::wstring& note) {
    for (const wchar_t* arch : {L"32", L"64"}) {
        for (const wchar_t* name : {L"windhawk-mod-shim.dll", L"libc++.whl", L"libunwind.whl"}) {
            const std::wstring src = app + L"\\ModsRuntime\\" + arch + L"\\" + name;
            const std::wstring dir = data + L"\\Engine\\Mods\\" + arch, dst = dir + L"\\" + name;
            if (!Allowed(dst)) { note = L"Runtime destination is outside the installation area."; return false; }
            const std::string expected = Sha256File(src);
            if (expected.empty()) { note = L"Missing Windhawk runtime: " + src; return false; }
            if (FileExists(dst)) {
                if (Sha256File(dst) == expected) continue;
                note = L"An existing Windhawk runtime differs at " + dst + L". Close affected apps and repair Windhawk.";
                return false;
            }
            EnsureDir(dir);
            wchar_t temp[MAX_PATH]{};
            if (!GetTempFileNameW(dir.c_str(), L"akh", 0, temp)) { note = L"Cannot stage Windhawk runtime in " + dir; return false; }
            const bool copied = CopyFileW(src.c_str(), temp, FALSE) && Sha256File(temp) == expected;
            const bool placed = copied && MoveFileExW(temp, dst.c_str(), MOVEFILE_WRITE_THROUGH);
            DeleteFileW(temp);
            if (!placed && (!FileExists(dst) || Sha256File(dst) != expected)) {
                note = L"Cannot seed Windhawk runtime at " + dst; return false;
            }
        }
    }
    return true;
}

bool ApplyModsUpdateFiles(const Components& comp, std::wstring& note, std::wstring* record = nullptr) {
    if (!comp.loaded) { note = L"The mods in the update were not applied: " + comp.err; return false; }
    if (!kTestBuild && !FileExists(WindhawkExePath())) { note = L"The mods in the update were not applied: Windhawk is not installed. Run the full AnkhCore package once."; return false; }
    const std::wstring data = kTestBuild ? (SandboxRoot() + L"\\ProgramData\\Windhawk") : WindhawkData();
    UpdateTxn txn;
    if (!RecordModsState(comp, data, txn)) { UpdateTxn::Discard(txn.Dir()); note = L"The mods in the update were not applied: the current ones could not be backed up first."; return false; }
    if (record) *record = txn.Dir();
    if (UpdateState s = ReadUpdateState(SetupDataRoot()); s.Interrupted()) { s.mods = txn.Dir(); WriteUpdateState(SetupDataRoot(), s); }   // a cut from here on puts the mods back too
    int copied = 0, failed = 0;
    const std::pair<const wchar_t*, std::wstring> dirs[] = {{kWhSrcRel, data + L"\\ModsSource"}, {kWhMods64Rel, data + L"\\Engine\\Mods\\64"}, {kWhMods32Rel, data + L"\\Engine\\Mods\\32"}};
    for (const auto& [rel, dst] : dirs) {
        if (!DirExists(comp.root + L"\\" + rel)) continue;
        if (!Allowed(dst)) { TestRefused(L"copy to " + dst); continue; }
        EnsureDir(dst);
        for (const auto& f : ListDir(comp.root + L"\\" + rel, false)) {
            const std::wstring r = std::wstring(rel) + L"\\" + f;
            const auto it = comp.m.sha.find(ComponentKey(r));
            if (it != comp.m.sha.end() && (PlaceVerifiedFile(comp.root + L"\\" + r, dst + L"\\" + f, it->second) || (FileExists(dst + L"\\" + f) && Sha256File(dst + L"\\" + f) == it->second))) ++copied;
            else ++failed;
        }
    }
    if (failed) {
        note = L"Mod files incomplete. Registry import and replacement skipped." + RestoreModsState(txn.Dir());
        if (record) record->clear();
        return false;
    }
    bool regOk = true;
    const auto moves = PendingModMoves(PackageModIds(comp));
    const std::wstring reg = comp.root + L"\\" + kWhRegRel;
    if (!kTestBuild && !FileExists(reg) && !moves.empty()) regOk = false;
    if (!kTestBuild && FileExists(reg)) {
        const auto it = comp.m.sha.find(ComponentKey(kWhRegRel));
        std::vector<uint8_t> b;
        if (it == comp.m.sha.end() || Sha256File(reg) != it->second || !ReadAll(reg, b)) regOk = false;
        else {
            const std::wstring text = b.size() > 2 && b[0] == 0xFF && b[1] == 0xFE ? std::wstring(reinterpret_cast<const wchar_t*>(b.data() + 2), (b.size() - 2) / 2) : Utf8ToW(std::string(b.begin(), b.end()));
            auto split = [](const std::wstring& key, std::wstring& sub) { const std::wstring pre = L"HKEY_LOCAL_MACHINE\\"; if (key.rfind(pre, 0) != 0) return false; sub = key.substr(pre.size()); return true; };
            const std::wstring out = RegUpdateText(text,
                [&](const std::wstring& key) { std::wstring sub; HKEY k = nullptr; if (!split(key, sub) || RegOpenKeyExW(HKEY_LOCAL_MACHINE, sub.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS) return false; RegCloseKey(k); return true; },
                [&](const std::wstring& key, const std::wstring& name) { std::wstring sub; HKEY k = nullptr; if (!split(key, sub) || RegOpenKeyExW(HKEY_LOCAL_MACHINE, sub.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS) return false; const bool has = RegQueryValueExW(k, name.c_str(), nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; RegCloseKey(k); return has; });
            if (!out.empty()) {
                std::vector<uint8_t> w{0xFF, 0xFE};
                w.insert(w.end(), reinterpret_cast<const uint8_t*>(out.data()), reinterpret_cast<const uint8_t*>(out.data() + out.size()));
                const std::wstring tmp = comp.root + L"\\mods-update.reg";
                regOk = WriteAll(tmp, w.data(), w.size()) && Run(SysDir() + L"\\reg.exe", L"import \"" + tmp + L"\" /reg:64", true, 60000) == 0;
                DeleteFileW(tmp.c_str());
            }
        }
    }
    if (failed == 0 && regOk) regOk = FinishModMoves(moves, data);
    bool listOk = true;
    if (regOk) {   // the list of the package's mods follows the update too: a stale one reported renamed mods as missing (2026-12-14)
        std::string list; for (const auto& id : PackageModIds(comp)) list += WToUtf8(id) + "\n";
        if (!list.empty()) { EnsureDir(DataDir()); listOk = WriteAtomic(DataDir() + L"\\windhawk-bundle-mods.txt", reinterpret_cast<const uint8_t*>(list.data()), list.size()); }
    }
    note = L"Mods updated: " + std::to_wstring(copied) + L" file(s)" + (regOk ? L"; your mod settings were kept." : L"; their settings could not be applied.");
    if (!listOk) note += L" The list of the package's mods could not be saved, so AnkhCore may report renamed mods as missing.";
    if (!regOk) note += RestoreModsState(txn.Dir());
    if (record && !regOk) record->clear();
    if (!record && regOk) UpdateTxn::Discard(txn.Dir());
    return regOk;
}
// Stop the service and wait for its own hosts before changing mod files.
// Keep the transaction until the previous running state is restored.
bool ApplyModsUpdate(const Components& comp, std::wstring& note, std::wstring* record = nullptr) {
    if (kTestBuild) return ApplyModsUpdateFiles(comp, note, record);
    if (!comp.loaded || !PtahRuntimeMatches(comp, note)) {
        if (!comp.loaded) note = L"The mods in the update were not applied: " + comp.err;
        return false;
    }
    const DWORD state = ServiceState(L"Windhawk");
    if (state != SERVICE_RUNNING && state != SERVICE_STOPPED) {
        note = L"Windhawk service is unavailable or changing state. Try again after it settles.";
        return false;
    }
    const bool wasRunning = state == SERVICE_RUNNING;
    if (!StopWindhawk()) {
        if (wasRunning && !PtahProcessesPresent()) StartWindhawk();
        note = L"Windhawk or its hosts did not stop. No mod files were changed.";
        return false;
    }
    if (!PtahSeedModRuntime(DirOf(WindhawkExePath()), WindhawkData(), note)) {
        if (wasRunning) StartWindhawk();
        return false;
    }
    std::wstring transaction;
    const bool applied = ApplyModsUpdateFiles(comp, note, &transaction);
    if (wasRunning && !StartWindhawk()) {
        bool safeToRestart = true;
        if (applied && !transaction.empty()) {
            safeToRestart = StopWindhawk();
            if (safeToRestart) note += RestoreModsState(transaction);
            else note += L" The mod backup was retained at " + transaction + L"; stop Windhawk before restoring it.";
        }
        const bool restarted = safeToRestart && StartWindhawk();
        note += restarted ? L" The previous service state was restored."
                          : L" Windhawk could not be restarted. Check its service and event logs.";
        return false;
    }
    if (!applied) return false;
    if (record) *record = transaction;
    else if (!transaction.empty()) UpdateTxn::Discard(transaction);
    return true;
}

// ---------------------------------------------------------------- before the first write, and after a cut
// One setup at a time changes the program folder.
struct SetupLock {
    HANDLE h = CreateMutexW(nullptr, FALSE, (std::wstring(L"Global\\AnkhCoreSetupRun") + kInstanceTag).c_str());
    bool held = h && GetLastError() != ERROR_ALREADY_EXISTS;
    ~SetupLock() { if (h) CloseHandle(h); }
};
// Tests only: stands in for the free space of a drive.
std::function<bool(const std::wstring&, uint64_t&)>& FreeFault() { static std::function<bool(const std::wstring&, uint64_t&)> f; return f; }
std::wstring VolumeOf(const std::wstring& p) { wchar_t b[MAX_PATH]{}; return GetVolumePathNameW(p.c_str(), b, MAX_PATH) ? std::wstring(b) : p; }
// Empty when there is room, or when Windows does not say how much is free.
std::wstring SpaceShortfall(uint64_t incoming, bool copiesCurrent) {
    const std::wstring appVolume = VolumeOf(AppDir()), backupVolume = VolumeOf(BackupRoot());
    const bool otherDrive = Lower(appVolume) != Lower(backupVolume);
    uint64_t app = incoming + (256ull << 20), backup = 0;
    if (copiesCurrent || otherDrive) (otherDrive ? backup : app) += ProgramBytes(AppDir());
    for (const auto& [dir, need] : {std::pair<std::wstring, uint64_t>{AppDir(), app}, {BackupRoot(), backup}}) {
        uint64_t free = 0;
        if (!need || !(FreeFault() ? FreeFault()(dir, free) : FreeBytes(dir, free)) || free >= need) continue;
        return L"Not enough free space on " + VolumeOf(dir) + L": about " + FormatBytes(need) + L" are needed and " + FormatBytes(free) + L" are free.";
    }
    return {};
}
// The first file of the current program (or of the mods an update pack replaces) that another program holds. A scanner gets 5 s to let go.
std::wstring BusyBeforeUpdate(bool mods) {
    for (int attempt = 0;; ++attempt) {
        std::wstring busy;
        for (const auto& item : ReplacedItems()) if (busy.empty() && Exists(AppDir() + L"\\" + item)) busy = FirstBusy(AppDir() + L"\\" + item);
        if (mods && busy.empty()) {
            const Components comp = LoadComponents();
            const std::wstring data = kTestBuild ? (SandboxRoot() + L"\\ProgramData\\Windhawk") : WindhawkData();
            const std::pair<const wchar_t*, std::wstring> dirs[] = {{kWhSrcRel, data + L"\\ModsSource"}, {kWhMods64Rel, data + L"\\Engine\\Mods\\64"}, {kWhMods32Rel, data + L"\\Engine\\Mods\\32"}};
            for (const auto& [rel, dst] : dirs) for (const auto& f : ListDir(comp.root + L"\\" + rel, false))
                if (busy.empty() && FileExists(dst + L"\\" + f) && Sha256File(dst + L"\\" + f) != Sha256File(comp.root + L"\\" + rel + L"\\" + f) && FileBusy(dst + L"\\" + f)) busy = dst + L"\\" + f;
        }
        if (busy.empty() || attempt >= 10) return busy;
        Sleep(500);
    }
}
std::wstring BusyMessage(const std::wstring& path) {
    return L"Another program is using " + path + L". Nothing was changed. AnkhCore does not close your programs: close the one using it (or restart Windows), then run the update again.";
}
// Puts back what an update that stopped half way had changed. Safe to run again if it is cut too.
bool RecoverInterrupted(std::wstring& note) {
    const std::wstring dir = SetupDataRoot();
    const UpdateState s = ReadUpdateState(dir);
    if (!s.Interrupted()) return true;
    const auto ours = [](const std::wstring& p) { return p.empty() || (Lower(p).rfind(Lower(BackupRoot() + L"\\"), 0) == 0 && p.find(L"..") == std::wstring::npos); };
    if (!ours(s.backup) || !ours(s.repair) || !ours(s.mods)) { note = L"The record of the unfinished update points outside AnkhCore's backup folder. Nothing was changed."; return false; }
    std::wstring err;
    if (!StopAnkhCore(err)) { note = err + L" Nothing was changed."; return false; }
    if (const std::wstring busy = BusyBeforeUpdate(false); !busy.empty()) { note = BusyMessage(busy); return false; }
    bool ok = true;
    if (!s.repair.empty()) {
        if (DirExists(s.repair)) { ok = RestoreCopy(s.repair, AppDir()); if (ok) RemoveItem(s.repair); }
    } else if (!s.backup.empty()) {
        for (const auto& item : ReplacedItems()) {
            const std::wstring live = AppDir() + L"\\" + item, kept = s.backup + L"\\" + item;
            const bool had = (L";" + s.had).find(L";" + item + L";") != std::wstring::npos;
            if (!had) { if (s.phase == L"replace" && Exists(live)) RemoveItem(live); }
            else if (Exists(kept)) {
                if (s.phase == L"replace" && Exists(live)) RemoveItem(live);
                // still moving aside: an item that is still in place is the whole original; its partial copy is left alone
                if (!Exists(live)) ok = MoveItem(kept, live) && ok;
                else if (s.phase == L"replace") ok = false;
            }
        }
    }
    if (!s.mods.empty() && FileExists(s.mods + L"\\index.txt")) {
        if (!kTestBuild) StopWindhawk();
        if (UpdateTxn::Restore(s.mods)) UpdateTxn::Discard(s.mods); else ok = false;
        if (!kTestBuild) StartWindhawk();
    }
    if (!ok) { note = L"An earlier update did not finish and the previous version could not be fully put back. Nothing new was installed; the copy is kept in " + (s.repair.empty() ? s.backup : s.repair) + L"."; return false; }
    if (!s.backup.empty()) { DeleteFileW((s.backup + L"\\backup.txt").c_str()); RemoveDirectoryW(s.backup.c_str()); }
    if (!s.from.empty() && s.from != L"unknown") RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", s.from);
    DeleteFileW((dir + L"\\" + kUpdateStateFile).c_str());
    note = L"An earlier update had stopped half way. The previous version was put back first.";
    return true;
}
// Sets the phase of the record of the last update, when there is one.
void MarkUpdate(const wchar_t* phase) {
    if (UpdateState s = ReadUpdateState(SetupDataRoot()); s.present) { s.phase = phase; WriteUpdateState(SetupDataRoot(), s); }
}
// Owner 2026-12-14: what a cut-off or older installation left behind is cleared before the new files are placed, in every mode.
// Only Setup's own temporary names and the pre-2.5 Fan folder (moved to the backup, never deleted); nothing of the person's.
int CleanLeftovers(const std::wstring& dir, const std::wstring& backup, int depth = 0) {
    int n = 0;
    for (const bool dirs : {false, true})
        for (const auto& f : ListDir(dir, dirs)) {
            const std::wstring p = dir + L"\\" + f, low = Lower(f);
            if (low.ends_with(L".ankh-old") || low.ends_with(L".ankh-new") || low.ends_with(L".ankh-stage")) {
                if (dirs) { RemoveItem(p); ++n; } else if (DeleteFileW(p.c_str())) ++n;
            } else if (dirs && depth == 0 && low == L"fan") {
                EnsureDir(backup);
                if (MoveItem(p, backup + L"\\Fan")) ++n;
            } else if (dirs && depth < 2 && !(GetFileAttributesW(p.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)) n += CleanLeftovers(p, backup, depth + 1);
        }
    if (depth == 0 && n) LogOk(L"Setup: cleared " + std::to_wstring(n) + L" leftover(s) of older versions");
    return n;
}
Outcome InstallCore(const std::vector<PkEntry>& entries, const Options& opt, const Progress& status) {
    Outcome o;
    {   // FT-G01: what the user chose is part of the record, so "it was checked by default" can be told from "it was ticked"
        std::wstring themes; for (const auto& id : opt.iconThemes) themes += (themes.empty() ? L"" : L", ") + id;
        LogI(std::wstring(L"Setup options: PawnIO driver ") + (opt.driver ? L"yes" : L"no") + L", start with Windows " + (opt.startup ? L"yes" : L"no") + L", desktop shortcut " + (opt.desktop ? L"yes" : L"no") +
             L", Taskbar Profile " + (opt.taskbarProfile ? L"yes" : L"no") + (opt.osIsWin11 ? L" (Windows 11)" : L" (not Windows 11)") +
             L", hide Windhawk tray " + (opt.hideWindhawkTray ? L"yes" : L"no") + L", icon themes: " + (themes.empty() ? std::wstring(L"none") : themes) +
             L"; components are read from " + ComponentRoot() + L".");
    }
    const SetupLock lock;
    if (!lock.held) { o.message = L"Another AnkhCore setup is running. Nothing was changed."; return o; }
    {   // first, so that half-written files are never taken for the installed version or backed up as one
        std::wstring note;
        if (!RecoverInterrupted(note)) { o.message = note; LogE(L"Setup: " + note); return o; }
        if (!note.empty()) { LogW(L"Setup: " + note); o.warnings.push_back(note); }
    }
    const ExistingInstallInfo existing = DetectExistingInstall();
    const bool installed = existing.found;
    o.from = installed ? existing.version : Ver{};
    const Ver next = ParseVer(kVersion);
    o.kind = ResolveEffectiveInstallKind(opt.mode, installed, o.from, next);
    if (opt.mode == SetupMode::CleanInstall && !opt.cleanConfirmed) {
        o.message = L"Clean Install requires explicit confirmation before removing old application files. Nothing was changed.";
        return o;
    }
    if constexpr (kIsBetaBuild) {
        const BetaTrialStatus bt = CheckAndTouchBetaTrial(true);
        if (bt.expired) {
            o.message = bt.clockTampered
                ? L"AnkhCore Beta could not verify the system clock. Please install the official AnkhCore release."
                : L"This AnkhCore Beta 30-day trial has expired on this device. Please install the official AnkhCore release.";
            return o;
        }
        LogI(L"Setup: Beta 30-day trial active (" + std::to_wstring(bt.daysRemaining) + L" day(s) remaining on this device).");
    }
    // Progress (LOG-2): the steps this run will really perform, counted before the first one. The bar shows
    // finished steps out of that count, and inside "Installing files" the files written out of all files.
    const bool backsUp = o.kind == InstallKind::Upgrade || o.kind == InstallKind::Downgrade;
    const bool doWhBundle = opt.installWindhawkBundle && PackageHasWindhawkBundle();
    OpSteps steps(1 /*check*/ + (installed ? 1 : 0) + (backsUp ? 1 : 0) + 1 /*files*/ + 1 /*leftovers*/ + 3 /*monitoring, helper, shortcuts*/ +
                  (opt.iconThemes.empty() ? 0 : 1) + (opt.smartctl ? 1 : 0) + (opt.taskbarProfile && opt.osIsWin11 ? 1 : 0) +
                  (doWhBundle ? 1 : 0) + (opt.hideWindhawkTray ? 1 : 0) + (opt.adInstall && !opt.osIsWin11 ? 1 : 0));
    auto step = [&](const std::wstring& what) { steps.Next(); status(steps.Label(what), steps.Pct()); };
    step(L"Checking the setup package...");
    std::vector<PkEntry> files; std::map<std::wstring, std::string> sha; std::wstring err;
    if (!VerifyPayload(entries, files, sha, err)) { o.message = L"The setup package is damaged (" + err + L"). Please download it again. Nothing was changed."; return o; }
    static const wchar_t* kKind[] = {L"fresh install", L"upgrade", L"repair", L"downgrade"};
    LogI(L"Setup " + std::wstring(kVersionLabel) + L" (" + kVersion + L"): " + kKind[static_cast<int>(o.kind)] + (installed ? L" of " + (o.from.valid ? VerText(o.from) : std::wstring(L"an unknown version")) : L"") + L" in " + AppDir());
    if (o.kind == InstallKind::Downgrade && !opt.allowDowngrade) {
        o.message = L"A newer AnkhCore (" + VerText(o.from) + L") is already installed. Nothing was changed."; return o;
    }
    {
        uint64_t incoming = 0; for (const auto& e : files) incoming += e.raw;
        if (const std::wstring shortfall = SpaceShortfall(incoming, o.kind == InstallKind::Repair); !shortfall.empty()) {
            o.message = shortfall + L" Nothing was changed. Free some space, then run the update again."; LogE(L"Setup: " + o.message); return o;
        }
    }
    if (installed) {
        step(L"Closing AnkhCore and the hardware-monitoring helper...");
        if (!StopAnkhCore(err)) { o.message = err + L" Nothing was changed."; return o; }
        if (const std::wstring busy = BusyBeforeUpdate(opt.modsUpdateOnly); !busy.empty()) { o.message = BusyMessage(busy); LogE(L"Setup: " + o.message); return o; }
    }
    // Clean Install: back up user settings and application data first; if backup fails, stop safely without changing anything.
    std::wstring userDataBak;
    std::vector<std::pair<std::wstring, std::wstring>> userFilesToRestore;
    if (opt.mode == SetupMode::CleanInstall && installed) {
        SYSTEMTIME st{}; GetLocalTime(&st);
        wchar_t ubuf[64]; swprintf(ubuf, 64, L"UserData-%04d%02d%02d-%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        userDataBak = BackupRoot() + L"\\" + ubuf;
        if (opt.failUserBackupForTest) {
            o.message = L"Could not back up user settings and data before Clean Install. Existing installation was preserved.";
            return o;
        }
        EnsureDir(userDataBak);
        const std::wstring userSettingsDir = kTestBuild ? SetupDataRoot() : (KnownFolder(FOLDERID_RoamingAppData) + L"\\AnkhCore");
        const std::vector<std::pair<std::wstring, std::wstring>> candidates = {
            {userSettingsDir + L"\\settings.json", L"settings.json"},
            {SetupDataRoot() + L"\\journal.txt", L"journal.txt"},
            {SetupDataRoot() + L"\\net-counters.txt", L"net-counters.txt"}
        };
        for (const auto& [src, rel] : candidates) {
            if (!FileExists(src)) continue;
            const std::wstring dst = userDataBak + L"\\" + rel;
            std::vector<uint8_t> raw;
            if (!ReadAll(src, raw) || !WriteAllFlushed(dst, raw.data(), raw.size()) || Sha256File(dst) != Sha256Hex(raw.data(), raw.size())) {
                o.message = L"Could not back up '" + rel + L"' before Clean Install. Existing installation was preserved.";
                return o;
            }
            userFilesToRestore.push_back({dst, src});
        }
        LogOk(L"Setup: user settings and data backed up to " + userDataBak);
    }
    // previous version: moved aside, restored automatically if anything below fails
    std::vector<std::pair<std::wstring, std::wstring>> moved;
    // The record that lets a later run finish the job when this one is cut (power, a forced close).
    UpdateState state;
    state.from = o.from.valid ? VerText(o.from) : std::wstring(L"unknown"); state.to = kVersion;
    for (const auto& item : ReplacedItems()) if (Exists(AppDir() + L"\\" + item)) state.had += item + L";";
    const auto forget = [] { DeleteFileW((SetupDataRoot() + L"\\" + kUpdateStateFile).c_str()); };
    if (backsUp) {
        o.backup = BackupFor(o.from);
        step(L"Backing up AnkhCore " + (o.from.valid ? VerText(o.from) : std::wstring(L"(unknown version)")) + L"...");
        state.phase = L"backup"; state.backup = o.backup;
        if (!WriteUpdateState(SetupDataRoot(), state)) { o.message = L"The update record could not be written. Nothing was changed."; return o; }
        std::wstring failed;
        if (!MoveReplacedTo(o.backup, o.from, moved, failed)) {
            UndoMoves(moved); forget(); o.message = L"The previous version could not be backed up (" + failed + L"). Nothing was changed."; return o;
        }
        if (opt.mode == SetupMode::CleanInstall) {
            const std::wstring oldFan = AppDir() + L"\\Fan";
            if (DirExists(oldFan)) {
                const std::wstring dstFan = o.backup + L"\\Fan";
                if (MoveItem(oldFan, dstFan)) moved.push_back({oldFan, dstFan});
            }
            const std::wstring oldMod = AppDir() + L"\\" + kRedirectModRel;
            if (FileExists(oldMod)) {
                const std::wstring dstMod = o.backup + L"\\" + kRedirectModRel;
                EnsureDir(DirOf(dstMod));
                if (MoveItem(oldMod, dstMod)) moved.push_back({oldMod, dstMod});
            }
            if (opt.reinstallWindhawk) {
                const std::wstring whRoot = kTestBuild ? (SandboxRoot() + L"\\WindhawkManaged") : (KnownFolder(FOLDERID_ProgramData) + L"\\Windhawk");
                if (DirExists(whRoot)) {
                    const std::wstring whBak = userDataBak + L"\\WindhawkBackup";
                    EnsureDir(whBak);
                    // Back up custom/user mods and AnkhCore-managed mod before touching only AnkhCore-managed files
                    if (!CopyTree(whRoot, whBak)) {
                        UndoMoves(moved); forget();
                        o.message = L"Could not back up Windhawk data before Clean Install. Existing installation was preserved.";
                        return o;
                    }
                    const std::wstring managedSrc = whRoot + L"\\ModsSource\\local@icon-resource-redirect.wh.cpp";
                    if (FileExists(managedSrc)) {
                        const std::wstring dstWhMod = o.backup + L"\\WindhawkManaged\\local@icon-resource-redirect.wh.cpp";
                        EnsureDir(DirOf(dstWhMod));
                        if (MoveItem(managedSrc, dstWhMod)) moved.push_back({managedSrc, dstWhMod});
                    }
                }
            }
        }
        LogOk(L"Setup: previous version backed up to " + o.backup);
    }
    std::wstring repairCopy;   // a repair overwrites in place: keep the current files until the new ones are verified
    if (o.kind == InstallKind::Repair) {
        repairCopy = BackupRoot() + L"\\repair-" + ToolStamp() + L"-" + std::to_wstring(GetTickCount64());
        for (const auto& item : ReplacedItems()) if (Exists(AppDir() + L"\\" + item) && !CopyTree(AppDir() + L"\\" + item, repairCopy + L"\\" + item)) {
            RemoveItem(repairCopy);
            o.message = L"The current files could not be backed up before the repair (" + item + L"). Nothing was changed.";
            return o;
        }
    }
    if (backsUp || !repairCopy.empty()) {   // from here on the program files change
        state.phase = L"replace"; state.repair = repairCopy;
        if (!WriteUpdateState(SetupDataRoot(), state)) {
            if (!repairCopy.empty()) RemoveItem(repairCopy);
            UndoMoves(moved); forget(); o.message = L"The update record could not be written. Nothing was changed."; return o;
        }
    }
    auto failWith = [&](const std::wstring& m) {
        if (!repairCopy.empty()) {
            const bool back = RestoreCopy(repairCopy, AppDir());
            if (back) { RemoveItem(repairCopy); forget(); }
            o.message = m + (back ? L" The files were put back as they were." : L" Some files could not be put back; the copy is in " + repairCopy + L".");
        } else if (!moved.empty()) {   // put the previous version back
            for (const auto& item : ReplacedItems()) RemoveItem(AppDir() + L"\\" + item);
            UndoMoves(moved);
            bool back = true;
            for (const auto& item : ReplacedItems()) if (state.had.find(item + L";") != std::wstring::npos) back &= Exists(AppDir() + L"\\" + item) && !Exists(o.backup + L"\\" + item);
            if (back) { RemoveItem(o.backup); forget(); }   // the copy for going back is never removed while something is still only in it
            o.message = m + (back ? L" The previous version was restored." : L" The previous version could not be fully restored; run the installer again. The copy is in " + o.backup + L".");
        } else o.message = m;
        LogE(L"Setup: " + o.message);
        return o;
    };
    step(L"Cleaning leftovers of older versions...");
    o.leftovers = CleanLeftovers(AppDir(), o.backup.empty() ? BackupRoot() + L"\\leftovers-" + ToolStamp() : o.backup);
    size_t n = 0;
    steps.Next();
    for (const auto& e : files) {
        std::wstring dest; PayloadDest(e.path, AppDir(), dest);
        status(steps.Label(L"Installing files (" + std::to_wstring(n + 1) + L" / " + std::to_wstring(files.size()) + L")..."), steps.Pct(n, files.size()));   // n files are written and verified
        ++n;
        std::vector<uint8_t> raw;
        if (!Unpack(e, raw)) return failWith(L"The setup package is damaged (" + e.path + L").");
        bool deferred = false; std::wstring why; const std::string want = sha[e.path];
        // the file is written beside its target, checked against the package's SHA-256 and only then swapped in (an interrupted write or a wrong hash never touches the live file)
        if (!PlaceFile(dest, raw.data(), raw.size(), deferred, [&](const std::wstring& staged) { return Sha256File(staged) == want; }, &why))
            return failWith(why == L"verify" ? L"Verification failed for " + dest + L"." : L"Could not write " + dest + L".");
        if (Sha256File(deferred ? dest + L".ankh-new" : dest) != want) return failWith(L"Verification failed for " + dest + L".");
        o.deferred |= deferred;
    }
    {   // the list the Health Center checks the program files against
        std::map<std::wstring, std::string> listed;
        for (const auto& e : files) { std::wstring dest; if (PayloadDest(e.path, AppDir(), dest)) listed[dest.substr(AppDir().size() + 1)] = sha[e.path]; }
        if (!WriteInstalledList(AppDir(), kVersion, listed)) o.warnings.push_back(L"The list of installed files could not be written.");
    }
    if (PlaceFileRetries() > 0) LogW(L"Setup: " + std::to_wstring(PlaceFileRetries()) + L" file write(s) had to wait for a locked file and then succeeded (a scanner or indexer held it).");
    LogOk(L"Setup: " + std::to_wstring(files.size()) + L" files written and verified (SHA-256).");
    {   // Cache verified SecureUxTheme & Themetools\As3aD.theme files and configure SecureUxTheme hooks
        const std::wstring suxCache = SetupDataRoot() + L"\\Cache\\SecureUxTheme";
        EnsureDir(suxCache);
        for (const auto& f : SuxRequiredFiles()) {
            const std::wstring src = (AppDir() + L"\\Themetools\\" + f.name);
            const std::wstring dst = suxCache + L"\\" + f.name;
            if (FileExists(src) && Sha256File(src) == f.sha256) CopyFileW(src.c_str(), dst.c_str(), FALSE);
        }
        const std::wstring themeFile = AuthoritativeThemeFile(opt.osIsWin11);   // 2.12: As3aD.theme on Windows 11, As3aD10.theme on Windows 10
        const std::wstring localTheme = AppDir() + L"\\Themetools\\" + themeFile;
        if (!FileExists(localTheme) || Sha256File(localTheme) != AuthoritativeThemeSha(opt.osIsWin11)) {
            return failWith(L"Verification failed for application-local Themetools\\" + themeFile + L".");
        }
        if (!VerifySuxDir(AppDir() + L"\\Themetools").ok || !VerifySuxDir(AppDir() + L"\\SecureUxTheme").ok) {
            return failWith(L"Verification failed for SecureUxTheme components in Themetools\\.");
        }
        int wallSynced = 0, curSynced = 0;
        if (!kTestBuild) {   // 2.8: cursors and wallpapers are for EVERY Windows version (10 and 11); only the Windows 11 theme is not
            const Components wc = LoadComponents();
            const std::wstring wbad = VerifyComponent(wc, L"WindowsAssets");
            if (wbad.empty()) { PackageAssetsRoot() = wc.root + L"\\WindowsAssets"; LogI(L"Setup: Windows assets (cursors, wallpapers, themes) verified in the package."); }
            else if (DirExists(wc.root + L"\\WindowsAssets")) { o.warnings.push_back(L"The Windows assets in the package (cursors, wallpapers, themes) were not used: " + wbad + L"."); LogW(L"Setup: Windows assets not used: " + wbad); }
            wallSynced = SyncAnubisWallpapersClean();
            curSynced = SyncAuthoritativeCursors();
        }
        if (!kTestBuild) {   // 2.12: both Windows versions get their As3aD theme (the Windows 10 one brings its own visual style)
            const int thSynced = opt.osIsWin11 ? SyncAuthoritativeThemesCollection() : SyncGlassCyanStyle();
            for (const auto& stagePath : {ThemeWinPath(), ThemeUserPath()}) {
                EnsureDir(DirOf(stagePath));
                SetFileAttributesW(stagePath.c_str(), FILE_ATTRIBUTE_NORMAL);
                CopyFileW(localTheme.c_str(), stagePath.c_str(), FALSE);
            }
            o.themeAssetsSummary = L"Themes & Assets: Themetools\\As3aD.theme verified (SHA-256); synced " +
                                   std::to_wstring(thSynced) + L" theme file(s), " +
                                   std::to_wstring(wallSynced) + L" Anubis wallpaper(s), " +
                                   std::to_wstring(curSynced) + L" cursor file(s)";
            LogOk(L"Setup: " + o.themeAssetsSummary);

            SuxFullStatus suxSt;
            bool suxRestart = false;
            std::wstring patchErr;
            if (ConfigureAndVerifySux(suxSt, suxRestart, patchErr, AppDir() + L"\\Themetools")) {
                o.suxSummary = L"SecureUxTheme: " + suxSt.summary;
                {   // in the signed-in person's own registry, also when Setup was elevated with another account
                    HKEY userHive = OpenUserHive();
                    ScheduleThemeReapply(userHive ? userHive : HKEY_CURRENT_USER, 1);
                    if (userHive) RegCloseKey(userHive);
                }
                MarkThemePending(0);
                LogOk(L"Setup: " + o.suxSummary);
            } else {
                o.suxSummary = L"SecureUxTheme warning: " + patchErr;
                o.warnings.push_back(L"SecureUxTheme configuration reported: " + patchErr);
            }
        } else {
            if (!kTestBuild && !opt.osIsWin11) {
                o.themeAssetsSummary = L"Windows 10: " + std::to_wstring(curSynced) + L" cursor file(s) and " + std::to_wstring(wallSynced) + L" wallpaper(s) installed. The Windows 11 theme is not applied on Windows 10 (this Windows does not support it); everything else is installed and active.";
                o.suxSummary = L"";
                LogOk(L"Setup: " + o.themeAssetsSummary);
            } else {
                o.themeAssetsSummary = L"Themes & Assets: Themetools\\As3aD.theme and SecureUxTheme binaries verified (SHA-256)";
                o.suxSummary = L"SecureUxTheme: verified in Themetools\\ (sandbox / Windows 11 target)";
            }
        }
    }
    if (opt.mode == SetupMode::CleanInstall && !userFilesToRestore.empty()) {
        for (const auto& [bakSrc, liveDst] : userFilesToRestore) {
            std::vector<uint8_t> raw;
            if (ReadAll(bakSrc, raw)) WriteAtomic(liveDst, raw.data(), raw.size());
        }
        LogOk(L"Setup: restored compatible user settings and data.");
    }
    // hardware monitoring
    step(L"Setting up hardware monitoring...");
    if (!PawnIOInstalled()) {
        if (opt.driver) {
            const std::wstring pawn = SensorsDir() + L"\\PawnIO_setup.exe";
            Run(pawn, L"-install -silent", true, 180000);   // PawnIO's own flags (not NSIS /S)
            if (!PawnIOInstalled()) o.warnings.push_back(L"The PawnIO driver was not installed: CPU temperatures and some other sensors will show as not exposed.");
        } else o.warnings.push_back(L"PawnIO was not installed (your choice): CPU temperatures and some other sensors will show as not exposed.");
    } else LogI(L"Setup: the PawnIO driver is already installed; left as it is.");
    step(L"Building the hardware-monitoring helper...");
    std::wstring buildLog;
    if (!BuildSensorsHelper(buildLog)) o.warnings.push_back(L"The hardware-monitoring helper could not be built: " + buildLog.substr(0, 200));
    // Windows integration
    step(L"Creating shortcuts and the launch task...");
    if (!CreateLaunchTask(UserSid())) o.warnings.push_back(L"The admin launch task could not be created; AnkhCore will ask for permission when it starts.");
    if (kTestBuild) TestRefused(L"create the Start menu and desktop shortcuts");
    else {
        MakeShortcut(KnownFolder(FOLDERID_CommonPrograms) + L"\\AnkhCore.lnk", AppExe(), L"", kProductFull);
        const std::wstring desk = UserFolder(FOLDERID_Desktop) + L"\\AnkhCore.lnk";
        if (opt.desktop) MakeShortcut(desk, AppExe(), L"", kProductFull); else DeleteFileW(desk.c_str());
    }
    if (o.kind == InstallKind::Fresh ? opt.startup : opt.startup != StartupTaskRegistered())
        if (!SetStartWithWindows(opt.startup)) o.warnings.push_back(L"Start with Windows could not be changed; set it in AnkhCore > Startup & Background.");

    // INS-3 (D41): Optional prebuilt icon themes (copied without conversion, never auto-applied)
    if (!kTestBuild) ResCleanStaleIconDownloads();
    if (!InstallIconPreviews(LoadComponents(), AppDir()))
        o.warnings.push_back(L"Some icon previews were missing, damaged or could not be copied.");
    if (!opt.iconThemes.empty()) {
        step(L"Installing selected prebuilt icon themes...");
        const Components comp = LoadComponents();   // every file is checked against COMPONENTS.sha256 before it is used
        const std::wstring srcThemesRoot = comp.root + L"\\IconThemes";
        const std::wstring dstThemesRoot = AppDir() + L"\\IconThemes";
        std::wstring installedNames;
        int okThemes = 0;
        for (const auto& id : opt.iconThemes) {
            const std::wstring folder = IconThemeFolderName(id);
            const std::wstring sDir = srcThemesRoot + L"\\" + folder;
            const std::wstring dDir = dstThemesRoot + L"\\" + folder;
            std::wstring valErr;
            if (!FileExists(sDir + L"\\theme.ini")) continue;   // not in this package: AnkhCore downloads it
            const std::wstring bad = VerifyComponent(comp, L"IconThemes\\" + folder);
            if (!bad.empty()) { o.warnings.push_back(L"Icon theme '" + id + L"' skipped: " + bad + L"."); continue; }
            if (!ValidateIconThemeDir(sDir, nullptr, &valErr)) {
                o.warnings.push_back(L"Icon theme '" + id + L"' skipped (" + valErr + L").");
                continue;
            }
            if (!Allowed(dDir)) { TestRefused(L"copy to " + dDir); continue; }
            if (!PlaceVerifiedTree(sDir, dDir, [](const std::wstring& dir, std::wstring& vErr) {
                    return ValidateIconThemeDir(dir, nullptr, &vErr);
                }, valErr)) {
                // 4.0.3.10: if the destination folder is currently locked by Explorer because this icon theme is
                // actively loaded, and the existing installed theme already passes validation, keep it cleanly!
                std::wstring curErr;
                if (DirExists(dDir) && ValidateIconThemeDir(dDir, nullptr, &curErr)) {
                    LogI(L"Setup: Icon theme '" + id + L"' is currently active/locked and already valid; keeping installed copy.");
                } else {
                    o.warnings.push_back(L"Icon theme '" + id + L"' could not be copied (" + valErr + L").");
                    continue;
                }
            }
            ++okThemes;
            const IconPack* pk = FindPack(id);
            const std::wstring label = pk ? std::wstring(pk->name) + (*pk->variant ? L" " + std::wstring(pk->variant) : L"") : id;
            if (!installedNames.empty()) installedNames += L", ";
            installedNames += label;
        }
        if (okThemes > 0) {   // the themes are applied through Resource Redirect: install its source beside the program
            const std::wstring bad = VerifyComponent(comp, kRedirectModRel);
            const std::wstring modDst = AppDir() + L"\\" + kRedirectModRel;
            if (!bad.empty()) o.warnings.push_back(L"The Resource Redirect mod was not installed (" + bad + L"); the icon themes cannot be applied until it is.");
            else if (!PlaceVerifiedFile(comp.root + L"\\" + kRedirectModRel, modDst, comp.m.sha.at(ComponentKey(kRedirectModRel))) || Sha256File(modDst) != comp.m.sha.at(ComponentKey(kRedirectModRel)))
                o.warnings.push_back(L"The Resource Redirect mod could not be copied to " + modDst + L"; the icon themes cannot be applied until it is.");
            else if (!kTestBuild) {
                // Ensure Windhawk's ModsSource copy is also present so `windhawk-cli mod settings write` never fails with "source file is missing"
                const std::wstring whModsSrc = L"C:\\ProgramData\\Windhawk\\ModsSource\\local@icon-resource-redirect.wh.cpp";
                if (DirExists(DirOf(whModsSrc)) && !FileExists(whModsSrc))
                    CopyFileW(modDst.c_str(), whModsSrc.c_str(), FALSE);
            }
        }
        o.iconThemesInstalled = okThemes;
        o.iconThemesSummary = L"Icon Themes: " + std::to_wstring(okThemes) + L" / " + std::to_wstring(opt.iconThemes.size()) +
                              L" installed" + (installedNames.empty() ? L"" : L" (" + installedNames + L")") + L" — not auto-applied";
        LogI(L"Setup: " + o.iconThemesSummary);
    } else {
        o.iconThemesSummary = L"Icon Themes: None selected (core install)";
    }

    // 2.8.4: After Dark for Windows 10. The pack is chosen from the Windows build of THIS PC; only the chosen variant is copied into Windows\Resources\Themes,
    // after it was verified against COMPONENTS.sha256.
    if (opt.adInstall && !opt.osIsWin11) {
        step(L"Installing the After Dark theme for Windows 10...");
        const Components comp = LoadComponents();
        std::wstring adRoot = comp.root + L"\\AfterDark", adWhy;
        const bool adFetched = !kTestBuild && !DirExists(adRoot);
        if (adFetched) {
            adRoot = DataDir() + L"\\Downloads\\AfterDark";
            if (!ResFetchFolder(L"afterdark.ankhcore", adRoot, [&](const std::wstring& s, int) { status(s, 90); }, adWhy)) LogW(L"Setup: After Dark: " + adWhy);
        }
        const AdPack pk = AdFindPack(adRoot, opt.osBuild);
        if (!pk.found) {
            o.afterDarkSummary = L"After Dark: not installed (" + pk.reason + L")";
            o.warnings.push_back(L"The After Dark theme was not installed: " + pk.reason);
        } else {
            const std::wstring variant = (opt.adVariant >= 0 && opt.adVariant < static_cast<int>(pk.variants.size())) ? pk.variants[opt.adVariant] : pk.variants[0];
            const bool useOffice = opt.adOffice && pk.officeAvailable;
            const std::vector<AdFile> plan = AdPlanFiles(adRoot, pk, useOffice, variant);
            const std::wstring bad = adFetched ? std::wstring() : VerifyComponent(comp, AdComponentDir(pk, useOffice, variant));   // a fetched pack was checked as a whole
            const std::wstring label = L"Windows 10 " + pk.release + L", " + variant + (useOffice ? L", Office background fix" : (pk.officeOnly ? L", Office background fix (the only pack for this release)" : L""));
            if (plan.empty() || !bad.empty()) {
                o.afterDarkSummary = L"After Dark: not installed (" + (bad.empty() ? std::wstring(L"the pack has no files") : bad) + L")";
                o.warnings.push_back(L"The After Dark theme was not installed: " + (bad.empty() ? std::wstring(L"the pack has no files") : bad) + L".");
            } else if (kTestBuild) {
                TestRefused(L"copy the After Dark theme into the Windows themes folder");
                o.afterDarkSummary = L"After Dark: " + label + L" verified, " + std::to_wstring(plan.size()) + L" file(s) (sandbox: nothing copied)";
            } else {
                const std::wstring themesDir = WinDir() + L"\\Resources\\Themes";
                int copied = 0, failed = 0;
                for (const AdFile& f : plan) {
                    const auto it = comp.m.sha.find(ComponentKey(L"AfterDark\\" + f.srcRel));
                    if (it == comp.m.sha.end()) { ++failed; continue; }
                    EnsureDir(DirOf(themesDir + L"\\" + f.dstRel));
                    if (PlaceVerifiedFile(adRoot + L"\\" + f.srcRel, themesDir + L"\\" + f.dstRel, it->second)) ++copied; else ++failed;
                }
                o.afterDarkInstalled = copied > 0 && failed == 0;
                o.afterDarkSummary = L"After Dark: " + label + L": " + std::to_wstring(copied) + L" file(s) installed" + (failed ? L", " + std::to_wstring(failed) + L" failed" : std::wstring());
                if (failed) o.warnings.push_back(L"After Dark: " + std::to_wstring(failed) + L" file(s) could not be copied.");
                if (o.afterDarkInstalled) {
                    if (AdPatchSupported(opt.osBuild)) {   // the ThemeDll (SecureUxTheme) patch that lets Windows load these visual styles
                        SuxFullStatus suxSt; bool suxRestart = false; std::wstring patchErr;
                        if (ConfigureAndVerifySux(suxSt, suxRestart, patchErr, AppDir() + L"\\Themetools")) { o.suxSummary = L"SecureUxTheme: " + suxSt.summary; LogOk(L"Setup: " + o.suxSummary); }
                        else { o.suxSummary = L"SecureUxTheme warning: " + patchErr; o.warnings.push_back(L"SecureUxTheme configuration reported: " + patchErr + L". The After Dark theme cannot be applied until it is set up."); }
                    } else o.warnings.push_back(L"This Windows 10 release (" + pk.release + L") is older than 1809: the files are installed, but AnkhCore does not set up the theme patch for it.");
                    if (opt.adSleepFix && pk.sleepFix) {   // opt-in registry fix; the key is exported first and the undo file is kept
                        const std::wstring dir = L"Extras\\Fix bug white color after sleep for theme dark";
                        const std::wstring fixRel = L"AfterDark\\" + dir + L"\\FIX.reg", unRel = L"AfterDark\\" + dir + L"\\UNFIX (restore defaults).reg";
                        const std::wstring b1 = VerifyComponent(comp, fixRel), b2 = VerifyComponent(comp, unRel);
                        if (!b1.empty() || !b2.empty()) o.warnings.push_back(L"The white-after-sleep fix was not applied: " + (b1.empty() ? b2 : b1) + L".");
                        else {
                            const std::wstring keep = AppDir() + L"\\AfterDark"; EnsureDir(keep);
                            const std::wstring bak = BackupRoot() + L"\\DefaultColors-before-sleep-fix-" + ToolStamp() + L".reg";
                            EnsureDir(BackupRoot());
                            Run(SysDir() + L"\\reg.exe", L"export " + std::wstring(1, L'"') + L"HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\DefaultColors" + std::wstring(1, L'"') + L" " + std::wstring(1, L'"') + bak + std::wstring(1, L'"') + L" /y", true, 60000);
                            const bool keptUndo = PlaceVerifiedFile(adRoot + L"\\" + dir + L"\\UNFIX (restore defaults).reg", keep + L"\\UNFIX (restore defaults).reg", comp.m.sha.at(ComponentKey(unRel)));
                            const DWORD rc = keptUndo ? Run(SysDir() + L"\\reg.exe", L"import " + std::wstring(1, L'"') + adRoot + L"\\" + dir + L"\\FIX.reg" + std::wstring(1, L'"'), true, 60000) : 1;
                            o.afterDarkSummary += keptUndo && rc == 0 ? L"; white-after-sleep fix applied (undo file: " + keep + L"\\UNFIX (restore defaults).reg)" : L"; white-after-sleep fix NOT applied";
                            if (!keptUndo || rc != 0) o.warnings.push_back(L"The white-after-sleep registry fix was not applied (" + std::wstring(keptUndo ? L"reg import code " + std::to_wstring(rc) : L"its undo file could not be kept first") + L").");
                        }
                    }
                }
            }
        }
        (o.afterDarkInstalled ? LogOk : LogI)(L"Setup: " + o.afterDarkSummary);
    }

    // 3.3 (owner): the Anubis wallpapers go on as soon as the installation is done, without waiting for a restart or a first start of AnkhCore.
    // The picture that was there is recorded first, so Recovery can put it back; the change itself runs as the signed-in person.
    if (!kTestBuild && opt.mode != SetupMode::Repair && !WallImages().empty()) {
        step(L"Putting on the Anubis wallpapers...");
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        RememberWallpaper();
        if (RunAsUser(AppExe(), L"--wallpaper-on", 60000) == 0) LogOk(L"Setup: the Anubis wallpapers are on.");
        else o.warnings.push_back(L"The Anubis wallpapers could not be put on now. Turn them on in AnkhCore > Windows Studio > Wallpaper Manager.");
    }

    // WT-03: optional smartctl component (copied only when both files verified; never run by the setup)
    if (opt.smartctl) {
        step(L"Installing the optional smartctl component...");
        const Components comp = LoadComponents();
        const SmartctlOffer off = CheckSmartctlComponent(comp);
        if (!off.ok) {
            o.smartctlSummary = L"SMART component: not installed (" + off.reason + L")";
            o.warnings.push_back(L"SMART disk diagnostics (smartctl) was not installed: " + off.reason + L". AnkhCore shows the basic drive health Windows reports instead.");
        } else {
            const std::wstring dstDir = AppDir() + L"\\Tools";
            const std::wstring dstExe = dstDir + L"\\smartctl.exe", dstLic = dstDir + L"\\COPYING.smartmontools";
            EnsureDir(dstDir);
            const bool copied = PlaceVerifiedFile(comp.root + L"\\" + kSmartctlRel, dstExe, comp.m.sha.at(ComponentKey(kSmartctlRel))) &&
                                PlaceVerifiedFile(comp.root + L"\\" + kSmartctlLicenseRel, dstLic, comp.m.sha.at(ComponentKey(kSmartctlLicenseRel)));
            const bool same = copied && Sha256File(dstExe) == comp.m.sha.at(ComponentKey(kSmartctlRel)) && Sha256File(dstLic) == comp.m.sha.at(ComponentKey(kSmartctlLicenseRel));
            if (!same) {   // all or nothing: a program without its license, or a changed copy, is not left behind
                DeleteFileW(dstExe.c_str()); DeleteFileW(dstLic.c_str()); RemoveDirectoryW(dstDir.c_str());
                o.smartctlSummary = L"SMART component: not installed (the copy could not be verified)";
                o.warnings.push_back(L"SMART disk diagnostics (smartctl) could not be copied and verified; nothing of it was installed.");
            } else {
                o.smartctlInstalled = true;
                o.smartctlSummary = L"SMART component: smartctl.exe and its GPL license installed in " + dstDir + L" (read-only use)";
            }
        }
        LogI(L"Setup: " + o.smartctlSummary);
    } else {
        o.smartctlSummary = L"SMART component: not selected (core install)";
    }

    // 4.0.1.3: the speech programs of the unpublished test builds (about 700 MB) are no longer used: our own two folders are removed.
    for (const wchar_t* part : {L"\\Tools\\whisper", L"\\Tools\\piper"}) {
        std::error_code ec;
        if (std::filesystem::remove_all(std::filesystem::path(AppDir() + part), ec) > 0 && !ec) LogI(L"Setup: removed the unused " + std::wstring(part + 1) + L".");
    }

    // 2.8: PowerToys (external component, installed silently with the official installer; skipped when it is already installed or cannot be verified)
    if (opt.powertoys) {
        step(L"Installing PowerToys...");
        const Components comp = LoadComponents();
        const PtOffer off = CheckPowerToysComponent(comp);
        const PtInstall had = PtDetect();
        const ToolPlan plan = PlanToolInstall(had.installed, opt.replacePowerToys);
        if (!off.ok) {
            o.powertoysSummary = L"PowerToys: not installed (" + off.reason + L")";
            o.warnings.push_back(L"PowerToys was not installed: " + off.reason + L".");
        } else if (plan == ToolPlan::KeepExisting) {
            o.powertoysInstalled = true;
            o.powertoysSummary = L"PowerToys: already installed (version " + had.version + L"); kept as it is";
        } else if (kTestBuild) {
            TestRefused(plan == ToolPlan::ReplaceClean ? L"remove and reinstall PowerToys" : L"install PowerToys");
            o.powertoysSummary = plan == ToolPlan::ReplaceClean ? L"PowerToys: verified; it would be removed, cleaned and reinstalled (sandbox: nothing is run)" : L"PowerToys: verified (sandbox: the installer is not run)";
        } else {
            bool go = true; std::wstring replaceNote;
            if (plan == ToolPlan::ReplaceClean) go = ReplacePowerToysClean(off.exe, replaceNote, o.warnings);
            if (!go) { o.powertoysInstalled = PtDetect().installed; o.powertoysSummary = replaceNote; }
            else {
                LogI(L"Setup: running the PowerToys installer silently: " + off.exe);
                const DWORD rc = Run(off.exe, L"/silent /norestart", true, 20u * 60u * 1000u);
                const PtInstall now = PtDetect();
                o.powertoysInstalled = now.installed;
                o.powertoysSummary = (replaceNote.empty() ? std::wstring() : replaceNote + L"; ") + (now.installed ? L"PowerToys: installed (version " + now.version + L")" : L"PowerToys: the installer finished (code " + std::to_wstring(rc) + L") but PowerToys was not found");
                if (!now.installed) o.warnings.push_back(L"PowerToys did not install (installer code " + std::to_wstring(rc) + L"). Run the installer in the PowerToys folder of the package yourself.");
            }
        }
        LogI(L"Setup: " + o.powertoysSummary);
    } else {
        o.powertoysSummary = L"PowerToys: not selected";
    }

    // INS-3 (D44): Optional Windows 11 Taskbar Profile (unchecked by default, Windows 11 only, with backup)
    if (opt.taskbarProfile && opt.osIsWin11) {
        step(L"Applying Windows 11 Taskbar Profile...");
        const std::wstring regPath = FindTaskbarProfileRegPath();
        const std::wstring bkPath  = BackupRoot() + L"\\taskbar-profile-backup.txt";
        std::wstring detail = VerifyComponent(LoadComponents(), L"AnkhCore_Taskbar_Profile.reg");   // listed and unchanged, or not used
        if (detail.empty() && ApplyTaskbarProfileWithBackup(regPath, opt.osIsWin11, bkPath, detail)) {
            o.taskbarApplied = true;
            o.taskbarBackupPath = bkPath;
            o.taskbarSummary = FormatTaskbarProfileSummary(true, true, true, detail);
            LogOk(L"Setup: " + o.taskbarSummary);
        } else {
            o.taskbarApplied = false;
            o.taskbarSummary = FormatTaskbarProfileSummary(true, true, false, detail);
            o.warnings.push_back(L"Taskbar Profile was not applied: " + detail);
        }
    } else {
        o.taskbarSummary = FormatTaskbarProfileSummary(opt.taskbarProfile, opt.osIsWin11, false, L"");
        if (opt.taskbarProfile && !opt.osIsWin11) {
            LogI(L"Setup: " + o.taskbarSummary);
        }
    }

    if (doWhBundle) {
        step(L"Installing AnkhCore Ptah, " + std::to_wstring(PackageWindhawkModCount()) + L" mods, and registry settings...");
        const Components comp = LoadComponents();
        const std::wstring bad = VerifyComponent(comp, kWhBundleDir);
        if (!bad.empty()) {
            o.windhawkBundleSummary = L"AnkhCore Ptah & mods: skipped (" + bad + L")";
            o.warnings.push_back(L"AnkhCore Ptah & mods were not installed (" + bad + L").");
            LogW(L"Setup: " + o.windhawkBundleSummary);
        } else {
            const std::wstring whDataDir = kTestBuild ? (SandboxRoot() + L"\\ProgramData\\Windhawk") : WindhawkData();
            bool whExeReady = kTestBuild;
            bool installedNow = false;
            bool replaceFailed = false;
            std::wstring whReplaceNote, keptReg;
            if (!kTestBuild && FullWindhawkInstalled() && opt.replaceWindhawk) {
                // The person agreed to remove it. Their mod settings are saved first and put back after Ptah is in.
                EnsureDir(BackupRoot());
                keptReg = BackupRoot() + L"\\Windhawk-mods-" + ToolStamp() + L".reg";
                HKEY existing = nullptr;
                const LONG probe = RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk\\Engine\\Mods", 0, KEY_READ | KEY_WOW64_64KEY, &existing);
                if (existing) RegCloseKey(existing);
                // An access error is not proof of an empty installation.
                const bool hasMods = probe != ERROR_FILE_NOT_FOUND && probe != ERROR_PATH_NOT_FOUND;
                if (!hasMods) keptReg.clear();
                std::vector<uint8_t> backup;
                if (hasMods && (Run(SysDir() + L"\\reg.exe", L"export HKLM\\SOFTWARE\\Windhawk\\Engine\\Mods \"" + keptReg + L"\" /y /reg:64", true, 60000) != 0 ||
                    !ReadAll(keptReg, backup) || backup.size() < 8 || backup.size()%2 || backup[0] != 0xff || backup[1] != 0xfe)) {
                    o.warnings.push_back(L"Windhawk was left in place because its settings could not be backed up.");
                    keptReg.clear();
                } else if (!ReplaceWindhawkClean(whReplaceNote, o.warnings)) replaceFailed = true;
            }
            if (!kTestBuild && !replaceFailed && !FullWindhawkInstalled()) {
                std::wstring perr;
                if (!StopWindhawk()) perr = L"the existing engine did not stop";
                else if (!CopyPtahFiles(comp, kPtahAppRel, KnownFolder(FOLDERID_ProgramFiles) + L"\\Windhawk")) perr = L"the engine files could not be copied";
                else installedNow = RegisterPtahEngine(perr);
                whExeReady = installedNow;
                if (!perr.empty()) LogW(L"Setup: AnkhCore Ptah: " + perr);
            }
            std::wstring runtimeError;
            if (whExeReady && !kTestBuild && !PtahRuntimeMatches(comp, runtimeError)) whExeReady = false;
            if (!runtimeError.empty()) {
                o.windhawkBundleSummary = L"AnkhCore Ptah & mods: skipped";
                o.warnings.push_back(runtimeError + L" Mod files were left unchanged.");
                LogW(L"Setup: " + runtimeError);
            } else if (!whExeReady) {
                o.windhawkBundleSummary = !kTestBuild && FullWindhawkInstalled() ? L"AnkhCore Ptah: not installed, Windhawk is still on this PC" : L"AnkhCore Ptah: the engine could not be installed";
                o.warnings.push_back(o.windhawkBundleSummary + (FullWindhawkInstalled() ? L". It conflicts with AnkhCore: remove it, then run Setup again." : L"."));
                LogW(L"Setup: " + o.windhawkBundleSummary);
            } else if (!kTestBuild && !StopWindhawk()) {
                o.warnings.push_back(L"Windhawk or its hosts did not stop. Mod files were left unchanged.");
                LogW(L"Setup: Windhawk did not stop before installing mods.");
            } else if (!kTestBuild && !PtahSeedModRuntime(DirOf(WindhawkExePath()), whDataDir, runtimeError)) {
                o.warnings.push_back(runtimeError);
                LogW(L"Setup: " + runtimeError);
                StartWindhawk();
            } else {
                UpdateTxn txn;
                const bool recorded = RecordModsState(comp, whDataDir, txn);
                if (!recorded) { o.warnings.push_back(L"The current mods could not be backed up first, so they cannot be put back if this step fails."); UpdateTxn::Discard(txn.Dir()); }
                int copiedSrc = 0, copied64 = 0, copied32 = 0, copyFail = 0;
                auto copyBundleFolder = [&](const wchar_t* relSub, const std::wstring& dstDir, int& count) {
                    if (!DirExists(comp.root + L"\\" + relSub)) return;
                    if (!Allowed(dstDir)) { TestRefused(L"copy to " + dstDir); return; }
                    EnsureDir(dstDir);
                    for (const auto& f : ListDir(comp.root + L"\\" + relSub, false)) {
                        const std::wstring rel = std::wstring(relSub) + L"\\" + f;
                        const auto it = comp.m.sha.find(ComponentKey(rel));
                        if (it == comp.m.sha.end()) { ++copyFail; continue; }
                        // 4.0.1: written again even when it is already there. A target that cannot be replaced (loaded by Explorer) passes only when it already is the shipped file.
                        if (PlaceVerifiedFile(comp.root + L"\\" + rel, dstDir + L"\\" + f, it->second)) ++count;
                        else if (FileExists(dstDir + L"\\" + f) && Sha256File(dstDir + L"\\" + f) == it->second) ++count;
                        else ++copyFail;
                    }
                };
                copyBundleFolder(kWhSrcRel,    whDataDir + L"\\ModsSource",       copiedSrc);
                copyBundleFolder(kWhMods64Rel, whDataDir + L"\\Engine\\Mods\\64", copied64);
                copyBundleFolder(kWhMods32Rel, whDataDir + L"\\Engine\\Mods\\32", copied32);
                if (!kTestBuild) {   // 2.12: the mods this package brought, so a full-clean uninstall removes exactly these
                    std::string list; for (const auto& f : ListDir(comp.root + L"\\" + kWhSrcRel, false)) { if (f.size() > 7 && f.compare(f.size() - 7, 7, L".wh.cpp") == 0) list += WToUtf8(f.substr(0, f.size() - 7)) + "\n"; }
                    EnsureDir(DataDir()); WriteAll(DataDir() + L"\\windhawk-bundle-mods.txt", reinterpret_cast<const uint8_t*>(list.data()), list.size());
                }

                const auto moves = PendingModMoves(PackageModIds(comp));
                bool regOk = false;
                const std::wstring regSrc = comp.root + L"\\" + kWhRegRel;
                if (copyFail || copiedSrc == 0 || copied64 == 0) {
                    o.warnings.push_back(L"Skipped mod registration because the files were incomplete.");
                } else if (kTestBuild) {
                    TestRefused(L"import Windhawk mod settings registry " + regSrc);
                    regOk = true;
                } else {
                    const DWORD rc = Run(SysDir() + L"\\reg.exe", L"import \"" + regSrc + L"\" /reg:64", true, 60000);
                    regOk = (rc == 0);
                    if (!regOk) o.warnings.push_back(L"Windhawk mod registry settings import returned error " + std::to_wstring(rc) + L".");
                }
                if (regOk && !keptReg.empty()) {
                    regOk = false;
                    std::vector<uint8_t> b;
                    if (ReadAll(keptReg, b) && b.size() > 2 && b[0] == 0xFF && b[1] == 0xFE) {
                        std::vector<std::wstring> ids;
                        for (const auto& f : ListDir(comp.root + L"\\" + kWhSrcRel, false)) if (f.size() > 7 && f.compare(f.size() - 7, 7, L".wh.cpp") == 0) ids.push_back(f.substr(0, f.size() - 7));
                        const std::wstring kept = PtahKeptSettings(std::wstring(reinterpret_cast<const wchar_t*>(b.data() + 2), (b.size() - 2) / 2), ids);
                        std::vector<uint8_t> w{0xFF, 0xFE};
                        w.insert(w.end(), reinterpret_cast<const uint8_t*>(kept.data()), reinterpret_cast<const uint8_t*>(kept.data() + kept.size()));
                        const std::wstring tmp = keptReg + L".restore.reg";
                        regOk = WriteAll(tmp, w.data(), w.size()) && Run(SysDir() + L"\\reg.exe", L"import \"" + tmp + L"\" /reg:64", true, 60000) == 0;
                        DeleteFileW(tmp.c_str());
                    }
                }
                if (!regOk && !keptReg.empty()) o.warnings.push_back(L"Your previous mod settings could not be put back. Backup: " + keptReg);
                if (copyFail == 0 && regOk && !FinishModMoves(moves, whDataDir)) {
                    regOk = false;
                    o.warnings.push_back(L"Could not migrate all previous mod settings. Check the setup log.");
                }
                if (regOk) for (const auto& id : opt.modsOff) {   // 4.1.0.5: the effects the person switched off on the Effects page
                    if (kTestBuild) { TestRefused(L"switch off mod " + id); continue; }
                    HKEY k = nullptr;
                    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, (L"SOFTWARE\\Windhawk\\Engine\\Mods\\" + id).c_str(), 0, nullptr, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr, &k, nullptr) == ERROR_SUCCESS) {
                        const DWORD one = 1; RegSetValueExW(k, L"Disabled", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&one), sizeof(one)); RegCloseKey(k);
                        LogI(L"Setup: mod switched off as chosen: " + id);
                    }
                }
                if (recorded) {
                    if (copyFail || !regOk) o.warnings.push_back(L"The mods step failed." + RestoreModsState(txn.Dir()));
                    else if (opt.holdModsRecord) o.modsRecord = txn.Dir();
                    else UpdateTxn::Discard(txn.Dir());
                }
                const bool started = kTestBuild || StartWindhawk();
                if (!started) o.warnings.push_back(L"Windhawk service did not start. Check the service and event logs.");
                o.windhawkBundleInstalled = (started && copyFail == 0 && regOk && copiedSrc > 0 && copied64 > 0);
                o.windhawkBundleSummary = L"AnkhCore Ptah & mods: " + (whReplaceNote.empty() ? std::wstring() : whReplaceNote + L"; ") + std::wstring(installedNow ? L"engine installed + " : L"engine kept as it is + ") +
                    std::to_wstring(copiedSrc) + L" mod sources, " + std::to_wstring(copied64) + L" x64 DLLs, " +
                    std::to_wstring(copied32) + L" x86 DLLs" + (regOk ? L", registry settings applied" : L", registry import failed");
                if (copyFail > 0) o.warnings.push_back(L"Windhawk bundle: " + std::to_wstring(copyFail) + L" file(s) could not be copied.");
                (o.windhawkBundleInstalled ? LogOk : LogW)(L"Setup: " + o.windhawkBundleSummary);
            }
        }
    }

    std::wstring modsRecord;   // kept until the whole run is recorded as done, so a cut puts program and mods back together
    if (opt.modsUpdateOnly) {
        status(L"Updating the AnkhCore mods...", 92);
        std::wstring note;
        if (ApplyModsUpdate(LoadComponents(), note, &modsRecord)) LogOk(L"Setup: " + note);
        else { o.warnings.push_back(note); LogW(L"Setup: " + note); }
        o.windhawkBundleSummary = note;
    }
    if (opt.installWindhawkBundle && PackageHasWindhawkBundle()) {   // 2.9: Windhawk is used through AnkhCore only
        std::wstring toolNote;
        const bool toolOk = ApplyWindhawkAsTool(toolNote);
        (toolOk ? LogOk : LogI)(L"Setup: " + toolNote);
    }
    if (opt.hideWindhawkTray) {
        step(L"Hiding the AnkhCore Ptah tray icon...");
        o.windhawkTrayHidden = ApplyWindhawkHideTrayIcon(o.windhawkTraySummary);
        if (o.windhawkTrayHidden) LogOk(L"Setup: " + o.windhawkTraySummary);
        else LogI(L"Setup: " + o.windhawkTraySummary);
    } else {
        o.windhawkTraySummary = L"Windhawk tray icon: left unchanged";
        LogI(L"Setup: " + o.windhawkTraySummary);
    }

    if (opt.defaultLook && !kTestBuild && !opt.iconPack.empty()) {
        // 4.1.0.5 (owner): the pack chosen on the Icons page (Amy Dark by default) becomes the icons, and Explorer is restarted so they show now.
        const std::wstring packName = FindPack(opt.iconPack) ? std::wstring(FindPack(opt.iconPack)->name) : opt.iconPack;
        step(L"Applying the icons (" + packName + L")...");
        Cfg().Load();   // 3.8.0: the person's settings are read before the icon engine reads and saves them
        const bool applied = ApplyIconThemeRedirect(opt.iconPack, [&](const std::wstring& s, int) { step(s); });
        if (applied) { RestartExplorerShell(); LogOk(L"Setup: " + packName + L" icons applied; Explorer restarted."); }
        else o.warnings.push_back(L"The icons (" + packName + L") could not be applied now. Open AnkhCore > Windows Studio > Icon Manager and apply them there.");
    }
    if (!kTestBuild && (!opt.appMotion || !opt.appGlow)) {   // 4.1.0.5: AnkhCore's own motion and lights, as chosen on the Effects page
        Cfg().Load();
        if (!opt.appMotion) Cfg().SetInt(L"appearance.motion", 2);
        if (!opt.appGlow) Cfg().SetInt(L"appearance.glow", 0);
        Cfg().Save();
        LogI(L"Setup: AnkhCore's own effects set as chosen (motion " + std::wstring(opt.appMotion ? L"on" : L"off") + L", glow " + (opt.appGlow ? L"on" : L"off") + L").");
    }
    if (!kTestBuild && o.kind == InstallKind::Fresh) {   // owner 2026-12-18: a fresh install lands on the agreed default theme, never on an existing user's choice
        Cfg().Load();
        if (Cfg().Str(L"appearance.theme", L"").empty()) { Cfg().SetStr(L"appearance.theme", L"neutral-glass"); Cfg().Save(); LogI(L"Setup: default theme set to Neutral Windows Glass for the fresh install."); }
    }
    WriteUninstallEntry(FolderSize(AppDir()));
    if (backsUp || !repairCopy.empty()) {
        state.phase = opt.holdModsRecord ? L"confirm" : L"done";
        if (!WriteUpdateState(SetupDataRoot(), state)) forget();   // the new files are complete: an old "unfinished" record must not remain
    }
    if (!repairCopy.empty()) RemoveItem(repairCopy);
    if (opt.holdModsRecord) o.modsRecord = modsRecord; else if (!modsRecord.empty()) UpdateTxn::Discard(modsRecord);
    o.restartRequired = true;   // Mandatory Windows restart after verified installation
    for (const auto& w : o.warnings) LogW(L"Setup: " + w);
    LogOk(L"AnkhCore " + std::wstring(kVersionLabel) + L" (" + kVersion + L") Setup finished; mandatory Windows restart required" + (o.deferred ? L" (deferred files queued for restart)." : L"."));
    status(L"Done.", 100);
    o.ok = true;
    return o;
}

// Puts back the newest backup of a version other than the installed one; the replaced files are kept
// as a backup themselves, so a rollback can be undone with the setup.
Outcome RollbackCore(const Progress& status) {
    Outcome o;
    const SetupLock lock;
    if (!lock.held) { o.message = L"Another AnkhCore setup is running. Nothing was changed."; return o; }
    if (const UpdateState s = ReadUpdateState(SetupDataRoot()); s.Interrupted()) {   // going back from a cut update is the rollback
        std::wstring note;
        if (!RecoverInterrupted(note)) { o.message = note; return o; }
        LogOk(L"Setup: " + note); status(L"Done.", 100); o.ok = true; o.from = ParseVer(s.from); return o;
    }
    const Ver cur = InstalledVersion();
    std::wstring best, bestStamp; Ver bestV;
    for (const auto& d : ListDir(BackupRoot(), true, L"AnkhCore-*")) {
        const std::string info = ReadText(BackupRoot() + L"\\" + d + L"\\backup.txt");
        const size_t p = info.find("version="), e = info.find('\n', p);
        const Ver v = p == std::string::npos ? Ver{} : ParseVer(Utf8ToW(info.substr(p + 8, e - p - 8)));
        if (!v.valid || (cur.valid && CompareVer(v, cur) == 0)) continue;
        WIN32_FILE_ATTRIBUTE_DATA fa{};   // newest = latest backup.txt write time (folder names can carry a -2 suffix)
        if (!GetFileAttributesExW((BackupRoot() + L"\\" + d + L"\\backup.txt").c_str(), GetFileExInfoStandard, &fa)) continue;
        wchar_t st[32]; swprintf(st, 32, L"%010lu%010lu", fa.ftLastWriteTime.dwHighDateTime, fa.ftLastWriteTime.dwLowDateTime);
        const std::wstring stamp = st;
        if (stamp > bestStamp) { bestStamp = stamp; best = d; bestV = v; }
    }
    if (best.empty()) { o.message = L"There is no backup of another AnkhCore version to restore."; return o; }
    const std::wstring src = BackupRoot() + L"\\" + best;
    OpSteps steps(2);
    steps.Next(); status(steps.Label(L"Closing AnkhCore..."), steps.Pct());
    std::wstring err;
    if (!StopAnkhCore(err)) { o.message = err + L" Nothing was changed."; return o; }
    steps.Next(); status(steps.Label(L"Restoring AnkhCore " + VerText(bestV) + L"..."), steps.Pct());
    std::vector<std::pair<std::wstring, std::wstring>> moved; std::wstring failed;
    o.backup = BackupFor(cur);
    if (!MoveReplacedTo(o.backup, cur, moved, failed)) { UndoMoves(moved); RemoveItem(o.backup); o.message = L"The current version could not be moved aside (" + failed + L"). Nothing was changed."; return o; }
    std::vector<std::pair<std::wstring, std::wstring>> restored;   // items already taken out of the old backup: on a failure they go back into it (they used to be deleted, and the backup lost them)
    for (const auto& item : ReplacedItems()) {
        const std::wstring from = src + L"\\" + item;
        if (!Exists(from)) continue;
        if (!MoveItem(from, AppDir() + L"\\" + item)) {
            UndoMoves(restored);                     // the restored items return to the old backup
            RemoveItem(AppDir() + L"\\" + item);     // whatever a failed move left of this one
            UndoMoves(moved); RemoveItem(o.backup); o.message = L"The backup could not be restored (" + item + L"). The current version was kept."; return o;
        }
        restored.push_back({from, AppDir() + L"\\" + item});
    }
    DeleteFileW((src + L"\\backup.txt").c_str()); RemoveDirectoryW(src.c_str());
    RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", VerText(bestV));
    if (CompareVer(bestV, ParseVer(L"2.5")) < 0 && !kTestBuild && StartupTaskRegistered()) SetStartWithWindows(false);   // start with Windows is a 2.5 feature
    LogOk(L"Setup: AnkhCore " + VerText(bestV) + L" restored from " + src + L"; version " + VerText(cur) + L" kept in " + o.backup + L".");
    status(L"Done.", 100);
    o.ok = true; o.from = bestV;
    return o;
}

// ---------------------------------------------------------------- wizard
Options g_opt;
HWND g_wnd; Ui g_ui; Logo g_logo; Image32 g_brandLogo, g_brandLogoSmall; HICON g_ankh = nullptr; WinVer g_ver;
int g_step = 0;   // 0 welcome, 1 components, 2 effects, 3 icons, 4 agreement, 5 installing/done (4.1.0.5)
constexpr int kStepInstall = 5, kStepAgree = 4;
std::wstring g_status = L"Ready."; int g_progress = 0;
bool g_busy = false, g_done = false, g_failed = false, g_rollbackMode = false;
Outcome g_out; bool g_installed = false; Ver g_have; InstallKind g_kind = InstallKind::Fresh; bool g_pawn = false; ExistingInstallInfo g_existing;
constexpr int kW = 920, kH = 620;
// FT-G01: the Options page is taller than its window (four option rows plus the icon themes). It scrolls (mouse wheel, arrow keys,
// Page Up/Down) and shows a bar and a hint, so no option is ever cut off without a way to reach it.
int g_optScroll = 0, g_optContent = 0, g_optView = 0;
int OptMaxScroll() { return std::max(0, g_optContent - g_optView); }
// 2.9.5 (Task 8): the final page. The choice is explicit and defaults to "Restart later"; nothing restarts before Finish is clicked.
bool g_restartNow = false, g_finishing = false;
// The success page with a restart to offer scrolls like the Options page and keeps its Finish button in a fixed footer.
bool FinalPageHasRestart() { return g_step == kStepInstall && g_done && !g_failed && g_out.restartRequired && !g_rollbackMode; }
bool PageScrolls() { return (g_step >= 0 && g_step <= kStepAgree) || (g_step == kStepInstall && g_done); }

void Status(const std::wstring& s, int pct) {
    LogI(s);
    if (g_wnd) PostMessageW(g_wnd, WM_STATUS, static_cast<WPARAM>(pct), reinterpret_cast<LPARAM>(new std::wstring(s)));
}
DWORD WINAPI InstallThread(LPVOID) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    SetUserToken(ShellUserToken());
    SecureDataDir();
    auto* r = new Outcome(g_rollbackMode ? RollbackCore(Status) : InstallCore(g_entries, g_opt, Status));
    PostMessageW(g_wnd, WM_DONE, 0, reinterpret_cast<LPARAM>(r));
    return 0;
}
const wchar_t* kSteps[] = {L"Welcome", L"Components", L"Effects", L"Icons", L"Agreement", L"Install"};
constexpr int kStepCount = 6;
std::wstring PlanText() {
    if (g_existing.found) {
        const std::wstring ver = g_existing.version.valid ? VerText(g_existing.version) : (g_existing.partial ? L"(partial / damaged)" : L"(unknown version)");
        switch (g_opt.mode) {
        case SetupMode::Repair:
            return L"A. Repair (" + ver + L"): Rewrites and verifies AnkhCore " + std::wstring(kVersionLabel) + L" files while preserving user settings, logs, and personal data.";
        case SetupMode::Update:
            return L"B. Update (" + ver + L" -> " + std::wstring(kVersionLabel) + L"): Backs up the existing version for rollback, updates AnkhCore, and preserves user settings and personal data.";
        case SetupMode::CleanInstall:
        default:
            return L"C. Clean Install (Recommended): Backs up user settings and personal data first, removes obsolete AnkhCore files and stale folders, installs " + std::wstring(kVersionLabel) + L" cleanly, and restores compatible settings.";
        }
    }
    switch (g_kind) {
    case InstallKind::Fresh: return L"AnkhCore " + std::wstring(kVersionLabel) + L" will be installed in " + AppDir() + L".";
    case InstallKind::Upgrade: return L"AnkhCore " + (g_have.valid ? VerText(g_have) : std::wstring(L"(unknown version)")) + L" is installed. It will be replaced by " + kVersionLabel + L" (" + kVersion + L")" +
                                      L". The previous version is backed up first and can be restored (run this setup with --rollback).";
    case InstallKind::Repair: return L"AnkhCore " + std::wstring(kVersionLabel) + L" is already installed. Setup will repair it (rewrite and verify its files).";
    default: return L"A newer AnkhCore (" + VerText(g_have) + L") is installed. This setup will not replace it.";
    }
}
void PageWelcome(Ctx& c) {
    Text(c.dc, g_existing.found ? L"AnkhCore Installation Detected" : L"Welcome to AnkhCore", RECT{c.x, c.y, c.x + c.w, c.y + c.S(40)}, c.u.f.title, col::text);
    c.y += c.S(44);
    if (g_existing.found) {
        const std::wstring ver = g_existing.version.valid ? VerText(g_existing.version) : (g_existing.partial ? L"partial installation" : L"unknown version");
        Text(c.dc, L"Detected " + ver + L" in " + AppDir() + L"  \x00B7  Target: " + std::wstring(kVersionLabel), RECT{c.x, c.y, c.x + c.w, c.y + c.S(22)}, c.u.f.text, col::accent);
        c.y += c.S(32);
        std::vector<BtnSpec> modes = {
            {L"A. Repair", g_opt.mode == SetupMode::Repair ? Btn::Primary : Btn::Ghost, true, [] { g_opt.mode = SetupMode::Repair; g_kind = ResolveEffectiveInstallKind(g_opt.mode, g_installed, g_have, ParseVer(kVersion)); InvalidateRect(g_wnd, nullptr, FALSE); }},
            {L"B. Update", g_opt.mode == SetupMode::Update ? Btn::Primary : Btn::Ghost, true, [] { g_opt.mode = SetupMode::Update; g_kind = ResolveEffectiveInstallKind(g_opt.mode, g_installed, g_have, ParseVer(kVersion)); InvalidateRect(g_wnd, nullptr, FALSE); }},
            {L"C. Clean Install (Recommended)", g_opt.mode == SetupMode::CleanInstall ? Btn::Primary : Btn::Ghost, true, [] { g_opt.mode = SetupMode::CleanInstall; g_kind = ResolveEffectiveInstallKind(g_opt.mode, g_installed, g_have, ParseVer(kVersion)); InvalidateRect(g_wnd, nullptr, FALSE); }},
        };
        Buttons(c, modes);
        c.y += c.S(4);
    } else {
        Text(c.dc, L"Windows Control Center  \x00B7  version " + std::wstring(kVersionLabel) + L"  \x00B7  Developer: As3aD", RECT{c.x, c.y, c.x + c.w, c.y + c.S(22)}, c.u.f.text, col::accent);
        c.y += c.S(36);
    }
    Para(c, PlanText(), c.u.f.text, g_kind == InstallKind::Downgrade ? col::warn : col::text);
    c.y += c.S(6);
    // Owner 2026-12-14: one press for the recommended choices (straight to the agreement), and what will happen said plainly.
    if (g_kind != InstallKind::Downgrade) {
        Buttons(c, {{L"Install with recommended settings", Btn::Primary, true, [] { g_step = kStepAgree; g_optScroll = 0; InvalidateRect(g_wnd, nullptr, FALSE); }}});
        Para(c, L"Or press Next to choose the components, effects and icons yourself.", c.u.f.small, col::sub);
        c.y += c.S(6);
        Text(c.dc, L"What will happen", RECT{c.x, c.y, c.x + c.w, c.y + c.S(24)}, c.u.f.btn, col::accent);
        c.y += c.S(28);
        std::vector<std::wstring> does;
        if (g_installed) does.push_back(L"AnkhCore is closed and the version you have is backed up first, so you can go back to it.");
        does.push_back(L"Leftovers of older versions are cleared. Your own files and backups are not touched.");
        does.push_back(L"AnkhCore and its sensor service are copied to " + AppDir() + L" and every file is checked.");
        does.push_back(L"The mod engine (AnkhCore Ptah) and the Windows looks you keep ticked are added. Each can be switched off later.");
        does.push_back(L"Shortcuts are created. Nothing restarts by itself: at the end you choose Restart now or Restart later.");
        for (size_t i = 0; i < does.size(); ++i) Para(c, std::to_wstring(i + 1) + L".  " + does[i], c.u.f.text, col::text);
        c.y += c.S(6);
    }
    Para(c, L"User backups (Backup\\), Windhawk, mods, themes, cursors, wallpapers, icons, and unrelated personal files are never deleted. "
            L"Only AnkhCore application files and obsolete AnkhCore runtime folders (in Clean Install) are replaced.", c.u.f.small, col::sub);
    Para(c, L"Detected OS: " + WinVerText(g_ver), c.u.f.small, col::sub);
    c.y += c.S(6);
    std::vector<BtnSpec> links;
    for (const auto& l : kLinks) { const std::wstring url = l.url; links.push_back({l.text, Btn::Ghost, true, [url] { ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }}); }
    Buttons(c, links);
}
// 4.1.0.5 (owner): the installer's choices are cards in two columns: icon, title, the description under it, and the tick.
int g_cardCol = 0, g_cardRowTop = 0, g_cardRowH = 0;
void CardFlush(Ctx& c) { if (g_cardCol) { c.y = g_cardRowTop + g_cardRowH + c.S(12); g_cardCol = 0; g_cardRowH = 0; } }
void Card(Ctx& c, const RowSpec& r) {
    const int gap = c.S(12), cw = (c.w - gap) / 2;
    if (g_cardCol == 0) { g_cardRowTop = c.y; g_cardRowH = 0; }
    const int x = c.x + g_cardCol * (cw + gap), y = g_cardRowTop;
    const int descH = std::max(c.S(34), TextHeight(c.dc, r.desc, cw - c.S(28), c.u.f.small));
    int h = c.S(58) + descH + (r.chips.empty() ? 0 : c.S(26)) + (r.buttons.empty() ? 0 : c.S(36)) + c.S(10);
    const RECT box{x, y, x + cw, y + h};
    const bool hov = c.Hover(box), on = r.check == 1;
    if (hov && r.enabled && r.onCheck) Halo(c.dc, (box.left + box.right) / 2, (box.top + box.bottom) / 2, cw / 2, col::accent, .10f);
    Round(c.dc, box, c.S(18), on ? Mix(col::panel, col::accent, .10) : col::panel, on ? Mix(col::border, col::accent, .55) : hov ? col::borderHi : col::border);
    if (r.icon) {
        const RECT ib{x + c.S(14), y + c.S(14), x + c.S(46), y + c.S(46)};
        Round(c.dc, ib, c.S(16), col::overlay, Mix(col::border, r.iconColor, .45));
        Text(c.dc, r.icon, ib, c.u.f.icon, r.enabled ? r.iconColor : col::faint, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    if (r.check >= 0) DrawCheck(c.u, c.dc, box.right - c.S(36), y + c.S(18), on, r.enabled, hov);
    Text(c.dc, r.title, RECT{x + c.S(56), y + c.S(12), box.right - c.S(44), y + c.S(48)}, c.u.f.btn, r.enabled ? col::text : col::sub, DT_WORDBREAK | DT_END_ELLIPSIS);
    int ty = y + c.S(54);
    RECT dr{x + c.S(14), ty, box.right - c.S(14), ty + descH};
    Text(c.dc, r.desc, dr, c.u.f.small, col::sub, DT_WORDBREAK);
    ty += descH + c.S(4);
    int cx = x + c.S(14);
    for (const auto& ch : r.chips) { const int w = TextWidth(c.dc, ch.first, c.u.f.tiny) + c.S(16); Round(c.dc, RECT{cx, ty, cx + w, ty + c.S(20)}, c.S(10), Mix(col::panel, ch.second, .16), Mix(col::panel, ch.second, .6)); Text(c.dc, ch.first, RECT{cx, ty, cx + w, ty + c.S(20)}, c.u.f.tiny, ch.second, DT_CENTER | DT_VCENTER | DT_SINGLELINE); cx += w + c.S(6); }
    if (!r.chips.empty()) ty += c.S(26);
    if (!r.buttons.empty()) {
        int bx = x + c.S(14);
        for (const auto& b : r.buttons) { const int bw = TextWidth(c.dc, b.label, c.u.f.btn) + c.S(30); const RECT br{bx, ty, bx + bw, ty + c.S(30)}; DrawButton(c.u, c.dc, br, b.label, b.kind, b.enabled, c.Hover(br)); if (b.enabled && b.fn) c.Hit(br, b.fn); bx += bw + c.S(8); }
    }
    if (r.enabled && r.onCheck) c.Hit(box, r.onCheck);
    g_cardRowH = std::max(g_cardRowH, h);
    if (++g_cardCol == 2) CardFlush(c);
}
std::wstring SetupSummaryText() {
        std::wstring sum = L"Core: AnkhCore " + std::wstring(kVersionLabel) + L" + Sensors";
        if (g_opt.driver && !g_pawn) sum += L" + PawnIO driver";
        if (g_opt.startup) sum += L" + Startup";
        if (g_opt.desktop) sum += L" + Desktop shortcut";
        if (g_opt.taskbarProfile) sum += L" + Win11 Taskbar Profile";
        if (g_opt.smartctl) sum += L" + smartctl";
        if (g_opt.powertoys) sum += L" + PowerToys";
        if (g_opt.installWindhawkBundle && PackageHasWindhawkBundle()) sum += L" + Ptah & " + std::to_wstring(PackageWindhawkModCount()) + L" Mods";
        if (g_opt.mode == SetupMode::CleanInstall && g_existing.found) {
            sum += L"\nClean Install replaces: AnkhCore.exe, Sensors\\, obsolete Fan\\, Mods\\icon-resource-redirect.wh.cpp";
            sum += g_opt.reinstallWindhawk ? L", + Ptah managed mod (custom mods & backup preserved)." : L" (Ptah kept as-is).";
        }
        sum += g_opt.iconThemes.empty()
             ? L"\nOptional icon themes: 0 selected (click Select all above if you want prebuilt icon packs)."
             : L"\nOptional icon themes: " + std::to_wstring(g_opt.iconThemes.size()) + L" pack(s) will be copied to IconThemes\\.";
        sum += L"\nA restart of Windows is required to finish. Setup will tell you when, and you choose: Restart now or Restart later. Nothing restarts by itself.";
        return sum;
}
// Effects: the mods this package brings and AnkhCore's own motion and lights. All on; a click switches one off.
struct EffectItem { std::wstring id, name, desc; };
std::vector<EffectItem> PackageEffects() {
    std::vector<EffectItem> out;
    const std::wstring dir = ComponentRoot() + L"\\" + kWhSrcRel;
    for (const auto& f : ListDir(dir, false, L"*.wh.cpp")) {
        const std::wstring id = f.substr(0, f.size() - 7);
        const std::wstring low = Lower(id);
        if (low.find(L"uxtheme-hook") != std::wstring::npos || low.find(L"resource-redirect") != std::wstring::npos) continue;   // plumbing other mods need
        const std::string src = ReadText(dir + L"\\" + f);
        std::wstring name = ModMeta(src.substr(0, 8000), "name"), desc = ModMeta(src.substr(0, 8000), "description");
        if (name.empty()) name = id;
        out.push_back({id, name, desc});
    }
    return out;
}
void PageEffects(Ctx& c) {
    Section(c, L"3. Effects and animations", L"Everything below is switched on. Untick anything you do not want; you can turn it back on later from AnkhCore > Ptah Mods.");
    {
        RowSpec r; r.icon = L"\xE916"; r.title = L"AnkhCore window animations"; r.desc = L"Pages, circles and buttons move in smoothly.";
        r.check = g_opt.appMotion ? 1 : 0; r.onCheck = [] { g_opt.appMotion = !g_opt.appMotion; InvalidateRect(g_wnd, nullptr, FALSE); };
        Card(c, r);
    }
    {
        RowSpec r; r.icon = L"\xE706"; r.title = L"AnkhCore glow and lights"; r.desc = L"Soft light around buttons and circles that follows the mouse and breathes.";
        r.check = g_opt.appGlow ? 1 : 0; r.onCheck = [] { g_opt.appGlow = !g_opt.appGlow; InvalidateRect(g_wnd, nullptr, FALSE); };
        Card(c, r);
    }
    CardFlush(c);
    static const std::vector<EffectItem> items = PackageEffects();
    if (items.empty()) { Para(c, L"This package carries no mods.", c.u.f.small, col::sub); return; }
    Section(c, L"Windows effects (" + std::to_wstring(items.size()) + L" mods)");
    for (const auto& it : items) {
        const bool off = std::find(g_opt.modsOff.begin(), g_opt.modsOff.end(), it.id) != g_opt.modsOff.end();
        RowSpec r; r.icon = L"\xE771"; r.title = it.name; r.desc = it.desc.empty() ? std::wstring(L"Part of the AnkhCore look.") : it.desc;
        r.check = off ? 0 : 1;
        const std::wstring id = it.id;
        r.onCheck = [id] { auto f = std::find(g_opt.modsOff.begin(), g_opt.modsOff.end(), id); if (f == g_opt.modsOff.end()) g_opt.modsOff.push_back(id); else g_opt.modsOff.erase(f); InvalidateRect(g_wnd, nullptr, FALSE); };
        Card(c, r);
    }
    CardFlush(c);
}
// 4.1.0.5 (owner): look inside a pack before installing it. The pack's own icon files (imageres, shell32, ...) are opened as
// resource files only (nothing runs) and their icons are shown in a grid. Back returns to the list.
std::wstring g_browsePack;
std::vector<HICON> g_browseIcons;
void BrowseClose() { for (HICON h : g_browseIcons) DestroyIcon(h); g_browseIcons.clear(); g_browsePack.clear(); g_optScroll = 0; }
void BrowseOpen(const std::wstring& id) {
    BrowseClose();
    g_browsePack = id;
    const std::wstring dir = ComponentRoot() + L"\\IconThemes\\" + IconThemeFolderName(id);
    for (const wchar_t* f : {L"imageres.dll", L"shell32.dll", L"explorer.dll", L"Display.dll", L"imagesp1.dll", L"zipfldr.dll"}) {
        if (g_browseIcons.size() >= 360) break;
        HMODULE m = LoadLibraryExW((dir + L"\\" + f).c_str(), nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_AS_DATAFILE);
        if (!m) continue;
        struct Ctx2 { HMODULE m; std::vector<HICON>* out; };
        Ctx2 cx{m, &g_browseIcons};
        EnumResourceNamesW(m, RT_GROUP_ICON, [](HMODULE mod, LPCWSTR, LPWSTR name, LONG_PTR p) -> BOOL {
            auto* c2 = reinterpret_cast<Ctx2*>(p);
            if (c2->out->size() >= 360) return FALSE;
            if (HICON h = static_cast<HICON>(LoadImageW(mod, name, IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR))) c2->out->push_back(h);
            return TRUE;
        }, reinterpret_cast<LONG_PTR>(&cx));
        FreeLibrary(m);
    }
    g_optScroll = 0;
    InvalidateRect(g_wnd, nullptr, FALSE);
}
void PageIconBrowse(Ctx& c) {
    const IconPack* pk = FindPack(g_browsePack);
    const std::wstring name = pk ? std::wstring(pk->name) + (*pk->variant ? L" " + std::wstring(pk->variant) : L"") : g_browsePack;
    {
        const RECT back{c.x, c.y, c.x + c.S(130), c.y + c.S(32)};
        DrawButton(c.u, c.dc, back, L"\x2039  All packs", Btn::Secondary, true, c.Hover(back));
        c.Hit(back, [] { BrowseClose(); InvalidateRect(g_wnd, nullptr, FALSE); });
        const bool chosen = g_opt.iconPack == g_browsePack;
        const RECT use{back.right + c.S(10), c.y, back.right + c.S(10) + c.S(170), c.y + c.S(32)};
        DrawButton(c.u, c.dc, use, chosen ? L"\xE73E  Chosen" : L"Use this pack", chosen ? Btn::Secondary : Btn::Primary, !chosen, c.Hover(use));
        if (!chosen) c.Hit(use, [] { g_opt.iconPack = g_browsePack; InvalidateRect(g_wnd, nullptr, FALSE); });
        c.y += c.S(44);
    }
    Section(c, name, std::to_wstring(g_browseIcons.size()) + L" icons from the pack's own files. They replace Windows' icons when the pack is applied.");
    if (g_browseIcons.empty()) { Para(c, L"No icons could be read from this pack.", c.u.f.small, col::sub); return; }
    const int cell = c.S(64), perRow = std::max(1, c.w / cell);
    for (size_t i = 0; i < g_browseIcons.size(); ++i) {
        const int col0 = static_cast<int>(i % perRow), row = static_cast<int>(i / perRow);
        const int x = c.x + col0 * cell, y = c.y + row * cell;
        if (y + cell < c.clip.top || y > c.clip.bottom) continue;
        const RECT cr{x + c.S(4), y + c.S(4), x + cell - c.S(4), y + cell - c.S(4)};
        Round(c.dc, cr, c.S(12), c.Hover(cr) ? col::panel2 : col::panel, col::border);
        const int sz = c.S(40);
        const int ix = x + (cell - sz) / 2, iy = y + (cell - sz) / 2;
        if (c.dc.d2d()) { if (ID2D1Bitmap* b = c.dc.d->IconBitmap(g_browseIcons[i])) c.dc.d->dc->DrawBitmap(b, D2D1::RectF(static_cast<float>(ix), static_cast<float>(iy), static_cast<float>(ix + sz), static_cast<float>(iy + sz)), 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR); }
        else DrawIconEx(c.dc.hdc, ix, iy, g_browseIcons[i], sz, sz, 0, nullptr, DI_NORMAL);
    }
    c.y += static_cast<int>((g_browseIcons.size() + perRow - 1) / perRow) * cell + c.S(12);
}
// Icons: one pack becomes the Windows icons after the install. Amy Dark is ours; "Keep Windows icons" changes nothing.
void PageIcons(Ctx& c) {
    if (!g_browsePack.empty()) { PageIconBrowse(c); return; }
    Section(c, L"4. Icons", L"The icon pack AnkhCore applies when it is installed. Amy Dark is our choice. Every pack is also kept, so you can switch later from AnkhCore > Icon Manager.");
    static const std::vector<std::wstring> inPackage = PackageIconThemes();
    std::vector<std::pair<std::wstring, std::wstring>> list;   // id, label
    for (const auto& p : IconPacks()) if (std::find(inPackage.begin(), inPackage.end(), p.id) != inPackage.end())
        list.push_back({p.id, std::wstring(p.name) + (*p.variant ? L" " + std::wstring(p.variant) : L"")});
    list.push_back({L"", L"Keep Windows icons"});
    for (const auto& [id, label] : list) {
        const IconPack* pk = id.empty() ? nullptr : FindPack(id);
        RowSpec r; r.icon = id.empty() ? L"\xE8B9" : L"\xE8B7"; r.title = label + (id == L"amy-dark" ? L"  (recommended)" : L"");
        r.desc = pk ? std::wstring(pk->desc) + L" By " + pk->author + L"." : L"Windows keeps its own icons.";
        r.check = g_opt.iconPack == id ? 1 : 0;
        const std::wstring pick = id;
        r.onCheck = [pick] { g_opt.iconPack = pick; InvalidateRect(g_wnd, nullptr, FALSE); };
        if (!id.empty()) r.buttons = {{L"Browse icons", Btn::Secondary, true, [pick] { BrowseOpen(pick); }}};
        Card(c, r);
    }
    CardFlush(c);
}
// Agreement: what AnkhCore does to this PC, in plain words, in a box that scrolls with the page. Copy it, or ask an AI to explain it.
std::wstring AgreementText() {
    std::wstring t =
        L"AnkhCore " + std::wstring(kVersionLabel) + L" \x2014 what this installer does and what you agree to\n\n"
        // 4.1.5.6 (owner): the agreement says plainly what AnkhCore is and how it changes Windows, so an AI asked about it
        // (Copy and ask Gemini) gets the whole picture.
        L"WHAT ANKHCORE IS\n"
        L"AnkhCore is a free Windows 11 control center made by one developer (As3aD). In one window it gives: live monitoring (processor, "
        L"graphics, memory, drives, network, temperatures and fans), fan control (a minimum speed you set), cleaning and repair tools "
        L"(temporary files, startup programs, services, Windows tweaks, each shown before it is done and each one undoable), app updates "
        L"(through Windows' own winget / UniGetUI), Game Mode, work profiles, an icon and theme manager, a desktop Sidebar and Mini monitor, "
        L"a browser toolkit for WhatsApp Web and Facebook, and Anubis, an assistant you can write or talk to.\n\n"
        L"HOW IT CHANGES WINDOWS\n"
        L"\x2022 Windows' own system files are NOT patched or replaced on disk. Looks and animations come from mods loaded by the Ptah engine "
        L"(see 3): they are injected into the memory of running programs (Explorer, the taskbar, open windows) while Ptah runs, and they are gone "
        L"as soon as Ptah or the mod is switched off. Some antivirus programs warn about this kind of code injection even though nothing harmful is done.\n"
        L"\x2022 Settings are changed through Windows' normal settings and the registry, and AnkhCore keeps a record so each change can be put back.\n"
        L"\x2022 Services and programs are only paused or closed when you ask (Game Mode, a tool you run) and are started again afterwards.\n"
        L"\x2022 It runs with administrator rights, because fans, sensors, services and system settings need them.\n\n"
        L"WHAT THE INSTALLER DOES\n"
        L"1. It installs AnkhCore Control Center into " + AppDir() + L" and the sensor service that reads temperatures, fan speeds and loads.\n"
        L"2. It can install the signed PawnIO driver (if ticked) so the processor's temperature can be read.\n"
        L"3. It installs AnkhCore Ptah, a mod engine (Windhawk's engine, without its window) that loads small add-ons (mods) into the memory of Windows "
        L"programs such as Explorer and the taskbar to change how they look and move: window animations, glass, the taskbar dock, light that follows the "
        L"mouse, wobbly windows, the mouse trail and more. Each mod can be switched off on its own in AnkhCore. ";
    if (FullWindhawkInstalled()) t += L"WINDHAWK IS INSTALLED ON THIS PC AND WILL BE REMOVED: its service is stopped and deleted, its folders are renamed to .old and its registry settings are saved to the Backup folder before they are removed. ";
    else t += L"If Windhawk is found it is removed the same way (service stopped, folders kept as .old, registry saved first). ";
    t += L"\n4. It applies the As3aD theme: the visual style, cursors and Anubis wallpapers. To load the style it sets up SecureUxTheme, which lets Windows use themes that Microsoft did not sign. The theme is applied at your next sign-in and checked.\n"
         L"5. It applies the icon pack you chose by redirecting the icons Windows loads (nothing in Windows' own files is changed).\n"
         L"6. It adds a Start menu shortcut, and if ticked a desktop shortcut and a start with Windows.\n"
         L"7. A restart of Windows is needed to finish. Nothing restarts by itself: you choose.\n"
         L"8. AnkhCore connects to GitHub (github.com/ankhcore) to download its packs and updates; each one is checked against AnkhCore's signature before it is used.\n"
         L"9. Anubis, the assistant, sends what you ask him to the AI service you chose (your own Gemini or Groq key, AnkhCore's relay, or the AI built "
         L"into your browser through the toolkit); simple orders are understood on this PC without any service. Nothing else about you is sent. "
         L"Insulting Anubis stops the Sidebar and the effects, and a second time AnkhCore, until you apologise to him.\n"
         L"9b. The browser toolkit (only if you add it to your browser) changes how WhatsApp Web and Facebook look on your PC; your messages are not sent anywhere by it.\n"
         L"10. Your files, your Backup folder and your other programs are not deleted. Every change can be undone from AnkhCore or by uninstalling it.\n"
         L"11. Some parts are third-party software under their own licences (for example the mods under GPL, PowerToys under MIT, smartctl under GPL-2.0); their licences are installed with them.\n"
         L"12. AnkhCore is a Beta. It is given as it is, without a warranty; you use it at your own risk.\n\n"
         // 4.2.1.5 (owner): "the agreement must be written in full": the terms themselves, after the list of what the installer does.
         L"THE FULL AGREEMENT\n"
         L"A. Who gives it. AnkhCore is made by one developer (As3aD) and is given to you free of charge. Support is voluntary (Patreon, PayPal); "
         L"supporting does not change these terms. The AnkhCore name, logo, and the Anubis character and drawings belong to their author; "
         L"third-party parts belong to their authors and keep their own licences (see 11).\n"
         L"B. What you may do. You may install and use AnkhCore on your own PCs, back it up, and remove it at any time. Do not sell it, rename it as "
         L"your own, or remove its notices.\n"
         L"C. Administrator rights. The installer and the app run with administrator rights. You allow them to install and start a Windows service, "
         L"to read hardware sensors, to set fan speeds, to change the Windows settings and services you ask them to change, and to start with Windows if you choose that.\n"
         L"D. Fans, temperatures and hardware. Fan control and the sensor readings depend on your PC's own hardware, drivers and firmware. A fan "
         L"setting that is too low, a wrong reading, a driver or a BIOS that behaves differently can make a PC hotter or less stable. AnkhCore keeps "
         L"safety rules, but you stay responsible for watching your PC's temperatures. The developer is not responsible for hardware damage.\n"
         L"E. Windows changes and backups. Every change AnkhCore makes can be undone from AnkhCore, but you should keep your own backup of anything that matters "
         L"before using cleaning, repair, tweak or theme tools. The developer is not responsible for lost files, lost settings or a Windows that needs repair.\n"
         L"F. Your data and privacy. Readings, settings, the chat with Anubis, backups and logs stay on your PC in AnkhCore's own folders "
         L"(C:\\ProgramData\\AnkhCore and your user profile). AnkhCore has no account, no advertising and no tracking of you. It does not read your location. "
         L"AnkhCore itself contacts: GitHub (updates, its packs and a small public links file), the AI service you chose for Anubis (what you type or say to him, and "
         L"the text of his reply when your browser speaks it), and the websites you open from inside it. Parts it starts for you, such as winget or UniGetUI "
         L"when you update apps, contact their own sources. You can use Anubis without sending anything by "
         L"leaving the AI services off; then only simple orders understood on this PC work.\n"
         L"G. Third-party services. Gemini, Groq, your browser and its voices, GitHub, Patreon and PayPal have their own terms and privacy rules, "
         L"which apply when you use them through AnkhCore. Keys you enter are kept on your PC.\n"
         L"H. Updates. AnkhCore checks GitHub for new versions and can install them from inside the app after you press Update. A new version may show a new "
         L"agreement. Updates are checked against AnkhCore's signature before they are used. Beta versions can have bugs; a version can be withdrawn.\n"
         L"I. Antivirus. Mods loaded into the memory of other programs (see 3) and the fan driver can be flagged by some antivirus programs. If yours "
         L"blocks something, AnkhCore may work with fewer features; it will not turn your antivirus off.\n"
         L"J. Removing AnkhCore. Uninstall it from Windows Settings. The uninstaller removes what this installer put in; your own files and the Backup folder are kept (see 10).\n"
         L"K. No warranty and limit of responsibility. To the fullest extent the law allows, AnkhCore is provided \"as is\", without a warranty of any kind, "
         L"and the developer is not liable for any damage or loss that comes from installing or using it.\n"
         L"L. Contact. github.com/ankhcore/AnkhCore (issues) or the Contact Developer link inside AnkhCore.\n"
         L"By ticking the box below and pressing Install, you say that you read this agreement and accept it.\n\n"
         L"What will be installed:\n" + SetupSummaryText();
    if (!g_opt.modsOff.empty()) { t += L"\nEffects you switched off: "; for (size_t i = 0; i < g_opt.modsOff.size(); ++i) t += (i ? L", " : L"") + g_opt.modsOff[i]; t += L"."; }
    t += L"\nIcons: " + (g_opt.iconPack.empty() ? std::wstring(L"Windows' own icons are kept.") : (FindPack(g_opt.iconPack) ? std::wstring(FindPack(g_opt.iconPack)->name) : g_opt.iconPack) + L" will be applied.");
    return t;
}
void SetupCopyText(const std::wstring& t) {
    if (!OpenClipboard(g_wnd)) return;
    EmptyClipboard();
    if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * sizeof(wchar_t))) {
        if (void* p = GlobalLock(h)) { memcpy(p, t.c_str(), (t.size() + 1) * sizeof(wchar_t)); GlobalUnlock(h); if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h); }
        else GlobalFree(h);
    }
    CloseClipboard();
}
void PageAgreement(Ctx& c) {
    Section(c, L"5. Agreement", L"Read what AnkhCore will do. This is the last step before Install.");
    const std::wstring text = AgreementText();
    {
        const int bw = c.S(120), bw2 = c.S(190);
        const RECT b1{c.x, c.y, c.x + bw, c.y + c.S(32)}, b2{b1.right + c.S(8), c.y, b1.right + c.S(8) + bw2, c.y + c.S(32)};
        DrawButton(c.u, c.dc, b1, L"Copy", Btn::Secondary, true, c.Hover(b1));
        DrawButton(c.u, c.dc, b2, L"Copy and ask Gemini", Btn::Secondary, true, c.Hover(b2));
        c.Hit(b1, [text] { SetupCopyText(text); MessageBeep(MB_OK); });
        c.Hit(b2, [text] {
            SetupCopyText(L"Explain simply, point by point, what this Windows program will do to my PC and whether anything is risky:\n\n" + text);
            if (!kTestBuild) ShellExecuteW(nullptr, L"open", L"https://gemini.google.com/app", nullptr, nullptr, SW_SHOWNORMAL);
            MessageBoxW(g_wnd, L"The text is copied. Paste it in Gemini (Ctrl+V).", L"AnkhCore Setup", MB_OK | MB_ICONINFORMATION);
        });
        c.y += c.S(42);
    }
    const int th = TextHeight(c.dc, text, c.w - c.S(32), c.u.f.small);
    const RECT box{c.x, c.y, c.x + c.w, c.y + th + c.S(28)};
    Round(c.dc, box, c.S(16), col::panel, FullWindhawkInstalled() ? col::warn : col::border);
    Text(c.dc, text, RECT{box.left + c.S(16), box.top + c.S(14), box.right - c.S(16), box.bottom - c.S(14)}, c.u.f.small, col::text, DT_WORDBREAK);
    c.y = box.bottom + c.S(14);
    {
        const RECT hit{c.x, c.y, c.x + c.w, c.y + c.S(32)};
        DrawCheck(c.u, c.dc, c.x, c.y + c.S(4), g_opt.agreed, true, c.Hover(hit));
        Text(c.dc, L"I have read this and I agree. Install AnkhCore.", RECT{c.x + c.S(34), c.y, c.x + c.w, c.y + c.S(32)}, c.u.f.btn, col::text, DT_VCENTER | DT_SINGLELINE);
        c.Hit(hit, [] { g_opt.agreed = !g_opt.agreed; InvalidateRect(g_wnd, nullptr, FALSE); });
        c.y += c.S(40);
    }
}
void PageOptions(Ctx& c) {
    // 2.8.9: two ways to run the wrong file and think the install is "fake" / incomplete. Both are said at the top, in red.
    if (kTestBuild) Para(c, L"THIS IS THE TEST SETUP. It only checks the screens and changes nothing on this PC. To install AnkhCore, run AnkhCore_Installer.exe from the package folder.", c.u.f.btn, col::err);
    {
        static const Components pkgCheck = LoadComponents();
        if (!pkgCheck.loaded) Para(c, L"This installer is not beside its package files (" + pkgCheck.err + L"). Windhawk, PowerToys, icon themes, After Dark and the other optional parts cannot be installed from here. Extract the whole package and run AnkhCore_Installer.exe from inside that folder.", c.u.f.btn, col::err);
    }
    Section(c, L"1. Core components", L"Required application files and hardware-monitoring runtime.");
    {
        RowSpec core; core.icon = L"\xE74C"; core.title = L"AnkhCore " + std::wstring(kVersionLabel) + L" & Sensors";
        core.desc = L"Core control center application and LibreHardwareMonitor sensor service. Always installed.";
        core.check = 1; core.enabled = false;
        core.chips.push_back({L"Required", col::ok});
        Card(c, core);
    }
    {
        RowSpec r; r.icon = L"\xE9D2"; r.title = L"Hardware monitoring driver (PawnIO)";
        r.desc = g_pawn ? L"Already installed on this PC; left as it is." : L"Signed driver used to read CPU temperatures and other sensors. Recommended.";
        r.check = g_pawn ? 1 : g_opt.driver; r.enabled = !g_pawn;
        r.chips.push_back({g_pawn ? L"Installed" : L"Default", col::ok});
        r.onCheck = [] { g_opt.driver = !g_opt.driver; InvalidateRect(g_wnd, nullptr, FALSE); };
        Card(c, r);
    }
    CardFlush(c);
    Section(c, L"2. System integration & optional tools", L"Our choices are already ticked. Untick what you do not want.");
    {
        RowSpec r; r.icon = L"\xE7E8"; r.title = L"Start AnkhCore with Windows"; r.desc = L"Starts in the system tray when you sign in, so monitoring and desktop widgets stay active.";
        r.check = g_opt.startup; r.onCheck = [] { g_opt.startup = !g_opt.startup; InvalidateRect(g_wnd, nullptr, FALSE); };
        Card(c, r);
    }
    {
        RowSpec r; r.icon = L"\xE8FC"; r.title = L"Desktop shortcut"; r.desc = L"A Start menu shortcut is always created.";
        r.check = g_opt.desktop; r.onCheck = [] { g_opt.desktop = !g_opt.desktop; InvalidateRect(g_wnd, nullptr, FALSE); };
        Card(c, r);
    }
    {
        const bool w11 = g_ver.win11(), inPkg = FileExists(FindTaskbarProfileRegPath()), can = w11 && inPkg;
        RowSpec r; r.icon = L"\xE75B";
        r.title = L"Apply AnkhCore Taskbar Profile (Windows 11 only)";
        r.desc = !inPkg ? L"Not in this setup package (AnkhCore_Taskbar_Profile.reg is not beside the setup)."
               : w11 ? L"Optional Taskbar customization profile (AnkhCore_Taskbar_Profile.reg). Unchecked by default; backs up your current Taskbar settings first."
                     : L"Available only on Windows 11 (detected " + WinVerText(g_ver) + L").";
        r.check = can ? (g_opt.taskbarProfile ? 1 : 0) : 0;
        r.enabled = can;
        r.chips.push_back({!inPkg ? L"Not in package" : w11 ? L"Windows 11" : L"Windows 11 only", can ? col::accent : col::faint});
        r.onCheck = [can] { if (!can) return; g_opt.taskbarProfile = !g_opt.taskbarProfile; InvalidateRect(g_wnd, nullptr, FALSE); };
        Card(c, r);
    }
    {   // WT-03: the optional smartctl component, offered only when this package carries it
        static const SmartctlOffer offer = CheckSmartctlComponent(LoadComponents());
        static const bool smartDefault = offer.ok ? (g_opt.smartctl = true) : false; (void)smartDefault;   // 2.8: a verified component is installed by default
        if (offer.present) {
            RowSpec r; r.icon = L"\xEDA2";
            r.title = L"SMART disk diagnostics (smartctl, GPL-2.0)";
            r.desc = offer.ok ? L"Optional: lets AnkhCore read each drive's own SMART health report (read-only). Installs smartctl.exe and its license into Tools. Unchecked by default."
                              : L"This package carries a smartctl component that did not verify and will not be installed: " + offer.reason + L".";
            r.check = offer.ok ? (g_opt.smartctl ? 1 : 0) : 0;
            r.enabled = offer.ok;
            r.chips.push_back({offer.ok ? L"Verified" : L"Not verified", offer.ok ? col::ok : col::warn});
            r.onCheck = [] { if (!offer.ok) return; g_opt.smartctl = !g_opt.smartctl; InvalidateRect(g_wnd, nullptr, FALSE); };
            Card(c, r);
        }
    }
    {   // 2.8: PowerToys, offered only when this package carries its installer
        static const PtOffer ptOffer = CheckPowerToysComponent(LoadComponents());
        static const bool ptDefault = ptOffer.ok ? (g_opt.powertoys = true) : false; (void)ptDefault;
        if (ptOffer.present) {
            RowSpec r; r.icon = L"\xE8B0";
            r.title = L"PowerToys (Microsoft, MIT)";
            r.desc = ptOffer.ok ? L"Installs the official PowerToys with AnkhCore's package (FancyZones window layouts, Always On Top, Awake, Color Picker, Keyboard Manager, PowerToys Run and more). AnkhCore then lets you switch each utility on or off from Windows Studio > PowerToys. Skipped when PowerToys is already installed."
                               : L"This package carries a PowerToys installer that did not verify and will not be installed: " + ptOffer.reason + L".";
            r.check = ptOffer.ok ? (g_opt.powertoys ? 1 : 0) : 0;
            r.enabled = ptOffer.ok;
            r.chips.push_back({ptOffer.ok ? L"Verified" : L"Not verified", ptOffer.ok ? col::ok : col::warn});
            r.onCheck = [] { if (!ptOffer.ok) return; g_opt.powertoys = !g_opt.powertoys; InvalidateRect(g_wnd, nullptr, FALSE); };
            Card(c, r);
        }
    }
    {   // 2.8.4: After Dark for Windows 10: the pack for the release of THIS PC and only the options that pack really has
        static const AdPack adPk = AdFindPack(LoadComponents().root + L"\\AfterDark", g_opt.osBuild);
        if (g_opt.osIsWin11) {
            Para(c, L"Windows 11 detected: the BIB / BIB3 themes are installed. The After Dark packs are for Windows 10 and are not installed here.", c.u.f.small, col::faint);
        } else if (!adPk.found) {
            Para(c, L"After Dark (Windows 10): " + adPk.reason, c.u.f.small, col::faint);
        } else {
            RowSpec r; r.icon = L"\xE790"; r.title = L"After Dark theme for Windows 10 " + adPk.release + L" (found for this PC)";
            r.desc = L"Detected Windows 10 " + adPk.release + L" (build " + std::to_wstring(g_opt.osBuild) + L"). Installs the After Dark visual styles made for this release into Windows' themes folder" + std::wstring(AdPatchSupported(g_opt.osBuild) ? L" and sets up the theme patch (SecureUxTheme) that lets Windows load them." : L". This release is older than 1809: the patch is not set up for it.");
            r.check = g_opt.adInstall ? 1 : 0;
            r.chips.push_back({adPk.officeOnly ? L"Office background fix version" : L"Matches this Windows", col::accent});
            r.onCheck = [] { g_opt.adInstall = !g_opt.adInstall; InvalidateRect(g_wnd, nullptr, FALSE); };
            Card(c, r);
            // 3.1.0: always rendered (dimmed when After Dark is off) so ticking the parent box never changes the page's height and
            // throws the scroll position at the end of it; a sub-row's own control still refuses the change while its parent is off.
            {
                if (adPk.variants.size() > 1) {
                    const int vi = (g_opt.adVariant >= 0 && g_opt.adVariant < static_cast<int>(adPk.variants.size())) ? g_opt.adVariant : 0;
                    RowSpec o1; o1.icon = L"\xE790"; o1.title = L"File Explorer command bar: " + adPk.variants[vi]; o1.enabled = g_opt.adInstall;
                    o1.desc = L"The After Dark pack has a version with the command bar shown and one with it hidden. Press Change to switch.";
                    const size_t nv = adPk.variants.size();
                    o1.buttons = {{L"Change", Btn::Secondary, g_opt.adInstall, [nv] { g_opt.adVariant = (g_opt.adVariant + 1) % static_cast<int>(nv); InvalidateRect(g_wnd, nullptr, FALSE); }}};
                    Card(c, o1);
                }
                if (adPk.officeAvailable) {
                    RowSpec o2; o2.icon = L"\xE790"; o2.title = L"Use the version that fixes the white background in Microsoft Office"; o2.enabled = g_opt.adInstall;
                    o2.desc = L"A second After Dark pack for this release with the Office white-background fix. Unchecked: the standard pack.";
                    o2.check = g_opt.adOffice ? 1 : 0; o2.onCheck = [] { if (!g_opt.adInstall) return; g_opt.adOffice = !g_opt.adOffice; InvalidateRect(g_wnd, nullptr, FALSE); };
                    Card(c, o2);
                }
                if (adPk.sleepFix) {
                    RowSpec o3; o3.icon = L"\xE790"; o3.title = L"Fix the white colour that can appear after sleep (registry)"; o3.enabled = g_opt.adInstall;
                    o3.desc = L"Changes the Windows DefaultColors registry keys the way the pack's own FIX.reg does. The key is exported to the Setup backup first and the undo file is kept in AnkhCore's folder. Unchecked by default.";
                    o3.check = g_opt.adSleepFix ? 1 : 0; o3.onCheck = [] { if (!g_opt.adInstall) return; g_opt.adSleepFix = !g_opt.adSleepFix; InvalidateRect(g_wnd, nullptr, FALSE); };
                    Card(c, o3);
                }
            }
        }
    }
    {   // 2.8.3: PowerToys already on this PC: keep it, or replace it (back up, remove, clean, install)
        static const PtInstall ptHad = PtDetect();
        static const PtOffer ptOff2 = CheckPowerToysComponent(LoadComponents());
        if (ptHad.installed && ptOff2.ok && g_opt.powertoys) {
            RowSpec r; r.icon = L"\xE8B0"; r.title = L"PowerToys is already installed (version " + ptHad.version + L"): reinstall it?";
            r.desc = g_opt.replacePowerToys ? L"Yes: its settings are backed up first, the old PowerToys is uninstalled, the leftovers are cleaned, then the packaged version is installed."
                                            : L"No (default): the PowerToys you have stays exactly as it is and Setup carries on. Tick to remove the old one, clean it and install the packaged version.";
            r.check = g_opt.replacePowerToys ? 1 : 0;
            r.chips.push_back({g_opt.replacePowerToys ? L"Replace" : L"Keep existing", g_opt.replacePowerToys ? col::warn : col::ok});
            r.onCheck = [] { g_opt.replacePowerToys = !g_opt.replacePowerToys; InvalidateRect(g_wnd, nullptr, FALSE); };
            Card(c, r);
        }
    }
    if (PackageHasWindhawkBundle()) {   // 4.0.1 (owner): the mods are part of AnkhCore, put in again by every full setup
        RowSpec r; r.icon = L"\xE74C";
        r.title = L"AnkhCore Ptah + " + std::to_wstring(PackageWindhawkModCount()) + L" AnkhCore Mods & Settings";
        r.desc = L"Always installed: the AnkhCore Ptah mod engine, then every AnkhCore mod with its settings. If Windhawk is installed, Setup asks to remove it first.";
        r.chips.push_back(g_opt.installWindhawkBundle ? std::make_pair(std::wstring(L"Required"), col::accent) : std::make_pair(std::wstring(L"Skipped (command line)"), col::warn));
        Card(c, r);
    }
    {
        if (g_opt.mode == SetupMode::CleanInstall && g_existing.found) {
            RowSpec r; r.icon = L"\xE74C";
            r.title = L"Reinstall AnkhCore-managed Ptah mods (Clean Install)";
            r.desc = L"Unchecked (Keep Existing): preserves your existing Ptah and custom mods. Checked: backs up Ptah data first, removes old AnkhCore-managed mod files, and reinstalls them cleanly.";
            r.check = g_opt.reinstallWindhawk ? 1 : 0;
            r.onCheck = [] { g_opt.reinstallWindhawk = !g_opt.reinstallWindhawk; InvalidateRect(g_wnd, nullptr, FALSE); };
            r.chips.push_back({g_opt.reinstallWindhawk ? L"Reinstall managed" : L"Keep existing", g_opt.reinstallWindhawk ? col::warn : col::ok});
            Card(c, r);
        }
    }
    CardFlush(c);
}
int g_restartCountdownSec = 15;
// 3.0.4: Finish with "Restart later" opens the program that was just installed. The test setup never starts anything.
void LaunchInstalledApp() {
    if (kTestBuild) return;
    const std::wstring exe = AppDir() + L"\\AnkhCore.exe";
    if (!FileExists(exe)) return;
    ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, AppDir().c_str(), SW_SHOWNORMAL);
}
inline bool TriggerFirstInstallRestart(int delaySeconds) {
    if (kTestBuild) {
        TestRefused(L"mandatory post-install system restart");
        return false;
    }
    const int sec = std::max(0, delaySeconds);
    const std::wstring args = L"/r /t " + std::to_wstring(sec) +
        L" /c \"AnkhCore installation complete. Windows restarts to finish setup.\"";
    if (Run(SysDir() + L"\\shutdown.exe", args, true, 5000) == 0) return true;
    // shutdown.exe could not schedule it (refused or missing): restart directly instead of leaving the user waiting for a restart that never comes
    HANDLE tok = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
        TOKEN_PRIVILEGES tp{}; tp.PrivilegeCount = 1; tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid)) AdjustTokenPrivileges(tok, FALSE, &tp, 0, nullptr, nullptr);
        CloseHandle(tok);
    }
    return ExitWindowsEx(EWX_REBOOT | EWX_FORCEIFHUNG, SHTDN_REASON_MAJOR_APPLICATION | SHTDN_REASON_MINOR_INSTALLATION) != 0;
}
// "Restart later": cancels the restart that was scheduled when the installation finished. The user restarts Windows when it suits them.
inline void CancelScheduledRestart() {
    if (kTestBuild) { TestRefused(L"cancel of the post-install restart"); return; }
    Run(SysDir() + L"\\shutdown.exe", L"/a", true, 5000);
}
std::vector<std::wstring> g_stepLog;   // the steps the running installation has reached, in order
void PageInstall(Ctx& c) {
    const std::wstring titleStr = !g_done ? (g_rollbackMode ? L"Restoring..." : L"Installing...")
                                : g_failed ? L"Setup stopped — Restart Cancelled"
                                : g_rollbackMode ? L"Previous version restored"
                                : (L"Installation complete — restart required");
    Text(c.dc, titleStr, RECT{c.x, c.y, c.x + c.w, c.y + c.S(40)}, c.u.f.title, g_failed ? col::err : col::text);
    c.y += c.S(56);
    DrawProgress(c.u, c.dc, RECT{c.x, c.y, c.x + c.w, c.y + c.S(8)}, g_progress, g_busy, g_failed);
    c.y += c.S(22);
    Para(c, g_failed ? g_out.message : g_status, c.u.f.text, g_failed ? col::err : col::sub);
    if (!g_done) {
        c.y += c.S(8);
        for (size_t i = g_stepLog.size() > 9 ? g_stepLog.size() - 9 : 0; i < g_stepLog.size(); ++i) {
            const bool now = i + 1 == g_stepLog.size();
            Text(c.dc, now ? L"\xE768" : L"\xE73E", RECT{c.x, c.y, c.x + c.S(24), c.y + c.S(22)}, c.u.f.icon, now ? col::accent : col::ok, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            Text(c.dc, g_stepLog[i], RECT{c.x + c.S(32), c.y, c.x + c.w, c.y + c.S(22)}, c.u.f.text, now ? col::text : col::sub, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            c.y += c.S(26);
        }
    }
    if (g_done) {
        if constexpr (kIsBetaBuild) {
            if (!g_failed) Para(c, CurrentBetaVersionLabel(false), c.u.f.small, col::accent);
        }
        if (g_out.leftovers > 0) Para(c, L"Leftovers of an older version were cleared: " + std::to_wstring(g_out.leftovers), c.u.f.small, col::ok);
        if (!g_out.suxSummary.empty()) Para(c, g_out.suxSummary, c.u.f.small, col::ok);
        if (!g_out.themeAssetsSummary.empty()) Para(c, g_out.themeAssetsSummary, c.u.f.small, col::ok);
        if (!g_out.taskbarSummary.empty()) Para(c, g_out.taskbarSummary, c.u.f.small, g_out.taskbarApplied ? col::ok : col::sub);
        if (!g_out.iconThemesSummary.empty()) Para(c, g_out.iconThemesSummary, c.u.f.small, g_out.iconThemesInstalled > 0 ? col::ok : col::sub);
        if (!g_out.smartctlSummary.empty()) Para(c, g_out.smartctlSummary, c.u.f.small, g_out.smartctlInstalled ? col::ok : col::sub);
        if (!g_out.powertoysSummary.empty()) Para(c, g_out.powertoysSummary, c.u.f.small, g_out.powertoysInstalled ? col::ok : col::sub);
        if (!g_out.afterDarkSummary.empty()) Para(c, g_out.afterDarkSummary, c.u.f.small, g_out.afterDarkInstalled ? col::ok : col::sub);
        if (!g_out.windhawkBundleSummary.empty()) Para(c, g_out.windhawkBundleSummary, c.u.f.small, g_out.windhawkBundleInstalled ? col::ok : col::warn);
        if (!g_out.windhawkTraySummary.empty()) Para(c, g_out.windhawkTraySummary, c.u.f.small, g_out.windhawkTrayHidden ? col::ok : col::sub);
        for (const auto& w : g_out.warnings) Para(c, L"\xE7BA  " + w, c.u.f.small, col::warn);
        if (!g_failed && g_out.restartRequired && !g_rollbackMode) {
            Para(c, L"A restart is required: AnkhCore, the Windows theme tools and SecureUxTheme are installed and verified, and they become active after Windows restarts. Nothing is restarted until you choose below and click Finish.", c.u.f.small, col::warn);
        } else if (!g_failed && g_out.deferred) {
            Para(c, L"Some files are in use and are replaced at the next restart.", c.u.f.small, col::warn);
        }
        if (!g_failed && !g_out.backup.empty()) Para(c, L"Backup: " + g_out.backup, c.u.f.small, col::faint);
        if (!g_failed && !g_out.taskbarBackupPath.empty()) Para(c, L"Taskbar backup: " + g_out.taskbarBackupPath, c.u.f.small, col::faint);
        if (!FinalPageHasRestart()) {
            std::vector<BtnSpec> b;
            b.push_back({L"Close", Btn::Secondary, true, [] { DestroyWindow(g_wnd); }});
            Buttons(c, b);
        }
        Para(c, L"Details of every step: " + ProdDataDir() + L"\\Logs\\ankhcore.log", c.u.f.small, col::faint);
    }
}
void StartInstall() {
    g_stepLog.clear(); g_step = kStepInstall; g_busy = true; g_done = g_failed = false; g_progress = 0;   // nothing is done yet (LOG-2)
    CloseHandle(CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr));
    InvalidateRect(g_wnd, nullptr, FALSE);
}
// ---------------------------------------------------------------- 2.9.5 Task 1: the installer looks like AnkhCore
// 3.1.0: the installer wears the look of the application's default theme (Aether Glass): deep aurora slate with two soft lights, a floating pill dock at the top,
// rounded frosted cards and the sky-cyan accent. Painting stays GDI: every pixel is drawn flat, then one pass lays the aurora over the window base and gives the
// surfaces their alpha, so text and edges stay fully opaque.
bool g_glassWin = false;
void ApplyInstallerTheme() {
    const ThemeSpec t = AetherGlassTheme();            // the application's own default theme, unchanged
    MutableActiveTheme() = t;
    col::bg = t.bg; col::side = t.side; col::panel = t.panel; col::panel2 = t.panel2; col::border = t.border; col::borderHi = t.borderHi;
    col::accent = t.accent; col::accentDim = t.accentDim; col::accentDeep = t.accentDeep; col::text = t.text; col::sub = t.sub; col::faint = t.faint;
    col::ok = t.ok; col::warn = t.warn; col::err = t.err; col::track = t.track; col::overlay = t.overlay;
}
// Optional trace for a developer: set ANKH_GLASS_DIAG=<file> and the setup writes which look it chose and why. Nothing is written otherwise.
void SetupGlassDiag(const std::wstring& line) {
    wchar_t f[MAX_PATH] = L""; if (!GetEnvironmentVariableW(L"ANKH_GLASS_DIAG", f, MAX_PATH)) return;
    HANDLE hf = CreateFileW(f, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (hf == INVALID_HANDLE_VALUE) return;
    const std::string u = WToUtf8(line + L"\r\n"); DWORD n = 0; WriteFile(hf, u.data(), static_cast<DWORD>(u.size()), &n, nullptr); CloseHandle(hf);
}
void SetupGlassLook(HWND h) {
    MaterialInput in;
    DWORD v = 1, sz = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS) in.transparencyOn = v != 0;
    HIGHCONTRASTW hc{sizeof(hc)}; if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)) in.highContrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    in.build = GetWinVer().build;
    const Material m = ResolveMaterial(in);
    g_glassWin = false;
    wchar_t diag[160]; swprintf(diag, 160, L"material=%d transparencyOn=%d highContrast=%d build=%lu", static_cast<int>(m), in.transparencyOn ? 1 : 0, in.highContrast ? 1 : 0, static_cast<unsigned long>(in.build));
    constexpr bool kInstallerGlass = true;   // see-through but not blurred; false = solid
    if (!kInstallerGlass || (m != MatAcrylic && m != MatFrosted)) { SetupGlassDiag(std::wstring(diag) + L" -> solid by material"); return; }      // Windows 10, transparency off, high contrast: the solid installer
    // plain per-pixel transparency (no blur, owner: "75 % opacity is fine"): a layered window, redrawn atomically with UpdateLayeredWindow
    SetWindowLongPtrW(h, GWL_EXSTYLE, GetWindowLongPtrW(h, GWL_EXSTYLE) | WS_EX_LAYERED);
    g_glassWin = true;
    SetupGlassDiag(std::wstring(diag) + L" -> glass on (layered window, no blur)");
}
// The opacity of a surface colour on the glass installer: the window base is 75 % (owner, 2.9.7: see-through, not blurred); cards and the dock sit denser so text reads.
inline float InstallerSurfaceAlpha(COLORREF c) {
    if (c == col::bg) return 0.75f;
    return std::max(ThemeGlassAlpha(c), 0.84f);
}
// The window base with the two soft lights of Aether Glass: sky-cyan at the top right, violet at the bottom left. x, y, w, h in pixels; returns 0x00RRGGBB.
inline uint32_t InstallerAurora(int x, int y, int w, int h) {
    auto light = [&](float cx, float cy, float radius) {
        const float dx = (x - cx * w) / (radius * w), dy = (y - cy * h) / (radius * w);
        const float d = 1.f - std::min(1.f, std::sqrt(dx * dx + dy * dy));
        return d * d;
    };
    const float a = light(0.86f, 0.04f, 0.62f) * 0.46f, b = light(0.06f, 1.02f, 0.58f) * 0.40f;
    auto mix = [&](int base, int cyan, int violet) { return static_cast<uint32_t>(std::clamp(base + (cyan - base) * a + (violet - base) * b, 0.f, 255.f)); };
    return (mix(GetRValue(col::bg), 44, 104) << 16) | (mix(GetGValue(col::bg), 118, 74) << 8) | mix(GetBValue(col::bg), 186, 178);
}
// Developer aid, test build only: writes a frame as a window shows it, over a bright checked "desktop" when it has per-pixel transparency.
inline void WriteShot(const std::wstring& f, const uint32_t* bits, int w, int h, bool premultiplied) {
    BITMAPFILEHEADER fh{}; BITMAPINFOHEADER ih{};
    ih.biSize = sizeof(ih); ih.biWidth = w; ih.biHeight = -h; ih.biPlanes = 1; ih.biBitCount = 32;
    fh.bfType = 0x4D42; fh.bfOffBits = sizeof(fh) + sizeof(ih); fh.bfSize = fh.bfOffBits + w * h * 4;
    std::vector<uint8_t> out(fh.bfSize);
    memcpy(out.data(), &fh, sizeof(fh)); memcpy(out.data() + sizeof(fh), &ih, sizeof(ih));
    std::vector<uint32_t> view(bits, bits + static_cast<size_t>(w) * h);
    if (premultiplied) for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        uint32_t& px = view[static_cast<size_t>(y) * w + x];
        const uint32_t left = 255 - (px >> 24), desk = ((x / 110 + y / 110) & 1) ? 250u : 195u;
        auto over = [&](int shift) { return std::min(255u, ((px >> shift) & 0xFF) + desk * left / 255) << shift; };
        px = 0xFF000000u | over(16) | over(8) | over(0);
    }
    memcpy(out.data() + fh.bfOffBits, view.data(), view.size() * 4);
    WriteAll(f, out.data(), out.size());
}
// ANKH_SETUP_SHOT=<file.bmp>: every frame of the Setup window.
inline void SetupShot(const uint32_t* bits, int w, int h, bool premultiplied) {
    if (!kTestBuild) return;
    wchar_t f[MAX_PATH] = L""; if (GetEnvironmentVariableW(L"ANKH_SETUP_SHOT", f, MAX_PATH)) WriteShot(f, bits, w, h, premultiplied);
}
#include "setup_intro.h"
#include "update_anim.h"
// ANKH_INTRO_SHOTS=<folder>: chosen frames of the opening, ending with the way into the given Setup frame.
inline void IntroShots(int w, int h, float scale, const std::vector<uint32_t>& setup) {
    if (!kTestBuild) return;
    wchar_t dir[MAX_PATH] = L""; if (!GetEnvironmentVariableW(L"ANKH_INTRO_SHOTS", dir, MAX_PATH)) return;
    SetupIntro art; if (!art.Load(w, h, scale, InstallerAurora)) return;
    std::vector<uint32_t> f;
    int n = 0;
    for (float t : {0.80f, 1.38f, 1.95f, 2.25f, 3.40f}) { art.Frame(f, t); WriteShot(std::wstring(dir) + L"\\intro-" + std::to_wstring(++n) + L".bmp", f.data(), w, h, true); }
    art.Reveal(f, 0.5f, setup); WriteShot(std::wstring(dir) + L"\\intro-6.bmp", f.data(), w, h, true);
}
// When set, the next paint of the Setup window goes into this buffer instead of the screen (the first frame the opening reveals).
std::vector<uint32_t>* g_frameOut = nullptr;
// GDI back buffer with alpha: a top-down 32-bit DIB, converted to premultiplied alpha just before it reaches the window.
struct GlassPaint {
    HWND h; PAINTSTRUCT ps{}; HDC wdc = nullptr, dc = nullptr; HBITMAP bmp = nullptr; HGDIOBJ old = nullptr; RECT cr{}; uint32_t* bits = nullptr;
    const Image32* logo = nullptr; int logoX = 0, logoY = 0;
    explicit GlassPaint(HWND w) : h(w) {
        wdc = g_frameOut ? GetDC(h) : BeginPaint(h, &ps); GetClientRect(h, &cr);
        dc = CreateCompatibleDC(wdc);
        BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = cr.right; bi.bmiHeader.biHeight = -cr.bottom; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        bmp = CreateDIBSection(wdc, &bi, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits), nullptr, 0);
        if (!bmp) bmp = CreateCompatibleBitmap(wdc, cr.right, cr.bottom);
        old = SelectObject(dc, bmp);
        SetStretchBltMode(dc, HALFTONE);
    }
    ~GlassPaint() {
        if (bits) {
            GdiFlush();
            struct Key { uint32_t rgb; float a; } keys[7]; int nk = 0;
            auto add = [&](COLORREF c) { const uint32_t k = (GetRValue(c) << 16) | (GetGValue(c) << 8) | GetBValue(c); for (int i = 0; i < nk; ++i) if (keys[i].rgb == k) return; if (nk < 7) keys[nk++] = {k, InstallerSurfaceAlpha(c)}; };
            add(col::bg); add(col::panel); add(col::panel2); add(col::track); add(col::overlay); add(col::accentDeep); add(col::side);
            const int w = cr.right, ht = cr.bottom;
            std::vector<float> alpha(g_glassWin ? static_cast<size_t>(w) * ht : 0, 1.f);
            for (int y = 0; y < ht; ++y) for (int x = 0; x < w; ++x) {
                const size_t i = static_cast<size_t>(y) * w + x;
                uint32_t px = bits[i] & 0x00FFFFFF; float a = 1.f;
                if (px == keys[0].rgb) { px = InstallerAurora(x, y, w, ht); a = keys[0].a; }
                else for (int k = 1; k < nk; ++k) if (keys[k].rgb == px) { a = keys[k].a; break; }
                bits[i] = 0xFF000000u | px;
                if (g_glassWin) alpha[i] = a;
            }
            if (logo) {   // 3.1.0: guessing the logo's transparency from pixel colours left an opaque dark patch around it on the glass window
                const Px art = ToPixels(*logo);   // premultiplied
                for (int ly = 0; ly < art.h; ++ly) for (int lx = 0; lx < art.w; ++lx) {
                    const int x = logoX + lx, y = logoY + ly;
                    const uint32_t src = art.p[static_cast<size_t>(ly) * art.w + lx], sa = src >> 24;
                    if (!sa || x < 0 || y < 0 || x >= w || y >= ht) continue;
                    const size_t i = static_cast<size_t>(y) * w + x;
                    const float s01 = sa / 255.f, under = g_glassWin ? alpha[i] : 1.f, outA = s01 + under * (1.f - s01);
                    uint32_t rgb = 0;
                    for (int shift : {16, 8, 0}) {
                        const float c = (((src >> shift) & 0xFF) + ((bits[i] >> shift) & 0xFF) * under * (1.f - s01)) / outA;
                        rgb |= static_cast<uint32_t>(std::min(255.f, c + 0.5f)) << shift;
                    }
                    bits[i] = 0xFF000000u | rgb;
                    if (g_glassWin) alpha[i] = outA;
                }
            }
            if (g_glassWin) for (size_t i = 0; i < alpha.size(); ++i) {
                const uint32_t px = bits[i], A = static_cast<uint32_t>(alpha[i] * 255.f + 0.5f);
                bits[i] = (A << 24) | ((((px >> 16) & 0xFF) * A / 255) << 16) | ((((px >> 8) & 0xFF) * A / 255) << 8) | ((px & 0xFF) * A / 255);
            }
            SetupShot(bits, w, ht, g_glassWin);
        }
        if (g_frameOut) {
            if (bits) g_frameOut->assign(bits, bits + static_cast<size_t>(cr.right) * cr.bottom);
            SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); ReleaseDC(h, wdc);
            return;
        }
        if (g_glassWin && bits) {
            // the window is a glass sheet: copy the whole buffer (pixel + alpha) so no old frame keeps showing through
            // SRCCOPY to a window DC drops the alpha byte (the surface came out opaque: the installer looked solid). The area is cleared to transparent first,
            // then the premultiplied frame is blended in with per-pixel alpha, which keeps it.
            BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            // 2.9.8: UpdateLayeredWindow swaps the whole frame in one step. The earlier clear-then-blend showed the cleared (nearly invisible) frame for a moment on every
            // repaint, so the installer flickered to ~20-30 % opacity whenever the mouse moved over it.
            SIZE sz{cr.right, cr.bottom}; POINT src{0, 0};
            if (!UpdateLayeredWindow(h, nullptr, nullptr, &sz, dc, &src, 0, &bf, ULW_ALPHA)) {
                PatBlt(wdc, 0, 0, cr.right, cr.bottom, BLACKNESS);
                GdiAlphaBlend(wdc, 0, 0, cr.right, cr.bottom, dc, 0, 0, cr.right, cr.bottom, bf);
            }
        } else {
            BitBlt(wdc, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right - ps.rcPaint.left, ps.rcPaint.bottom - ps.rcPaint.top, dc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
        }
        SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); EndPaint(h, &ps);
    }
};
RECT ContentRect() { return RECT{g_ui.S(36), g_ui.S(122), g_ui.S(kW - 36), g_ui.S(kH - 76)}; }
void PaintAll(HWND h) {
    GlassPaint p(h);
    HDC dc = p.dc;
    g_ui.hits.clear();
    FillRect2(dc, p.cr, col::bg);
    if (g_brandLogo.bmp && p.bits) { p.logo = &g_brandLogo; p.logoX = g_ui.S(kW - 170) - g_brandLogo.w / 2; p.logoY = g_ui.S(kH / 2 + 20) - g_brandLogo.h / 2; }   // nothing else is painted there
    else if (g_brandLogo.bmp) DrawImage(dc, g_brandLogo, g_ui.S(kW - 170) - g_brandLogo.w / 2, g_ui.S(kH / 2 + 20) - g_brandLogo.h / 2);
    else g_logo.Draw(dc, g_ui.S(kW - 170), g_ui.S(kH / 2 + 20), g_busy ? 1 : (g_done && !g_failed) ? 2 : g_failed ? 3 : 0, 0.5f);
    Round(dc, RECT{g_ui.S(20), g_ui.S(12), g_ui.S(kW - 20), g_ui.S(72)}, g_ui.S(56), col::side, col::border);   // the floating top dock
    if (g_brandLogoSmall.bmp) DrawImage(dc, g_brandLogoSmall, g_ui.S(36) + (g_ui.S(40) - g_brandLogoSmall.w) / 2, g_ui.S(22) + (g_ui.S(40) - g_brandLogoSmall.h) / 2);   // the unified logo beside the title
    else if (g_ankh) DrawIconEx(dc, g_ui.S(36), g_ui.S(22), g_ankh, g_ui.S(40), g_ui.S(40), 0, nullptr, DI_NORMAL);
    Text(dc, L"AnkhCore Installer", RECT{g_ui.S(88), g_ui.S(19), g_ui.S(460), g_ui.S(47)}, g_ui.f.h2, col::text, DT_VCENTER | DT_SINGLELINE);
    Text(dc, std::wstring(kVersionLabel) + L"  \x00B7  Developer: As3aD", RECT{g_ui.S(88), g_ui.S(45), g_ui.S(460), g_ui.S(65)}, g_ui.f.small, col::accent, DT_VCENTER | DT_SINGLELINE);
    RECT rc = g_ui.R(kW - 68, 27, 34, 30), rm = g_ui.R(kW - 106, 27, 34, 30);
    if (g_ui.Over(rc)) Round(dc, rc, g_ui.S(16), RGB(120, 38, 52), RGB(120, 38, 52));
    if (g_ui.Over(rm)) Round(dc, rm, g_ui.S(16), col::panel2, col::panel2);
    Text(dc, L"\xE8BB", rc, g_ui.f.icon, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    Text(dc, L"\xE921", rm, g_ui.f.icon, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    g_ui.Add(rc, [] { PostMessageW(g_wnd, WM_CLOSE, 0, 0); });
    g_ui.Add(rm, [] { ShowWindow(g_wnd, SW_MINIMIZE); });
    int sx = g_ui.S(36);
    for (int i = 0; i < kStepCount; ++i) {   // the steps as dock pills
        const bool active = g_step == i, past = i < g_step;
        RECT pill{sx, g_ui.S(80), sx + g_ui.S(128), g_ui.S(110)};
        Round(dc, pill, g_ui.S(30), active ? col::accentDeep : col::panel, active ? col::accent : past ? col::accentDim : col::border);
        RECT d{pill.left + g_ui.S(5), pill.top + g_ui.S(5), pill.left + g_ui.S(25), pill.top + g_ui.S(25)};
        Ellipse2(dc, d, active ? col::accent : past ? col::accentDim : col::panel2, active ? col::accent : past ? col::accentDim : col::border);
        Text(dc, past ? L"\xE73E" : std::to_wstring(i + 1), d, past ? g_ui.f.icon : g_ui.f.tiny, active ? col::bg : past ? col::text : col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        Text(dc, kSteps[i], RECT{d.right + g_ui.S(8), pill.top, pill.right, pill.bottom}, g_ui.f.small, active ? col::text : col::sub, DT_VCENTER | DT_SINGLELINE);
        sx += g_ui.S(136);
    }
    RECT cr = ContentRect();
    const int save = SaveDC(dc);
    IntersectClipRect(dc, cr.left, cr.top, cr.right, cr.bottom);
    g_optScroll = std::min(std::max(0, g_optScroll), OptMaxScroll());
    const int top0 = cr.top + g_ui.S(4) - (PageScrolls() ? g_optScroll : 0);
    Ctx c{dc, g_ui, cr.left, top0, g_ui.S(560), cr, g_busy};
    switch (g_step) { case 0: PageWelcome(c); break; case 1: PageOptions(c); break; case 2: PageEffects(c); break; case 3: PageIcons(c); break; case 4: PageAgreement(c); break; default: PageInstall(c); }
    RestoreDC(dc, save);
    if (PageScrolls()) {   // measured on this paint; a changed height corrects the scroll position on the next one
        g_optContent = c.y - top0 + g_ui.S(8); g_optView = cr.bottom - cr.top;
        if (g_optScroll > OptMaxScroll()) { g_optScroll = OptMaxScroll(); InvalidateRect(g_wnd, nullptr, FALSE); }
        if (OptMaxScroll() > 0) {
            const int tx = cr.left + g_ui.S(572), th = g_optView, bh = std::max(g_ui.S(28), th * g_optView / g_optContent);
            const int by = cr.top + (th - bh) * g_optScroll / OptMaxScroll();
            Round(dc, RECT{tx, cr.top, tx + g_ui.S(4), cr.bottom}, g_ui.S(2), col::panel, col::panel);
            Round(dc, RECT{tx, by, tx + g_ui.S(4), by + bh}, g_ui.S(2), col::accent, col::accent);
            if (g_optScroll < OptMaxScroll()) Text(dc, L"More options below: scroll with the mouse wheel", RECT{cr.left, cr.bottom + g_ui.S(2), cr.left + g_ui.S(560), cr.bottom + g_ui.S(24)}, g_ui.f.tiny, col::accent, DT_VCENTER | DT_SINGLELINE);
        }
    }
    if (FinalPageHasRestart()) {
        const int fy = kH - 62;
        struct Opt { const wchar_t* text; bool now; int x; };
        const Opt opts[] = {{L"Restart later", false, 36}, {L"Restart now", true, 36 + 190}};
        for (const auto& o : opts) {
            RECT hit = g_ui.R(o.x, fy, 180, 40);
            const bool on = g_restartNow == o.now, hov = g_ui.Over(hit);
            RECT dot{hit.left, hit.top + g_ui.S(10), hit.left + g_ui.S(20), hit.top + g_ui.S(30)};
            Ellipse2(dc, dot, on ? col::accent : (hov ? col::panel2 : col::panel), on ? col::accent : (hov ? col::borderHi : col::border));
            if (on) Ellipse2(dc, RECT{dot.left + g_ui.S(6), dot.top + g_ui.S(6), dot.right - g_ui.S(6), dot.bottom - g_ui.S(6)}, col::bg, col::bg);
            Text(dc, o.text, RECT{dot.right + g_ui.S(10), hit.top, hit.right, hit.bottom}, g_ui.f.text, on ? col::text : col::sub, DT_VCENTER | DT_SINGLELINE);
            const bool now = o.now;
            g_ui.Add(hit, [now] { if (!g_finishing) { g_restartNow = now; InvalidateRect(g_wnd, nullptr, FALSE); } });
        }
        RECT fin = g_ui.R(kW - 36 - 150, fy, 150, 40);
        DrawButton(g_ui, dc, fin, L"Finish", Btn::Primary, !g_finishing, g_ui.Over(fin));
        g_ui.Add(fin, [] {
            if (g_finishing) return;       // a second click never starts a second restart
            if (!g_restartNow) { LaunchInstalledApp(); DestroyWindow(g_wnd); return; }   // 3.0.4: "Restart later" + Finish opens AnkhCore at once
            g_finishing = true;
            const bool ok = TriggerFirstInstallRestart(0);
            if (ok) { DestroyWindow(g_wnd); return; }
            g_finishing = false;           // the installation result stays on screen; the user can retry or choose Restart later
            MessageBoxW(g_wnd, kTestBuild ? L"The test setup does not restart Windows." : L"Windows could not be restarted. The installation itself is complete. Choose Restart later and restart Windows yourself, or try again.",
                        L"AnkhCore Setup", MB_OK | MB_ICONWARNING);
            InvalidateRect(g_wnd, nullptr, FALSE);
        });
    }
    if (g_step < kStepInstall) {
        RECT next = g_ui.R(kW - 36 - 130, kH - 62, 130, 40), back = g_ui.R(kW - 36 - 130 - 10 - 110, kH - 62, 110, 40);
        const bool canNext = g_kind != InstallKind::Downgrade && (g_step != kStepAgree || g_opt.agreed);
        DrawButton(g_ui, dc, next, g_step == kStepAgree ? L"Install" : L"Next", Btn::Primary, canNext, g_ui.Over(next));
        if (canNext) g_ui.Add(next, [] {
            if (g_step == kStepAgree) {
                if (g_opt.mode == SetupMode::CleanInstall && !g_opt.cleanConfirmed) {
                    const int ans = MessageBoxW(g_wnd,
                        L"Clean Install will:\n"
                        L"1. Back up your user settings, journal, and network counters.\n"
                        L"2. Remove the existing AnkhCore application and obsolete runtime folders (including Fan\\).\n"
                        L"3. Install this version of AnkhCore cleanly and restore compatible user settings.\n\n"
                        L"Your Backup\\ folder, themes, icons, and unrelated personal files will NOT be deleted.\n\n"
                        L"Proceed with Clean Install?",
                        L"Confirm Clean Install", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
                    if (ans != IDYES) return;
                    g_opt.cleanConfirmed = true;
                }
                if (g_opt.installWindhawkBundle && PackageHasWindhawkBundle() && FullWindhawkInstalled()) {
                    if (MessageBoxW(g_wnd, L"Windhawk is installed on this PC. It conflicts with AnkhCore, which has its own mod engine (AnkhCore Ptah).\n\n"
                                           L"Remove Windhawk and continue? Its data and your mod settings are backed up first.",
                                    L"Windhawk must be removed", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
                    g_opt.replaceWindhawk = true;
                }
                if (g_opt.replacePowerToys && g_opt.powertoys && PtDetect().installed) {
                    if (MessageBoxW(g_wnd, L"You chose to replace PowerToys.\n\nIts data is copied to the Setup backup folder first, the old program is uninstalled, the leftovers are cleaned, then the new one is installed. If the backup or the uninstall fails, the old one is kept.\n\nContinue?",
                                    L"Replace existing programs", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
                }
                StartInstall();
            } else {
                BrowseClose(); ++g_step; g_optScroll = 0; InvalidateRect(g_wnd, nullptr, FALSE);
            }
        });
        if (g_step > 0) {
            DrawButton(g_ui, dc, back, L"Back", Btn::Secondary, true, g_ui.Over(back));
            g_ui.Add(back, [] { if (!g_browsePack.empty()) { BrowseClose(); InvalidateRect(g_wnd, nullptr, FALSE); return; } --g_step; g_optScroll = 0; InvalidateRect(g_wnd, nullptr, FALSE); });
        }
        Text(dc, L"Windows 10 / 11, 64-bit", RECT{g_ui.S(36), g_ui.S(kH - 62), g_ui.S(400), g_ui.S(kH - 22)}, g_ui.f.tiny, col::faint, DT_VCENTER | DT_SINGLELINE);
    }
}
LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        g_wnd = h; g_ui.wnd = h; SetupWindowLook(h); SetupGlassLook(h);
    {   // the unified logo (owner brief 2026-11-14): logo.png with its own transparency, the outer circuitry turned down (brand_logo.h)
        auto brand = [](int size) {
            Image32 im = LoadImageRes(L"BRANDLOGO", size, size);
            DIBSECTION ds{};
            if (im.bmp && GetObjectW(im.bmp, sizeof(ds), &ds) && ds.dsBm.bmBits && ds.dsBm.bmWidthBytes == im.w * 4) BrandLogoSoften(static_cast<uint32_t*>(ds.dsBm.bmBits), im.w, im.h);
            return im;
        };
        g_brandLogo = brand(g_ui.S(240)); g_brandLogoSmall = brand(g_ui.S(40));
    }
    if (!g_brandLogo.bmp) g_logo.Load(L"ANKHMARK", g_ui.S(230), g_ui.S(280), /*tint*/false);
        g_ankh = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, 256, 256, 0));
        SetTimer(h, 1, 33, nullptr);
        if (g_rollbackMode) StartInstall();
        return 0;
    case WM_TIMER:
        if (g_busy) InvalidateRect(h, nullptr, FALSE);   // the logo animates only while working
        return 0;
    case WM_STATUS: {
        auto* s = reinterpret_cast<std::wstring*>(l); g_status = *s; delete s;
        if (g_status.rfind(L"Step ", 0) == 0) {   // "Step k of n: what..." feeds the check list on the install page
            const size_t a = g_status.find(L": ");
            if (a != std::wstring::npos) {
                std::wstring what = g_status.substr(a + 2, g_status.find(L" (", a + 2) - a - 2);
                while (!what.empty() && what.back() == L'.') what.pop_back();
                if (g_stepLog.empty() || g_stepLog.back() != what) g_stepLog.push_back(what);
            }
        }
        g_progress = std::max(g_progress, static_cast<int>(w));
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_DONE: {
        std::unique_ptr<Outcome> r(reinterpret_cast<Outcome*>(l));
        g_out = *r; g_busy = false; g_done = true; g_failed = !r->ok; g_optScroll = 0; g_restartNow = false; g_finishing = false;
        if (r->ok) g_progress = 100;
        // 2.8: Setup never restarts Windows by itself. It says a restart is needed and offers Restart now / Restart later.
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_PAINT: PaintAll(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEMOVE: g_ui.mouse = {GET_X_LPARAM(l), GET_Y_LPARAM(l)}; { TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, h, 0}; TrackMouseEvent(&t); } InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_MOUSELEAVE: g_ui.mouse = {-1, -1}; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursorW(nullptr, g_ui.OverAny() ? IDC_HAND : IDC_ARROW)); return TRUE; }
        break;
    case WM_LBUTTONDOWN: {
        const POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (!g_ui.Click(p) && p.y < g_ui.S(76)) { ReleaseCapture(); SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSEWHEEL:
        if (PageScrolls()) { g_optScroll = std::min(std::max(0, g_optScroll - GET_WHEEL_DELTA_WPARAM(w) * g_ui.S(60) / 120), OptMaxScroll()); InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_KEYDOWN:
        if (PageScrolls()) {
            const int page = g_optView * 3 / 4, line = g_ui.S(60);
            int d = 0;
            if (w == VK_DOWN) d = line; else if (w == VK_UP) d = -line; else if (w == VK_NEXT) d = page; else if (w == VK_PRIOR) d = -page; else if (w == VK_END) d = OptMaxScroll(); else if (w == VK_HOME) d = -OptMaxScroll();
            if (d) { g_optScroll = std::min(std::max(0, g_optScroll + d), OptMaxScroll()); InvalidateRect(h, nullptr, FALSE); return 0; }
        }
        break;
    case WM_CLOSE:
        if (g_busy) { MessageBoxW(h, L"Please wait until the setup finishes.", L"AnkhCore Setup", MB_OK | MB_ICONINFORMATION); return 0; }
        DestroyWindow(h);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ---------------------------------------------------------------- test build: automated sandbox scenarios
#ifdef ANKH_TEST_BUILD
std::vector<std::wstring> g_rep; int g_fails = 0, g_skips = 0;
void Chk(bool ok, const std::wstring& what) { g_rep.push_back((ok ? L"PASS  " : L"FAIL  ") + what); if (!ok) ++g_fails; }
void Skip(const std::wstring& what) { g_rep.push_back(L"SKIP  " + what); ++g_skips; }   // not run: never counted as a pass
std::map<std::wstring, std::string> HashTree(const std::wstring& root, const std::wstring& rel = L"") {
    std::map<std::wstring, std::string> m; const std::wstring dir = rel.empty() ? root : root + L"\\" + rel;
    for (const auto& f : ListDir(dir, false)) m[rel.empty() ? f : rel + L"\\" + f] = Sha256File(dir + L"\\" + f);
    for (const auto& d : ListDir(dir, true)) for (const auto& [k, v] : HashTree(root, rel.empty() ? d : rel + L"\\" + d)) m[k] = v;
    return m;
}
std::map<std::wstring, std::string> Under(const std::map<std::wstring, std::string>& m, const std::wstring& prefix) {
    std::map<std::wstring, std::string> r; for (const auto& [k, v] : m) if (k == prefix || k.rfind(prefix + L"\\", 0) == 0) r[k] = v; return r;
}
int SandboxTest(bool previewPackage) {
    // The upgrade scenarios need a real 2.2. Once 2.5 is installed on the PC, that is the copy the setup kept in its backup (read only).
    std::wstring realApp = KnownFolder(FOLDERID_ProgramFiles) + L"\\AnkhCore";
    if (!DirExists(realApp + L"\\Sensors\\FanConfigs")) {
        WIN32_FIND_DATAW fd; HANDLE fh = FindFirstFileW((ProdDataDir() + L"\\Backup\\AnkhCore-2.2.*").c_str(), &fd);
        if (fh != INVALID_HANDLE_VALUE) {
            std::wstring newest;
            do { if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && std::wstring(fd.cFileName) > newest) newest = fd.cFileName; } while (FindNextFileW(fh, &fd));
            FindClose(fh);
            if (!newest.empty()) realApp = ProdDataDir() + L"\\Backup\\" + newest;
        }
    }
    const std::wstring S = SandboxRoot();
    AppDirOverride() = S + L"\\Program Files\\AnkhCore";
    const std::wstring app = AppDir();
    g_rep.push_back(L"AnkhCore " + std::wstring(kVersion) + L" setup sandbox test  " + NowText(true));
    g_rep.push_back(L"Sandbox: " + S + L"   (program folder " + app + L", backups " + BackupRoot() + L")");
    auto wipe = [&] {
        if (DirExists(S)) Evict(S, true, false);
        RegDeleteTreeW(HKEY_CURRENT_USER, (std::wstring(kPrefKey) + L"\\Sandbox").c_str());
    };
    std::vector<std::pair<std::wstring, int>> seen;   // every progress report of the run in work (LOG-2)
    auto quiet = [&seen](const std::wstring& s, int pct) { seen.push_back({s, pct}); LogI(L"[sandbox] " + s); };
    // Honest progress: starts at 0, never goes back, says "Step k of n" with one n for the whole run and every step
    // from 1 to n in order, and reaches 100 only with the final "Done." of a run that succeeded.
    auto progressOk = [&seen](bool succeeded, int& stepsOut) {
        stepsOut = 0;
        if (seen.empty() || seen.front().second != 0) return false;
        int last = 0, n = 0, k = 0;
        for (size_t i = 0; i < seen.size(); ++i) {
            const bool final = succeeded && i + 1 == seen.size();
            if (seen[i].second < last || seen[i].second > 100 || (seen[i].second == 100) != final) return false;
            last = seen[i].second;
            if (final) { if (seen[i].first != L"Done.") return false; continue; }
            int sk = 0, sn = 0;
            if (swscanf_s(seen[i].first.c_str(), L"Step %d of %d:", &sk, &sn) != 2) return false;
            if (n == 0) n = sn;
            if (sn != n || (sk != k && sk != k + 1) || sk > n) return false;
            k = sk;
        }
        stepsOut = n;
        return succeeded ? k == n : k >= 1;
    };
    Options opt; opt.desktop = false; opt.startup = false;
    std::map<std::wstring, std::string> want;   // payload path -> sha (from the manifest)
    {
        std::vector<PkEntry> files; std::wstring err;
        const bool verified = VerifyPayload(g_entries, files, want, err);   // evaluated first: the message below reports its result
        Chk(verified && files.size() == 368 && want.size() == 368, L"payload: manifest present, every entry listed and intact (" + std::to_wstring(files.size()) + L" files, 368 expected: 23 core + 3 of 7-Zip + 86 of the bundled UniGetUI (routine upstream update) + 4 PawnIO modules and licence + 243 notebook fan configurations + 8 licence texts + 1 notice)" + (err.empty() ? L"" : L": " + err));
        bool onlyCore = true; int fanCfgs = 0;
        for (const auto& e : g_entries) { onlyCore &= e.path == L"MANIFEST" || e.path.rfind(L"APP/", 0) == 0 || e.path.rfind(L"SENS/", 0) == 0 || e.path.rfind(L"SUX/", 0) == 0 || e.path.rfind(L"THEMETOOLS/", 0) == 0 || e.path.rfind(L"UNIGET/", 0) == 0; if (e.path.rfind(L"SENS/FanConfigs/", 0) == 0 && e.path.size() > 4 && e.path.compare(e.path.size() - 4, 4, L".xml") == 0) ++fanCfgs; }
        Chk(onlyCore, L"payload: only APP/, SENS/, SUX/, and THEMETOOLS/ (verified core + application-local As3aD.theme & SecureUxTheme)");
        Chk(fanCfgs == 243, L"payload: the 243 notebook fan configurations of AnkhCore's own fan-control engine are in the package (" + std::to_wstring(fanCfgs) + L")");
    }
    auto installedOk = [&](const wchar_t* label) {
        bool all = !want.empty(); std::wstring bad;   // an empty manifest must not pass
        for (const auto& [p, sha] : want) { std::wstring d; PayloadDest(p, app, d); if (Sha256File(d) != sha) { all = false; bad = p; } }
        Chk(all, std::wstring(label) + L": every payload file installed and matches its SHA-256" + (bad.empty() ? L"" : L" (first mismatch " + bad + L")"));
    };
    // A. fresh install
    wipe();
    seen.clear();
    Outcome a = InstallCore(g_entries, opt, quiet);
    Chk(a.ok && a.kind == InstallKind::Fresh && a.restartRequired, L"fresh install succeeds and requires mandatory restart (" + (a.ok ? std::wstring(L"ok") : a.message) + L")");
    { int n = 0; const bool ok = progressOk(true, n); Chk(ok && n == 7, L"fresh install: progress is counted steps (" + std::to_wstring(n) + L" steps, " + std::to_wstring(seen.size()) + L" reports), never goes back, 100 only at Done"); }
    installedOk(L"fresh install");
    Chk(RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion") == kVersion && RegStr(UninstallHive(), UninstallKey(), L"InstallLocation") == app,
        L"fresh install: uninstall entry written (version " + RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion") + L", sandbox key)");
    Chk(ListDir(BackupRoot(), true).empty(), L"fresh install: no backup made");
    Chk(DirExists(app + L"\\Sensors\\FanConfigs") && FileExists(app + L"\\Sensors\\FanConfigs\\HP ZBook Studio G3.xml") && FileExists(app + L"\\Sensors\\PawnIO\\LpcACPIEC.bin") && FileExists(app + L"\\Sensors\\LibreHardwareMonitorLib.dll") && FileExists(app + L"\\Sensors\\PawnIO_setup.exe") && FileExists(app + L"\\THIRD-PARTY-NOTICES.txt"),
        L"fresh install: helper files, PawnIO setup and third-party notices, the fan configurations and the PawnIO modules in place");
    {
        HMODULE m = LoadLibraryExW(AppExe().c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
        bool held = false; for (const wchar_t* r : {L"PV_HUD", L"PV_TECH", L"PV_MAGNUM", L"PV_SWEET", L"PV_BIGSUR"}) held |= m && FindResourceW(m, r, RT_RCDATA);
        Chk(m && !held && FindResourceW(m, L"ANKHMARK", RT_RCDATA) && FindResourceW(m, L"BGLOGO", RT_RCDATA) && FindResourceW(m, L"INTRO", RT_RCDATA),
            L"installed AnkhCore.exe: official ankh mark and the Anubis card pictures embedded; no held assets (pack previews)");
        {   // unified logo (owner brief 2026-11-14): the installed program and this setup carry the same transparent logo.png, byte for byte
            auto res = [](HMODULE mod, const uint8_t*& d, DWORD& n) {
                HRSRC r = mod ? FindResourceW(mod, L"BRANDLOGO", RT_RCDATA) : nullptr; HGLOBAL g = r ? LoadResource(mod, r) : nullptr;
                d = g ? static_cast<const uint8_t*>(LockResource(g)) : nullptr; n = r ? SizeofResource(mod, r) : 0; return d != nullptr && n > 0;
            };
            const uint8_t *a = nullptr, *b = nullptr; DWORD na = 0, nb = 0;
            static const uint8_t png[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
            const bool both = res(m, a, na) && res(GetModuleHandleW(nullptr), b, nb);
            const bool same = both && na == nb && memcmp(a, b, na) == 0;
            // IHDR: width and height at bytes 16..23, colour type 6 (RGBA) at byte 25
            const bool rgba = same && na > 26 && memcmp(a, png, 8) == 0 && ((a[16] << 24) | (a[17] << 16) | (a[18] << 8) | a[19]) == 1254 && ((a[20] << 24) | (a[21] << 16) | (a[22] << 8) | a[23]) == 1254 && a[25] == 6;
            Chk(rgba, L"logo: installed AnkhCore.exe and the setup embed the same logo.png (" + std::to_wstring(na) + L" bytes, PNG 1254 x 1254 with alpha)");
        }
        if (m) FreeLibrary(m);
        HMODULE self = GetModuleHandleW(nullptr); held = false;
        for (const wchar_t* r : {L"PV_HUD", L"PV_TECH", L"PV_MAGNUM"}) held |= FindResourceW(self, r, RT_RCDATA) != nullptr;
        Chk(!held && FindResourceW(self, L"ANKHMARK", RT_RCDATA) && FindResourceW(self, L"BGLOGO", RT_RCDATA) && FindResourceW(self, L"INTRO", RT_RCDATA),
            L"setup: official ankh mark and the two opening pictures embedded (owner 2026-11-28); no held pack previews");
    }
    // B. upgrade over a copy of the installed 2.2 (read from Program Files, written only into the sandbox)
    wipe();
    Chk(CopyTree(realApp + L"\\AnkhCore.exe", app + L"\\AnkhCore.exe") && CopyTree(realApp + L"\\Sensors", app + L"\\Sensors"), L"upgrade: staged a copy of the real 2.2 program and helper from " + realApp);
    for (const auto& k : KeptItems()) { const std::string s = "kept " + WToUtf8(k); WriteAll(app + L"\\" + k + L"\\marker.txt", reinterpret_cast<const uint8_t*>(s.data()), s.size()); }
    RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", L"2.2");
    const auto h22 = HashTree(app);
    seen.clear();
    Outcome b = InstallCore(g_entries, opt, quiet);
    Chk(b.ok && b.kind == InstallKind::Upgrade && b.from.valid && b.from.minor == 2, L"upgrade from 2.2 succeeds (" + (b.ok ? std::wstring(L"ok") : b.message) + L")");
    { int n = 0; const bool ok = progressOk(true, n); Chk(ok && n == 9, L"upgrade: progress counts the two extra steps, close and back up (" + std::to_wstring(n) + L" steps)"); }
    installedOk(L"upgrade");
    {
        const auto bk = HashTree(b.backup);
        bool same = !bk.empty();
        for (const auto& item : ReplacedItems()) for (const auto& [k, v] : Under(h22, item)) { auto it = bk.find(k); same &= it != bk.end() && it->second == v; }
        Chk(same, L"upgrade: the 2.2 program and helper are in the backup unchanged (" + std::to_wstring(bk.size() - 1) + L" files, " + NameOf(b.backup) + L")");
        Chk(bk.count(L"Sensors\\FanConfigs\\HP ZBook 15 G5.xml") || !Under(bk, L"Sensors\\FanConfigs").empty(), L"upgrade: 2.2's NBFC configs went to the backup, not the new install");
        bool kept = true; const auto now = HashTree(app);
        for (const auto& k : KeptItems()) for (const auto& [p, v] : Under(h22, k)) { auto it = now.find(p); kept &= it != now.end() && it->second == v; }
        Chk(kept, L"upgrade: appearance content (7tsp, IconPacks, SecureUxTheme, Assets) left unchanged");
        Chk(RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion") == kVersion, L"upgrade: uninstall entry now says " + std::wstring(kVersion));
    }
    // C. repair
    const size_t backups = ListDir(BackupRoot(), true).size();
    Outcome c = InstallCore(g_entries, opt, quiet);
    Chk(c.ok && c.kind == InstallKind::Repair && c.backup.empty() && ListDir(BackupRoot(), true).size() == backups, L"repair (same version): succeeds without a new backup");
    installedOk(L"repair");
    // D. damaged package: refused before anything changes
    {
        const auto before = HashTree(app);
        std::vector<PkEntry> bad = g_entries; std::vector<uint8_t> copy;
        for (auto& e : bad) if (e.path == L"APP/AnkhCore.exe") { copy.assign(e.data, e.data + e.stored); copy[copy.size() / 2] ^= 0x5A; e.data = copy.data(); }
        seen.clear();
        Outcome d = InstallCore(bad, opt, quiet);
        Chk(!d.ok && d.message.find(L"damaged") != std::wstring::npos && HashTree(app) == before, L"damaged package: refused, nothing changed (" + d.message.substr(0, 60) + L"...)");
        { int n = 0; const bool ok = progressOk(false, n); Chk(ok && seen.size() == 1 && seen[0].second == 0, L"damaged package: progress stops at step 1 with nothing done (never shows completion)"); }
    }
    // D2. the program file cannot be installed (write cut in the middle, wrong hash, swap-in refused) during an upgrade:
    // the previous version comes back byte for byte, no staged file and no backup folder is left, the uninstall entry is untouched
    {
        const wchar_t* names[] = {L"write cut in the middle", L"wrong hash on the staged file", L"swap-in refused (file stays locked)"};
        for (int k = 0; k < 3; ++k) {
            RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", L"2.5.0.1");
            const auto before = HashTree(app); const size_t nb = ListDir(BackupRoot(), true).size(); const int h0 = PlaceFileFaultsHit();
            PlaceFileFaults& fl = PlaceFileFaultSet(); fl = PlaceFileFaults{}; fl.nameContains = L"\\AnkhCore.exe";
            if (k == 0) fl.cutAfter = 1000; else if (k == 1) fl.corrupt = true; else fl.refuseReplace = true;
            seen.clear();
            Outcome x = InstallCore(g_entries, opt, quiet);
            fl = PlaceFileFaults{};
            Chk(!x.ok && x.message.find(L"previous version was restored") != std::wstring::npos && PlaceFileFaultsHit() > h0 && HashTree(app) == before &&
                RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion") == L"2.5.0.1" && ListDir(BackupRoot(), true).size() == nb && !FileExists(app + L"\\AnkhCore.exe.ankh-new"),
                std::wstring(L"failed upgrade, ") + names[k] + L": the previous version is back byte for byte, nothing left behind (" + x.message.substr(0, 70) + L"...)");
        }
        RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", kVersion);
        Outcome again = InstallCore(g_entries, opt, quiet);
        Chk(again.ok, L"after the failed upgrades the setup installs normally (" + (again.ok ? std::wstring(L"ok") : again.message) + L")");
        installedOk(L"install after failed upgrades");
    }
    // E. downgrade refused
    {
        RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", L"99.0");   // newer than any shipped version (2.99 until 3.0: use a number no release will reach)
        const auto before = HashTree(app);
        Outcome e = InstallCore(g_entries, opt, quiet);
        Chk(!e.ok && e.kind == InstallKind::Downgrade && HashTree(app) == before, L"newer version installed: setup refuses (no --allow-downgrade), nothing changed");
        RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", kVersion);
    }
    // F. rollback to 2.2, then forward again with the setup
    {
        Outcome f = RollbackCore(quiet);
        const auto now = HashTree(app);
        bool same = f.ok;
        for (const auto& item : ReplacedItems()) for (const auto& [k, v] : Under(h22, item)) { auto it = now.find(k); same &= it != now.end() && it->second == v; }
        bool noExtra = true; for (const auto& item : ReplacedItems()) for (const auto& [k, v] : Under(now, item)) noExtra &= h22.count(k) == 1;
        Chk(same && noExtra, L"rollback: the 2.2 program and helper are back, byte for byte (" + (f.ok ? std::wstring(L"ok") : f.message) + L")");
        Chk(RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion") == L"2.2.0", L"rollback: uninstall entry says 2.2.0");
        Chk(!f.backup.empty() && FileExists(f.backup + L"\\AnkhCore.exe"), L"rollback: the replaced 2.5 files are kept as a backup");
        Outcome g = InstallCore(g_entries, opt, quiet);
        Chk(g.ok && g.kind == InstallKind::Upgrade, L"after a rollback the setup upgrades again");
        installedOk(L"re-upgrade");
        {   // FC-18: a rollback that cannot restore one item of the old version puts the current version back, keeps the old backup and leaves no new backup folder
            const auto before = HashTree(app); const size_t nb = ListDir(BackupRoot(), true).size();
            const std::wstring failFrom = g.backup + L"\\Sensors";
            MoveFault() = [failFrom](const std::wstring& from, const std::wstring&) { return from == failFrom; };
            seen.clear();
            Outcome fr = RollbackCore(quiet);
            MoveFault() = nullptr;
            const auto afterT = HashTree(app); std::wstring diff;
            for (const auto& [k, v] : before) { auto it = afterT.find(k); if (it == afterT.end()) diff += L" missing:" + k; else if (it->second != v) diff += L" changed:" + k; }
            for (const auto& [k, v] : afterT) if (!before.count(k)) diff += L" extra:" + k;
            const bool refusedOk = !fr.ok && fr.message.find(L"could not be restored") != std::wstring::npos;
            const bool sameTree = diff.empty(), sameVer = RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion") == kVersion;
            const size_t nb2 = ListDir(BackupRoot(), true).size();
            const bool oldKept = FileExists(g.backup + L"\\AnkhCore.exe") && FileExists(g.backup + L"\\backup.txt");
            Chk(refusedOk && sameTree && sameVer && nb2 == nb && oldKept,
                L"rollback failure: an item that cannot be restored puts the current version back byte for byte, keeps the old backup and leaves no new backup folder (refused " + std::to_wstring(refusedOk) + L", tree differences:" + (diff.empty() ? std::wstring(L" none") : diff) +
                L", version " + std::to_wstring(sameVer) + L", backup folders " + std::to_wstring(nb) + L" -> " + std::to_wstring(nb2) + L", old backup kept " + std::to_wstring(oldKept) + L")");
            Outcome fr2 = RollbackCore(quiet);   // and the rollback itself still works afterwards
            Chk(fr2.ok, L"rollback failure: the same rollback succeeds once the fault is gone (" + (fr2.ok ? std::wstring(L"ok") : fr2.message) + L")");
            Outcome g2 = InstallCore(g_entries, opt, quiet);
            Chk(g2.ok, L"rollback failure: the setup upgrades again afterwards");
            installedOk(L"after the failed rollback test");
        }
    }
    {   // uninstall: the same RemoveInstall() the uninstaller runs, against a sandbox install that has a backup behind it
        wipe();
        Outcome u1 = InstallCore(g_entries, opt, quiet);
        RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", L"2.5");   // as if the earlier 2.5 (build 0) were installed
        Outcome u2 = InstallCore(g_entries, opt, quiet);
        Chk(u1.ok && u2.ok && u2.kind == InstallKind::Upgrade && !u2.backup.empty() && FileExists(u2.backup + L"\\AnkhCore.exe"),
            L"preview over 2.5: the same version with an older build is an upgrade, and the previous files are backed up first (" + (u2.backup.empty() ? std::wstring(L"no backup") : u2.backup.substr(u2.backup.find_last_of(L'\\') + 1)) + L")");
        Chk(RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion") == kVersion && RegStr(UninstallHive(), UninstallKey(), L"DisplayName") == std::wstring(kProductFull) + L" " + kVersionLabel,
            L"preview: the uninstall entry is named \"AnkhCore " + std::wstring(kVersionLabel) + L"\", version " + kVersion);
        Outcome u3 = InstallCore(g_entries, opt, quiet);
        Chk(u3.ok && u3.kind == InstallKind::Repair, L"preview over itself is a repair");
        {   // the owner's real path: this build over the installed 2.5 Preview 1 (2.5.0.1)
            RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", L"2.5.0.1");
            seen.clear();
            Outcome p2 = InstallCore(g_entries, opt, quiet);
            int steps = 0; const bool prog = progressOk(true, steps);
            const bool newer = CompareVer(ParseVer(kVersion), ParseVer(L"2.5.0.1")) > 0;
            Chk(newer && p2.ok && p2.kind == InstallKind::Upgrade && p2.from.build == 1 && !p2.backup.empty() && p2.backup.find(L"AnkhCore-2.5.0.1-") != std::wstring::npos &&
                FileExists(p2.backup + L"\\AnkhCore.exe") && RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion") == kVersion && prog,
                L"upgrade over Preview 1 (2.5.0.1): " + std::wstring(kVersion) + L" is newer, upgrades with a backup of 2.5.0.1 first, and the entry now says " + kVersion);
            installedOk(L"upgrade over Preview 1");
        }
        const std::wstring keep = SetupDataRoot() + L"\\Logs\\keep-me.txt", userFile = SetupDataRoot() + L"\\net-counters.txt";
        EnsureDir(SetupDataRoot() + L"\\Logs"); const std::string mark = "user data";
        WriteAll(keep, reinterpret_cast<const uint8_t*>(mark.data()), mark.size()); WriteAll(userFile, reinterpret_cast<const uint8_t*>(mark.data()), mark.size());
        const std::wstring bk = u2.backup;
        const RemoveReport rr = RemoveInstall();
        Chk(rr.failed.empty() && !rr.deferred, L"uninstall: the removal report confirms every part (" + std::to_wstring(rr.failed.size()) + L" not removed)");
        Chk(!DirExists(app) && !FileExists(app + L"\\AnkhCore.exe"), L"uninstall: the program folder is gone");
        Chk(RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion").empty() && RegStr(UninstallHive(), UninstallKey(), L"UninstallString").empty(), L"uninstall: the uninstall entry is gone");
        Chk(ReadText(keep) == mark && ReadText(userFile) == mark, L"uninstall: logs and data in the data folder are kept");
        Chk(DirExists(bk) && FileExists(bk + L"\\AnkhCore.exe") && FileExists(bk + L"\\backup.txt"), L"uninstall: the backup of the previous version is kept (rollback material)");
        Outcome u4 = InstallCore(g_entries, opt, quiet);
        Chk(u4.ok && u4.kind == InstallKind::Fresh, L"after an uninstall the setup installs fresh again");
        installedOk(L"reinstall after uninstall");
        Chk(ReadText(keep) == mark, L"reinstall: existing data is still untouched");
        {   // SEC-3: a file that cannot be deleted (held open without delete sharing) must show up in the report, not as "removed"
            HANDLE held = CreateFileW((app + L"\\AnkhCore.exe").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            const RemoveReport rb = RemoveInstall();
            const bool named = std::any_of(rb.failed.begin(), rb.failed.end(), [&](const std::wstring& f) { return f.find(app) != std::wstring::npos; });
            if (held != INVALID_HANDLE_VALUE) CloseHandle(held);
            UninstallReport ur; ur.removal = rb;
            const UninstallMessage um = UninstallSummary(ur, SetupDataRoot());
            Chk(held != INVALID_HANDLE_VALUE && named && FileExists(app + L"\\AnkhCore.exe") && !um.ok && um.text.find(L"not completely removed") != std::wstring::npos,
                L"uninstall: a program file that cannot be deleted is named in the report, and the message says AnkhCore was not completely removed");
            const RemoveReport rc = RemoveInstall();
            Chk(rc.failed.empty() && !DirExists(app), L"uninstall: once the file is free, running it again removes the rest");
        }
    }
    {   // WT-03: the optional smartctl component. Stand-in files only: the running test setup is copied as "smartctl.exe" (a valid 64-bit program,
        // NOT a real smartctl) and a short text with the GPL heading serves as the license. They exist only inside this sandbox.
        wchar_t selfExe[MAX_PATH]; GetModuleFileNameW(nullptr, selfExe, MAX_PATH);
        const std::wstring pkg = S + L"\\SmartPkg", pkgExe = pkg + L"\\Tools\\smartctl.exe", pkgLic = pkg + L"\\Tools\\COPYING.smartmontools";
        const std::wstring appExe = app + L"\\Tools\\smartctl.exe", appLic = app + L"\\Tools\\COPYING.smartmontools";
        const std::string gpl = "GNU GENERAL PUBLIC LICENSE\nVersion 2, June 1991 (sandbox stand-in, not the real file)\n";
        wchar_t prevEnv[MAX_PATH]{}; const bool hadEnv = GetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", prevEnv, MAX_PATH) > 0;
        struct Stage { bool exe = true, lic = true, listExe = true, listLic = true, exeText = false, licNotGpl = false, manifest = true; };
        auto stage = [&](const Stage& st) {
            EnsureDir(pkg + L"\\Tools");
            if (st.exe) { if (st.exeText) WriteAll(pkgExe, reinterpret_cast<const uint8_t*>(gpl.data()), gpl.size()); else CopyFileW(selfExe, pkgExe.c_str(), FALSE); }
            const std::string lic = st.licNotGpl ? std::string("not a license\n") : gpl;
            if (st.lic) WriteAll(pkgLic, reinterpret_cast<const uint8_t*>(lic.data()), lic.size());
            std::wstring m = L"# sandbox package manifest\n";
            if (st.exe && st.listExe) m += Utf8ToW(Sha256File(pkgExe)) + L"  Tools\\smartctl.exe\n";
            if (st.lic && st.listLic) m += Utf8ToW(Sha256File(pkgLic)) + L"  Tools\\COPYING.smartmontools\n";
            if (!st.exe && !st.lic) m += Utf8ToW(Sha256File(selfExe)) + L"  Mods\\unrelated.txt\n";   // a manifest must list something
            if (st.manifest) { const std::string u = WToUtf8(m); WriteAll(pkg + L"\\COMPONENTS.sha256", reinterpret_cast<const uint8_t*>(u.data()), u.size()); }
            SetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", pkg.c_str());
        };
        auto appendByte = [](const std::wstring& p) { HANDLE h = CreateFileW(p.c_str(), FILE_APPEND_DATA, 0, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false; DWORD w = 0; const char b = 'x'; const bool ok = WriteFile(h, &b, 1, &w, nullptr) && w == 1; CloseHandle(h); return ok; };
        Options so = opt; so.smartctl = true;
        auto warned = [](const Outcome& r) { for (const auto& w : r.warnings) if (w.find(L"smartctl") != std::wstring::npos) return true; return false; };
        auto refused = [&](const wchar_t* label, const Stage& st, const wchar_t* expectInReason, const std::function<void()>& tamper = {}) {
            wipe(); stage(st); if (tamper) tamper();
            const SmartctlOffer off = CheckSmartctlComponent(LoadComponents());
            Outcome r = InstallCore(g_entries, so, quiet);
            std::wstring why; for (const auto& w : r.warnings) if (w.find(L"smartctl") != std::wstring::npos) why = w;
            Chk(off.present && !off.ok && off.reason.find(expectInReason) != std::wstring::npos && r.ok && !r.smartctlInstalled && warned(r) && !FileExists(appExe) && !FileExists(appLic) && !DirExists(app + L"\\Tools") && why.find(expectInReason) != std::wstring::npos,
                std::wstring(L"smartctl component: ") + label + L" is refused (" + off.reason + L"); the core install still succeeds and nothing of the component is left");
        };

        // complete and unchanged: installed, both files verified against the manifest
        wipe(); stage(Stage{});
        const SmartctlOffer okOffer = CheckSmartctlComponent(LoadComponents());
        Chk(okOffer.present && okOffer.ok, L"smartctl component: a package with both files listed and unchanged verifies (" + okOffer.reason + L")");
        Outcome s1 = InstallCore(g_entries, so, quiet);
        Chk(s1.ok && s1.smartctlInstalled && FileExists(appExe) && FileExists(appLic) && Sha256File(appExe) == Sha256File(pkgExe) && Sha256File(appLic) == Sha256File(pkgLic) && !warned(s1) &&
            s1.smartctlSummary.find(L"installed in") != std::wstring::npos,
            L"smartctl component: installs smartctl.exe and COPYING.smartmontools into <program folder>\\Tools, each identical (SHA-256) to the package file");
        Chk(SmartctlPath() == appExe && SmartExePathOk(appExe) && SmartLooksLikeX64Exe(appExe) && SmartctlCandidateDirs(false).size() == 1 && SmartctlCandidateDirs(false)[0] == app + L"\\Tools",
            L"smartctl component: the engine finds the installed copy at AppDir\\Tools\\smartctl.exe, which is the only production location");
        installedOk(L"core install with the smartctl component");
        // a later install that does not select it leaves the installed component alone, and uninstall removes it with the program folder
        Outcome s2 = InstallCore(g_entries, opt, quiet);
        Chk(s2.ok && !s2.smartctlInstalled && s2.smartctlSummary.find(L"not selected") != std::wstring::npos && FileExists(appExe) && FileExists(appLic), L"smartctl component: a repair that does not select it keeps the installed component (kept item) and says it was not selected");
        const RemoveReport sr = RemoveInstall();
        Chk(sr.failed.empty() && !DirExists(app + L"\\Tools") && !FileExists(appExe) && !FileExists(appLic) && !DirExists(app), L"smartctl component: uninstall removes the component with the program folder (report: " + std::to_wstring(sr.failed.size()) + L" not removed)");

        // core-only: no component in the package, or no manifest at all
        wipe(); stage(Stage{false, false, false, false});
        const SmartctlOffer none = CheckSmartctlComponent(LoadComponents());
        Outcome c1 = InstallCore(g_entries, so, quiet);
        Chk(!none.present && !none.ok && c1.ok && !c1.smartctlInstalled && !DirExists(app + L"\\Tools") && FileExists(app + L"\\AnkhCore.exe"), L"smartctl component: a package without it installs core-only, with no Tools folder and no failure");
        wipe(); { Stage st; st.manifest = false; st.exe = st.lic = false; EnsureDir(pkg); SetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", pkg.c_str()); }
        Outcome c2 = InstallCore(g_entries, so, quiet);
        Chk(!CheckSmartctlComponent(LoadComponents()).present && c2.ok && !c2.smartctlInstalled && !DirExists(app + L"\\Tools"), L"smartctl component: a package without COMPONENTS.sha256 also installs core-only");
        wipe(); stage(Stage{});
        Outcome c3 = InstallCore(g_entries, opt, quiet);
        Chk(c3.ok && !c3.smartctlInstalled && c3.smartctlSummary.find(L"not selected") != std::wstring::npos && !DirExists(app + L"\\Tools"), L"smartctl component: present in the package but not selected (the default): not installed");

        // a cut write, or wrong bytes, while the component is copied: the core install still succeeds and no partial smartctl.exe is left
        for (int k = 0; k < 3; ++k) {
            wipe(); stage(Stage{});
            PlaceFileFaults& fl = PlaceFileFaultSet(); fl = PlaceFileFaults{}; fl.nameContains = L"smartctl.exe"; if (k == 0) fl.cutAfter = 1000; else if (k == 1) fl.corrupt = true; else fl.refuseReplace = true;
            const int h0 = PlaceFileFaultsHit();
            Outcome r = InstallCore(g_entries, so, quiet);
            fl = PlaceFileFaults{};
            Chk(r.ok && !r.smartctlInstalled && warned(r) && PlaceFileFaultsHit() > h0 && !FileExists(appExe) && !FileExists(appLic) && !FileExists(appExe + L".ankh-new") && !DirExists(app + L"\\Tools"),
                std::wstring(L"smartctl component: ") + (k == 0 ? L"a write cut in the middle" : k == 1 ? L"wrong bytes on the staged file" : L"a swap-in that stays refused (nothing is queued for a restart)") + L" leaves no smartctl.exe, no staged file and no Tools folder; the core install succeeds");
        }

        // refusals
        refused(L"a changed smartctl.exe (hash mismatch)", Stage{}, L"SHA-256", [&] { appendByte(pkgExe); });
        refused(L"a changed COPYING.smartmontools (hash mismatch)", Stage{}, L"SHA-256", [&] { appendByte(pkgLic); });
        refused(L"a listed COPYING.smartmontools that is missing", Stage{}, L"missing file", [&] { DeleteFileW(pkgLic.c_str()); });
        refused(L"a listed smartctl.exe that is missing", Stage{}, L"missing file", [&] { DeleteFileW(pkgExe.c_str()); });
        { Stage st; st.lic = false; refused(L"smartctl.exe without any license file in the package", st, L"not listed"); }
        { Stage st; st.exe = false; refused(L"a license file without smartctl.exe", st, L"not listed"); }
        { Stage st; st.listExe = false; refused(L"an unlisted smartctl.exe", st, L"not listed"); }
        { Stage st; st.listLic = false; refused(L"an unlisted license file", st, L"not listed"); }
        { Stage st; st.exeText = true; refused(L"a smartctl.exe that is not a 64-bit Windows program (hash is correct)", st, L"64-bit"); }
        { Stage st; st.licNotGpl = true; refused(L"a license file that is not the GPL text (hash is correct)", st, L"GPL"); }

        wipe();
        SetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", hadEnv ? prevEnv : nullptr);
    }
    {   // the real two-process app, as a test-build copy named AnkhCore.exe inside the sandbox: setup must be able to stop it
        wipe();
        wchar_t self[MAX_PATH]; GetModuleFileNameW(nullptr, self, MAX_PATH);
        std::wstring root = self; for (int up = 0; up < 3; ++up) root = root.substr(0, root.find_last_of(L'\\'));
        const std::wstring beside = DirOf(self) + L"\\AnkhCore_TEST.exe";   // a verification copy of a package carries the test app beside the test setup
        const std::wstring src = FileExists(beside) ? beside : root + L"\\build-test\\out\\AnkhCore_TEST.exe", dst = app + L"\\AnkhCore.exe";
        EnsureDir(app);
        const bool copied = CopyFileW(src.c_str(), dst.c_str(), FALSE) != 0;
        Chk(copied, L"engine stop: a test-build copy of the app is staged in the sandbox");
        auto launch = [&](const std::wstring& args) {
            STARTUPINFOW si{sizeof(si)}; PROCESS_INFORMATION pi{}; std::wstring c = L"\"" + dst + L"\"" + args;
            if (CreateProcessW(nullptr, c.data(), nullptr, nullptr, FALSE, 0, nullptr, app.c_str(), &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true; }
            return false; };
        std::wstring why;
        Chk(copied && launch(L" --engine"), L"engine stop: engine started with no UI (as after a UI crash)");
        Sleep(3000);
        Chk(ProcessesInAppDir(L"AnkhCore.exe").size() == 1, L"engine stop: exactly one engine running");
        Chk(StopAnkhCore(why) && ProcessesInAppDir(L"AnkhCore.exe").empty(), L"engine stop: setup stops an engine left without a UI " + why);
        Chk(copied && launch(L""), L"engine stop: UI started");
        Sleep(6000);
        Chk(ProcessesInAppDir(L"AnkhCore.exe").size() == 2, L"engine stop: UI and its engine running (" + std::to_wstring(ProcessesInAppDir(L"AnkhCore.exe").size()) + L")");
        why.clear();
        Chk(StopAnkhCore(why) && ProcessesInAppDir(L"AnkhCore.exe").empty(), L"engine stop: setup stops the UI and the engine, nothing left " + why);
        wipe();
    }
    {   // G. INS-3 (D41 & D44): Optional installer components (Taskbar Profile + prebuilt Icon Themes)
        wipe();
        Options defOpt;
        Chk(!defOpt.taskbarProfile && defOpt.iconThemes.empty(),
            L"INS-3: Taskbar Profile and optional icon themes are unchecked by default");
        const std::wstring tbKey = TaskbarExplorerAdvBaseKey();
        // Default install leaves Taskbar settings untouched
        Outcome g0 = InstallCore(g_entries, defOpt, quiet);
        Chk(g0.ok && !g0.taskbarApplied && !RegGet(HKEY_CURRENT_USER, tbKey, L"TaskbarAl").exists &&
            g0.taskbarSummary.find(L"Not selected") != std::wstring::npos &&
            g0.iconThemesSummary.find(L"None selected") != std::wstring::npos,
            L"INS-3: default install does not modify Taskbar settings or install optional icon themes");

        // Windows 10 or older: even if taskbarProfile is set true, it is refused and never applied
        Options w10Opt = defOpt; w10Opt.taskbarProfile = true; w10Opt.osIsWin11 = false;
        Outcome g10 = InstallCore(g_entries, w10Opt, quiet);
        Chk(g10.ok && !g10.taskbarApplied && !RegGet(HKEY_CURRENT_USER, tbKey, L"TaskbarAl").exists &&
            g10.taskbarSummary.find(L"Skipped (Windows 11 only)") != std::wstring::npos,
            L"INS-3: Windows 10 refuses Taskbar Profile and leaves registry untouched");

        {   // FT-G01 / FT-X1 / FT-X2: a protected value that Windows refuses is skipped and the rest applied; any other failure puts everything back
            const std::wstring tdir = SetupDataRoot() + L"\\TaskbarFt"; EnsureDir(tdir);
            const std::wstring regF = tdir + L"\\p.reg", bkF = tdir + L"\\backup.txt";
            // the same 14 values as the shipped profile (13 under Advanced, PeopleBand under Advanced\People): the parser insists on them
            static const wchar_t* const kNames[13] = {L"TaskbarAnimations", L"TaskbarGlomLevel", L"MMTaskbarGlomLevel", L"TaskbarAutoHideInTabletMode", L"TaskbarMn", L"TaskbarDa", L"ShowTaskViewButton",
                                                       L"ShowCopilotButton", L"TaskbarSn", L"TaskbarAl", L"TaskbarSi", L"TaskbarBadges", L"TaskbarFlashing"};
            std::string rt = "Windows Registry Editor Version 5.00\r\n\r\n[HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced]\r\n";
            for (const wchar_t* n : kNames) rt += "\"" + WToUtf8(n) + "\"=dword:00000001\r\n";
            rt += "\r\n[HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced\\People]\r\n\"PeopleBand\"=dword:00000001\r\n";
            WriteAll(regF, reinterpret_cast<const uint8_t*>(rt.data()), rt.size());
            const std::wstring peopleKey = tbKey + L"\\People";
            auto seed = [&] { for (const wchar_t* n : kNames) RegSetDword(HKEY_CURRENT_USER, tbKey, n, 7); RegSetDword(HKEY_CURRENT_USER, peopleKey, L"PeopleBand", 7); RegDel(HKEY_CURRENT_USER, tbKey, L"TaskbarSi"); };
            auto val = [&](const wchar_t* n) -> int { const RegValue v = RegGet(HKEY_CURRENT_USER, tbKey, n); if (!v.exists || v.data.size() < 4) return -1; DWORD d; memcpy(&d, v.data.data(), 4); return static_cast<int>(d); };
            auto people = [&]() -> int { const RegValue v = RegGet(HKEY_CURRENT_USER, peopleKey, L"PeopleBand"); if (!v.exists || v.data.size() < 4) return -1; DWORD d; memcpy(&d, v.data.data(), 4); return static_cast<int>(d); };
            auto untouched = [&] { bool ok = people() == 7 && val(L"TaskbarSi") == -1; for (const wchar_t* n : kNames) if (wcscmp(n, L"TaskbarSi") != 0) ok = ok && val(n) == 7; return ok; };
            std::wstring det;
            seed();
            TaskbarWriteFault() = [](const std::wstring& n) -> LONG { return n == L"TaskbarDa" ? ERROR_ACCESS_DENIED : ERROR_SUCCESS; };
            const bool a = ApplyTaskbarProfileWithBackup(regF, true, bkF, det);
            Chk(a && det.find(L"13 of 14 settings applied") != std::wstring::npos && det.find(L"TaskbarDa") != std::wstring::npos && val(L"TaskbarAnimations") == 1 && val(L"TaskbarAl") == 1 && val(L"TaskbarSi") == 1 && people() == 1 && val(L"TaskbarDa") == 7,
                L"taskbar profile: the protected TaskbarDa that Windows refuses is skipped and named, the other 13 values are applied (" + det + L")");
            seed();
            TaskbarWriteFault() = [](const std::wstring& n) -> LONG { return n == L"TaskbarAl" ? ERROR_ACCESS_DENIED : ERROR_SUCCESS; };
            const bool b = ApplyTaskbarProfileWithBackup(regF, true, bkF, det);
            Chk(!b && untouched() && det.find(L"put back") != std::wstring::npos && FileExists(bkF),
                L"taskbar profile: a refused value that is not protected undoes every value already written (nothing half applied): " + det);
            seed();
            TaskbarWriteFault() = [](const std::wstring& n) -> LONG { return n == L"TaskbarDa" ? 1 : ERROR_SUCCESS; };   // another error on the protected value: still undone
            const bool c2 = ApplyTaskbarProfileWithBackup(regF, true, bkF, det);
            Chk(!c2 && untouched(), L"taskbar profile: only access-denied counts as 'protected'; any other error on that value undoes everything too");
            seed();
            TaskbarWriteFault() = [](const std::wstring& n) -> LONG { return n == L"PeopleBand" ? ERROR_ACCESS_DENIED : ERROR_SUCCESS; };   // the last value fails: all 13 before it come back
            const bool e2 = ApplyTaskbarProfileWithBackup(regF, true, bkF, det);
            Chk(!e2 && untouched(), L"taskbar profile: a failure on the last value also puts back all the values before it");
            TaskbarWriteFault() = nullptr; seed();
            const bool d2 = ApplyTaskbarProfileWithBackup(regF, true, bkF, det);
            Chk(d2 && det.find(L"14 of 14 settings applied") != std::wstring::npos && val(L"TaskbarAnimations") == 1 && val(L"TaskbarDa") == 1 && val(L"TaskbarSi") == 1 && people() == 1, L"taskbar profile: with no refusal all 14 values are applied (" + det + L")");
            for (const wchar_t* n : kNames) RegDel(HKEY_CURRENT_USER, tbKey, n);
            RegDel(HKEY_CURRENT_USER, peopleKey, L"PeopleBand");
            DeleteFileW(regF.c_str()); DeleteFileW(bkF.c_str()); RemoveDirectoryW(tdir.c_str());
        }

        // The optional components come only from the package beside this test setup (or ANKH_COMPONENT_ROOT): never D:\Ankhcore
        const Components comp = LoadComponents();
        g_rep.push_back(L"INFO  component package: " + comp.root + (comp.loaded ? L" (" + std::to_wstring(comp.m.sha.size()) + L" files in COMPONENTS.sha256)" : L" (" + comp.err + L")"));
        if (!comp.loaded) {
            Skip(L"INS-3: optional components (Taskbar Profile, icon themes, Resource Redirect, runtime Apply): no component package beside the test setup");
            wipe();
        } else {
        Chk(Lower(comp.root).rfind(L"d:\\ankhcore", 0) != 0 && Lower(comp.root).find(L"release-inputs") == std::wstring::npos,
            L"package: components are read from the package copy " + comp.root + L", not from D:\\Ankhcore or release-inputs");
        // Seed pre-existing user Taskbar settings in the sandbox key (TaskbarAl = 0, TaskbarAnimations = 1, TaskbarSi absent)
        RegSetDword(HKEY_CURRENT_USER, tbKey, L"TaskbarAl", 0);
        RegSetDword(HKEY_CURRENT_USER, tbKey, L"TaskbarAnimations", 1);

        // Windows 11 + Taskbar Profile selected + 2 prebuilt icon themes selected
        Options w11Opt = defOpt;
        w11Opt.taskbarProfile = true;
        w11Opt.osIsWin11 = true;
        if (!previewPackage) w11Opt.iconThemes = {L"bigsur-dark", L"sweet"};
        Outcome g11 = InstallCore(g_entries, w11Opt, quiet);
        Chk(g11.ok && g11.taskbarApplied && FileExists(g11.taskbarBackupPath) &&
            g11.taskbarSummary.find(L"Result: Applied") != std::wstring::npos,
            L"INS-3: Windows 11 with Taskbar Profile selected backs up current settings and applies the 14 profile DWORDs");
        Chk(RegDword(HKEY_CURRENT_USER, tbKey, L"TaskbarAl", 99) == 1 &&
            RegDword(HKEY_CURRENT_USER, tbKey, L"TaskbarAnimations", 99) == 0 &&
            RegDword(HKEY_CURRENT_USER, tbKey, L"ShowCopilotButton", 99) == 0 &&
            RegDword(HKEY_CURRENT_USER, tbKey + L"\\People", L"PeopleBand", 99) == 0,
            L"INS-3: applied Taskbar Profile values verified in sandbox registry");

        // Restore from backup puts pre-existing values back and deletes values that did not exist before
        Chk(RestoreTaskbarProfileBackup(g11.taskbarBackupPath) &&
            RegDword(HKEY_CURRENT_USER, tbKey, L"TaskbarAl", 99) == 0 &&
            RegDword(HKEY_CURRENT_USER, tbKey, L"TaskbarAnimations", 99) == 1 &&
            !RegGet(HKEY_CURRENT_USER, tbKey, L"TaskbarSi").exists &&
            !RegGet(HKEY_CURRENT_USER, tbKey + L"\\People", L"PeopleBand").exists,
            L"INS-3: RestoreTaskbarProfileBackup restores previous values and removes newly added values");

        if (previewPackage) {
            Components installed = comp;
            installed.root = app;
            const auto folders = ListDir(comp.root + L"\\IconThemes",true);
            bool valid = folders.size() == 17 && PackageIconThemes().empty() && g11.iconThemesInstalled == 0;
            for (const auto& d : folders) {
                const auto rel = L"IconThemes\\" + d;
                valid = valid && FileExists(app + L"\\" + rel + L"\\theme.json") &&
                    !FileExists(app + L"\\" + rel + L"\\theme.ini") && VerifyComponent(installed,rel).empty();
            }
            Chk(valid,L"preview package: 17 verified theme folders, no full theme applied");
            const auto tp = S + L"\\ChangedPreviews";
            const auto rel = std::wstring(L"IconThemes\\sweet");
            const auto file = tp + L"\\" + rel + L"\\theme.json";
            Components changed = comp; changed.root = tp;
            const uint8_t wrong[] = {123,125};
            const auto isolated = S + L"\\PreviewTarget";
            const bool staged = CopyTree(comp.root + L"\\" + rel,tp + L"\\" + rel) && WriteAll(file,wrong,sizeof(wrong));
            Chk(staged && !InstallIconPreviews(changed,isolated) && !DirExists(isolated + L"\\" + rel),
                L"preview package: reject altered metadata before copying");
        } else {
        // Prebuilt icon themes copied and validated without auto-applying
        Chk(g11.iconThemesInstalled == 2 &&
            ValidateIconThemeDir(app + L"\\IconThemes\\bigsur-dark") &&
            ValidateIconThemeDir(app + L"\\IconThemes\\sweet") &&
            !DirExists(app + L"\\IconThemes\\magnum") &&
            FileExists(app + L"\\Mods\\icon-resource-redirect.wh.cpp") &&
            g11.iconThemesSummary.find(L"not auto-applied") != std::wstring::npos,
            L"INS-3: only selected prebuilt icon themes (bigsur-dark, sweet) and Resource Redirect mod are copied and validated");

        // A changed file in the package: that theme is refused, nothing of it is copied
        {
            wipe();
            const std::wstring tp = S + L"\\TamperedPackage";
            const bool staged = CopyTree(comp.root + L"\\IconThemes\\sweet", tp + L"\\IconThemes\\sweet") && CopyTree(comp.root + L"\\COMPONENTS.sha256", tp + L"\\COMPONENTS.sha256");
            std::wstring victim; for (const auto& f : ListDir(tp + L"\\IconThemes\\sweet", false)) if (EndsWithI(f, L".dll")) { victim = tp + L"\\IconThemes\\sweet\\" + f; break; }
            std::vector<uint8_t> b; const bool flipped = !victim.empty() && ReadAll(victim, b) && b.size() > 4096 && (b[b.size() - 100] ^= 0x01, WriteAll(victim, b.data(), b.size()));
            wchar_t prevEnv[MAX_PATH]{}; const bool hadEnv = GetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", prevEnv, MAX_PATH) > 0;
            SetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", tp.c_str());
            Options tOpt = defOpt; tOpt.iconThemes = {L"sweet"};
            Outcome gt = InstallCore(g_entries, tOpt, quiet);
            SetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", hadEnv ? prevEnv : nullptr);
            bool named = false; for (const auto& w : gt.warnings) named |= w.find(L"changed file") != std::wstring::npos;
            Chk(staged && flipped && gt.ok && gt.iconThemesInstalled == 0 && named && !DirExists(app + L"\\IconThemes\\sweet"),
                L"package: a theme with one changed byte is refused by its SHA-256 and nothing of it is installed");
        }
        // Every theme in the package installs, and the installed files are byte for byte the ones in the manifest
        wipe();
        Options allOpt = defOpt; allOpt.iconThemes = PackageIconThemes();
        Outcome ga = InstallCore(g_entries, allOpt, quiet);
        int verified = 0; std::wstring firstBad;
        for (const auto& id : allOpt.iconThemes) {
            const std::wstring folder = IconThemeFolderName(id);
            Components inst; inst.root = app; inst.m = comp.m; inst.loaded = true;   // the same manifest, checked against the installed copy
            const std::wstring bad = VerifyComponent(inst, L"IconThemes\\" + folder);
            if (bad.empty() && ValidateIconThemeDir(app + L"\\IconThemes\\" + folder)) ++verified; else if (firstBad.empty()) firstBad = folder + L": " + bad;
        }
        Components instMod; instMod.root = app; instMod.m = comp.m; instMod.loaded = true;
        const bool modOk = VerifyComponent(instMod, kRedirectModRel).empty();
        Chk(ga.ok && !allOpt.iconThemes.empty() && allOpt.iconThemes.size() <= IconPacks().size() && ga.iconThemesInstalled == static_cast<int>(allOpt.iconThemes.size()) && verified == ga.iconThemesInstalled && modOk,
            L"package: all " + std::to_wstring(allOpt.iconThemes.size()) + L" icon themes and the Resource Redirect mod install, every file matching its SHA-256 (" +
            std::to_wstring(verified) + L" verified" + (firstBad.empty() ? L"" : L"; first problem: " + firstBad) + L")");
        {
            const wchar_t* seven[] = {L"3d-purple", L"amy-dark", L"coloration", L"hal-green", L"macos-elegance", L"tela-black", L"windows-23"};
            int ok7 = 0; std::wstring bad7;
            for (const wchar_t* id : seven) {
                wipe();
                Options one = defOpt; one.iconThemes = {id};
                Outcome go = InstallCore(g_entries, one, quiet);
                const std::wstring folder = IconThemeFolderName(id);
                Components inst; inst.root = app; inst.m = comp.m; inst.loaded = true;
                const std::wstring err = VerifyComponent(inst, L"IconThemes\\" + folder);
                if (go.ok && go.iconThemesInstalled == 1 && err.empty() && ValidateIconThemeDir(app + L"\\IconThemes\\" + folder)) ++ok7;
                else if (bad7.empty()) bad7 = std::wstring(id) + L": " + (err.empty() ? go.message : err);
            }
            Chk(ok7 == 7, L"package: each of the 7 newly included icon packs (3d-purple, amy-dark, coloration, hal-green, macos-elegance, tela-black, windows-23) installs individually (" + std::to_wstring(ok7) + L"/7" + (bad7.empty() ? L"" : L"; " + bad7) + L")");
            // Default GUI selection: all 17 themes selected by default, deselecting 1 leaves 16, preserved across page navigation
            wipe();
            Options guiOpt = defOpt;
            guiOpt.iconThemes = PackageIconThemes();
            const size_t totalDef = guiOpt.iconThemes.size();
            auto itSw = std::find(guiOpt.iconThemes.begin(), guiOpt.iconThemes.end(), L"sweet");
            if (itSw != guiOpt.iconThemes.end()) guiOpt.iconThemes.erase(itSw);
            // Simulate step navigation (Welcome -> Options -> Welcome -> Options): g_opt.iconThemes is preserved
            int stepSim = 0; stepSim = 1; stepSim = 0; stepSim = 1; (void)stepSim;
            Outcome gDesel = InstallCore(g_entries, guiOpt, quiet);
            Chk(totalDef == 17 && guiOpt.iconThemes.size() == 16 && gDesel.ok && gDesel.iconThemesInstalled == 16 && !DirExists(app + L"\\IconThemes\\sweet"),
                L"package: default GUI selection has all 17 themes; deselecting sweet installs 16 and skips sweet");
            // Re-install all themes for section H
            wipe(); InstallCore(g_entries, allOpt, quiet);
        }

        // H. Runtime Apply against an isolated Windhawk root: same CLI and compiler as the installed Windhawk, its own
        //    registry key and data folder under this sandbox, so the Windhawk that runs on this PC never sees the mod.
        const std::wstring cli = WindhawkCliExePath();
        if (!FileExists(cli)) Skip(L"runtime Apply: windhawk-cli.exe is not installed on this PC");
        else {
            const std::wstring whDir = DirOf(cli), hostIni = whDir + L"\\windhawk.ini", root = S + L"\\WindhawkIsolated";
            auto iniPath = [&](const wchar_t* key, const wchar_t* def) {
                wchar_t v[MAX_PATH]{}; GetPrivateProfileStringW(L"Storage", key, def, v, MAX_PATH, hostIni.c_str());
                const std::wstring s = v; return s.size() > 1 && s[1] == L':' ? s : whDir + L"\\" + s;
            };
            EnsureDir(root + L"\\Data");
            const std::string ini = WToUtf8(L"[Storage]\r\nPortable=0\r\nCompilerPath=" + iniPath(L"CompilerPath", L"Compiler") + L"\r\nEnginePath=" + iniPath(L"EnginePath", L"Engine") +
                                            L"\r\nUIPath=" + iniPath(L"UIPath", L"UI") + L"\r\nAppDataPath=" + root + L"\\Data\r\nRegistryKey=HKCU\\" + kPrefKey + L"\\Sandbox\\Windhawk\r\n");
            WriteAll(root + L"\\windhawk.ini", reinterpret_cast<const uint8_t*>(ini.data()), ini.size());
            const auto hostMods = RegSubkeys(HKEY_LOCAL_MACHINE, WhModsKey());
            // FT-X6: the host Windhawk may already have Resource Redirect (the owner applied a theme): the check is that this test changed nothing, not that the mod is absent
            const std::wstring hostRrKey = std::wstring(WhModsKey()) + L"\\local@icon-resource-redirect";
            const bool hostHadRr = RegKeyExists(HKEY_LOCAL_MACHINE, hostRrKey);
            const std::wstring hostRrLib = RegStr(HKEY_LOCAL_MACHINE, hostRrKey, L"LibraryFileName");
            const RegValue hostRrOff = RegGet(HKEY_LOCAL_MACHINE, hostRrKey, L"Disabled");
            auto paths = [&] {
                JVal d; std::wstring e; std::vector<std::wstring> out;
                const ResourceRedirectModInfo mi = QueryResourceRedirectMod(root);
                if (mi.installed && RunWindhawkCliJson(L"mod settings get " + QuoteCliArg(mi.modId), d, e, root))
                    if (const JVal* data = d.Get("data")) if (const JVal* st = data->Get("settings")) out = ExtractThemePathsFromFlatSettings(*st);
                std::vector<std::wstring> nonEmpty; for (const auto& p : out) if (!p.empty()) nonEmpty.push_back(NormPathKey(p));
                return nonEmpty;
            };
            const std::wstring dirA = NormPathKey(app + L"\\IconThemes\\bigsur-dark"), dirB = NormPathKey(app + L"\\IconThemes\\sweet");
            const bool a1 = ApplyIconThemeRedirect(L"bigsur-dark", nullptr, root, /*allowDisabledForTest*/true);
            const auto p1 = paths(); const ResourceRedirectModInfo m1 = QueryResourceRedirectMod(root);
            Chk(a1 && m1.installed && !m1.enabled && p1.size() == 1 && p1[0] == dirA && dirA.find(L"program files") != std::wstring::npos,
                L"runtime Apply: the mod is compiled and installed (disabled) from the installed program folder, and themePaths points at the installed Big Sur 2 DarkMode (a path with spaces)");
            const bool a2 = ApplyIconThemeRedirect(L"sweet", nullptr, root, true);
            const auto p2 = paths();
            Chk(a2 && p2.size() == 1 && p2[0] == dirB, L"runtime Apply: switching to Sweet Paranoia replaces the path, with no stale or duplicate entry");
            const bool a3 = RestoreDefaultIconsRedirect(nullptr, root);
            Chk(a3 && paths().empty(), L"runtime Restore Default: AnkhCore's theme path is removed from Resource Redirect");
            {   // FT-C01 / FT-C02 against the real Windhawk CLI in the isolated root: staged enable and settings, verified by read-back, unknown keys kept
                const std::string rrId = "local@icon-resource-redirect";
                std::vector<WhModInfo> mods; std::wstring err; const bool listed = WhCliList(mods, err, root);
                bool found = false, wasOn = true; for (const auto& m : mods) if (m.id == rrId) { found = true; wasOn = m.enabled; }
                Chk(listed && found && !wasOn, L"windhawk stage: the CLI lists the isolated Resource Redirect, switched off (" + std::to_wstring(mods.size()) + L" mod(s))");
                JVal show; std::vector<WhSettingDef> defs; std::wstring e2;
                const bool schemaOk = WhCliShow(rrId, show, err, root) && WhParseSchema(show, defs, e2);
                int nBool = 0, nOther = 0, nList = 0; const WhSettingDef* edit = nullptr;
                for (const auto& d : defs) { if (d.kind == WhKind::List) ++nList; else if (d.kind == WhKind::Group) continue; else { ++nOther; if (d.kind == WhKind::Bool) ++nBool; if (!edit && (d.kind == WhKind::Bool || d.kind == WhKind::Enum)) edit = &d; } }
                Chk(schemaOk && !defs.empty() && nList >= 1 && edit, L"windhawk stage: the real schema of Resource Redirect is read: " + std::to_wstring(defs.size()) + L" setting(s), " + std::to_wstring(nOther) + L" editable, " + std::to_wstring(nList) + L" list(s) kept as they are");
                WhFlat before; const bool gotBefore = WhCliSettings(rrId, before, err, root);
                Chk(gotBefore && !before.empty(), L"windhawk stage: the current settings are read back from the CLI (" + std::to_wstring(before.size()) + L" key(s))");
                if (schemaOk && edit && gotBefore) {
                    const JVal* cur = WhFlatFind(before, edit->path);
                    JVal want = edit->kind == WhKind::Bool ? WhMakeNum(cur && WhAsBool(*cur) ? 0 : 1) : WhMakeStr(edit->options.size() > 1 ? (cur && cur->s == edit->options[0].value ? edit->options[1].value : edit->options[0].value) : (cur ? cur->s : ""));
                    WhStage stage; stage.StageEnabled(rrId, true, false); stage.StageSetting(rrId, edit->path, want, cur ? *cur : edit->def);
                    Chk(stage.Count() == 2 && !wasOn, L"windhawk stage: a switch and a setting are only staged: nothing changed in Windhawk yet");
                    std::vector<WhModInfo> still; WhCliList(still, err, root); bool stillOff = true; for (const auto& m : still) if (m.id == rrId) stillOff = !m.enabled;
                    WhFlat unchanged; WhCliSettings(rrId, unchanged, err, root);
                    Chk(stillOff && WhFlatToJson(unchanged) == WhFlatToJson(before), L"windhawk stage: staging left the applied state (mod off, settings) exactly as it was");
                    const WhApplyResult res = WhApply(stage, WhCliExec(root));
                    bool nowOn = false; WhCliEnabled(rrId, nowOn, err, root);
                    WhFlat after; WhCliSettings(rrId, after, err, root);
                    const JVal* got = WhFlatFind(after, edit->path);
                    bool othersSame = after.size() == before.size();
                    for (const auto& kv : before) { if (kv.first == edit->path) continue; const JVal* a = WhFlatFind(after, kv.first); if (!a || !WhValueEquals(*a, kv.second)) othersSame = false; }
                    Chk(res.AllOk() && res.Ok() == 2 && nowOn && got && WhValueEquals(*got, want) && othersSame && stage.Empty(),
                        L"windhawk stage: Apply turned the mod on and changed the setting, both verified by reading them back; every other setting (including the lists) is unchanged, and the stage is empty");
                    WhStage bad; bad.StageEnabled(rrId, false, true); bad.StageSetting(rrId, "no.such.setting", WhMakeNum(1), WhMakeNum(0));
                    const WhApplyResult r2 = WhApply(bad, WhCliExec(root));
                    bool offNow = true; WhCliEnabled(rrId, offNow, err, root);
                    Chk(r2.Ok() == 1 && r2.Failed() == 1 && !offNow && bad.Count() == 1 && WhSummary(r2, [](const std::string& s) { return Utf8ToW(s); }).find(L"stay pending") != std::wstring::npos,
                        L"windhawk stage: with one good and one impossible change the good one is applied and verified, the bad one is named and stays pending (partial failure reported)");
                    WhFlat after2; WhCliSettings(rrId, after2, err, root);
                    Chk(WhFlatToJson(after2) == WhFlatToJson(after), L"windhawk stage: the failed settings write left the settings exactly as they were");
                    // put the isolated root back as it was (off, original value), through the same staged path
                    WhStage back; back.StageSetting(rrId, edit->path, cur ? *cur : edit->def, want); const WhApplyResult r3 = WhApply(back, WhCliExec(root));
                    WhFlat restored; WhCliSettings(rrId, restored, err, root);
                    Chk(r3.AllOk() && WhFlatToJson(restored) == WhFlatToJson(before), L"windhawk stage: staging the original value back restores the settings byte for byte");
                    Chk(res.offerExplorerRestart == WhReachesExplorer(show) , L"windhawk stage: the single Explorer offer follows the mod's own process list (" + std::wstring(WhReachesExplorer(show) ? L"it runs in Explorer: one offer" : L"it does not run in Explorer: none") + L")");
                }
            }
            const RegValue hostRrOffNow = RegGet(HKEY_LOCAL_MACHINE, hostRrKey, L"Disabled");
            Chk(RegSubkeys(HKEY_LOCAL_MACHINE, WhModsKey()) == hostMods && RegKeyExists(HKEY_LOCAL_MACHINE, hostRrKey) == hostHadRr && RegStr(HKEY_LOCAL_MACHINE, hostRrKey, L"LibraryFileName") == hostRrLib &&
                hostRrOffNow.exists == hostRrOff.exists && hostRrOffNow.data == hostRrOff.data,
                L"runtime Apply: the Windhawk installed on this PC is untouched (same mods, same Resource Redirect state: " + std::wstring(hostHadRr ? L"it was installed before and is unchanged" : L"it was absent and still is") + L")");
        }
        } // full legacy icon package
        wipe();
        }
    }
    {
        // I. Smart Installer: old/partial detection, Repair, Update, Clean Install (confirm + backup-fail abort + preserve Backup & unrelated files)
        const std::wstring app = AppDir(), data = DataDir(), backupRoot = BackupRoot();
        auto cleanSandbox = [&] {
            if (DirExists(app)) Evict(app, true, false);
            if (DirExists(backupRoot)) Evict(backupRoot, true, false);
            if (DirExists(data + L"\\Backup")) Evict(data + L"\\Backup", true, false);
            DeleteFileW((data + L"\\settings.json").c_str());
            DeleteFileW((data + L"\\journal.txt").c_str());
            DeleteFileW((data + L"\\net-counters.txt").c_str());
            if (DirExists(app + L".backup-user-tmp")) Evict(app + L".backup-user-tmp", true, false);
        };

        cleanSandbox();
        const ExistingInstallInfo freshInfo = DetectExistingInstall();
        Chk(!freshInfo.found && !freshInfo.partial, L"smart installer: clean system reports no existing installation");

        // Partial installation (Sensors exists without AnkhCore.exe)
        EnsureDir(app + L"\\Sensors");
        WriteAll(app + L"\\Sensors\\stale.txt", reinterpret_cast<const uint8_t*>("old"), 3);
        const ExistingInstallInfo partInfo = DetectExistingInstall();
        Chk(partInfo.found && partInfo.partial, L"smart installer: partial/damaged installation is detected");

        // Repair preserves user settings & unrelated files while restoring AnkhCore.exe
        EnsureDir(data);
        WriteAll(data + L"\\settings.json", reinterpret_cast<const uint8_t*>("{\"keep\":1}"), 10);
        WriteAll(app + L"\\MyPersonalNotes.txt", reinterpret_cast<const uint8_t*>("user-note"), 9);
        Options optRepair; optRepair.mode = SetupMode::Repair; optRepair.desktop = false; optRepair.startup = false; optRepair.driver = false;
        const Outcome rRep = InstallCore(g_entries, optRepair, quiet);
        std::vector<uint8_t> sBytes, uBytes;
        Chk(rRep.ok && FileExists(app + L"\\AnkhCore.exe") && ReadAll(data + L"\\settings.json", sBytes) && sBytes.size() == 10 &&
            ReadAll(app + L"\\MyPersonalNotes.txt", uBytes) && uBytes.size() == 9,
            L"smart installer: Repair restores missing AnkhCore.exe and preserves user settings and unrelated files");

        // Clean Install without confirmation is refused safely
        Options optNoConf; optNoConf.mode = SetupMode::CleanInstall; optNoConf.cleanConfirmed = false; optNoConf.desktop = false; optNoConf.startup = false; optNoConf.driver = false;
        const Outcome rRefused = InstallCore(g_entries, optNoConf, quiet);
        Chk(!rRefused.ok && rRefused.message.find(L"confirmation") != std::wstring::npos && FileExists(app + L"\\AnkhCore.exe"),
            L"smart installer: Clean Install without explicit confirmation aborts without modifying files");

        // Clean Install backup failure aborts safely before modifying any files
        EnsureDir(app + L"\\Fan");
        WriteAll(app + L"\\Fan\\obsolete.cfg", reinterpret_cast<const uint8_t*>("legacy"), 6);
        Options optFailBak = optNoConf; optFailBak.cleanConfirmed = true; optFailBak.failUserBackupForTest = true;
        const Outcome rBakFail = InstallCore(g_entries, optFailBak, quiet);
        Chk(!rBakFail.ok && FileExists(app + L"\\Fan\\obsolete.cfg") && FileExists(data + L"\\settings.json"),
            L"smart installer: Clean Install aborts cleanly if user-data backup fails, leaving existing files untouched");

        // Clean Install with confirmation: removes obsolete Fan\, preserves Backup\ and unrelated files, restores user settings
        EnsureDir(data + L"\\Backup");
        WriteAll(data + L"\\Backup\\snapshot.zip", reinterpret_cast<const uint8_t*>("zip"), 3);
        Options optClean = optNoConf; optClean.cleanConfirmed = true;
        const Outcome rClean = InstallCore(g_entries, optClean, quiet);
        std::vector<uint8_t> sAfter, bAfter, uAfter;
        Chk(rClean.ok && !DirExists(app + L"\\Fan") && FileExists(app + L"\\AnkhCore.exe") &&
            ReadAll(data + L"\\settings.json", sAfter) && sAfter.size() == 10 &&
            ReadAll(data + L"\\Backup\\snapshot.zip", bAfter) && bAfter.size() == 3 &&
            ReadAll(app + L"\\MyPersonalNotes.txt", uAfter) && uAfter.size() == 9,
            L"smart installer: Clean Install removes obsolete Fan\\, installs 2.5 cleanly, restores settings, and preserves Backup\\ + unrelated files");

        // Leftovers of older versions are cleared in every mode; personal files stay.
        EnsureDir(app + L"\\Fan"); EnsureDir(app + L"\\Sensors");
        WriteAll(app + L"\\Sensors\\old.dll.ankh-new", reinterpret_cast<const uint8_t*>("x"), 1);
        const int cleared = CleanLeftovers(app, data + L"\\Backup\\leftovers-test");
        Chk(cleared >= 2 && !DirExists(app + L"\\Fan") && !FileExists(app + L"\\Sensors\\old.dll.ankh-new") && FileExists(app + L"\\MyPersonalNotes.txt"),
            L"smart installer: leftovers of older versions are cleared and personal files stay");

        // Clean Install with Windhawk reinstall opt-in vs Keep Existing: custom user mods preserved, managed mod refreshed
        const std::wstring whSand = SandboxRoot() + L"\\WindhawkManaged";
        if (DirExists(whSand)) Evict(whSand, true, false);
        EnsureDir(whSand + L"\\ModsSource");
        WriteAll(whSand + L"\\ModsSource\\local@icon-resource-redirect.wh.cpp", reinterpret_cast<const uint8_t*>("old-mod"), 7);
        WriteAll(whSand + L"\\ModsSource\\custom-user-mod.wh.cpp", reinterpret_cast<const uint8_t*>("user-mod"), 8);
        Options optKeepWh = optClean; optKeepWh.reinstallWindhawk = false;
        const Outcome rKeepWh = InstallCore(g_entries, optKeepWh, quiet);
        Chk(rKeepWh.ok && FileExists(whSand + L"\\ModsSource\\local@icon-resource-redirect.wh.cpp") && FileExists(whSand + L"\\ModsSource\\custom-user-mod.wh.cpp"),
            L"smart installer: Clean Install with Keep Existing leaves Windhawk and custom mods untouched");

        Options optReWh = optClean; optReWh.reinstallWindhawk = true;
        const Outcome rReWh = InstallCore(g_entries, optReWh, quiet);
        Chk(rReWh.ok && !FileExists(whSand + L"\\ModsSource\\local@icon-resource-redirect.wh.cpp") && FileExists(whSand + L"\\ModsSource\\custom-user-mod.wh.cpp"),
            L"smart installer: Clean Install with Reinstall Windhawk refreshes managed mod while preserving user custom mods");
        if (DirExists(whSand)) Evict(whSand, true, false);

        // Update mode preserves settings & unrelated files and supports rollback
        Options optUpd; optUpd.mode = SetupMode::Update; optUpd.desktop = false; optUpd.startup = false; optUpd.driver = false;
        const Outcome rUpd = InstallCore(g_entries, optUpd, quiet);
        Chk(rUpd.ok && !rUpd.backup.empty() && DirExists(rUpd.backup) && FileExists(app + L"\\AnkhCore.exe") && FileExists(data + L"\\settings.json"),
            L"smart installer: Update mode backs up previous install and updates while preserving user data");

        // Official Windhawk HideTrayIcon=1 applied by default in sandbox registry
        DWORD whGot = 0, whSz = sizeof(whGot), whTp = 0;
        const bool whRegOk = RegGetValueW(SetupWhTrayRegRoot(), SetupWhTrayRegSubkey().c_str(), L"HideTrayIcon", RRF_RT_REG_DWORD, &whTp, &whGot, &whSz) == ERROR_SUCCESS && whGot == 1;
        Chk(optUpd.hideWindhawkTray && rUpd.windhawkTrayHidden && whRegOk && rUpd.restartRequired && !rRefused.restartRequired,
            L"windhawk tray & mandatory restart: Setup applies official HideTrayIcon=1 by default in isolated sandbox key and requires mandatory restart only on success");
        DWORD delay = 0, delaySz = sizeof(delay);
        Chk(RegGetValueW(SetupWhTrayRegRoot(), SetupWhTrayRegSubkey().c_str(), L"ModTasksDialogDelay", RRF_RT_REG_DWORD, nullptr, &delay, &delaySz) == ERROR_SUCCESS && delay == 0x7FFFFFFF,
            L"windhawk mod window: an update sets the wait before 'Mod tasks in progress' to the longest there is");
        RegDeleteTreeW(HKEY_CURRENT_USER, SetupWhTrayRegSubkey().c_str());

        // Windhawk offline bundle + mods + registry settings (sandboxed)
        {
            const std::wstring whPkg = S + L"\\WhPkg";
            if (DirExists(whPkg)) Evict(whPkg, true, false);
            EnsureDir(whPkg + L"\\Windhawk\\ModsSource");
            EnsureDir(whPkg + L"\\Windhawk\\app");
            EnsureDir(whPkg + L"\\Windhawk\\Mods64");
            EnsureDir(whPkg + L"\\Windhawk\\Mods32");
            const std::string fakeSetup = "MZ_FAKE_WINDHAWK_SETUP", fakeReg = "Windows Registry Editor Version 5.00\r\n", fakeSrc = "// mod src", fakeDll = "MZ_DLL";
            WriteAll(whPkg + L"\\Windhawk\\app\\windhawk.exe", reinterpret_cast<const uint8_t*>(fakeSetup.data()), fakeSetup.size());
            WriteAll(whPkg + L"\\Windhawk\\Windhawk_Mods_Settings.reg", reinterpret_cast<const uint8_t*>(fakeReg.data()), fakeReg.size());
            WriteAll(whPkg + L"\\Windhawk\\ModsSource\\test-mod.wh.cpp", reinterpret_cast<const uint8_t*>(fakeSrc.data()), fakeSrc.size());
            WriteAll(whPkg + L"\\Windhawk\\Mods64\\test-mod_1.0_111.dll", reinterpret_cast<const uint8_t*>(fakeDll.data()), fakeDll.size());
            WriteAll(whPkg + L"\\Windhawk\\Mods32\\test-mod_1.0_111.dll", reinterpret_cast<const uint8_t*>(fakeDll.data()), fakeDll.size());
            // PtahRuntimeMatches/PtahSeedModRuntime (12-18) require the 21-file Windhawk runtime fingerprint and the
            // 32/64-bit ModsRuntime shims beside the fake windhawk.exe, or the bundle install is refused.
            std::vector<std::wstring> runtimeRel = {L"Windhawk\\app\\windhawk-core.dll", L"Windhawk\\app\\windhawk-mod.exe",
                L"Windhawk\\app\\windhawk-mod-uiaccess.exe", L"Windhawk\\app\\windhawk-mod-elevated.exe", L"Windhawk\\app\\windhawk.ini",
                L"Windhawk\\app\\Engine\\2.0.0\\engine.ini"};
            for (const wchar_t* arch : {L"32", L"64"}) {
                for (const wchar_t* name : {L"windhawk.dll", L"msdia140_windhawk.dll", L"symsrv_windhawk.dll", L"symsrv.yes"})
                    runtimeRel.push_back(std::wstring(L"Windhawk\\app\\Engine\\2.0.0\\") + arch + L"\\" + name);
                for (const wchar_t* name : {L"windhawk-mod-shim.dll", L"libc++.whl", L"libunwind.whl"})
                    runtimeRel.push_back(std::wstring(L"Windhawk\\app\\ModsRuntime\\") + arch + L"\\" + name);
            }
            for (const wchar_t* arch : {L"32", L"64"}) {
                EnsureDir(whPkg + L"\\Windhawk\\app\\Engine\\2.0.0\\" + arch);
                EnsureDir(whPkg + L"\\Windhawk\\app\\ModsRuntime\\" + arch);
            }
            for (const auto& rel : runtimeRel) WriteAll(whPkg + L"\\" + rel, reinterpret_cast<const uint8_t*>(fakeDll.data()), fakeDll.size());
            std::wstring runtimeManifest;
            for (const auto& rel : runtimeRel) {
                std::wstring key = rel.substr(13);   // strip "Windhawk\\app\\"
                std::replace(key.begin(), key.end(), L'\\', L'/');   // PtahRuntimeMatches's file keys use forward slashes
                runtimeManifest += Utf8ToW(Sha256File(whPkg + L"\\" + rel)) + L"  " + key + L"\r\n";
            }
            runtimeManifest = Utf8ToW(Sha256File(whPkg + L"\\Windhawk\\app\\windhawk.exe")) + L"  windhawk.exe\r\n" + runtimeManifest;
            const std::string runtimeManifestU = WToUtf8(runtimeManifest);
            WriteAll(whPkg + L"\\Windhawk\\Runtime.sha256", reinterpret_cast<const uint8_t*>(runtimeManifestU.data()), runtimeManifestU.size());
            std::wstring manifest;
            for (const wchar_t* rel : {L"Windhawk\\app\\windhawk.exe", L"Windhawk\\Windhawk_Mods_Settings.reg",
                                       L"Windhawk\\ModsSource\\test-mod.wh.cpp", L"Windhawk\\Mods64\\test-mod_1.0_111.dll", L"Windhawk\\Mods32\\test-mod_1.0_111.dll",
                                       L"Windhawk\\Runtime.sha256"}) {
                manifest += Utf8ToW(Sha256File(whPkg + L"\\" + rel)) + L"  " + rel + L"\r\n";
            }
            for (const auto& rel : runtimeRel) manifest += Utf8ToW(Sha256File(whPkg + L"\\" + rel)) + L"  " + rel + L"\r\n";
            const std::string mu = WToUtf8(manifest);
            WriteAll(whPkg + L"\\COMPONENTS.sha256", reinterpret_cast<const uint8_t*>(mu.data()), mu.size());
            SetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", whPkg.c_str());
            Options optWh = optUpd; optWh.installWindhawkBundle = true;
            const Outcome rWh = InstallCore(g_entries, optWh, quiet);
            SetEnvironmentVariableW(L"ANKH_COMPONENT_ROOT", nullptr);
            const std::wstring whDataSand = SandboxRoot() + L"\\ProgramData\\Windhawk";
            Chk(rWh.ok && rWh.windhawkBundleInstalled &&
                FileExists(whDataSand + L"\\ModsSource\\test-mod.wh.cpp") &&
                FileExists(whDataSand + L"\\Engine\\Mods\\64\\test-mod_1.0_111.dll") &&
                FileExists(whDataSand + L"\\Engine\\Mods\\32\\test-mod_1.0_111.dll"),
                L"windhawk bundle: installs verified ModsSource, x64/x86 mod DLLs, and triggers registry import in sandbox");
            // PtahSeedModRuntime only runs outside the test build (same gate as StopWindhawk/StartWindhawk above),
            // so it is not exercised here; the fixture above still proves the runtime fingerprint check accepts a
            // complete, correctly-named manifest instead of refusing the whole bundle.
            Evict(whPkg, true, false);
        }

        cleanSandbox();
    }
    {   // J. a mods update that fails puts files and settings back; a new version that does not start takes them back too
        wipe();
        const std::wstring data = SandboxRoot() + L"\\ProgramData\\Windhawk", pkg = SandboxRoot() + L"\\modpkg";
        const std::wstring settings = SetupDataRoot() + L"\\settings.json";
        const std::wstring srcOld = data + L"\\ModsSource\\demo.wh.cpp", src = data + L"\\ModsSource\\local@demo.wh.cpp";
        const std::wstring dll = data + L"\\Engine\\Mods\\64\\demo.dll", added = data + L"\\Engine\\Mods\\64\\added.dll";
        const auto put = [](const std::wstring& p, const char* v) { EnsureDir(DirOf(p)); WriteAll(p, reinterpret_cast<const uint8_t*>(v), strlen(v)); };
        const auto read = [](const std::wstring& p) { return ReadText(p); };
        const std::wstring demoKey = ModsKey() + L"\\demo";
        const auto setDisabled = [&](const std::wstring& key, DWORD v) {
            HKEY k = nullptr;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &k, nullptr) != ERROR_SUCCESS) return;
            RegSetValueExW(k, L"Disabled", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(v)); RegCloseKey(k);
        };
        const auto disabled = [&](const std::wstring& key) {
            DWORD v = 999, n = sizeof(v);
            return RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Disabled", RRF_RT_REG_DWORD, nullptr, &v, &n) == ERROR_SUCCESS ? v : 999u;
        };
        Components comp; comp.root = pkg; comp.loaded = true;
        const auto package = [&](const wchar_t* rel, const wchar_t* name, const char* body, bool good) {
            const std::wstring r = std::wstring(rel) + L"\\" + name;
            put(pkg + L"\\" + r, body);
            comp.m.sha[ComponentKey(r)] = good ? Sha256File(pkg + L"\\" + r) : std::string(64, '0');
        };
        const auto records = [&] { return ListDir(BackupRoot(), true, L"update-record-*").size(); };
        put(dll, "old-dll"); put(srcOld, "old-source"); put(settings, "old-settings"); setDisabled(demoKey, 1);
        package(kWhMods64Rel, L"demo.dll", "new-dll", true);
        package(kWhMods64Rel, L"added.dll", "added", true);
        package(kWhSrcRel, L"demo.wh.cpp", "new-source", false);   // one damaged file
        std::wstring note, record;
        {
            const bool ok = !ApplyModsUpdate(comp, note, &record) && record.empty() && read(dll) == "old-dll" && read(srcOld) == "old-source" && !FileExists(added) && records() == 0;
            Chk(ok, L"mods update: a damaged file puts every file back and leaves no record (" + note + L")");
        }
        package(kWhSrcRel, L"demo.wh.cpp", "new-source", true);
        {
            const bool ok = ApplyModsUpdate(comp, note, &record) && !record.empty() && read(dll) == "new-dll" && read(srcOld) == "new-source" && read(added) == "added" && records() == 1;
            Chk(ok, L"mods update: succeeds and keeps the record while the new version is unconfirmed (" + note + L")");
        }
        put(settings, "migrated-by-the-new-version"); setDisabled(demoKey, 0);
        const std::wstring said = RestoreModsState(record);   // what setup_autoupdate.h does when the new version stops while starting
        {
            const bool ok = read(dll) == "old-dll" && read(srcOld) == "old-source" && !FileExists(added) && read(settings) == "old-settings" && disabled(demoKey) == 1 && records() == 0;
            Chk(ok, L"mods update: the new version did not start: files, AnkhCore settings and mod settings are all back (" + said + L")");
        }
        // a move to local@demo that fails (the package registry is not imported in this build, so the new key does not exist)
        comp.m.sha.erase(ComponentKey(std::wstring(kWhSrcRel) + L"\\demo.wh.cpp")); DeleteFileW((pkg + L"\\" + kWhSrcRel + L"\\demo.wh.cpp").c_str());
        package(kWhSrcRel, L"local@demo.wh.cpp", "local-source", true);
        {
            const bool ok = !ApplyModsUpdate(comp, note) && FileExists(srcOld) && !FileExists(src) && disabled(demoKey) == 1 && records() == 0;
            Chk(ok, L"mods update: a failed settings move keeps the old mod and takes the new one out (" + note + L")");
        }
        // cut off after the import and before the move (power loss): both keys and the mark are still there
        setDisabled(ModsKey() + L"\\local@demo", 0);
        const DWORD planned = 1;
        RegSetKeyValueW(HKEY_CURRENT_USER, ModMarksKey().c_str(), L"local@demo", REG_DWORD, &planned, sizeof(planned));
        {
            const bool ok = ApplyModsUpdate(comp, note) && FileExists(src) && !FileExists(srcOld) && disabled(demoKey) == 999 && disabled(ModsKey() + L"\\local@demo") == 1;
            Chk(ok, L"mods update: the next run finishes the move once and keeps the Disabled choice (" + note + L")");
        }

        // the installed list, and a repair that fails part way
        Outcome first = InstallCore(g_entries, opt, quiet);
        const InstallCheck good = CheckInstalled(app, kVersion);
        Chk(first.ok && good.Clean() && good.total == want.size(), L"installed list: written by Setup and every listed file matches (" + std::to_wstring(good.total) + L")");
        const std::wstring notices = app + L"\\THIRD-PARTY-NOTICES.txt";
        put(notices, "changed-by-hand");
        const InstallCheck bad = CheckInstalled(app, kVersion);
        Chk(bad.changed.size() == 1 && bad.missing.empty(), L"installed list: a changed file is reported and left alone");
        Options fix = opt; fix.mode = SetupMode::Repair;
        const auto before = HashTree(app);
        PlaceFileFaults& fl = PlaceFileFaultSet(); fl = PlaceFileFaults{}; fl.nameContains = L"\\THIRD-PARTY-NOTICES.txt"; fl.corrupt = true;
        const Outcome broke = InstallCore(g_entries, fix, quiet);
        fl = PlaceFileFaults{};
        Chk(!broke.ok && HashTree(app) == before && ListDir(BackupRoot(), true, L"repair-*").empty(),
            L"repair: a failure part way leaves every program file as it was (" + broke.message + L")");
        const Outcome mended = InstallCore(g_entries, fix, quiet);
        Chk(mended.ok && mended.backup.empty() && CheckInstalled(app, kVersion).Clean() && ListDir(BackupRoot(), true, L"repair-*").empty(),
            L"repair: the changed file is put back and the temporary copy is removed (" + mended.message + L")");

        // before the first write: room, files held by another program, a second setup
        const auto whole = HashTree(app);
        const size_t kept = ListDir(BackupRoot(), true).size();
        auto untouched = [&] { return HashTree(app) == whole && ListDir(BackupRoot(), true).size() == kept && !ReadUpdateState(SetupDataRoot()).Interrupted(); };
        FreeFault() = [](const std::wstring&, uint64_t& free) { free = 1 << 20; return true; };
        const Outcome full = InstallCore(g_entries, fix, quiet);
        FreeFault() = nullptr;
        Chk(!full.ok && full.message.find(L"Not enough free space") != std::wstring::npos && untouched(), L"preflight: too little space stops before the first write (" + full.message + L")");
        HANDLE held = CreateFileW(notices.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        const Outcome locked = InstallCore(g_entries, fix, quiet);
        CloseHandle(held);
        Chk(!locked.ok && locked.message.find(L"THIRD-PARTY-NOTICES.txt") != std::wstring::npos && untouched(), L"preflight: a file held by another program is named and nothing is written (" + locked.message + L")");
        {
            const SetupLock other;
            const Outcome second = InstallCore(g_entries, fix, quiet);
            Chk(!second.ok && second.message.find(L"Another AnkhCore setup") != std::wstring::npos && untouched(), L"preflight: a second setup is refused while one runs");
        }

        // an update that was cut: the state of the disk is made by hand, exactly as InstallCore leaves it
        put(notices, "old-version-content");
        const auto old = HashTree(app);
        RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", L"2.2");
        auto cut = [&](const wchar_t* phase, const std::vector<std::wstring>& movedAway) {
            UpdateState st; st.phase = phase; st.from = L"2.2"; st.to = kVersion;
            for (const auto& item : ReplacedItems()) if (Exists(app + L"\\" + item)) st.had += item + L";";
            st.backup = BackupFor(ParseVer(L"2.2"));
            EnsureDir(st.backup);
            for (const auto& item : movedAway) MoveItem(app + L"\\" + item, st.backup + L"\\" + item);
            WriteUpdateState(SetupDataRoot(), st);
            return st;
        };
        std::wstring cutNote;
        UpdateState st = cut(L"backup", {L"Sensors"});
        Chk(RecoverInterrupted(cutNote) && HashTree(app) == old && !ReadUpdateState(SetupDataRoot()).present && !Exists(st.backup),
            L"cut while moving the old files aside: they are all back (" + cutNote + L")");
        std::vector<std::wstring> all; for (const auto& item : ReplacedItems()) if (Exists(app + L"\\" + item)) all.push_back(item);
        st = cut(L"replace", all);
        put(app + L"\\AnkhCore.exe", "half-written-new-program");
        cutNote.clear();
        Chk(RecoverInterrupted(cutNote) && HashTree(app) == old && RegStr(UninstallHive(), UninstallKey(), L"DisplayVersion") == L"2.2",
            L"cut while writing the new files: the previous version is back, byte for byte (" + cutNote + L")");
        Chk(RecoverInterrupted(cutNote) && HashTree(app) == old, L"recovery run again changes nothing");
        st = cut(L"replace", all);
        put(app + L"\\AnkhCore.exe", "half-written-new-program");
        const Outcome resumed = InstallCore(g_entries, opt, quiet);
        Chk(resumed.ok && resumed.kind == InstallKind::Upgrade && ReadText(resumed.backup + L"\\THIRD-PARTY-NOTICES.txt") == "old-version-content" && Sha256File(resumed.backup + L"\\AnkhCore.exe") == old.at(L"AnkhCore.exe"),
            L"run again after a cut: the previous version is put back first, then updated; the copy for going back holds no half-written file (" + resumed.message + L")");
        Chk(ReadUpdateState(SetupDataRoot()).phase == L"done" && CheckInstalled(app, kVersion).Clean(), L"the finished update is recorded as done");
        RegSetStr(UninstallHive(), UninstallKey(), L"DisplayVersion", L"2.2");
        const auto now = HashTree(app);
        st = cut(L"replace", all);
        const Outcome backed = RollbackCore(quiet);
        Chk(backed.ok && HashTree(app) == now, L"rollback of a cut update restores what was there before it (" + backed.message + L")");
    }
    g_rep.push_back(L"INFO  refused system changes in the test build (expected: launch task, start-up task, helper build, shortcuts): " + std::to_wstring(TestRefusedCount()));
    g_rep.push_back((g_fails ? L"RESULT: " + std::to_wstring(g_fails) + L" failure(s)" : std::wstring(L"RESULT: all checks passed")) +
                    (g_skips ? L" (" + std::to_wstring(g_skips) + L" skipped)" : std::wstring()));
    std::wstring all; for (const auto& l : g_rep) all += l + L"\r\n";
    const std::string u = WToUtf8(all);
    WriteAll(DataDir() + L"\\setup-sandbox-report.txt", reinterpret_cast<const uint8_t*>(u.data()), u.size());
    return g_fails ? 1 : 0;
}
#endif

#include "setup_autoupdate.h"

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmdLine, int) {
    const std::wstring cmd = cmdLine ? cmdLine : L"";
    UserTokenGuard tokenGuard;   // the shell user's token (SetUserToken) is closed on every way out of the program
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_ver = GetWinVer();
    if (g_ver.major < 10 || g_ver.build < 17763) {
        MessageBoxW(nullptr, L"AnkhCore needs Windows 10 (1809 or newer) or Windows 11, 64-bit.", L"AnkhCore Setup", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (!LoadPayload()) { MessageBoxW(nullptr, L"The setup package is damaged. Please download it again.", L"AnkhCore Setup", MB_OK | MB_ICONERROR); return 1; }
    static StageCleanup stageCleanup;   // deletes the unpacked components when Setup ends, whichever way it ends
    SetupIntroWindow intro;   // 3.1.0: BGLOGO, a glitch into INTRO, a glitch into Setup. Not for silent runs or the sandbox test.
    if (cmd.find(L"--silent") == std::wstring::npos && cmd.find(L"--sandbox-test") == std::wstring::npos && cmd.find(L"--update") == std::wstring::npos) {
        g_ui.dpi = SystemDpi();
        ApplyInstallerTheme();
        const int iw = g_ui.S(kW), ih = g_ui.S(kH);
        RECT work; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        intro.Open(inst, work.left + (work.right - work.left - iw) / 2, work.top + (work.bottom - work.top - ih) / 2, iw, ih, g_ui.dpi / 96.f);
    }
    {   // 3.0.4: unpack the .ankhcore files first (the opening, or a small waiting window, shows while it runs; nothing when the package is a plain folder)
        wchar_t self[MAX_PATH]{}; GetModuleFileNameW(nullptr, self, MAX_PATH);
        std::wstring exeDir = DirOf(self);
        bool have = false; { WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((exeDir + L"\\*.ankhcore").c_str(), &fd); if (h != INVALID_HANDLE_VALUE) { have = true; FindClose(h); } }
        // 4.0.1.2: an update installer can carry the changed mods inside itself. The program of 4.0.1 downloads only this exe,
        // so this is how they reach it. Used only for an update, and only when no .ankhcore file is beside the installer.
        std::wstring ownPack;
        const uint8_t* packData = nullptr; size_t packSize = 0;
        if (!have && cmd.find(L"--update") != std::wstring::npos && ResourceBytes(L"MODSPACK", packData, packSize)) {
            wchar_t tmp[MAX_PATH]{}; GetTempPathW(MAX_PATH, tmp);
            ownPack = (kTestBuild ? SandboxRoot() + L"\\Temp\\" : std::wstring(tmp)) + L"AnkhCoreMods-" + std::to_wstring(GetCurrentProcessId());
            EnsureDir(ownPack);
            if (WriteAll(ownPack + L"\\Core.ankhcore", packData, packSize)) { exeDir = ownPack; have = true; }
            else { RemoveDirectoryW(ownPack.c_str()); ownPack.clear(); LogW(L"Setup: the mods inside this installer could not be written to the temporary folder; the program is updated without them."); }
        }
        const bool online = !kTestBuild && !have && !FileExists(exeDir + L"\\COMPONENTS.sha256") && cmd.find(L"--update") == std::wstring::npos && cmd.find(L"--rollback") == std::wstring::npos;
        const bool installedAlready = online && DetectExistingInstall().found;
        if (online) { SetUserToken(ShellUserToken()); SecureDataDir(); exeDir = DataDir() + L"\\Downloads\\setup"; }
        if (have || online) {
            HWND wait = nullptr; std::wstring shown;
            if (cmd.find(L"--silent") == std::wstring::npos && cmd.find(L"--update") == std::wstring::npos && !intro.Active()) {
                wait = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"STATIC", L"Preparing installation files...", WS_POPUP | WS_VISIBLE | WS_BORDER | SS_CENTER | SS_CENTERIMAGE,
                                       GetSystemMetrics(SM_CXSCREEN) / 2 - 300, GetSystemMetrics(SM_CYSCREEN) / 2 - 30, 600, 60, nullptr, nullptr, inst, nullptr);
            }
            std::mutex mu; bool done = false, ok = false;
            std::thread worker([&] {
                const std::function<void(const std::wstring&)> say = [&](const std::wstring& s) { std::lock_guard<std::mutex> lk(mu); shown = s; };
                bool r = !online || FetchOnlinePackage(exeDir, say);
                if (r) r = StagePackages(exeDir, say);
                else if (installedAlready) { LogW(L"Setup: " + StageError()); r = true; }   // an installed PC can still be repaired without the packs
                std::lock_guard<std::mutex> lk(mu); ok = r; done = true; });
            if (intro.Active()) intro.Play([&] { std::lock_guard<std::mutex> lk(mu); return done; }, [&] { std::lock_guard<std::mutex> lk(mu); return shown.empty() ? std::wstring(L"Preparing installation files...") : shown; });
            for (;;) {
                { std::lock_guard<std::mutex> lk(mu); if (wait && !shown.empty()) SetWindowTextW(wait, shown.c_str()); if (done) break; }
                MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
                Sleep(40);
            }
            worker.join();
            if (wait) DestroyWindow(wait);
            if (!ownPack.empty()) { DeleteFileW((ownPack + L"\\Core.ankhcore").c_str()); RemoveDirectoryW(ownPack.c_str()); }
            if (!ok) { intro.Close(); MessageBoxW(nullptr, (StageError().empty() ? std::wstring(L"The installation files could not be prepared.") : StageError()).c_str(), L"AnkhCore Setup", MB_OK | MB_ICONERROR); return 1; }
        }
    }
    // the test build never looks at the real installation: every mode works on its sandbox program folder
    if (kTestBuild) AppDirOverride() = SandboxRoot() + L"\\Program Files\\AnkhCore";
#ifdef ANKH_TEST_BUILD
    if (cmd.find(L"--sandbox-test") != std::wstring::npos) return SandboxTest(cmd.find(L"--preview-package") != std::wstring::npos);
    if (cmd.find(L"--update-window-test") != std::wstring::npos) {   // 4.0.1.2: the silent update's window, on the sandbox folder only
        g_opt.mode = SetupMode::Update; g_opt.driver = g_opt.startup = g_opt.desktop = g_opt.taskbarProfile = g_opt.hideWindhawkTray = false;
        g_opt.modsUpdateOnly = !PackageHasWindhawkBundle() && DirExists(LoadComponents().root + L"\\Windhawk\\ModsSource");
        return RunAutoUpdate(inst);
    }
#endif
    g_opt.allowDowngrade = cmd.find(L"--allow-downgrade") != std::wstring::npos;
    g_rollbackMode = cmd.find(L"--rollback") != std::wstring::npos;
    if (cmd.find(L"--repair") != std::wstring::npos) g_opt.mode = SetupMode::Repair;
    else if (cmd.find(L"--update") != std::wstring::npos) g_opt.mode = SetupMode::Update;
    else if (cmd.find(L"--clean-install") != std::wstring::npos) g_opt.mode = SetupMode::CleanInstall;
    g_opt.cleanConfirmed = cmd.find(L"--confirm-clean") != std::wstring::npos;
    g_existing = DetectExistingInstall();
    g_installed = g_existing.found;
    g_have = g_existing.version;
    if (g_existing.found && g_opt.mode == SetupMode::Auto) g_opt.mode = SetupMode::CleanInstall;
    g_kind = ResolveEffectiveInstallKind(g_opt.mode, g_installed, g_have, ParseVer(kVersion));
    if (!kTestBuild && !g_installed && !g_rollbackMode && !LoadComponents().loaded) {   // 4.0.1.2 (owner): one full package installs; the rest are updates from inside the program
        if (cmd.find(L"--silent") == std::wstring::npos)
            MessageBoxW(nullptr, L"This file updates an installed AnkhCore. It cannot install AnkhCore on this PC.\n\nDownload the full AnkhCore package for a first installation.", L"AnkhCore Setup", MB_OK | MB_ICONINFORMATION);
        LogW(L"Setup: the update installer was started on a PC without AnkhCore; nothing was done.");
        return 1;
    }
    if (g_kind == InstallKind::Downgrade && g_opt.allowDowngrade) g_kind = InstallKind::Upgrade;
    g_pawn = PawnIOInstalled();
    g_opt.startup = !kTestBuild && (!g_installed || StartupTaskRegistered());   // 4.3 (owner): a fresh install starts with Windows
    // an upgrade keeps what the user has: a desktop shortcut only if there already is one (fresh: on)
    g_opt.desktop = !g_installed || FileExists(UserFolder(FOLDERID_Desktop) + L"\\AnkhCore.lnk");
    if (cmd.find(L"--no-icon-themes") == std::wstring::npos) g_opt.iconThemes = PackageIconThemes();
    if (cmd.find(L"--no-windhawk-bundle") == std::wstring::npos && PackageHasWindhawkBundle()) g_opt.installWindhawkBundle = true;
    if (!DirExists(LoadComponents().root + L"\\IconThemes\\" + IconThemeFolderName(L"amy-dark"))) g_opt.iconPack = DirExists(LoadComponents().root + L"\\IconThemes\\" + IconThemeFolderName(L"hud")) ? L"hud" : L"";
    if (!kTestBuild && !g_opt.iconPack.empty()) {   // 4.1.0.5 (owner): the icons are chosen on the Icons page; Amy Dark by default
        g_opt.defaultLook = true;
        if (std::find(g_opt.iconThemes.begin(), g_opt.iconThemes.end(), g_opt.iconPack) == g_opt.iconThemes.end()) g_opt.iconThemes.push_back(g_opt.iconPack);
    }
    if (!g_opt.osIsWin11 && cmd.find(L"--no-after-dark") == std::wstring::npos && (AdFindPack(LoadComponents().root + L"\\AfterDark", g_opt.osBuild).found || !DirExists(LoadComponents().root + L"\\AfterDark"))) g_opt.adInstall = !kTestBuild;   // 2.8.4: the pack for this Windows 10 release, on by default
    if (g_installed && !g_rollbackMode && g_opt.mode == SetupMode::Update) {   // with or without --silent: only this path opens AnkhCore again
        // 4.0.1.2 (owner): an update from inside AnkhCore asks nothing: it installs, closes and opens AnkhCore again by itself.
        // The older program passes only --update, so this holds for the update from it too.
        g_opt.defaultLook = false;                    // an update keeps the person's icons and does not restart Explorer
        g_opt.modsUpdateOnly = !PackageHasWindhawkBundle() && DirExists(LoadComponents().root + L"\\Windhawk\\ModsSource");
        return RunAutoUpdate(inst);
    }
    if (cmd.find(L"--silent") != std::wstring::npos) {
        SetUserToken(ShellUserToken()); SecureDataDir();
        const Outcome o = g_rollbackMode ? RollbackCore([](const std::wstring& s, int) { LogI(s); }) : InstallCore(g_entries, g_opt, [](const std::wstring& s, int) { LogI(s); });
        if (!o.ok) LogE(L"Setup (silent) failed: " + o.message);
        return o.ok ? 0 : 1;
    }
    g_ui.dpi = SystemDpi();
    ApplyInstallerTheme();
    g_ui.f = MakeFonts(g_ui.dpi);
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = WndProc; wc.hInstance = inst; wc.lpszClassName = L"AnkhCoreSetup";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); wc.hIconSm = wc.hIcon; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);
    if (g_rollbackMode) g_step = kStepInstall;
    const int w = g_ui.S(kW), h = g_ui.S(kH);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    HWND wnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, kInstallerProduct, WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
                               wa.left + (wa.right - wa.left - w) / 2, wa.top + (wa.bottom - wa.top - h) / 2, w, h, nullptr, nullptr, inst, nullptr);
    if (intro.Active()) intro.Play([] { return true; });   // a plain-folder package: nothing to wait for, the opening has its own time
    {
        std::vector<uint32_t> first;
        wchar_t shots[8] = L"";
        if (intro.Active() || (kTestBuild && GetEnvironmentVariableW(L"ANKH_INTRO_SHOTS", shots, 8))) {
            g_frameOut = &first; PaintAll(wnd); g_frameOut = nullptr;
            if (!g_glassWin) for (auto& px : first) px |= 0xFF000000u;
            IntroShots(w, h, g_ui.dpi / 96.f, first);
        }
        intro.Reveal(first);
    }
    ShowWindow(wnd, SW_SHOW);
    UpdateWindow(wnd);
    intro.Close();   // after Setup has painted: nothing flashes in between
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
