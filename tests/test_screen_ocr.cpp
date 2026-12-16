#include <cstdio>
#include "../src/eng_screen_ocr.h"

// Draws a line of text into a picture and reads it back.
int main() {
    const int w = 800, h = 160;
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
    void* bits = nullptr;
    HDC mem = CreateCompatibleDC(nullptr);
    HBITMAP dib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    SelectObject(mem, dib);
    RECT r{0, 0, w, h};
    FillRect(mem, &r, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    HFONT f = CreateFontW(64, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    SelectObject(mem, f);
    DrawTextW(mem, L"AnkhCore reads this", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    GdiFlush();
    const std::vector<uint8_t> px(static_cast<uint8_t*>(bits), static_cast<uint8_t*>(bits) + w * h * 4);
    std::wstring text;
    if (!ak::OcrBgra(px, w, h, text)) { printf("FAIL: no OCR language on this PC\n"); return 1; }
    if (text.find(L"reads this") == std::wstring::npos) { printf("FAIL: read \"%ls\"\n", text.c_str()); return 1; }
    std::vector<uint8_t> shot; int sw = 0, sh = 0;
    if (!ak::OcrCaptureMonitor(shot, sw, sh) || sw <= 0 || shot.size() != static_cast<size_t>(sw) * sh * 4) { printf("FAIL: capture\n"); return 1; }
    printf("OK\n");
    return 0;
}
