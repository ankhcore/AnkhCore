// screen_live.h - 3.9.0: Screen Intelligence, the live part. Reads the controls of one window through UI Automation (no screenshot, no OCR).
// Only on request (a button on the Process Manager page, or asking Anubis "what is on my screen"); runs on a worker thread; reads names of
// controls only, never the text inside a field; nothing is stored or sent. The rules are in eng_screen.h (tested). Included before the Anubis chat.
#pragma once
#include "eng_screen.h"
#include <uiautomation.h>
#include <dwmapi.h>

std::mutex g_scrMx;
std::wstring g_scrText; bool g_scrHave = false; std::atomic<bool> g_scrBusy{false};

// The window the person was looking at: the first normal window below AnkhCore in the stacking order.
inline HWND ScreenTargetWindow() {
    struct S { HWND found = nullptr; DWORD self = GetCurrentProcessId(); } s;
    EnumWindows([](HWND h, LPARAM l) -> BOOL {
        S* s = reinterpret_cast<S*>(l);
        if (!IsWindowVisible(h) || IsIconic(h) || GetWindow(h, GW_OWNER)) return TRUE;
        if (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
        wchar_t t[256]{}; GetWindowTextW(h, t, 256);
        if (!t[0]) return TRUE;
        BOOL cloaked = FALSE; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked)); if (cloaked) return TRUE;
        wchar_t cls[64]{}; GetClassNameW(h, cls, 64);
        if (!_wcsicmp(cls, L"Progman") || !_wcsicmp(cls, L"WorkerW") || !_wcsicmp(cls, L"Shell_TrayWnd")) return TRUE;
        DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
        if (pid == s->self) return TRUE;
        s->found = h; return FALSE;
    }, reinterpret_cast<LPARAM>(&s));
    return s.found;
}

inline ak::ScrKind ScreenKindOf(long type) {
    switch (type) {
    case UIA_ButtonControlTypeId: case UIA_SplitButtonControlTypeId: case UIA_TabItemControlTypeId: return ak::ScrKind::Button;
    case UIA_HyperlinkControlTypeId: return ak::ScrKind::Link;
    case UIA_EditControlTypeId: case UIA_ComboBoxControlTypeId: return ak::ScrKind::Edit;
    case UIA_CheckBoxControlTypeId: case UIA_RadioButtonControlTypeId: return ak::ScrKind::Check;
    case UIA_MenuItemControlTypeId: return ak::ScrKind::Menu;
    case UIA_ListControlTypeId: case UIA_ListItemControlTypeId: return ak::ScrKind::List;
    case UIA_TextControlTypeId: return ak::ScrKind::Text;
    default: return ak::ScrKind::Other;
    }
}

// Worker thread. Breadth-first over the control tree with a hard limit on elements and on time; a window that does not answer is simply "nothing read".
inline ak::ScrSummary ScreenRead(HWND hw) {
    ak::ScrSummary out;
    if (!hw) return out;
    wchar_t t[256]{}; GetWindowTextW(hw, t, 256);
    std::wstring proc; DWORD pid = 0; GetWindowThreadProcessId(hw, &pid);
    if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { wchar_t b[MAX_PATH * 2]{}; DWORD n = static_cast<DWORD>(std::size(b)); if (QueryFullProcessImageNameW(p, 0, b, &n)) proc = NameOf(b); CloseHandle(p); }
    std::vector<ak::ScrElement> els;
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    {
        IUIAutomation* ua = nullptr; IUIAutomationElement* root = nullptr; IUIAutomationTreeWalker* walker = nullptr;
        if (SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation), reinterpret_cast<void**>(&ua))) && ua &&
            SUCCEEDED(ua->ElementFromHandle(hw, &root)) && root && SUCCEEDED(ua->get_ControlViewWalker(&walker)) && walker) {
            const ULONGLONG until = GetTickCount64() + 3000;
            std::vector<IUIAutomationElement*> queue{root};
            for (size_t i = 0; i < queue.size() && els.size() < 400 && GetTickCount64() < until; ++i) {
                IUIAutomationElement* e = queue[i];
                if (i > 0) {   // the window itself is not one of its controls
                    ak::ScrElement el; CONTROLTYPEID ty = 0; BSTR nm = nullptr; BOOL pw = FALSE, off = FALSE, en = TRUE;
                    e->get_CurrentControlType(&ty); e->get_CurrentIsPassword(&pw); e->get_CurrentIsOffscreen(&off); e->get_CurrentIsEnabled(&en);
                    if (ty != UIA_EditControlTypeId && ty != UIA_ComboBoxControlTypeId && SUCCEEDED(e->get_CurrentName(&nm)) && nm) el.name = nm;   // the name of an input field can be what it holds: never read it
                    if (nm) SysFreeString(nm);
                    el.kind = ScreenKindOf(ty); el.password = pw != FALSE; el.offscreen = off != FALSE; el.enabled = en != FALSE;
                    els.push_back(std::move(el));
                }
                IUIAutomationElement* ch = nullptr;
                if (SUCCEEDED(walker->GetFirstChildElement(e, &ch)) && ch) {
                    while (ch && queue.size() < 1500) {
                        queue.push_back(ch);
                        IUIAutomationElement* nx = nullptr;
                        if (FAILED(walker->GetNextSiblingElement(ch, &nx))) nx = nullptr;
                        ch = nx;
                    }
                    if (ch) ch->Release();
                }
            }
            for (IUIAutomationElement* q : queue) q->Release();
        }
        if (walker) walker->Release();
        if (ua) ua->Release();
    }
    if (SUCCEEDED(co)) CoUninitialize();
    out = ak::ScreenSummarize(t, proc, els);
    return out;
}

// For the page: start a read; the answer shows in g_scrText.
inline void ScreenStart() {
    if (g_scrBusy.exchange(true)) return;
    std::thread([] {
        std::wstring text;
        try { text = ak::ScreenText(ScreenRead(ScreenTargetWindow())); } catch (...) { text = L"The window could not be read."; }
        { std::lock_guard<std::mutex> lk(g_scrMx); g_scrText = text; g_scrHave = true; }
        g_scrBusy = false;
        if (g_wnd && !g_quitting) PostMessageW(g_wnd, WM_ICONUI, 0, 0);
    }).detach();
}
// For Anubis (worker thread): the same, in words.
inline std::wstring ScreenSpeechNow() { return ak::ScreenSpeech(ScreenRead(ScreenTargetWindow())); }
