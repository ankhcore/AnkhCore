// eng_actions.h - Anubis Omega 2: the Action Registry, the pure part. Everything Anubis can DO is one entry here, as data.
//
// An action has an id, a name, a description, the parameters it takes and the rule each parameter must pass, what permission it needs, how risky it
// is, how it is executed, what result to expect, how to undo it, and what is written to the operation history. The language model (or the plain-speech
// parser) can only NAME a registered action; the parameters are validated here before anything runs; an unknown id or a parameter that does not pass
// is refused. No action runs a command line that came from text: the executors are the app's own functions (see actions_live.h).
// Pure (no Windows calls), so each rule is unit-tested.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ak {

enum class ActRisk { None = 0, Low, Medium, High };               // None: only reads or says something
enum class ActPerm { Free, Confirm, Admin };                      // Confirm: the person is asked first; Admin: needs the elevated app
enum class ActUndo { NotNeeded, Reversible, Manual };             // Reversible: the app keeps what it needs to put it back; Manual: how to undo is explained
enum class ActParamType { Text, ModId, OnOff, Number };

struct ActParam { std::wstring name; ActParamType type = ActParamType::Text; bool required = true; int minV = 0, maxV = 0; };
struct ActionDef {
    std::wstring id, nameEn, nameAr, description;
    std::vector<ActParam> params;
    ActPerm perm = ActPerm::Free;
    ActRisk risk = ActRisk::None;
    ActUndo undo = ActUndo::NotNeeded;
    std::wstring executor;       // the app function that runs it (documentation + a test checks it is named)
    std::wstring expected;       // what the person should see when it worked
    std::wstring rollback;       // how it is undone
    bool changes = false;        // does it change anything on this PC
    bool offline = true;         // runs without the internet
};

inline const std::vector<ActionDef>& ActionRegistry() {
    static const std::vector<ActionDef> v = {
        {L"device_window", L"Device report", L"تقرير الجهاز", L"Sampled GPU load, component energy and network variation.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Sampled GPU load, component energy and network variation or a coverage notice.", L"", false, true},
        {L"startup_impact", L"Startup impact", L"تأثير بدء التشغيل", L"Slow startup applications recorded by Windows.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Slow startup applications recorded by Windows or a coverage notice.", L"", false, true},
        {L"driver_health", L"Device status codes", L"حالة التعريفات", L"Device Manager problem codes, including disabled devices.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Device Manager problem codes, including disabled devices or a coverage notice.", L"", false, true},
        {L"crash_window", L"Crash history", L"سجل الأعطال", L"Pressure readings during the five minutes before each event.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Pressure readings during the five minutes before each event or a coverage notice.", L"", false, true},
        {L"service_tree", L"Service dependencies", L"تبعيات خدمة", L"Service dependency tree up to four levels.",
         {{L"service",ActParamType::Text,true,1,256}}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Service dependency tree up to four levels or a coverage notice.", L"", false, true},
        {L"ai_usage", L"AI usage", L"استهلاك الذكاء", L"Per-provider session latency, success, reported tokens and cost.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Per-provider session latency, success, reported tokens and cost or a coverage notice.", L"", false, true},
        {L"capability_health", L"Capability signature", L"تحقق من القدرات", L"Signature and schema status of the shipped capability file.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisLocalReport46", L"Signature and schema status of the shipped capability file or a coverage notice.", L"", false, true},
        {L"windhawk_mod", L"Turn a Ptah mod on or off", L"تشغيل أو إيقاف مود في Ptah", L"Enables or disables one installed Ptah mod through the Ptah command line, then reads the state back.",
         {{L"mod", ActParamType::ModId, true, 0, 0}, {L"mode", ActParamType::OnOff, true, 0, 0}}, ActPerm::Free, ActRisk::Low, ActUndo::Reversible,
         L"AnubisRunWh (windhawk-cli mod enable/disable)", L"The mod's state read back equals the request; a \"put it back\" reply is offered.", L"The same action with the opposite mode (offered right after).", true, true},
        {L"ram_clean", L"Free memory", L"تفضية الرام", L"Trims what programs hold in memory (working sets). Closes nothing.",
         {}, ActPerm::Free, ActRisk::Low, ActUndo::NotNeeded, L"RamTrimWorkingSets", L"The available memory before and after; no claim of a gain when there is none.", L"Not needed: Windows gives the memory back to a program when it needs it.", true, true},
        {L"ram_status", L"Memory status", L"حالة الرام", L"Says how much memory is used and which programs use most.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"RamNow + RamReadTopUsers", L"Percent used and the top programs.", L"", false, true},
        {L"health_scan", L"Scan this PC", L"فحص الجهاز", L"Reads the state of the PC and lists what needs attention. Changes nothing.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisScanQuiet", L"A summary of what was found.", L"", false, true},
        {L"device_status", L"Device status", L"حالة الجهاز", L"Says the PC's status right now (CPU, internet, last scan result) instantly, with no new scan.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisDeviceStatusText", L"An instant one-line status.", L"", false, true},
        {L"disk_space_status", L"Disk space status", L"مساحة التخزين", L"Says how much free space is left on the system drive right now, from the last reading. No new scan.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisDiskSpaceText", L"An instant free/total line.", L"", false, true},
        {L"clear_chat", L"Clear Anubis chat", L"تنضيف شات أنوبيس", L"Clears the Anubis chat history and starts a fresh conversation. Nothing on the PC changes.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"clear_chat", L"The chat view is empty again.", L"", false, true},
        {L"dismiss_popup", L"Dismiss Anubis card", L"تجاهل كارت أنوبيس", L"Closes the small Anubis card on the screen right now. The chat history and anything else stay as they are.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"dismiss_popup", L"The on-screen card disappears.", L"", false, true},
        {L"cpu_guard_report", L"CPU heat guard report", L"تقرير حارس حرارة المعالج", L"Says what the CPU heat guard last did and why (or its current state) instantly, from the last reading. No new scan, nothing changes.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"cpu_guard_report", L"A line about the guard's last change or current cap.", L"", false, true},
        {L"clean_safe", L"Clean the safe junk files", L"تنضيف الملفات الزايدة الآمنة", L"Cleans what the last scan found safe to clean. Asks first; what is removed goes through the System Care rules.",
         {}, ActPerm::Confirm, ActRisk::Medium, ActUndo::Manual, L"AnubisCleanSafe (CareFixAllSafe)", L"The space freed and the items cleaned.", L"Files go to the recycle area or the quarantine of System Care where that applies; see the Care report.", true, true},
        {L"detective", L"Why is my PC slow?", L"ليه الجهاز بطيء", L"Reads memory, drive space, temperature, windows that do not answer and critical services; lists Confirmed, Probable and Unverified findings.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"DetectiveText", L"Findings with their evidence, and what could not be checked.", L"", false, true},
        {L"hunter", L"Process Hunter", L"صائد العمليات", L"Pick any window to inspect the program, signature, SHA-256 and startup behind it.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"HunterPickStart", L"Opens Process Manager with evidence for the picked window.", L"", false, true},
        {L"pc_advisor", L"Performance Advisor", L"مستشار أداء الجهاز", L"Classifies the PC hardware tier, recommends visual-effect presets and reports AnkhCore self-usage.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"OmegaPcAdvisorText", L"Tier classification, recommendation and AnkhCore memory.", L"", false, true},
        {L"wh_setting", L"Change a Ptah mod setting", L"تعديل إعداد مود بتاح", L"Updates one setting of an installed Ptah mod via CLI with read-back verification and rollback.",
         {{L"mod", ActParamType::ModId, true, 1, 80}, {L"key", ActParamType::Text, true, 1, 80}, {L"value", ActParamType::Text, true, 1, 160}},
         ActPerm::Free, ActRisk::Low, ActUndo::Reversible, L"AnubisRunWhSetting", L"The setting is written, read back and verified.", L"Restores the previous setting value.", true, true},
        {L"port_hunter", L"Port & Connection Inspector", L"مفتش المنافذ والاتصالات", L"Lists processes holding TCP ports or connections (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"EnumActiveTcpPorts", L"Listening/active ports with owning PID and program name.", L"", false, true},
        {L"crash_detective", L"Crash & Event Detective", L"محلل الأعطال وسجل الأحداث", L"Reads recent Windows Application/System crash events and uptime (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"RunCrashDetectiveLive", L"Recent AppCrash/Kernel-Power findings.", L"", false, true},
        {L"wh_conflicts", L"Ptah Conflict Check", L"فحص تعارضات مودات بتاح", L"Checks enabled Ptah mods for known overlapping targets (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"DetectWindhawkConflicts", L"Potential overlaps and recommendations.", L"", false, true},
        {L"health_trends", L"Predictive Health Trends", L"تحليل الاتجاهات الصحية", L"Summarizes multi-day temperature, disk and battery health trends (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnalyzeHealthTrends", L"Multi-day trend summary.", L"", false, true},
        {L"app_setting", L"Change an AnkhCore preference", L"تعديل إعداد في عنخ كور", L"Changes a reversible AnkhCore UI preference (clock format, quiet hours, theme, tone) with inline Undo.",
         {{L"key", ActParamType::Text, true, 1, 40}, {L"value", ActParamType::Text, true, 1, 80}},
         ActPerm::Free, ActRisk::Low, ActUndo::Reversible, L"AnubisAct(AppSetting)", L"Preference updated and applied.", L"Restores the previous preference value.", true, true},
        {L"screen_read", L"What is on my screen?", L"إيه اللي على الشاشة", L"Reads the control names of the window behind AnkhCore through UI Automation. No field text, no screenshot.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"ScreenSpeechNow", L"The buttons and messages found.", L"", false, true},
        {L"memory_remember", L"Remember a note", L"افتكر ملاحظة", L"Stores one note the person dictated, on this PC only. Secrets are refused.",
         {{L"text", ActParamType::Text, true, 1, 300}}, ActPerm::Free, ActRisk::Low, ActUndo::Reversible, L"AnubisMemoryHandle (MemAdd)", L"The note appears in Settings > Anubis AI > Memory.", L"\"forget ...\" or the Forget button.", true, true},
        {L"memory_forget", L"Forget notes", L"نسيان ملاحظات", L"Deletes the notes that contain the given words (or all of them).",
         {{L"text", ActParamType::Text, false, 0, 300}}, ActPerm::Free, ActRisk::Low, ActUndo::Manual, L"AnubisMemoryHandle (MemForget)", L"The number of notes removed.", L"A deleted note is gone; the person can tell Anubis again.", true, true},
        {L"profile_apply", L"Apply a work profile", L"تطبيق Profile شغل", L"Sets the Dashboard cards and Anubis / Watch switches of the chosen profile. Shows the exact list and asks first.",
         {{L"profile", ActParamType::Text, true, 1, 32}}, ActPerm::Confirm, ActRisk::Low, ActUndo::Reversible, L"ProfileApply", L"The profile is marked active.", L"\"Undo the last profile\" puts every value back.", true, true},
        // ---- PC Operating Agent verbs (Round 6)
        {L"pc_folder_info", L"Measure folder", L"تحليل فولدر", L"Calculates total size, file count, and subfolder count of a folder (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(folder_info)", L"Verified size, file count, and folder count.", L"", false, true},
        {L"pc_find_file", L"Find files on disk", L"البحث عن ملفات", L"Searches local drives or a folder in the background for matching files (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(find_file)", L"List of matching file paths.", L"", false, true},
        {L"pc_weather", L"Check weather", L"حالة الطقس", L"Queries current weather for a city (sends city name only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(weather)", L"Temperature, humidity, and wind speed.", L"", false, false},
        {L"pc_updates", L"Check app updates", L"فحص تحديثات البرامج", L"Lists installed programs with newer versions via winget (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(updates)", L"List of upgradable programs.", L"", false, false},
        {L"pc_open_site", L"Open website or browser profile", L"فتح موقع أو بروفايل متصفح", L"Launches a URL or specific Chromium/Firefox/Opera profile.",
         {}, ActPerm::Free, ActRisk::Low, ActUndo::NotNeeded, L"AnubisPcRun(open_site)", L"Browser process launched.", L"", false, true},
        {L"pc_open_media", L"Open folder or media file", L"فتح فولدر أو تشغيل ملف", L"Resolves a folder or media file by name and opens it in its default app.",
         {}, ActPerm::Free, ActRisk::Low, ActUndo::NotNeeded, L"AnubisPcRun(open_media)", L"Target folder or file opened.", L"", false, true},
        {L"pc_zip", L"Compress files to ZIP", L"ضغط ملفات في ZIP", L"Compresses matching files into a new ZIP archive without touching originals. Asks first.",
         {}, ActPerm::Confirm, ActRisk::Low, ActUndo::Reversible, L"AnubisPcRun(zip)", L"ZIP archive exists and entry count is verified.", L"Delete the created ZIP file; originals were never modified.", true, true},
        {L"pc_usb_copy", L"Copy folder to USB drive", L"نسخ فولدر للفلاشة", L"Copies a folder tree to a chosen removable drive without overwriting existing files. Asks first.",
         {}, ActPerm::Confirm, ActRisk::Low, ActUndo::Reversible, L"AnubisPcRun(usb_copy)", L"Copied files verified on destination USB drive.", L"Remove the newly copied folder from the USB drive.", true, true},
        {L"pc_power", L"Schedule shutdown or restart", L"جدولة إيقاف أو إعادة تشغيل", L"Schedules or cancels a Windows shutdown/restart timer. Asks first and provides a Cancel button.",
         {}, ActPerm::Confirm, ActRisk::High, ActUndo::Reversible, L"AnubisPcRun(power)", L"shutdown.exe accepted schedule and Cancel button is shown.", L"Run shutdown /a or click Cancel.", true, true},
        {L"pc_kill_app", L"Close running program", L"إغلاق برنامج شغال", L"Requests polite WM_CLOSE first; forces termination only after a second explicit Yes.",
         {}, ActPerm::Confirm, ActRisk::Medium, ActUndo::Manual, L"AnubisPcRun(kill_app)", L"Target process is no longer running.", L"Relaunch the application manually.", true, true},
        {L"pc_shell", L"Run CMD or PowerShell command", L"تنفيذ أمر CMD أو PowerShell", L"Shows the exact command text (max 1200 chars) and asks for explicit confirmation before running.",
         {}, ActPerm::Confirm, ActRisk::High, ActUndo::Manual, L"AnubisPcRun(shell)", L"Captured output and exit code verified.", L"Manual rollback depending on the command.", true, true},
        {L"pc_tasks", L"Show background tasks", L"عرض المهام الجارية", L"Lists running and recent Anubis PC tasks with progress.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(tasks)", L"Task list summary.", L"", false, true},
        {L"pc_cancel_task", L"Cancel running task", L"إلغاء مهمة جارية", L"Cancels the latest running background task.",
         {}, ActPerm::Free, ActRisk::Low, ActUndo::NotNeeded, L"AnubisPcRun(cancel_task)", L"Task marked cancelled.", L"", false, true},
        {L"pc_capabilities", L"Discover PC capabilities", L"اكتشاف قدرات الجهاز", L"Reports which local tools (winget, USB, browsers) are available now.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(capabilities)", L"Capability availability list.", L"", false, true},
        {L"pc_whats_changed", L"Check hardware changes", L"معرفة التغييرات", L"Compares current drives and process count against the previous Eyes snapshot.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(whats_changed)", L"Diff summary.", L"", false, true},
        {L"pc_proc_top", L"Top CPU/RAM processes", L"أكتر برامج مستهلكة للمعالج", L"Lists top running processes by CPU time or RAM (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(proc_top)", L"Top processes table.", L"", false, true},
        {L"pc_proc_hung", L"Find not-responding apps", L"فحص البرامج المعلقة", L"Checks visible windows for hung/not-responding apps (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(proc_hung)", L"Hung windows list.", L"", false, true},
        {L"pc_restart_explorer", L"Restart Windows Explorer", L"إعادة تشغيل Explorer", L"Restarts explorer.exe and verifies its new PID. Asks first.",
         {}, ActPerm::Confirm, ActRisk::Medium, ActUndo::Manual, L"AnubisPcRun(restart_explorer)", L"New explorer.exe PID verified.", L"", true, true},
        {L"pc_startup_list", L"List startup programs", L"برامج بدء التشغيل", L"Reads Run registry startup entries (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(startup_list)", L"Startup entries list.", L"", false, true},
        {L"pc_tile_windows", L"Tile two windows side-by-side", L"تقسيم نافذتين على الشاشة", L"Places two app windows side-by-side on the primary work area.",
         {}, ActPerm::Free, ActRisk::Low, ActUndo::Reversible, L"AnubisPcRun(tile_windows)", L"Both windows tiled.", L"", true, true},
        {L"pc_move_monitor", L"Move window to second monitor", L"نقل نافذة للشاشة التانية", L"Moves an app window to another connected monitor.",
         {}, ActPerm::Free, ActRisk::Low, ActUndo::Reversible, L"AnubisPcRun(move_monitor)", L"Window moved.", L"", true, true},
        {L"pc_screenshot", L"Capture desktop screenshot", L"تصوير الشاشة", L"Captures the desktop screen to a BMP file in Pictures or Desktop.",
         {}, ActPerm::Free, ActRisk::Low, ActUndo::Reversible, L"AnubisPcRun(screenshot)", L"Screenshot file verified on disk.", L"Delete the screenshot file.", true, true},
        {L"pc_disk_health", L"Check disk bus & space", L"فحص حالة الأقراص", L"Reports drive bus types (NVMe/SATA/USB) and free space (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(disk_health)", L"Drive report.", L"", false, true},
        {L"pc_net_diag", L"Network diagnostics", L"فحص الإنترنت والشبكة", L"Reads IPv4, Gateway, and DNS config (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(net_diag)", L"Network report.", L"", false, true},
        {L"pc_sec_audit", L"Security audit", L"مراجعة أمان الجهاز", L"Checks Defender and Firewall status (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(sec_audit)", L"Security status.", L"", false, true},
        {L"pc_drivers_check", L"Check problem drivers", L"فحص مشاكل التعريفات", L"Lists Device Manager problem devices (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(drivers_check)", L"Driver status.", L"", false, true},
        {L"pc_open_context", L"Open last mentioned item", L"فتح آخر عنصر", L"Opens the last folder or file remembered in Eyes session context.",
         {}, ActPerm::Free, ActRisk::Low, ActUndo::NotNeeded, L"AnubisPcRun(open_context)", L"Item opened.", L"", false, true},
        {L"pc_browser_read", L"Read active browser page", L"قراءة صفحة المتصفح", L"Reads active browser title, URL, and visible text (skips passwords).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(browser_read)", L"Page summary shown.", L"", false, true},
        {L"pc_fan_status", L"Read fan speeds", L"قراءة سرعة المراوح", L"Reads current fan RPM and cooling mode (read-only).",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(fan_status)", L"Fan RPM and mode.", L"", false, true},
        {L"pc_fan_set", L"Adjust fan speed", L"ضبط سرعة المراوح", L"Sets manual fan speed % or returns to Auto after confirmation.",
         {}, ActPerm::Confirm, ActRisk::Medium, ActUndo::Reversible, L"AnubisPcRun(fan_set)", L"Fan mode/speed updated.", L"Set back to Auto.", true, true},
        {L"pc_disk_scan_full", L"Full disk scan (cancellable)", L"فحص كامل للهارديسك", L"Scans fixed drives in background with live status, Stop button, and stop log.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(disk_scan_full)", L"Total files, folders, and size.", L"", false, true},
        {L"pc_disk_repair", L"Safe partition repair", L"إصلاح خطأ بارتشن بأمان", L"Diagnoses with chkdsk/diskpart and repairs safely without ever formatting or deleting.",
         {}, ActPerm::Confirm, ActRisk::High, ActUndo::Manual, L"AnubisPcRun(disk_repair)", L"Safe repair verified.", L"", true, true},
        {L"pc_file_recover", L"Search deleted/backup files", L"استعادة ملفات محذوفة", L"Searches Recycle Bin, Shadow Copies, Windows.old, and Temp.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(file_recover)", L"Recoverable matches listed.", L"", false, true},
        {L"pc_unzip", L"Extract archive (with password recovery)", L"فك ضغط ملف", L"Extracts archive and guesses password hints in background if locked.",
         {}, ActPerm::Confirm, ActRisk::Low, ActUndo::Reversible, L"AnubisPcRun(unzip)", L"Archive extracted.", L"Delete extracted folder.", true, true},
        {L"pc_file_watch", L"Watch file or program drops", L"مراقبة ملف أو برنامج", L"Snapshots temp/appdata/desktop before launch so drops can be audited or cleaned.",
         {}, ActPerm::Confirm, ActRisk::Low, ActUndo::Reversible, L"AnubisPcRun(file_watch)", L"Watcher active.", L"", true, true},
        {L"pc_file_watch_report", L"Check what watched app left", L"تقرير مراقبة الملف", L"Lists newly created files/folders since watcher started.",
         {}, ActPerm::Free, ActRisk::None, ActUndo::NotNeeded, L"AnubisPcRun(file_watch_report)", L"New files diff shown.", L"", false, true},
    };
    return v;
}
enum class GuardLvl { L0 = 0, L1, L2, L3 };   // L0: read, L1: reversible, L2: close/settings, L3: destructive/admin
inline GuardLvl GuardLevelForPcVerb(const std::wstring& verb, bool destructive = false, bool elevated = false) {
    if (verb == L"folder_info" || verb == L"find_file" || verb == L"weather" || verb == L"updates"
        || verb == L"tasks" || verb == L"capabilities" || verb == L"whats_changed" || verb == L"proc_top"
        || verb == L"proc_hung" || verb == L"startup_list" || verb == L"disk_health" || verb == L"net_diag"
        || verb == L"sec_audit" || verb == L"drivers_check" || verb == L"browser_read" || verb == L"fan_status"
        || verb == L"disk_scan_full" || verb == L"file_recover" || verb == L"file_watch_report") return GuardLvl::L0;
    if (verb == L"open_site" || verb == L"open_media" || verb == L"zip" || verb == L"usb_copy"
        || verb == L"cancel_task" || verb == L"tile_windows" || verb == L"move_monitor" || verb == L"screenshot"
        || verb == L"open_context" || verb == L"unzip" || verb == L"file_watch") return GuardLvl::L1;
    if (verb == L"kill_app" || verb == L"restart_explorer" || verb == L"fan_set") return GuardLvl::L2;
    if (verb == L"power" || verb == L"shell" || verb == L"disk_repair") return (destructive || elevated || verb == L"power" || verb == L"disk_repair") ? GuardLvl::L3 : GuardLvl::L2;
    return GuardLvl::L2;
}
inline const ActionDef* ActionFind(const std::wstring& id) { for (const auto& a : ActionRegistry()) if (a.id == id) return &a; return nullptr; }

// ---------------------------------------------------------------- parameter validation
inline bool ActionModIdOk(const std::wstring& s) {   // a Windhawk mod id: letters, digits, @ . _ - only
    if (s.empty() || s.size() > 80) return false;
    for (wchar_t c : s) { const bool ok = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'@' || c == L'.' || c == L'_' || c == L'-'; if (!ok) return false; }
    return s.find(L"..") == std::wstring::npos;
}
// Empty string: valid. Otherwise why the request is refused.
inline std::wstring ActionValidate(const std::wstring& id, const std::map<std::wstring, std::wstring>& params) {
    const ActionDef* a = ActionFind(id);
    if (!a) return L"unknown action";
    for (const auto& p : a->params) {
        const auto it = params.find(p.name);
        if (it == params.end() || it->second.empty()) { if (p.required) return L"missing parameter: " + p.name; continue; }
        const std::wstring& v = it->second;
        switch (p.type) {
        case ActParamType::ModId: if (!ActionModIdOk(v)) return L"not a valid mod id: " + p.name; break;
        case ActParamType::OnOff: if (v != L"on" && v != L"off") return L"expected on or off: " + p.name; break;
        case ActParamType::Number: { for (wchar_t c : v) if (c < L'0' || c > L'9') return L"expected a number: " + p.name; const long long n = std::stoll(v.substr(0, 9)); if (n < p.minV || n > p.maxV) return L"out of range: " + p.name; break; }
        case ActParamType::Text: if (static_cast<int>(v.size()) > (p.maxV ? p.maxV : 300)) return L"too long: " + p.name; for (wchar_t c : v) if (c < 32 && c != L'\t') return L"control character in: " + p.name; break;
        }
    }
    for (const auto& kv : params) { bool known = false; for (const auto& p : a->params) known = known || p.name == kv.first; if (!known) return L"unexpected parameter: " + kv.first; }
    return {};
}
inline const wchar_t* ActRiskName(ActRisk r) { return r == ActRisk::None ? L"No change" : r == ActRisk::Low ? L"Low risk" : r == ActRisk::Medium ? L"Medium risk" : L"High risk"; }

// ---------------------------------------------------------------- what is said before a change (Egyptian Arabic)
inline std::wstring ActionExplainAr(const ActionDef& a, const std::wstring& what) {
    std::wstring t = L"هعمل: " + a.nameAr + (what.empty() ? L"" : L" (" + what + L")") + L".\n";
    t += L"النتيجة المتوقعة: " + a.expected + L"\n";
    t += a.undo == ActUndo::Reversible ? L"لو مش عاجبك تقدر ترجّعه: " + a.rollback : a.undo == ActUndo::Manual ? L"الرجوع فيه: " + a.rollback : std::wstring(L"مفيش تغيير يتطلب رجوع.");
    return t;
}

// ---------------------------------------------------------------- the operation history
struct ActRecord { uint64_t when = 0; std::wstring id, summary; bool ok = false; };   // when: seconds since 1970
constexpr size_t kActHistoryMax = 300;
inline std::wstring ActOneLine(std::wstring s, size_t max) { for (auto& c : s) if (c == L'\n' || c == L'\r' || c == L'\t') c = L' '; if (s.size() > max) s.resize(max); return s; }
inline void ActHistoryAdd(std::vector<ActRecord>& h, uint64_t when, const std::wstring& id, bool ok, const std::wstring& summary) {
    h.push_back({when, id, ActOneLine(summary, 240), ok});
    if (h.size() > kActHistoryMax) h.erase(h.begin(), h.begin() + static_cast<std::ptrdiff_t>(h.size() - kActHistoryMax));
}
inline std::wstring ActHistorySerialize(const std::vector<ActRecord>& h) {
    std::wstring s; for (const auto& r : h) s += std::to_wstring(r.when) + L"\t" + r.id + L"\t" + (r.ok ? L"1" : L"0") + L"\t" + ActOneLine(r.summary, 240) + L"\n";
    return s;
}
inline std::vector<ActRecord> ActHistoryParse(const std::wstring& s) {
    std::vector<ActRecord> v; size_t at = 0;
    while (at < s.size()) {
        size_t e = s.find(L'\n', at); if (e == std::wstring::npos) e = s.size();
        std::wstring line = s.substr(at, e - at); at = e + 1; if (!line.empty() && line.back() == L'\r') line.pop_back();
        const size_t a = line.find(L'\t'); if (a == std::wstring::npos || a == 0 || a > 12) continue;
        const size_t b = line.find(L'\t', a + 1); if (b == std::wstring::npos) continue;
        const size_t c = line.find(L'\t', b + 1); if (c == std::wstring::npos) continue;
        bool digits = true; for (size_t i = 0; i < a; ++i) digits = digits && line[i] >= L'0' && line[i] <= L'9';
        if (!digits) continue;
        ActRecord r; r.when = std::stoull(line.substr(0, a)); r.id = line.substr(a + 1, b - a - 1); r.ok = line.substr(b + 1, c - b - 1) == L"1"; r.summary = line.substr(c + 1);
        if (r.id.empty() || r.id.size() > 40) continue;
        v.push_back(r);
    }
    if (v.size() > kActHistoryMax) v.erase(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(v.size() - kActHistoryMax));
    return v;
}

}  // namespace ak
