// AnkhCore 3.1 System Care - DeepScan. Reads the real state of Windows and changes nothing.
//   - Every finding carries the measurement it rests on. "Confirmed" = Windows itself reports the fault; otherwise "Potential".
//   - A check that could not run is listed as NOT CHECKED with the reason. It is never counted as healthy.
//   - The judging functions are pure (facts in, findings out), so healthy and broken systems can be tested.
#pragma once
#include "registry_care.h"
#include "autocare.h"
#include "archive_manager.h"
#include <setupapi.h>
#include <cfgmgr32.h>
#include <winevt.h>
#include <wscapi.h>
#include <taskschd.h>
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "wevtapi.lib")
#pragma comment(lib, "wscapi.lib")
#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "wbemuuid.lib")

namespace ak::util {

enum class DsArea { Integrity, Storage, Drivers, Services, Startup, Security, Performance };
inline const wchar_t* DsAreaName(DsArea a) {
    switch (a) {
        case DsArea::Integrity: return L"Windows integrity";
        case DsArea::Storage: return L"Storage health";
        case DsArea::Drivers: return L"Driver health";
        case DsArea::Services: return L"Services";
        case DsArea::Startup: return L"Startup and boot";
        case DsArea::Security: return L"Security";
        default: return L"Performance";
    }
}
enum class DsSeverity { Notice, Warning, Critical };
inline const wchar_t* DsSeverityName(DsSeverity s) { return s == DsSeverity::Critical ? L"CRITICAL" : s == DsSeverity::Warning ? L"WARNING" : L"NOTICE"; }
struct DsFinding {
    std::wstring id;                  // stable between scans: used to ignore a finding and to compare reports
    DsArea area = DsArea::Performance;
    DsSeverity severity = DsSeverity::Notice;
    bool confirmed = true;
    std::wstring title, evidence, advice;
    std::wstring repair;              // a Self Repair procedure id ("" = nothing to run automatically)
    std::wstring check;               // the check that found it (set by RunDeepScan)
};
using DsFindings = std::vector<DsFinding>;
inline void DsAdd(DsFindings& out, const std::wstring& id, DsArea area, DsSeverity sev, bool confirmed, const std::wstring& title,
                  const std::wstring& evidence, const std::wstring& advice, const std::wstring& repair = {}) {
    out.push_back({ Lower(id), area, sev, confirmed, title, evidence, advice, repair });
}

// ---------------------------------------------------------------- Windows integrity: DISM and SFC
enum class DsToolVerdict { Unknown, Healthy, Repairable, Unrepairable, Corrupt, Repaired, PendingRestart, NeedsAdmin };
// `dism /Online /English /Cleanup-Image /CheckHealth | /ScanHealth | /RestoreHealth`
inline DsToolVerdict ParseDism(DWORD exitCode, const std::wstring& output) {
    const std::wstring t = Lower(output);
    auto has = [&](const wchar_t* s) { return t.find(s) != std::wstring::npos; };
    if (exitCode == 740) return DsToolVerdict::NeedsAdmin;
    if (has(L"cannot be repaired") || has(L"is not repairable")) return DsToolVerdict::Unrepairable;
    if (has(L"restore operation completed successfully")) return DsToolVerdict::Repaired;
    if (has(L"is repairable")) return DsToolVerdict::Repairable;
    if (has(L"no component store corruption detected") && exitCode == 0) return DsToolVerdict::Healthy;
    return DsToolVerdict::Unknown;
}
// `sfc /verifyonly | /scannow`. SFC speaks the display language, so other languages come back Unknown (never guessed).
inline DsToolVerdict ParseSfc(const std::wstring& output) {
    const std::wstring t = Lower(output);
    auto has = [&](const wchar_t* s) { return t.find(s) != std::wstring::npos; };
    if (has(L"you must be an administrator")) return DsToolVerdict::NeedsAdmin;
    if (has(L"system repair pending")) return DsToolVerdict::PendingRestart;
    if (has(L"did not find any integrity violations")) return DsToolVerdict::Healthy;
    if (has(L"unable to fix")) return DsToolVerdict::Unrepairable;
    if (has(L"successfully repaired them")) return DsToolVerdict::Repaired;
    if (has(L"found integrity violations") || has(L"found corrupt files")) return DsToolVerdict::Corrupt;
    return DsToolVerdict::Unknown;
}
// Console tools write UTF-16 (sfc) or the console code page (DISM).
inline std::wstring DecodeToolOutput(const std::string& raw) {
    if (raw.size() >= 4 && raw[1] == 0 && raw[3] == 0) {
        std::wstring w(reinterpret_cast<const wchar_t*>(raw.data()), raw.size() / 2);
        if (!w.empty() && w[0] == 0xFEFF) w.erase(0, 1);
        return w;
    }
    if (raw.empty()) return {};
    const int n = MultiByteToWideChar(CP_OEMCP, 0, raw.data(), static_cast<int>(raw.size()), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_OEMCP, 0, raw.data(), static_cast<int>(raw.size()), w.data(), n);
    return w;
}
// False when the tool could not give an answer; `why` then says so.
inline bool JudgeIntegrity(const std::wstring& tool, DsToolVerdict v, DsFindings& out, std::wstring& why) {
    const bool dism = tool != L"sfc";
    switch (v) {
        case DsToolVerdict::Healthy: case DsToolVerdict::Repaired: return true;
        case DsToolVerdict::Repairable:
            DsAdd(out, L"integrity.store", DsArea::Integrity, DsSeverity::Warning, true, L"The Windows component store is damaged but can be repaired", L"DISM reports the component store as repairable.", L"Repair it with DISM RestoreHealth, then run SFC.", L"dism.restorehealth");
            return true;
        case DsToolVerdict::Corrupt:
            DsAdd(out, L"integrity.files", DsArea::Integrity, DsSeverity::Warning, true, L"Protected Windows files are damaged or missing", L"SFC found integrity violations.", L"Run SFC to repair them. Repair the component store first if DISM reports damage.", L"sfc.scannow");
            return true;
        case DsToolVerdict::Unrepairable:
            DsAdd(out, dism ? L"integrity.store.broken" : L"integrity.files.broken", DsArea::Integrity, DsSeverity::Critical, true,
                  dism ? L"The Windows component store cannot be repaired" : L"Windows could not repair some system files",
                  dism ? L"DISM reports that the component store cannot be repaired." : L"SFC found corrupt files it was unable to fix.",
                  L"Back up your files. An in-place repair installation of Windows may be needed.");
            return true;
        case DsToolVerdict::PendingRestart:
            DsAdd(out, L"integrity.pending", DsArea::Integrity, DsSeverity::Notice, true, L"A system repair is waiting for a restart", L"SFC reports a pending repair.", L"Restart the computer, then scan again.", L"restart");
            return true;
        case DsToolVerdict::NeedsAdmin: why = L"Administrator rights are needed."; return false;
        default: why = L"The result could not be understood."; return false;
    }
}

// ---------------------------------------------------------------- services
struct DsService {
    std::wstring name, display, imagePath, binary;   // binary: the file that must exist ("" = unknown)
    TargetState binaryState = TargetState::Unverifiable;
    bool autoStart = false, triggerStart = false, running = false, disabled = false, perUser = false;
    DWORD exitCode = 0, serviceExitCode = 0;
    std::vector<std::wstring> missingDeps, disabledDeps;
};
// The file a service's command line starts, in a form that can be checked.
inline std::wstring ResolveServiceBinary(const std::wstring& imagePath, const std::wstring& windowsDir) {
    std::wstring s = imagePath;
    if (StartsWith(s, L"\\??\\")) s = s.substr(4);
    if (_wcsnicmp(s.c_str(), L"\\SystemRoot\\", 12) == 0) s = windowsDir + L"\\" + s.substr(12);
    else if (_wcsnicmp(s.c_str(), L"System32\\", 9) == 0) s = windowsDir + L"\\" + s;
    const std::wstring exe = ExtractExePath(s);
    return exe.size() > 3 && exe[1] == L':' ? exe : std::wstring();
}
inline DsFindings JudgeServices(const std::vector<DsService>& services) {
    DsFindings out;
    for (const auto& s : services) {
        const std::wstring name = s.display.empty() ? s.name : s.display;
        if (!s.disabled && s.binaryState == TargetState::Missing)
            DsAdd(out, L"service.binary." + s.name, DsArea::Services, DsSeverity::Warning, true, L"Service program is missing: " + name,
                  L"Service \"" + s.name + L"\" points to " + s.binary + L", which does not exist.", L"Reinstall the program that installed this service, or remove it with that program's uninstaller.");
        // A stopped service is only a failure when it was meant to be running AND ended with an error.
        // 1077 = never started since boot. Trigger-start and per-user services stop on purpose.
        else if (s.autoStart && !s.running && !s.triggerStart && !s.perUser && s.exitCode != 0 && s.exitCode != 1077)
            DsAdd(out, L"service.failed." + s.name, DsArea::Services, DsSeverity::Warning, true, L"Automatic service stopped with an error: " + name,
                  L"Service \"" + s.name + L"\" is set to start automatically, is not running, and ended with error " + std::to_wstring(s.exitCode) +
                  (s.exitCode == ERROR_SERVICE_SPECIFIC_ERROR ? L" (service code " + std::to_wstring(s.serviceExitCode) + L")" : std::wstring()) + L".",
                  L"Try starting it again and check the program it belongs to.", L"service.start:" + s.name);
        if (!s.disabled && !s.missingDeps.empty())
            DsAdd(out, L"service.dependency." + s.name, DsArea::Services, DsSeverity::Warning, true, L"Service depends on something that is not installed: " + name,
                  L"Missing dependency: " + s.missingDeps[0], L"Reinstall the program that installed this service.");
        else if (s.autoStart && !s.running && !s.disabledDeps.empty())
            DsAdd(out, L"service.disableddep." + s.name, DsArea::Services, DsSeverity::Notice, false, L"A service it needs is disabled: " + name,
                  L"Disabled dependency: " + s.disabledDeps[0], L"If you disabled it on purpose, ignore this.");
    }
    return out;
}

// ---------------------------------------------------------------- event log
struct DsEvent { std::wstring provider; DWORD id = 0; std::wstring time; std::map<std::wstring, std::wstring> data; std::vector<std::wstring> values; };
inline std::wstring XmlUnescape(std::wstring s) {
    for (const auto& p : { std::pair<const wchar_t*, const wchar_t*>{ L"&lt;", L"<" }, { L"&gt;", L">" }, { L"&quot;", L"\"" }, { L"&apos;", L"'" }, { L"&amp;", L"&" } })
        s = ReplaceText(s, p.first, p.second, true);
    return s;
}
inline std::wstring XmlAttr(const std::wstring& xml, size_t tagStart, size_t tagEnd, const wchar_t* attr) {
    const std::wstring tag = xml.substr(tagStart, tagEnd - tagStart);
    for (wchar_t q : { L'\'', L'"' }) {
        const std::wstring key = std::wstring(L" ") + attr + L"=" + q;
        const size_t a = tag.find(key);
        if (a == std::wstring::npos) continue;
        const size_t b = tag.find(q, a + key.size());
        if (b != std::wstring::npos) return XmlUnescape(tag.substr(a + key.size(), b - a - key.size()));
    }
    return {};
}
// The few fields DeepScan needs from one event's XML.
inline DsEvent ParseEventXml(const std::wstring& xml) {
    DsEvent e;
    size_t a = xml.find(L"<Provider");
    if (a != std::wstring::npos) e.provider = XmlAttr(xml, a, xml.find(L'>', a), L"Name");
    a = xml.find(L"<EventID");
    if (a != std::wstring::npos) { const size_t g = xml.find(L'>', a); if (g != std::wstring::npos) e.id = static_cast<DWORD>(_wtoi(xml.c_str() + g + 1)); }
    a = xml.find(L"<TimeCreated");
    if (a != std::wstring::npos) e.time = XmlAttr(xml, a, xml.find(L'>', a), L"SystemTime");
    for (a = xml.find(L"<Data"); a != std::wstring::npos; a = xml.find(L"<Data", a + 5)) {
        const size_t g = xml.find(L'>', a);
        if (g == std::wstring::npos) break;
        if (xml[g - 1] == L'/') continue;
        const size_t end = xml.find(L"</Data>", g);
        if (end == std::wstring::npos) break;
        const std::wstring value = XmlUnescape(xml.substr(g + 1, end - g - 1)), name = XmlAttr(xml, a, g, L"Name");
        e.values.push_back(value);
        if (!name.empty()) e.data[name] = value;
    }
    return e;
}
inline std::wstring EventValue(const DsEvent& e, const wchar_t* name, size_t index) {
    const auto at = e.data.find(name);
    return at != e.data.end() ? at->second : index < e.values.size() ? e.values[index] : std::wstring();
}
// Microsoft Store app updates are titled "<12-letter product id>-<package name>".
inline bool IsStoreAppUpdate(const std::wstring& title) {
    if (title.size() < 14 || title[12] != L'-') return false;
    for (size_t i = 0; i < 12; ++i) if (!iswdigit(title[i]) && !(title[i] >= L'A' && title[i] <= L'Z')) return false;
    return true;
}
struct DsEventContext {
    std::map<std::wstring, std::wstring> serviceNames;   // lower-case short name -> display name (the log uses both)
    std::set<std::wstring> fixedDrives;                  // "C:" ... connected now; empty = unknown
};
// `events`: the System log's chosen events from the last 30 days.
inline DsFindings JudgeSystemEvents(const std::vector<DsEvent>& events, const DsEventContext& context = {}) {
    DsFindings out;
    struct Count { size_t n = 0; std::wstring last; std::set<DWORD> ids; };
    std::map<std::wstring, Count> services, updates, damaged;
    std::map<std::wstring, std::wstring> installed;      // update title -> latest successful install
    Count shutdowns, bugchecks, badBlocks, diskIo;
    auto count = [](Count& c, const DsEvent& e) { ++c.n; c.ids.insert(e.id); if (e.time > c.last) c.last = e.time; };
    for (const auto& e : events) {
        const std::wstring p = Lower(e.provider);
        if (p == L"service control manager") {
            // 7000/7009/7023/7024: failed to start or ended with an error; 7031/7034: ended unexpectedly.
            if (e.id == 7000 || e.id == 7009 || e.id == 7023 || e.id == 7024 || e.id == 7031 || e.id == 7034) {
                std::wstring who = e.id == 7009 ? EventValue(e, L"param2", 1) : EventValue(e, L"param1", 0);
                const auto known = context.serviceNames.find(Lower(who));
                if (known != context.serviceNames.end() && !known->second.empty()) who = known->second;
                if (!who.empty()) count(services[who], e);
            }
        } else if (p == L"microsoft-windows-kernel-power" && e.id == 41) count(shutdowns, e);
        else if (p == L"microsoft-windows-wer-systemerrorreporting" && e.id == 1001) count(bugchecks, e);
        else if ((p == L"ntfs" || p == L"microsoft-windows-ntfs") && e.id == 55) count(damaged[EventValue(e, L"DriveName", 999)], e);
        else if (p == L"disk" && e.id == 7) count(badBlocks, e);
        else if (p == L"disk" && (e.id == 51 || e.id == 153)) count(diskIo, e);
        else if (p == L"microsoft-windows-windowsupdateclient" && (e.id == 19 || e.id == 20)) {
            const std::wstring who = EventValue(e, L"updateTitle", e.id == 20 ? 1 : 0);
            if (who.empty()) continue;
            if (e.id == 20) count(updates[who], e);
            else if (e.time > installed[who]) installed[who] = e.time;
        }
    }
    auto when = [](const Count& c) { return L" " + std::to_wstring(c.n) + L" time(s) in the last 30 days, last on " + c.last.substr(0, 10) + L"."; };
    for (const auto& kv : services)
        DsAdd(out, L"events.service." + kv.first, DsArea::Services, kv.second.n >= 3 ? DsSeverity::Warning : DsSeverity::Notice, true,
              (kv.second.n >= 3 ? L"Service keeps failing: " : L"Service failed recently: ") + kv.first, L"The System log records a failure" + when(kv.second),
              L"Check or update the program this service belongs to.");
    if (shutdowns.n) DsAdd(out, L"boot.unexpected", DsArea::Startup, DsSeverity::Warning, true, L"Windows stopped without shutting down properly", L"Kernel-Power event 41" + when(shutdowns),
                           L"A power cut, a forced power-off, overheating or a crash can cause this.");
    if (bugchecks.n) DsAdd(out, L"boot.bluescreen", DsArea::Startup, DsSeverity::Warning, true, L"Windows crashed with a blue screen", L"Bug check report" + when(bugchecks),
                           L"Keep the crash dumps and check drivers and hardware.");
    for (const auto& kv : damaged) {
        const std::wstring drive = kv.first;
        // Damage recorded for a drive that is not here now (a removed USB disk, an unmounted image) is history, not an alarm.
        const bool here = drive.empty() || context.fixedDrives.empty() || context.fixedDrives.count(Lower(drive.substr(0, 2)));
        const std::wstring on = drive.empty() ? std::wstring() : L" on " + drive;
        DsAdd(out, L"fs.ntfs" + drive, DsArea::Storage, here ? DsSeverity::Critical : DsSeverity::Notice, true,
              L"The file system reported damage" + on, L"NTFS event 55" + on + when(kv.second) + (here ? L"" : L" That drive is not a fixed drive connected now."),
              here ? L"Back up your files, then check the drive with CHKDSK." : L"When you connect it again, back it up and check it with CHKDSK.", here ? L"chkdsk.scan" : L"");
    }
    if (badBlocks.n) DsAdd(out, L"disk.badblock", DsArea::Storage, DsSeverity::Critical, true, L"A drive reported a bad block", L"Disk event 7" + when(badBlocks), L"Back up your files now and check the drive's health.", L"chkdsk.scan");
    if (diskIo.n) DsAdd(out, L"disk.io", DsArea::Storage, DsSeverity::Notice, false, L"Some disk operations had to be retried", L"Disk events 51 or 153, recorded" + when(diskIo),
                        L"Can come from a cable, a driver, sleep, or a failing drive. Watch whether it grows.");
    for (const auto& kv : updates) {
        const auto done = installed.find(kv.first);
        if (done != installed.end() && done->second > kv.second.last) continue;   // it installed afterwards
        const bool store = IsStoreAppUpdate(kv.first);
        DsAdd(out, L"update.failed." + kv.first, DsArea::Integrity, store ? DsSeverity::Notice : DsSeverity::Warning, true,
              store ? L"A Store app update failed" : L"A Windows update failed to install", kv.first + L":" + when(kv.second),
              store ? L"Update the app from the Microsoft Store. An app that is open cannot be updated." : L"Retry the update. If it keeps failing, check the component store.",
              store ? L"" : L"windowsupdate.diagnose");
    }
    return out;
}
// Windows' own boot performance log: events 101 name an application that made start-up slower and by how much.
inline DsFindings JudgeBootDelays(const std::vector<DsEvent>& events) {
    DsFindings out;
    std::map<std::wstring, std::pair<size_t, unsigned long long>> apps;
    for (const auto& e : events) {
        if (e.id != 101) continue;
        std::wstring who = EventValue(e, L"FriendlyName", 999);
        if (who.empty()) who = EventValue(e, L"Name", 999);
        if (who.empty()) continue;
        auto& a = apps[who];
        ++a.first;
        a.second = std::max(a.second, _wcstoui64(EventValue(e, L"DegradationTime", 999).c_str(), nullptr, 10));
    }
    for (const auto& kv : apps)
        if (kv.second.second >= 2000)
            DsAdd(out, L"boot.delay." + kv.first, DsArea::Startup, DsSeverity::Notice, true, L"Slows start-up: " + kv.first,
                  L"Windows measured up to " + std::to_wstring(kv.second.second / 1000) + L" s of extra start-up time (" + std::to_wstring(kv.second.first) + L" record(s)).",
                  L"If you do not need it at sign-in, turn it off in its settings or in Task Manager.");
    return out;
}

// ---------------------------------------------------------------- storage
struct DsVolume { std::wstring root; uint64_t total = 0, free = 0; bool system = false; };
struct DsDisk { std::wstring id, name; int health = -1, temperature = -1, wearPercent = -1; uint64_t uncorrectedReadErrors = 0; };   // health: 0 healthy, 1 warning, 2 unhealthy
inline DsFindings JudgeVolumes(const std::vector<DsVolume>& volumes) {
    DsFindings out;
    for (const auto& v : volumes) {
        if (!v.total) continue;
        const double pct = 100.0 * v.free / v.total;
        const std::wstring evidence = v.root + L" has " + FormatBytes(v.free) + L" free of " + FormatBytes(v.total) + L".";
        // The same limits the 3.0.4 health scan uses.
        if (v.system && pct < 5) DsAdd(out, L"space." + v.root, DsArea::Storage, DsSeverity::Critical, true, L"The system drive is almost full", evidence, L"Free space with Smart Cleaner and Storage Analyzer.", L"cleaner.open");
        else if (v.system && pct < 12) DsAdd(out, L"space." + v.root, DsArea::Storage, DsSeverity::Warning, true, L"The system drive is getting full", evidence, L"Free space with Smart Cleaner and Storage Analyzer.", L"cleaner.open");
        else if (!v.system && pct < 5) DsAdd(out, L"space." + v.root, DsArea::Storage, DsSeverity::Notice, true, L"A drive is almost full: " + v.root, evidence, L"See what uses it with Storage Analyzer.");
    }
    return out;
}
inline DsFindings JudgeDisks(const std::vector<DsDisk>& disks) {
    DsFindings out;
    for (const auto& d : disks) {
        if (d.health == 1 || d.health == 2)
            DsAdd(out, L"disk.health." + d.id, DsArea::Storage, d.health == 2 ? DsSeverity::Critical : DsSeverity::Warning, true, L"Drive health problem: " + d.name,
                  d.health == 2 ? L"Windows reports this drive as unhealthy." : L"Windows reports a health warning for this drive.", L"Back up your files and check the drive with the maker's tool.");
        if (d.uncorrectedReadErrors)
            DsAdd(out, L"disk.errors." + d.id, DsArea::Storage, DsSeverity::Warning, true, L"Unreadable data on: " + d.name,
                  std::to_wstring(d.uncorrectedReadErrors) + L" uncorrected read error(s) counted by the drive.", L"Back up your files.");
        if (d.wearPercent >= 80)
            DsAdd(out, L"disk.wear." + d.id, DsArea::Storage, DsSeverity::Warning, true, L"Drive is near the end of its rated life: " + d.name,
                  std::to_wstring(d.wearPercent) + L"% of its rated wear is used.", L"Plan a replacement and keep backups.");
        if (d.temperature >= 70)
            DsAdd(out, L"disk.heat." + d.id, DsArea::Storage, DsSeverity::Notice, false, L"Drive is hot: " + d.name,
                  std::to_wstring(d.temperature) + L" C at the moment of the scan.", L"Check cooling if it stays this hot.");
    }
    return out;
}

// ---------------------------------------------------------------- drivers
struct DsDevice { std::wstring id, name, devClass; DWORD problem = 0; };   // problem: Device Manager's code (0 = working)
inline DsFindings JudgeDevices(const std::vector<DsDevice>& devices) {
    DsFindings out;
    for (const auto& d : devices) {
        if (!d.problem || d.problem == 45) continue;   // 45: not connected now
        const std::wstring evidence = L"Device Manager reports code " + std::to_wstring(d.problem) + L".";
        if (d.problem == 22) DsAdd(out, L"device." + d.id, DsArea::Drivers, DsSeverity::Notice, true, L"Device is disabled: " + d.name, evidence, L"Someone turned it off. Enable it in Device Manager if you need it.");
        else if (d.problem == 28) DsAdd(out, L"device." + d.id, DsArea::Drivers, DsSeverity::Warning, true, L"No driver installed: " + d.name, evidence, L"Get the driver from Windows Update or the computer maker.");
        else DsAdd(out, L"device." + d.id, DsArea::Drivers, DsSeverity::Warning, true, L"Device is not working: " + d.name, evidence, L"Check it in Device Manager. Get drivers from Windows Update or the computer maker.");
    }
    return out;
}
// A driver is never called a problem because of its version or age; only a missing signature is worth a note.
inline DsFindings JudgeDriverSignatures(const std::vector<DriverEntry>& drivers) {
    DsFindings out;
    std::set<std::wstring> seen;
    for (const auto& d : drivers)
        if (d.signKnown && !d.isSigned && seen.insert(Lower(d.deviceName)).second)
            DsAdd(out, L"driver.unsigned." + d.deviceName, DsArea::Drivers, DsSeverity::Notice, false, L"Driver without a signature: " + d.deviceName,
                  L"Windows lists it as not signed (provider: " + (d.provider.empty() ? std::wstring(L"unknown") : d.provider) + L", version " + d.version + L").",
                  L"Fine if you installed it knowingly (some tools and virtual devices).");
    return out;
}

// ---------------------------------------------------------------- security
// Windows Security Center's own verdict per area, third-party products included. Values: 0 good, 1 not monitored, 2 poor, 3 snoozed.
struct DsSecurity { int antivirus = -1, firewall = -1, updates = -1, uac = -1; int secureBoot = -1; bool pendingRestart = false; };
inline DsFindings JudgeSecurity(const DsSecurity& s) {
    DsFindings out;
    auto area = [&](int v, const wchar_t* id, const wchar_t* name, DsSeverity bad) {
        if (v == 2) DsAdd(out, std::wstring(L"security.") + id, DsArea::Security, bad, true, std::wstring(name) + L" needs attention", L"Windows Security Center rates it as poor.", L"Open Windows Security and follow its advice.", L"settings.security");
        else if (v == 3) DsAdd(out, std::wstring(L"security.") + id, DsArea::Security, DsSeverity::Notice, true, std::wstring(name) + L" warnings are paused", L"Windows Security Center reports it as snoozed.", L"Open Windows Security to review it.", L"settings.security");
        else if (v == 1) DsAdd(out, std::wstring(L"security.") + id, DsArea::Security, DsSeverity::Notice, false, std::wstring(name) + L" is not monitored", L"Windows Security Center is not watching it.", L"Check that it is set up the way you want.", L"settings.security");
    };
    area(s.antivirus, L"antivirus", L"Antivirus protection", DsSeverity::Critical);
    area(s.firewall, L"firewall", L"Firewall", DsSeverity::Warning);
    area(s.updates, L"updates", L"Automatic updates", DsSeverity::Warning);
    area(s.uac, L"uac", L"User Account Control", DsSeverity::Warning);
    if (s.secureBoot == 0) DsAdd(out, L"security.secureboot", DsArea::Security, DsSeverity::Notice, true, L"Secure Boot is off", L"The firmware reports Secure Boot as disabled.", L"Some setups need it off. It is changed in the firmware settings.");
    if (s.pendingRestart) DsAdd(out, L"security.restart", DsArea::Security, DsSeverity::Notice, true, L"Windows is waiting for a restart", L"A pending restart is recorded.", L"Restart to finish installing changes.", L"restart");
    return out;
}

// ---------------------------------------------------------------- performance
struct DsPerf { int cpu = -1, memory = -1, commit = -1; uint64_t uptimeMs = 0, totalMemory = 0; std::wstring topProcess; uint64_t topProcessBytes = 0; };
// One short measurement can only ever suggest a problem, so everything here is "Potential" (except the uptime, which is exact).
inline DsFindings JudgePerformance(const DsPerf& p) {
    DsFindings out;
    if (p.cpu >= 90) DsAdd(out, L"perf.cpu", DsArea::Performance, DsSeverity::Notice, false, L"The processor was very busy", std::to_wstring(p.cpu) + L"% during the measurement.", L"Open Process Manager to see what is using it.");
    if (p.memory >= 90) DsAdd(out, L"perf.memory", DsArea::Performance, DsSeverity::Warning, false, L"Memory is almost full", std::to_wstring(p.memory) + L"% in use during the measurement.", L"Close programs you do not need.");
    if (p.commit >= 90) DsAdd(out, L"perf.commit", DsArea::Performance, DsSeverity::Warning, false, L"Windows is close to its memory limit", std::to_wstring(p.commit) + L"% of the commit limit is used.", L"Programs may fail. Close some, or let Windows manage the page file.");
    if (p.totalMemory && p.topProcessBytes > p.totalMemory / 4) DsAdd(out, L"perf.process", DsArea::Performance, DsSeverity::Notice, false, L"One program uses a lot of memory: " + p.topProcess, FormatBytes(p.topProcessBytes) + L" of " + FormatBytes(p.totalMemory) + L".", L"Restart it if it keeps growing.");
    if (p.uptimeMs > 14ull * 86400000ull) DsAdd(out, L"perf.uptime", DsArea::Performance, DsSeverity::Notice, true, L"Windows has not restarted for a long time", std::to_wstring(p.uptimeMs / 86400000ull) + L" days since the last start.", L"A restart can free resources and finish updates.", L"restart");
    return out;
}

// ---------------------------------------------------------------- live collection (read-only)
inline bool CollectServices(std::vector<DsService>& out, const std::wstring& windowsDir) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT | SC_MANAGER_ENUMERATE_SERVICE);
    if (!scm) return false;
    DWORD needed = 0, count = 0, resume = 0;
    EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL, nullptr, 0, &needed, &count, &resume, nullptr);
    std::vector<uint8_t> buf(static_cast<size_t>(needed) + 65536);
    resume = 0;
    if (!EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL, buf.data(), static_cast<DWORD>(buf.size()), &needed, &count, &resume, nullptr)) { CloseServiceHandle(scm); return false; }
    const auto* list = reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
    for (DWORD i = 0; i < count; ++i) {
        DsService s;
        s.name = list[i].lpServiceName; s.display = list[i].lpDisplayName ? list[i].lpDisplayName : L"";
        s.running = list[i].ServiceStatusProcess.dwCurrentState != SERVICE_STOPPED;
        s.exitCode = list[i].ServiceStatusProcess.dwWin32ExitCode;
        s.serviceExitCode = list[i].ServiceStatusProcess.dwServiceSpecificExitCode;
        s.perUser = (list[i].ServiceStatusProcess.dwServiceType & 0x40) != 0;
        SC_HANDLE h = OpenServiceW(scm, s.name.c_str(), SERVICE_QUERY_CONFIG);
        if (!h) continue;
        DWORD size = 0;
        QueryServiceConfigW(h, nullptr, 0, &size);
        std::vector<uint8_t> cfgBuf(size);
        if (size && QueryServiceConfigW(h, reinterpret_cast<QUERY_SERVICE_CONFIGW*>(cfgBuf.data()), size, &size)) {
            const auto* cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(cfgBuf.data());
            s.autoStart = cfg->dwStartType == SERVICE_AUTO_START;
            s.disabled = cfg->dwStartType == SERVICE_DISABLED;
            s.imagePath = cfg->lpBinaryPathName ? cfg->lpBinaryPathName : L"";
            for (const wchar_t* d = cfg->lpDependencies; d && *d; d += wcslen(d) + 1) {
                if (*d == SC_GROUP_IDENTIFIERW) continue;
                SC_HANDLE dep = OpenServiceW(scm, d, SERVICE_QUERY_CONFIG);
                if (!dep) { if (GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST) s.missingDeps.push_back(d); continue; }
                DWORD n = 0; QueryServiceConfigW(dep, nullptr, 0, &n);
                std::vector<uint8_t> b(n);
                if (n && QueryServiceConfigW(dep, reinterpret_cast<QUERY_SERVICE_CONFIGW*>(b.data()), n, &n) &&
                    reinterpret_cast<QUERY_SERVICE_CONFIGW*>(b.data())->dwStartType == SERVICE_DISABLED) s.disabledDeps.push_back(d);
                CloseServiceHandle(dep);
            }
            DWORD n = 0;
            QueryServiceConfig2W(h, SERVICE_CONFIG_TRIGGER_INFO, nullptr, 0, &n);
            std::vector<uint8_t> trigger(n);
            if (n && QueryServiceConfig2W(h, SERVICE_CONFIG_TRIGGER_INFO, trigger.data(), n, &n)) s.triggerStart = reinterpret_cast<SERVICE_TRIGGER_INFO*>(trigger.data())->cTriggers > 0;
            // A shared host: the file that matters is the service's own DLL.
            s.binary = ResolveServiceBinary(s.imagePath, windowsDir);
            if (Lower(NameOf(s.binary)) == L"svchost.exe") {
                std::wstring dll = RegStr(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\" + s.name + L"\\Parameters", L"ServiceDll");
                if (dll.empty()) dll = RegStr(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\" + s.name, L"ServiceDll");
                s.binary = Expand(dll);
            }
            if (!s.binary.empty()) s.binaryState = CheckTarget(s.binary);
        }
        CloseServiceHandle(h);
        out.push_back(std::move(s));
    }
    CloseServiceHandle(scm);
    return !out.empty();
}
// False when the log cannot be read (some need administrator rights).
inline bool CollectEvents(const wchar_t* channel, const std::wstring& xpath, std::vector<DsEvent>& out, size_t max = 2000) {
    EVT_HANDLE q = EvtQuery(nullptr, channel, xpath.c_str(), EvtQueryChannelPath | EvtQueryReverseDirection);
    if (!q) return false;
    EVT_HANDLE batch[32]; DWORD got = 0;
    std::vector<wchar_t> buf(8192);
    while (out.size() < max && EvtNext(q, 32, batch, 5000, 0, &got)) {
        for (DWORD i = 0; i < got; ++i) {
            DWORD used = 0, props = 0;
            if (!EvtRender(nullptr, batch[i], EvtRenderEventXml, static_cast<DWORD>(buf.size() * 2), buf.data(), &used, &props) && GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
                buf.resize(used / 2 + 1);
                EvtRender(nullptr, batch[i], EvtRenderEventXml, static_cast<DWORD>(buf.size() * 2), buf.data(), &used, &props);
            }
            if (used) out.push_back(ParseEventXml(std::wstring(buf.data(), wcsnlen(buf.data(), used / 2))));
            EvtClose(batch[i]);
        }
    }
    const DWORD end = GetLastError();
    EvtClose(q);
    return end == ERROR_NO_MORE_ITEMS || out.size() >= max;
}
inline std::wstring EventsXPath(const wchar_t* filter, int days) {
    return std::wstring(L"*[System[(") + filter + L") and TimeCreated[timediff(@SystemTime) <= " + std::to_wstring(static_cast<long long>(days) * 86400000LL) + L"]]]";
}
inline bool CollectDevices(std::vector<DsDevice>& out) {
    HDEVINFO set = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) return false;
    SP_DEVINFO_DATA info{ sizeof(info) };
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &info); ++i) {
        ULONG status = 0, problem = 0;
        if (CM_Get_DevNode_Status(&status, &problem, info.DevInst, 0) != CR_SUCCESS) continue;
        DsDevice d;
        d.problem = (status & DN_HAS_PROBLEM) ? problem : 0;
        auto prop = [&](DWORD p) {
            wchar_t b[512]{}; DWORD type = 0;
            return SetupDiGetDeviceRegistryPropertyW(set, &info, p, &type, reinterpret_cast<PBYTE>(b), sizeof(b) - 2, nullptr) ? std::wstring(b) : std::wstring();
        };
        d.name = prop(SPDRP_FRIENDLYNAME); if (d.name.empty()) d.name = prop(SPDRP_DEVICEDESC);
        d.devClass = prop(SPDRP_CLASS);
        wchar_t id[MAX_DEVICE_ID_LEN]{};
        if (SetupDiGetDeviceInstanceIdW(set, &info, id, MAX_DEVICE_ID_LEN, nullptr)) d.id = id;
        if (d.name.empty()) d.name = d.id;
        out.push_back(std::move(d));
    }
    SetupDiDestroyDeviceInfoList(set);
    return !out.empty();
}
inline bool CollectVolumes(std::vector<DsVolume>& out) {
    wchar_t drives[512]{};
    if (!GetLogicalDriveStringsW(511, drives)) return false;
    const std::wstring system = WinDir().substr(0, 3);
    for (const wchar_t* d = drives; *d; d += wcslen(d) + 1) {
        if (GetDriveTypeW(d) != DRIVE_FIXED) continue;
        ULARGE_INTEGER avail{}, total{}, free{};
        if (GetDiskFreeSpaceExW(d, &avail, &total, &free)) out.push_back({ d, total.QuadPart, free.QuadPart, SamePath(d, system) });
    }
    return !out.empty();
}
inline bool CollectDisks(std::vector<DsDisk>& out) {
    for (auto& r : WmiQuery(L"ROOT\\Microsoft\\Windows\\Storage", L"SELECT DeviceId, FriendlyName, HealthStatus FROM MSFT_PhysicalDisk", { L"DeviceId", L"FriendlyName", L"HealthStatus" })) {
        DsDisk d; d.id = r[L"DeviceId"]; d.name = r[L"FriendlyName"];
        if (!r[L"HealthStatus"].empty()) { const int h = _wtoi(r[L"HealthStatus"].c_str()); d.health = h >= 0 && h <= 2 ? h : -1; }
        out.push_back(std::move(d));
    }
    // Reliability counters need administrator rights; without them these stay unknown.
    for (auto& r : WmiQuery(L"ROOT\\Microsoft\\Windows\\Storage", L"SELECT DeviceId, Temperature, Wear, ReadErrorsUncorrected FROM MSFT_StorageReliabilityCounter",
                            { L"DeviceId", L"Temperature", L"Wear", L"ReadErrorsUncorrected" }))
        for (auto& d : out)
            if (d.id == r[L"DeviceId"]) {
                if (!r[L"Temperature"].empty() && _wtoi(r[L"Temperature"].c_str()) > 0) d.temperature = _wtoi(r[L"Temperature"].c_str());
                if (!r[L"Wear"].empty()) d.wearPercent = _wtoi(r[L"Wear"].c_str());
                d.uncorrectedReadErrors = _wcstoui64(r[L"ReadErrorsUncorrected"].c_str(), nullptr, 10);
            }
    return !out.empty();
}
inline bool CollectSecurity(DsSecurity& s) {
    auto health = [](DWORD provider) {
        WSC_SECURITY_PROVIDER_HEALTH h;
        return WscGetSecurityProviderHealth(provider, &h) == S_OK ? static_cast<int>(h) : -1;
    };
    s.antivirus = health(WSC_SECURITY_PROVIDER_ANTIVIRUS);
    s.firewall = health(WSC_SECURITY_PROVIDER_FIREWALL);
    s.updates = health(WSC_SECURITY_PROVIDER_AUTOUPDATE_SETTINGS);
    s.uac = health(WSC_SECURITY_PROVIDER_USER_ACCOUNT_CONTROL);
    const RegValue sb = RegGet(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State", L"UEFISecureBootEnabled");
    if (sb.exists && sb.data.size() >= 4) s.secureBoot = *reinterpret_cast<const DWORD*>(sb.data.data()) ? 1 : 0;
    s.pendingRestart = PendingReboot();
    return s.antivirus >= 0 || s.firewall >= 0 || s.uac >= 0;
}
inline bool CollectPerformance(DsPerf& p) {
    p.cpu = SampleCpuPercent(1500);
    MEMORYSTATUSEX m{ sizeof(m) };
    if (!GlobalMemoryStatusEx(&m)) return false;
    p.memory = static_cast<int>(m.dwMemoryLoad);
    p.totalMemory = m.ullTotalPhys;
    if (m.ullTotalPageFile) p.commit = static_cast<int>(100 - m.ullAvailPageFile * 100 / m.ullTotalPageFile);
    p.uptimeMs = GetTickCount64();
    for (const auto& r : ProcCollectLive())
        if (r.workingSet > p.topProcessBytes) { p.topProcessBytes = r.workingSet; p.topProcess = r.name; }
    return true;
}
// Sign-in and start-up tasks whose program file is gone.
inline bool CollectBrokenTasks(DsFindings& out) {
    ITaskService* service = nullptr;
    VARIANT none; VariantInit(&none);
    if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService, reinterpret_cast<void**>(&service)))) return false;
    if (FAILED(service->Connect(none, none, none, none))) { service->Release(); return false; }
    std::vector<ITaskFolder*> folders;
    ITaskFolder* root = nullptr;
    BSTR slash = SysAllocString(L"\\");
    if (SUCCEEDED(service->GetFolder(slash, &root))) folders.push_back(root);
    SysFreeString(slash);
    const bool ok = !folders.empty();
    for (size_t visited = 0; !folders.empty() && visited < 2000; ++visited) {
        ITaskFolder* folder = folders.back(); folders.pop_back();
        ITaskFolderCollection* subs = nullptr;
        if (SUCCEEDED(folder->GetFolders(0, &subs))) {
            LONG n = 0; subs->get_Count(&n);
            for (LONG i = 1; i <= n; ++i) {
                VARIANT at; VariantInit(&at); at.vt = VT_I4; at.lVal = i;
                ITaskFolder* sub = nullptr;
                if (SUCCEEDED(subs->get_Item(at, &sub))) folders.push_back(sub);
            }
            subs->Release();
        }
        IRegisteredTaskCollection* tasks = nullptr;
        if (SUCCEEDED(folder->GetTasks(TASK_ENUM_HIDDEN, &tasks))) {
            LONG n = 0; tasks->get_Count(&n);
            for (LONG i = 1; i <= n; ++i) {
                VARIANT at; VariantInit(&at); at.vt = VT_I4; at.lVal = i;
                Com<IRegisteredTask> task; Com<ITaskDefinition> def; Com<ITriggerCollection> triggers; Com<IActionCollection> actions;
                if (FAILED(tasks->get_Item(at, &task))) continue;
                VARIANT_BOOL enabled = VARIANT_FALSE;
                if (FAILED(task->get_Enabled(&enabled)) || !enabled || FAILED(task->get_Definition(&def)) || FAILED(def->get_Triggers(&triggers)) || FAILED(def->get_Actions(&actions))) continue;
                bool atStart = false;
                LONG count = 0; triggers->get_Count(&count);
                for (LONG t = 1; t <= count && !atStart; ++t) {
                    Com<ITrigger> trigger; TASK_TRIGGER_TYPE2 type;
                    if (SUCCEEDED(triggers->get_Item(t, &trigger)) && SUCCEEDED(trigger->get_Type(&type))) atStart = type == TASK_TRIGGER_LOGON || type == TASK_TRIGGER_BOOT;
                }
                if (!atStart) continue;
                actions->get_Count(&count);
                for (LONG a = 1; a <= count; ++a) {
                    Com<IAction> action; Com<IExecAction> exec;
                    if (FAILED(actions->get_Item(a, &action)) || FAILED(action->QueryInterface(IID_IExecAction, reinterpret_cast<void**>(&exec)))) continue;
                    BSTR path = nullptr;
                    if (FAILED(exec->get_Path(&path)) || !path) continue;
                    const std::wstring exe = TrimQuotes(Expand(path));
                    SysFreeString(path);
                    if (IsHostProgram(exe) || IsUnder(exe, WinDir()) || CheckTarget(exe) != TargetState::Missing) continue;
                    BSTR name = nullptr; task->get_Path(&name);
                    const std::wstring taskPath = name ? name : L"?";
                    SysFreeString(name);
                    DsAdd(out, L"task." + taskPath, DsArea::Startup, DsSeverity::Notice, true, L"Sign-in task points to a missing program",
                          taskPath + L" starts " + exe + L", which does not exist.", L"Reinstall or uninstall the program that created the task.");
                }
            }
            tasks->Release();
        }
        folder->Release();
    }
    for (ITaskFolder* f : folders) f->Release();
    service->Release();
    return ok;
}
// Runs DISM or SFC (they only read with these arguments) and can be cancelled.
inline bool RunIntegrityTool(const std::wstring& tool, DsToolVerdict& verdict, const std::atomic<bool>* cancel) {
    const bool sfc = tool == L"sfc";
    const std::wstring args = sfc ? L"/verifyonly" : tool == L"dism.scan" ? L"/Online /English /Cleanup-Image /ScanHealth" : L"/Online /English /Cleanup-Image /CheckHealth";
    const SevenZipRun run = RunSevenZip(SysDir() + (sfc ? L"\\sfc.exe" : L"\\Dism.exe"), args, cancel);   // the same cancellable hidden runner
    if (!run.started || run.cancelled) return false;
    const std::wstring text = DecodeToolOutput(run.output);
    verdict = sfc ? ParseSfc(text) : ParseDism(run.code, text);
    return true;
}

// ---------------------------------------------------------------- the scan
struct DsCheck { std::wstring id, title; DsArea area = DsArea::Performance; bool ran = false; std::wstring whyNot; };
struct DsReport {
    std::vector<DsCheck> checks;
    DsFindings findings;                 // most severe first
    bool cancelled = false;
    size_t NotChecked() const { return static_cast<size_t>(std::count_if(checks.begin(), checks.end(), [](const DsCheck& c) { return !c.ran; })); }
};
struct DsProbe {
    std::wstring id, title;
    DsArea area = DsArea::Performance;
    // Fills findings and returns true, or returns false with the reason it could not check.
    std::function<bool(DsFindings&, std::wstring& why, const std::atomic<bool>* cancel)> run;
};
struct DsOptions { bool integrityQuick = true, integrityDeep = false; };   // deep = DISM ScanHealth and SFC VerifyOnly (many minutes)
inline std::vector<DsProbe> LiveProbes(const DsOptions& o) {
    std::vector<DsProbe> v;
    auto add = [&](const wchar_t* id, const wchar_t* title, DsArea area, std::function<bool(DsFindings&, std::wstring&, const std::atomic<bool>*)> run) { v.push_back({ id, title, area, std::move(run) }); };
    auto integrity = [&](const wchar_t* tool, const wchar_t* title) {
        const std::wstring t = tool;
        add(tool, title, DsArea::Integrity, [t](DsFindings& f, std::wstring& why, const std::atomic<bool>* c) {
            if (!IsElevated()) { why = L"Administrator rights are needed."; return false; }
            DsToolVerdict verdict = DsToolVerdict::Unknown;
            if (!RunIntegrityTool(t, verdict, c)) { why = L"The tool could not run."; return false; }
            return JudgeIntegrity(t, verdict, f, why);
        });
    };
    if (o.integrityDeep) { integrity(L"dism.scan", L"Component store (DISM ScanHealth)"); integrity(L"sfc", L"Protected system files (SFC VerifyOnly)"); }
    else if (o.integrityQuick) integrity(L"dism.check", L"Component store (DISM CheckHealth)");
    add(L"events", L"System log: failures, crashes, disk errors, failed updates", DsArea::Services, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        std::vector<DsEvent> e;
        const wchar_t* filter = L"(Provider[@Name='Service Control Manager'] and (EventID=7000 or EventID=7009 or EventID=7023 or EventID=7024 or EventID=7031 or EventID=7034)) or "
                                L"(Provider[@Name='Microsoft-Windows-Kernel-Power'] and EventID=41) or (Provider[@Name='Microsoft-Windows-WER-SystemErrorReporting'] and EventID=1001) or "
                                L"(Provider[@Name='Ntfs' or @Name='Microsoft-Windows-Ntfs'] and EventID=55) or (Provider[@Name='disk'] and (EventID=7 or EventID=51 or EventID=153)) or "
                                L"(Provider[@Name='Microsoft-Windows-WindowsUpdateClient'] and (EventID=19 or EventID=20))";
        if (!CollectEvents(L"System", EventsXPath(filter, 30), e)) { why = L"The System log could not be read."; return false; }
        DsEventContext context;
        std::vector<DsService> services;
        if (CollectServices(services, WinDir())) for (const auto& s : services) context.serviceNames[Lower(s.name)] = s.display;
        std::vector<DsVolume> volumes;
        if (CollectVolumes(volumes)) for (const auto& v : volumes) context.fixedDrives.insert(Lower(v.root.substr(0, 2)));
        for (auto& x : JudgeSystemEvents(e, context)) f.push_back(x);
        return true;
    });
    add(L"services", L"Services", DsArea::Services, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        std::vector<DsService> s;
        if (!CollectServices(s, WinDir())) { why = L"The service list could not be read."; return false; }
        for (auto& x : JudgeServices(s)) f.push_back(x);
        return true;
    });
    add(L"boot", L"Start-up delays measured by Windows", DsArea::Startup, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        std::vector<DsEvent> e;
        if (!CollectEvents(L"Microsoft-Windows-Diagnostics-Performance/Operational", EventsXPath(L"EventID=101", 30), e)) { why = L"Windows' boot performance log needs administrator rights."; return false; }
        for (auto& x : JudgeBootDelays(e)) f.push_back(x);
        return true;
    });
    add(L"startup", L"Start-up entries", DsArea::Startup, [](DsFindings& f, std::wstring&, const std::atomic<bool>* c) {
        RegEnv env = LiveRegEnv();
        env.locations.erase(std::remove_if(env.locations.begin(), env.locations.end(), [](const RegLocation& l) { return l.kind != RegIssueKind::Startup; }), env.locations.end());
        for (const auto& r : ScanRegistry(env, c).findings)
            DsAdd(f, L"startup." + r.Path() + L"." + r.valueName, DsArea::Startup, DsSeverity::Notice, r.highConfidence, L"Start-up entry for a missing program: " + r.name,
                  r.currentValue + L" - " + r.reason, L"Review it in Registry Care.", L"registrycare.open");
        return true;
    });
    add(L"tasks", L"Sign-in and start-up tasks", DsArea::Startup, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        if (CollectBrokenTasks(f)) return true;
        why = L"Task Scheduler could not be read."; return false;
    });
    add(L"volumes", L"Free space", DsArea::Storage, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        std::vector<DsVolume> d;
        if (!CollectVolumes(d)) { why = L"The drives could not be read."; return false; }
        for (auto& x : JudgeVolumes(d)) f.push_back(x);
        return true;
    });
    add(L"disks", L"Drive health", DsArea::Storage, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        std::vector<DsDisk> d;
        if (!CollectDisks(d)) { why = L"Windows did not report the drives' health."; return false; }
        for (auto& x : JudgeDisks(d)) f.push_back(x);
        return true;
    });
    add(L"devices", L"Device Manager", DsArea::Drivers, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        std::vector<DsDevice> d;
        if (!CollectDevices(d)) { why = L"The device list could not be read."; return false; }
        for (auto& x : JudgeDevices(d)) f.push_back(x);
        return true;
    });
    add(L"signatures", L"Driver signatures", DsArea::Drivers, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        const std::vector<DriverEntry> d = EnumSignedDrivers();
        if (d.empty()) { why = L"Windows did not return the driver list."; return false; }
        for (auto& x : JudgeDriverSignatures(d)) f.push_back(x);
        return true;
    });
    add(L"security", L"Security Center", DsArea::Security, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        DsSecurity s;
        if (!CollectSecurity(s)) { why = L"Windows Security Center did not answer."; return false; }
        for (auto& x : JudgeSecurity(s)) f.push_back(x);
        return true;
    });
    add(L"performance", L"Current load", DsArea::Performance, [](DsFindings& f, std::wstring& why, const std::atomic<bool>*) {
        DsPerf p;
        if (!CollectPerformance(p)) { why = L"The load could not be measured."; return false; }
        for (auto& x : JudgePerformance(p)) f.push_back(x);
        return true;
    });
    return v;
}
inline DsReport RunDeepScan(const std::vector<DsProbe>& probes, const std::atomic<bool>* cancel = nullptr,
                            const std::function<void(size_t done, size_t total, const std::wstring& title)>& progress = {}) {
    DsReport r;
    for (size_t i = 0; i < probes.size(); ++i) {
        const DsProbe& p = probes[i];
        DsCheck c{ p.id, p.title, p.area, false, {} };
        if (Cancelled(cancel)) { r.cancelled = true; c.whyNot = L"The scan was cancelled."; r.checks.push_back(c); continue; }
        if (progress) progress(i, probes.size(), p.title);
        DsFindings found;
        std::wstring why;
        try { c.ran = p.run && p.run(found, why, cancel); }
        catch (...) { c.ran = false; why = L"The check failed unexpectedly."; }
        if (Cancelled(cancel)) { r.cancelled = true; c.ran = false; why = L"The scan was cancelled."; }
        if (c.ran) for (auto& f : found) { f.check = p.id; r.findings.push_back(std::move(f)); }
        else c.whyNot = why.empty() ? std::wstring(L"It could not be checked.") : why;
        r.checks.push_back(c);
    }
    std::stable_sort(r.findings.begin(), r.findings.end(), [](const DsFinding& a, const DsFinding& b) {
        return a.severity != b.severity ? a.severity > b.severity : a.confirmed > b.confirmed;
    });
    return r;
}

}  // namespace ak::util
