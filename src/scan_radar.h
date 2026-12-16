// scan_radar.h - 3.8.1: what the scan circle shows while a scan runs: a radar sweep, documents that light up as the beam
// passes and are drawn into the middle, and a percentage whose digits roll. The percentage and the count
// under it are the scan's own figures; the drifting document symbols are decoration and name no file. Included from dash_board.h.
#pragma once

float g_scanShown = 0.f;      // the percentage on screen: it chases the real one, never passes it
ULONGLONG g_scanPaintAt = 0;
bool g_scanAnimating = false;

// Chases `target` (the real figure). True while the number is still on its way.
inline bool ScanNumberStep(float target, ULONGLONG now) {
    const float dt = g_scanPaintAt && now > g_scanPaintAt ? std::min(0.1f, (now - g_scanPaintAt) / 1000.f) : 0.016f;
    g_scanPaintAt = now;
    if (target < g_scanShown - 1.f) g_scanShown = 0.f;   // a new scan
    const float gap = target - g_scanShown;
    if (gap <= 0.f) { g_scanShown = target; return false; }
    g_scanShown = std::min(target, g_scanShown + std::max(gap * dt * 4.f, dt * 18.f));
    return g_scanShown < target;
}

// Digits that roll like a meter: the last one turns with the fraction, the others turn as it passes 9.
inline void ScanRollingPercent(Ctx& c, int cx, int cy, float value, COLORREF tone) {
    const int n = static_cast<int>(value);
    const float frac = value - n;
    const int dw = std::max(1, TextWidth(c.dc, L"0", c.u.f.h1)), dh = c.S(34);
    const int count = n >= 100 || (n == 99 && frac > 0) ? 3 : n >= 10 || (n == 9 && frac > 0) ? 2 : 1;
    const int signW = TextWidth(c.dc, L"%", c.u.f.btn) + c.S(3);
    int x = cx - (count * dw + signW) / 2;
    const int clip = PushClip(c.dc, RECT{x - c.S(2), cy - dh / 2, x + count * dw + c.S(2), cy + dh / 2});
    for (int place = count - 1, i = 0; place >= 0; --place, ++i) {
        const int unit = place == 2 ? 100 : place == 1 ? 10 : 1;
        const bool turns = unit == 1 || n % unit == unit - 1;
        const float roll = turns ? frac : 0.f;
        const int digit = (n / unit) % 10, shift = static_cast<int>(roll * dh);
        const bool blank = place > 0 && n < unit;   // no leading zero
        const RECT now{x + i * dw - c.S(3), cy - dh / 2 - shift, x + (i + 1) * dw + c.S(3), cy + dh / 2 - shift};
        if (!blank) Text(c.dc, std::to_wstring(digit), now, c.u.f.h1, tone, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
        if (roll > 0.f) Text(c.dc, std::to_wstring((digit + 1) % 10), RECT{now.left, now.top + dh, now.right, now.bottom + dh}, c.u.f.h1, tone, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    }
    PopClip(c.dc, clip);
    Text(c.dc, L"%", RECT{x + count * dw + c.S(3), cy - c.S(8), x + count * dw + signW + c.S(8), cy + c.S(16)}, c.u.f.btn, tone, DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
}

inline void ScanRadarDraw(Ctx& c, int cx, int cy, int R, const CareView& v, bool haveTotal) {
    const ULONGLONG now = GetTickCount64();
    const RECT disc{cx - R, cy - R, cx + R, cy + R};
    const COLORREF neon = RGB(64, 226, 255), found = RGB(110, 255, 180);   // its own colours: a grey theme accent would hide the sweep
    const int clip = PushRoundClip(c.dc, disc, R * 2);
    const float sweep = static_cast<float>((now % 2400) * 360) / 2400.f;   // degrees, clockwise from the right
    if (c.dc.d2d()) {
        auto* dc = c.dc.d->dc.Get();
        const D2D1_POINT_2F mid = D2D1::Point2F(static_cast<float>(cx), static_cast<float>(cy));
        // 4.0.3.7 (owner): this used to be near-opaque (.94) and read as a solid black disc during a scan; the
        // sweep and documents still read fine much lighter, so the circle now stays glassy/see-through like the
        // rest of the dashboard instead of going flat black.
        dc->FillEllipse(D2D1::Ellipse(mid, static_cast<float>(R), static_cast<float>(R)), c.dc.d->Brush(RGB(4, 14, 26), .32f));
        for (int ring = 1; ring <= 3; ++ring) dc->DrawEllipse(D2D1::Ellipse(mid, R * ring / 3.2f, R * ring / 3.2f), c.dc.d->Brush(neon, .30f), 1.f);
        dc->DrawLine(D2D1::Point2F(mid.x - R, mid.y), D2D1::Point2F(mid.x + R, mid.y), c.dc.d->Brush(neon, .20f), 1.f);
        dc->DrawLine(D2D1::Point2F(mid.x, mid.y - R), D2D1::Point2F(mid.x, mid.y + R), c.dc.d->Brush(neon, .20f), 1.f);
        for (int k = 46; k >= 0; --k) {   // the beam and its fading tail
            const float a = (sweep - k * 1.9f) * 3.14159265f / 180.f;
            const float fade = 1.f - k / 47.f;
            dc->DrawLine(mid, D2D1::Point2F(mid.x + std::cos(a) * R, mid.y + std::sin(a) * R), c.dc.d->Brush(neon, (k == 0 ? 1.f : .52f * fade * fade)), k == 0 ? 2.6f : R * .038f);
        }
    }
    static const wchar_t* const kDocs[6] = {L"\xE8A5", L"\xE8B7", L"\xEB9F", L"\xE8D6", L"\xE943", L"\xE7C3"};
    for (int i = 0; i < 9; ++i) {
        const uint32_t life = 2100 + i * 170;
        const uint32_t turn = static_cast<uint32_t>((now + i * 431) / life);
        const float age = static_cast<float>((now + i * 431) % life) / life;
        const float a = Rand01(turn * 131 + i * 17) * 360.f;
        const float far_ = R * (0.52f + 0.38f * Rand01(turn * 57 + i * 29));
        const float pull = age < .6f ? 0.f : (age - .6f) / .4f;             // read, then drawn into the middle
        const float dist = far_ * (1.f - pull * pull * .85f);
        const float behind = std::fmod(sweep - a + 720.f, 360.f);           // how long ago the beam passed
        const float lit = behind < 110.f ? 1.f - behind / 110.f : 0.f;
        const float seen = std::min(1.f, age * 6.f) * (1.f - pull);
        if (seen <= .05f) continue;
        const int x = cx + static_cast<int>(std::cos(a * 3.14159265f / 180.f) * dist), y = cy + static_cast<int>(std::sin(a * 3.14159265f / 180.f) * dist);
        if (lit > .35f) Halo(c.dc, x, y, c.S(17), found, .70f * lit * seen);
        Text(c.dc, kDocs[(turn + i) % 6], RECT{x - c.S(12), y - c.S(12), x + c.S(12), y + c.S(12)}, c.u.f.icon,
             Mix(RGB(6, 18, 32), lit > .35f ? found : neon, (0.55 + 0.45 * lit) * seen), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    PopClip(c.dc, clip);
    // the figures, on a dark centre so they stay readable over the sweep
    const int hub = std::max(c.S(30), R * 52 / 100);
    if (c.dc.d2d()) {
        const D2D1_POINT_2F mid = D2D1::Point2F(static_cast<float>(cx), static_cast<float>(cy));
        c.dc.d->dc->FillEllipse(D2D1::Ellipse(mid, static_cast<float>(hub), static_cast<float>(hub)), c.dc.d->Brush(RGB(8, 13, 22), .82f));
        c.dc.d->dc->DrawEllipse(D2D1::Ellipse(mid, static_cast<float>(hub), static_cast<float>(hub)), c.dc.d->Brush(neon, .90f), 1.6f);
    }
    if (haveTotal) ScanRollingPercent(c, cx, cy - c.S(7), g_scanShown, RGB(240, 248, 255));
    else Text(c.dc, L"\x2026", RECT{cx - hub, cy - c.S(24), cx + hub, cy + c.S(6)}, c.u.f.h1, RGB(240, 248, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    const std::wstring count = !v.current.empty() ? v.current : std::wstring(L"Scanning");
    Text(c.dc, count, RECT{cx - hub, cy + c.S(11), cx + hub, cy + c.S(28)}, c.u.f.tiny, neon, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

// 3.9.0: the circle once the scan has finished. It no longer sits there as a bare word: a ring closes, a tick (or an exclamation mark when
// something needs attention) is drawn stroke by stroke, and two ripples leave the circle. After about two seconds it rests, still showing
// the result. Returns true while it is moving (the caller asks for the next frame).
ULONGLONG g_scanDoneAt = 0;   // when the radar ended: the animation counts from here (0: it ended long ago, show the resting picture)
inline float ScanEase(float x) { x = std::clamp(x, 0.f, 1.f); return 1.f - (1.f - x) * (1.f - x) * (1.f - x); }
inline bool ScanDoneDraw(Ctx& c, int cx, int cy, int coreR, COLORREF tone, bool good, ULONGLONG age) {
    const float t = age > 60000 ? 9.f : age / 1000.f;
    const int iy = cy - c.S(32), ir = c.S(17);
    const float ring = ScanEase(t / 0.9f), mark = ScanEase((t - 0.35f) / 0.55f);
    Halo(c.dc, cx, iy, c.S(34), tone, .22f * ring);
    for (int k = 0; k < 2; ++k) {   // ripples leaving the circle
        const float rt = t - k * 0.38f;
        if (rt <= 0.f || rt >= 1.4f) continue;
        DashArc(c.dc, static_cast<float>(cx), static_cast<float>(cy), coreR * (0.30f + 0.72f * rt / 1.4f), 0, 360, tone, 1.6f, .42f * (1.f - rt / 1.4f));
    }
    DashArc(c.dc, static_cast<float>(cx), static_cast<float>(iy), static_cast<float>(ir), -90, 360.f * ring, tone, 2.6f, .95f);
    if (c.dc.d2d() && mark > 0.f) {
        auto* dc = c.dc.d->dc.Get();
        auto pt = [&](float x, float y) { return D2D1::Point2F(cx + x * c.S(1), iy + y * c.S(1)); };
        auto seg = [&](D2D1_POINT_2F a, D2D1_POINT_2F b2, float f) {
            if (f <= 0.f) return;
            f = std::min(1.f, f);
            dc->DrawLine(a, D2D1::Point2F(a.x + (b2.x - a.x) * f, a.y + (b2.y - a.y) * f), c.dc.d->Brush(tone, 1.f), c.S(3), c.dc.d->RoundCap());
        };
        if (good) {   // tick: 8.5 + 15.5 units of stroke
            const float len = mark * 24.f;
            seg(pt(-7, 0.5f), pt(-2.5f, 6), len / 8.5f);
            if (len > 8.5f) seg(pt(-2.5f, 6), pt(8, -6), (len - 8.5f) / 15.5f);
        } else {      // exclamation mark: the bar, then the dot
            seg(pt(0, -8), pt(0, 2.5f), mark * 1.4f);
            if (mark > .75f) dc->FillEllipse(D2D1::Ellipse(pt(0, 8), static_cast<float>(c.S(2)), static_cast<float>(c.S(2))), c.dc.d->Brush(tone, 1.f));
        }
    } else if (!c.dc.d2d() && ring > .5f) {
        Text(c.dc, good ? L"\x2713" : L"!", RECT{cx - ir, iy - ir, cx + ir, iy + ir}, c.u.f.h2, tone, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    return t < 1.9f;
}
