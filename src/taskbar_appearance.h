#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// Taskbar Dynamic Appearance Engine (inspired by TranslucentTB):
// - 5 Visual Styles: Normal, Opaque, Clear, Blur, Acrylic (with ARGB tint)
// - 6 Desktop States: Desktop (default), VisibleWindow, MaximizedWindow, StartOpened, SearchOpened, TaskViewOpened
// - Windows 10: applies directly via SetWindowCompositionAttribute (ACCENT_POLICY)
// - Windows 11: exposes XAML-safe config & Win11 taskbar line toggle for Ptah Mods integration

namespace ankh_taskbar {

enum class TaskbarStyle {
    Normal = 0,
    Opaque = 1,
    Clear = 2,
    Blur = 3,
    Acrylic = 4
};

enum class TaskbarTrigger {
    Desktop = 0,
    VisibleWindow = 1,
    MaximizedWindow = 2,
    StartOpened = 3,
    SearchOpened = 4,
    TaskViewOpened = 5
};

struct TaskbarRule {
    bool enabled = true;
    TaskbarStyle style = TaskbarStyle::Acrylic;
    uint32_t abgrTint = 0x99181410u; // AABBGGRR
};

struct DesktopTaskbarState {
    bool hasVisibleWindow = false;
    bool hasMaximizedWindow = false;
    bool startOpened = false;
    bool searchOpened = false;
    bool taskViewOpened = false;
};

struct TaskbarAppearanceConfig {
    bool enabled = true;
    bool showTaskbarLine = false; // Win11 top border line
    std::unordered_map<int, TaskbarRule> rules;

    TaskbarAppearanceConfig() {
        rules[static_cast<int>(TaskbarTrigger::Desktop)]         = {true, TaskbarStyle::Clear,   0x20000000u};
        rules[static_cast<int>(TaskbarTrigger::VisibleWindow)]   = {true, TaskbarStyle::Acrylic, 0x88141414u};
        rules[static_cast<int>(TaskbarTrigger::MaximizedWindow)] = {true, TaskbarStyle::Opaque,  0xFF121212u};
        rules[static_cast<int>(TaskbarTrigger::StartOpened)]     = {true, TaskbarStyle::Acrylic, 0xB8181818u};
        rules[static_cast<int>(TaskbarTrigger::SearchOpened)]    = {true, TaskbarStyle::Acrylic, 0xB8181818u};
        rules[static_cast<int>(TaskbarTrigger::TaskViewOpened)]  = {true, TaskbarStyle::Blur,    0x80101010u};
    }
};

inline std::wstring TaskbarStyleNameAr(TaskbarStyle s) {
    switch (s) {
        case TaskbarStyle::Normal:  return L"عادي (الافتراضي)";
        case TaskbarStyle::Opaque:  return L"مصمت";
        case TaskbarStyle::Clear:   return L"شفاف بالكامل";
        case TaskbarStyle::Blur:    return L"ضبابي (Blur)";
        case TaskbarStyle::Acrylic: return L"زجاجي (Acrylic)";
    }
    return L"";
}

inline std::wstring TaskbarStyleNameEn(TaskbarStyle s) {
    switch (s) {
        case TaskbarStyle::Normal:  return L"Normal";
        case TaskbarStyle::Opaque:  return L"Opaque";
        case TaskbarStyle::Clear:   return L"Clear";
        case TaskbarStyle::Blur:    return L"Blur";
        case TaskbarStyle::Acrylic: return L"Acrylic";
    }
    return L"";
}

// Priority: Start > Search > TaskView > Maximized > Visible > Desktop
inline TaskbarRule ResolveTaskbarAppearance(const TaskbarAppearanceConfig& cfg, const DesktopTaskbarState& st) {
    if (!cfg.enabled) return {true, TaskbarStyle::Normal, 0};
    auto pick = [&](TaskbarTrigger t, TaskbarRule& out) -> bool {
        auto it = cfg.rules.find(static_cast<int>(t));
        if (it != cfg.rules.end() && it->second.enabled) {
            out = it->second;
            return true;
        }
        return false;
    };

    TaskbarRule res{};
    if (st.startOpened && pick(TaskbarTrigger::StartOpened, res)) return res;
    if (st.searchOpened && pick(TaskbarTrigger::SearchOpened, res)) return res;
    if (st.taskViewOpened && pick(TaskbarTrigger::TaskViewOpened, res)) return res;
    if (st.hasMaximizedWindow && pick(TaskbarTrigger::MaximizedWindow, res)) return res;
    if (st.hasVisibleWindow && pick(TaskbarTrigger::VisibleWindow, res)) return res;
    if (pick(TaskbarTrigger::Desktop, res)) return res;
    return {true, TaskbarStyle::Normal, 0};
}

// Lightweight live desktop state probe
inline DesktopTaskbarState ProbeDesktopTaskbarState() {
    DesktopTaskbarState st{};
    HWND fg = GetForegroundWindow();
    if (fg) {
        wchar_t cls[96]{};
        if (GetClassNameW(fg, cls, 96) > 0) {
            if (wcscmp(cls, L"MultitaskingViewFrame") == 0) st.taskViewOpened = true;
            else if (wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0) {
                DWORD pid = 0;
                GetWindowThreadProcessId(fg, &pid);
                if (HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
                    wchar_t exe[MAX_PATH]{};
                    DWORD sz = MAX_PATH;
                    if (QueryFullProcessImageNameW(hp, 0, exe, &sz)) {
                        if (wcsstr(exe, L"SearchHost") || wcsstr(exe, L"SearchApp")) st.searchOpened = true;
                        else if (wcsstr(exe, L"StartMenuExperienceHost")) st.startOpened = true;
                    }
                    CloseHandle(hp);
                }
            }
        }
    }

    struct EnumCtx { DesktopTaskbarState* st; };
    EnumCtx ctx{&st};
    EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
        auto* c = reinterpret_cast<EnumCtx*>(lp);
        if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return TRUE;
        const LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if (ex & WS_EX_TOOLWINDOW) return TRUE;
        wchar_t cls[64]{};
        if (GetClassNameW(hwnd, cls, 64) <= 0) return TRUE;
        if (wcscmp(cls, L"Shell_TrayWnd") == 0 || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
            wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0) {
            return TRUE;
        }
        RECT rc{};
        if (GetWindowRect(hwnd, &rc) && (rc.right - rc.left) > 40 && (rc.bottom - rc.top) > 40) {
            c->st->hasVisibleWindow = true;
            if (IsZoomed(hwnd)) c->st->hasMaximizedWindow = true;
        }
        return !(c->st->hasVisibleWindow && c->st->hasMaximizedWindow);
    }, reinterpret_cast<LPARAM>(&ctx));

    return st;
}

// Win10 SetWindowCompositionAttribute applier (safe no-op if unavailable)
namespace detail {
    enum ACCENT_STATE {
        ACCENT_DISABLED = 0,
        ACCENT_ENABLE_GRADIENT = 1,
        ACCENT_ENABLE_TRANSPARENTGRADIENT = 2,
        ACCENT_ENABLE_BLURBEHIND = 3,
        ACCENT_ENABLE_ACRYLICBLURBEHIND = 4
    };
    struct ACCENT_POLICY {
        int AccentState;
        int AccentFlags;
        uint32_t GradientColor;
        int AnimationId;
    };
    struct WINDOWCOMPOSITIONATTRIBDATA {
        int Attrib;
        void* pvData;
        size_t cbData;
    };
} // namespace detail

inline bool ApplyTaskbarAccent(HWND taskbarWnd, const TaskbarRule& rule) {
    if (!taskbarWnd || !IsWindow(taskbarWnd)) return false;
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) return false;
    using SwcaFn = BOOL(WINAPI*)(HWND, detail::WINDOWCOMPOSITIONATTRIBDATA*);
    auto swca = reinterpret_cast<SwcaFn>(GetProcAddress(user32, "SetWindowCompositionAttribute"));
    if (!swca) return false;

    detail::ACCENT_POLICY pol{};
    pol.AccentFlags = 2;
    pol.GradientColor = rule.abgrTint;
    switch (rule.style) {
        case TaskbarStyle::Normal:  pol.AccentState = detail::ACCENT_DISABLED; break;
        case TaskbarStyle::Opaque:  pol.AccentState = detail::ACCENT_ENABLE_GRADIENT; break;
        case TaskbarStyle::Clear:   pol.AccentState = detail::ACCENT_ENABLE_TRANSPARENTGRADIENT; break;
        case TaskbarStyle::Blur:    pol.AccentState = detail::ACCENT_ENABLE_BLURBEHIND; break;
        case TaskbarStyle::Acrylic: pol.AccentState = detail::ACCENT_ENABLE_ACRYLICBLURBEHIND; break;
    }
    detail::WINDOWCOMPOSITIONATTRIBDATA data{19 /* WCA_ACCENT_POLICY */, &pol, sizeof(pol)};
    return swca(taskbarWnd, &data) != FALSE;
}

} // namespace ankh_taskbar
