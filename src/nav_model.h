// nav_model.h - 2.7 J1: the page ids and the navigation structure (pure data and routing; unit-tested in tests/test_base.cpp).
//
// Moved out of app.cpp unchanged in meaning so that the routes can be tested. What is NEW in 2.7:
//   * the rail has the ten sections of the 2.7 architecture: Dashboard, Monitor, Sidebar, Windows Studio, Tweaks, Optimize & Repair,
//     Apps Manager, Recovery, Activity, About (the Settings control is a separate top-bar item, J2);
//   * Sidebar is its own section (it was a child of Monitor); Windows Studio holds Appearance & Themes (with its Theme, Wallpaper, Cursor
//     and Icon manager sub-pages) and Windhawk (it was a top-level item); Apps is called Apps Manager;
//   * NO page id changed and none was removed or reordered: `nav.page` values saved by earlier versions still open the same page. Only the
//     saved "open section" (an index into the rail) needs a migration: `nav.layout` (1 = before 2.7, absent = 1; 2 = now).
// Every page still has exactly one home; a sub-page has a parent (Back goes there) and has no rail entry of its own.
#pragma once
#include <vector>
#include "ui_glyphs.h"

namespace ak {

enum Page { PDashboard, PMonitor, PFan, PAppearance, PWindhawk, PTweaks, POptimize, PApps, PRecovery, PActivity, PAbout, PStartup, PDesktop,
            PSbLayout, PSbAppearance, PSbWidgets, PSbBehavior, PSbProfiles, PMiniSet, PMonPrefs,   // sub-pages of Sidebar & Mini Monitor (no rail entry of their own)
            PAppMaterial, PAppTheme, PAppWallpaper, PAppCursor, PAppIcons,                         // sub-pages of Appearance & Themes (M-NAV3)
            PAppsInstalled, PAppsBuiltin, PAppsUninstall,                                          // sub-pages of Apps (M-NAV3)
            PBackup, PRecHistory,                                                                  // sub-pages of Recovery (M-BAK5)
            PDrivers, PStorage,                                                                    // sub-pages of Optimize & Repair (M-SYS1)
            PHardware, PNetwork, PErrLog,                                                          // rail pages of Monitor (Hardware Information, Network Monitor) and Activity (Error Logs); appended so saved nav.page values stay valid
            PSettings, PAppsUpdates, PSystemCare, PProcMgr, PPowerToys, PSoftBackup, PSoftRestore,                                                                          // 2.7 J2: AnkhCore's own settings, opened from the top-bar control (no rail entry); appended so saved nav.page values stay valid
            PUtilities, PUArchitect, PURenamer, PUDuplicates, PUCompare, PUSpace, PUUnlocker, PUAccess, PUImages, PUMetadata, PUArchives,   // 3.1: the utilities hub and its ten tools (appended)
            PUCleaner, PUAutoCare, PURegCare, PUDeepScan, PURepair, PUReport,                      // 3.1: System Care tools, sub-pages of Optimize & Repair (appended)
            PQuickOrbit,                                                                           // 3.2: Quick Orbit radial command center (appended)
            PClipboard, PContextProfiles, PStorageRadar, PWorkspaces, PWatchdog,                  // 3.3 (appended)
            PAnubis,                                                                              // 3.8: the Anubis conversation (appended)
            PAppBrowsers,                                                                         // 4.1.0.5: Apps & browsers (browser toolkit), a sub-page of Appearance (appended)
            PageCount };

struct NavSection { const wchar_t* name; const wchar_t* icon; std::vector<int> pages; };

constexpr int kNavLayoutVersion = 2;   // 1 = the rail of 2.5/2.6; 2 = the 2.7 rail

inline const std::vector<NavSection> kNav = {
    {L"Dashboard", glyph::DashboardHome, {PDashboard}},
    {L"Monitor", glyph::SystemMonitor, {PMonitor, PHardware, PNetwork, PFan, PStartup}},
    {L"Sidebar", glyph::DesktopSidebar, {PDesktop}},
    {L"Windows Studio", glyph::WindowsStudio, {PAppearance, PWindhawk, PPowerToys, PQuickOrbit, PClipboard, PWorkspaces, PContextProfiles}},
    {L"Tweaks", glyph::SystemTweaks, {PTweaks}},
    {L"Optimize & Repair", glyph::OptimizeRepair, {POptimize, PUtilities, PStorageRadar}},
    {L"Apps Manager", glyph::Applications, {PApps}},
    {L"Recovery", glyph::Recovery, {PRecovery}},
    {L"Activity", glyph::ActivityLog, {PActivity, PErrLog, PWatchdog}},
    {L"About", glyph::AboutInfo, {PAbout}},
    {L"Anubis AI", glyph::AnubisAssistant, {PAnubis}},   // appended last: saved circle orders refer to sections by position
};

inline int NavParent(int page) {
    if (page >= PSbLayout && page <= PMonPrefs) return PDesktop;
    if (page == PAppMaterial) return PSettings;   // 2.7 J2: "AnkhCore Appearance" is the application's own look: a Settings page, not Windows customization
    if ((page >= PAppTheme && page <= PAppIcons) || page == PAppBrowsers) return PAppearance;
    if ((page >= PAppsInstalled && page <= PAppsUninstall) || page == PAppsUpdates) return PApps;   // 2.7: App Updates is an Apps Manager page (appended id)
    if ((page >= PBackup && page <= PRecHistory) || page == PSoftBackup || page == PSoftRestore) return PRecovery;   // 3.0.2: Software Backup is its own sub-page of Recovery (appended id)
    if ((page >= PDrivers && page <= PStorage) || page == PSystemCare || page == PProcMgr) return POptimize;   // 2.8: System Care is an Optimize & Repair page (appended id)
    if (page >= PUArchitect && page <= PUArchives) return PUtilities;
    if (page >= PUCleaner && page <= PUReport) return POptimize;
    return -1;   // the page a sub-page goes Back to; -1 for a rail page
}
// A page that has no rail entry and no parent in the rail: it is opened from the top bar (2.7: Settings). Its sub-pages have it as parent.
inline bool NavIsTopBarPage(int page) { return page == PSettings; }
inline int NavSectionOf(int page) {
    if (NavParent(page) >= 0) page = NavParent(page);
    for (size_t s = 0; s < kNav.size(); ++s) for (int p : kNav[s].pages) if (p == page) return static_cast<int>(s);
    return 0;
}
inline std::vector<int> NavOrder() { std::vector<int> v; for (const auto& s : kNav) for (int p : s.pages) v.push_back(p); return v; }

// AnkhCore preferences and related tools, grouped by what the user wants to change.
enum class SettingsTopic { Essentials, Monitoring, Anubis, Updates, Privacy, Support, Favorites };
struct SettingsCategory { SettingsTopic id; const wchar_t* title; const wchar_t* about; };
inline constexpr SettingsCategory kSettingsCategories[] = {
    {SettingsTopic::Essentials, L"Essentials", L"Change how AnkhCore looks, starts and opens your shortcuts."},
    {SettingsTopic::Monitoring, L"Monitoring", L"Configure desktop monitors, sampling and system alerts."},
    {SettingsTopic::Anubis, L"Anubis AI", L"Manage answers, voice, alerts and what Anubis remembers."},
    {SettingsTopic::Updates, L"Updates", L"Check for updates to AnkhCore and your installed apps."},
    {SettingsTopic::Privacy, L"Privacy", L"See how AnkhCore handles local data and online features."},
    {SettingsTopic::Support, L"Support", L"Find logs, configuration files and recovery tools."},
    {SettingsTopic::Favorites, L"Favorites", L"Your pinned tools and settings in one place."},
};
struct SettingsLink { SettingsTopic category; const wchar_t* title; const wchar_t* desc; int page; };
inline constexpr SettingsLink kSettingsLinks[] = {
    {SettingsTopic::Essentials, L"AnkhCore appearance", L"Window material, tint, blur, glow, motion and widget glass.", PAppMaterial},
    {SettingsTopic::Essentials, L"Startup and background", L"Start with Windows, start in the tray and manage background monitoring.", PStartup},
    {SettingsTopic::Essentials, L"Quick Orbit", L"Set the launcher trigger, wheel layout, profiles and capture tools.", PQuickOrbit},
    {SettingsTopic::Monitoring, L"Sampling and alerts", L"Set the sampling interval, history size and notification thresholds.", PMonPrefs},
    {SettingsTopic::Monitoring, L"Desktop monitors", L"Configure the desktop sidebar and the mini monitor.", PDesktop},
    {SettingsTopic::Updates, L"AnkhCore updates", L"See the installed version and check for a new release.", PAbout},
    {SettingsTopic::Updates, L"Installed app updates", L"Check for updates to applications installed on this PC.", PAppsUpdates},
    {SettingsTopic::Support, L"Activity and support bundle", L"Export the activity log or a support bundle for troubleshooting.", PActivity},
    {SettingsTopic::Support, L"Error log", L"Review warnings and errors AnkhCore recorded.", PErrLog},
    {SettingsTopic::Support, L"Backup and recovery", L"Manage backups, recovery points and pre-change backups.", PBackup},
};

// A saved page id is valid when it names a page; anything else falls back to the Dashboard (never a crash, never a stale index).
inline int NavPageOrDashboard(int saved) { return saved >= 0 && saved < PageCount ? saved : static_cast<int>(PDashboard); }

// The saved "open section" is an index into kNav. Layout 1 (2.5/2.6) had: 0 Dashboard, 1 Monitor, 2 Appearance, 3 Windhawk, 4 Tweaks, 5 Optimize,
// 6 Apps, 7 Recovery, 8 Activity, 9 About. Appearance (2) and Windhawk (3) are now both in Windows Studio (3); the others kept their index. The result
// is -1 (nothing open) for anything that is not a valid index of the layout it came from, or a section with one page.
inline int NavMigrateOpen(int savedOpen, int savedLayout) {
    if (savedOpen < 0) return -1;
    int idx = savedOpen;
    if (savedLayout < 2) {
        if (savedOpen > 9) return -1;
        idx = savedOpen == 2 || savedOpen == 3 ? 3 : savedOpen;
    }
    if (idx < 0 || idx >= static_cast<int>(kNav.size())) return -1;
    return kNav[static_cast<size_t>(idx)].pages.size() > 1 ? idx : -1;
}

}  // namespace ak
