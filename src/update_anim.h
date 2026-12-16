// update_anim.h - 4.0.1.2 (owner): while AnkhCore updates, the opening plays with a middle step: the first logo turns into
// the update sign, and the update sign turns into Anubis. Both pictures are the project's own; the update sign is Windows'
// own icon-font symbol, nothing is drawn by hand. Used by Setup's update window and by the application's update page.
// Include after setup_intro.h.
#pragma once

constexpr float kUpdAnimPeriod = 5.8f, kUpdAnimSwap = 2.9f;

inline Px UpdateGlyphPx(int box) {
    Px out; if (box < 16) return out;
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = box; bi.bmiHeader.biHeight = -box; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr; HDC dc = CreateCompatibleDC(nullptr); HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp) { DeleteDC(dc); return out; }
    HGDIOBJ old = SelectObject(dc, bmp);
    memset(bits, 0, static_cast<size_t>(box) * box * 4);
    HFONT f = CreateFontW(-box * 70 / 100, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe MDL2 Assets");
    HGDIOBJ of = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
    RECT r{0, 0, box, box};
    DrawTextW(dc, L"\xE895", 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    GdiFlush();
    out.w = out.h = box; out.p.assign(static_cast<size_t>(box) * box, 0u);
    const uint32_t* s = static_cast<const uint32_t*>(bits);
    for (size_t i = 0; i < out.p.size(); ++i) {
        const uint32_t a = (s[i] >> 8) & 255;   // white on black: the green channel is the coverage
        out.p[i] = (a << 24) | ((0xBC * a / 255) << 8) | (0x70 * a / 255 << 16) | (0xFF * a / 255);
    }
    SelectObject(dc, of); DeleteObject(f); SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc);
    return out;
}

class UpdateAnim {
public:
    bool Load(int w, int h, float scale) {
        const Px sign = UpdateGlyphPx(static_cast<int>(410 * scale));
        return !sign.p.empty() && toSign_.LoadWith(w, h, scale, nullptr, &sign) && toAnubis_.LoadWith(w, h, scale, &sign, nullptr);
    }
    // t in seconds, repeating.
    void Frame(std::vector<uint32_t>& out, float t) const {
        const float u = std::fmod(t < 0.f ? 0.f : t, kUpdAnimPeriod);
        if (u < kUpdAnimSwap) toSign_.Frame(out, u);
        else toAnubis_.Frame(out, u - kUpdAnimSwap + 1.05f);
    }
private:
    SetupIntro toSign_, toAnubis_;
};
