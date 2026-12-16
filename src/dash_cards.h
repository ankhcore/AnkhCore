// dash_cards.h - 3.3: the extra card looks, the free grid with its edit mode, and the customizer of the Dashboard monitors.
// Included from app.cpp after the card data (MonCard, BuildMonCards, DrawMonCard for the first eight looks). Every number drawn here is a
// reading of this PC; a reading that does not exist is shown as missing, never invented.
#pragma once

constexpr int kDashLookCount = 17;
const wchar_t* const kDashStyleNames[kDashLookCount] = {L"Graphs", L"Circular Gauges", L"Tactical Bars", L"Equalizer LEDs", L"Arc Speedometer", L"Pro Stat Tile", L"Wave", L"Neon Tube",
    L"Segmented Ring", L"Twin Arcs", L"Corner Frame", L"Tabbed Chart", L"Bar List", L"Columns + Line", L"Donut", L"Value Table", L"Hero Core"};
const wchar_t* const kDashColorNames[7] = {L"Per metric", L"Theme accent", L"Gold", L"Emerald", L"Violet", L"Crimson", L"Ice"};

// colour mode 0 keeps a colour per metric; 1 follows the theme accent; the rest give every card one chosen colour
COLORREF DashCardColor(int mode, COLORREF perMetric) {
    static const COLORREF fixed[] = {RGB(255, 196, 46), RGB(52, 211, 153), RGB(167, 139, 250), RGB(248, 90, 104), RGB(205, 225, 255)};
    if (mode == 1) return col::accent;
    return mode >= 2 && mode <= 6 ? fixed[mode - 2] : perMetric;
}

// ---------------------------------------------------------------- the saved grid
unsigned DashShownMask() { return static_cast<unsigned>(DashMonMask()); }
std::vector<DashCard> DashDefaultCards() {
    const int cols = DashMonCols(), size = DashMonSize();
    std::vector<DashCard> g(kDashMonCount);
    for (auto& k : g) { k.w = cols >= 6 ? 2 : cols == 4 ? 3 : 4; k.h = size == 2 ? 3 : 2; }
    g[kDashCareCard].w = 6; g[kDashCareCard].h = 4;
    g[2].tab = g[4].tab = 1; g[7].tab = 2; g[5].tab = 3;   // a tabbed look opens on the card's own reading (GPU, memory, network)
    std::vector<int> order = DashOrderParse(Cfg().Str(L"dashboard.monOrder", L""), kDashMonCount);
    order.erase(std::remove(order.begin(), order.end(), kDashCareCard), order.end());
    order.insert(order.begin(), kDashCareCard);   // System Care leads a new layout
    return DashFlow(g, order, (1u << kDashMonCount) - 1);
}
std::vector<DashCard> DashLoadCards() {
    std::vector<DashCard> g;
    if (!DashCardsParse(Cfg().Str(L"dashboard.layout", L""), kDashMonCount, g)) g = DashDefaultCards();
    return DashArrange(g, DashShownMask());
}
void DashStoreCards(const std::vector<DashCard>& g) {
    Cfg().SetStr(L"dashboard.layout", DashCardsText(g)); Cfg().Save();
    InvalidateRect(g_wnd, nullptr, FALSE);
}
void DashShowHide(int id) {
    const int mask = DashMonMask() ^ (1 << id);
    std::vector<DashCard> g = DashLoadCards();
    if (mask & (1 << id)) g[id].y = -1;   // a card that comes back takes the first free place
    Cfg().SetInt(L"dashboard.monitors", mask);
    DashStoreCards(DashArrange(g, static_cast<unsigned>(mask)));
}

// ---------------------------------------------------------------- drawing helpers
// An arc in degrees (0 = right, clockwise). GDI draws it as short segments.
inline void DashArc(Dc dc, float cx, float cy, float r, float fromDeg, float sweepDeg, COLORREF color, float width, float alpha = 1.f) {
    const int steps = std::max(2, static_cast<int>(std::fabs(sweepDeg) / 6.f));
    if (std::fabs(sweepDeg) < .5f || r <= 1) return;
    float px = 0, py = 0;
    for (int i = 0; i <= steps; ++i) {
        const float a = (fromDeg + sweepDeg * i / steps) * 3.14159265f / 180.f;
        const float x = cx + cosf(a) * r, y = cy + sinf(a) * r;
        if (i) {
            if (dc.d2d()) dc.d->dc->DrawLine(D2D1::Point2F(px, py), D2D1::Point2F(x, y), dc.d->Brush(color, alpha), width, dc.d->RoundCap());
            else Line(dc, static_cast<int>(px), static_cast<int>(py), static_cast<int>(x), static_cast<int>(y), color, static_cast<int>(width));
        }
        px = x; py = y;
    }
}
// A ring cut into ticks, lit up to pct, running from the card colour through yellow to orange (the reference's production-line dial).
inline void DashSegmentRing(Ctx& c, int cx, int cy, int radius, int pct, COLORREF color) {
    const int ticks = 40;
    for (int i = 0; i < ticks; ++i) {
        const float a = (-90.f + 360.f * i / ticks) * 3.14159265f / 180.f;
        const bool lit = pct >= 0 && i * 100 < pct * ticks;
        const COLORREF on = i < ticks * 6 / 10 ? color : i < ticks * 8 / 10 ? Mix(color, RGB(235, 235, 60), .75) : RGB(245, 158, 40);
        const int r0 = radius - c.S(9), r1 = radius - c.S(1);
        Line(c.dc, cx + static_cast<int>(cosf(a) * r0), cy + static_cast<int>(sinf(a) * r0), cx + static_cast<int>(cosf(a) * r1), cy + static_cast<int>(sinf(a) * r1), lit ? on : col::track, c.S(3));
    }
    DashArc(c.dc, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(radius + c.S(3)), 0, 360, color, 1.4f, .65f);
}
inline std::wstring DashNum(double v, int series) {
    if (!std::isfinite(v)) return L"-";
    if (series == SCpuTemp || series == SGpuTemp) return NA(DispTemp(v), TempSuffix());
    if (series == SNetDown || series == SNetUp) return NetRate(v);
    if (series == SFan) return std::to_wstring(static_cast<int>(v + .5)) + L" rpm";
    return std::to_wstring(static_cast<int>(v + .5)) + L"%";
}
inline void DashRangeOf(int series, double& lo, double& hi) {
    lo = 0; hi = 100;
    double a = 0, b = 0;
    if (series == SCpuTemp || series == SGpuTemp) { lo = 30; hi = 100; }
    else if ((series == SNetDown || series == SNetUp || series == SFan) && g_store.Get(static_cast<Series>(series)).MinMax(a, b)) hi = std::max(series == SFan ? 1000.0 : 1024.0, b * 1.1);
}
inline std::vector<float> DashHistory(int series, size_t count) {
    double lo, hi; DashRangeOf(series, lo, hi);
    return SeriesPoints(g_store.Get(static_cast<Series>(series)), count, lo, hi);
}
inline void DashBars(Ctx& c, const RECT& a, const MonCard& mc) {
    if (mc.items.empty()) { Text(c.dc, L"No readings for this list", a, c.u.f.tiny, col::faint, DT_CENTER | DT_VCENTER | DT_SINGLELINE); return; }
    const int rowH = std::max(c.S(14), std::min(c.S(24), static_cast<int>((a.bottom - a.top) / static_cast<int>(mc.items.size()))));
    int y = a.top;
    for (const auto& it : mc.items) {
        if (y + rowH > a.bottom + c.S(2)) break;
        const int labelW = std::min(c.S(96), static_cast<int>(a.right - a.left) * 2 / 5), textW = std::min(c.S(72), static_cast<int>(a.right - a.left) / 4);
        Text(c.dc, it.name, RECT{a.left, y, a.left + labelW, y + rowH}, c.u.f.tiny, col::sub, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const RECT track{a.left + labelW + c.S(6), y + rowH / 2 - c.S(3), a.right - textW - c.S(6), y + rowH / 2 + c.S(3)};
        if (track.right > track.left) {
            Round(c.dc, track, c.S(3), col::track, col::track);
            if (it.pct > 0) { RECT f = track; f.right = f.left + std::max(c.S(4), static_cast<int>((track.right - track.left) * std::min(it.pct, 100) / 100)); const COLORREF fc = it.pct >= 90 ? col::err : mc.col; Round(c.dc, f, c.S(3), fc, fc); }
        }
        Text(c.dc, it.text, RECT{a.right - textW, y, a.right, y + rowH}, c.u.f.tiny, col::text, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += rowH;
    }
}

// Looks 8..16. `onTab` is set only for a card that can be clicked (not for a preview).
void DrawDashExtraLook(Ctx& c, const RECT& r, const MonCard& mc, int look, int tab, const std::function<void(int)>& onTab) {
    const RECT body{r.left + c.S(12), r.top + c.S(38), r.right - c.S(12), r.bottom - c.S(8)};
    const int bw = body.right - body.left, bh = body.bottom - body.top;
    if (bw < c.S(40) || bh < c.S(30)) return;
    const bool tall = bh >= c.S(130);
    HFONT big = bw < c.S(220) ? c.u.f.h2 : c.u.f.title;
    if (look == 8 || look == 16) {
        const int radius = std::max(c.S(22), std::min(bh / 2 - c.S(4), (look == 16 ? bw / 2 : bw / 4) - c.S(6)));
        const int cx = look == 16 ? (body.left + body.right) / 2 : body.left + radius + c.S(4), cy = (body.top + body.bottom) / 2;
        if (look == 16) Halo(c.dc, cx, cy, radius + c.S(16), mc.col, .30f);
        DashSegmentRing(c, cx, cy, radius, mc.pct, mc.col);
        if (look == 8) {
            Text(c.dc, std::to_wstring(mc.pct) + L"%", RECT{cx - radius, cy - c.S(12), cx + radius, cy + c.S(12)}, radius > c.S(38) ? c.u.f.h2 : c.u.f.tiny, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            Text(c.dc, mc.val, RECT{cx + radius + c.S(12), cy - c.S(28), body.right, cy + c.S(2)}, big, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(c.dc, mc.sub, RECT{cx + radius + c.S(12), cy + c.S(4), body.right, body.bottom}, c.u.f.tiny, col::sub, DT_WORDBREAK | DT_END_ELLIPSIS);
        } else {
            Text(c.dc, mc.val, RECT{cx - radius + c.S(10), cy - c.S(18), cx + radius - c.S(10), cy + c.S(8)}, radius > c.S(56) ? c.u.f.title : c.u.f.btn, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(c.dc, std::to_wstring(mc.pct) + L"%", RECT{cx - radius, cy + c.S(10), cx + radius, cy + c.S(28)}, c.u.f.tiny, mc.col, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            // up to four real figures in the corners, when the card is wide enough for them
            const int side = cx - radius - c.S(14) - body.left;
            for (size_t i = 0; i < mc.items.size() && i < 4 && side >= c.S(70); ++i) {
                const bool left = i % 2 == 0, top = i < 2;
                const RECT box{left ? body.left : body.right - side, top ? body.top + c.S(4) : body.bottom - c.S(40), left ? body.left + side : body.right, top ? body.top + c.S(40) : body.bottom - c.S(4)};
                const UINT al = left ? DT_LEFT : DT_RIGHT;
                Text(c.dc, mc.items[i].name, RECT{box.left, box.top, box.right, box.top + c.S(16)}, c.u.f.tiny, col::sub, al | DT_SINGLELINE | DT_END_ELLIPSIS);
                Text(c.dc, mc.items[i].text, RECT{box.left, box.top + c.S(16), box.right, box.bottom}, c.u.f.btn, col::text, al | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
        }
    } else if (look == 9) {
        const int radius = std::max(c.S(24), std::min(bh / 2 - c.S(2), bw / 4));
        const float cx = static_cast<float>(body.left + radius + c.S(2)), cy = static_cast<float>((body.top + body.bottom) / 2);
        const COLORREF second = RGB(255, 214, 60);
        DashArc(c.dc, cx, cy, static_cast<float>(radius), 140, 260, col::track, static_cast<float>(c.S(7)));
        DashArc(c.dc, cx, cy, static_cast<float>(radius), 140, 260.f * std::clamp(mc.pct, 0, 100) / 100.f, mc.col, static_cast<float>(c.S(7)));
        DashArc(c.dc, cx, cy, static_cast<float>(radius - c.S(12)), 140, 260, col::track, static_cast<float>(c.S(6)));
        if (mc.pct2 >= 0) DashArc(c.dc, cx, cy, static_cast<float>(radius - c.S(12)), 140, 260.f * std::clamp(mc.pct2, 0, 100) / 100.f, second, static_cast<float>(c.S(6)));
        const int tx = static_cast<int>(cx) + radius + c.S(12);
        Text(c.dc, mc.val, RECT{tx, body.top, body.right, body.top + c.S(30)}, big, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        Text(c.dc, L"\x25CF " + mc.label1 + L" " + std::to_wstring(mc.pct) + L"%", RECT{tx, body.top + c.S(32), body.right, body.top + c.S(50)}, c.u.f.tiny, mc.col, DT_SINGLELINE | DT_END_ELLIPSIS);
        Text(c.dc, mc.pct2 >= 0 ? L"\x25CF " + mc.label2 + L" " + std::to_wstring(mc.pct2) + L"%" : L"No second reading", RECT{tx, body.top + c.S(50), body.right, body.top + c.S(68)}, c.u.f.tiny, mc.pct2 >= 0 ? second : col::faint, DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (look == 10) {
        const COLORREF state = mc.chipCol == col::err || mc.chipCol == col::warn ? mc.chipCol : mc.col;
        const COLORREF fill = Mix(col::panel, state, .16);
        const RECT f{body.left, body.top, body.right, body.bottom};
        Round(c.dc, f, c.S(4), fill, Mix(col::panel, state, .35));
        const int k = c.S(14);
        for (int corner = 0; corner < 4; ++corner) {
            const int x = corner % 2 ? f.right - 1 : f.left, y = corner < 2 ? f.top : f.bottom - 1, dx = corner % 2 ? -k : k, dy = corner < 2 ? k : -k;
            Line(c.dc, x, y, x + dx, y, state, c.S(2)); Line(c.dc, x, y, x, y + dy, state, c.S(2));
        }
        Text(c.dc, L"\x25B6", RECT{f.left + c.S(8), f.top, f.left + c.S(28), f.bottom}, c.u.f.small, state, DT_VCENTER | DT_SINGLELINE);
        Text(c.dc, mc.val, RECT{f.left + c.S(30), f.top + c.S(6), f.right - c.S(10), (f.top + f.bottom) / 2 + c.S(10)}, big, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        Text(c.dc, std::to_wstring(mc.pct) + L"%  \x00B7  " + mc.sub, RECT{f.left + c.S(30), (f.top + f.bottom) / 2 + c.S(10), f.right - c.S(10), f.bottom - c.S(4)}, c.u.f.tiny, state, DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS);
    } else if (look == 11) {
        static const wchar_t* const names[4] = {L"CPU", L"GPU", L"RAM", L"NET"};
        static const int series[4] = {SCpuLoad, SGpuLoad, SRam, SNetDown};
        const int sel = std::clamp(tab, 0, 3), tw = std::min(c.S(56), bw / 4);
        for (int i = 0; i < 4; ++i) {
            const RECT t{body.left + i * tw, body.top, body.left + (i + 1) * tw - c.S(4), body.top + c.S(20)};
            Round(c.dc, t, c.S(5), i == sel ? col::accentDeep : col::panel2, i == sel ? mc.col : col::border);
            Text(c.dc, names[i], t, c.u.f.tiny, i == sel ? mc.col : col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (onTab) c.Hit(t, [onTab, i] { onTab(i); });
        }
        const std::vector<float> h = DashHistory(series[sel], 60);
        const Ring& ring = g_store.Get(static_cast<Series>(series[sel]));
        if (bw > c.S(260)) Text(c.dc, ring.Size() ? DashNum(ring.At(ring.Size() - 1), series[sel]) : L"-", RECT{body.left + 4 * tw, body.top, body.right, body.top + c.S(20)}, c.u.f.btn, col::text, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        const RECT g{body.left, body.top + c.S(26), body.right, body.bottom};
        for (int i = 0; i <= 3; ++i) { const int y = g.top + (g.bottom - g.top) * i / 3; Line(c.dc, g.left, y, g.right, y, Mix(col::panel, col::border, .55)); }
        AreaGraph(c.dc, g, h, mc.col, c.S(2));
    } else if (look == 12) {
        Text(c.dc, mc.val, RECT{body.left, body.top, body.right, body.top + c.S(22)}, c.u.f.btn, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        DashBars(c, RECT{body.left, body.top + c.S(24), body.right, body.bottom}, mc);
    } else if (look == 13) {
        Text(c.dc, mc.val, RECT{body.left, body.top, body.right, body.top + c.S(22)}, c.u.f.btn, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (mc.seriesId < 0) { DashBars(c, RECT{body.left, body.top + c.S(24), body.right, body.bottom}, mc); return; }
        const RECT g{body.left, body.top + c.S(26), body.right, body.bottom - (tall ? c.S(16) : 0)};
        const std::vector<float> cols = DashHistory(mc.seriesId, 24);
        const float step = static_cast<float>(g.right - g.left) / cols.size();
        for (size_t i = 0; i < cols.size(); ++i) {
            if (cols[i] != cols[i]) continue;
            const int x = g.left + static_cast<int>(i * step), h = std::max(c.S(2), static_cast<int>((g.bottom - g.top) * std::clamp(cols[i], 0.f, 1.f)));
            const RECT b{x, g.bottom - h, x + std::max(2, static_cast<int>(step) - c.S(2)), g.bottom};
            const COLORREF bc = Mix(col::panel, mc.col, .62);
            Round(c.dc, b, c.S(2), bc, bc);
        }
        if (mc.series2 >= 0) AreaGraph(c.dc, g, DashHistory(mc.series2, 24), RGB(235, 235, 60), c.S(2), false);
        if (tall) Text(c.dc, L"Columns: " + mc.label1 + (mc.series2 >= 0 ? L"    Line: " + mc.label2 : std::wstring()), RECT{body.left, g.bottom + c.S(2), body.right, body.bottom}, c.u.f.tiny, col::sub, DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (look == 14) {
        const int radius = std::max(c.S(22), std::min(bh / 2 - c.S(2), bw / 4));
        const float cx = static_cast<float>(body.left + radius + c.S(2)), cy = static_cast<float>((body.top + body.bottom) / 2);
        const float used = 360.f * std::clamp(mc.pct, 0, 100) / 100.f;
        DashArc(c.dc, cx, cy, static_cast<float>(radius - c.S(8)), -90.f + used, 360.f - used, col::track, static_cast<float>(c.S(14)));
        DashArc(c.dc, cx, cy, static_cast<float>(radius - c.S(8)), -90.f, used, mc.col, static_cast<float>(c.S(14)));
        Text(c.dc, std::to_wstring(mc.pct) + L"%", RECT{static_cast<int>(cx) - radius, static_cast<int>(cy) - c.S(10), static_cast<int>(cx) + radius, static_cast<int>(cy) + c.S(10)}, c.u.f.tiny, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        const int tx = static_cast<int>(cx) + radius + c.S(12);
        Text(c.dc, mc.val, RECT{tx, body.top + c.S(2), body.right, body.top + c.S(30)}, big, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        Text(c.dc, mc.sub, RECT{tx, body.top + c.S(34), body.right, body.bottom}, c.u.f.tiny, col::sub, DT_WORDBREAK | DT_END_ELLIPSIS);
    } else {   // 15: value table
        Text(c.dc, mc.val, RECT{body.left, body.top, body.right, body.top + c.S(22)}, c.u.f.btn, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (mc.seriesId < 0) { DashBars(c, RECT{body.left, body.top + c.S(24), body.right, body.bottom}, mc); return; }
        const Ring& ring = g_store.Get(static_cast<Series>(mc.seriesId));
        double now = NAN, mn = NAN, mx = NAN, sum = 0; int n = 0;
        const size_t have = std::min<size_t>(ring.Size(), 300);
        for (size_t i = 0; i < have; ++i) {
            const double v = ring.At(ring.Size() - have + i);
            if (!HasValue(v)) continue;
            now = v; mn = n ? std::min(mn, v) : v; mx = n ? std::max(mx, v) : v; sum += v; ++n;
        }
        const wchar_t* heads[4] = {L"Now", L"Lowest", L"Highest", L"Average"};
        const double vals[4] = {now, mn, mx, n ? sum / n : NAN};
        const bool grid2 = bw < c.S(280);
        const int cols = grid2 ? 2 : 4, rows = grid2 ? 2 : 1, cw = bw / cols, ch = std::min(c.S(46), (bh - c.S(26)) / rows);
        for (int i = 0; i < 4 && ch >= c.S(24); ++i) {
            const RECT cell{body.left + (i % cols) * cw, body.top + c.S(26) + (i / cols) * ch, body.left + (i % cols + 1) * cw - c.S(4), body.top + c.S(26) + (i / cols + 1) * ch - c.S(4)};
            Round(c.dc, cell, c.S(6), col::panel2, col::border);
            Text(c.dc, heads[i], RECT{cell.left, cell.top + c.S(2), cell.right, (cell.top + cell.bottom) / 2}, c.u.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            Text(c.dc, DashNum(vals[i], mc.seriesId), RECT{cell.left, (cell.top + cell.bottom) / 2 - c.S(2), cell.right, cell.bottom}, c.u.f.tiny, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
}

// One monitor card in a look. The customizer's previews use this same function, so a preview is exactly what the card becomes.
void DrawDashCard(Ctx& c, const RECT& r, const MonCard& mc, int look, int shape, int tab, const std::function<void(int)>& onTab) {
    if (mc.id == kDashCareCard) { DrawDashCareCard(c, r, mc, shape, onTab != nullptr); return; }
    const bool narrow = r.right - r.left < c.S(235);
    if (look < 8) { DrawMonCard(c, r, mc, look, shape, narrow); return; }
    DrawMonCardFrame(c, r, mc, shape, narrow);
    DrawDashExtraLook(c, r, mc, look, tab, onTab);
}

// ---------------------------------------------------------------- the grid on the page, with its edit mode
bool g_dashEdit = false;
struct DashDragState { int id = -1; bool resize = false; POINT start{}; DashCard orig, now; int stepX = 1, stepY = 1; };
DashDragState g_dashDrag;

void DashStartDrag(int id, bool resize, const DashCard& card, int stepX, int stepY) {
    g_dashDrag = DashDragState{id, resize, g_ui.mouse, card, card, std::max(1, stepX), std::max(1, stepY)};
    g_dragFn = [] {
        DashDragState& d = g_dashDrag;
        if (d.id < 0) return;
        // near the lower or upper edge the page follows the card
        const RECT cr = ContentRect();
        const int edge = g_ui.S(40), speed = g_ui.S(18);
        if (g_ui.mouse.y > cr.bottom - edge) { g_scroll[g_page] += speed; d.start.y -= speed; }
        else if (g_ui.mouse.y < cr.top + edge && g_scroll[g_page] > 0) { const int by = std::min(speed, g_scroll[g_page]); g_scroll[g_page] -= by; d.start.y += by; }
        const int dx = static_cast<int>(std::lround(static_cast<double>(g_ui.mouse.x - d.start.x) / d.stepX)), dy = static_cast<int>(std::lround(static_cast<double>(g_ui.mouse.y - d.start.y) / d.stepY));
        d.now = d.orig;
        if (d.resize) { d.now.w = std::min(d.orig.w + dx, kDashGridCols - d.orig.x); d.now.h = d.orig.h + dy; }
        else { d.now.x = d.orig.x + dx; d.now.y = std::max(0, d.orig.y + dy); }
        d.now = DashClampCard(d.now);
        InvalidateRect(g_wnd, nullptr, FALSE);
    };
    g_dragEnd = [] {
        const DashDragState d = g_dashDrag;
        g_dashDrag.id = -1;
        if (d.id < 0) return;
        std::vector<DashCard> g = DashLoadCards();
        const bool changed = g[d.id].x != d.now.x || g[d.id].y != d.now.y || g[d.id].w != d.now.w || g[d.id].h != d.now.h;
        if (!changed) { InvalidateRect(g_wnd, nullptr, FALSE); return; }
        SnapshotLookForUndo(L"Dashboard layout");
        g[d.id] = d.now;
        DashStoreCards(DashArrange(g, DashShownMask(), d.id));
    };
    g_dragging = true;
    SetCapture(g_wnd);
}

void DashCardLookMenu(int id) {
    std::vector<std::wstring> items = {L"Same as all cards"};
    for (const auto* n : kDashStyleNames) items.push_back(n);
    std::vector<DashCard> g = DashLoadCards();
    const int k = PromptChoice(items, g[id].look + 1);
    if (k < 0) return;
    SnapshotLookForUndo(L"Card look");
    g[id].look = k - 1;
    DashStoreCards(g);
}
void DashCardColorMenu(int id) {
    std::vector<std::wstring> items = {L"Same as all cards"};
    for (const auto* n : kDashColorNames) items.push_back(n);
    std::vector<DashCard> g = DashLoadCards();
    const int k = PromptChoice(items, g[id].color + 1);
    if (k < 0) return;
    SnapshotLookForUndo(L"Card colour");
    g[id].color = k - 1;
    DashStoreCards(g);
}

void DrawCustomDashboardMonitors(Ctx& c, const Cache& s) {
    if (g_selftest) return;
    const unsigned mask = DashShownMask();
    if (mask == 0) return;
    const std::vector<MonCard> all = BuildMonCards(s);
    std::vector<DashCard> grid = DashLoadCards();
    const bool wide = c.w >= c.S(900);
    const bool editing = g_dashEdit && wide;
    if (editing && g_dashDrag.id >= 0) { grid[g_dashDrag.id] = g_dashDrag.now; grid = DashArrange(grid, mask, g_dashDrag.id); }

    {   // header: count, edit, customize
        const RECT hdr{c.x, c.y, c.x + c.w, c.y + c.S(30)};
        if (c.Visible(hdr)) {
            const RECT bar{c.x, c.y + c.S(5), c.x + c.S(4), c.y + c.S(23)};
            Round(c.dc, bar, c.S(4), col::accent, col::accent);
            Text(c.dc, editing ? L"EDIT LAYOUT: drag a card to move it, drag its lower right corner to resize it" : L"LIVE MONITORS", RECT{c.x + c.S(12), c.y, c.x + c.w - c.S(300), c.y + c.S(28)}, c.u.f.btn, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            int right = c.x + c.w;
            auto head = [&](const std::wstring& label, bool on, std::function<void()> fn) {
                const int w = TextWidth(c.dc, label, c.u.f.tiny) + c.S(28);
                const RECT b{right - w, c.y + c.S(1), right, c.y + c.S(27)};
                Round(c.dc, b, c.S(12), on || c.Hover(b) ? col::accentDeep : col::panel2, on || c.Hover(b) ? col::accent : col::border);
                Text(c.dc, label, b, c.u.f.tiny, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                c.Hit(b, std::move(fn));
                right -= w + c.S(8);
            };
            head(g_dashCustomizeOpen ? L"\x2713 Close customizer" : L"Looks and cards\x2026", g_dashCustomizeOpen, [] { g_dashCustomizeOpen = !g_dashCustomizeOpen; InvalidateRect(g_wnd, nullptr, FALSE); });
            if (wide) head(g_dashEdit ? L"\x2713 Done" : L"Edit layout", g_dashEdit, [] { g_dashEdit = !g_dashEdit; InvalidateRect(g_wnd, nullptr, FALSE); });
            if (editing) head(L"Tidy up", false, [] { SnapshotLookForUndo(L"Tidy up"); const auto g = DashLoadCards(); DashStoreCards(DashFlow(g, DashReadingOrder(g, DashShownMask()), DashShownMask())); });
        }
        c.y += c.S(36);
    }

    const int gap = c.S(12), unit = c.S(62);
    const int globalLook = DashMonStyle(), shape = DashMonShape(), globalColor = DashMonColor();
    auto paint = [&](int id, const RECT& r) {
        if (!c.Visible(r)) return;
        const DashCard& k = grid[id];
        MonCard mc = all[id];
        mc.col = DashCardColor(k.color >= 0 ? k.color : globalColor, mc.col);
        const int look = k.look >= 0 ? std::min(k.look, kDashLookCount - 1) : globalLook;
        if (!editing) {
            const int pg = mc.targetPage;
            if (id != kDashCareCard) c.Hit(r, [pg] { NavGo(pg); });
            DrawDashCard(c, r, mc, look, shape, k.tab, [id](int tab) { auto g = DashLoadCards(); g[id].tab = tab; DashStoreCards(g); });
            return;
        }
        DrawDashCard(c, r, mc, look, shape, k.tab, nullptr);
        const bool dragged = g_dashDrag.id == id;
        for (int i = 0; i < (dragged ? 3 : 1); ++i) { const RECT o{r.left + i, r.top + i, r.right - i, r.bottom - i}; Line(c.dc, o.left, o.top, o.right, o.top, col::accent); Line(c.dc, o.left, o.bottom, o.right, o.bottom, col::accent); Line(c.dc, o.left, o.top, o.left, o.bottom, col::accent); Line(c.dc, o.right, o.top, o.right, o.bottom, col::accent); }
        const int stepX = (c.w + gap) / kDashGridCols, stepY = unit + gap;
        c.Hit(r, [id, k, stepX, stepY] { DashStartDrag(id, false, k, stepX, stepY); });
        // tools along the lower edge (on their own solid strip, so they never print over the card's text), the resize corner at the right
        Round(c.dc, RECT{r.left + c.S(4), r.bottom - c.S(36), r.right - c.S(4), r.bottom - c.S(3)}, c.S(10), col::bg, col::border);
        int bx = r.left + c.S(8);
        auto tool = [&](const wchar_t* label, std::function<void()> fn) {
            const int w = TextWidth(c.dc, label, c.u.f.tiny) + c.S(16);
            const RECT b{bx, r.bottom - c.S(30), bx + w, r.bottom - c.S(8)};
            if (b.right > r.right - c.S(34)) return;
            Round(c.dc, b, c.S(8), c.Hover(b) ? col::accentDeep : col::panel, col::accent);
            Text(c.dc, label, b, c.u.f.tiny, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            c.Hit(b, std::move(fn));
            bx += w + c.S(6);
        };
        if (id != kDashCareCard) tool(L"Look", [id] { DashCardLookMenu(id); });
        tool(L"Colour", [id] { DashCardColorMenu(id); });
        tool(L"Hide", [id] { DashShowHide(id); });
        const RECT grip{r.right - c.S(28), r.bottom - c.S(28), r.right - c.S(2), r.bottom - c.S(2)};
        Round(c.dc, grip, c.S(8), col::accentDeep, col::accent);
        for (int i = 0; i < 3; ++i) Line(c.dc, grip.right - c.S(7) - i * c.S(6), grip.bottom - c.S(5), grip.right - c.S(5), grip.bottom - c.S(7) - i * c.S(6), col::text, c.S(1) > 0 ? c.S(1) : 1);
        c.Hit(grip, [id, k, stepX, stepY] { DashStartDrag(id, true, k, stepX, stepY); });
    };

    if (wide) {
        const int cell = (c.w - gap * (kDashGridCols - 1)) / kDashGridCols;
        auto rectOf = [&](const DashCard& k) {
            const int x = c.x + k.x * (cell + gap), y = c.y + k.y * (unit + gap);
            return RECT{x, y, k.x + k.w >= kDashGridCols ? c.x + c.w : x + k.w * cell + (k.w - 1) * gap, y + k.h * unit + (k.h - 1) * gap};
        };
        for (int id : DashReadingOrder(grid, mask)) if (id != g_dashDrag.id) paint(id, rectOf(grid[id]));
        if (g_dashDrag.id >= 0 && (mask & (1u << g_dashDrag.id))) paint(g_dashDrag.id, rectOf(grid[g_dashDrag.id]));
        const int rows = DashRows(grid, mask) + (editing ? 3 : 0);   // room to drag a card below the last one
        c.y += rows * (unit + gap) + c.S(4);
    } else {
        // a narrow window shows the cards in the same reading order, one or two per line
        const int cols = c.w >= c.S(520) ? 2 : 1, cw = (c.w - gap * (cols - 1)) / cols;
        int column = 0, lineH = 0;
        for (int id : DashReadingOrder(grid, mask)) {
            const int h = grid[id].h * unit + (grid[id].h - 1) * gap;
            paint(id, RECT{c.x + column * (cw + gap), c.y, c.x + column * (cw + gap) + cw, c.y + h});
            lineH = std::max(lineH, h);
            if (++column == cols) { column = 0; c.y += lineH + gap; lineH = 0; }
        }
        if (column) c.y += lineH + gap;
        if (g_dashEdit) Para(c, L"Make the window wider to arrange the cards.", c.u.f.small, col::warn);
    }
    c.y += c.S(10);
}

// ---------------------------------------------------------------- the customizer: pick looks from real previews; choose the cards
void DrawDashCustomizer(Ctx& c, const Cache& s) {
    const int mask = DashMonMask(), curStyle = DashMonStyle(), curShape = DashMonShape(), curPos = DashMonPos(), curColor = DashMonColor();
    auto set = [](const wchar_t* key, int v) { return std::function<void()>([key, v] { Cfg().SetInt(key, v); Cfg().Save(); InvalidateRect(g_wnd, nullptr, FALSE); }); };
    const std::vector<MonCard> cards = BuildMonCards(s);

    Section(c, L"Look of the cards", L"Each preview is drawn with this PC's live values. This sets the look of every card that has no look of its own; give one card its own look with Edit layout > Look.");
    {
        const int gap = c.S(12);
        const int cols = DashFitCols(c.w, gap, c.S(230), 4);
        const int tw = (c.w - gap * (cols - 1)) / cols, th = c.S(144), lh = c.S(28);
        // each preview uses the card whose readings show that look best
        static const int sampleOf[kDashLookCount] = {3, 1, 3, 3, 1, 3, 3, 3, 1, 2, 1, 3, 8, 1, 7, 1, 1};
        for (int i = 0; i < kDashLookCount; ++i) {
            const int x = c.x + (i % cols) * (tw + gap), y = c.y + (i / cols) * (th + lh + gap);
            const RECT card{x, y, x + tw, y + th}, all{x, y, x + tw, y + th + lh};
            if (!c.Visible(all)) continue;
            MonCard sample = cards[sampleOf[i]];
            sample.col = DashCardColor(curColor, sample.col); sample.chip.clear();
            DrawDashCard(c, card, sample, i, curShape, 0, nullptr);
            const bool sel = curStyle == i;
            const RECT name{x, y + th + c.S(4), x + tw, y + th + lh};
            Round(c.dc, name, c.S(10), sel ? col::accentDeep : (c.Hover(all) ? col::panel2 : col::panel), sel ? col::accent : col::border);
            Text(c.dc, (sel ? std::wstring(L"\x2713  ") : std::wstring()) + kDashStyleNames[i], name, c.u.f.tiny, sel ? col::accent : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            c.Hit(all, set(L"dashboard.monStyle", i));
        }
        c.y += ((kDashLookCount + cols - 1) / cols) * (th + lh + gap) + c.S(4);
    }
    auto choice = [&](const wchar_t* label, const wchar_t* key, int cur, std::initializer_list<std::pair<const wchar_t*, int>> opts) {
        std::vector<ChipOpt> v;
        for (const auto& o : opts) v.push_back({o.first, cur == o.second, set(key, o.second)});
        Chips(c, label, v);
    };
    choice(L"Colour", L"dashboard.colorMode", curColor, {{L"Per metric", 0}, {L"Theme accent", 1}, {L"Gold", 2}, {L"Emerald", 3}, {L"Violet", 4}, {L"Crimson", 5}, {L"Ice", 6}});
    choice(L"Frame", L"dashboard.cardShape", curShape, {{L"Theme auto", 0}, {L"Chamfered", 1}, {L"Pill glass", 2}});
    choice(L"Position", L"dashboard.monPos", curPos, {{L"Top of the Dashboard", 0}, {L"Bottom", 1}});
    auto allSizes = [](int w, int h) { return std::function<void()>([w, h] {
        SnapshotLookForUndo(L"Card sizes");
        auto g = DashLoadCards();
        for (int i = 0; i < kDashMonCount; ++i) if (i != kDashCareCard) { g[i].w = w; g[i].h = h; }
        DashStoreCards(DashFlow(g, DashReadingOrder(g, DashShownMask()), DashShownMask())); }); };
    Chips(c, L"Size all cards", {ChipOpt{L"Small", false, allSizes(2, 2)}, ChipOpt{L"Medium", false, allSizes(3, 2)}, ChipOpt{L"Large", false, allSizes(4, 3)}});
    Chips(c, L"Start over", {ChipOpt{L"Every card follows the common look", false, [] { SnapshotLookForUndo(L"Card looks"); auto g = DashLoadCards(); for (auto& k : g) { k.look = -1; k.color = -1; } DashStoreCards(g); }},
                             ChipOpt{L"Default layout", false, [] { SnapshotLookForUndo(L"Default layout"); Cfg().SetStr(L"dashboard.layout", L""); Cfg().Save(); InvalidateRect(g_wnd, nullptr, FALSE); }}});

    Section(c, L"Cards", L"Click a card to show or hide it.");
    {
        const int gap = c.S(10);
        const int cols = DashFitCols(c.w, gap, c.S(250), 4);
        const int tw = (c.w - gap * (cols - 1)) / cols, th = c.S(34);
        for (int id = 0; id < kDashMonCount; ++id) {
            const int x = c.x + (id % cols) * (tw + gap), y = c.y + (id / cols) * (th + gap);
            const RECT box{x, y, x + tw, y + th};
            if (!c.Visible(box)) continue;
            const bool on = (mask & (1 << id)) != 0;
            Round(c.dc, box, c.S(12), on ? col::accentDeep : (c.Hover(box) ? col::panel2 : col::panel), on ? col::accent : col::border);
            Text(c.dc, on ? L"\xE73E" : cards[id].icon, RECT{x + c.S(8), y, x + c.S(28), y + th}, c.u.f.icon, on ? col::ok : col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            Text(c.dc, cards[id].title, RECT{x + c.S(32), y, box.right - c.S(8), y + th}, c.u.f.tiny, on ? col::text : col::sub, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            c.Hit(box, [id] { DashShowHide(id); });
        }
        c.y += ((kDashMonCount + cols - 1) / cols) * (th + gap) + c.S(10);
    }
}
