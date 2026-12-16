// AnkhCore Quick Orbit — screenshot & interactive region capture engine (multi-monitor, WIC PNG + clipboard).
#pragma once
#include "base.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <functional>

namespace ak {

inline std::wstring OrbitCaptureFolder() {
    const std::wstring pics = KnownFolder(FOLDERID_Pictures);
    const std::wstring dir = (pics.empty() ? DataDir() : pics) + L"\\AnkhCore Captures";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    return dir;
}

inline bool OrbitSaveBitmapPng(HBITMAP bmp, const std::wstring& path) {
    if (!bmp) return false;
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.GetAddressOf())))) return false;
    Microsoft::WRL::ComPtr<IWICBitmap> wb;
    if (FAILED(wic->CreateBitmapFromHBITMAP(bmp, nullptr, WICBitmapIgnoreAlpha, wb.GetAddressOf()))) return false;
    Microsoft::WRL::ComPtr<IWICStream> st;
    if (FAILED(wic->CreateStream(st.GetAddressOf()))) return false;
    if (FAILED(st->InitializeFromFilename(path.c_str(), GENERIC_WRITE))) return false;
    Microsoft::WRL::ComPtr<IWICBitmapEncoder> enc;
    if (FAILED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.GetAddressOf()))) return false;
    if (FAILED(enc->Initialize(st.Get(), WICBitmapEncoderNoCache))) return false;
    Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
    if (FAILED(enc->CreateNewFrame(frame.GetAddressOf(), nullptr))) return false;
    if (FAILED(frame->Initialize(nullptr))) return false;
    if (FAILED(frame->WriteSource(wb.Get(), nullptr))) return false;
    if (FAILED(frame->Commit())) return false;
    return SUCCEEDED(enc->Commit());
}

// What the person is told, from what really happened.
inline std::wstring OrbitCaptureText(const wchar_t* what, bool copied, const std::wstring& path) {
    if (copied) return std::wstring(what) + (path.empty() ? L" captured to the clipboard." : L" captured to the clipboard and saved to Pictures.");
    if (!path.empty()) return std::wstring(what) + L" saved to Pictures. The clipboard was busy, so it was not copied.";
    return std::wstring(what) + L" capture failed.";
}
inline std::wstring OrbitCaptureName() {
    SYSTEMTIME st{}; GetLocalTime(&st);
    wchar_t name[80]{};
    swprintf(name, 80, L"AnkhCore_%04u%02u%02u_%02u%02u%02u_%03u.png", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return name;
}

// True when at least one of the requested results (clipboard, file) happened.
inline bool OrbitCaptureRect(const RECT& r, HWND ownerWnd, bool toClipboard, bool toFile, std::wstring& outPath, bool& copied) {
    outPath.clear(); copied = false;
    const int w = r.right - r.left;
    const int h = r.bottom - r.top;
    if (w <= 0 || h <= 0) return false;

    HDC sdc = GetDC(nullptr);
    HDC mdc = CreateCompatibleDC(sdc);
    HBITMAP bmp = CreateCompatibleBitmap(sdc, w, h);
    HGDIOBJ old = SelectObject(mdc, bmp);
    const bool okBlt = BitBlt(mdc, 0, 0, w, h, sdc, r.left, r.top, SRCCOPY | CAPTUREBLT) != FALSE;
    GdiFlush();
    SelectObject(mdc, old);
    DeleteDC(mdc);
    ReleaseDC(nullptr, sdc);

    if (!okBlt) { DeleteObject(bmp); return false; }

    if (toFile) {
        const std::wstring dst = OrbitCaptureFolder() + L"\\" + OrbitCaptureName();
        if (OrbitSaveBitmapPng(bmp, dst)) outPath = dst;
    }
    if (toClipboard && OpenClipboard(ownerWnd)) {
        EmptyClipboard();
        copied = SetClipboardData(CF_BITMAP, bmp) != nullptr;   // the clipboard owns the bitmap when this succeeds
        CloseClipboard();
    }
    if (!copied) DeleteObject(bmp);
    return copied || !outPath.empty();
}

class OrbitRegionOverlay {
public:
    using DoneCb = std::function<void(bool copied, const std::wstring& savedPath)>;

    static OrbitRegionOverlay& Get() { static OrbitRegionOverlay o; return o; }

    void Start(HINSTANCE inst, HWND owner, bool saveFile, DoneCb cb) {
        if (hwnd_) return;
        inst_ = inst;
        owner_ = owner;
        saveFile_ = saveFile;
        cb_ = std::move(cb);
        vx_ = GetSystemMetrics(SM_XVIRTUALSCREEN);
        vy_ = GetSystemMetrics(SM_YVIRTUALSCREEN);
        vw_ = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        vh_ = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        if (vw_ <= 0 || vh_ <= 0) return;

        // Snapshot the virtual desktop before showing the dimmed overlay so the frozen screen is clean
        HDC sdc = GetDC(nullptr);
        snapDc_ = CreateCompatibleDC(sdc);
        snapBmp_ = CreateCompatibleBitmap(sdc, vw_, vh_);
        snapOld_ = SelectObject(snapDc_, snapBmp_);
        BitBlt(snapDc_, 0, 0, vw_, vh_, sdc, vx_, vy_, SRCCOPY | CAPTUREBLT);
        ReleaseDC(nullptr, sdc);

        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc = WndProc;
        wc.hInstance = inst_;
        wc.lpszClassName = L"AnkhCoreRegionCapture";
        wc.hCursor = LoadCursorW(nullptr, IDC_CROSS);
        RegisterClassExW(&wc);

        dragging_ = false;
        hasSel_ = false;
        hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"AnkhCoreRegionCapture", L"Region Capture",
                                WS_POPUP | WS_VISIBLE, vx_, vy_, vw_, vh_, nullptr, nullptr, inst_, this);
        SetForegroundWindow(hwnd_);
        SetFocus(hwnd_);
    }

private:
    OrbitRegionOverlay() = default;

    RECT SelRectScreen() const {
        const int x0 = std::min(p0_.x, p1_.x), y0 = std::min(p0_.y, p1_.y);
        const int x1 = std::max(p0_.x, p1_.x), y1 = std::max(p0_.y, p1_.y);
        return {vx_ + x0, vy_ + y0, vx_ + x1, vy_ + y1};
    }

    void Finish(bool confirm) {
        RECT r{};
        if (confirm && hasSel_) r = SelRectScreen();
        HWND h = hwnd_;
        hwnd_ = nullptr;
        if (h) DestroyWindow(h);

        bool copied = false;
        std::wstring saved;
        if (confirm && (r.right - r.left) >= 4 && (r.bottom - r.top) >= 4) {
            // Crop directly from snapDc_ so no overlay artifacts appear
            const int w = r.right - r.left, hgt = r.bottom - r.top;
            HDC sdc = GetDC(nullptr);
            HDC mdc = CreateCompatibleDC(sdc);
            HBITMAP outBmp = CreateCompatibleBitmap(sdc, w, hgt);
            HGDIOBJ oldOut = SelectObject(mdc, outBmp);
            BitBlt(mdc, 0, 0, w, hgt, snapDc_, r.left - vx_, r.top - vy_, SRCCOPY);
            SelectObject(mdc, oldOut);
            DeleteDC(mdc);
            ReleaseDC(nullptr, sdc);

            if (saveFile_) {
                const std::wstring dst = OrbitCaptureFolder() + L"\\" + OrbitCaptureName();
                if (OrbitSaveBitmapPng(outBmp, dst)) saved = dst;
            }
            if (OpenClipboard(owner_)) {
                EmptyClipboard();
                copied = SetClipboardData(CF_BITMAP, outBmp) != nullptr;
                CloseClipboard();
            }
            if (!copied) DeleteObject(outBmp);
        }

        if (snapDc_ && snapOld_) { SelectObject(snapDc_, snapOld_); snapOld_ = nullptr; }
        if (snapBmp_) { DeleteObject(snapBmp_); snapBmp_ = nullptr; }
        if (snapDc_) { DeleteDC(snapDc_); snapDc_ = nullptr; }
        const bool wanted = confirm && (r.right - r.left) >= 4 && (r.bottom - r.top) >= 4;   // a cancelled selection says nothing
        if (cb_) { auto done = std::move(cb_); cb_ = nullptr; if (wanted) done(copied, saved); }
    }

    static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
        auto* self = reinterpret_cast<OrbitRegionOverlay*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (m == WM_CREATE) {
            self = reinterpret_cast<OrbitRegionOverlay*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            return 0;
        }
        if (!self) return DefWindowProcW(h, m, wp, lp);

        switch (m) {
            case WM_LBUTTONDOWN:
                self->dragging_ = true;
                self->hasSel_ = true;
                self->p0_ = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                self->p1_ = self->p0_;
                SetCapture(h);
                InvalidateRect(h, nullptr, FALSE);
                return 0;
            case WM_MOUSEMOVE:
                if (self->dragging_) {
                    self->p1_ = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                    InvalidateRect(h, nullptr, FALSE);
                }
                return 0;
            case WM_LBUTTONUP:
                if (self->dragging_) {
                    self->dragging_ = false;
                    ReleaseCapture();
                    self->p1_ = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                    self->Finish(true);
                }
                return 0;
            case WM_RBUTTONDOWN:
                self->Finish(false);
                return 0;
            case WM_KEYDOWN:
                if (wp == VK_ESCAPE) { self->Finish(false); return 0; }
                if (wp == VK_RETURN && self->hasSel_) { self->Finish(true); return 0; }
                return 0;
            case WM_PAINT: {
                PAINTSTRUCT ps{};
                HDC dc = BeginPaint(h, &ps);
                HDC buf = CreateCompatibleDC(dc);
                HBITMAP bb = CreateCompatibleBitmap(dc, self->vw_, self->vh_);
                HGDIOBJ oldBb = SelectObject(buf, bb);

                // Draw frozen desktop + 45% dark dim
                BitBlt(buf, 0, 0, self->vw_, self->vh_, self->snapDc_, 0, 0, SRCCOPY);
                HDC dimDc = CreateCompatibleDC(dc);
                HBITMAP dimBmp = CreateCompatibleBitmap(dc, 1, 1);
                HGDIOBJ oldDim = SelectObject(dimDc, dimBmp);
                SetPixel(dimDc, 0, 0, RGB(10, 12, 16));
                BLENDFUNCTION bf{AC_SRC_OVER, 0, 125, 0};
                AlphaBlend(buf, 0, 0, self->vw_, self->vh_, dimDc, 0, 0, 1, 1, bf);
                SelectObject(dimDc, oldDim);
                DeleteObject(dimBmp);
                DeleteDC(dimDc);

                const wchar_t* hint = self->saveFile_
                    ? L" Drag to capture & save PNG + clipboard  |  Esc or Right-click to cancel "
                    : L" Drag to snip & copy directly to clipboard  |  Esc or Right-click to cancel ";
                SetBkColor(buf, RGB(18, 20, 26));
                SetTextColor(buf, RGB(235, 191, 76));
                TextOutW(buf, 18, 14, hint, static_cast<int>(wcslen(hint)));

                if (self->hasSel_) {
                    const int x0 = std::min(self->p0_.x, self->p1_.x), y0 = std::min(self->p0_.y, self->p1_.y);
                    const int x1 = std::max(self->p0_.x, self->p1_.x), y1 = std::max(self->p0_.y, self->p1_.y);
                    const int rw = x1 - x0, rh = y1 - y0;
                    if (rw > 0 && rh > 0) {
                        BitBlt(buf, x0, y0, rw, rh, self->snapDc_, x0, y0, SRCCOPY);
                        HPEN pen = CreatePen(PS_SOLID, 2, RGB(235, 191, 76));
                        HGDIOBJ op = SelectObject(buf, pen);
                        HGDIOBJ ob = SelectObject(buf, GetStockObject(NULL_BRUSH));
                        Rectangle(buf, x0, y0, x1, y1);
                        SelectObject(buf, ob);
                        SelectObject(buf, op);
                        DeleteObject(pen);

                        wchar_t txt[64]{};
                        swprintf(txt, 64, L" %d \x00D7 %d px ", rw, rh);
                        SetBkColor(buf, RGB(18, 20, 26));
                        SetTextColor(buf, RGB(235, 191, 76));
                        const int ty = (y0 >= 28) ? y0 - 24 : y1 + 6;
                        TextOutW(buf, x0, ty, txt, static_cast<int>(wcslen(txt)));
                    }
                }
                BitBlt(dc, 0, 0, self->vw_, self->vh_, buf, 0, 0, SRCCOPY);
                SelectObject(buf, oldBb);
                DeleteObject(bb);
                DeleteDC(buf);
                EndPaint(h, &ps);
                return 0;
            }
        }
        return DefWindowProcW(h, m, wp, lp);
    }

    HINSTANCE inst_ = nullptr;
    HWND owner_ = nullptr;
    HWND hwnd_ = nullptr;
    HDC snapDc_ = nullptr;
    HBITMAP snapBmp_ = nullptr;
    HGDIOBJ snapOld_ = nullptr;
    int vx_ = 0, vy_ = 0, vw_ = 0, vh_ = 0;
    POINT p0_{}, p1_{};
    bool dragging_ = false, hasSel_ = false, saveFile_ = true;
    DoneCb cb_;
};

}  // namespace ak
