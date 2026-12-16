// eng_screen_ocr.h - Round 4 K4: text in a picture, read on this PC by Windows' own OCR. Nothing is saved or sent.
#pragma once
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Storage.Streams.h>
#include <windows.h>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>
#pragma comment(lib, "windowsapp.lib")

namespace ak {

// `bgra` is top-down, 4 bytes a pixel. False: this PC has no OCR language, or the reading failed.
inline bool OcrBgra(const std::vector<uint8_t>& bgra, int width, int height, std::wstring& text) {
    bool ok = false;
    // its own thread: waiting for the answer is not allowed on a window's thread
    std::thread([&] {
        try {
            winrt::init_apartment(winrt::apartment_type::multi_threaded);
            {
                using namespace winrt::Windows;
                auto engine = Media::Ocr::OcrEngine::TryCreateFromUserProfileLanguages();
                if (engine) {
                    Storage::Streams::DataWriter w;
                    w.WriteBytes(winrt::array_view<const uint8_t>(bgra.data(), bgra.data() + bgra.size()));
                    auto bmp = Graphics::Imaging::SoftwareBitmap::CreateCopyFromBuffer(
                        w.DetachBuffer(), Graphics::Imaging::BitmapPixelFormat::Bgra8, width, height);
                    auto result = engine.RecognizeAsync(bmp).get();
                    for (auto const& line : result.Lines()) { text += line.Text(); text += L"\n"; }
                    ok = true;
                }
            }
            winrt::uninit_apartment();
        } catch (...) { ok = false; }
    }).join();
    return ok;
}

// The monitor under the pointer, shrunk when it is larger than the reader takes.
inline bool OcrCaptureMonitor(std::vector<uint8_t>& bgra, int& width, int& height) {
    POINT p{}; GetCursorPos(&p);
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTOPRIMARY), &mi)) return false;
    const int sw = mi.rcMonitor.right - mi.rcMonitor.left, sh = mi.rcMonitor.bottom - mi.rcMonitor.top;
    const double k = std::min(1.0, 2600.0 / std::max(sw, sh));
    width = static_cast<int>(sw * k); height = static_cast<int>(sh * k);
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB};
    void* bits = nullptr;
    HDC screen = GetDC(nullptr), mem = CreateCompatibleDC(screen);
    HBITMAP dib = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    bool ok = false;
    if (dib && mem) {
        const HGDIOBJ old = SelectObject(mem, dib);
        SetStretchBltMode(mem, HALFTONE); SetBrushOrgEx(mem, 0, 0, nullptr);
        ok = StretchBlt(mem, 0, 0, width, height, screen, mi.rcMonitor.left, mi.rcMonitor.top, sw, sh, SRCCOPY | CAPTUREBLT) != 0;
        GdiFlush();
        if (ok) bgra.assign(static_cast<uint8_t*>(bits), static_cast<uint8_t*>(bits) + static_cast<size_t>(width) * height * 4);
        SelectObject(mem, old);
    }
    if (dib) DeleteObject(dib);
    if (mem) DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    return ok;
}

} // namespace ak
