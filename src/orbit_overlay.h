// AnkhCore Quick Orbit — Direct2D layered radial overlay window.
// Renders dark glass + gold accents, crisp Fluent/MDL2 icons, smooth animations, and handles submenus.
#pragma once
#include "orbit_model.h"
#include "orbit_math.h"
#include "anim.h"
#include "theme.h"
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <functional>

namespace ak {

class OrbitOverlay {
public:
    using ActionCallback = std::function<void(const OrbitAction&)>;

    static OrbitOverlay& Get() { static OrbitOverlay o; return o; }

    void Init(HINSTANCE inst, HWND parentMain, ActionCallback onExecute) {
        inst_ = inst;
        mainWnd_ = parentMain;
        onExecute_ = std::move(onExecute);
        EnsureClass();
    }

    bool IsOpen() const { return hwnd_ != nullptr && IsWindowVisible(hwnd_) && !closing_; }

    void OpenAtCursor(const OrbitConfig& cfg, int motionLevel) {
        cfg_ = &cfg;
        motionLevel_ = motionLevel;
        const OrbitProfile* prof = cfg.ActiveProfile();
        if (!prof) return;

        menuStack_.clear();
        menuStack_.push_back(prof->rootMenuId);
        hoveredIdx_ = -1;
        closing_ = false;

        POINT pt{};
        GetCursorPos(&pt);
        triggerPos_ = pt;
        HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(mon, &mi);

        UINT dpiX = 96, dpiY = 96;
        // Per-monitor DPI scaling via shcore if available, else system DPI
        if (HMODULE shcore = GetModuleHandleW(L"shcore.dll")) {
            using Fn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
            if (auto fn = reinterpret_cast<Fn>(GetProcAddress(shcore, "GetDpiForMonitor"))) {
                fn(mon, 0 /*MDT_EFFECTIVE_DPI*/, &dpiX, &dpiY);
            }
        }
        dpiScale_ = static_cast<float>(dpiX) / 96.f;

        const float pad = (cfg.appearance.buttonSize * 0.5f + 54.f) * dpiScale_;
        const float rScaled = cfg.appearance.menuRadius * dpiScale_;
        winSize_ = static_cast<int>((rScaled + pad) * 2.f);
        if (winSize_ < 260) winSize_ = 260;

        const OrbitPlacement pl = OrbitClampPlacement(pt, winSize_, mi.rcWork, cfg.clampToScreen);
        EnsureWindow(pl.winX, pl.winY);
        EnsureRenderTarget();

        const uint64_t now = GetTickCount64();
        anim_.level = motionLevel_;
        anim_.Tick(now);
        const int baseMs = (motionLevel_ == MotionOff) ? 0 : std::max(60, 220 * 100 / std::max(50, cfg.appearance.animSpeed));
        anim_.Start(1, 0.f, 1.f, baseMs, Ease::OutCubic);
        openAtMs_ = now;

        // Capture foreground window before showing overlay so editing/window actions target it
        prevForeground_ = GetForegroundWindow();

        SetWindowPos(hwnd_, HWND_TOPMOST, pl.winX, pl.winY, winSize_, winSize_, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        SetTimer(hwnd_, 1, 15, nullptr);   // 15, not 16: an even frame every 15.6 ms (see AnimTimerMs)
        Render();
    }

    void Close(bool executeHovered = false) {
        if (!hwnd_ || !IsWindowVisible(hwnd_)) return;
        if (executeHovered && hoveredIdx_ >= 0) {
            TriggerHovered();
            return;
        }
        KillTimer(hwnd_, 1);
        ShowWindow(hwnd_, SW_HIDE);
        closing_ = false;
        hoveredIdx_ = -1;
    }

    HWND PrevForeground() const { return prevForeground_; }
    POINT TriggerPos() const { return triggerPos_; }

    void Shutdown() {
        if (hwnd_) {
            KillTimer(hwnd_, 1);
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
        rt_.Reset();
        d2d_.Reset();
        dw_.Reset();
        if (dib_) { DeleteObject(dib_); dib_ = nullptr; }
        if (memDc_) { DeleteDC(memDc_); memDc_ = nullptr; }
    }

private:
    OrbitOverlay() = default;

    void EnsureClass() {
        if (clsAtom_) return;
        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc = WndProc;
        wc.hInstance = inst_;
        wc.lpszClassName = L"AnkhCoreQuickOrbit";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        clsAtom_ = RegisterClassExW(&wc);
    }

    void EnsureWindow(int x, int y) {
        if (!hwnd_) {
            hwnd_ = CreateWindowExW(
                WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                L"AnkhCoreQuickOrbit", L"AnkhCore Quick Orbit",
                WS_POPUP, x, y, winSize_, winSize_,
                nullptr, nullptr, inst_, this);
        }
    }

    void EnsureRenderTarget() {
        if (!d2d_) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d_.GetAddressOf());
        if (!dw_) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dw_.GetAddressOf()));

        if (dibW_ != winSize_ || !memDc_ || !dib_) {
            if (dib_) { DeleteObject(dib_); dib_ = nullptr; }
            if (memDc_) { DeleteDC(memDc_); memDc_ = nullptr; }
            HDC sdc = GetDC(nullptr);
            memDc_ = CreateCompatibleDC(sdc);
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = winSize_;
            bi.bmiHeader.biHeight = -winSize_;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            void* bits = nullptr;
            dib_ = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            SelectObject(memDc_, dib_);
            ReleaseDC(nullptr, sdc);
            dibW_ = winSize_;
            rt_.Reset();
        }

        if (!rt_ && d2d_) {
            D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            d2d_->CreateDCRenderTarget(&props, rt_.GetAddressOf());
            if (rt_) {
                rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            }
        }
        if (rt_ && memDc_) {
            RECT r{0, 0, winSize_, winSize_};
            rt_->BindDC(memDc_, &r);
        }
    }

    std::vector<const OrbitAction*> CurrentItems(std::wstring* outMenuName = nullptr) const {
        std::vector<const OrbitAction*> items;
        if (!cfg_) return items;
        const OrbitProfile* prof = cfg_->ActiveProfile();
        if (!prof) return items;
        const std::wstring& mid = menuStack_.empty() ? prof->rootMenuId : menuStack_.back();
        const OrbitMenu* menu = cfg_->FindMenu(*prof, mid);
        if (!menu) return items;
        if (outMenuName) *outMenuName = menu->name;
        for (const auto& id : menu->actionIds) {
            if (const OrbitAction* a = cfg_->FindAction(id)) items.push_back(a);
        }
        return items;
    }

    void TriggerHovered() {
        auto items = CurrentItems();
        if (hoveredIdx_ < 0 || hoveredIdx_ >= static_cast<int>(items.size())) {
            Close(false);
            return;
        }
        const OrbitAction act = *items[hoveredIdx_];
        if (act.kind == OrbitActionKind::Submenu && !act.target.empty()) {
            menuStack_.push_back(act.target);
            hoveredIdx_ = -1;
            const uint64_t now = GetTickCount64();
            anim_.Tick(now);
            const int baseMs = (motionLevel_ == MotionOff) ? 0 : 150;
            anim_.Start(1, 0.35f, 1.f, baseMs, Ease::OutCubic);
            Render();
            return;
        }
        Close(false);
        if (onExecute_) onExecute_(act);
    }

    static D2D1_COLOR_F Col(COLORREF c, float a = 1.f) {
        return D2D1::ColorF(GetRValue(c) / 255.f, GetGValue(c) / 255.f, GetBValue(c) / 255.f, a);
    }

    void Render() {
        if (!rt_ || !cfg_) return;
        const uint64_t now = GetTickCount64();
        anim_.Tick(now);
        const float openT = anim_.To(1, 1.f, 0);
        const float alphaT = std::clamp(openT, 0.f, 1.f);
        const float scaleT = 0.72f + 0.28f * openT;
        const float rot = (cfg_->appearance.subtleRotation && motionLevel_ == MotionFull) ? (1.f - openT) * 0.22f : 0.f;

        std::wstring menuTitle;
        const auto items = CurrentItems(&menuTitle);
        const int n = static_cast<int>(items.size());

        const float cx = static_cast<float>(winSize_) * 0.5f;
        const float cy = static_cast<float>(winSize_) * 0.5f;
        const float radius = cfg_->appearance.menuRadius * dpiScale_;
        const float btnR = (cfg_->appearance.buttonSize * 0.5f) * dpiScale_;
        const float bgOp = (cfg_->appearance.bgOpacity / 100.f) * alphaT;
        const float goldStr = cfg_->appearance.goldIntensity / 100.f;

        // AnkhCore live theme glass palette (matches Dashboard cards & Start-menu translucency)
        const D2D1_COLOR_F cBgRing   = Col(col::bg, 0.78f * bgOp);
        const D2D1_COLOR_F cBtnBg    = Col(col::panel, 0.86f * bgOp);
        const D2D1_COLOR_F cBtnHover = Col(col::accentDeep, 0.96f * alphaT);
        const D2D1_COLOR_F cGold     = Col(col::accent, (0.55f + 0.45f * goldStr) * alphaT);
        const D2D1_COLOR_F cGoldSoft = Col(col::accent, 0.28f * goldStr * alphaT);
        const D2D1_COLOR_F cBorder   = Col(col::borderHi, 0.65f * alphaT);
        const D2D1_COLOR_F cText     = Col(col::text, alphaT);
        const D2D1_COLOR_F cSub      = Col(col::sub, alphaT);

        rt_->BeginDraw();
        rt_->Clear(D2D1::ColorF(0, 0, 0, 0));

        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br;
        rt_->CreateSolidColorBrush(cBgRing, br.GetAddressOf());

        // Outer glass track ring
        // 3.8 (Antigravity's look): the wheel floats on a soft shadow
        for (int ring = 5; ring >= 1; --ring) {
            br->SetColor(D2D1::ColorF(0.f, 0.f, 0.f, 0.055f * alphaT));
            rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + 4.f * dpiScale_), radius * scaleT, radius * scaleT), br.Get(), btnR * 1.65f + ring * 3.f * dpiScale_);
        }
        br->SetColor(cBgRing);
        rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius * scaleT, radius * scaleT), br.Get(), btnR * 1.65f);
        br->SetColor(cGoldSoft);
        rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), (radius + btnR * 0.82f) * scaleT, (radius + btnR * 0.82f) * scaleT), br.Get(), 1.5f * dpiScale_);

        // Draw items
        const auto slots = OrbitComputeSlots(cx, cy, n, radius, scaleT, rot);
        const wchar_t* iconFont = FontInstalled(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
        Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtIcon, fmtLabel, fmtCenter;
        if (dw_) {
            dw_->CreateTextFormat(iconFont, nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                  cfg_->appearance.iconSize * dpiScale_, L"en-us", fmtIcon.GetAddressOf());
            if (fmtIcon) { fmtIcon->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); fmtIcon->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); }

            dw_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                  11.f * dpiScale_, L"en-us", fmtLabel.GetAddressOf());
            if (fmtLabel) { fmtLabel->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); fmtLabel->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR); }

            dw_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                  12.f * dpiScale_, L"en-us", fmtCenter.GetAddressOf());
            if (fmtCenter) { fmtCenter->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); fmtCenter->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); }
        }

        for (int i = 0; i < n; ++i) {
            const bool hov = (i == hoveredIdx_);
            const float hoverT = anim_.To(100 + i, hov ? 1.f : 0.f, (motionLevel_ == MotionOff) ? 0 : 135, Ease::OutCubic);
            const float rItem = btnR * (1.f + 0.18f * std::max(0.f, hoverT));
            const D2D1_POINT_2F p = D2D1::Point2F(slots[i].x, slots[i].y);

            if (hoverT > 0.01f) {
                br->SetColor(Col(col::accent, 0.22f * hoverT * goldStr * alphaT));
                rt_->DrawLine(D2D1::Point2F(cx, cy), p, br.Get(), 2.2f * dpiScale_);
                br->SetColor(Col(col::accent, 0.28f * hoverT * goldStr * alphaT));
                rt_->FillEllipse(D2D1::Ellipse(p, rItem + 8.f * dpiScale_, rItem + 8.f * dpiScale_), br.Get());
            }

            br->SetColor(D2D1::ColorF(0.f, 0.f, 0.f, 0.30f * alphaT));
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(p.x, p.y + 3.f * dpiScale_), rItem + 1.f * dpiScale_, rItem + 1.f * dpiScale_), br.Get());
            br->SetColor(hov ? cBtnHover : cBtnBg);
            rt_->FillEllipse(D2D1::Ellipse(p, rItem, rItem), br.Get());
            br->SetColor(D2D1::ColorF(1.f, 1.f, 1.f, (hov ? 0.16f : 0.09f) * alphaT));   // light from the top left
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(p.x - rItem * 0.18f, p.y - rItem * 0.34f), rItem * 0.62f, rItem * 0.42f), br.Get());

            br->SetColor(hov ? cGold : cBorder);
            rt_->DrawEllipse(D2D1::Ellipse(p, rItem, rItem), br.Get(), (hov ? 2.f : 1.2f) * dpiScale_);

            if (fmtIcon) {
                br->SetColor(hov ? cGold : cText);
                const D2D1_RECT_F ir = D2D1::RectF(p.x - rItem, p.y - rItem, p.x + rItem, p.y + rItem);
                rt_->DrawTextW(items[i]->icon.c_str(), static_cast<UINT32>(items[i]->icon.size()), fmtIcon.Get(), ir, br.Get());
            }

            if (cfg_->appearance.showLabels && fmtLabel) {
                br->SetColor(hov ? cText : cSub);
                const float lw = 88.f * dpiScale_;
                const D2D1_RECT_F lr = D2D1::RectF(p.x - lw * 0.5f, p.y + rItem + 3.f * dpiScale_, p.x + lw * 0.5f, p.y + rItem + 22.f * dpiScale_);
                rt_->DrawTextW(items[i]->name.c_str(), static_cast<UINT32>(items[i]->name.size()), fmtLabel.Get(), lr, br.Get());
            }
        }

        // Center AnkhCore hub
        const float hubR = std::max(24.f, cfg_->centerDeadzone * 1.15f) * dpiScale_ * scaleT;
        br->SetColor(cBtnBg);
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), hubR, hubR), br.Get());
        br->SetColor(cGold);
        rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), hubR, hubR), br.Get(), 1.6f * dpiScale_);

        if (fmtCenter) {
            const std::wstring centerTxt = (hoveredIdx_ >= 0 && hoveredIdx_ < n)
                ? items[hoveredIdx_]->name
                : (menuStack_.size() > 1 ? L"\x2190 Back" : L"ANKH");
            br->SetColor(hoveredIdx_ >= 0 ? cGold : cText);
            const D2D1_RECT_F cr = D2D1::RectF(cx - hubR + 4.f, cy - hubR + 4.f, cx + hubR - 4.f, cy + hubR - 4.f);
            rt_->DrawTextW(centerTxt.c_str(), static_cast<UINT32>(centerTxt.size()), fmtCenter.Get(), cr, br.Get());
        }

        rt_->EndDraw();

        // Push premultiplied DIB to layered window
        POINT src{0, 0};
        SIZE sz{winSize_, winSize_};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        HDC sdc = GetDC(nullptr);
        UpdateLayeredWindow(hwnd_, sdc, nullptr, &sz, memDc_, &src, 0, &bf, ULW_ALPHA);
        ReleaseDC(nullptr, sdc);
    }

    static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
        auto* self = reinterpret_cast<OrbitOverlay*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (m == WM_CREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = reinterpret_cast<OrbitOverlay*>(cs->lpCreateParams);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            return 0;
        }
        if (!self) return DefWindowProcW(h, m, wp, lp);

        switch (m) {
            case WM_TIMER: {
                if (wp == 1 && self->cfg_) {
                    POINT pt{};
                    GetCursorPos(&pt);
                    ScreenToClient(h, &pt);
                    const auto items = self->CurrentItems();
                    const float cx = static_cast<float>(self->winSize_) * 0.5f;
                    const float cy = static_cast<float>(self->winSize_) * 0.5f;
                    const float dead = self->cfg_->centerDeadzone * self->dpiScale_;
                    const float maxR = (self->cfg_->appearance.menuRadius + self->cfg_->appearance.buttonSize) * self->dpiScale_;
                    const int hit = OrbitHitTestSector(static_cast<float>(pt.x), static_cast<float>(pt.y), cx, cy, static_cast<int>(items.size()), dead, maxR);
                    if (hit != self->hoveredIdx_) {
                        self->hoveredIdx_ = hit;
                    }
                    // Dismiss if user clicked outside the overlay while it's open (unless within 180ms of opening)
                    if (GetTickCount64() - self->openAtMs_ > 180) {
                        if ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0) {
                            self->Close(false);
                            return 0;
                        }
                        if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) {
                            RECT wr{}; GetWindowRect(h, &wr);
                            POINT scr{}; GetCursorPos(&scr);
                            if (!PtInRect(&wr, scr)) {
                                self->Close(false);
                                return 0;
                            }
                        }
                    }
                    self->Render();
                }
                return 0;
            }
            case WM_LBUTTONUP: {
                if (self->hoveredIdx_ >= 0) {
                    self->TriggerHovered();
                } else if (self->menuStack_.size() > 1) {
                    // Center click pops submenu
                    self->menuStack_.pop_back();
                    self->hoveredIdx_ = -1;
                    self->Render();
                } else {
                    self->Close(false);
                }
                return 0;
            }
            case WM_RBUTTONUP: {
                if (self->menuStack_.size() > 1) {
                    self->menuStack_.pop_back();
                    self->hoveredIdx_ = -1;
                    self->Render();
                } else {
                    self->Close(false);
                }
                return 0;
            }
            case WM_KEYDOWN: {
                if (wp == VK_ESCAPE) { self->Close(false); return 0; }
                break;
            }
        }
        return DefWindowProcW(h, m, wp, lp);
    }

    HINSTANCE inst_ = nullptr;
    HWND mainWnd_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND prevForeground_ = nullptr;
    POINT triggerPos_{};
    ATOM clsAtom_ = 0;
    ActionCallback onExecute_;
    const OrbitConfig* cfg_ = nullptr;
    int motionLevel_ = MotionFull;
    int winSize_ = 420;
    float dpiScale_ = 1.f;
    int hoveredIdx_ = -1;
    bool closing_ = false;
    uint64_t openAtMs_ = 0;
    std::vector<std::wstring> menuStack_;
    Animator anim_;

    HDC memDc_ = nullptr;
    HBITMAP dib_ = nullptr;
    int dibW_ = 0;
    Microsoft::WRL::ComPtr<ID2D1Factory> d2d_;
    Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> rt_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dw_;
};

}  // namespace ak
