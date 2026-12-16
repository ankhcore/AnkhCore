// AnkhCore 2027 — Global Quick Bar (Ctrl+Shift+Space default, never Alt+Space) + Unified Clipboard & Command Search.
// Searches both Lifetime Clipboard entries and AnkhCore Command Palette actions, with seamless Auto-Paste.
#pragma once
#include "base.h"
#include "cmd_palette.h"
#include "eng_clipboard.h"
#include "clipboard_listener.h"
#include <functional>
#include <string>
#include <vector>

namespace ak {

enum class QuickBarHitKind { Clipboard = 0, Command = 1 };

struct QuickBarHit {
    QuickBarHitKind kind = QuickBarHitKind::Clipboard;
    uint64_t clipId = 0;
    CmdEntry cmd{};
    std::wstring title;
    std::wstring subtitle;
    std::wstring badge;
};

// Pure unified search across Lifetime Clipboard and Command Palette entries (unit-tested in tests/test_base.cpp).
inline std::vector<QuickBarHit> QuickBarSearch(const std::wstring& query,
                                               const ClipboardStore& clip,
                                               const std::vector<CmdEntry>& cmds,
                                               size_t maxResults = 9) {
    std::vector<QuickBarHit> out;
    const std::wstring q = ClipTrim(query);
    const bool cmdOnly = !q.empty() && q[0] == L'>';
    const std::wstring cmdQuery = cmdOnly ? ClipTrim(q.substr(1)) : q;

    if (!cmdOnly) {
        const size_t clipCap = q.empty() ? std::min<size_t>(5, maxResults) : std::min<size_t>(6, maxResults);
        const auto clips = clip.Search(q, -1, false, clipCap);
        for (const auto& c : clips) {
            QuickBarHit h;
            h.kind = QuickBarHitKind::Clipboard;
            h.clipId = c.id;
            h.title = c.preview.empty() ? c.text : c.preview;
            h.subtitle = (c.sourceApp.empty() ? L"Clipboard" : c.sourceApp)
                + (c.pinned ? L" · Pinned" : L"")
                + (c.copyCount > 1 ? (L" · ×" + std::to_wstring(c.copyCount)) : L"");
            h.badge = c.kind == ClipboardKind::Image ? L"IMG"
                    : (c.kind == ClipboardKind::Url ? L"URL"
                    : (c.kind == ClipboardKind::Color ? L"HEX" : L"PASTE"));
            out.push_back(std::move(h));
            if (out.size() >= maxResults) return out;
        }
    }

    const size_t rem = maxResults - out.size();
    if (rem > 0) {
        const auto cmdHits = CmdFilter(cmds, cmdQuery, rem);
        for (const auto& c : cmdHits) {
            QuickBarHit h;
            h.kind = QuickBarHitKind::Command;
            h.cmd = c;
            h.title = c.title;
            h.subtitle = c.subtitle;
            h.badge = c.kind == CmdKind::Page ? L"PAGE" : L"ACTION";
            out.push_back(std::move(h));
            if (out.size() >= maxResults) break;
        }
    }
    return out;
}

class GlobalQuickBar {
public:
    using ExecCommandFn = std::function<void(const CmdEntry&)>;

    void Toggle(HINSTANCE hInst, HWND prevFgOverride,
                ClipboardStore* clip, ClipboardListener* listener,
                std::vector<CmdEntry> cmds, ExecCommandFn onCmd,
                COLORREF accent = RGB(56, 189, 248), COLORREF bg = RGB(18, 22, 32)) {
        if (visible_) {
            Hide();
            return;
        }
        prevFg_ = prevFgOverride ? prevFgOverride : GetForegroundWindow();
        clip_ = clip;
        listener_ = listener;
        cmds_ = std::move(cmds);
        onCmd_ = std::move(onCmd);
        accent_ = accent;
        bg_ = bg;
        selIdx_ = 0;

        EnsureWindow(hInst);
        if (!hwnd_) return;

        // Position centered near top-third of cursor's monitor
        POINT pt{};
        GetCursorPos(&pt);
        HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(mon, &mi);
        const int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - kWidth) / 2;
        const int y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top) / 5;

        SetWindowTextW(edit_, L"");
        RefreshHits(L"");
        SetWindowPos(hwnd_, HWND_TOPMOST, x, y, kWidth, CurrentHeight(), SWP_SHOWWINDOW);
        visible_ = true;
        SetForegroundWindow(hwnd_);
        SetFocus(edit_);
    }

    void Hide() {
        if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
        visible_ = false;
    }

    bool IsVisible() const { return visible_; }

private:
    static int S(int v) {
        static const int dpi = [] { HDC dc = GetDC(nullptr); const int d = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96; if (dc) ReleaseDC(nullptr, dc); return d > 0 ? d : 96; }();
        return MulDiv(v, dpi, 96);
    }
    const int kWidth = S(640);
    const int kSearchH = S(52);
    const int kRowH = S(44);

    int CurrentHeight() const {
        return kSearchH + S(12) + static_cast<int>(hits_.size()) * kRowH + (hits_.empty() ? 0 : S(8));
    }

    void RefreshHits(const std::wstring& q) {
        if (clip_) {
            hits_ = QuickBarSearch(q, *clip_, cmds_, 8);
        } else {
            hits_.clear();
        }
        if (selIdx_ >= static_cast<int>(hits_.size())) selIdx_ = 0;
        if (hwnd_) {
            RECT rc{};
            GetWindowRect(hwnd_, &rc);
            SetWindowPos(hwnd_, HWND_TOPMOST, rc.left, rc.top, kWidth, CurrentHeight(), SWP_NOACTIVATE);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }

    void ActivateSelected() {
        if (hits_.empty() || selIdx_ < 0 || selIdx_ >= static_cast<int>(hits_.size())) return;
        const QuickBarHit h = hits_[selIdx_];
        const HWND targetFg = prevFg_;
        Hide();

        if (h.kind == QuickBarHitKind::Clipboard && clip_) {
            ClipboardEntry e;
            if (clip_->GetById(h.clipId, e)) {
                const bool put = e.kind == ClipboardKind::Image ? ClipWritePngWithGuard(hwnd_, clip_->ImageBytes(e), listener_)
                                                                : !e.text.empty() && ClipWriteTextWithGuard(nullptr, e.text, listener_);
                if (put && targetFg && IsWindow(targetFg)) {
                    SetForegroundWindow(targetFg);
                    Sleep(25);
                    ClipSendCtrlV();
                }
            }
        } else if (h.kind == QuickBarHitKind::Command && onCmd_) {
            onCmd_(h.cmd);
        }
    }

    void EnsureWindow(HINSTANCE hInst) {
        if (hwnd_) return;
        static const wchar_t* kCls = L"AnkhCoreQuickBarCls";
        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInst;
        wc.lpszClassName = kCls;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        RegisterClassExW(&wc);

        hwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
            kCls, L"AnkhCore Quick Bar", WS_POPUP,
            0, 0, kWidth, kSearchH + S(12), nullptr, nullptr, hInst, this);

        edit_ = CreateWindowExW(
            0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            S(18), S(14), kWidth - S(36), S(26), hwnd_, reinterpret_cast<HMENU>(101), hInst, nullptr);
        HFONT f = CreateFontW(-S(17), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE);
        SetWindowSubclass(edit_, EditSubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));
    }

    static LRESULT CALLBACK EditSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR ref) {
        auto* self = reinterpret_cast<GlobalQuickBar*>(ref);
        if (m == WM_KEYDOWN) {
            if (wp == VK_ESCAPE) { self->Hide(); return 0; }
            if (wp == VK_RETURN) { self->ActivateSelected(); return 0; }
            if (wp == VK_DOWN && !self->hits_.empty()) {
                self->selIdx_ = (self->selIdx_ + 1) % static_cast<int>(self->hits_.size());
                InvalidateRect(self->hwnd_, nullptr, FALSE);
                return 0;
            }
            if (wp == VK_UP && !self->hits_.empty()) {
                self->selIdx_ = (self->selIdx_ - 1 + static_cast<int>(self->hits_.size())) % static_cast<int>(self->hits_.size());
                InvalidateRect(self->hwnd_, nullptr, FALSE);
                return 0;
            }
        }
        return DefSubclassProc(w, m, wp, lp);
    }

    static LRESULT CALLBACK WndProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        if (m == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return TRUE;
        }
        auto* self = reinterpret_cast<GlobalQuickBar*>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (!self) return DefWindowProcW(w, m, wp, lp);

        switch (m) {
            case WM_COMMAND:
                if (HIWORD(wp) == EN_CHANGE && reinterpret_cast<HWND>(lp) == self->edit_) {
                    wchar_t buf[512]{};
                    GetWindowTextW(self->edit_, buf, 512);
                    self->RefreshHits(buf);
                    return 0;
                }
                break;
            case WM_LBUTTONDOWN: {
                const int y = static_cast<int>(static_cast<short>(HIWORD(lp)));
                const int idx = (y - self->kSearchH - S(6)) / self->kRowH;
                if (idx >= 0 && idx < static_cast<int>(self->hits_.size())) {
                    self->selIdx_ = idx;
                    self->ActivateSelected();
                }
                return 0;
            }
            case WM_ACTIVATE:
                if (LOWORD(wp) == WA_INACTIVE) { self->Hide(); return 0; }
                break;
            case WM_CTLCOLOREDIT: {
                HDC hdc = reinterpret_cast<HDC>(wp);
                SetTextColor(hdc, RGB(240, 246, 255));
                SetBkColor(hdc, self->bg_);
                static HBRUSH br = CreateSolidBrush(RGB(18, 22, 32));
                return reinterpret_cast<LRESULT>(br);
            }
            case WM_PAINT: {
                PAINTSTRUCT ps{};
                HDC hdc = BeginPaint(w, &ps);
                RECT rc{};
                GetClientRect(w, &rc);
                HBRUSH bgBr = CreateSolidBrush(self->bg_);
                FillRect(hdc, &rc, bgBr);
                DeleteObject(bgBr);

                HPEN pen = CreatePen(PS_SOLID, 1, self->accent_);
                HGDIOBJ oldP = SelectObject(hdc, pen);
                HGDIOBJ oldB = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, 0, 0, rc.right, rc.bottom);
                MoveToEx(hdc, S(14), self->kSearchH, nullptr);
                LineTo(hdc, rc.right - S(14), self->kSearchH);
                SelectObject(hdc, oldP);
                SelectObject(hdc, oldB);
                DeleteObject(pen);

                SetBkMode(hdc, TRANSPARENT);
                HFONT fTitle = CreateFontW(-S(14), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
                HFONT fSub = CreateFontW(-S(11), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

                for (int i = 0; i < static_cast<int>(self->hits_.size()); ++i) {
                    const int top = self->kSearchH + S(6) + i * self->kRowH;
                    RECT rowRc{S(10), top, rc.right - S(10), top + self->kRowH - S(2)};
                    if (i == self->selIdx_) {
                        HBRUSH selBr = CreateSolidBrush(RGB(34, 46, 68));
                        FillRect(hdc, &rowRc, selBr);
                        DeleteObject(selBr);
                    }
                    SelectObject(hdc, fTitle);
                    SetTextColor(hdc, RGB(240, 246, 255));
                    RECT tRc{S(20), top + S(4), rc.right - S(90), top + S(24)};
                    DrawTextW(hdc, self->hits_[i].title.c_str(), -1, &tRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

                    SelectObject(hdc, fSub);
                    SetTextColor(hdc, RGB(148, 163, 184));
                    RECT sRc{S(20), top + S(22), rc.right - S(90), top + S(40)};
                    DrawTextW(hdc, self->hits_[i].subtitle.c_str(), -1, &sRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

                    SetTextColor(hdc, self->accent_);
                    RECT bRc{rc.right - S(84), top + S(8), rc.right - S(18), top + S(32)};
                    DrawTextW(hdc, self->hits_[i].badge.c_str(), -1, &bRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                }

                DeleteObject(fTitle);
                DeleteObject(fSub);
                EndPaint(w, &ps);
                return 0;
            }
        }
        return DefWindowProcW(w, m, wp, lp);
    }

    HWND hwnd_ = nullptr;
    HWND edit_ = nullptr;
    HWND prevFg_ = nullptr;
    ClipboardStore* clip_ = nullptr;
    ClipboardListener* listener_ = nullptr;
    std::vector<CmdEntry> cmds_;
    ExecCommandFn onCmd_;
    std::vector<QuickBarHit> hits_;
    int selIdx_ = 0;
    bool visible_ = false;
    COLORREF accent_ = RGB(56, 189, 248);
    COLORREF bg_ = RGB(18, 22, 32);
};

} // namespace ak
