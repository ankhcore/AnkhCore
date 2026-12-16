// AnkhCore Quick Orbit — data model, built-in action catalog, default profiles, and shortcut formatting.
// Pure header (unit-tested in tests/test_base.cpp).
#pragma once
#include "base.h"
#include "nav_model.h"
#include <vector>
#include <string>
#include <algorithm>

namespace ak {

enum class OrbitTriggerKind { None = 0, Keyboard = 1, Mouse = 2 };
enum class OrbitActivationMode { PressOnce = 0, PressAndHold = 1, Toggle = 2 };

struct OrbitShortcut {
    OrbitTriggerKind kind = OrbitTriggerKind::Mouse;
    UINT vk = VK_XBUTTON1;   // Virtual key (VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2, or keyboard VK)
    UINT mods = 0;           // MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_WIN

    bool Valid() const { return kind != OrbitTriggerKind::None && vk != 0; }
    bool operator==(const OrbitShortcut& o) const { return kind == o.kind && vk == o.vk && mods == o.mods; }
    bool operator!=(const OrbitShortcut& o) const { return !(*this == o); }
};

inline std::wstring OrbitVkName(UINT vk) {
    switch (vk) {
        case 0: return L"None";
        case VK_LBUTTON: return L"Mouse Left";
        case VK_RBUTTON: return L"Mouse Right";
        case VK_MBUTTON: return L"Middle Mouse";
        case VK_XBUTTON1: return L"Mouse 4 (Back)";
        case VK_XBUTTON2: return L"Mouse 5 (Forward)";
        case VK_SPACE: return L"Space";
        case VK_RETURN: return L"Enter";
        case VK_ESCAPE: return L"Esc";
        case VK_TAB: return L"Tab";
        case VK_BACK: return L"Backspace";
        case VK_DELETE: return L"Delete";
        case VK_INSERT: return L"Insert";
        case VK_HOME: return L"Home";
        case VK_END: return L"End";
        case VK_PRIOR: return L"PageUp";
        case VK_NEXT: return L"PageDown";
        case VK_UP: return L"Up";
        case VK_DOWN: return L"Down";
        case VK_LEFT: return L"Left";
        case VK_RIGHT: return L"Right";
        case VK_OEM_3: return L"`";
        default: break;
    }
    if (vk >= '0' && vk <= '9') return std::wstring(1, static_cast<wchar_t>(vk));
    if (vk >= 'A' && vk <= 'Z') return std::wstring(1, static_cast<wchar_t>(vk));
    if (vk >= VK_F1 && vk <= VK_F24) return L"F" + std::to_wstring(vk - VK_F1 + 1);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return L"Num" + std::to_wstring(vk - VK_NUMPAD0);
    wchar_t buf[64]{};
    const UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (scan && GetKeyNameTextW(static_cast<LONG>(scan << 16), buf, 64) > 0) return buf;
    return L"Key(" + std::to_wstring(vk) + L")";
}

inline std::wstring OrbitFormatShortcut(const OrbitShortcut& s) {
    if (!s.Valid()) return L"Disabled";
    std::wstring out;
    if (s.mods & MOD_CONTROL) out += L"Ctrl + ";
    if (s.mods & MOD_ALT) out += L"Alt + ";
    if (s.mods & MOD_SHIFT) out += L"Shift + ";
    if (s.mods & MOD_WIN) out += L"Win + ";
    out += OrbitVkName(s.vk);
    return out;
}

enum class OrbitActionKind {
    Submenu = 0,
    ScreenshotFull,
    ScreenshotWindow,
    ScreenshotRegion,
    ScreenshotRegionCopy,
    ClipboardCopy,
    ClipboardPaste,
    ClipboardCut,
    ClipboardUndo,
    ClipboardRedo,
    ClipboardSelectAll,
    ClipboardFind,
    ClipboardClear,
    ClipboardHistory,
    WinShowDesktop,
    WinMinimize,
    WinMaximize,
    WinClose,
    WinSwitchApps,
    WinTaskMgr,
    WinExplorer,
    WinLock,
    WinSettings,
    WinEmoji,
    WinCalc,
    WinNotepad,
    WinSnipping,
    AnkhPage,
    LaunchApp,
    LaunchUrl,
    SendShortcut,
    QuickBar,          // 3.3: appended (saved files keep their numbers)
    ClipboardPause,
    ContextCycle,
    ProcessHunter      // 4.0: pick any window to inspect the program behind it
};

struct OrbitAction {
    std::wstring id;
    std::wstring name;
    std::wstring desc;
    std::wstring category;
    std::wstring icon = L"\xE734";
    OrbitActionKind kind = OrbitActionKind::WinExplorer;
    std::wstring target;   // exe path, URL, or submenu id
    std::wstring args;
    UINT vk = 0;
    UINT mods = 0;
    int pageId = 0;
    bool builtIn = true;
};

struct OrbitMenu {
    std::wstring id;
    std::wstring name;
    std::vector<std::wstring> actionIds;
};

struct OrbitProfile {
    std::wstring id;
    std::wstring name;
    std::wstring rootMenuId = L"main";
    std::vector<OrbitMenu> menus;
};

struct OrbitAppearance {
    int menuRadius = 156;     // 50..260 (3.9.0: down to 50 so the items can sit close to each other; the buttons keep their own size)
    int buttonSize = 54;      // 38..84
    int ringGap = 12;         // 0..40
    int bgOpacity = 90;       // 40..100
    int goldIntensity = 85;   // 0..100
    int iconSize = 20;        // 14..32
    int animSpeed = 100;      // 50..200 (%)
    bool showLabels = true;
    bool subtleRotation = true;
};

struct OrbitConfig {
    bool enabled = false;   // opt-in: while this is on, the trigger button is taken from every program
    OrbitShortcut trigger{OrbitTriggerKind::Mouse, VK_MBUTTON, 0};   // 4.1.0.7 (owner): the middle button, always
    std::vector<OrbitShortcut> moreTriggers;                          // 4.1.0.7 (owner): more shortcuts that open it too
    std::vector<OrbitShortcut> AllTriggers() const {
        std::vector<OrbitShortcut> v;
        if (trigger.Valid()) v.push_back(trigger);
        for (const auto& t : moreTriggers) if (t.Valid() && std::find(v.begin(), v.end(), t) == v.end()) v.push_back(t);
        return v;
    }
    OrbitActivationMode activationMode = OrbitActivationMode::PressOnce;
    std::wstring activeProfileId = L"productivity";
    bool clampToScreen = true;
    int centerDeadzone = 26;
    OrbitAppearance appearance;
    std::vector<OrbitAction> actions;
    std::vector<OrbitProfile> profiles;

    const OrbitAction* FindAction(const std::wstring& id) const {
        for (const auto& a : actions) if (a.id == id) return &a;
        return nullptr;
    }
    OrbitAction* FindActionMut(const std::wstring& id) {
        for (auto& a : actions) if (a.id == id) return &a;
        return nullptr;
    }
    const OrbitProfile* ActiveProfile() const {
        for (const auto& p : profiles) if (p.id == activeProfileId) return &p;
        return profiles.empty() ? nullptr : &profiles.front();
    }
    OrbitProfile* ActiveProfileMut() {
        for (auto& p : profiles) if (p.id == activeProfileId) return &p;
        return profiles.empty() ? nullptr : &profiles.front();
    }
    const OrbitMenu* FindMenu(const OrbitProfile& p, const std::wstring& menuId) const {
        for (const auto& m : p.menus) if (m.id == menuId) return &m;
        return p.menus.empty() ? nullptr : &p.menus.front();
    }
};

inline std::vector<OrbitAction> OrbitDefaultActions() {
    return {
        // Screenshot & Capture
        {L"cap.region_copy", L"Snip to Clipboard", L"Select any part of the screen and copy it directly to clipboard.", L"Capture", L"\xF407", OrbitActionKind::ScreenshotRegionCopy},
        {L"cap.region", L"Save Region PNG", L"Select a screen region, copy to clipboard, and save PNG.", L"Capture", L"\xE74E", OrbitActionKind::ScreenshotRegion},
        {L"cap.full", L"Full Screen", L"Capture the entire screen to clipboard and file.", L"Capture", L"\xE7B8", OrbitActionKind::ScreenshotFull},
        {L"cap.window", L"Active Window", L"Capture the currently focused window.", L"Capture", L"\xE737", OrbitActionKind::ScreenshotWindow},
        {L"cap.snip", L"Snipping Tool", L"Open Windows Snipping Tool.", L"Capture", L"\xE740", OrbitActionKind::WinSnipping},
        // Clipboard & Editing
        {L"clip.copy", L"Copy", L"Send Ctrl+C to the active application.", L"Editing", L"\xE8C8", OrbitActionKind::ClipboardCopy},
        {L"clip.paste", L"Paste", L"Send Ctrl+V to the active application.", L"Editing", L"\xE77F", OrbitActionKind::ClipboardPaste},
        {L"clip.cut", L"Cut", L"Send Ctrl+X to the active application.", L"Editing", L"\xE8C6", OrbitActionKind::ClipboardCut},
        {L"clip.undo", L"Undo", L"Send Ctrl+Z to the active application.", L"Editing", L"\xE7A7", OrbitActionKind::ClipboardUndo},
        {L"clip.redo", L"Redo", L"Send Ctrl+Y to the active application.", L"Editing", L"\xE7A6", OrbitActionKind::ClipboardRedo},
        {L"clip.all", L"Select All", L"Send Ctrl+A to the active application.", L"Editing", L"\xE8B3", OrbitActionKind::ClipboardSelectAll},
        {L"clip.find", L"Find", L"Send Ctrl+F to the active application.", L"Editing", L"\xE721", OrbitActionKind::ClipboardFind},
        {L"clip.clear", L"Clear Clipboard", L"Empty the Windows clipboard.", L"Clipboard", L"\xE74D", OrbitActionKind::ClipboardClear},
        {L"clip.history", L"Recent Clips", L"View recent in-memory clipboard items.", L"Clipboard", L"\xE81C", OrbitActionKind::ClipboardHistory},
        // Windows & Desktop
        {L"win.desktop", L"Show Desktop", L"Toggle desktop view (Win+D).", L"Windows", L"\xE7F4", OrbitActionKind::WinShowDesktop},
        {L"win.min", L"Minimize", L"Minimize the active window.", L"Windows", L"\xE921", OrbitActionKind::WinMinimize},
        {L"win.max", L"Maximize", L"Maximize or restore the active window.", L"Windows", L"\xE922", OrbitActionKind::WinMaximize},
        {L"win.close", L"Close Window", L"Close the active window.", L"Windows", L"\xE8BB", OrbitActionKind::WinClose},
        {L"win.switch", L"Switch Apps", L"Open Task View (Win+Tab).", L"Windows", L"\xE7C4", OrbitActionKind::WinSwitchApps},
        {L"win.taskmgr", L"Task Manager", L"Launch Windows Task Manager.", L"Windows", L"\xE9D2", OrbitActionKind::WinTaskMgr},
        {L"win.explorer", L"File Explorer", L"Open File Explorer.", L"Windows", L"\xE8B7", OrbitActionKind::WinExplorer},
        {L"win.lock", L"Lock PC", L"Lock the workstation.", L"Windows", L"\xE72E", OrbitActionKind::WinLock},
        {L"win.settings", L"Win Settings", L"Open Windows Settings.", L"Windows", L"\xE713", OrbitActionKind::WinSettings},
        // Productivity
        {L"prod.emoji", L"Emoji Panel", L"Open the Windows Emoji picker (Win+.).", L"Productivity", L"\xE76E", OrbitActionKind::WinEmoji},
        {L"prod.calc", L"Calculator", L"Open Windows Calculator.", L"Productivity", L"\xE8EF", OrbitActionKind::WinCalc},
        {L"prod.notepad", L"Notepad", L"Open Windows Notepad.", L"Productivity", L"\xE70B", OrbitActionKind::WinNotepad},
        // AnkhCore Integration (real pages)
        {L"ankh.dash", L"AnkhCore Home", L"Open AnkhCore Dashboard.", L"AnkhCore", L"\xE80F", OrbitActionKind::AnkhPage, L"", L"", 0, 0, PDashboard},
        {L"ankh.mon", L"System Monitor", L"Open AnkhCore System Monitor.", L"AnkhCore", L"\xE9D2", OrbitActionKind::AnkhPage, L"", L"", 0, 0, PMonitor},
        {L"ankh.care", L"System Care", L"Open AnkhCore System Care.", L"AnkhCore", L"\xE73E", OrbitActionKind::AnkhPage, L"", L"", 0, 0, PSystemCare},
        {L"ankh.orbit", L"Orbit Settings", L"Customize Quick Orbit.", L"AnkhCore", L"\xE713", OrbitActionKind::AnkhPage, L"", L"", 0, 0, PQuickOrbit},
        {L"ankh.quickbar", L"Quick Bar", L"Search the clipboard history and AnkhCore commands.", L"AnkhCore", L"\xE721", OrbitActionKind::QuickBar},
        {L"ankh.clipboard", L"Clipboard History", L"Open the saved clipboard history.", L"AnkhCore", L"\xE77F", OrbitActionKind::AnkhPage, L"", L"", 0, 0, PClipboard},
        {L"ankh.clippause", L"Pause Recording", L"Pause or resume the clipboard history.", L"AnkhCore", L"\xE72E", OrbitActionKind::ClipboardPause},
        {L"ankh.context", L"Next Profile", L"Switch to the next context profile.", L"AnkhCore", L"\xE7F4", OrbitActionKind::ContextCycle},
        {L"ankh.workspaces", L"Workspaces", L"Open saved workspaces.", L"AnkhCore", L"\xE737", OrbitActionKind::AnkhPage, L"", L"", 0, 0, PWorkspaces},
        {L"ankh.radar", L"Storage Radar", L"See which folders grew.", L"AnkhCore", L"\xEDA2", OrbitActionKind::AnkhPage, L"", L"", 0, 0, PStorageRadar},
        {L"ankh.hunter", L"Process Hunter", L"Pick any window to inspect the program behind it.", L"AnkhCore", L"\xE721", OrbitActionKind::ProcessHunter},
        // Submenus
        {L"sub.capture", L"Capture Tools", L"Open screenshot & capture submenu.", L"Submenu", L"\xF407", OrbitActionKind::Submenu, L"sub_capture"},
        {L"sub.edit", L"Edit & Clip", L"Open editing & clipboard submenu.", L"Submenu", L"\xE8C8", OrbitActionKind::Submenu, L"sub_edit"},
        {L"sub.ankh", L"AnkhCore", L"Open AnkhCore quick pages.", L"Submenu", L"\xE80F", OrbitActionKind::Submenu, L"sub_ankh"},
    };
}

inline std::vector<OrbitProfile> OrbitDefaultProfiles() {
    OrbitProfile prod{
        L"productivity", L"Productivity", L"main",
        {
            {L"main", L"Main Ring", {L"cap.region_copy", L"clip.copy", L"clip.paste", L"win.explorer", L"sub.edit", L"sub.capture", L"win.desktop", L"sub.ankh"}},
            {L"sub_capture", L"Capture Tools", {L"cap.region_copy", L"cap.region", L"cap.full", L"cap.window", L"cap.snip"}},
            {L"sub_edit", L"Edit & Clipboard", {L"clip.copy", L"clip.paste", L"clip.cut", L"clip.undo", L"clip.all", L"clip.find", L"clip.clear", L"clip.history"}},
            {L"sub_ankh", L"AnkhCore", {L"ankh.quickbar", L"ankh.hunter", L"ankh.clipboard", L"ankh.dash", L"ankh.mon", L"ankh.care", L"ankh.context", L"ankh.orbit"}},
        }
    };
    OrbitProfile cap{
        L"capture", L"Screenshot & Capture", L"main",
        {
            {L"main", L"Capture Ring", {L"cap.region_copy", L"cap.region", L"cap.full", L"cap.window", L"cap.snip", L"clip.paste"}},
        }
    };
    OrbitProfile sys{
        L"system", L"System Tools", L"main",
        {
            {L"main", L"System Ring", {L"ankh.hunter", L"win.taskmgr", L"win.explorer", L"win.settings", L"win.desktop", L"ankh.mon", L"ankh.care", L"ankh.dash"}},
        }
    };
    OrbitProfile creator{
        L"creator", L"Content Creation", L"main",
        {
            {L"main", L"Creator Ring", {L"cap.region", L"cap.window", L"prod.emoji", L"clip.copy", L"clip.paste", L"clip.undo", L"prod.calc", L"prod.notepad"}},
        }
    };
    return {prod, cap, sys, creator};
}

inline OrbitConfig OrbitDefaultConfig() {
    OrbitConfig cfg;
    cfg.actions = OrbitDefaultActions();
    cfg.profiles = OrbitDefaultProfiles();
    return cfg;
}

// A trigger is swallowed system-wide, so one that people need for ordinary work is refused (not merely warned about). "" = allowed.
inline std::wstring OrbitRefuseReason(const OrbitShortcut& s) {
    if (!s.Valid()) return {};
    const bool strong = (s.mods & (MOD_CONTROL | MOD_ALT | MOD_WIN)) != 0;   // Shift alone still types and selects
    if (s.kind == OrbitTriggerKind::Mouse) {
        if ((s.vk == VK_LBUTTON || s.vk == VK_RBUTTON) && !strong) return L"Left and right click need Ctrl, Alt or Win: alone they would stop clicking everywhere.";
        return {};
    }
    const bool spare = (s.vk >= VK_F13 && s.vk <= VK_F24) || s.vk == VK_PAUSE || s.vk == VK_SCROLL;
    if (!strong && !spare) return L"A keyboard shortcut needs Ctrl, Alt or Win (only F13-F24, Pause and Scroll Lock work alone): this key would stop working everywhere.";
    if (s.mods == MOD_CONTROL && (s.vk == 'A' || s.vk == 'C' || s.vk == 'F' || s.vk == 'K' || s.vk == 'N' || s.vk == 'O' || s.vk == 'P' || s.vk == 'S' || s.vk == 'T' || s.vk == 'V' || s.vk == 'W' || s.vk == 'X' || s.vk == 'Y' || s.vk == 'Z'))
        return L"Programs use this shortcut all the time.";
    if ((s.vk == VK_TAB && (s.mods & MOD_ALT)) || (s.vk == VK_F4 && s.mods == MOD_ALT) || (s.vk == VK_DELETE && (s.mods & (MOD_CONTROL | MOD_ALT)) == (MOD_CONTROL | MOD_ALT)))
        return L"Windows needs this shortcut.";
    return {};
}

// Conflict check against AnkhCore's built-in hotkeys (Sidebar, Mini Monitor, Command Palette)
inline std::wstring OrbitDetectConflict(const OrbitShortcut& s) {
    if (!s.Valid()) return {};
    if (s.kind == OrbitTriggerKind::Keyboard) {
        if (s.vk == 'S' && s.mods == (MOD_CONTROL | MOD_ALT | MOD_SHIFT)) return L"Conflicts with Desktop Sidebar toggle (Ctrl+Alt+Shift+S).";
        if (s.vk == 'M' && s.mods == (MOD_CONTROL | MOD_ALT | MOD_SHIFT)) return L"Conflicts with Mini Monitor toggle (Ctrl+Alt+Shift+M).";
        if (s.vk == 'K' && s.mods == MOD_CONTROL) return L"Conflicts with AnkhCore Command Palette (Ctrl+K).";
        if (s.vk == VK_TAB && (s.mods & MOD_ALT)) return L"Reserved by Windows task switching (Alt+Tab).";
        if (s.vk == VK_DELETE && (s.mods & (MOD_CONTROL | MOD_ALT)) == (MOD_CONTROL | MOD_ALT)) return L"Reserved by Windows Security (Ctrl+Alt+Del).";
    }
    if (s.kind == OrbitTriggerKind::Mouse && s.mods == 0 && (s.vk == VK_LBUTTON || s.vk == VK_RBUTTON)) {
        return L"Unmodified Left/Right click would block normal mouse clicking.";
    }
    return {};
}

}  // namespace ak
