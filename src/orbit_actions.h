// AnkhCore Quick Orbit — action executor (input synthesis, Windows commands, capture, clipboard, AnkhCore pages).
#pragma once
#include "orbit_model.h"
#include "orbit_capture.h"
#include "orbit_clipboard.h"
#include <functional>

namespace ak {

inline void OrbitSendKeyCombo(UINT vk, UINT mods) {
    std::vector<INPUT> seq;
    auto push = [&](WORD k, DWORD flags) {
        INPUT in{}; in.type = INPUT_KEYBOARD; in.ki.wVk = k; in.ki.dwFlags = flags;
        seq.push_back(in);
    };
    if (mods & MOD_CONTROL) push(VK_CONTROL, 0);
    if (mods & MOD_ALT)     push(VK_MENU, 0);
    if (mods & MOD_SHIFT)   push(VK_SHIFT, 0);
    if (mods & MOD_WIN)     push(VK_LWIN, 0);
    push(static_cast<WORD>(vk), 0);
    push(static_cast<WORD>(vk), KEYEVENTF_KEYUP);
    if (mods & MOD_WIN)     push(VK_LWIN, KEYEVENTF_KEYUP);
    if (mods & MOD_SHIFT)   push(VK_SHIFT, KEYEVENTF_KEYUP);
    if (mods & MOD_ALT)     push(VK_MENU, KEYEVENTF_KEYUP);
    if (mods & MOD_CONTROL) push(VK_CONTROL, KEYEVENTF_KEYUP);
    if (!seq.empty()) SendInput(static_cast<UINT>(seq.size()), seq.data(), sizeof(INPUT));
}

inline void OrbitClickAt(POINT pt) {
    SetCursorPos(pt.x, pt.y);
    INPUT in[2]{};
    in[0].type = INPUT_MOUSE;
    in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    in[1].type = INPUT_MOUSE;
    in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, in, sizeof(INPUT));
}

inline bool OrbitSafeUrl(const std::wstring& url) {
    const std::wstring l = Lower(url);
    return StartsWith(l, L"https://") || StartsWith(l, L"http://");
}

struct OrbitExecContext {
    HINSTANCE inst = nullptr;
    HWND mainWnd = nullptr;
    HWND prevForeground = nullptr;
    POINT triggerPos{};
    bool hasTriggerPos = false;
    std::function<void(int pageId)> openAnkhPage;
    std::function<void(const std::wstring& msg, bool isErr)> notify;
    std::function<void(HWND returnTo)> quickBar;
    std::function<void()> clipboardPause, contextCycle, processHunter;
};

inline void OrbitExecuteAction(const OrbitAction& act, const OrbitExecContext& ctx) {
    auto toast = [&](const std::wstring& m, bool err = false) {
        if (ctx.notify) ctx.notify(m, err);
    };
    auto restoreFocus = [&](bool clickSpot = false) {
        HWND target = ctx.prevForeground;
        if (ctx.hasTriggerPos) {
            HWND atPt = WindowFromPoint(ctx.triggerPos);
            HWND rootAtPt = atPt ? GetAncestor(atPt, GA_ROOT) : nullptr;
            if (rootAtPt && IsWindow(rootAtPt) && rootAtPt != ctx.mainWnd) {
                target = rootAtPt;
            }
        }
        if (target && IsWindow(target) && target != ctx.mainWnd) {
            SetForegroundWindow(target);
        }
        if (clickSpot && ctx.hasTriggerPos) {
            OrbitClickAt(ctx.triggerPos);
            Sleep(45);
        } else if (target && IsWindow(target) && target != ctx.mainWnd) {
            Sleep(20);
        }
    };

    auto open = [&](const std::wstring& file, const std::wstring& args = std::wstring()) {
        std::wstring why;
        if (!LaunchAsSignedInUser(file, args, why)) toast(L"Could not open " + NameOf(file) + L": " + why, true);
    };
    const std::wstring sys = SysDir() + L"\\";

    switch (act.kind) {
        case OrbitActionKind::ScreenshotFull: {
            RECT r{
                GetSystemMetrics(SM_XVIRTUALSCREEN),
                GetSystemMetrics(SM_YVIRTUALSCREEN),
                GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN),
                GetSystemMetrics(SM_YVIRTUALSCREEN) + GetSystemMetrics(SM_CYVIRTUALSCREEN)
            };
            std::wstring path; bool copied = false;
            OrbitCaptureRect(r, ctx.mainWnd, true, true, path, copied);
            toast(OrbitCaptureText(L"Full screen", copied, path), !copied && path.empty());
            break;
        }
        case OrbitActionKind::ScreenshotWindow: {
            HWND fg = ctx.prevForeground && IsWindow(ctx.prevForeground) ? ctx.prevForeground : GetForegroundWindow();
            RECT r{};
            if (fg && GetWindowRect(fg, &r)) {
                std::wstring path; bool copied = false;
                OrbitCaptureRect(r, ctx.mainWnd, true, true, path, copied);
                toast(OrbitCaptureText(L"Active window", copied, path), !copied && path.empty());
            } else toast(L"No active window to capture.", true);
            break;
        }
        case OrbitActionKind::ScreenshotRegion: {
            OrbitRegionOverlay::Get().Start(ctx.inst, ctx.mainWnd, true, [notify = ctx.notify](bool copied, const std::wstring& path) {
                if (notify) notify(OrbitCaptureText(L"Region", copied, path), !copied && path.empty());
            });
            break;
        }
        case OrbitActionKind::ScreenshotRegionCopy: {
            OrbitRegionOverlay::Get().Start(ctx.inst, ctx.mainWnd, false, [notify = ctx.notify](bool copied, const std::wstring&) {
                if (notify) notify(copied ? L"Snip copied to the clipboard. Paste it with Ctrl+V." : L"The snip was not copied: the clipboard was busy. Try again.", !copied);
            });
            break;
        }
        case OrbitActionKind::ClipboardCopy:      restoreFocus(false); OrbitSendKeyCombo('C', MOD_CONTROL); break;
        case OrbitActionKind::ClipboardPaste:     restoreFocus(true);  OrbitSendKeyCombo('V', MOD_CONTROL); break;
        case OrbitActionKind::ClipboardCut:       restoreFocus(false); OrbitSendKeyCombo('X', MOD_CONTROL); break;
        case OrbitActionKind::ClipboardUndo:      restoreFocus(false); OrbitSendKeyCombo('Z', MOD_CONTROL); break;
        case OrbitActionKind::ClipboardRedo:      restoreFocus(false); OrbitSendKeyCombo('Y', MOD_CONTROL); break;
        case OrbitActionKind::ClipboardSelectAll: restoreFocus(false); OrbitSendKeyCombo('A', MOD_CONTROL); break;
        case OrbitActionKind::ClipboardFind:      restoreFocus(false); OrbitSendKeyCombo('F', MOD_CONTROL); break;
        case OrbitActionKind::ClipboardClear:
            if (OrbitClearClipboard(ctx.mainWnd)) toast(L"Clipboard cleared.");
            else toast(L"Could not clear clipboard.", true);
            break;
        case OrbitActionKind::ClipboardHistory:
        case OrbitActionKind::QuickBar:       if (ctx.quickBar) ctx.quickBar(ctx.prevForeground); break;
        case OrbitActionKind::ClipboardPause: if (ctx.clipboardPause) ctx.clipboardPause(); break;
        case OrbitActionKind::ContextCycle:   if (ctx.contextCycle) ctx.contextCycle(); break;
        case OrbitActionKind::ProcessHunter:  if (ctx.processHunter) ctx.processHunter(); break;
        case OrbitActionKind::WinShowDesktop: OrbitSendKeyCombo('D', MOD_WIN); break;
        case OrbitActionKind::WinMinimize:
            if (ctx.prevForeground && IsWindow(ctx.prevForeground)) ShowWindow(ctx.prevForeground, SW_MINIMIZE);
            break;
        case OrbitActionKind::WinMaximize:
            if (ctx.prevForeground && IsWindow(ctx.prevForeground)) {
                ShowWindow(ctx.prevForeground, IsZoomed(ctx.prevForeground) ? SW_RESTORE : SW_MAXIMIZE);
            }
            break;
        case OrbitActionKind::WinClose:
            if (ctx.prevForeground && IsWindow(ctx.prevForeground)) PostMessageW(ctx.prevForeground, WM_CLOSE, 0, 0);
            break;
        case OrbitActionKind::WinSwitchApps: OrbitSendKeyCombo(VK_TAB, MOD_WIN); break;
        case OrbitActionKind::WinTaskMgr:    open(sys + L"taskmgr.exe"); break;
        case OrbitActionKind::WinExplorer:   open(WinDir() + L"\\explorer.exe"); break;
        case OrbitActionKind::WinLock:       LockWorkStation(); break;
        case OrbitActionKind::WinSettings:   open(L"ms-settings:"); break;
        case OrbitActionKind::WinEmoji:      restoreFocus(true); OrbitSendKeyCombo(VK_OEM_PERIOD, MOD_WIN); break;
        case OrbitActionKind::WinCalc:       open(sys + L"calc.exe"); break;
        case OrbitActionKind::WinNotepad:    open(sys + L"notepad.exe"); break;
        case OrbitActionKind::WinSnipping:   open(L"ms-screenclip:"); break;
        case OrbitActionKind::AnkhPage:
            if (ctx.openAnkhPage) ctx.openAnkhPage(act.pageId);
            break;
        case OrbitActionKind::LaunchApp: {
            if (act.target.empty()) { toast(L"No executable path configured.", true); break; }
            if (!FileExists(act.target) && act.target.find(L'\\') != std::wstring::npos) {
                toast(L"Executable not found: " + act.target, true);
                break;
            }
            open(act.target, act.args);
            break;
        }
        case OrbitActionKind::LaunchUrl:
            if (!OrbitSafeUrl(act.target)) toast(L"Only http:// or https:// URLs are allowed.", true);
            else open(act.target);
            break;
        case OrbitActionKind::SendShortcut:
            if (act.vk != 0) { restoreFocus(); OrbitSendKeyCombo(act.vk, act.mods); }
            break;
        default: break;
    }
}

}  // namespace ak
