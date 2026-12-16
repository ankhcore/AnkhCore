// AnkhCore 2.5 — Blue Acrylic components (redesign §4.2): gauges, graphs, tiles, sliders, state panels.
// They draw on either backend; Direct2D gets the full treatment, GDI (fallback only) a plain equivalent.
#pragma once
#include "ui.h"

namespace ak {

// 270 degree ring with a gradient arc, round caps and a tick every 10%. pct < 0: empty track (no data).
inline void GaugeRing(Dc dc, int cx, int cy, int radius, int thick, double pct, COLORREF color) {
    constexpr float kStart = 135.f * 3.14159265f / 180.f, kSweep = 270.f * 3.14159265f / 180.f;
    if (!dc.d2d()) {
        for (int i = 0; i < 54; ++i) {
            const double a = kStart + kSweep * i / 53.0;
            const bool on = pct >= 0 && i <= pct * 53 / 100.0;
            Line(dc, cx + static_cast<int>(cos(a) * radius), cy + static_cast<int>(sin(a) * radius), cx + static_cast<int>(cos(a) * (radius - thick)), cy + static_cast<int>(sin(a) * (radius - thick)), on ? color : col::track, 2);
        }
        return;
    }
    D2DSurface& s = *dc.d;
    const float r = static_cast<float>(radius) - thick / 2.f, fx = static_cast<float>(cx), fy = static_cast<float>(cy);
    auto arc = [&](float frac, ID2D1Brush* b, float w) {
        if (frac <= 0.001f) return;
        ComPtr<ID2D1PathGeometry> g; ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(s.f->CreatePathGeometry(&g)) || FAILED(g->Open(&sink))) return;
        const float end = kStart + kSweep * frac;
        sink->BeginFigure(D2D1::Point2F(fx + cosf(kStart) * r, fy + sinf(kStart) * r), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(fx + cosf(end) * r, fy + sinf(end) * r), D2D1::SizeF(r, r), 0.f, D2D1_SWEEP_DIRECTION_CLOCKWISE, kSweep * frac > 3.14159265f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
        sink->EndFigure(D2D1_FIGURE_END_OPEN); sink->Close();
        s.dc->DrawGeometry(g.Get(), b, w, s.RoundCap());
    };
    arc(1.f, s.Brush(col::border, .9f), static_cast<float>(thick));
    if (pct > 0) {
        ID2D1Brush* g = s.Gradient(Mix(col::accentDeep, color, .55), 1.f, color, 1.f, D2D1::Point2F(fx - r, fy + r), D2D1::Point2F(fx + r, fy - r));
        arc(static_cast<float>(std::min(pct, 100.0) / 100.0), g ? g : s.Brush(color), static_cast<float>(thick));
    }
    for (int i = 0; i <= 10; ++i) {
        const float a = kStart + kSweep * i / 10.f, r0 = r + thick / 2.f + 2.f, r1 = r0 + 3.f;
        s.dc->DrawLine(D2D1::Point2F(fx + cosf(a) * r0, fy + sinf(a) * r0), D2D1::Point2F(fx + cosf(a) * r1, fy + sinf(a) * r1), s.Brush(col::faint, .55f), 1.f);
    }
}

// Area + line graph. `pts` are heights 0..1, oldest first; NaN = gap (a break, never interpolated).
inline void AreaGraph(Dc dc, const RECT& r, const std::vector<float>& pts, COLORREF color, int lineW, bool area = true) {
    const size_t n = pts.size();
    if (n < 2) return;
    const float w = static_cast<float>(r.right - r.left), h = static_cast<float>(r.bottom - r.top), x0 = static_cast<float>(r.left), bot = static_cast<float>(r.bottom);
    auto X = [&](size_t i) { return x0 + w * i / static_cast<float>(n - 1); };
    auto Y = [&](float v) { return bot - std::clamp(v, 0.f, 1.f) * (h - 2) - 1; };
    if (!dc.d2d()) {
        for (size_t i = 1; i < n; ++i) if (pts[i - 1] == pts[i - 1] && pts[i] == pts[i]) Line(dc, static_cast<int>(X(i - 1)), static_cast<int>(Y(pts[i - 1])), static_cast<int>(X(i)), static_cast<int>(Y(pts[i])), color, lineW);
        return;
    }
    D2DSurface& s = *dc.d;
    for (size_t i = 0; i < n;) {
        if (pts[i] != pts[i]) { ++i; continue; }
        size_t e = i; while (e + 1 < n && pts[e + 1] == pts[e + 1]) ++e;
        if (e > i) {
            auto build = [&](bool closed, ComPtr<ID2D1PathGeometry>& g) {
                ComPtr<ID2D1GeometrySink> sink;
                if (FAILED(s.f->CreatePathGeometry(&g)) || FAILED(g->Open(&sink))) return false;
                sink->BeginFigure(closed ? D2D1::Point2F(X(i), bot) : D2D1::Point2F(X(i), Y(pts[i])), closed ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
                if (closed) sink->AddLine(D2D1::Point2F(X(i), Y(pts[i])));
                if (e - i >= 2) {
                    const float yMin = bot - h + 1.f, yMax = bot - 1.f;
                    for (size_t k = i; k < e; ++k) {
                        const float x1 = X(k), y1 = Y(pts[k]);
                        const float x2 = X(k + 1), y2 = Y(pts[k + 1]);
                        const float x0p = (k > i) ? X(k - 1) : x1, y0p = (k > i) ? Y(pts[k - 1]) : y1;
                        const float x3p = (k + 2 <= e) ? X(k + 2) : x2, y3p = (k + 2 <= e) ? Y(pts[k + 2]) : y2;
                        const float c1x = x1 + (x2 - x0p) / 6.f;
                        const float c1y = std::clamp(y1 + (y2 - y0p) / 6.f, yMin, yMax);
                        const float c2x = x2 - (x3p - x1) / 6.f;
                        const float c2y = std::clamp(y2 - (y3p - y1) / 6.f, yMin, yMax);
                        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c1x, c1y), D2D1::Point2F(c2x, c2y), D2D1::Point2F(x2, y2)));
                    }
                } else {
                    for (size_t k = i + 1; k <= e; ++k) sink->AddLine(D2D1::Point2F(X(k), Y(pts[k])));
                }
                if (closed) sink->AddLine(D2D1::Point2F(X(e), bot));
                sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN); sink->Close();
                return true;
            };
            ComPtr<ID2D1PathGeometry> fill, line;
            if (area && build(true, fill)) if (auto* g = s.Gradient(color, .30f, color, 0.f, D2D1::Point2F(x0, bot - h), D2D1::Point2F(x0, bot))) s.dc->FillGeometry(fill.Get(), g);
            if (build(false, line)) {
                s.dc->DrawGeometry(line.Get(), s.Brush(color, .22f), lineW + 3.f, s.RoundCap());
                s.dc->DrawGeometry(line.Get(), s.Brush(color), static_cast<float>(lineW), s.RoundCap());
            }
        }
        i = e + 1;
    }
}

// Empty, unavailable and error states share one look.
inline void StatePanel(Ctx& c, const wchar_t* glyph, const std::wstring& title, const std::wstring& detail, COLORREF color = col::sub) {
    const int h = c.S(116); RECT r{c.x, c.y, c.x + c.w, c.y + h};
    if (c.Visible(r)) {
        Round(c.dc, r, c.S(28), col::panel, col::border);
        Text(c.dc, glyph, RECT{r.left, r.top + c.S(14), r.right, r.top + c.S(48)}, c.u.f.iconBig, color, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        Text(c.dc, title, RECT{r.left, r.top + c.S(50), r.right, r.top + c.S(74)}, c.u.f.btn, col::text, DT_CENTER | DT_SINGLELINE);
        Text(c.dc, detail, RECT{r.left + c.S(24), r.top + c.S(76), r.right - c.S(24), r.bottom - c.S(8)}, c.u.f.small, col::sub, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    c.y += h + c.S(12);
}
// Loading placeholder: a light sweeping over a glass bar.
inline void Shimmer(Dc dc, const RECT& r, int rad, uint64_t nowMs) {
    Round(dc, r, rad, col::track, col::track);
    if (!dc.d2d()) return;
    const float w = static_cast<float>(r.right - r.left), x = r.left + w * ((nowMs % 1400) / 1400.f) - w * .3f;
    const int clip = PushRoundClip(dc, r, rad);
    if (auto* g = dc.d->Gradient(col::accent, 0.f, col::accent, .28f, D2D1::Point2F(x, 0), D2D1::Point2F(x + w * .3f, 0)))
        dc.d->dc->FillRectangle(D2D1::RectF(x, static_cast<float>(r.top), x + w * .3f, static_cast<float>(r.bottom)), g);
    PopClip(dc, clip);
}

// 2027 Bento Hub Cards: 2-column interactive glass cards with optional live visual preview banner or large KPI readout.
// Adapts automatically to Windows Glass, Neutral Glass, Classic, and Anubis HUD (glowing icon boxes & corner laser frames).
struct BentoCardSpec {
    const wchar_t* icon = nullptr;
    COLORREF iconColor = col::accent;
    std::wstring title, desc, meta, actionLabel = L"Open workspace";
    std::wstring chip;
    COLORREF chipColor = col::ok;
    bool chipDot = true;
    std::wstring kpi, kpiSub;
    COLORREF kpiColor = col::accent;
    std::function<void(Dc, const RECT&)> drawBanner;   // optional visual preview banner at top of card
    std::function<void()> onClick;
};

// 4.1.0.5 (owner): menu icons pop in one after the other when a page opens (like the circles around Scan) and light up under the mouse.
// Returns the icon box shrunk for this moment of its entrance; keeps frames coming until every icon has landed.
inline RECT BentoIconPop(Ctx& c, RECT ib, size_t i, float ht, COLORREF tone) {
    const ULONGLONG now = GetTickCount64();
    float e = g_pageOpenedAt ? std::clamp((static_cast<float>(now - g_pageOpenedAt) - std::min<size_t>(i, 10) * 55.f) / 340.f, 0.f, 1.f) : 1.f;
    if (e < 1.f) g_glowPending = true;
    e = 1.f + 2.6f * std::pow(e - 1.f, 3.f) + 1.6f * std::pow(e - 1.f, 2.f);   // a small overshoot, the same curve as the circles
    const int cxI = (ib.left + ib.right) / 2, cyI = (ib.top + ib.bottom) / 2, half = (ib.right - ib.left) / 2;
    const int h = std::max(1, static_cast<int>(half * std::max(0.f, e)));
    if (ht > .01f && c.dc.d2d()) Halo(c.dc, cxI, cyI, half + c.S(14), tone, .30f * ht);
    return RECT{cxI - h, cyI - h, cxI + h, cyI + h};
}
inline void BentoGrid(Ctx& c, const std::vector<BentoCardSpec>& cards) {
    if (cards.empty()) return;
    bool hasBanner = false;
    for (const auto& card : cards) if (card.drawBanner) { hasBanner = true; break; }
    const ThemeLayout lay = ActiveTheme().layout;
    // Adaptive column count per theme layout:
    // - JarvisHud, AetherTopDock, VersaIsland: 3-column wide grid when width permits (>= 740 DIP)
    // - BehanceExec: 4-column compact grid when cards.size() == 4 and no banner, else 2-column
    // - StandardRail / FuturisticDual: 2-column grid
    int wantCols = 2;
    if ((lay == ThemeLayout::JarvisHud || lay == ThemeLayout::AetherTopDock || lay == ThemeLayout::VersaIsland) && c.w >= c.S(720) && cards.size() >= 3)
        wantCols = (cards.size() == 4 && !hasBanner && lay == ThemeLayout::AetherTopDock && c.w >= c.S(920)) ? 4 : 3;
    else if (lay == ThemeLayout::BehanceExec && cards.size() == 4 && !hasBanner && c.w >= c.S(780))
        wantCols = 4;
    const int cols = c.w < c.S(500) ? 1 : wantCols;
    const int gap = c.S(16);
    const int cw = (c.w - gap * (cols - 1)) / cols;
    const int ch = c.S(hasBanner ? 244 : 164);
    const bool hud = ActiveTheme().isHud;

    for (size_t i = 0; i < cards.size(); ++i) {
        const auto& card = cards[i];
        const int colIdx = static_cast<int>(i % cols);
        const int rowIdx = static_cast<int>(i / cols);
        const int cx = c.x + colIdx * (cw + gap);
        const int cy = c.y + rowIdx * (ch + gap);
        RECT box{cx, cy, cx + cw, cy + ch};
        if (c.Visible(box)) {
            const bool hov = c.Hover(box);
            const float ht = c.u.Tween(cx, cy, 7, hov, 130, Ease::OutCubic);
            if (c.dc.d2d() && !ActiveTheme().isClassic) {
                Round(c.dc, box, c.S(28), col::panel, col::border);
                if (ht > .01f) {
                    const D2D1_RECT_F q = D2DRect(box);
                    const float rr = c.S(28) / 2.f;
                    c.dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(q, rr, rr), c.dc.d->Brush(hud ? col::accent : RGB(255, 255, 255), (hud ? 0.07f : 0.052f) * ht));
                    const COLORREF rimCol = hud ? col::borderHi : RGB(255, 255, 255);
                    if (auto* eg = c.dc.d->Gradient(rimCol, (hud ? 0.50f : 0.24f) * ht, rimCol, (hud ? 0.14f : 0.05f) * ht, D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.left, q.bottom)))
                        c.dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f), rr - .5f, rr - .5f), eg);
                }
            } else {
                Round(c.dc, box, c.S(28), hov ? col::panel2 : col::panel, hov ? Mix(col::border, col::accent, 0.4) : col::border);
            }

            if (card.drawBanner) {
                RECT br{cx + c.S(12), cy + c.S(12), cx + cw - c.S(12), cy + c.S(120)};
                Round(c.dc, br, c.S(18), col::side, col::border);
                const int clipB = PushRoundClip(c.dc, RECT{br.left + 1, br.top + 1, br.right - 1, br.bottom - 1}, c.S(18));
                card.drawBanner(c.dc, br);
                PopClip(c.dc, clipB);
                if (card.icon) {
                    RECT ib = BentoIconPop(c, RECT{br.left + c.S(10), br.top + c.S(10), br.left + c.S(42), br.top + c.S(42)}, i, ht, card.iconColor);
                    if (hud && c.dc.d2d()) Halo(c.dc, (ib.left + ib.right) / 2, (ib.top + ib.bottom) / 2, c.S(22), card.iconColor, 0.25f);
                    Round(c.dc, ib, c.S(16), hud ? Mix(col::bg, card.iconColor, 0.16) : col::overlay, Mix(col::border, card.iconColor, hud ? 0.80 : 0.45));
                    Text(c.dc, card.icon, ib, c.u.f.icon, card.iconColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
                if (!card.chip.empty()) {
                    const int dotPad = card.chipDot ? c.S(10) : 0;
                    const int pillW = TextWidth(c.dc, card.chip, c.u.f.tiny) + c.S(18) + dotPad;
                    RECT pr{br.right - pillW - c.S(10), br.top + c.S(10), br.right - c.S(10), br.top + c.S(32)};
                    Round(c.dc, pr, c.S(22), col::overlay, Mix(col::border, card.chipColor, hud ? 0.75 : 0.55));
                    if (card.chipDot) DrawDot(c.dc, pr.left + c.S(8), pr.top + (c.S(22) - c.S(5)) / 2, c.S(5), card.chipColor);
                    Text(c.dc, card.chip, RECT{pr.left + dotPad, pr.top, pr.right, pr.bottom}, c.u.f.tiny, card.chipColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
                const int ty = cy + c.S(132);
                const int chevOff = static_cast<int>(c.S(3) * ht);
                Text(c.dc, card.title, RECT{cx + c.S(18), ty, cx + cw - c.S(42), ty + c.S(24)}, c.u.f.h2, col::text, DT_SINGLELINE | DT_END_ELLIPSIS);
                Text(c.dc, L"\xE76C", RECT{cx + cw - c.S(36) + chevOff, ty + c.S(2), cx + cw - c.S(14) + chevOff, ty + c.S(24)}, c.u.f.icon, hov ? (hud ? col::accent : col::text) : col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                Text(c.dc, card.desc, RECT{cx + c.S(18), ty + c.S(26), cx + cw - c.S(18), cy + ch - c.S(38)}, c.u.f.small, col::sub, DT_WORDBREAK | DT_END_ELLIPSIS);
            } else {
                if (card.icon) {
                    RECT ib = BentoIconPop(c, RECT{cx + c.S(18), cy + c.S(16), cx + c.S(54), cy + c.S(52)}, i, ht, card.iconColor);
                    if (hud && c.dc.d2d()) Halo(c.dc, (ib.left + ib.right) / 2, (ib.top + ib.bottom) / 2, c.S(26), card.iconColor, 0.24f);
                    Round(c.dc, ib, c.S(18), hud ? Mix(col::bg, card.iconColor, 0.15) : col::overlay, Mix(col::border, card.iconColor, hud ? 0.80 : 0.45));
                    Text(c.dc, card.icon, ib, c.u.f.iconBig, card.iconColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
                if (!card.kpi.empty()) {
                    Text(c.dc, card.kpi, RECT{cx + c.S(64), cy + c.S(12), cx + cw - c.S(18), cy + c.S(40)}, c.u.f.h1, hud ? col::accent : col::text, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                    if (!card.kpiSub.empty())
                        Text(c.dc, card.kpiSub, RECT{cx + c.S(64), cy + c.S(40), cx + cw - c.S(18), cy + c.S(56)}, c.u.f.tiny, card.kpiColor, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                } else if (!card.chip.empty()) {
                    const int dotPad = card.chipDot ? c.S(10) : 0;
                    const int cw2 = TextWidth(c.dc, card.chip, c.u.f.tiny) + c.S(16) + dotPad;
                    Chip(c, cx + cw - cw2 - c.S(18), cy + c.S(18), card.chip, card.chipColor, card.chipDot);
                }
                const int ty = cy + c.S(62);
                Text(c.dc, card.title, RECT{cx + c.S(18), ty, cx + cw - c.S(18), ty + c.S(24)}, c.u.f.h2, col::text, DT_SINGLELINE | DT_END_ELLIPSIS);
                Text(c.dc, card.desc, RECT{cx + c.S(18), ty + c.S(25), cx + cw - c.S(18), cy + ch - c.S(36)}, c.u.f.small, col::sub, DT_WORDBREAK | DT_END_ELLIPSIS);
            }

            // Bottom subtle divider & action strip
            const int fy = cy + ch - c.S(32);
            Line(c.dc, cx + c.S(18), fy, cx + cw - c.S(18), fy, Mix(col::panel, col::border, hud ? 0.65 : 0.45));
            const int chevOff = static_cast<int>(c.S(3) * ht);
            if (!card.meta.empty()) {
                Text(c.dc, card.meta, RECT{cx + c.S(18), fy + c.S(2), cx + cw - c.S(115), cy + ch - c.S(2)}, c.u.f.tiny, col::faint, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                Text(c.dc, card.actionLabel + L"  \u203A", RECT{cx + cw - c.S(115) + chevOff, fy + c.S(2), cx + cw - c.S(18) + chevOff, cy + ch - c.S(2)}, c.u.f.tiny, hov ? col::accent : col::sub, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            } else {
                Text(c.dc, card.actionLabel, RECT{cx + c.S(18), fy + c.S(2), cx + cw - c.S(38), cy + ch - c.S(2)}, c.u.f.tiny, hov ? col::accent : col::sub, DT_VCENTER | DT_SINGLELINE);
                Text(c.dc, L"\xE76C", RECT{cx + cw - c.S(34) + chevOff, fy + c.S(2), cx + cw - c.S(16) + chevOff, cy + ch - c.S(2)}, c.u.f.icon, hov ? col::accent : col::sub, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }

            if (card.onClick && !c.busy) c.Hit(box, card.onClick);
        }
    }
    const int rows = static_cast<int>((cards.size() + cols - 1) / cols);
    c.y += rows * ch + std::max(0, rows - 1) * gap + c.S(12);
}

}  // namespace ak
