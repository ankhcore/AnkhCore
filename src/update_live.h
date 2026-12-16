// update_live.h - 4.0.1.2: the application side of an update. One press: the download (continued if it was cut), the owner's
// signature, a wait while a full-screen program or a screen recording is in front, then Setup does the rest by itself.
// After the update Anubis says what is new and checks that the mods are in place. Also the ShareX notice.
// Included from app.cpp just before AppUpdateCheck's users.
#pragma once
#define ANKH_INTRO_ART_ONLY
#include "setup_intro.h"
#include "update_anim.h"
#include <shellapi.h>

constexpr UINT_PTR kUpdAnimTimer = 0x5541, kStartedTimer = 0x5542, kShareXTimer = 0x5543;
std::atomic<bool> g_updWaiting{false}, g_updNow{false};
std::wstring g_startedMark;   // --after-update <file>: written once the program has run for a few seconds

// Not the moment to close AnkhCore and show a window: a full-screen game or presentation, or a ShareX recording.
inline std::wstring UpdateHoldReason() {
    QUERY_USER_NOTIFICATION_STATE s{};
    if (SUCCEEDED(SHQueryUserNotificationState(&s)) && ((s == QUNS_BUSY && BusyIsRealFullScreen()) || s == QUNS_RUNNING_D3D_FULL_SCREEN || s == QUNS_PRESENTATION_MODE)) return L"a full-screen program is in front";
    if (ProcessRunning(L"ShareX.exe") && ProcessRunning(L"ffmpeg.exe")) return L"ShareX is recording the screen";
    return {};
}

void AppUpdateInstall() {
    const auto result = g_auResult.load();
    if (!result || result->status != AuStatus::Available) return;
    const AuRelease rel = result->rel;
    const bool started = RunOp(L"Update to AnkhCore " + Utf8ToW(rel.tag), [rel] {
        g_updNow = false;
        g_updWaiting = false;
        wchar_t tmp[MAX_PATH]{};
        const DWORD length = GetTempPathW(MAX_PATH, tmp);
        if (!length || length >= MAX_PATH) { SetUpdateMessage(L"Windows could not locate the temporary folder for this update."); return false; }
        const std::wstring dir = std::wstring(tmp) + L"AnkhCoreUpdate\\" + Utf8ToW(rel.tag);
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        if (ec) { SetUpdateMessage(L"Could not prepare the update folder: " + dir); return false; }
        SetUpdateMessage({});
        {   // checked before the first byte is written; a download already partly there only makes this stricter
            const ak::UpdatePlan plan = UpdatePlanFor(rel);
            if (plan.tempKnown && plan.tempFree < ak::DownloadNeeds(plan)) {
                SetUpdateMessage((ak::arabicUi ? L"المساحة لا تكفي للتنزيل: مطلوب حوالي " : L"Not enough space to download the update: about ") + FormatBytes(ak::DownloadNeeds(plan)) +
                                 (ak::arabicUi ? L" والمتاح " : L" are needed and ") + FormatBytes(plan.tempFree) +
                                 (ak::arabicUi ? L". لم يتغير شيء. فرّغ مساحة واضغط Update now تاني." : L" are free. Nothing was changed. Free some space and press Update now again."));
                return false;
            }
        }
        ULONGLONG last = 0, from = GetTickCount64(); uint64_t first = UINT64_MAX; std::wstring why;
        const bool got = AuDownloadUpdate(AuLiveBackend(), rel, dir, kAuPublicKey, [&](uint64_t done, uint64_t total) {
            const ULONGLONG now = GetTickCount64();
            if (first == UINT64_MAX || done < first) { first = done; from = now; }
            if (now - last < 300 && done < total) return;
            last = now;
            g_progress = total ? static_cast<int>(done * 100 / total) : -1;
            const double secs = (now - from) / 1000.0;
            SetOpLine(L"Downloading " + FormatBytes(done) + L" of " + FormatBytes(total) + (secs > 1.0 && done > first ? L"  \x00B7  " + FormatBytes(static_cast<uint64_t>((done - first) / secs)) + L"/s" : std::wstring()));
            PostMessageW(g_wnd, WM_LOGLINE, 0, 0);
        }, why);
        if (!got) { LogE(L"AnkhCore update: " + why); SetUpdateMessage(why); return false; }
        LogOk(L"AnkhCore update: " + Utf8ToW(rel.tag) + L" downloaded; SHA-256 and AnkhCore's signature match.");
        for (std::wstring hold; !g_updNow && !(hold = UpdateHoldReason()).empty();) {
            g_updWaiting = true;
            SetOpLine(L"Ready. Waiting because " + hold + L". It installs by itself afterwards.");
            PostMessageW(g_wnd, WM_LOGLINE, 0, 0);
            Sleep(3000);
        }
        g_updWaiting = false;
        SetOpLine(L"Starting the update...");
        const std::wstring exe = dir + L"\\AnkhCore_Installer.exe";
        // "ينزل ويتثبت ويفتح لوحده" (AfterUpdateNotice's own promise): no wizard here, the SHA-256 and the owner's
        // signature already verified this file in AuDownloadUpdate — --silent only skips showing it, it never skips a check.
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", exe.c_str(), L"--update", dir.c_str(), SW_SHOWNORMAL)) <= 32) { SetUpdateMessage(L"The update could not be started. Press Update now to try again."); return false; }
        SetUpdateMessage(L"Updating. AnkhCore closes and opens again by itself.");
        return true;
    }, false, false, true);
    if (started) SetTimer(g_wnd, kUpdAnimTimer, 31, nullptr);
}

// The update page while it works: the first logo, the update sign, Anubis.
void DrawUpdateAnim(Ctx& c) {
    if (g_anim.level == MotionOff || !c.dc.d2d()) return;
    static UpdateAnim anim; static int side = 0; static bool ok = false; static std::vector<uint32_t> frame; static ULONGLONG start = 0, seen = 0;
    const int want = c.S(260);
    if (side != want) { side = want; ok = anim.Load(side, side, side / 540.f); }
    const ULONGLONG now = GetTickCount64();
    if (now - seen > 1000) start = now;
    seen = now;
    if (!ok) return;
    anim.Frame(frame, (now - start) / 1000.f);
    DrawPixels(c.dc, &frame, nullptr, frame.data(), side, side, c.x + (c.w - side) / 2, c.y, true);
    c.y += side + c.S(8);
}

// ---- after an update
inline std::wstring MissingMods(size_t& checked) {
    checked = 0;
    std::vector<uint8_t> b;
    if (!ReadAll(DataDir() + L"\\windhawk-bundle-mods.txt", b)) return {};
    wchar_t pd[MAX_PATH]{}; GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH);
    std::wstring missing; std::string id;
    for (size_t i = 0; i <= b.size(); ++i) {
        if (i < b.size() && b[i] != '\n') { if (b[i] != '\r') id.push_back(static_cast<char>(b[i])); continue; }
        if (id.empty()) continue;
        ++checked;
        const std::wstring wid = Utf8ToW(id); id.clear();
        const std::wstring lib = RegStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk\\Engine\\Mods\\" + wid, L"LibraryFileName");
        const std::wstring base = std::wstring(pd) + L"\\Windhawk\\Engine\\Mods\\";
        if (lib.empty() || (!FileExists(base + L"64\\" + lib) && !FileExists(base + L"32\\" + lib))) missing += (missing.empty() ? L"" : L"، ") + wid;
    }
    return missing;
}
void AfterUpdateNotice() {
    if (kTestBuild || g_selftest) return;
    const std::wstring last = Cfg().Str(L"app.lastVersion", L"");
    if (last == kVersion) return;
    const bool updated = !last.empty() || Cfg().Bool(L"anubis.introAsked", false);   // a first installation has nothing to compare with
    Cfg().SetStr(L"app.lastVersion", kVersion); Cfg().Save();
    if (!updated) return;
    AnubisEnsureGreeting();
    AnubisNote(L"التحديث اشتغل. إنت دلوقتي على عنخ كور " + std::wstring(kVersion) + L" ✅");
    size_t checked = 0;
    const std::wstring missing = MissingMods(checked);
    if (!checked) { LogW(L"Post-update check: component inventory is absent, unreadable or empty."); return; }
    if (!missing.empty()) AnubisNote(L"فحصت المودات بعد التحديث ⚠️ الملفات دي ناقصة: " + AnubisLtr(missing) + L"\nشغّل الباكدج الكامل مرة، أو افتح صفحة Magic Mods.");
    else if (!ProcessRunning(L"windhawk.exe") && FileExists(DataDir() + L"\\windhawk-bundle-mods.txt")) AnubisNote(L"فحصت المودات بعد التحديث ⚠️ ملفاتها موجودة بس Ptah مش شغال.");
    else AnubisNote(L"فحصت المودات بعد التحديث: ملفاتها كلها في مكانها ✅");
}
// ShareX can switch the window animations off (seen on the owner's PC on 2026-12-03). Said once per run, never acted on.
void ShareXTick() {
    static bool said = false;
    if (said || kTestBuild || Cfg().Bool(L"anubis.shareXMute", false) || !ProcessRunning(L"ShareX.exe")) return;
    DWORD disabled = 1, size = sizeof(disabled);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk\\Engine\\Mods\\local@anubis-windows-animations", L"Disabled", RRF_RT_REG_DWORD | RRF_SUBKEY_WOW6464KEY, nullptr, &disabled, &size) != ERROR_SUCCESS || disabled) return;
    said = true;
    AnubisNote(L"خد بالك: برنامج ShareX شغال، وهو ممكن يوقف أنيميشن النوافذ. لو المؤثرات اختفت، اقفل ShareX من جنب الساعة وجرّب تاني.");
    g_anubisQuick.clear();
    g_anubisQuick.push_back({L"ماتنبهنيش تاني", [] { Cfg().SetBool(L"anubis.shareXMute", true); Cfg().Save(); AnubisSay(L"ماشي، مش هفكرك تاني."); }});
    AddToast(L"ShareX is running: it can switch the window animations off.", col::warn, 0);
}
