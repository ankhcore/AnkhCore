// AnkhCore 3.1.0 - the opening of the installer (owner brief 2026-11-28): BGLOGO appears, a glitch turns it into INTRO (the lines of the first logo
// break into points that travel to the lines of the second), and a second glitch reveals the Setup window. Both pictures are the project's own files,
// shown as they are. Not a standalone header: setup.cpp includes it after InstallerAurora().
// A frame is a pure function of the time, so the test build can write chosen frames to files.
#pragma once

constexpr float kIntroIn = 0.45f, kIntroMorphFrom = 1.30f, kIntroMorphTo = 2.70f, kIntroMinTime = 3.60f, kIntroRevealTime = 0.60f;

class SetupIntro {
public:
    // backdrop: the window behind the pictures (Setup's aurora); none = transparent, for a picture drawn on a card.
    bool Load(int w, int h, float scale, uint32_t (*backdrop)(int, int, int, int) = nullptr) {
        w_ = w; h_ = h; scale_ = scale;
        const int box = static_cast<int>(410 * scale);
        const Image32 a = LoadImageRes(L"BGLOGO", box, box), b = LoadImageRes(L"INTRO", box, box);
        first_ = ToPixels(a); second_ = ToPixels(b);   // premultiplied
        if (a.bmp) DeleteObject(a.bmp);
        if (b.bmp) DeleteObject(b.bmp);
        if (first_.p.empty() || second_.p.empty() || w <= 0 || h <= 0) return false;
        base_.assign(static_cast<size_t>(w) * h, 0u);
        if (backdrop) for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) base_[static_cast<size_t>(y) * w + x] = Premul(backdrop(x, y, w, h), 191);   // 75 %, like the Setup window
        BuildPoints();
        return true;
    }
    // 4.0.1.2: the same opening between two other pictures (nullptr: the usual one of that side). Used by the update animation.
    bool LoadWith(int w, int h, float scale, const Px* from, const Px* to) {
        if (!Load(w, h, scale)) return false;
        if (from) first_ = *from;
        if (to) second_ = *to;
        BuildPoints();
        return true;
    }
    const Px& Second() const { return second_; }

    // The opening at time t (seconds): BGLOGO, the morph, then INTRO holding.
    void Frame(std::vector<uint32_t>& out, float t) const {
        out = base_;
        const float m = Ease(Clamp01((t - kIntroMorphFrom) / (kIntroMorphTo - kIntroMorphFrom)));
        const float inA = Ease(Clamp01(t / kIntroIn));
        if (m < 0.55f) Picture(out, first_, inA * (1.f - Clamp01(m / 0.55f)));
        if (m > 0.55f) { const float a = Clamp01((m - 0.55f) / 0.45f); Glow(out, a); Picture(out, second_, a); }
        if (m > 0.f && m < 1.f) Points(out, m);
        float glitch = 0.f;
        if (t > 1.02f && t < 1.14f) glitch = 0.35f;                                    // a first twitch
        // the morph is torn only where it starts and where it lands; in between the lines are seen travelling
        if (m > 0.f && m < 1.f) glitch = std::max(glitch, std::max(Pulse(m, 0.05f, 0.14f), Pulse(m, 0.93f, 0.12f)));
        if (t > 2.98f && t < 3.06f) glitch = 0.25f;
        if (glitch > 0.01f) Glitch(out, glitch, static_cast<uint32_t>(t * 30.f) + 7u);
    }

    // The way out, p = 0..1: INTRO tears apart and the Setup window's own first frame comes through.
    void Reveal(std::vector<uint32_t>& out, float p, const std::vector<uint32_t>& setup) const {
        Frame(out, kIntroMinTime + 1.f);
        if (setup.size() != out.size()) return;
        const uint32_t seed = static_cast<uint32_t>(p * 28.f) + 101u;
        uint32_t r = seed * 2654435761u;
        for (int y = 0; y < h_;) {
            r = Next(r);
            const int band = std::max(2, static_cast<int>((4 + r % 34) * scale_));
            r = Next(r);
            if ((r % 1000) / 1000.f < Ease(p)) for (int yy = y; yy < std::min(h_, y + band); ++yy) memcpy(&out[static_cast<size_t>(yy) * w_], &setup[static_cast<size_t>(yy) * w_], static_cast<size_t>(w_) * 4);
            y += band;
        }
        const float g = std::sin(Clamp01(p) * 3.14159f);
        if (g > 0.01f) Glitch(out, g, seed);
        if (p >= 0.999f) out = setup;
    }

private:
    struct Pt { float x0, y0, x1, y1, delay, bend; };
    int w_ = 0, h_ = 0; float scale_ = 1.f;
    Px first_, second_;
    std::vector<uint32_t> base_;
    std::vector<Pt> pts_;

    static float Clamp01(float v) { return std::min(1.f, std::max(0.f, v)); }
    static float Pulse(float v, float at, float half) { return Clamp01(1.f - std::fabs(v - at) / half); }
    static float Ease(float v) { return v < 0.5f ? 4.f * v * v * v : 1.f - std::pow(-2.f * v + 2.f, 3.f) / 2.f; }
    static uint32_t Next(uint32_t r) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r ? r : 0x9E3779B9u; }
    static uint32_t Premul(uint32_t rgb, uint32_t a) {
        return (a << 24) | ((((rgb >> 16) & 0xFF) * a / 255) << 16) | ((((rgb >> 8) & 0xFF) * a / 255) << 8) | ((rgb & 0xFF) * a / 255);
    }
    static uint32_t Over(uint32_t dst, uint32_t src, uint32_t k) {   // premultiplied src, scaled by k (0..255), over premultiplied dst
        const uint32_t sa = (src >> 24) * k / 255;
        if (!sa) return dst;
        uint32_t out = 0;
        for (int shift = 0; shift <= 24; shift += 8) {
            const uint32_t s = ((src >> shift) & 0xFF) * k / 255, d = (dst >> shift) & 0xFF;
            out |= std::min(255u, s + d * (255 - sa) / 255) << shift;
        }
        return out;
    }
    int Left(const Px& art) const { return (w_ - art.w) / 2; }
    int Top(const Px& art) const { return (h_ - art.h) / 2; }
    void Picture(std::vector<uint32_t>& out, const Px& art, float alpha) const {
        const uint32_t k = static_cast<uint32_t>(Clamp01(alpha) * 255.f);
        if (!k) return;
        const int ox = Left(art), oy = Top(art);
        for (int y = 0; y < art.h; ++y) for (int x = 0; x < art.w; ++x) {
            const int dx = ox + x, dy = oy + y;
            if (dx < 0 || dy < 0 || dx >= w_ || dy >= h_) continue;
            uint32_t& d = out[static_cast<size_t>(dy) * w_ + dx];
            d = Over(d, art.p[static_cast<size_t>(y) * art.w + x], k);
        }
    }
    // INTRO is a black figure: a soft light behind it keeps it readable on the dark window.
    void Glow(std::vector<uint32_t>& out, float alpha) const {
        const float cx = w_ / 2.f, cy = h_ / 2.f, rad = 265.f * scale_;
        for (int y = std::max(0, static_cast<int>(cy - rad)); y < std::min(h_, static_cast<int>(cy + rad)); ++y)
            for (int x = std::max(0, static_cast<int>(cx - rad)); x < std::min(w_, static_cast<int>(cx + rad)); ++x) {
                const float d = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy)) / rad;
                if (d >= 1.f) continue;
                const float f = (1.f - d * d);
                uint32_t& p = out[static_cast<size_t>(y) * w_ + x];
                p = Over(p, Premul(0x4FA8E8u, static_cast<uint32_t>(170.f * f)), static_cast<uint32_t>(Clamp01(alpha) * 255.f));
            }
    }
    // Pixels that make the lines of a picture, in screen coordinates, ordered by angle around the centre so that neighbours travel together.
    std::vector<std::pair<float, float>> Lines(const Px& art, bool brightOnly, size_t want) const {
        std::vector<std::pair<float, float>> all;
        const int ox = Left(art), oy = Top(art);
        for (int y = 0; y < art.h; ++y) for (int x = 0; x < art.w; ++x) {
            const uint32_t p = art.p[static_cast<size_t>(y) * art.w + x];
            if ((p >> 24) < 150) continue;
            if (brightOnly && (((p >> 16) & 0xFF) + ((p >> 8) & 0xFF) + (p & 0xFF)) < 3 * 150) continue;
            all.push_back({static_cast<float>(ox + x), static_cast<float>(oy + y)});
        }
        std::vector<std::pair<float, float>> out;
        if (all.empty()) return out;
        uint32_t r = 0x12345678u;
        for (size_t i = 0; i < want; ++i) { r = Next(r); out.push_back(all[r % all.size()]); }
        const float cx = w_ / 2.f, cy = h_ / 2.f;
        std::sort(out.begin(), out.end(), [cx, cy](const auto& a, const auto& b) {
            const float aa = std::atan2(a.second - cy, a.first - cx), bb = std::atan2(b.second - cy, b.first - cx);
            return aa != bb ? aa < bb : (a.first - cx) * (a.first - cx) + (a.second - cy) * (a.second - cy) < (b.first - cx) * (b.first - cx) + (b.second - cy) * (b.second - cy);
        });
        return out;
    }
    void BuildPoints() {
        constexpr size_t kPoints = 5200;
        const auto a = Lines(first_, false, kPoints);
        auto b = Lines(second_, true, kPoints);                 // the white outlines of INTRO
        if (b.size() < kPoints) b = Lines(second_, false, kPoints);
        pts_.clear();
        uint32_t r = 0xA5A5F00Du;
        for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
            r = Next(r); const float delay = (r % 1000) / 1000.f * 0.16f;
            r = Next(r); const float bend = (14.f + (r % 1000) / 1000.f * 8.f) * scale_;   // one gentle common swirl
            pts_.push_back({a[i].first, a[i].second, b[i].first, b[i].second, delay, bend});
        }
    }
    void Points(std::vector<uint32_t>& out, float m) const {
        const float fade = Clamp01(m / 0.12f) * (1.f - Clamp01((m - 0.86f) / 0.14f));
        for (const auto& p : pts_) {
            const float u = Ease(Clamp01((m - p.delay) / (1.f - 0.16f)));
            const float swing = std::sin(u * 3.14159f) * p.bend;
            const int x = static_cast<int>(p.x0 + (p.x1 - p.x0) * u + swing), y = static_cast<int>(p.y0 + (p.y1 - p.y0) * u - swing * 0.45f);
            if (x < 0 || y < 0 || x >= w_ - 1 || y >= h_ - 1) continue;
            const uint32_t col = Premul(u < 0.5f ? 0xE8F6FFu : 0x8CD2FFu, static_cast<uint32_t>(235.f * fade));
            for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) { uint32_t& d = out[static_cast<size_t>(y + j) * w_ + x + i]; d = Over(d, col, 255); }
        }
    }
    // Torn bands, split colour channels, scan lines and a few light bars.
    void Glitch(std::vector<uint32_t>& f, float g, uint32_t seed) const {
        const std::vector<uint32_t> src = f;
        uint32_t r = seed * 2246822519u + 1u;
        for (int y = 0; y < h_;) {
            r = Next(r); const int band = std::max(2, static_cast<int>((3 + r % 26) * scale_));
            r = Next(r); const bool torn = (r % 100) < static_cast<uint32_t>(16 + 34 * g);
            r = Next(r); const int shift = torn ? static_cast<int>((static_cast<int>(r % 141) - 70) * g * scale_) : 0;
            const int split = static_cast<int>((torn ? 11.f : 3.f) * g * scale_);
            for (int yy = y; yy < std::min(h_, y + band); ++yy) {
                const uint32_t* s = &src[static_cast<size_t>(yy) * w_];
                uint32_t* d = &f[static_cast<size_t>(yy) * w_];
                for (int x = 0; x < w_; ++x) {
                    auto at = [&](int v) { return s[std::min(w_ - 1, std::max(0, v))]; };
                    const uint32_t mid = at(x - shift), red = at(x - shift - split), blue = at(x - shift + split);
                    uint32_t px = (std::max({mid >> 24, red >> 24, blue >> 24}) << 24) | (red & 0x00FF0000u) | (mid & 0x0000FF00u) | (blue & 0x000000FFu);
                    if (yy % 3 == 0) px = (px & 0xFF000000u) | ((((px & 0x00FEFEFEu) >> 1) + ((px & 0x00FCFCFCu) >> 2)) & 0x00FFFFFFu);
                    d[x] = px;
                }
            }
            y += band;
        }
        for (int i = 0; i < static_cast<int>(5 * g); ++i) {
            r = Next(r); const int y = static_cast<int>(r % h_);
            r = Next(r); const int x = static_cast<int>(r % w_);
            r = Next(r); const int len = static_cast<int>((40 + r % 260) * scale_);
            for (int yy = y; yy < std::min(h_, y + 2); ++yy) for (int xx = x; xx < std::min(w_, x + len); ++xx) { uint32_t& d = f[static_cast<size_t>(yy) * w_ + xx]; d = Over(d, Premul(0x70BCFFu, 190), static_cast<uint32_t>(255 * g)); }
        }
    }
};

#ifndef ANKH_INTRO_ART_ONLY   // the application uses the pictures and their motion, not Setup's own window
// The window that plays the opening: a borderless per-pixel window over the place where Setup will open. A click or a key skips to the end.
class SetupIntroWindow {
public:
    ~SetupIntroWindow() { Close(); }
    bool Open(HINSTANCE inst, int x, int y, int w, int h, float scale) {
        BOOL anim = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim, 0);
        if (!anim || !art_.Load(w, h, scale, InstallerAurora)) return false;                            // "show animations" off in Windows: no opening
        static const wchar_t* cls = L"AnkhCoreSetupIntro";
        WNDCLASSEXW wc{sizeof(wc)}; wc.lpfnWndProc = Proc; wc.hInstance = inst; wc.lpszClassName = cls; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        RegisterClassExW(&wc);
        x_ = x; y_ = y; w_ = w; h_ = h;
        wnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_APPWINDOW, cls, L"AnkhCore Installer", WS_POPUP, x, y, w, h, nullptr, nullptr, inst, nullptr);
        if (!wnd_) return false;
        SetWindowLongPtrW(wnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        HDC screen = GetDC(nullptr);
        dc_ = CreateCompatibleDC(screen);
        BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        bmp_ = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits_), nullptr, 0);
        ReleaseDC(nullptr, screen);
        if (!bmp_ || !bits_) { Close(); return false; }
        old_ = SelectObject(dc_, bmp_);
        art_.Frame(frame_, 0.f); Show();
        ShowWindow(wnd_, SW_SHOW); SetForegroundWindow(wnd_);
        start_ = GetTickCount64();
        return true;
    }
    // Plays until the opening has had its time and `ready` says the preparation is done: INTRO holds while it works, with the current step under it.
    void Play(const std::function<bool()>& ready, const std::function<std::wstring()>& status = {}) {
        if (!wnd_) { while (!ready()) { Pump(); Sleep(30); } return; }
        for (;;) {
            const float t = (GetTickCount64() - start_) / 1000.f;
            const bool done = ready();
            if (done && (skip_ || t >= kIntroMinTime)) break;
            art_.Frame(frame_, skip_ ? kIntroMinTime : t);
            if (!done && status && (skip_ || t >= kIntroMinTime)) Caption(status());
            Show();
            Pump(); Sleep(14);
        }
    }
    void Reveal(const std::vector<uint32_t>& setup) {
        if (!wnd_ || skip_) return;
        const ULONGLONG from = GetTickCount64();
        for (;;) {
            const float p = (GetTickCount64() - from) / 1000.f / kIntroRevealTime;
            art_.Reveal(frame_, std::min(1.f, p), setup); Show();
            Pump(); Sleep(14);
            if (p >= 1.f || skip_) break;
        }
    }
    bool Active() const { return wnd_ != nullptr; }
    void Close() {
        if (dc_) { if (old_) SelectObject(dc_, old_); DeleteDC(dc_); dc_ = nullptr; }
        if (bmp_) { DeleteObject(bmp_); bmp_ = nullptr; }
        if (wnd_) { DestroyWindow(wnd_); wnd_ = nullptr; }
    }

private:
    SetupIntro art_;
    HWND wnd_ = nullptr; HDC dc_ = nullptr; HBITMAP bmp_ = nullptr; HGDIOBJ old_ = nullptr; uint32_t* bits_ = nullptr;
    int x_ = 0, y_ = 0, w_ = 0, h_ = 0; ULONGLONG start_ = 0; bool skip_ = false;
    std::vector<uint32_t> frame_;
    std::wstring captionText_; std::vector<uint8_t> captionMask_;
    // White text under the picture. GDI drops the alpha channel, so the text is drawn alone and its brightness is blended in.
    void Caption(const std::wstring& text) {
        const int ch = static_cast<int>(34 * h_ / 620);
        if (text != captionText_ || captionMask_.size() != static_cast<size_t>(w_) * ch) {
            captionText_ = text; captionMask_.assign(static_cast<size_t>(w_) * ch, 0);
            HDC dc = CreateCompatibleDC(nullptr);
            BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = w_; bi.bmiHeader.biHeight = -ch; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
            uint32_t* px = nullptr; HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, reinterpret_cast<void**>(&px), nullptr, 0);
            if (bm) {
                HGDIOBJ o = SelectObject(dc, bm);
                HFONT font = CreateFontW(-ch / 2, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
                HGDIOBJ of = SelectObject(dc, font);
                SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
                RECT rc{0, 0, w_, ch}; DrawTextW(dc, text.c_str(), -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                GdiFlush();
                for (size_t i = 0; i < captionMask_.size(); ++i) captionMask_[i] = static_cast<uint8_t>((px[i] >> 8) & 0xFF);
                SelectObject(dc, of); DeleteObject(font); SelectObject(dc, o); DeleteObject(bm);
            }
            DeleteDC(dc);
        }
        const int top = h_ - ch - ch / 2;
        for (int y = 0; y < ch && top + y < h_; ++y) for (int x = 0; x < w_; ++x) {
            const uint32_t a = captionMask_[static_cast<size_t>(y) * w_ + x];
            if (!a) continue;
            uint32_t& d = frame_[static_cast<size_t>(top + y) * w_ + x];
            uint32_t px = 0;
            for (int shift = 0; shift <= 24; shift += 8) px |= std::min(255u, a + ((d >> shift) & 0xFF) * (255 - a) / 255) << shift;
            d = px;
        }
    }
    static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        auto* self = reinterpret_cast<SetupIntroWindow*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (self && (m == WM_LBUTTONDOWN || m == WM_KEYDOWN)) { self->skip_ = true; return 0; }
        if (m == WM_CLOSE) { if (self) self->skip_ = true; return 0; }
        return DefWindowProcW(h, m, w, l);
    }
    static void Pump() { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }
    void Show() {
        if (frame_.size() != static_cast<size_t>(w_) * h_) return;
        memcpy(bits_, frame_.data(), frame_.size() * 4);
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        POINT dst{x_, y_}, src{0, 0}; SIZE sz{w_, h_};
        UpdateLayeredWindow(wnd_, nullptr, &dst, &sz, dc_, &src, 0, &bf, ULW_ALPHA);
    }
};
#endif   // ANKH_INTRO_ART_ONLY
