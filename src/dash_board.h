// dash_board.h - 3.8: the Dashboard as a board of widgets the person arranges: move, resize, remove, add and choose what each
// card shows. The navigation circle can sit among the cards, and the scan is a circle of the same family.
// Included from app.cpp after hub_nav.h. Every figure is a reading of this PC; a missing reading says so.
#pragma once
#include "snow_ecosystem.h"

bool g_boardEdit = false;
int g_boardDrag = -1;                       // the card being dragged (DashBlockId), or -1
std::vector<std::pair<int, RECT>> g_boardRects;   // rebuilt by every paint: where each card is

const wchar_t* const kBoardNames[kDashBlockCount] = {L"Live telemetry", L"Ptah Mods", L"Devices & Magic Engine", L"Studio & security", L"Quick workspace", L"Scan & quick tools", L"Monitor cards", L"Anubis AI", L"Why is my PC slow?", L"Work profile"};
struct SnowIconCap { float cx, cy, r; bool page = true; float hw = 0.f; };   // hw: a pill's flat top, half its length   // page: scrolls with the page (its snow is remembered by its place on the page, not on the screen)
inline std::vector<SnowIconCap> g_snowIconCaps;
inline std::vector<SnowIconCap> g_snowHeaderCaps;   // the title bar's buttons (window buttons, Settings, Anubis): snow settles on them too
// owner: snow settles on every raised button. A pill gets a circle at each end (and one in the middle when it is long).
inline void SnowOnButton(std::vector<SnowIconCap>& to, const RECT& b) {
    const float h = static_cast<float>(b.bottom - b.top), w = static_cast<float>(b.right - b.left), cy = (b.top + b.bottom) * 0.5f;
    // owner: the snow holds along the top of a pill (random places, not the same clumps repeated)
    to.push_back({(b.left + b.right) * 0.5f, cy, std::min(w, h) * 0.5f, true, std::max(0.f, (w - h) * 0.5f)});
}
#include "anubis_card.h"

bool DashBoardOn() {
    if (g_selftest || UiClassic()) return false;
    const ThemeLayout lay = ActiveTheme().layout;
    return Cfg().Bool(L"dashboard.boardOn", lay == ThemeLayout::AetherTopDock || lay == ThemeLayout::VersaIsland);
}
std::vector<DashItem> BoardItems() {
    std::vector<DashItem> v = DashBoardParse(Cfg().Str(L"dashboard.board", L""));
    v.erase(std::remove_if(v.begin(), v.end(), [](const DashItem& item) { return item.id == DbCircle; }), v.end());
    if (!Cfg().Bool(L"dashboard.anubisCard", false)) v = DashBoardWithAnubis(std::move(v));
    return Cfg().Bool(L"dashboard.cockpitAdded", false) ? v : DashBoardWithCockpit(std::move(v));
}
void BoardSave(const std::vector<DashItem>& items) {
    SnapshotLookForUndo(L"Dashboard layout");
    Cfg().SetBool(L"dashboard.anubisCard", true);   // from here on the saved list says whether the Anubis card is there
    Cfg().SetBool(L"dashboard.cockpitAdded", true);
    Cfg().SetStr(L"dashboard.board", DashBoardText(items)); Cfg().Save();
    InvalidateRect(g_wnd, nullptr, FALSE);
}
// What a card shows: a saved list of ids.
std::vector<int> BoardList(const wchar_t* key, const wchar_t* def, int count, size_t maxItems) {
    auto v = HubListParse(Cfg().Str(key, def), count, maxItems);
    if (v.empty()) v = HubListParse(def, count, maxItems);
    return v;
}
std::vector<int> BoardCaps() { return BoardList(L"dashboard.caps", L"1,3,5,7", kHubMetricCount, 6); }
std::vector<int> BoardGraphs() { return BoardList(L"dashboard.graphs", L"0,1,2,3", 4, 4); }
std::vector<int> BoardScanRing() { return BoardList(L"dashboard.scanRing", L"6,5,1", kHubMetricCount, 6); }
std::vector<int> BoardDevRows() { return BoardList(L"dashboard.devRows", L"0,1,2,3", 4, 4); }
std::vector<int> BoardStudioRows() { return BoardList(L"dashboard.studioRows", L"0,1,2,3", 4, 4); }
std::vector<int> BoardQuick() {
    const std::wstring def = std::to_wstring(PSystemCare) + L"," + std::to_wstring(POptimize) + L"," + std::to_wstring(PAppearance) + L"," + std::to_wstring(PApps);
    return BoardList(L"dashboard.quick", def.c_str(), PageCount, 8);
}
const wchar_t* const kBoardGraphNames[4] = {L"CPU load", L"GPU load", L"Memory", L"Disk I/O"};
const wchar_t* const kBoardDevNames[4] = {L"Network", L"Graphics", L"System disk", L"Displays"};
const wchar_t* const kBoardStudioNames[4] = {L"Defender & Firewall", L"Visual theme", L"Ptah", L"Uptime"};

// ---------------------------------------------------------------- menus
enum : int { kBmWidth = 10, kBmEarlier = 20, kBmLater = 21, kBmRemove = 22, kBmEdit = 23, kBmCircle = 24, kBmMonitors = 25, kBmToggles = 26, kBmList = 100, kBmList2 = 300, kBmAdd = 600 };

HMENU BoardChecks(UINT base, int count, const wchar_t* const* names, const std::vector<int>& on, size_t minItems, size_t maxItems) {
    HMENU m = CreatePopupMenu();
    for (int id = 0; id < count; ++id) {
        const bool sel = std::find(on.begin(), on.end(), id) != on.end();
        const bool blocked = sel ? on.size() <= minItems : on.size() >= maxItems;
        AppendMenuW(m, MF_STRING | (sel ? MF_CHECKED : 0) | (blocked ? MF_GRAYED : 0), base + id, names[id]);
    }
    return m;
}
// Right click on a card (or its "..." button while editing): size, place, and what it shows.
void BoardCardMenu(int id) {
    if (g_selftest) return;
    std::vector<DashItem> items = BoardItems();
    const int at = DashBoardFind(items, id);
    if (at < 0) return;
    HMENU menu = CreatePopupMenu();
    auto popup = [&](HMENU sub, const wchar_t* label) { AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), label); };
    switch (id) {
    case DbTelemetry:
        popup(BoardChecks(kBmList, kHubMetricCount, kHubMetricNames, BoardCaps(), 1, 6), L"Readings on top");
        popup(BoardChecks(kBmList2, 4, kBoardGraphNames, BoardGraphs(), 1, 4), L"Graph lines");
        break;
    case DbHealth: popup(BoardChecks(kBmList, kHubMetricCount, kHubMetricNames, BoardScanRing(), 1, 6), L"Readings in the scan ring"); break;
    case DbDevices: popup(BoardChecks(kBmList, 4, kBoardDevNames, BoardDevRows(), 1, 4), L"Rows"); break;
    case DbStudio: popup(BoardChecks(kBmList, 4, kBoardStudioNames, BoardStudioRows(), 1, 4), L"Rows"); break;
    case DbQuick: {
        const std::vector<int> quick = BoardQuick();
        HMENU all = CreatePopupMenu();
        for (const auto& s : kNav) {
            HMENU sub = CreatePopupMenu();
            for (int p : s.pages) {
                const bool sel = std::find(quick.begin(), quick.end(), p) != quick.end();
                AppendMenuW(sub, MF_STRING | (sel ? MF_CHECKED : 0) | ((sel ? quick.size() <= 1 : quick.size() >= 8) ? MF_GRAYED : 0), kBmList + p, NavChildName(p));
            }
            AppendMenuW(all, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), s.name);
        }
        popup(all, L"Buttons (up to 8)");
        AppendMenuW(menu, MF_STRING | (Cfg().Bool(L"dashboard.quickToggles", true) ? MF_CHECKED : 0), kBmToggles, L"Sidebar and Mini monitor switches");
        break; }
    case DbCircle:
        popup(BoardChecks(kBmList, kHubMetricCount, kHubMetricNames, HubRingList(), 1, 8), L"Readings in the ring");
        AppendMenuW(menu, MF_STRING, kBmCircle, L"Shape, colour and buttons\x2026");
        break;
    case DbMonitors: AppendMenuW(menu, MF_STRING, kBmMonitors, g_dashCustomizeOpen ? L"Close the monitor card settings" : L"Choose the monitor cards and their look\x2026"); break;
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    if (id != DbMonitors) {
        HMENU width = CreatePopupMenu();
        const wchar_t* names[3] = {L"One third", L"Two thirds", L"Full width"};
        for (int w = 1; w <= 3; ++w) AppendMenuW(width, MF_STRING | (items[at].span == w ? MF_CHECKED : 0), kBmWidth + w, names[w - 1]);
        popup(width, L"Width");
    }
    AppendMenuW(menu, MF_STRING | (at == 0 ? MF_GRAYED : 0), kBmEarlier, L"Move earlier");
    AppendMenuW(menu, MF_STRING | (at + 1 >= static_cast<int>(items.size()) ? MF_GRAYED : 0), kBmLater, L"Move later");
    AppendMenuW(menu, MF_STRING, kBmRemove, L"Remove from the dashboard");
    if (!g_boardEdit) AppendMenuW(menu, MF_STRING, kBmEdit, L"Edit the whole dashboard");

    POINT pt; GetCursorPos(&pt); SetForegroundWindow(g_wnd);
    const int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, g_wnd, nullptr);
    DestroyMenu(menu);
    if (!cmd) return;
    items = BoardItems();   // the menu pumps messages
    const int now = DashBoardFind(items, id);
    if (now < 0) return;
    auto store = [](const wchar_t* key, const std::vector<int>& v) { SnapshotLookForUndo(L"Dashboard card"); Cfg().SetStr(key, HubListText(v)); Cfg().Save(); };
    if (cmd > kBmWidth && cmd <= kBmWidth + 3) { items[now].span = DashClampSpan(id, cmd - kBmWidth); BoardSave(items); }
    else if (cmd == kBmEarlier) BoardSave(DashBoardMove(items, now, now - 1));
    else if (cmd == kBmLater) BoardSave(DashBoardMove(items, now, now + 1));
    else if (cmd == kBmRemove) BoardSave(DashBoardToggle(items, id));
    else if (cmd == kBmEdit) g_boardEdit = true;
    else if (cmd == kBmCircle) NavGo(PAppMaterial);
    else if (cmd == kBmMonitors) g_dashCustomizeOpen = !g_dashCustomizeOpen;
    else if (cmd == kBmToggles) { SnapshotLookForUndo(L"Dashboard card"); Cfg().SetBool(L"dashboard.quickToggles", !Cfg().Bool(L"dashboard.quickToggles", true)); Cfg().Save(); }
    else if (cmd >= kBmList2 && cmd < kBmList2 + 4) store(L"dashboard.graphs", HubListToggle(BoardGraphs(), cmd - kBmList2, 1, 4));
    else if (cmd >= kBmList && cmd < kBmList + 200) {
        const int pick = cmd - kBmList;
        if (id == DbTelemetry) store(L"dashboard.caps", HubListToggle(BoardCaps(), pick, 1, 6));
        else if (id == DbHealth) store(L"dashboard.scanRing", HubListToggle(BoardScanRing(), pick, 1, 6));
        else if (id == DbDevices) store(L"dashboard.devRows", HubListToggle(BoardDevRows(), pick, 1, 4));
        else if (id == DbStudio) store(L"dashboard.studioRows", HubListToggle(BoardStudioRows(), pick, 1, 4));
        else if (id == DbQuick) store(L"dashboard.quick", HubListToggle(BoardQuick(), pick, 1, 8));
        else if (id == DbCircle) store(L"nav.hubRing", HubListToggle(HubRingList(), pick, 1, 8));
    }
    InvalidateRect(g_wnd, nullptr, FALSE);
}
void BoardAddMenu() {
    if (g_selftest) return;
    const std::vector<DashItem> items = BoardItems();
    HMENU menu = CreatePopupMenu();
    int n = 0;
    for (int id = 0; id < kDashBlockCount; ++id) if (id != DbCircle && DashBoardFind(items, id) < 0) { AppendMenuW(menu, MF_STRING, kBmAdd + id, kBoardNames[id]); ++n; }
    if (!n) AppendMenuW(menu, MF_STRING | MF_GRAYED, 1, L"Every widget is already on the dashboard");
    POINT pt; GetCursorPos(&pt); SetForegroundWindow(g_wnd);
    const int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, g_wnd, nullptr);
    DestroyMenu(menu);
    if (cmd >= kBmAdd && cmd < kBmAdd + kDashBlockCount) BoardSave(DashBoardToggle(BoardItems(), cmd - kBmAdd));
}
bool BoardRightClick(POINT p) {
    if (g_page != PDashboard || g_sectionScreen >= 0 || !DashBoardOn()) return false;
    const RECT cr = ContentRect();
    if (!PtInRect(&cr, p)) return false;
    for (const auto& [id, r] : g_boardRects) if (PtInRect(&r, p)) { BoardCardMenu(id); return true; }
    return false;
}

// ---------------------------------------------------------------- shared drawing
// 3D glowing circle (matches the glowing Anubis pill in the top bar: radial halo + glass fill + bright rim).
void BoardGlowCircle(Ctx& c, const RECT& r, COLORREF tone, bool strong = true) {
    const int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, rad = (r.right - r.left) / 2;
    if (strong) Halo(c.dc, cx, cy, rad + c.S(9), tone, .34f * GlowK());
    if (c.dc.d2d()) {
        const D2D1_ELLIPSE el = D2D1::Ellipse(D2D1::Point2F(static_cast<float>(cx), static_cast<float>(cy)), static_cast<float>(rad), static_cast<float>(rad));
        c.dc.d->dc->FillEllipse(el, c.dc.d->Brush(tone, strong ? .15f : .08f));
        c.dc.d->dc->DrawEllipse(el, c.dc.d->Brush(tone, strong ? .95f : .55f), strong ? 1.8f : 1.2f);
        // Subtle 3D top specular highlight arc
        if (strong && rad >= c.S(10)) {
            DashArc(c.dc, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(rad) - 1.5f, -145.f, 110.f, RGB(255, 255, 255), 1.2f, .28f);
        }
    } else {
        Round(c.dc, r, rad * 2, Mix(col::panel2, tone, .20), tone);
    }
}

// Draws a rounded card with an optional circular concave cutout around (cutCx, cutCy, cutR) preserving full frosted glass transparency.
void BoardCarvedCard(Ctx& c, const RECT& r, int rad, COLORREF fill, COLORREF edge, float cutCx = 0.f, float cutCy = 0.f, float cutR = 0.f) {
    if (cutR <= 0.f || !c.dc.d2d()) {
        Round(c.dc, r, rad, fill, edge);
        return;
    }
    if (c.dc.d->logCards && fill == col::panel) c.dc.d->cardLog.push_back(D2DRect(r));
    if (g_cardBackdropHook && (fill == col::panel || fill == col::panel2 || fill == col::side)) g_cardBackdropHook(c.dc, r, rad);
    ID2D1Factory1* f = c.dc.d->f.Get();
    ID2D1DeviceContext* dc = c.dc.d->dc.Get();
    const float rr = static_cast<float>(rad) / 2.f;
    ComPtr<ID2D1RoundedRectangleGeometry> rrg;
    ComPtr<ID2D1EllipseGeometry> el;
    ComPtr<ID2D1PathGeometry> path;
    if (FAILED(f->CreateRoundedRectangleGeometry(D2D1::RoundedRect(D2DRect(r), rr, rr), &rrg)) ||
        FAILED(f->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cutCx, cutCy), cutR, cutR), &el)) ||
        FAILED(f->CreatePathGeometry(&path))) {
        Round(c.dc, r, rad, fill, edge);
        return;
    }
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(path->Open(&sink)) ||
        FAILED(rrg->CombineWithGeometry(el.Get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr, sink.Get())) ||
        FAILED(sink->Close())) {
        Round(c.dc, r, rad, fill, edge);
        return;
    }
    const float baseFillAlpha = ActiveTheme().isUltraGlass ? 0.30f : GlassAlpha(fill);
    const float fillAlpha = (g_cardFillOpacity >= 0.f) ? std::clamp(g_cardFillOpacity, 0.05f, 1.0f) : baseFillAlpha;
    dc->FillGeometry(path.Get(), c.dc.d->Brush(fill, fillAlpha));
    const float cw = static_cast<float>(r.right - r.left), ch = static_cast<float>(r.bottom - r.top);
    if (auto* sg = c.dc.d->Gradient(RGB(255, 255, 255), 0.035f, RGB(255, 255, 255), 0.0f,
                                    D2D1::Point2F(static_cast<float>(r.left), static_cast<float>(r.top)),
                                    D2D1::Point2F(r.left + cw * 0.45f, r.top + ch * 0.55f))) {
        dc->FillGeometry(path.Get(), sg);
    }
    const POINT cur = c.dc.d->cursorLocal;
    const bool cardHovered = cur.x >= r.left - kGlowReach && cur.x <= r.right + kGlowReach && cur.y >= r.top - kGlowReach && cur.y <= r.bottom + kGlowReach;
    float glowMx = (r.left + r.right) * 0.5f, glowMy = (r.top + r.bottom) * 0.5f;
    const float hovT = CardHoverGlow(r, cur, cardHovered, glowMx, glowMy);
    if (hovT > 0.01f) {
        ComPtr<ID2D1Layer> clipL;
        if (SUCCEEDED(dc->CreateLayer(&clipL))) {
            dc->PushLayer(D2D1::LayerParameters(D2DRect(r), path.Get()), clipL.Get());
            c.dc.d->Halo(glowMx, glowMy, std::max(cw, ch) * 0.60f,
                         Mix(col::accent, RGB(255, 255, 255), 0.55), 0.14f * hovT);
            dc->PopLayer();
        }
    }
    ID2D1Brush* borderBrush = nullptr;
    const COLORREF hiCol = Mix(col::accent, RGB(255, 255, 255), 0.42);
    const float baseHi = edge == col::borderHi ? 0.58f : 0.42f;
    if (hovT > 0.01f) {
        const float ox = (glowMx < (r.left + r.right) * 0.5f) ? static_cast<float>(r.right) : static_cast<float>(r.left);
        const float oy = (glowMy < (r.top + r.bottom) * 0.5f) ? static_cast<float>(r.bottom) : static_cast<float>(r.top);
        borderBrush = static_cast<ID2D1Brush*>(c.dc.d->Gradient(hiCol, baseHi + (0.80f - baseHi) * hovT, col::border, 0.14f + 0.04f * hovT,
                                                                D2D1::Point2F(glowMx, glowMy), D2D1::Point2F(ox, oy)));
    } else {
        borderBrush = static_cast<ID2D1Brush*>(c.dc.d->Gradient(hiCol, baseHi, col::border, 0.14f,
                                                                D2D1::Point2F(static_cast<float>(r.left), static_cast<float>(r.top)),
                                                                D2D1::Point2F(r.left + cw * 0.35f, static_cast<float>(r.bottom))));
    }
    dc->DrawGeometry(path.Get(), borderBrush ? borderBrush : c.dc.d->Brush(edge, edge == col::border ? 0.55f : 0.85f), 1.10f + 0.20f * hovT);
}

// A ring of readings, one arc each. Returns the segment under the pointer, or -1.
int BoardRing(Ctx& c, int cx, int cy, int R, float thick, const std::vector<int>& ids, uint64_t anim) {
    static const COLORREF perMetric[kHubMetricCount] = {RGB(255, 196, 46), RGB(96, 165, 250), RGB(251, 146, 60), RGB(52, 211, 153), RGB(45, 212, 191), RGB(167, 139, 250), RGB(125, 200, 255), RGB(74, 222, 128), RGB(250, 204, 21), RGB(244, 114, 182)};
    const int n = static_cast<int>(ids.size());
    if (n <= 0) return -1;
    const int colour = Cfg().Int(L"nav.hubRingColor", 0, 0, 2), style = Cfg().Int(L"nav.hubRingStyle", 0, 0, 2);
    const float ringR = R - thick / 2.f - 1.f;
    const int over = c.u.mouse.y >= c.clip.top && c.u.mouse.y < c.clip.bottom
                         ? HubRingHit(c.u.mouse.x - cx, c.u.mouse.y - cy, static_cast<int>(ringR - thick), R + c.S(4), n) : -1;
    const float gap = n == 1 ? 0.f : 9.f;
    for (int i = 0; i < n; ++i) {
        const HubMetricView m = HubMetric(ids[i]);
        const COLORREF cc = colour == 1 ? col::accent : colour == 2 ? perMetric[ids[i]] : m.state;
        const float span = 360.f / n - gap, from = -90.f + i * 360.f / n + gap / 2;
        const float lit = m.pct < 0 ? 0.f : span * static_cast<float>(RollValue(anim + ids[i], m.pct)) / 100.f;
        const float w = thick + (over == i ? thick * .45f : 0.f);
        const float fx = static_cast<float>(cx), fy = static_cast<float>(cy);
        if (style == 1) {
            const int ticks = std::max(3, static_cast<int>(span / 8.f));
            for (int k = 0; k < ticks; ++k) {
                const bool on = m.pct >= 0 && k * 100 < m.pct * ticks;
                if (on && GlowK() > 0.f) DashArc(c.dc, fx, fy, ringR, from + k * span / ticks, span / ticks * .55f, cc, w * 2.6f, .12f * GlowK());
                DashArc(c.dc, fx, fy, ringR, from + k * span / ticks, span / ticks * .55f, on ? cc : col::track, w);
            }
        } else {
            DashArc(c.dc, fx, fy, ringR, from, span, col::track, style == 2 ? std::max(1.5f, thick * .35f) : w);
            const float lw = style == 2 ? thick * .7f : w;
            if (GlowK() > 0.f && lit > .5f) {   // 4.1.0.7 (owner): the lit lines shine around themselves, like the other lights
                DashArc(c.dc, fx, fy, ringR, from, lit, cc, lw * 3.2f, .07f * GlowK());
                DashArc(c.dc, fx, fy, ringR, from, lit, cc, lw * 2.0f, .14f * GlowK());
            }
            DashArc(c.dc, fx, fy, ringR, from, lit, cc, lw);
        }
    }
    return over;
}
// The reading under the pointer, written in the middle of a ring.
void BoardRingCentre(Ctx& c, const RECT& core, int id) {
    const HubMetricView m = HubMetric(id);
    const std::wstring big = m.pct < 0 ? L"\x2014" : id == 7 ? std::to_wstring(m.pct) + L"%" : m.value.substr(0, m.value.find(L' '));
    const int mid = (core.top + core.bottom) / 2;
    Text(c.dc, big, RECT{core.left, mid - c.S(22), core.right, mid + c.S(4)}, c.u.f.h2, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    Text(c.dc, m.name, RECT{core.left, mid + c.S(4), core.right, mid + c.S(24)}, c.u.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
}
void BoardTitle(Ctx& c, const RECT& r, const wchar_t* title) {
    Text(c.dc, title, RECT{r.left + c.S(18), r.top + c.S(12), r.right - c.S(18), r.top + c.S(36)}, c.u.f.btn, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

void BoardStartScan() {
    g_healthWorker.Start(g_wnd, WM_HEALTHSCAN, g_usage);
    CareStartScanHere();
}
#include "scan_radar.h"
// The scan, as a circle: readings around it, one large button inside. While the scan runs the circle turns and counts.
#include "mod_preview.h"
struct ScanOrbitHover {
    bool active = false;
    bool toolOn = false;
    const wchar_t* icon = L"";
    std::wstring title;
    std::wstring desc;
    int toolIdx = -1;
};

inline bool g_boardResting = false;   // the board is not being used: the circle and the icons around it stand still
inline float BoardBreath(float periodMs = 3200.f) { return g_boardResting ? .5f : BreathK(periodMs); }
void DrawScanCircle(Ctx& c, const Cache& s, int cx, int cy, int R, const ScanOrbitHover& orbHov = {}) {
    const CareView v = Care().Snapshot();
    const bool scanning = g_healthWorker.IsScanning() || v.phase == 1;
    const std::vector<int> ring = BoardScanRing();
    const float thick = static_cast<float>(std::max(c.S(6), R / 11));
    // 4.0.3.9: Thermal & CPU-load reactive breathing halo around the central Scan circle
    const bool hotErr = g_read.present && g_read.cpuTemp >= 92.0;
    const bool hotWarn = (g_read.present && g_read.cpuTemp >= 80.0) || g_usage.cpu >= 88.0;
    const COLORREF stateCol = scanning ? col::accent
        : hotErr ? col::err
        : (s.healthDone && s.health.score >= 3) ? col::err
        : (hotWarn || (s.healthDone && s.health.score == 2)) ? col::warn
        : !s.healthDone ? col::accent
        : col::ok;
    // owner: when nobody is using the board (mouse away from the circle, no scan, nothing hovered) the circle and the icons around it
    // stand still: no breathing, no floating icon, no glitch, no reading changing every few seconds. The centre says "Ready".
    {
        const double rdx = c.u.mouse.x - cx, rdy = c.u.mouse.y - cy;
        const bool nearCircle = c.u.mouse.x >= 0 && std::sqrt(rdx * rdx + rdy * rdy) < R + c.S(150);
        g_boardResting = !scanning && !g_scanAnimating && ((!nearCircle && !HoverStoryShown().active) || (g_wnd && GetForegroundWindow() != g_wnd));
    }
    const float breath = (g_anim.level == MotionOff || g_boardResting) ? 0.5f : (0.5f + 0.5f * std::sin(static_cast<float>(GetTickCount64()) / 420.f));
    if (g_anim.level != MotionOff && g_wnd && !g_boardResting) BoardSpinIn(33);

    Halo(c.dc, cx, cy, R + c.S(18) + static_cast<int>(c.S(8) * breath), stateCol, (0.14f + 0.16f * breath) * GlowK());
    if (c.dc.d2d()) {
        const float outerR = static_cast<float>(R + c.S(3));
        const D2D1_ELLIPSE outerEl = D2D1::Ellipse(D2D1::Point2F(static_cast<float>(cx), static_cast<float>(cy)), outerR, outerR);
        c.dc.d->dc->FillEllipse(outerEl, c.dc.d->Brush(col::overlay, 0.22f));
        c.dc.d->dc->DrawEllipse(outerEl, c.dc.d->Brush(stateCol, 0.28f + 0.28f * breath), 1.2f);
        // A3: subtle concentric optical ticks at 0/90/180/270 deg in stateCol
        const float tickIn = outerR - c.S(2), tickOut = outerR + c.S(4);
        auto* tickBr = c.dc.d->Brush(stateCol, (0.38f + 0.35f * breath) * std::max(0.25f, GlowK()));
        for (int ti = 0; ti < 4; ++ti) {
            const float a = ti * 1.5707963f;
            const float cs = std::cos(a), sn = std::sin(a);
            c.dc.d->dc->DrawLine(D2D1::Point2F(cx + cs * tickIn, cy + sn * tickIn), D2D1::Point2F(cx + cs * tickOut, cy + sn * tickOut), tickBr, 1.5f);
        }
    } else {
        Round(c.dc, RECT{cx - R - c.S(3), cy - R - c.S(3), cx + R + c.S(3), cy + R + c.S(3)}, (R + c.S(3)) * 2, col::overlay, col::borderHi);
    }
    const int over = BoardRing(c, cx, cy, R, thick, ring, kHubAnimId + 0x400);
    const int coreR = R - static_cast<int>(thick) - c.S(8);
    const RECT core{cx - coreR, cy - coreR, cx + coreR, cy + coreR};
    const bool hov = c.Hover(core) && over < 0;
    const float press = g_anim.To(kHubAnimId + 0x480, hov ? 1.f : 0.f, 180);
    if (c.dc.d2d()) {
        const D2D1_ELLIPSE coreEl = D2D1::Ellipse(D2D1::Point2F(static_cast<float>(cx), static_cast<float>(cy)), static_cast<float>(coreR), static_cast<float>(coreR));
        c.dc.d->dc->FillEllipse(coreEl, c.dc.d->Brush(hov ? col::accentDeep : col::panel2, hov ? 0.56f : 0.38f));
        c.dc.d->dc->FillEllipse(coreEl, c.dc.d->Brush(stateCol, 0.04f + 0.07f * breath));
        c.dc.d->dc->DrawEllipse(coreEl, c.dc.d->Brush(hov ? col::accent : stateCol, 0.45f + 0.45f * breath), 1.5f + 0.7f * breath);
    } else {
        Round(c.dc, core, coreR * 2, hov ? col::accentDeep : col::panel2, hov || scanning ? col::accent : col::borderHi);
    }
    if (press > .02f) DashArc(c.dc, static_cast<float>(cx), static_cast<float>(cy), coreR + c.S(3) * press, 0, 360, col::accent, 1.6f, .7f * press);
    // the radar stays until the rolling number has reached 100, so a quick scan is still seen to finish
    const bool finishing = !scanning && g_scanAnimating && v.phase == 2 && g_scanShown < 99.9f;
    const bool radar = scanning || finishing;
    if (radar) {
        // Spinning luminous comet light around the Scan Circle while scanning
        const float spin = std::fmod(static_cast<float>(GetTickCount64()) / 4.2f, 360.f);
        const float rRing = static_cast<float>(R) + c.S(2);
        DashArc(c.dc, static_cast<float>(cx), static_cast<float>(cy), rRing, spin - 110.f, 50.f, col::accent, 2.5f, 0.24f);
        DashArc(c.dc, static_cast<float>(cx), static_cast<float>(cy), rRing, spin - 60.f, 40.f, col::accent, 3.2f, 0.58f);
        DashArc(c.dc, static_cast<float>(cx), static_cast<float>(cy), rRing, spin - 20.f, 22.f, RGB(220, 248, 255), 3.8f, 0.96f);
    }
    const bool haveTotal = v.total > 0;
    if (radar) {
        if (!g_scanAnimating) { g_scanShown = 0.f; g_scanPaintAt = 0; }
        if (haveTotal) ScanNumberStep(finishing ? 100.f : static_cast<float>(v.done * 100 / v.total), GetTickCount64());
        ScanRadarDraw(c, cx, cy, coreR - c.S(2), v, haveTotal);
        if (g_wnd) BoardSpinIn(33, true);
    }
    if (g_scanAnimating && !radar) g_scanDoneAt = GetTickCount64();   // the radar just ended: the finished picture animates from now
    g_scanAnimating = radar;

    // 4.0.3.8 (owner): track orbital tool hover transitions so leaving an icon triggers a crisp 280ms glitch back to "Scan"
    static std::wstring s_lastStory;
    static ULONGLONG s_orbGlitchAt = 0;
    // 4.1.0.5 (owner): while the mouse is away from the board, the circle reads the PC by itself: every five seconds another
    // reading (random order), with the same glitch. The moment the mouse comes near, hovering takes over again.
    const HoverStory& hoverStory = HoverStoryShown();
    HoverStory idleStory;
    {
        const POINT m = c.u.mouse;
        const double dx = m.x - cx, dy = m.y - cy;
        const bool nearBoard = m.x >= 0 && std::sqrt(dx * dx + dy * dy) < R + c.S(150);
        if (!hoverStory.active && !nearBoard && !radar && over < 0) {
            // owner: at rest the circle holds one steady word and does not change or move (it used to read the PC every 5 s with a glitch)
            HoverStory& h = idleStory; h.active = true; h.key = L"idle:ready"; h.icon = L"\xE73E"; h.title = L"Ready"; h.desc = L"Move over a circle for details"; h.tone = 0;
        }
    }
    const HoverStory& story = idleStory.active ? idleStory : hoverStory;
    const std::wstring curStory = (!radar && over < 0 && story.active) ? story.key : std::wstring();
    if (curStory != s_lastStory) {
        s_orbGlitchAt = GetTickCount64();
        s_lastStory = curStory;
    }
    const ULONGLONG glitchAge = s_orbGlitchAt ? (GetTickCount64() - s_orbGlitchAt) : 99999;
    const float glitchT = (g_anim.level != MotionOff && glitchAge < 280 && !g_boardResting) ? (1.f - static_cast<float>(glitchAge) / 280.f) : 0.f;
    if (glitchT > 0.f && g_wnd) BoardSpinIn(25);

    if (over >= 0 && !radar) BoardRingCentre(c, core, ring[over]);
    else if (!radar && story.active) {
        // Holographic preview inside the Scan circle core: a mod, a tool, a top-bar circle or a header button
        const COLORREF hTone = story.tone == 2 ? col::err : story.tone == 1 ? col::warn : (story.on || story.tone == 0) ? col::ok : col::accent;
        if (c.dc.d2d()) {
            c.dc.d->Halo(static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(coreR), hTone, 0.22f);
            const D2D1_ELLIPSE innerEl = D2D1::Ellipse(D2D1::Point2F(static_cast<float>(cx), static_cast<float>(cy)), static_cast<float>(coreR - c.S(3)), static_cast<float>(coreR - c.S(3)));
            c.dc.d->dc->DrawEllipse(innerEl, c.dc.d->Brush(hTone, 0.45f), 1.0f);
        }
        const int gx = glitchT > 0.f ? static_cast<int>(((glitchAge / 28) % 2 ? 1 : -1) * c.S(3) * glitchT) : 0;
        const float t = static_cast<float>(GetTickCount64() % 600000) / 1000.f;
        if (story.scene >= 0 && c.dc.d2d()) {   // a mod: its moving picture
            const D2D1_RECT_F box = D2D1::RectF(cx - coreR * .58f + gx, cy - coreR * .74f, cx + coreR * .58f + gx, cy - coreR * .10f);
            ModSceneDraw(c, box, static_cast<ModScene>(story.scene), t);
        } else {   // the icon, floating and breathing
            const bool still = g_anim.level == MotionOff || g_boardResting;
            const int bob = still ? 0 : static_cast<int>(std::sin(t * 2.2f) * c.S(3));
            const bool rows = !story.web.empty();
            const int ic = coreR * (rows ? 18 : 26) / 100, icy = cy - coreR * (rows ? 32 : 44) / 100;
            if (c.dc.d2d()) c.dc.d->Halo(static_cast<float>(cx), static_cast<float>(icy + bob), static_cast<float>(ic + c.S(8)), hTone, .18f + (still ? 0.f : .10f * std::sin(t * 2.2f)));
            Text(c.dc, story.icon, RECT{cx - ic + gx, icy - ic + bob, cx + ic + gx, icy + ic + bob}, story.icon.size() > 1 ? c.u.f.h1 : c.u.f.iconBig, hTone,   // two units: an emoji (the Bastet cat)
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        // 4.2.1.9 (owner): nothing is written outside the circle: each line gets the width the circle has at its height
        auto room = [&](int top, int bottom) {
            const int d = std::max(std::abs(top - cy), std::abs(bottom - cy)), r = coreR - c.S(5);
            return d >= r ? c.S(20) : static_cast<int>(2.0 * std::sqrt(static_cast<double>(r) * r - static_cast<double>(d) * d));
        };
        const bool marks = !story.web.empty();
        const RECT tr{0, cy - c.S(marks ? 2 : 10), 0, cy + c.S(marks ? 20 : 12)};
        const int tw = room(tr.top, tr.bottom);
        Text(c.dc, story.title, RECT{cx - tw / 2 + gx, tr.top, cx + tw / 2 + gx, tr.bottom}, TextWidth(c.dc, story.title, c.u.f.btn) > tw ? c.u.f.tiny : c.u.f.btn,
             story.tone >= 0 ? hTone : story.on ? col::ok : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (!marks)
            Text(c.dc, story.desc, RECT{cx - coreR * 68 / 100, cy + c.S(12), cx + coreR * 68 / 100, cy + coreR * 84 / 100}, c.u.f.tiny, col::sub, DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS);
        else {   // under Anubis's state, written round the circle's edge: browsers along the top, API keys along the bottom
            auto round_ = [&](bool top, const wchar_t* glyph_, const std::wstring& word, bool ok) {
                if (!c.dc.d2d()) { Text(c.dc, word, RECT{cx - coreR, cy + c.S(top ? 22 : 40), cx + coreR, cy + c.S(top ? 40 : 58)}, c.u.f.tiny, col::sub, DT_CENTER | DT_SINGLELINE); return; }
                const float r = static_cast<float>(coreR - c.S(13)), perPx = 57.2958f / r, most = 158.f;   // degrees for one pixel along the edge
                const float iconW = static_cast<float>(c.S(19));
                std::vector<float> w; float total = iconW;
                for (const wchar_t ch : word) { w.push_back(static_cast<float>(TextWidth(c.dc, std::wstring(1, ch), c.u.f.tiny))); total += w.back(); }
                std::wstring shown = word;
                while (!shown.empty() && total * perPx > most) { total -= w[shown.size() - 1]; shown.pop_back(); }
                if (shown.size() < word.size() && shown.size() > 1) shown.back() = L'\x2026';
                ID2D1DeviceContext* d2 = c.dc.d->dc.Get();
                D2D1_MATRIX_3X2_F old; d2->GetTransform(&old);
                float along = -total * perPx / 2;
                auto put = [&](const std::wstring& t, float width, HFONT font, COLORREF tone) {
                    const float deg = along + width * perPx / 2, rad = deg / 57.2958f;
                    const float x = cx + r * std::sin(rad), y = top ? cy - r * std::cos(rad) : cy + r * std::cos(rad);
                    d2->SetTransform(D2D1::Matrix3x2F::Rotation(top ? deg : -deg, D2D1::Point2F(x, y)) * *D2D1::Matrix3x2F::ReinterpretBaseType(&old));
                    const int half = static_cast<int>(width / 2) + c.S(3), ix = static_cast<int>(x), iy = static_cast<int>(y);
                    Text(c.dc, t, RECT{ix - half, iy - c.S(10), ix + half, iy + c.S(10)}, font, tone, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    along += width * perPx;
                };
                put(glyph_, iconW, c.u.f.icon, ok ? col::ok : col::faint);
                for (size_t i = 0; i < shown.size(); ++i) put(shown.substr(i, 1), w[i], c.u.f.tiny, ok ? col::text : col::sub);
                d2->SetTransform(old);
            };
            round_(true, story.webIcon.c_str(), story.web, story.webOn);
            round_(false, story.keyIcon.c_str(), story.key_, story.keyOn);
        }
        if (g_wnd && !g_boardResting) BoardSpinIn(30);
    } else if (!radar) {
        std::wstring big, small_; COLORREF tone = col::text;
        const int gx = glitchT > 0.f ? static_cast<int>(((glitchAge / 24) % 2 ? 1 : -1) * c.S(4) * glitchT) : 0;
        if (s.healthDone) {
            tone = s.health.score >= 3 ? col::err : s.health.score == 2 ? col::warn : col::ok;
            big = s.health.label;
            int attention = 0; std::wstring topIssue;
            for (const auto& f : s.health.findings) if (f.severity >= 2) { ++attention; if (topIssue.empty()) topIssue = f.text; }
            small_ = attention ? std::to_wstring(attention) + (attention == 1 ? L" issue found" : L" issues found") : std::wstring(L"All clear");
            const wchar_t* badge = s.health.score >= 3 ? L"CRITICAL" : s.health.score == 2 ? L"WARNING" : L"GOOD";
            const int bw = std::min(coreR * 11 / 10, TextWidth(c.dc, badge, c.u.f.tiny) + c.S(18));
            const RECT bRect{cx - bw / 2, cy - c.S(34), cx + bw / 2, cy - c.S(16)};
            Round(c.dc, bRect, c.S(10), Mix(col::panel2, tone, .25), tone);
            Text(c.dc, badge, bRect, c.u.f.tiny, tone, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            const ULONGLONG age = g_scanDoneAt ? GetTickCount64() - g_scanDoneAt : 99999;
            if (ScanDoneDraw(c, cx, cy, coreR, tone, s.health.score < 2, age) && g_wnd) BoardSpinIn(33);
            if (glitchT > 0.05f) {
                Text(c.dc, big, RECT{core.left + c.S(4) - gx, cy - c.S(10), core.right - c.S(4) - gx, cy + c.S(14)}, c.u.f.h2, RGB(255, 48, 64), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                Text(c.dc, big, RECT{core.left + c.S(4) + gx, cy - c.S(10), core.right - c.S(4) + gx, cy + c.S(14)}, c.u.f.h2, RGB(48, 160, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
            Text(c.dc, big, RECT{core.left + c.S(4) + gx / 2, cy - c.S(10), core.right - c.S(4) + gx / 2, cy + c.S(14)}, c.u.f.h2, tone, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(c.dc, small_, RECT{core.left + c.S(4), cy + c.S(14), core.right - c.S(4), cy + c.S(30)}, c.u.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(c.dc, topIssue.empty() ? L"Tap to scan again" : topIssue, RECT{core.left + c.S(8), cy + c.S(30), core.right - c.S(8), cy + c.S(46)}, c.u.f.tiny, col::faint, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            big = L"Scan"; small_ = L"Not scanned yet";
            if (glitchT > 0.05f) {
                Text(c.dc, big, RECT{core.left + c.S(4) - gx, cy - c.S(26), core.right - c.S(4) - gx, cy + c.S(6)}, c.u.f.h2, RGB(255, 48, 64), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                Text(c.dc, big, RECT{core.left + c.S(4) + gx, cy - c.S(26), core.right - c.S(4) + gx, cy + c.S(6)}, c.u.f.h2, RGB(48, 160, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
            Text(c.dc, big, RECT{core.left + c.S(4) + gx / 2, cy - c.S(26), core.right - c.S(4) + gx / 2, cy + c.S(6)}, c.u.f.h2, tone, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(c.dc, small_, RECT{core.left + c.S(4), cy + c.S(8), core.right - c.S(4), cy + c.S(30)}, c.u.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }
    // Signature SetupIntro / Anubis glitch pass: torn horizontal bands, 3px scanlines & 0x70BCFF light bars
    if (glitchT > 0.05f && !radar && c.dc.d2d()) {
        ID2D1DeviceContext* d2 = c.dc.d->dc.Get();
        ComPtr<ID2D1EllipseGeometry> clipEl;
        ComPtr<ID2D1Layer> clipL;
        if (SUCCEEDED(c.dc.d->f->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(static_cast<float>(cx), static_cast<float>(cy)), static_cast<float>(coreR), static_cast<float>(coreR)), &clipEl)) &&
            SUCCEEDED(d2->CreateLayer(&clipL))) {
            d2->PushLayer(D2D1::LayerParameters(D2DRect(core), clipEl.Get()), clipL.Get());
            // Subtle dark scanlines every 3px (exact SetupIntro::Glitch style)
            auto* scanB = c.dc.d->Brush(RGB(0, 0, 0), 0.22f * glitchT);
            for (int sy = core.top; sy < core.bottom; sy += 3)
                d2->DrawLine(D2D1::Point2F(static_cast<float>(core.left), static_cast<float>(sy)),
                             D2D1::Point2F(static_cast<float>(core.right), static_cast<float>(sy)), scanB, 1.0f);
            // Torn horizontal colour-split bands + bright 0x70BCFF light bars
            uint32_t seed = static_cast<uint32_t>(glitchAge / 24) * 2246822519u + 7u;
            auto nextR = [&]() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
            const int coreH = std::max<int>(1, coreR * 2);
            const int coreW = std::max<int>(1, coreR * 2);
            for (int k = 0; k < 5; ++k) {
                const float sy = static_cast<float>(core.top) + static_cast<float>(nextR() % static_cast<uint32_t>(coreH));
                const float sh = static_cast<float>(c.S(2) + (nextR() % static_cast<uint32_t>(std::max<int>(1, c.S(5)))));
                const float sx = static_cast<float>(core.left) + static_cast<float>(nextR() % static_cast<uint32_t>(std::max<int>(1, coreW / 2)));
                const float sw = static_cast<float>(coreW / 3 + static_cast<int>(nextR() % static_cast<uint32_t>(std::max<int>(1, coreW / 2))));
                const COLORREF gc = (k < 3) ? RGB(112, 188, 255) : (k == 3 ? RGB(255, 48, 64) : RGB(48, 160, 255));
                d2->FillRectangle(D2D1::RectF(sx, sy, sx + sw, sy + (k < 3 ? 2.0f : sh)),
                                  c.dc.d->Brush(gc, (k < 3 ? 0.72f : 0.28f) * glitchT));
            }
            d2->PopLayer();
        }
    }
    // 4.2.5 (owner): the mods' round shine, once each time AnkhCore is brought to the front, and only from the Scan circle
    if (g_boardRippleAt && g_anim.level != MotionOff && c.dc.d2d()) {
        const float p = (GetTickCount64() - g_boardRippleAt) / 900.f;
        if (p >= 1.f) g_boardRippleAt = 0;
        else {
            const float rr = coreR + (R * 2.4f - coreR) * (1.f - (1.f - p) * (1.f - p)), fade = (1.f - p) * (1.f - p);
            const D2D1_ELLIPSE el = D2D1::Ellipse(D2D1::Point2F(static_cast<float>(cx), static_cast<float>(cy)), rr, rr);
            c.dc.d->dc->DrawEllipse(el, c.dc.d->Brush(col::accent, .24f * fade), static_cast<float>(c.S(26)));
            c.dc.d->dc->DrawEllipse(el, c.dc.d->Brush(col::accent, .48f * fade), static_cast<float>(c.S(9)));
            c.dc.d->dc->DrawEllipse(el, c.dc.d->Brush(RGB(235, 250, 255), .85f * fade), 1.5f);
            BoardSpinIn(16, true);
        }
    }
    const RECT all{cx - R - c.S(4), cy - R - c.S(4), cx + R + c.S(4), cy + R + c.S(4)};
    const std::vector<int> ids = ring;
    const int inner = static_cast<int>(R - thick * 1.5f), outer = R + c.S(4);
    c.Hit(all, [cx, cy, ids, inner, outer, coreR, scanning] {
        const int dx = g_ui.mouse.x - cx, dy = g_ui.mouse.y - cy;
        const int on = HubRingHit(dx, dy, inner, outer, static_cast<int>(ids.size()));
        if (on >= 0) NavGo(HubMetric(ids[on]).page);
        else if (dx * dx + dy * dy <= coreR * coreR) { if (!scanning) BoardStartScan(); else NavGo(PSystemCare); }
    });
    // the circle catches the mouse light like the cards (drawn last so nothing covers it)
    if (c.dc.d2d()) {
        const RECT whole{cx - R, cy - R, cx + R, cy + R};
        const POINT cur = c.dc.d->cursorLocal;
        const bool near_ = cur.x >= 0 && std::hypot(static_cast<float>(cur.x - cx), static_cast<float>(cur.y - cy)) <= R + kGlowReach;
        float mx = static_cast<float>(cx), my = static_cast<float>(cy);
        const float lit = CardHoverGlow(whole, cur, near_, mx, my);
        if (lit > .01f) {
            const float rad = std::atan2(my - cy, mx - cx), a = rad * 57.29578f;
            const float fx = static_cast<float>(cx), fy = static_cast<float>(cy);
            const COLORREF white = Mix(col::accent, RGB(255, 255, 255), 0.65);
            SoftRimLight(c, fx, fy, static_cast<float>(R + c.S(3)), a, lit);
            const float d = std::min(std::hypot(mx - cx, my - cy), static_cast<float>(R));
            c.dc.d->Halo(fx + std::cos(rad) * d, fy + std::sin(rad) * d, R * .60f, white, 0.30f * lit);
        }
    }
}

// ---------------------------------------------------------------- the cards
int BoardCardHeight(Ctx& c, int id, int w) {
    switch (id) {
    case DbTelemetry: return c.S(216) + (static_cast<int>(BoardCaps().size()) * c.S(104) > w ? c.S(18) : 0);
    case DbHealth: return c.S(226);
    case DbDevices: return c.S(48) + static_cast<int>(BoardDevRows().size()) * c.S(36);
    case DbStudio: return c.S(48) + static_cast<int>(BoardStudioRows().size()) * c.S(36);
    case DbQuick: {
        const int n = static_cast<int>(BoardQuick().size()), cols = std::max(1, std::min(n, (w - c.S(28)) / c.S(140)));
        return c.S(40) + (n + cols - 1) / cols * c.S(50) + (Cfg().Bool(L"dashboard.quickToggles", true) ? c.S(42) : 0) + c.S(6); }
    case DbCircle: return c.S(276);
    case DbAnubis: return c.S(276);
    case DbDetective: return c.S(226);
    case DbProfile: return c.S(226);
    }
    return c.S(120);
}

void BoardTelemetry(Ctx& c, const RECT& r, int topRightIndent = 0, float cutCx = 0.f, float cutCy = 0.f, float cutR = 0.f) {
    BoardTitle(c, r, L"Live telemetry");
    const int chipIndent = cutR > 0.f ? CardCutIndentAt(r.top + c.S(20), r.right - c.S(16), true, cutCx, cutCy, cutR, c.S(12)) : topRightIndent;
    const int availTop = (r.right - r.left) - chipIndent;
    const bool highTemp = g_read.present && g_read.cpuTemp >= 80.0;
    const bool highLoad = g_usage.cpu >= 85.0 || g_usage.ram >= 90.0 || HubMetric(3).pct >= 90;
    if (availTop > c.S(210)) {
        const wchar_t* statusLbl = highTemp ? L"THERMAL ALERT" : highLoad ? L"HIGH LOAD" : L"REAL-TIME";
        const COLORREF statusCol = (highTemp && g_read.cpuTemp >= 92.0) ? col::err : (highTemp || highLoad) ? col::warn : col::ok;
        Chip(c, r.right - chipIndent - c.S(highTemp || highLoad ? 116 : 96), r.top + c.S(11), statusLbl, statusCol, true);
    }
    std::vector<int> caps = BoardCaps();
    int n = static_cast<int>(caps.size());
    const int row0Indent = cutR > 0.f ? CardCutIndentAt(r.top + c.S(58), r.right - c.S(16), true, cutCx, cutCy, cutR, c.S(12)) : topRightIndent;
    const int row1Indent = cutR > 0.f ? CardCutIndentAt(r.top + c.S(102), r.right - c.S(16), true, cutCx, cutCy, cutR, c.S(12)) : 0;
    const int row0W = std::max<int>(c.S(120), static_cast<int>(r.right - r.left) - c.S(32) - row0Indent);
    const int fullW = static_cast<int>(r.right - r.left) - c.S(32);
    const int perRow = std::max(1, std::min(n, row0W / c.S(82)));
    // 4.1.0.7 (owner): a short last row is filled with other readings, so no empty hole stays beside it
    for (int id = 0; n % perRow != 0 && id < kHubMetricCount; ++id)
        if (std::find(caps.begin(), caps.end(), id) == caps.end() && HubMetric(id).pct >= 0) { caps.push_back(id); ++n; }
    const int rows = (n + perRow - 1) / perRow;
    const int capH = c.S(40), rowStep = c.S(44);
    for (int i = 0; i < n; ++i) {
        const int rowIdx = i / perRow;
        const int ind = rowIdx == 0 ? row0Indent : (rowIdx == 1 ? row1Indent : 0);
        const int rw = std::max<int>(c.S(120), fullW - ind);
        const int pw = (rw - (perRow - 1) * c.S(6)) / perRow;
        const int x = r.left + c.S(16) + (i % perRow) * (pw + c.S(6)), y = r.top + c.S(38) + rowIdx * rowStep;
        const RECT cap{x, y, x + pw, y + capH};
        const HubMetricView m = HubMetric(caps[i]);
        const bool hov = c.Hover(cap);
        const COLORREF tone = m.pct < 0 ? col::faint : m.state;
        SnowOnButton(g_snowIconCaps, cap);
        Round(c.dc, cap, c.S(12), hov ? col::accentDeep : col::panel2, hov ? tone : col::border);
        Text(c.dc, m.name, RECT{cap.left + c.S(8), cap.top + c.S(3), cap.right - c.S(4), cap.top + c.S(18)}, c.u.f.tiny, col::sub, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        Text(c.dc, m.value, RECT{cap.left + c.S(8), cap.top + c.S(18), cap.right - c.S(4), cap.bottom - c.S(2)}, c.u.f.small, tone, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const int page = m.page; c.Hit(cap, [page] { NavGo(page); });
    }
    const int gTop = r.top + c.S(42) + rows * rowStep;
    const int gIndent = cutR > 0.f ? CardCutIndentAt(gTop, r.right - c.S(16), true, cutCx, cutCy, cutR, c.S(12)) : 0;
    const RECT g{r.left + c.S(16), gTop, std::max<int>(r.left + c.S(120), r.right - c.S(16) - gIndent), r.bottom - c.S(22)};
    if (g.bottom - g.top < c.S(22)) return;
    for (int i = 0; i <= 3; ++i) { const int y = g.top + (g.bottom - g.top) * i / 3; Line(c.dc, g.left, y, g.right, y, Mix(col::panel, col::accent, .12)); }
    { const int wy = g.top + (g.bottom - g.top) * 20 / 100; Line(c.dc, g.left, wy, g.right, wy, Mix(col::panel, col::warn, .24)); }
    const Series series[4] = {SCpuLoad, SGpuLoad, SRam, SDiskIo};
    const COLORREF tint[4] = {col::accent, col::ok, RGB(167, 139, 250), col::warn};
    const wchar_t* names[4] = {L"CPU", L"GPU", L"RAM", L"Disk"};
    const std::vector<int> graphs = BoardGraphs();
    for (int k = 3; k >= 0; --k) if (std::find(graphs.begin(), graphs.end(), k) != graphs.end())
        AreaGraph(c.dc, g, SeriesPoints(g_store.Get(series[k]), 60, 0, 100), tint[k], c.S(2) - (k ? 1 : 0), false);
    // A4: compact legend + real CPU peak/avg from g_store history
    const auto cpuHist = SeriesPoints(g_store.Get(SCpuLoad), 60, 0, 100);
    float peak = 0.f, sum = 0.f; int cnt = 0;
    for (float v : cpuHist) if (v == v) { peak = std::max(peak, v * 100.f); sum += v * 100.f; ++cnt; }
    int lx = g.left;
    const int ly = g.bottom + c.S(3);
    for (int k = 0; k < 4; ++k) {
        if (std::find(graphs.begin(), graphs.end(), k) == graphs.end()) continue;
        DrawDot(c.dc, lx, ly + c.S(5), c.S(5), tint[k]);
        const int tw = TextWidth(c.dc, names[k], c.u.f.tiny);
        Text(c.dc, names[k], RECT{lx + c.S(8), ly, lx + c.S(10) + tw, r.bottom - c.S(2)}, c.u.f.tiny, col::sub, DT_VCENTER | DT_SINGLELINE);
        lx += c.S(16) + tw;
    }
    if (cnt > 0 && g.right - lx > c.S(76)) {
        const std::wstring hist = L"Peak " + std::to_wstring(static_cast<int>(peak + .5f)) + L"% · Avg " + std::to_wstring(static_cast<int>(sum / cnt + .5f)) + L"%";
        Text(c.dc, hist, RECT{lx, ly, g.right, r.bottom - c.S(2)}, c.u.f.tiny, col::faint, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

struct BoardRowView { std::wstring glyph, name, value; COLORREF tone; int page; };
void BoardRows(Ctx& c, const RECT& r, const std::vector<BoardRowView>& rows) {
    int y = r.top + c.S(40);
    for (const auto& row : rows) {
        if (y + c.S(32) > r.bottom - c.S(4)) break;
        const RECT rr{r.left + c.S(12), y, r.right - c.S(12), y + c.S(32)};
        if (c.Hover(rr)) Round(c.dc, rr, c.S(12), col::panel2, col::accent);
        if (row.glyph.empty()) DrawDot(c.dc, rr.left + c.S(12), (rr.top + rr.bottom) / 2 - c.S(3), c.S(7), row.tone);
        else Text(c.dc, row.glyph, RECT{rr.left + c.S(6), rr.top, rr.left + c.S(32), rr.bottom}, c.u.f.icon, row.tone, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        const int valueW = std::min(TextWidth(c.dc, row.value, c.u.f.tiny) + c.S(8), static_cast<int>(rr.right - rr.left) / 2);
        Text(c.dc, row.name, RECT{rr.left + c.S(34), rr.top, rr.right - valueW - c.S(14), rr.bottom}, c.u.f.small, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        Text(c.dc, row.value, RECT{rr.right - valueW - c.S(10), rr.top, rr.right - c.S(10), rr.bottom}, c.u.f.tiny, row.tone, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const int page = row.page; c.Hit(rr, [page] { NavGo(page); });
        y += c.S(35);
    }
}
inline std::wstring ShortHwName(std::wstring s, size_t maxLen = 22) {
    auto eraseSub = [&](const wchar_t* sub) {
        const size_t p = s.find(sub);
        if (p != std::wstring::npos) s.erase(p, wcslen(sub));
    };
    eraseSub(L"(R)"); eraseSub(L"(TM)"); eraseSub(L"Graphics ");
    while (s.find(L"  ") != std::wstring::npos) s.replace(s.find(L"  "), 2, L" ");
    if (s.size() > maxLen) s = s.substr(0, maxLen - 1) + L"\x2026";
    return s;
}
void BoardDevicesAndEngine(Ctx& c, const RECT& r, const Cache& s) {
    BoardTitle(c, r, L"Devices & Magic Engine");
    const HubMetricView gpu = HubMetric(3);
    std::wstring gpuName = L"Graphics";
    for (const auto& g : g_gpus) if (!g.software && !g.name.empty()) { gpuName = ShortHwName(g.name, 20); break; }
    const std::wstring diskName = s.disk.model.empty() ? L"System disk" : ShortHwName(s.disk.model, 18);
    int mods = 0; for (const auto& m : s.mods) mods += m.enabled;
    const bool safe = s.sec.avOn && s.sec.firewall;

    // 4.0.3.8 (owner): unified calm green (col::ok) for all healthy report rows (only warn/err when abnormal)
    const BoardRowView leftRows[4] = {
        {L"\xE839", g_netSel.valid && !g_netSel.name.empty() ? ShortHwName(g_netSel.name, 16) : L"Network", !g_netSel.valid ? L"-" : g_netSel.connected ? L"Connected" : L"Offline", g_netSel.connected ? col::ok : col::warn, PNetwork},
        {L"\xF211", gpuName, gpu.pct < 0 ? L"-" : gpu.value, gpu.pct >= 90 ? col::warn : col::ok, PHardware},
        {L"\xEDA2", diskName, !s.deepDone ? L"\x2026" : s.disk.health, !s.deepDone ? col::faint : s.disk.healthOk ? col::ok : col::warn, PStorage},
        {L"\xE7F4", std::to_wstring(std::max(1, GetSystemMetrics(SM_CMONITORS))) + L" display", std::to_wstring(GetSystemMetrics(SM_CXSCREEN)) + L"x" + std::to_wstring(GetSystemMetrics(SM_CYSCREEN)), col::ok, PDesktop}};

    const BoardRowView rightRows[4] = {
        {L"", L"Defender", !s.deepDone ? L"\x2026" : safe ? L"Protected" : L"Check", !s.deepDone ? col::faint : safe ? col::ok : col::warn, PSystemCare},
        {L"", L"AnkhCore theme", s.themeActive ? L"Active" : L"Other", s.themeActive ? col::ok : col::sub, PAppearance},
        {L"", L"Magic Engine", s.whRunning ? std::to_wstring(mods) + L" mods on" : L"Stopped", s.whRunning ? col::ok : col::sub, PWindhawk},
        {L"", L"Uptime", UptimeText(g_usage.uptimeMs), col::ok, PMonitor}};

    const int gap = c.S(10), colW = (r.right - r.left - c.S(24) - gap) / 2;
    auto drawCol = [&](int x0, const BoardRowView* arr, int count) {
        int y = r.top + c.S(38);
        const int rh = std::max(c.S(20), (static_cast<int>(r.bottom - r.top) - c.S(46)) / std::max(1, count));
        for (int i = 0; i < count; ++i) {
            const RECT rr{x0, y, x0 + colW, y + rh - c.S(2)};
            if (c.Hover(rr)) Round(c.dc, rr, c.S(8), col::panel2, col::accent);
            if (arr[i].glyph.empty()) DrawDot(c.dc, rr.left + c.S(6), (rr.top + rr.bottom) / 2 - c.S(3), c.S(6), arr[i].tone);
            else Text(c.dc, arr[i].glyph, RECT{rr.left + c.S(2), rr.top, rr.left + c.S(22), rr.bottom}, c.u.f.icon, arr[i].tone, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            const int vw = std::min(TextWidth(c.dc, arr[i].value, c.u.f.tiny) + c.S(6), colW / 2);
            Text(c.dc, arr[i].name, RECT{rr.left + c.S(24), rr.top, rr.right - vw - c.S(4), rr.bottom}, c.u.f.tiny, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(c.dc, arr[i].value, RECT{rr.right - vw - c.S(4), rr.top, rr.right - c.S(4), rr.bottom}, c.u.f.tiny, arr[i].tone, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            const int page = arr[i].page; c.Hit(rr, [page] { NavGo(page); });
            y += rh;
        }
    };
    drawCol(r.left + c.S(12), leftRows, 4);
    drawCol(r.left + c.S(12) + colW + gap, rightRows, 4);
}
void BoardDevices(Ctx& c, const RECT& r, const Cache& s) {
    BoardTitle(c, r, L"Connected devices");
    const HubMetricView gpu = HubMetric(3);
    std::wstring gpuName = L"Graphics";
    for (const auto& g : g_gpus) if (!g.software && !g.name.empty()) { gpuName = ShortHwName(g.name, 22); break; }
    const BoardRowView all[4] = {
        {L"\xE839", g_netSel.valid && !g_netSel.name.empty() ? ShortHwName(g_netSel.name, 20) : L"Network", !g_netSel.valid ? L"no data" : g_netSel.connected ? L"Connected" : L"Disconnected", g_netSel.connected ? col::ok : col::warn, PNetwork},
        {L"\xF211", gpuName, gpu.pct < 0 ? L"not available" : gpu.value + L" load", gpu.pct >= 90 ? col::warn : col::ok, PHardware},
        {L"\xEDA2", s.disk.model.empty() ? L"System disk" : ShortHwName(s.disk.model, 20), !s.deepDone ? L"checking\x2026" : s.disk.health, !s.deepDone ? col::faint : s.disk.healthOk ? col::ok : col::warn, PStorage},
        {L"\xE7F4", std::to_wstring(std::max(1, GetSystemMetrics(SM_CMONITORS))) + L" display(s)", std::to_wstring(GetSystemMetrics(SM_CXSCREEN)) + L"x" + std::to_wstring(GetSystemMetrics(SM_CYSCREEN)), col::ok, PDesktop}};
    std::vector<BoardRowView> rows;
    for (int i : BoardDevRows()) rows.push_back(all[i]);
    BoardRows(c, r, rows);
}
void BoardStudio(Ctx& c, const RECT& r, const Cache& s) {
    BoardTitle(c, r, L"Studio & security");
    int mods = 0; for (const auto& m : s.mods) mods += m.enabled;
    const bool safe = s.sec.avOn && s.sec.firewall;
    const BoardRowView all[4] = {
        {L"", L"Defender & Firewall", !s.deepDone ? L"checking\x2026" : safe ? L"Protected" : L"Check", !s.deepDone ? col::faint : safe ? col::ok : col::warn, PSystemCare},
        {L"", L"AnkhCore theme", s.themeActive ? L"Active" : L"Other theme", s.themeActive ? col::ok : col::sub, PAppearance},
        {L"", L"Magic Engine", s.whRunning ? std::to_wstring(mods) + L" mods on" : L"Not running", s.whRunning ? col::ok : col::sub, PWindhawk},
        {L"", L"Uptime", UptimeText(g_usage.uptimeMs), col::ok, PMonitor}};
    std::vector<BoardRowView> rows;
    for (int i : BoardStudioRows()) rows.push_back(all[i]);
    BoardRows(c, r, rows);
}
void BoardQuickCard(Ctx& c, const RECT& r) {
    BoardTitle(c, r, L"Quick workspace");
    const std::vector<int> quick = BoardQuick();
    const int n = static_cast<int>(quick.size());
    const bool toggles = Cfg().Bool(L"dashboard.quickToggles", true);
    const int cols = std::max(1, std::min(n, (static_cast<int>(r.right - r.left) - c.S(28)) / c.S(134)));
    const int rows = (n + cols - 1) / cols;
    const int bw = (r.right - r.left - c.S(28) - (cols - 1) * c.S(6)) / cols;
    const int room = std::max<int>(c.S(32), r.bottom - r.top - c.S(40) - (toggles ? c.S(40) : 0) - c.S(6));
    const int bh = std::clamp(room / std::max(1, rows) - c.S(6), c.S(26), c.S(76));
    for (int i = 0; i < n; ++i) {
        const int x = r.left + c.S(14) + (i % cols) * (bw + c.S(6)), y = r.top + c.S(40) + (i / cols) * (bh + c.S(6));
        const RECT b{x, y, x + bw, y + bh};
        const bool hov = c.Hover(b);
        SnowOnButton(g_snowIconCaps, b);
        Round(c.dc, b, c.S(14), hov ? col::accentDeep : col::panel2, hov ? col::accent : col::border);
        const RECT ib{b.left + c.S(8), (b.top + b.bottom) / 2 - c.S(13), b.left + c.S(34), (b.top + b.bottom) / 2 + c.S(13)};
        Round(c.dc, ib, c.S(9), hov ? Mix(col::accent, col::panel2, .30) : col::bg, hov ? col::accent : col::border);
        Text(c.dc, kPageIcon[quick[i]], ib, c.u.f.icon, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        Text(c.dc, NavChildName(quick[i]), RECT{ib.right + c.S(8), b.top, b.right - c.S(8), b.bottom}, c.u.f.small, hov ? col::text : col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const int page = quick[i]; c.Hit(b, [page] { NavGo(page); });
    }
    if (!toggles) return;
    const int tw = (r.right - r.left - c.S(34)) / 2;
    const RECT a{r.left + c.S(14), r.bottom - c.S(40), r.left + c.S(14) + tw, r.bottom - c.S(10)}, b{a.right + c.S(6), a.top, r.right - c.S(14), a.bottom};
    SnowOnButton(g_snowIconCaps, a); SnowOnButton(g_snowIconCaps, b);
    DrawGlassGlowButton(c.u, c.dc, a, g_sidebarOn ? L"Sidebar: on" : L"Sidebar: off", g_sidebarOn, col::ok, c.Hover(a));
    DrawGlassGlowButton(c.u, c.dc, b, g_miniOn ? L"Mini: on" : L"Mini: off", g_miniOn, col::ok, c.Hover(b));
    c.Hit(a, [] { ToggleSidebar(!g_sidebarOn); InvalidateRect(g_wnd, nullptr, FALSE); });
    c.Hit(b, [] { ToggleMini(!g_miniOn); InvalidateRect(g_wnd, nullptr, FALSE); });
}
// 4.0.3.8: circles & per-card thaw timestamps for interactive Winter Frost & 6-pointed Snowflakes
inline ULONGLONG g_snowSince = 0;
inline std::unordered_map<int, ULONGLONG> g_snowThawAt;   // per-card thaw timestamp (clicking a card shatters its frost!)
inline float g_frostCutCx = 0.f, g_frostCutCy = 0.f, g_frostCutR = 0.f;   // center Scan circle cutout so frost never draws behind it!
inline ankh_snow::SnowSimulation g_snowSim;
inline ankh_snow::AdaptiveSnowBudget g_snowBudget;

inline void SnowThawAtPoint(POINT p) {
    if (!Cfg().Bool(L"dashboard.snow", true)) return;
    // S5 + A2: clicking a card shakes accumulated snow from its top edge down to the next card or reservoir
    for (const auto& br : g_boardRects) {
        if (br.first != DbCircle && PtInRect(&br.second, p)) {
            const ankh_snow::SnowRect ob{br.first, static_cast<float>(br.second.left), static_cast<float>(br.second.top),
                                         static_cast<float>(br.second.right), static_cast<float>(br.second.bottom)};
            if (!g_snowSim.KnockCardSnow(ob, GetTickCount64(), static_cast<uint32_t>(br.first * 7919 + GetTickCount64()), g_snowBudget)) {
                g_snowSim.SpawnFromCardEdge(ob, static_cast<uint32_t>(br.first * 7919 + GetTickCount64()), g_snowBudget);
            }
            return;
        }
    }
}

// 4.1.5.6 (owner): the lamp's menu says where the frost shows (bits: 1 header, 2 cards, 4 the middle circle, 8 the Sidebar)
// and how much (0 light, 1 normal, 2 heavy). The Sidebar is off by default: its frost is drawn again at every Sidebar paint.
inline int SnowWhere() { return Cfg().Int(L"dashboard.snowWhere", 15, 0, 15); }   // owner 2026-12-11: the Sidebar freezes like the cards by default
inline float SnowAmountK() { const int a = Cfg().Int(L"dashboard.snowAmount", 1, 0, 2); return (a == 0 ? .6f : a == 2 ? 1.35f : 1.f) * (Cfg().Bool(L"appearance.lightEffects", false) ? .6f : 1.f); }
inline int g_boardTopic = -1;   // 4.1.0.5: -1 the topic ring, 0..5 a topic's own ring
// Merged Scan Circle + 12 internal tool shortcuts around it (Fan Control, Mouse Orbit, HeatGuard, etc.).
void BoardCircle(Ctx& c, const RECT& r, const Cache& s, bool drawCard = false) {
    if (drawCard) Round(c.dc, r, c.S(22), col::panel, col::borderHi);
    const int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom - c.S(14)) / 2;
    const int orbit = std::max(c.S(76), std::min(static_cast<int>(r.right - r.left), static_cast<int>(r.bottom - r.top - c.S(18))) / 2 - c.S(24));
    const int R = std::max(c.S(46), orbit - c.S(34));

    // 4.1.0.5 (owner): the circles around Scan are a map. The first ring is the topics; a click opens that topic's own ring of
    // circles (with a back circle on top); a hold or right-click on a topic goes straight to its main page.
    // state: 0 none, 1 CPU temperature, 2 Mouse Orbit on, 3 last health scan, 4 CPU load, 5 free space on the system drive.
    struct ToolShortcut { const wchar_t* icon; std::wstring label; std::wstring desc; bool active; std::function<void()> fn; int state = 0; std::function<void()> alt = nullptr; };
    const bool orbitOn = OrbitStore::Get().Cfg().enabled;
    auto go = [](int page) { return std::function<void()>([page] { NavGo(page); }); };
    auto open = [](int topic) { return std::function<void()>([topic] { g_boardTopic = topic; if (g_wnd) InvalidateRect(g_wnd, nullptr, FALSE); }); };
    std::vector<ToolShortcut> tools;
    if (g_boardTopic < 0 || g_boardTopic > 5) {
        g_boardTopic = -1;
        tools = {
            {L"\xE9CA", L"Cooling",     L"Fans, heat guard and sensors",           false, open(0), 1, go(PFan)},
            {L"\xE9D2", L"Speed",       L"Processes, startup and network",         false, open(1), 4, go(PProcMgr)},
            {L"\xE74D", L"Cleanup",     L"Junk, space and repairs",                false, open(2), 5, go(PSystemCare)},
            {L"\xE771", L"Look",        L"Themes, wallpaper, cursors and icons",   false, open(3), 0, go(PAppearance)},
            {L"\xE7C8", L"Ptah",        L"Mods, Mouse Orbit, widgets and Anubis",  false, open(4), 0, go(PWindhawk)},
            {L"\xE71D", L"Tools",       L"Utilities, clipboard, updates, backup",  false, open(5), 0, go(PUtilities)},
        };
    } else {
        tools.push_back({L"\xE72B", L"Back", L"All topics", false, [] { g_boardTopic = -1; if (g_wnd) InvalidateRect(g_wnd, nullptr, FALSE); }});
        switch (g_boardTopic) {
        case 0:
            tools.push_back({L"\xE9CA", L"Fan Control", L"Thermal curves & fan speed", false, go(PFan), 1});
            tools.push_back({L"\xE950", L"HeatGuard", L"Live CPU/GPU & heat guard", false, go(PFan), 1});
            tools.push_back({L"\xE9D9", L"Monitor", L"Live load and temperatures", false, go(PMonitor), 4});
            tools.push_back({L"\xE7F4", L"Hardware", L"What is inside this PC", false, go(PHardware)});
            break;
        case 1:
            tools.push_back({L"\xE9D2", L"Process Manager", L"Live apps & CPU priority", false, go(PProcMgr), 4});
            tools.push_back({L"\xE7E8", L"Startup Watchdog", L"Boot apps & startup speed", false, go(PWatchdog)});
            tools.push_back({L"\xE90F", L"Optimize", L"Tweaks and repairs", false, go(POptimize)});
            tools.push_back({L"\xE701", L"Network", L"Live network monitor", false, go(PNetwork)});
            break;
        case 2:
            tools.push_back({L"\xE74D", L"System Cleaner", L"Safe junk & cache cleanup", false, go(PUCleaner), 5});
            tools.push_back({L"\xE895", L"System Care", L"Scan, clean and fix in one place", false, go(PSystemCare), 3});
            tools.push_back({L"\xEDA2", L"Storage Radar", L"Large files & disk map", false, go(PStorageRadar), 5});
            tools.push_back({L"\xE721", L"Deep Scan", L"Full Windows integrity scan", false, go(PUDeepScan), 3});
            break;
        case 3:
            tools.push_back({L"\xE771", L"Appearance", L"Material, glass and theme", false, go(PAppearance)});
            tools.push_back({L"\xE790", L"Themes", L"Ready-made looks", false, go(PAppTheme)});
            tools.push_back({L"\xE91B", L"Wallpaper", L"Live and still wallpapers", false, go(PAppWallpaper)});
            tools.push_back({L"\xE8B0", L"Cursor Manager", L"Custom animated cursors", false, go(PAppCursor)});
            tools.push_back({L"\xE8B9", L"Icons", L"Icon packs", false, go(PAppIcons)});
            tools.push_back({L"\xE774", L"Apps & browsers", L"Thoth extension and browser settings", false, go(PAppBrowsers)});
            break;
        case 4:
            tools.push_back({L"\xE8FD", L"Ptah Mods", L"Every mod and its settings", false, go(PWindhawk)});
            tools.push_back({L"\xE7C8", orbitOn ? L"Mouse Orbit \x00B7 On" : L"Mouse Orbit", L"Radial mouse wheel menu: click switches it", orbitOn, [] {
                if (TestGuard(L"Mouse Orbit")) return;
                auto& st = OrbitStore::Get(); st.Cfg().enabled = !st.Cfg().enabled; st.Save(); OrbitSyncRuntime(); InvalidateRect(g_wnd, nullptr, FALSE); }, 2, go(PQuickOrbit)});
            tools.push_back({L"\xE737", L"Desktop", L"Sidebar, Mini and widgets", false, go(PDesktop)});
            tools.push_back({L"\xE99A", L"Anubis", L"Talk to Anubis", false, go(PAnubis)});
            break;
        default:
            tools.push_back({L"\xE71D", L"Utilities Hub", L"File, image & archive tools", false, go(PUtilities)});
            tools.push_back({L"\xE77F", L"Clipboard", L"Saved clips & quick paste", false, go(PClipboard)});
            tools.push_back({L"\xE90F", L"PowerToys", L"Windows power utilities", false, go(PPowerToys)});
            tools.push_back({L"\xE895", L"Updates", L"Update your programs", false, go(PAppsUpdates)});
            tools.push_back({L"\xE8F1", L"Backup", L"Back up your programs", false, go(PSoftBackup)});
            break;
        }
    }
    static int s_lastTopic = -2;
    const bool topicChanged = s_lastTopic != g_boardTopic;
    s_lastTopic = g_boardTopic;
    const int n = static_cast<int>(tools.size());
    static ULONGLONG s_seenAt = 0, s_openAt = 0;
    const ULONGLONG nowT = GetTickCount64();
    // owner: in the background the circles kept coming in again. There the page is repainted once a second, which looked like
    // "just opened". The opening plays when a ring is opened, or when the page is shown again in front.
    if (topicChanged || !s_openAt || (nowT - s_seenAt > 2500 && GetForegroundWindow() == g_wnd)) s_openAt = nowT;
    s_seenAt = nowT;
    const float since = g_anim.level == MotionOff ? 9999.f : static_cast<float>(nowT - s_openAt);
    const float stagger = 45.f, growMs = 380.f;
    if (since < n * stagger + growMs && g_wnd) BoardSpinIn(30);

    // Pre-compute orbital tool hitboxes so hovering any orbital tool updates the Scan circle center immediately!
    struct ToolPos { int x, y, base; RECT hit; bool visible; };
    std::vector<ToolPos> tpos(n);
    ScanOrbitHover orbHov{};
    for (int i = 0; i < n; ++i) {
        if (since < i * stagger) { tpos[i].visible = false; continue; }
        const double a = (-90.0 + 360.0 * i / n) * 3.14159265 / 180.0;
        float e = std::clamp((since - i * stagger) / growMs, 0.f, 1.f);
        e = 1.f + 2.6f * std::pow(e - 1.f, 3.f) + 1.6f * std::pow(e - 1.f, 2.f);
        const float reach = R + (orbit - R) * e;
        const int x = cx + static_cast<int>(std::cos(a) * reach), y = cy + static_cast<int>(std::sin(a) * reach);
        const int base = std::max(c.S(4), static_cast<int>(c.S(15) * std::min(1.f, e)));
        const RECT hit{x - base - c.S(3), y - base - c.S(3), x + base + c.S(3), y + base + c.S(3)};
        tpos[i] = {x, y, base, hit, true};
        if (c.Hover(hit)) {
            HoverStorySet(L"tool:" + std::to_wstring(g_boardTopic) + L":" + std::to_wstring(i), tools[i].icon, tools[i].label, tools[i].desc, tools[i].active);
            orbHov.active = true;
            orbHov.toolOn = tools[i].active;
            orbHov.icon   = tools[i].icon;
            orbHov.title  = tools[i].label;
            orbHov.desc   = tools[i].desc;
            orbHov.toolIdx = i;
        }
    }

    // Draw the Scan Circle in the center (displays hovered orbital tool + description, and glitches back to Scan on leave)
    DrawScanCircle(c, s, cx, cy, R, orbHov);

    // Orbit ring track & 12 internal tool shortcut circles around the Scan Circle
    DashArc(c.dc, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(orbit), 0, 360, col::accent, 1.2f, .24f * std::clamp(since / 300.f, 0.f, 1.f));
    if (c.dc.d2d() && !g_boardModHover.active) {
        const POINT cur = c.dc.d->cursorLocal;
        const bool near_ = cur.x >= 0 && std::hypot(static_cast<float>(cur.x - cx), static_cast<float>(cur.y - cy)) <= orbit + kGlowReach;
        float mx = static_cast<float>(cx), my = static_cast<float>(cy);
        const float lit = CardHoverGlow(RECT{cx - orbit, cy - orbit, cx + orbit, cy + orbit}, cur, near_, mx, my);
        SoftRimLight(c, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(orbit), std::atan2(my - cy, mx - cx) * 57.29578f, lit);
    }
    // 4.1.0.5 (owner): each tool tells its state by colour: green fine, yellow look at it, red act now. Tools without a state stay neutral.
    auto toneOf = [&](int i) -> int {   // -1 neutral, 0 ok, 1 warn, 2 err
        const double temp = g_read.present ? g_read.cpuTemp : -1.0;
        switch (tools[i].state) {
        case 1: return temp < 0 ? -1 : temp >= 90 ? 2 : temp >= 78 ? 1 : 0;
        case 2: return tools[i].active ? 0 : -1;
        case 3: return !s.healthDone ? 1 : s.health.score >= 3 ? 2 : s.health.score == 2 ? 1 : 0;
        case 4: return g_usage.cpu >= 90 ? 2 : g_usage.cpu >= 70 ? 1 : 0;
        case 5: { if (!g_usage.diskTotal) return -1; const double f = 100.0 * g_usage.diskFree / g_usage.diskTotal; return f < 10 ? 2 : f < 20 ? 1 : 0; }
        default: return -1;
        }
    };
    const float breathP = BoardBreath();
    if (!g_boardResting) BreathKeepAlive();
    for (int i = 0; i < n; ++i) {
        if (!tpos[i].visible) continue;
        const int x = tpos[i].x, y = tpos[i].y, base = tpos[i].base;
        const int tn = toneOf(i);
        const COLORREF tone = tn == 2 ? col::err : tn == 1 ? col::warn : tn == 0 ? col::ok : col::accent;
        const RECT& hit = tpos[i].hit;
        const bool hov = (orbHov.active && orbHov.toolIdx == i);
        const float grow = g_anim.To(kHubAnimId + 0x620 + i, hov ? 1.f : 0.f, 160);
        const int rr = base + static_cast<int>(c.S(4) * grow);
        const RECT tr{x - rr, y - rr, x + rr, y + rr};
        g_snowIconCaps.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(rr)});
        // a faint light that breathes around every tool, in its state colour
        Halo(c.dc, x, y, rr + c.S(9), tone, (tn < 0 ? .05f + .06f * breathP : .09f + .13f * breathP) * GlowK());
        if (tools[i].active) {
            Round(c.dc, tr, rr * 2, col::overlay, col::border);
            BoardGlowCircle(c, tr, col::ok, true);
        } else {
            if (hov) Halo(c.dc, x, y, rr + c.S(10), col::accent, .38f * GlowK());
            Round(c.dc, tr, rr * 2, hov ? col::accentDeep : col::overlay, hov ? col::accent : tn >= 0 ? Mix(col::borderHi, tone, .35 + .35 * breathP) : col::borderHi);
        }
        Text(c.dc, tools[i].icon, hit, c.u.f.icon, hov ? col::accent : tn >= 0 ? Mix(col::text, tone, .70) : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        c.Hit(hit, tools[i].fn);
        if (tools[i].alt) c.HitAlt(hit, tools[i].alt);   // hold or right-click: the main page
    }
}

// ---------------------------------------------------------------- 4.1.0.5 (owner): Mouse Trail levels
// Ultra = the owner's own look; High a little lighter; Medium about half the work (the default); Low about a quarter.
// Only the settings that cost the graphics card change: anti-aliasing, bloom, blurs, particle count and the particle physics.
inline const wchar_t* const kTrailLevelName[4] = {L"Low", L"Medium", L"High", L"Ultra"};
inline int TrailLevel() { return Cfg().Int(L"trail.level", 1, 0, 3); }
inline void TrailApplyLevel(int lvl, bool say = true) {
    lvl = std::clamp(lvl, 0, 3);
    Cfg().SetInt(L"trail.level", lvl); Cfg().Save();
    std::thread([lvl, say] {
        std::vector<ak::WhModInfo> mods; std::wstring err; std::string id;
        if (ak::WhCliList(mods, err)) for (const auto& m : mods) if (AnubisBareId(Utf8ToW(m.id)) == L"mouse-trail") { id = m.id; break; }
        if (id.empty()) { LogW(L"Mouse Trail level: the mod is not installed."); return; }
        auto num = [](double v) { ak::JVal j; j.t = ak::JVal::Num; j.n = v; return j; };
        auto str = [](const char* v) { ak::JVal j; j.t = ak::JVal::Str; j.s = v; return j; };
        auto on = [&](bool b) { return num(b ? 1 : 0); };
        const bool u = lvl == 3, hi = lvl >= 2, med = lvl >= 1;
        std::vector<std::pair<std::string, ak::JVal>> ch = {
            {"General.tail_length", num(lvl == 3 ? 25 : lvl == 2 ? 20 : lvl == 1 ? 14 : 9)},
            {"Trail.enable_motion_blur", on(hi)}, {"Trail.motion_blur_strength", num(1)},
            {"Trail.enable_25d_effect", on(hi)}, {"Trail.enable_trail_shadow", on(false)},
            {"Quality.enable_msaa", on(hi)}, {"Quality.msaa_level", str("2x")}, {"Quality.enable_ssaa", on(false)},
            {"Quality.shader_quality", str(hi ? "balanced" : "fast")},
            {"Quality.enable_bloom", on(hi)}, {"Quality.bloom_intensity", num(u ? 20 : 14)},
            {"Quality.enable_temporal_blur", on(u)}, {"Quality.temporal_blur_amount", num(15)},
            {"Quality.enable_glow", on(true)}, {"Quality.glow_intensity", num(u ? 20 : hi ? 18 : med ? 14 : 10)}, {"Quality.enhanced_glow", on(med)},
            {"Particles.particle_mode", str(med ? "always" : "fadeout")},
            {"Particles.particle_density", num(med ? 2 : 1)}, {"Particles.particle_interval", num(u ? 0 : hi ? 1 : med ? 2 : 4)},
            {"Particles.enable_particle_glow", on(med)}, {"Particles.enable_particle_interaction", on(hi)}, {"Particles.enable_particle_repel", on(hi)},
            {"Physics.enable_particle_collision", on(u)}, {"Physics.enable_brownian_motion", on(hi)}, {"Physics.enable_env_wind", on(med)},
            {"Physics.enable_centripetal", on(hi)}, {"Physics.enable_particle_mass", on(hi)},
        };
        std::wstring e2;
        const bool ok = ak::WhCliExec().writeSettings(id, ch, e2);
        (ok ? LogI : LogE)(L"Mouse Trail level " + std::wstring(kTrailLevelName[lvl]) + (ok ? L" applied." : L" failed: " + e2));
        if (say && g_wnd) PostMessageW(g_wnd, WM_NULL, 0, 0);
    }).detach();
    if (say) AddToast(std::wstring(L"Mouse Trail: ") + kTrailLevelName[lvl], col::ok, 0);
}
inline void TrailLevelMenu() {
    HMENU menu = CreatePopupMenu();
    const wchar_t* desc[4] = {L"Low \x2013 about a quarter of the work", L"Medium \x2013 about half (default)", L"High \x2013 a little lighter than Ultra", L"Ultra \x2013 everything on"};
    for (int i = 3; i >= 0; --i) AppendMenuW(menu, MF_STRING | (TrailLevel() == i ? MF_CHECKED : 0), 100 + i, desc[i]);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 99, L"Open Ptah Mods");
    POINT pt; GetCursorPos(&pt); SetForegroundWindow(g_wnd);
    const int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, g_wnd, nullptr);
    DestroyMenu(menu);
    if (cmd == 99) NavGo(PWindhawk);
    else if (cmd >= 100 && cmd <= 103 && !TestGuard(L"Mouse Trail level")) TrailApplyLevel(cmd - 100);
}

// ---------------------------------------------------------------- Windhawk 31+ Mods Circle Matrix (replaces DbHealth scan slot)
inline std::mutex g_boardWhMx;
inline std::set<std::string> g_boardWhBusy;
inline void BoardToggleWindhawkMod(const std::string& sid, bool enable) {
    if (TestGuard(L"Toggle Ptah mod")) return;
    if (!enable && WhIsEssentialMod(Utf8ToW(sid))) { LogW(L"This mod is what makes the theme and icon packs work; AnkhCore keeps it on."); return; }
    {
        std::lock_guard<std::mutex> lk(g_boardWhMx);
        if (!g_boardWhBusy.insert(sid).second) return;
    }
    if (g_wnd) InvalidateRect(g_wnd, nullptr, FALSE);
    std::thread([sid, enable] {
        std::wstring err;
        WhCliExec().setEnabled(sid, enable, err);
        {
            std::lock_guard<std::mutex> lk(g_boardWhMx);
            g_boardWhBusy.erase(sid);
        }
        RefreshAsync(false);
        if (g_wnd) InvalidateRect(g_wnd, nullptr, FALSE);
    }).detach();
}
void BoardWindhawkMods(Ctx& c, const RECT& r, const Cache& s, float cutCx = 0.f, float cutCy = 0.f, float cutR = 0.f) {
    const int titleIndent = (cutR > 0.f) ? std::max(0, static_cast<int>(cutCx + cutR * 0.92f - r.left)) : 0;
    int count = 0;
    for (const auto& m : s.mods) if (s.whRunning && m.enabled) ++count;
    const std::wstring badge = s.whRunning ? L"Stop \x00B7 " + std::to_wstring(count) + L" on" : L"0 on";
    const COLORREF badgeTone = s.whRunning ? col::err : col::sub;
    const int bw = TextWidth(c.dc, badge, c.u.f.small) + c.S(22);
    const RECT chipR{r.right - c.S(14) - bw, r.top + c.S(6), r.right - c.S(14), r.top + c.S(34)};
    const RECT titleR{r.left + c.S(18) + titleIndent, r.top + c.S(8), chipR.left - c.S(8), r.top + c.S(34)};
    if (titleR.right > titleR.left) {
        Text(c.dc, L"Ptah Mods", titleR, c.u.f.btn, c.Hover(titleR) ? col::accent : col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        c.Hit(titleR, [] { NavGo(PWindhawk); });
    }
    Round(c.dc, chipR, c.S(14), Mix(col::panel, badgeTone, c.Hover(chipR) ? .25 : .10), Mix(col::panel, badgeTone, .55));
    Text(c.dc, badge, chipR, c.u.f.small, badgeTone, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (s.whRunning && !g_busy) c.Hit(chipR, [] { StopPtahFromUi(); });
    else if (!s.whRunning) c.Hit(chipR, [] { NavGo(PWindhawk); });

    if (s.mods.empty()) {
        Text(c.dc, L"No Ptah Mods detected.", RECT{r.left + c.S(16), r.top + c.S(52), r.right - c.S(16), r.bottom - c.S(46)}, c.u.f.small, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        const RECT btn{r.left + c.S(20), r.bottom - c.S(42), r.right - c.S(20), r.bottom - c.S(12)};
        SnowOnButton(g_snowIconCaps, btn);
        DrawButton(c.u, c.dc, btn, L"Open Magic Engine", Btn::Secondary, true, c.Hover(btn));
        c.Hit(btn, [] { NavGo(PWindhawk); });
        return;
    }

    // Sort enabled mods first so all active mods are immediately accessible.
    // 4.0.3.8 (owner): hide essential plumbing mods (uxtheme-hook, icon-resource-redirect, etc.) from the
    // dashboard toggle circles so they can never be toggled off or clutter the curved grid.
    std::vector<const WhMod*> list;
    list.reserve(s.mods.size());
    for (const auto& m : s.mods) if (m.enabled && !WhIsEssentialMod(m.id)) list.push_back(&m);
    for (const auto& m : s.mods) if (!m.enabled && !WhIsEssentialMod(m.id)) list.push_back(&m);

    const RECT area{r.left + c.S(14), r.top + c.S(38), r.right - c.S(14), r.bottom - c.S(28)};
    const int aw = std::max(1, static_cast<int>(area.right - area.left));
    const int ah = std::max(1, static_cast<int>(area.bottom - area.top));
    const int n = static_cast<int>(list.size());
    const int gap = c.S(5);

    // 4.0.3.8 (owner): flow circles smoothly along the curved cutout contour ("تترص مع الميلان") instead of
    // skipping cells in a rigid rectangular grid. Find the largest circle diameter that fits all mods cleanly.
    auto rowStartFor = [&](int y, int d) -> int {
        if (cutR <= 0.f) return area.left;
        const float cy = static_cast<float>(y) + d * 0.5f;
        const float safeR = cutR + d * 0.55f + static_cast<float>(c.S(4));
        const float dy = cy - cutCy;
        if (std::fabs(dy) >= safeR) return area.left;
        const float arcEdge = cutCx + std::sqrt(safeR * safeR - dy * dy) - d * 0.5f;
        return std::max<int>(area.left, static_cast<int>(std::ceil(arcEdge)));
    };
    auto capacityFor = [&](int d) -> int {
        const int step = d + gap;
        int cap = 0;
        for (int y = area.top; y + d <= area.bottom + c.S(2); y += step) {
            const int rx = rowStartFor(y, d);
            const int avail = area.right - rx;
            if (avail >= d) cap += (avail + gap) / step;
        }
        return cap;
    };
    int dia = c.S(34);
    while (dia > c.S(20) && capacityFor(dia) < n) dia -= c.S(2);
    dia = std::clamp(dia, c.S(20), c.S(34));
    const int step = dia + gap;

    std::set<std::string> busyCopy;
    { std::lock_guard<std::mutex> lk(g_boardWhMx); busyCopy = g_boardWhBusy; }

    int hoveredIdx = -1;
    int modIdx = 0, prevX0 = -1;
    g_boardModHover.active = false;
    for (int y = area.top; y + dia <= area.bottom + c.S(2) && modIdx < n; y += step) {
        const int rx = rowStartFor(y, dia);
        const int avail = area.right - rx;
        if (avail < dia) continue;
        const int rowCols = (avail + gap) / step;
        const int count = std::min(rowCols, n - modIdx);
        // When a row is untouched by the arc, center it slightly; when it hugs the arc, start flush along the curve!
        const int rowW = count * dia + (count - 1) * gap;
        int x0 = (rx > area.left) ? rx : (area.left + std::max(0, (aw - rowW) / 2));
        // owner: the last, short row lines up under the row above it instead of sitting alone at the far end of the arc
        if (rx > area.left && prevX0 > x0 && count == n - modIdx && prevX0 + rowW <= area.right) x0 = prevX0;
        prevX0 = x0;
        for (int colIdx = 0; colIdx < count && modIdx < n; ++colIdx) {
            const int x = x0 + colIdx * step;
            const RECT mr0{x, y, x + dia, y + dia};
            const WhMod& m = *list[modIdx];
            const std::string sid = WToUtf8(m.id);
            const bool busy = busyCopy.count(sid) > 0;
            const bool hov = c.Hover(mr0);
            const bool running = s.whRunning && m.enabled;
            if (hov) {
                hoveredIdx = modIdx; g_boardModHover = {true, running, m.id, m.name};
                const ModStory& st = ModStoryFor(m.id);
                HoverStorySet(L"mod:" + m.id, ClassifyWindhawkModIcon(m.id, m.name), m.name, st.text, running, static_cast<int>(st.scene));
            }
            const float grow = g_anim.To(kHubAnimId + 0x800 + modIdx, hov ? 1.f : 0.f, 260);
            const int growPx = static_cast<int>(c.S(3) * grow);
            const RECT mr{mr0.left - growPx, mr0.top - growPx, mr0.right + growPx, mr0.bottom + growPx};
            g_snowIconCaps.push_back({(mr.left + mr.right) * 0.5f, (mr.top + mr.bottom) * 0.5f, (mr.right - mr.left) * 0.5f});
            if (busy) {
                Round(c.dc, mr, dia + growPx * 2, Mix(col::panel2, col::warn, .22), col::warn);
            } else if (running) {
                Round(c.dc, mr, dia + growPx * 2, col::panel2, col::border);
                Halo(c.dc, (mr.left + mr.right) / 2, (mr.top + mr.bottom) / 2, dia / 2 + c.S(7), col::ok, (.04f + .10f * BoardBreath(3600.f + 140.f * (modIdx % 7))) * GlowK());
                BoardGlowCircle(c, mr, Mix(col::ok, col::accent, grow), true);   // 4.1.0.7: the colour slides, it does not jump
            } else {
                if (grow > .01f) Halo(c.dc, (mr.left + mr.right) / 2, (mr.top + mr.bottom) / 2, dia / 2 + c.S(8), col::accent, .35f * grow * GlowK());
                Round(c.dc, mr, dia + growPx * 2, Mix(col::panel2, col::accentDeep, grow), Mix(col::border, col::accent, grow));
            }
            if (busy || !ModIconDraw(c, mr, m.id, running))
                Text(c.dc, ClassifyWindhawkModIcon(Utf8ToW(sid), m.name), mr, c.u.f.icon, busy ? col::warn : running ? col::text : col::faint, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            const bool want = !m.enabled;
            if (s.whRunning && !g_busy) c.Hit(mr0, [sid, want] { BoardToggleWindhawkMod(sid, want); });
            else if (!s.whRunning) c.Hit(mr0, [] { NavGo(PWindhawk); });
            if (s.whRunning && AnubisBareId(Utf8ToW(sid)) == L"mouse-trail") c.HitAlt(mr0, [] { TrailLevelMenu(); });   // hold: Low / Medium / High / Ultra
            else c.HitAlt(mr0, [] { NavGo(PWindhawk); });
            ++modIdx;
        }
    }

    const RECT foot{r.left + c.S(14), r.bottom - c.S(24), r.right - c.S(14), r.bottom - c.S(4)};
    if (hoveredIdx >= 0) {
        const WhMod& hm = *list[hoveredIdx];
        const std::wstring st = hm.name + (!s.whRunning ? L" \x00B7 Ptah stopped" : hm.enabled ? L" \x00B7 ON (click to disable)" : L" \x00B7 OFF (click to enable)");
        Text(c.dc, st, foot, c.u.f.tiny, s.whRunning && hm.enabled ? col::ok : col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        Text(c.dc, !s.whRunning ? L"Ptah stopped / Manage" : L"Tap any glowing circle to turn off \x00B7 Manage >", foot, c.u.f.tiny, col::faint, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        c.Hit(foot, [] { NavGo(PWindhawk); });
    }
}

// ---------------------------------------------------------------- the page
void DrawBoardBar(Ctx& c) {
    const int h = c.S(38);
    const RECT bar{c.x, c.y, c.x + c.w, c.y + h};
    if (c.Visible(bar)) {
        int x = bar.right;
        auto button = [&](const wchar_t* label, Btn kind, std::function<void()> fn) {
            const int w = TextWidth(c.dc, label, c.u.f.btn) + c.S(26);
            const RECT b{x - w, bar.top + c.S(2), x, bar.bottom - c.S(2)};
            SnowOnButton(g_snowIconCaps, b);
            DrawButton(c.u, c.dc, b, label, kind, true, c.Hover(b));
            c.Hit(b, std::move(fn));
            x -= w + c.S(8);
        };
        if (g_boardEdit) {
            button(L"Done", Btn::Primary, [] { g_boardEdit = false; InvalidateRect(g_wnd, nullptr, FALSE); });
            button(L"+ Add widget", Btn::Secondary, [] { BoardAddMenu(); });
            const bool circular = Cfg().Bool(L"dashboard.circular", true);
            button(circular ? L"Layout: circular" : L"Layout: cards", Btn::Secondary, [circular] {
                SnapshotLookForUndo(L"Dashboard layout");
                Cfg().SetBool(L"dashboard.circular", !circular);
                Cfg().Save();
                InvalidateRect(g_wnd, nullptr, FALSE);
            });
            button(L"Reset layout", Btn::Ghost, [] { BoardSave(DashBoardWithAnubis(DashBoardDefault())); });
            button(L"Use the theme's design", Btn::Ghost, [] { SnapshotLookForUndo(L"Dashboard design"); g_boardEdit = false; Cfg().SetBool(L"dashboard.boardOn", false); Cfg().Save(); InvalidateRect(g_wnd, nullptr, FALSE); });
            Text(c.dc, L"Drag a card onto another to move it. The buttons on each card change its width and contents.", RECT{bar.left, bar.top, x, bar.bottom}, c.u.f.small, col::sub, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            button(L"\xFF0B  Edit dashboard", Btn::Secondary, [] { g_boardEdit = true; InvalidateRect(g_wnd, nullptr, FALSE); });
            {   // 4.1.0.7 (owner): the lamp: click turns the mouse light on the cards off or back on (a slow PC is faster without it);
                // right-click or hold: how strong it is (full, medium, low, off) and its style.
                const int lvl = Cfg().Int(L"appearance.glow", 2, 0, 3);   // 0 off, 1 medium, 2 full, 3 low
                const bool lampOn = lvl != 0;
                // 4.1.5.6 (owner): three states. Off -> on -> on with click effects -> off.
                const bool lampClick = lampOn && Cfg().Bool(L"appearance.lampClick", true);
                const int lDia = c.S(32), cyL = (bar.top + bar.bottom) / 2;
                const RECT lr{x - lDia, cyL - lDia / 2, x, cyL + lDia / 2};
                const bool hovL = c.Hover(lr);
                SnowOnButton(g_snowIconCaps, lr);
                if (hovL) HoverStorySet(L"lamp", L"\xEA80", L"Light", !lampOn ? L"Off. Click: light on. Right-click or hold: strength, style and the frost."
                                                                     : !lampClick ? L"On, no click effects. Click: also light up clicks. Right-click or hold: strength, style and the frost."
                                                                                  : L"On with click effects. Click: off. Right-click or hold: strength, style and the frost.", lampOn);
                if (lampOn) { Round(c.dc, lr, lDia, col::overlay, col::border); BoardGlowCircle(c, lr, CardGlowColor(col::accent), true); }
                else Round(c.dc, lr, lDia, hovL ? col::panel2 : col::overlay, hovL ? col::accent : col::border);
                Text(c.dc, L"\xEA80", lr, c.u.f.icon, lampOn ? CardGlowColor(col::accent) : col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                if (lampClick) {   // the third state: a small spark on the lamp
                    const int d = c.S(9);
                    const RECT sp{lr.right - d, lr.top, lr.right, lr.top + d};
                    Round(c.dc, sp, d, CardGlowColor(col::accent), CardGlowColor(col::accent));
                }
                c.Hit(lr, [lvl, lampClick] {
                    if (!lvl) {   // off -> on (no click effects)
                        Cfg().SetInt(L"appearance.glow", Cfg().Int(L"appearance.glowLast", 2, 1, 3)); Cfg().SetBool(L"appearance.lampClick", false);
                        LampToMod(Cfg().Int(L"appearance.glow", 2, 0, 3), -1, 0);
                    } else if (!lampClick) {   // on -> on with click effects
                        Cfg().SetBool(L"appearance.lampClick", true);
                        LampToMod(-1, -1, 1);
                    } else {   // -> off
                        Cfg().SetInt(L"appearance.glowLast", lvl); Cfg().SetInt(L"appearance.glow", 0);
                        LampToMod(0, -1, 0);
                    }
                    Cfg().Save();
                    InvalidateRect(g_wnd, nullptr, FALSE);
                });
                g_ui.AddAlt(lr, [lr] {
                    HMENU m = CreatePopupMenu();
                    const int cur = Cfg().Int(L"appearance.glow", 2, 0, 3), st = Cfg().Int(L"appearance.glowStyle", 0, 0, 4);
                    AppendMenuW(m, MF_STRING | (cur == 2 ? MF_CHECKED : 0), 1, L"Full light (as it is)");
                    AppendMenuW(m, MF_STRING | (cur == 1 ? MF_CHECKED : 0), 2, L"Medium light");
                    AppendMenuW(m, MF_STRING | (cur == 3 ? MF_CHECKED : 0), 3, L"Low light");
                    AppendMenuW(m, MF_STRING | (cur == 0 ? MF_CHECKED : 0), 4, L"Off");
                    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
                    const wchar_t* styles[5] = {L"Style: the theme's colours", L"Style: AnkhCore ice", L"Style: Pharaoh gold", L"Style: Cyber neon", L"Style: Crystal"};
                    for (int i = 0; i < 5; ++i) AppendMenuW(m, MF_STRING | (st == i ? MF_CHECKED : 0), 10 + i, styles[i]);
                    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
                    const bool follow = Cfg().Bool(L"appearance.followMod", true);
                    AppendMenuW(m, MF_STRING | (follow ? MF_CHECKED : 0), 20, L"AnkhCore colours follow the light mod (Cyber, Pharaoh...)");
                    AppendMenuW(m, MF_STRING | (Cfg().Bool(L"appearance.lampClick", true) ? MF_CHECKED : 0), 21, L"Click effects (glint when you click a window)");
                    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
                    HMENU dm = CreatePopupMenu();
                    const int dim = Cfg().Int(L"appearance.dim", 0, 0, 80);
                    const wchar_t* dims[5] = {L"Off", L"20%", L"40%", L"60%", L"80%"};
                    for (int i = 0; i < 5; ++i) AppendMenuW(dm, MF_STRING | (dim == i * 20 ? MF_CHECKED : 0), 50 + i, dims[i]);
                    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(dm), L"Window darkness");
                    // the frost: where it shows and how much
                    HMENU fm = CreatePopupMenu();
                    const int wh = SnowWhere(), am = Cfg().Int(L"dashboard.snowAmount", 1, 0, 2);
                    AppendMenuW(fm, MF_STRING | (Cfg().Bool(L"dashboard.snow", true) ? MF_CHECKED : 0), 30, L"Frost on");
                    AppendMenuW(fm, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(fm, MF_STRING | ((wh & 1) ? MF_CHECKED : 0), 31, L"On the top bar");
                    AppendMenuW(fm, MF_STRING | ((wh & 2) ? MF_CHECKED : 0), 32, L"On the cards");
                    AppendMenuW(fm, MF_STRING | ((wh & 4) ? MF_CHECKED : 0), 33, L"On the Scan circle");
                    AppendMenuW(fm, MF_STRING | ((wh & 8) ? MF_CHECKED : 0), 34, L"On the desktop Sidebar (heavier)");
                    AppendMenuW(fm, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(fm, MF_STRING | (am == 0 ? MF_CHECKED : 0), 40, L"Light frost");
                    AppendMenuW(fm, MF_STRING | (am == 1 ? MF_CHECKED : 0), 41, L"Normal frost");
                    AppendMenuW(fm, MF_STRING | (am == 2 ? MF_CHECKED : 0), 42, L"Heavy frost");
                    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(fm), L"Frost (\x2744)");
                    POINT p{lr.left, lr.bottom}; ClientToScreen(g_wnd, &p);
                    const int pick = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, g_wnd, nullptr);
                    DestroyMenu(m);
                    if (pick >= 1 && pick <= 4) { Cfg().SetInt(L"appearance.glow", pick == 1 ? 2 : pick == 2 ? 1 : pick == 3 ? 3 : 0); LampToMod(Cfg().Int(L"appearance.glow", 2, 0, 3), -1); }
                    else if (pick == 20) Cfg().SetBool(L"appearance.followMod", !Cfg().Bool(L"appearance.followMod", true));
                    else if (pick == 21) { const bool on = !Cfg().Bool(L"appearance.lampClick", true); Cfg().SetBool(L"appearance.lampClick", on); LampToMod(-1, -1, on ? 1 : 0); }
                    else if (pick == 30) Cfg().SetBool(L"dashboard.snow", !Cfg().Bool(L"dashboard.snow", true));
                    else if (pick >= 50 && pick <= 54) Cfg().SetInt(L"appearance.dim", (pick - 50) * 20);
                    else if (pick >= 31 && pick <= 34) Cfg().SetInt(L"dashboard.snowWhere", SnowWhere() ^ (1 << (pick - 31)));
                    else if (pick >= 40 && pick <= 42) Cfg().SetInt(L"dashboard.snowAmount", pick - 40);
                    else if (pick >= 10) { Cfg().SetInt(L"appearance.glowStyle", pick - 10); LampToMod(-1, pick - 10); }
                    if (pick) { Cfg().Save(); InvalidateRect(g_wnd, nullptr, FALSE); }
                });
                x -= lDia + c.S(8);
            }
            {   // December snowfall toggle button
                const bool snowOn = Cfg().Bool(L"dashboard.snow", true);
                const int sDia = c.S(32), cyS = (bar.top + bar.bottom) / 2;
                const RECT sr{x - sDia, cyS - sDia / 2, x, cyS + sDia / 2};
                const bool hovS = c.Hover(sr);
                SnowOnButton(g_snowIconCaps, sr);
                if (hovS) HoverStorySet(L"snow", L"\x2744", L"Winter frost & snow", snowOn ? L"On. Click to stop the snow." : L"Off. Click for snow and frost.", snowOn);
                if (snowOn) {
                    Round(c.dc, sr, sDia, col::overlay, col::border);
                    BoardGlowCircle(c, sr, col::accent, true);
                } else {
                    Round(c.dc, sr, sDia, hovS ? col::panel2 : col::overlay, hovS ? col::accent : col::border);
                }
                Text(c.dc, L"\x2744", sr, c.u.f.small, snowOn ? col::accent : col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                c.Hit(sr, [snowOn] {
                    Cfg().SetBool(L"dashboard.snow", !snowOn); Cfg().Save();
                    g_snowSince = !snowOn ? GetTickCount64() : 0;
                    g_snowThawAt.clear();
                    InvalidateRect(g_wnd, nullptr, FALSE);
                });
                if (hovS) {   // nobody could tell what a bare snowflake does: name it on hover, same as the section icons below.
                    const wchar_t* label = snowOn ? L"Winter frost & snow \x2013 on" : L"Winter frost & snow \x2013 off";
                    const int tw = TextWidth(c.dc, label, c.u.f.tiny) + c.S(16);
                    const int tipLeft = std::clamp(sr.left + sDia / 2 - tw / 2, bar.left, bar.right - tw);
                    const RECT tipF{tipLeft, bar.top - c.S(26), tipLeft + tw, bar.top - c.S(4)};
                    Round(c.dc, tipF, c.S(11), col::overlay, col::accent);
                    Text(c.dc, label, tipF, c.u.f.tiny, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                }
                x -= sDia + c.S(8);
            }
            {   // 4.1.5.6 (owner): Refresh: Windows is told that settings, icons and file types changed, then Explorer restarts
                const int rDia = c.S(32), cyR = (bar.top + bar.bottom) / 2;
                const RECT rr{x - rDia, cyR - rDia / 2, x, cyR + rDia / 2};
                const bool disR = g_busy;
                const bool hovR = !disR && c.Hover(rr);
                SnowOnButton(g_snowIconCaps, rr);
                if (hovR || (disR && c.Hover(rr))) HoverStorySet(L"refresh", L"\xE72C", L"Refresh", disR ? L"Busy: wait for the active operation to finish." : L"Refreshes Windows (settings, icons, file types) and restarts Explorer. Open File Explorer windows close.", false);
                Round(c.dc, rr, rDia, disR ? col::panel : hovR ? col::panel2 : col::overlay, disR ? col::border : hovR ? col::accent : col::border);
                Text(c.dc, L"\xE72C", rr, c.u.f.icon, disR ? col::faint : hovR ? col::accent : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                if (!disR) c.Hit(rr, [] {
                    if (TestGuard(L"Refresh")) return;
                    RunOp(L"Refresh", [] {
                        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr);
                        DWORD_PTR r = 0;
                        for (const wchar_t* area : {L"Environment", L"Policy", L"ImmersiveColorSet", L"WindowsThemeElement", L"intl"})
                            SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(area), SMTO_ABORTIFHUNG, 1500, &r);
                        SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, SPI_SETNONCLIENTMETRICS, 0, SMTO_ABORTIFHUNG, 1500, &r);
                        wchar_t sys[MAX_PATH]{}; GetSystemDirectoryW(sys, MAX_PATH);
                        RunAsUser(std::wstring(sys) + L"\\ie4uinit.exe", L"-show", 8000);   // the icon cache
                        return RestartExplorerShell();
                    });
                });
                x -= rDia + c.S(8);
            }
            {   // V4-5: Unified Notification Center bell + unread counter in top bar
                const int nDia = c.S(32), cyN = (bar.top + bar.bottom) / 2;
                const RECT nr{x - nDia, cyN - nDia / 2, x, cyN + nDia / 2};
                const bool hovN = c.Hover(nr);
                const int unread = ak_ui::NotifyCenterUnreadCount();
                SnowOnButton(g_snowIconCaps, nr);
                if (hovN) HoverStorySet(L"notify:center", L"\xEA8F", L"Notifications",
                    unread > 0 ? (std::to_wstring(unread) + L" unread notification(s). Click to view history.") : L"Unified notification history and alerts.",
                    ak_ui::g_notifyCenterOpen || unread > 0);
                Round(c.dc, nr, nDia, ak_ui::g_notifyCenterOpen ? col::accentDeep : hovN ? col::panel2 : col::overlay,
                      ak_ui::g_notifyCenterOpen || hovN ? col::accent : col::border);
                Text(c.dc, L"\xEA8F", nr, c.u.f.icon, ak_ui::g_notifyCenterOpen || unread > 0 ? col::accent : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                if (unread > 0) {
                    const std::wstring badge = unread > 9 ? L"9+" : std::to_wstring(unread);
                    const int bw = std::max(c.S(15), TextWidth(c.dc, badge, c.u.f.tiny) + c.S(6));
                    const RECT br{nr.right - bw + c.S(3), nr.top - c.S(3), nr.right + c.S(3), nr.top + c.S(12)};
                    Round(c.dc, br, c.S(10), col::err, col::bg);
                    Text(c.dc, badge, br, c.u.f.tiny, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
                c.Hit(nr, [] {
                    ak_ui::g_notifyCenterOpen = !ak_ui::g_notifyCenterOpen;
                    if (ak_ui::g_notifyCenterOpen) ak_ui::NotifyCenterMarkAllRead();
                    InvalidateRect(g_wnd, nullptr, FALSE);
                });
                x -= nDia + c.S(8);
            }

            // Left side: horizontal straight row of larger main page circles with smooth hover animation
            const std::vector<int> order = HubSectionOrder();
            const int curSec = NavSectionOf(g_page);
            const int dia = c.S(36), step = dia + c.S(6), cy = (bar.top + bar.bottom) / 2;
            int px = bar.left;
            int hovSec = -1;
            const int maxLeftX = x - c.S(12);
            for (int sec : order) {
                if (px + dia > maxLeftX) break;
                const RECT cr0{px, cy - dia / 2, px + dia, cy + dia / 2};
                const bool hov = c.Hover(cr0), active = sec == curSec;
                if (hov) { hovSec = sec; HoverStorySet(L"sec:" + std::to_wstring(sec), kNav[sec].icon, kNav[sec].name, L"Open " + std::wstring(kNav[sec].name)); }
                const float grow = g_anim.To(kHubAnimId + 0x700 + sec, hov ? 1.f : 0.f, 150);
                const int gPx = static_cast<int>(c.S(3) * grow);
                const RECT cr{cr0.left - gPx, cr0.top - gPx, cr0.right + gPx, cr0.bottom + gPx};
                g_snowIconCaps.push_back({(cr.left + cr.right) * 0.5f, (cr.top + cr.bottom) * 0.5f, (cr.right - cr.left) * 0.5f});
                if (hov) Halo(c.dc, (cr.left + cr.right) / 2, (cr.top + cr.bottom) / 2, dia / 2 + c.S(8), col::accent, .35f * GlowK());
                Round(c.dc, cr, dia + gPx * 2, hov ? col::accentDeep : active ? Mix(col::panel2, col::accent, .22) : col::panel2, hov || active ? col::accent : col::border);
                Text(c.dc, kNav[sec].icon, cr, c.u.f.icon, hov || active ? col::accent : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                c.Hit(cr0, [sec] {
                    if (kNav[sec].pages.size() == 1) NavGo(kNav[sec].pages[0]);
                    else HubOpenSection(sec);
                });
                px += step;
            }
            // owner: the hovered name never takes room from the row (it used to push Anubis back into the chat card); it shows only if it fits
            auto hovTip = [&](int limit) {
                if (hovSec < 0) return;
                const int tw = TextWidth(c.dc, kNav[hovSec].name, c.u.f.tiny) + c.S(16);
                if (px + c.S(4) + tw > limit) return;
                const RECT tip{px + c.S(4), cy - c.S(11), px + c.S(4) + tw, cy + c.S(11)};
                Round(c.dc, tip, c.S(11), col::overlay, col::accent);
                Text(c.dc, kNav[hovSec].name, tip, c.u.f.tiny, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            };

            // A7: compact Service Status pill (Ptah & Security) in top bar when space permits
            if (x - px > c.S(290)) {
                const Cache& cs = Snapshot();
                const int sw = c.S(92);
                const RECT sr{x - sw, cy - c.S(14), x, cy + c.S(14)};
                const bool hovSvc = c.Hover(sr);
                Round(c.dc, sr, c.S(14), hovSvc ? col::panel2 : col::overlay, hovSvc ? col::accent : col::border);
                const COLORREF whCol = cs.whRunning ? col::ok : cs.whInstalled ? col::warn : col::faint;
                const COLORREF secCol = !cs.deepDone ? col::faint : (cs.sec.avOn && cs.sec.firewall) ? col::ok : col::warn;
                DrawDot(c.dc, sr.left + c.S(10), cy - c.S(3), c.S(6), whCol);
                Text(c.dc, L"Ptah", RECT{sr.left + c.S(18), sr.top, sr.left + c.S(50), sr.bottom}, c.u.f.tiny, col::sub, DT_VCENTER | DT_SINGLELINE);
                DrawDot(c.dc, sr.left + c.S(52), cy - c.S(3), c.S(6), secCol);
                Text(c.dc, L"Sec", RECT{sr.left + c.S(60), sr.top, sr.right - c.S(6), sr.bottom}, c.u.f.tiny, col::sub, DT_VCENTER | DT_SINGLELINE);
                if (hovSvc) HoverStorySet(L"svc:bar", L"\xE9D9", L"Services", std::wstring(L"Ptah: ") + (cs.whRunning ? L"Running" : L"Stopped") + L" · Security: " + (!cs.deepDone ? L"Checking" : (cs.sec.avOn && cs.sec.firewall) ? L"Protected" : L"Check"), cs.whRunning);
                c.Hit(sr, [] { NavGo(PWindhawk); });
                x -= sw + c.S(8);
            }
            // Compact Work Profile icon circles right beside Edit dashboard
            if (x - px > c.S(190)) {
                const std::wstring activeProf = Cfg().Str(L"profile.active", L"");
                if (ProfileCanUndo()) {
                    const RECT ur{x - c.S(32), cy - c.S(16), x, cy + c.S(16)};
                    const bool hovU = c.Hover(ur);
                    Round(c.dc, ur, c.S(32), hovU ? col::accentDeep : col::panel2, hovU ? col::accent : col::border);
                    Text(c.dc, L"\xE7A7", ur, c.u.f.icon, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    c.Hit(ur, [] { ProfileUndo(); });
                    x -= c.S(38);
                }
                const auto& allProf = ak::WorkProfiles();
                auto profIcon = [](const std::wstring& id) -> const wchar_t* {
                    if (id == L"gaming") return L"\xE7FC";
                    if (id == L"development") return L"\xE943";
                    if (id == L"creation") return L"\xE790";
                    if (id == L"maintenance") return L"\xE90F";
                    return L"\xE74F";
                };
                const int pDia = c.S(32);
                int pIdx = 0;
                for (auto it = allProf.rbegin(); it != allProf.rend(); ++it, ++pIdx) {
                    if (x - pDia < px + c.S(8)) break;
                    const RECT pr0{x - pDia, cy - pDia / 2, x, cy + pDia / 2};
                    const bool on = activeProf == it->id, hov = c.Hover(pr0);
                    if (hov) HoverStorySet(L"prof:" + it->id, profIcon(it->id), it->name + (on ? L" profile (on)" : L" profile"), it->summary, on);   // 4.2.1.9 (owner): said on the screen, not over Anubis
                    const float grow = g_anim.To(kHubAnimId + 0x740 + pIdx, hov ? 1.f : 0.f, 150);
                    const int gPx = static_cast<int>(c.S(3) * grow);
                    const RECT pr{pr0.left - gPx, pr0.top - gPx, pr0.right + gPx, pr0.bottom + gPx};
                    SnowOnButton(g_snowIconCaps, pr);
                    if (on) {
                        Round(c.dc, pr, pDia + gPx * 2, col::overlay, col::border);
                        BoardGlowCircle(c, pr, col::ok, true);
                    } else {
                        if (hov) Halo(c.dc, (pr.left + pr.right) / 2, (pr.top + pr.bottom) / 2, pDia / 2 + c.S(8), col::accent, .35f * GlowK());
                        Round(c.dc, pr, pDia + gPx * 2, hov ? col::panel2 : col::overlay, hov ? col::accent : col::border);
                    }
                    Text(c.dc, profIcon(it->id), pr, c.u.f.icon, on ? col::ok : hov ? col::accent : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    const std::wstring pid = it->id;
                    c.Hit(pr0, [pid] { ProfileApply(pid); });
                    c.HitAlt(pr0, [] { NavGo(PContextProfiles); });
                    x -= pDia + c.S(6);
                }
                hovTip(x - c.S(8));
            } else hovTip(maxLeftX);
        }
    }
    c.y += h + c.S(10);
}
// The controls laid over a card while editing. The card itself is the drag handle.
void BoardEditOverlay(Ctx& c, const RECT& r, int id, int index, int count, int span) {
    const bool target = g_boardDrag >= 0 && g_boardDrag != id && PtInRect(&r, c.u.mouse);
    if (c.dc.d2d()) c.dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(D2DRect(r), static_cast<float>(c.S(13)), static_cast<float>(c.S(13))), c.dc.d->Brush(RGB(4, 8, 16), g_boardDrag == id ? .86f : .74f));
    const float edge = target ? 3.f : 1.4f;
    if (c.dc.d2d()) c.dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2DRect(r), static_cast<float>(c.S(13)), static_cast<float>(c.S(13))), c.dc.d->Brush(target ? col::ok : col::accent, .95f), edge);
    c.Hit(r, [id] {   // press: drag this card; release over another card: take its place
        if (GetKeyState(VK_LBUTTON) >= 0) return;
        g_boardDrag = id; g_dragging = true; SetCapture(g_wnd);
        g_dragFn = [] {};
        g_dragEnd = [id] {
            const int moving = id; g_boardDrag = -1;
            for (const auto& [other, rr] : g_boardRects) if (other != moving && PtInRect(&rr, g_ui.mouse)) {
                const auto items = BoardItems();
                BoardSave(DashBoardMove(items, DashBoardFind(items, moving), DashBoardFind(items, other)));
                break;
            }
        };
    });
    const int mid = (r.top + r.bottom) / 2;
    Text(c.dc, kBoardNames[id], RECT{r.left + c.S(8), mid - c.S(34), r.right - c.S(8), mid - c.S(8)}, c.u.f.btn, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    struct EditBtn { std::wstring label; bool on; std::function<void()> fn; };
    std::vector<EditBtn> btns;
    btns.push_back({L"\x25C0", index > 0, [index] { BoardSave(DashBoardMove(BoardItems(), index, index - 1)); }});
    btns.push_back({L"\x25B6", index + 1 < count, [index] { BoardSave(DashBoardMove(BoardItems(), index, index + 1)); }});
    if (id != DbMonitors) btns.push_back({span == 1 ? L"1/3" : span == 2 ? L"2/3" : L"Full", true, [id] { auto v = BoardItems(); const int at = DashBoardFind(v, id); if (at >= 0) { v[at].span = v[at].span % 3 + 1; BoardSave(v); } }});
    btns.push_back({L"Contents", true, [id] { BoardCardMenu(id); }});
    btns.push_back({L"\x2715", true, [id] { BoardSave(DashBoardToggle(BoardItems(), id)); }});
    std::vector<int> widths; int total = -c.S(6);
    for (const auto& b : btns) { widths.push_back(std::max(c.S(34), TextWidth(c.dc, b.label, c.u.f.btn) + c.S(18))); total += widths.back() + c.S(6); }
    int x = (r.left + r.right - total) / 2;
    for (size_t i = 0; i < btns.size(); ++i) {
        const RECT b{x, mid, x + widths[i], mid + c.S(32)};
        DrawButton(c.u, c.dc, b, btns[i].label, Btn::Secondary, btns[i].on, btns[i].on && c.Hover(b));
        if (btns[i].on) c.Hit(b, btns[i].fn);
        x += widths[i] + c.S(6);
    }
}

// 3.9.0: two more cards for the widget board (not in the default layout; added from the board's "Add a card" menu).
// The slow-PC check (System Detective): the last answer, each finding with how sure it is.
void BoardDetective(Ctx& c, const RECT& r) {
    BoardTitle(c, r, L"Why is my PC slow?");
    const RECT btn{r.right - c.S(130), r.top + c.S(10), r.right - c.S(16), r.top + c.S(40)};
    SnowOnButton(g_snowIconCaps, btn);
    DrawButton(c.u, c.dc, btn, g_detBusy ? L"Checking\x2026" : L"Find out", Btn::Primary, !g_detBusy, c.Hover(btn));
    c.Hit(btn, [] { DetectiveStart(); });
    ak::DetReport rep; bool have; { std::lock_guard<std::mutex> lk(g_detMx); rep = g_detReport; have = g_detHave; }
    int y = r.top + c.S(52);
    if (!have) { Text(c.dc, L"Reads memory, drive space, temperature, windows that do not answer and critical services. It changes nothing.", RECT{r.left + c.S(18), y, r.right - c.S(18), r.bottom - c.S(10)}, c.u.f.small, col::sub, DT_WORDBREAK); return; }
    Text(c.dc, ak::DetHeadline(rep), RECT{r.left + c.S(18), y, r.right - c.S(18), y + c.S(22)}, c.u.f.small, col::accent, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += c.S(28);
    int shown = 0;
    for (const ak::DetFinding& d : rep.findings) {
        if (y + c.S(40) > r.bottom - c.S(8) || shown >= 4) break;
        const COLORREF tone = d.level == ak::DetLevel::Confirmed ? col::warn : d.level == ak::DetLevel::Probable ? col::accent : col::faint;
        Text(c.dc, ak::DetLevelName(d.level), RECT{r.left + c.S(18), y, r.left + c.S(96), y + c.S(38)}, c.u.f.tiny, tone, DT_VCENTER | DT_SINGLELINE);
        Text(c.dc, d.title, RECT{r.left + c.S(100), y, r.right - c.S(18), y + c.S(38)}, c.u.f.small, col::text, DT_VCENTER | DT_WORDBREAK | DT_END_ELLIPSIS);
        {   // a finding takes you to where it is fixed
            const std::wstring low = Lower(d.title);
            auto has = [&](const wchar_t* w) { return low.find(w) != std::wstring::npos; };
            const int page = has(L"temperature") || has(L"hot") ? PFan : has(L"drive") || has(L"disk") || has(L"space") ? PStorageRadar :
                             has(L"memory") || has(L"processor") || has(L"cpu") || has(L"respond") ? PProcMgr : has(L"start") ? PWatchdog : PSystemCare;
            const RECT hit{r.left + c.S(12), y, r.right - c.S(12), y + c.S(38)};
            if (c.Hover(hit)) Round(c.dc, RECT{hit.left, hit.bottom - c.S(2), hit.right, hit.bottom}, c.S(2), col::accent, col::accent);
            c.Hit(hit, [page] { NavGo(page); });
        }
        y += c.S(42); ++shown;
    }
    if (rep.findings.empty() && !rep.notChecked.empty()) Text(c.dc, std::to_wstring(rep.notChecked.size()) + L" item(s) could not be checked.", RECT{r.left + c.S(18), y, r.right - c.S(18), y + c.S(22)}, c.u.f.small, col::faint, DT_SINGLELINE);
}
// The work profiles: one press shows the exact changes and asks.
void BoardProfiles(Ctx& c, const RECT& r) {
    BoardTitle(c, r, L"Work profile");
    const std::wstring active = Cfg().Str(L"profile.active", L"");
    const auto& all = ak::WorkProfiles();
    const int n = static_cast<int>(all.size());
    const int bh = std::max(c.S(22), (static_cast<int>(r.bottom - r.top) - c.S(48) - (ProfileCanUndo() ? c.S(30) : 0)) / std::max(1, n) - c.S(4));
    int y = r.top + c.S(40);
    for (const auto& p : all) {
        const RECT b{r.left + c.S(14), y, r.right - c.S(14), y + bh};
        const bool on = active == p.id, hov = c.Hover(b);
        Round(c.dc, b, c.S(12), on ? col::accentDeep : hov ? col::panel2 : col::overlay, on || hov ? col::accent : col::border);
        Text(c.dc, p.name, RECT{b.left + c.S(12), b.top, b.right - c.S(8), b.bottom}, c.u.f.small, on ? col::accent : col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const std::wstring id = p.id; c.Hit(b, [id] { ProfileApply(id); });
        c.HitAlt(b, [] { NavGo(PContextProfiles); });
        y += bh + c.S(4);
    }
    if (ProfileCanUndo()) {
        const RECT u{r.left + c.S(14), r.bottom - c.S(34), r.right - c.S(14), r.bottom - c.S(8)};
        SnowOnButton(g_snowIconCaps, u);
        DrawButton(c.u, c.dc, u, L"Undo the last profile", Btn::Secondary, true, c.Hover(u));
        c.Hit(u, [] { ProfileUndo(); });
    }
}

// 4.0.3.8 (owner): Artistic Winter Frost & 6-Pointed Snowflakes drawn over the ENTIRE window (header + cards + center circle).
// - Dense recursive white ice crystal ferns freeze inside every card and the top header bar.
// - Clicking any card (or header) immediately thaws its frost, which stays clear ~6s then slowly re-freezes!
// - Real 6-pointed rotating snowflakes fall in front of everything (including the Scan circle and top bar).
// 4.1.0.7 (owner): on by default all winter (December to February), gone by itself when winter ends; the snowflake button turns it off.
inline bool SnowSeason() { SYSTEMTIME st; GetLocalTime(&st); return st.wMonth == 12 || st.wMonth <= 2; }
inline bool g_frostRenderFull = false;   // the cached picture is drawn fully frozen; how much shows is a fade on top
inline float SnowFreezeFor(int id, ULONGLONG nowMs) {
    if (g_frostRenderFull) return 1.f;
    auto it = g_snowThawAt.find(id);
    if (it != g_snowThawAt.end()) {
        const float sinceThaw = static_cast<float>(nowMs - it->second) / 1000.f;
        if (sinceThaw < 8.0f) return 0.f;   // stays warm & clear after being clicked
        return std::clamp((sinceThaw - 8.0f) / 30.0f, 0.f, 1.f);
    }
    // 4.1.0.7 (owner): "not at once": nothing for the first 10 s on the Dashboard, then the ice creeps in over 40 s
    const float elapsed = static_cast<float>(nowMs - g_snowSince) / 1000.f;
    return std::clamp((elapsed - 10.0f) / 40.0f, 0.f, 1.f);
}

// Seeded organic frost fern: irregular angles, lengths, and soft white frosted-glass mist ("تشبيح أبيض") between crystal veins
inline void DrawOrganicFrostBranch(ID2D1DeviceContext* dc, D2DSurface* surf, float x, float y, float angle, float len, int depth, float alpha, float width, uint32_t& rng) {
    if (depth <= 0 || len < 3.0f || alpha < 0.02f) return;
    auto rnd01 = [&]() -> float {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return static_cast<float>(rng & 0xFFFFu) / 65535.f;
    };
    const float ex = x + std::cos(angle) * len;
    const float ey = y + std::sin(angle) * len;
    const COLORREF col = (depth >= 2) ? RGB(248, 252, 255) : RGB(224, 242, 255);
    // Soft cloudy white frost blotch ("تشبيح أبيض") behind the crystal vein
    if (depth >= 2) {
        const float mx = (x + ex) * 0.5f, my = (y + ey) * 0.5f;
        surf->Halo(mx, my, len * (0.48f + rnd01() * 0.25f), RGB(244, 250, 255), alpha * 0.26f);
    }
    dc->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(ex, ey), surf->Brush(col, alpha), width);
    if (depth > 1) {
        const int twigs = 2 + static_cast<int>(rnd01() * 2.f);
        for (int i = 0; i < twigs; ++i) {
            const float tPos = 0.30f + 0.58f * rnd01();
            const float bx = x + (ex - x) * tPos, by = y + (ey - y) * tPos;
            const float side = (i % 2 == 0) ? 1.f : -1.f;
            const float dAng = side * (0.38f + rnd01() * 0.42f);
            const float subLen = len * (0.34f + rnd01() * 0.28f);
            DrawOrganicFrostBranch(dc, surf, bx, by, angle + dAng, subLen, depth - 1, alpha * (0.65f + rnd01() * 0.22f), width * 0.72f, rng);
        }
    }
}

inline void DrawSnowflakeCrystal(ID2D1DeviceContext* dc, D2DSurface* surf, float cx, float cy, float rad, float rot, float alpha) {
    auto* br = surf->Brush(RGB(246, 252, 255), alpha);
    auto* subBr = surf->Brush(RGB(214, 240, 255), alpha * 0.72f);
    const float stroke = std::max(0.75f, rad * 0.16f);
    for (int k = 0; k < 6; ++k) {
        const float a = rot + k * 1.04719755f;
        const float ca = std::cos(a), sa = std::sin(a);
        const float ex = cx + ca * rad, ey = cy + sa * rad;
        dc->DrawLine(D2D1::Point2F(cx, cy), D2D1::Point2F(ex, ey), br, stroke);
        if (rad >= 3.2f) {
            const float bx = cx + ca * (rad * 0.58f), by = cy + sa * (rad * 0.58f);
            const float bl = rad * 0.36f;
            dc->DrawLine(D2D1::Point2F(bx, by), D2D1::Point2F(bx + std::cos(a + 0.62f) * bl, by + std::sin(a + 0.62f) * bl), subBr, stroke * 0.78f);
            dc->DrawLine(D2D1::Point2F(bx, by), D2D1::Point2F(bx + std::cos(a - 0.62f) * bl, by + std::sin(a - 0.62f) * bl), subBr, stroke * 0.78f);
        }
    }
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), stroke * 0.9f, stroke * 0.9f), br);
}

// 4.1.0.6 (owner): "the lines must join up, a real freeze". Ice spreads from the card's edges as a net: crystal points,
// each joined to its nearest neighbours, so the lines meet and close into cells like frost on a window; short feathers
// grow from some of the joints. Denser and brighter at the edge, thinning toward the middle; `fz` is how far it reached.
inline void DrawFrostNet(ID2D1DeviceContext* dc, D2DSurface* surf, const D2D1_RECT_F& q, float fz, uint32_t seed, bool skipTL, bool skipTR, bool skipBL, bool skipBR) {
    auto rnd = [&seed]() -> float { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return static_cast<float>(seed & 0xFFFFu) / 65535.f; };
    const float w = q.right - q.left, h = q.bottom - q.top, m = std::min(w, h);
    const float band = std::min(m * 0.42f, static_cast<float>(g_ui.S(96)));   // the widest the ice ever grows from an edge
    const float reach = band * (0.30f + 0.70f * fz);
    // crystals on a jittered grid inside the band, fewer toward the middle; the same set at every freeze level
    const float bandArea = 2.f * (w + h) * band;
    const float sp = std::max(static_cast<float>(g_ui.S(8)), std::sqrt(bandArea / 700.f));
    struct Pt { float x, y, d; };
    std::vector<Pt> pts;
    for (float y = q.top + sp * .5f; y < q.bottom; y += sp)
        for (float x = q.left + sp * .5f; x < q.right; x += sp) {
            const float px = x + (rnd() - .5f) * sp * .9f, py = y + (rnd() - .5f) * sp * .9f;
            const float d = std::min(std::min(px - q.left, q.right - px), std::min(py - q.top, q.bottom - py));
            const float keep = rnd();
            if (d < 0.f || d > reach) continue;
            const float e = 1.f - d / band;
            if (keep > 0.25f + 0.75f * e * e) continue;                    // thins toward the middle
            const bool top = py - q.top < h * .5f, left = px - q.left < w * .5f;
            if ((skipTL && top && left) || (skipTR && top && !left) || (skipBL && !top && left) || (skipBR && !top && !left)) {
                const float cx = left ? q.right : q.left, cy = top ? q.bottom : q.top;   // the carved corner near Scan keeps clear
                (void)cx; (void)cy;
                const float ex = left ? px - q.left : q.right - px, ey = top ? py - q.top : q.bottom - py;
                if (std::min(ex, ey) > band * 0.25f && std::hypot(px - (left ? q.right : q.left), py - (top ? q.bottom : q.top)) < m * 0.85f) continue;
            }
            pts.push_back({px, py, d});
        }
    const COLORREF ice = RGB(246, 252, 255), pale = RGB(214, 238, 255);
    const float link = sp * 1.9f;
    for (size_t i = 0; i < pts.size(); ++i) {
        float best[3] = {1e9f, 1e9f, 1e9f}; int idx[3] = {-1, -1, -1};
        for (size_t j = 0; j < pts.size(); ++j) {
            if (j == i) continue;
            const float dx = pts[j].x - pts[i].x; if (dx > link || dx < -link) continue;
            const float dy = pts[j].y - pts[i].y; if (dy > link || dy < -link) continue;
            const float dd = std::sqrt(dx * dx + dy * dy);
            for (int k = 0; k < 3; ++k) if (dd < best[k]) { for (int s2 = 2; s2 > k; --s2) { best[s2] = best[s2 - 1]; idx[s2] = idx[s2 - 1]; } best[k] = dd; idx[k] = static_cast<int>(j); break; }
        }
        const float e = 1.f - std::clamp(pts[i].d / band, 0.f, 1.f);
        for (int k = 0; k < 3; ++k) {
            if (idx[k] < 0 || best[k] > link) continue;
            if (k < 2 && idx[k] < static_cast<int>(i)) continue;            // each pair once
            if (k == 2 && rnd() < .45f) continue;
            const Pt& o = pts[idx[k]];
            const float e2 = 1.f - std::clamp(o.d / band, 0.f, 1.f);
            const float ee = (e + e2) * .5f;
            dc->DrawLine(D2D1::Point2F(pts[i].x, pts[i].y), D2D1::Point2F(o.x, o.y), surf->Brush(k == 0 ? ice : pale, (0.06f + 0.40f * ee * ee) * fz), 0.55f + 0.65f * ee);
        }
        if (e > .55f && rnd() < .30f) {   // a fine feather from the joint
            const float ang = rnd() * 6.2832f;
            DrawOrganicFrostBranch(dc, surf, pts[i].x, pts[i].y, ang, sp * (0.7f + rnd() * 0.8f), 2, 0.30f * fz * e, 0.7f, seed);
        }
    }
}

// 4.1.0.7 (owner sent the picture: "exactly like this, but transparent"): res/frost_frame.png, made from it with the grey
// middle taken out (alpha from how far each pixel is from that grey). Ice grows from the edges: the band widens and
// grows clearer with `fz`.
inline Px g_frostFrame; inline bool g_frostFrameTried = false;
// Every card gets its own frost from the one picture: each corner may come from any of the picture's four corners (mirrored
// to fit), each side from a different stretch of the picture's edges, mirrored or not, so no two cards look the same.
// A soft mask per kind of piece: it fades the sides where the piece meets its neighbour (bit 1 left, 2 right, 4 top,
// 8 bottom), so pieces taken from different places of the picture melt into each other instead of showing a square edge.
inline ComPtr<ID2D1Bitmap> g_frostMask[16]; inline ID2D1DeviceContext* g_frostMaskDc = nullptr;
inline ID2D1Bitmap* FrostMask(ID2D1DeviceContext* dc, int fades) {
    if (g_frostMaskDc != dc) { for (auto& m : g_frostMask) m.Reset(); g_frostMaskDc = dc; }
    if (!g_frostMask[fades]) {
        constexpr int N = 64; std::vector<uint32_t> px(N * N);
        auto ramp = [](float t) { t = std::clamp(t / 0.40f, 0.f, 1.f); return t * t * (3.f - 2.f * t); };   // a broad feather blends the side ribbon into its corner
        for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
            const float u = (x + .5f) / N, v = (y + .5f) / N;
            float a = 1.f;
            if (fades & 1) a *= ramp(u); if (fades & 2) a *= ramp(1.f - u);
            if (fades & 4) a *= ramp(v); if (fades & 8) a *= ramp(1.f - v);
            const uint32_t A = static_cast<uint32_t>(a * 255.f + .5f);
            px[y * N + x] = (A << 24) | (A << 16) | (A << 8) | A;
        }
        const D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        dc->CreateBitmap(D2D1::SizeU(N, N), px.data(), N * 4, bp, &g_frostMask[fades]);
    }
    return g_frostMask[fades].Get();
}
inline void FrostPiece(Dc dcWrap, D2D1_RECT_F dst, D2D1_RECT_F src, bool fx, bool fy, float op, int fades = 0) {
    if (dst.right - dst.left < 1.f || dst.bottom - dst.top < 1.f) return;
    ID2D1DeviceContext* dc = dcWrap.d->dc.Get();
    D2D1_MATRIX_3X2_F old; dc->GetTransform(&old);
    ComPtr<ID2D1BitmapBrush> maskBr; ComPtr<ID2D1Layer> layer;
    ID2D1Bitmap* mask = fades ? FrostMask(dc, fades) : nullptr;
    if (mask && SUCCEEDED(dc->CreateBitmapBrush(mask, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR), &maskBr)) &&
        SUCCEEDED(dc->CreateLayer(&layer))) {
        maskBr->SetTransform(D2D1::Matrix3x2F::Scale((dst.right - dst.left) / 64.f, (dst.bottom - dst.top) / 64.f) * D2D1::Matrix3x2F::Translation(dst.left, dst.top));
        dc->PushLayer(D2D1::LayerParameters(dst, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), 1.f, maskBr.Get()), layer.Get());
    } else layer.Reset();
    if (fx || fy) {
        const D2D1_POINT_2F c = D2D1::Point2F((dst.left + dst.right) * .5f, (dst.top + dst.bottom) * .5f);
        dc->SetTransform(D2D1::Matrix3x2F::Scale(fx ? -1.f : 1.f, fy ? -1.f : 1.f, c) * old);
    }
    DrawPixelsPart(dcWrap, &g_frostFrame, g_frostFrame.p.data(), g_frostFrame.w, g_frostFrame.h, dst, src, op);
    if (fx || fy) dc->SetTransform(old);
    if (layer) dc->PopLayer();
}
inline void DrawFrostFrame(Dc dcWrap, const D2D1_RECT_F& q, float band, float fz, bool tl, bool tr, bool bl, bool br, uint32_t seed, bool bottomSide = true, bool vertSides = true) {
    band *= SnowAmountK();
    if (!g_frostFrameTried) {
        g_frostFrameTried = true;
        Image32 im = LoadImageRes(L"FROSTFRAME", 1920, 1080);
        if (im.bmp) { g_frostFrame = ToPixels(im); DeleteObject(im.bmp); }
    }
    if (g_frostFrame.p.empty() || fz <= 0.01f) return;
    auto rnd = [&seed]() -> float { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return static_cast<float>(seed & 0xFFFFu) / 65535.f; };
    const float iw = static_cast<float>(g_frostFrame.w), ih = static_cast<float>(g_frostFrame.h);
    const float cs = ih * 0.36f;                                       // the picture's own frost band
    const float w = q.right - q.left, h = q.bottom - q.top;
    const float d = std::min(band * (0.55f + 0.45f * fz), std::min(w, h) * 0.5f);
    const float op = 0.38f * fz;
    // a corner: picture corner k (0 TL, 1 TR, 2 BL, 3 BR) put at target corner t, mirrored to face the right way
    auto corner = [&](int t, D2D1_RECT_F dst) {
        const int k = static_cast<int>(rnd() * 3.999f);
        const D2D1_RECT_F src = D2D1::RectF((k & 1) ? iw - cs : 0, (k & 2) ? ih - cs : 0, (k & 1) ? iw : cs, (k & 2) ? ih : cs);
        const int fades = ((t & 1) ? 1 : 2) | ((t & 2) ? 4 : 8);   // toward the side and the other corner
        FrostPiece(dcWrap, dst, src, ((k ^ t) & 1) != 0, ((k ^ t) & 2) != 0, op, fades);
    };
    if (tl) corner(0, D2D1::RectF(q.left, q.top, q.left + d, q.top + d));
    if (tr) corner(1, D2D1::RectF(q.right - d, q.top, q.right, q.top + d));
    if (bl) corner(2, D2D1::RectF(q.left, q.bottom - d, q.left + d, q.bottom));
    if (br) corner(3, D2D1::RectF(q.right - d, q.bottom - d, q.right, q.bottom));
    // Each edge is one continuous ribbon from the original frame. Random little patches used to leave square seams,
    // and every patch allocated its own D2D layer. Keep the texture continuous and feather only its joins at corners.
    auto hside = [&](bool bottom, D2D1_RECT_F dst) {
        if (dst.right - dst.left < 1.f) return;
        const bool fromBottom = rnd() < .5f;
        const D2D1_RECT_F src = D2D1::RectF(cs, fromBottom ? ih - cs : 0, iw - cs, fromBottom ? ih : cs);
        FrostPiece(dcWrap, dst, src, rnd() < .5f, fromBottom != bottom, op, 1 | 2);
    };
    auto vside = [&](bool right, D2D1_RECT_F dst) {
        if (dst.bottom - dst.top < 1.f) return;
        const bool fromRight = rnd() < .5f;
        const D2D1_RECT_F src = D2D1::RectF(fromRight ? iw - cs : 0, cs, fromRight ? iw : cs, ih - cs);
        FrostPiece(dcWrap, dst, src, fromRight != right, rnd() < .5f, op, 4 | 8);
    };
    hside(false, D2D1::RectF(q.left + d, q.top, q.right - d, q.top + d));
    if (bottomSide) hside(true, D2D1::RectF(q.left + d, q.bottom - d, q.right - d, q.bottom));
    if (vertSides) {
        vside(false, D2D1::RectF(q.left, q.top + d, q.left + d, q.bottom - d));
        vside(true, D2D1::RectF(q.right - d, q.top + d, q.right, q.bottom - d));
    }
}

inline void DrawWinterFrostLayer(Dc dcWrap, float W, float H, ULONGLONG nowMs) {
    ID2D1DeviceContext* dc = dcWrap.d->dc.Get();
    const COLORREF whiteIce = RGB(246, 252, 255);
    const COLORREF paleIce  = RGB(212, 240, 255);

    // 1. Top title bar frost (cloudy white mist + randomized frost crystals at top-left & top-right)
    const float hdrFreeze = SnowFreezeFor(-100, nowMs);
    const int where = SnowWhere();
    if (hdrFreeze > 0.02f && (where & 1)) {
        const float hdrH = static_cast<float>(g_ui.S(kHeader));
        if (auto* hg = dcWrap.d->Gradient(whiteIce, 0.14f * hdrFreeze, whiteIce, 0.0f,
                                          D2D1::Point2F(0.f, 0.f), D2D1::Point2F(0.f, hdrH))) {
            dc->FillRectangle(D2D1::RectF(0.f, 0.f, W, hdrH), hg);
        }
        DrawFrostFrame(dcWrap, D2D1::RectF(0.f, 0.f, W, hdrH), hdrH * 0.9f, hdrFreeze, true, true, false, false, 0x51A7BEEFu, false, false);
        dc->DrawLine(D2D1::Point2F(0.f, hdrH - 1.f), D2D1::Point2F(W, hdrH - 1.f), dcWrap.d->Brush(whiteIce, 0.20f * hdrFreeze), 1.0f);
    }

    // 2. Organic white crystalline frost INSIDE each dashboard card (respecting the carved Scan circle cutout!)
    const float cardRad = static_cast<float>(g_ui.S(11));
    ComPtr<ID2D1EllipseGeometry> cutEl;
    if (g_frostCutR > 0.f) {
        dcWrap.d->f->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(g_frostCutCx, g_frostCutCy), g_frostCutR, g_frostCutR), &cutEl);
    }
    for (const auto& br : g_boardRects) {
        if (br.first == DbCircle) {   // 4.1.0.8 (owner): the middle circle freezes too, along its rim
            if (!(where & 4)) continue;
            const float fz = SnowFreezeFor(br.first, nowMs);
            const RECT& r = br.second;
            const float rw = static_cast<float>(r.right - r.left), rh = static_cast<float>(r.bottom - r.top);
            if (fz <= 0.02f || rw < g_ui.S(60)) continue;
            const float cxC = (r.left + r.right) * 0.5f, cyC = (r.top + r.bottom) * 0.5f, rad = std::min(rw, rh) * 0.5f;
            ComPtr<ID2D1EllipseGeometry> eg; ComPtr<ID2D1Layer> el;
            if (SUCCEEDED(dcWrap.d->f->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cxC, cyC), rad, rad), &eg)) && SUCCEEDED(dc->CreateLayer(&el))) {
                const D2D1_RECT_F sq = D2D1::RectF(cxC - rad, cyC - rad, cxC + rad, cyC + rad);
                dc->PushLayer(D2D1::LayerParameters(sq, eg.Get()), el.Get());
                DrawFrostFrame(dcWrap, sq, rad * 0.95f, fz, true, true, true, true, 0xC1C1E5u);
                dc->DrawGeometry(eg.Get(), dcWrap.d->Brush(whiteIce, 0.26f * fz), 1.25f);
                dc->PopLayer();
            }
            continue;
        }
        const float fz = SnowFreezeFor(br.first, nowMs);
        if (fz <= 0.02f || !(where & 2)) continue;
        const RECT& r = br.second;
        const float rw = static_cast<float>(r.right - r.left), rh = static_cast<float>(r.bottom - r.top);
        if (rw < g_ui.S(60) || rh < g_ui.S(40)) continue;
        const D2D1_RECT_F q = D2DRect(r);

        // Determine if this is one of the 4 carved cockpit cards touching the central Scan circle
        const bool isCarved = cutEl && (br.first == DbAnubis || br.first == 99 || br.first == DbTelemetry || br.first == DbHealth);
        ComPtr<ID2D1RoundedRectangleGeometry> rrg;
        ComPtr<ID2D1PathGeometry> carvedPath;
        ID2D1Geometry* clipGeom = nullptr;
        if (SUCCEEDED(dcWrap.d->f->CreateRoundedRectangleGeometry(D2D1::RoundedRect(q, cardRad, cardRad), &rrg))) {
            if (isCarved && SUCCEEDED(dcWrap.d->f->CreatePathGeometry(&carvedPath))) {
                ComPtr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(carvedPath->Open(&sink)) &&
                    SUCCEEDED(rrg->CombineWithGeometry(cutEl.Get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr, sink.Get())) &&
                    SUCCEEDED(sink->Close())) {
                    clipGeom = carvedPath.Get();
                }
            }
            if (!clipGeom) clipGeom = rrg.Get();
        }
        ComPtr<ID2D1Layer> clipL;
        if (clipGeom && SUCCEEDED(dc->CreateLayer(&clipL))) {
            dc->PushLayer(D2D1::LayerParameters(q, clipGeom), clipL.Get());
            // Cloudy white frosted-glass mist ("تشبيح أبيض") creeping from outer edges & corners
            if (auto* cg = dcWrap.d->Gradient(whiteIce, 0.05f * fz, whiteIce, 0.0f,
                                              D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.left, q.top + rh * 0.45f))) {
                dc->FillRectangle(q, cg);
            }
            // Only freeze the OUTER corners of each card (never the carved inner corner near Scan!)
            const bool doTL = !(isCarved && br.first == DbHealth);
            const bool doTR = !(isCarved && br.first == DbTelemetry);
            const bool doBL = !(isCarved && br.first == 99);
            const bool doBR = !(isCarved && br.first == DbAnubis);
            const float arm = std::min(rw, rh) * (0.26f + 0.12f * fz) * fz;
            auto frostCorner = [&](float ox, float oy, float baseAng) {
                dcWrap.d->Halo(ox, oy, arm * 1.1f, whiteIce, 0.14f * fz);
                dcWrap.d->Halo(ox + std::cos(baseAng + 0.5f) * arm * 0.35f, oy + std::sin(baseAng + 0.5f) * arm * 0.35f, arm * 0.7f, paleIce, 0.08f * fz);
            };
            const uint32_t baseSeed = static_cast<uint32_t>(br.first * 7919 + rw * 31 + rh * 17 + 1337);   // the same net while the card only moves
            (void)frostCorner;
            DrawFrostFrame(dcWrap, q, std::min(std::min(rw, rh) * 0.40f, static_cast<float>(g_ui.S(130))), fz, doTL, doTR, doBL, doBR, baseSeed | 1u);
            // Crisp icy-white rim matching the EXACT carved card geometry (never crosses the Scan circle!)
            dc->DrawGeometry(clipGeom, dcWrap.d->Brush(whiteIce, 0.30f * fz), 1.25f);
            dc->PopLayer();
        }
    }

    // 4.1.0.5 (owner): no snow falls and none piles up at the bottom any more: only the cards freeze.
}

// 4.1.0.6 (owner: "the interface stutters"): the frost does not move, but it was drawn again 60 times a second (hundreds of
// soft gradients, each a new brush). It is drawn once into a picture and that picture is shown; it is drawn again only
// when the window size, a card's place or how frozen something is (in 1/24 steps) changes.
inline ComPtr<ID2D1Bitmap1> g_frostPic;
inline ID2D1DeviceContext* g_frostPicDc = nullptr;
inline std::wstring g_frostPicKey;
void DrawWinterFrostOverlay(Dc dcWrap, const RECT& winRect) {
    // 4.1.0.7: a section screen (Windows Studio...) opens over the Dashboard page: the Dashboard's card places are not on screen then
    if (g_selftest || !dcWrap.d2d() || g_page != PDashboard || g_sectionScreen >= 0 || g_cmdPal.active || !Cfg().Bool(L"dashboard.snow", true) || !SnowSeason()) { g_snowSince = 0; return; }
    if (g_anim.level == MotionOff) return;
    if (kTestBuild && GetEnvironmentVariableW(L"ANKH_NOFROST", nullptr, 0)) return;   // test build: measure without the frost
    const ULONGLONG nowMs = GetTickCount64();
    if (g_snowSince == 0) g_snowSince = nowMs;
    const int W = winRect.right - winRect.left, H = winRect.bottom - winRect.top;
    if (W <= 20 || H <= 20) return;
    ID2D1DeviceContext* dc = dcWrap.d->dc.Get();
    // what the picture depends on
    bool ramping = false;
    // 4.1.0.8 (owner: "frames", "lines going into each other"): the picture is laid out once, fully frozen, at its final
    // size; it only fades in, smoothly on every frame, so nothing is re-laid or jumps while it grows.
    auto step = [&](int id) { const float f = SnowFreezeFor(id, nowMs); if (f > 0.f && f < 1.f) ramping = true; return f > 0.f ? 1 : 0; };
    std::wstring key = std::to_wstring(SnowWhere()) + L"/" + std::to_wstring(Cfg().Int(L"dashboard.snowAmount", 1, 0, 2)) + L"|" + std::to_wstring(W) + L"x" + std::to_wstring(H) + L"|" + std::to_wstring(step(-100)) + L"|" + std::to_wstring(static_cast<int>(g_frostCutR));
    for (const auto& br : g_boardRects) key += L"|" + std::to_wstring(br.first) + L":" + std::to_wstring(br.second.left) + L"," + std::to_wstring(br.second.top) + L"," + std::to_wstring(br.second.right) + L"," + std::to_wstring(br.second.bottom) + L"=" + std::to_wstring(step(br.first));
    if (!g_frostPic || g_frostPicDc != dc || g_frostPicKey != key) {
        D2D1_SIZE_U sz = g_frostPic ? g_frostPic->GetPixelSize() : D2D1::SizeU(0, 0);
        if (!g_frostPic || g_frostPicDc != dc || sz.width != static_cast<UINT>(W) || sz.height != static_cast<UINT>(H)) {
            g_frostPic.Reset();
            const D2D1_BITMAP_PROPERTIES1 p = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
            if (FAILED(dc->CreateBitmap(D2D1::SizeU(W, H), nullptr, 0, &p, &g_frostPic))) { g_frostPic.Reset(); DrawWinterFrostLayer(dcWrap, static_cast<float>(W), static_cast<float>(H), nowMs); return; }
        }
        ComPtr<ID2D1Image> old; dc->GetTarget(&old);
        D2D1_MATRIX_3X2_F tf; dc->GetTransform(&tf);
        dc->SetTarget(g_frostPic.Get()); dc->SetTransform(D2D1::Matrix3x2F::Identity());
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        g_frostRenderFull = true;
        DrawWinterFrostLayer(dcWrap, static_cast<float>(W), static_cast<float>(H), nowMs);
        g_frostRenderFull = false;
        dc->SetTarget(old.Get()); dc->SetTransform(tf);
        g_frostPicDc = dc; g_frostPicKey = key;
    }
    // 4.1.0.8 (owner): moving the mouse over a card warms it (its frost fades while the mouse moves there) and it freezes
    // again when the mouse rests; each part fades in by how frozen it is.
    static std::unordered_map<int, float> s_warm;
    static POINT s_lastMouse{-1, -1};
    static ULONGLONG s_lastAt = 0;
    const float dt = s_lastAt ? std::min(0.1f, static_cast<float>(nowMs - s_lastAt) / 1000.f) : 0.f;
    s_lastAt = nowMs;
    const POINT mouse = g_ui.mouse;
    const bool moving = (mouse.x != s_lastMouse.x || mouse.y != s_lastMouse.y) && s_lastMouse.x >= 0;
    s_lastMouse = mouse;
    auto warmOf = [&](int id, const RECT& r) {
        float& w = s_warm[id];
        const bool here = PtInRect(&r, mouse) != 0;
        if (moving && here) w = std::min(0.6f, w + dt * 0.22f);   // melts slowly, never all of it
        else w = std::max(0.f, w - dt * 0.06f);   // and freezes back slowly when the mouse rests
        if (w > 0.f) ramping = true;
        return w;
    };
    {
        auto show = [&](const D2D1_RECT_F& r, float f, float warm) {
            if (f <= 0.f) return;
            const float e = f * f * (3.f - 2.f * f) * (1.f - warm);
            if (e > 0.003f) dc->DrawBitmap(g_frostPic.Get(), r, e, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, r);
        };
        const RECT hdr{0, 0, W, g_ui.S(kHeader)};
        show(D2D1::RectF(0.f, 0.f, static_cast<float>(W), static_cast<float>(hdr.bottom)), SnowFreezeFor(-100, nowMs), warmOf(-100, hdr));
        for (const auto& br : g_boardRects) {
            const RECT& r = br.second;
            float fz = SnowFreezeFor(br.first, nowMs);
            if (br.first == DbCircle) fz = ankh_snow::ScanCircleFrostFactor(fz, g_healthWorker.IsScanning() || g_scanAnimating);
            show(D2D1::RectF(static_cast<float>(r.left) - 2.f, static_cast<float>(r.top) - 2.f, static_cast<float>(r.right) + 2.f, static_cast<float>(r.bottom) + 2.f),
                 fz, warmOf(br.first, r));
        }
    }
    // S9: Adaptive Snow Performance (battery saver & frame-time budget)
    {
        SYSTEM_POWER_STATUS sps{};
        const bool batterySaver = GetSystemPowerStatus(&sps) && (sps.SystemStatusFlag == 1);
        g_snowBudget.Update(dt * 1000.f, batterySaver, g_anim.level == MotionReduced);
    }
    // 4.1.0.8 (owner): snow settles on each icon one white spot after another, until the icon is covered; the mouse over
    // an icon shakes its snow off (the spots fall and fade), and it starts settling again.
    const float globalFreeze = SnowFreezeFor(-100, nowMs);
    bool slowSnow = false;
    const int scrollNow = g_scroll[ScrollSlot()];
    static int s_lastScroll = 0;
    const bool pageMoving = scrollNow != s_lastScroll;
    s_lastScroll = scrollNow;
    if (globalFreeze > 0.05f) {
        struct IconSnow { ULONGLONG since = 0, knock = 0; };
        static std::unordered_map<uint64_t, IconSnow> s_icons;
        const int kSpots = std::max(1, static_cast<int>(std::lround(36.f * SnowAmountK())));
        constexpr float kCoverSec = 150.f;   // richer snow coat settling faster on buttons
        const COLORREF snow = RGB(246, 251, 255), shade = RGB(205, 226, 238);
        std::vector<SnowIconCap> allCaps = g_snowIconCaps;
        for (const auto& hc : g_snowHeaderCaps) { allCaps.push_back(hc); allCaps.back().page = false; }
        for (const auto& ic : allCaps) {
            if (ic.r < 6.f) continue;
            const int keyY = static_cast<int>(std::lround(ic.cy + (ic.page ? scrollNow : 0)));
            const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(static_cast<int>(std::lround(ic.cx)) / 4)) << 32) | static_cast<uint32_t>(keyY / 4);
            IconSnow& st = s_icons[key];
            if (!st.since) st.since = nowMs;
            const float dx = mouse.x - ic.cx, dy = mouse.y - ic.cy;
            const float ox = std::max(0.f, std::fabs(dx) - ic.hw);
            const bool over = ox * ox + dy * dy <= ic.r * ic.r;
            const int look = static_cast<int>((key * 2654435761ull >> 7) % 3);   // owner: not every button the same snow
            float fall = -1.f;   // 0..1 while the old snow falls
            if (st.knock) {
                fall = static_cast<float>(nowMs - st.knock) / 650.f;
                if (fall >= 1.f) { st.knock = 0; st.since = nowMs; fall = -1.f; }
            }
            const float grownSec = static_cast<float>((st.knock ? st.knock : nowMs) - st.since) / 1000.f;
            const float growth = grownSec / kCoverSec * kSpots * globalFreeze;
            const int shown = std::min(kSpots, static_cast<int>(growth));
            // owner: smoother snow. The next spot does not pop in: it grows and fades in over the first part of its interval.
            const float newFade = shown < kSpots ? std::min(1.f, (growth - std::floor(growth)) * 6.f) : 1.f;
            const bool fadingNew = shown < kSpots && newFade < 1.f && fall < 0.f;
            if (over && !st.knock && shown > 0 && !pageMoving) {
                st.knock = nowMs;
                fall = 0.f;
                g_snowSim.SpawnKnockOff(ic.cx, ic.cy, ic.r, ic.hw, static_cast<uint32_t>(key * 2654435761ull + nowMs), g_snowBudget);
            }
            if (shown <= 0 && !(shown < kSpots && growth > 0.f)) continue;
            if (fall >= 0.f || fadingNew) ramping = true; else slowSnow = true;   // settling is slow: a frame now and then is enough, except while a spot fades in
            const int drawn = fall >= 0.f ? shown : std::min(kSpots, shown + 1);
            uint32_t sd = static_cast<uint32_t>(key * 2654435761ull + 977u);
            auto rnd = [&sd]() -> float { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return static_cast<float>(sd & 0xFFFFu) / 65535.f; };
            for (int i = 0; i < drawn; ++i) {
                const float born = (i == shown && fall < 0.f) ? newFade * newFade * (3.f - 2.f * newFade) : 1.f;   // eased
                // owner: the snow must not hide the picture or the words, so it settles along the top edge only
                const float spread = 0.45f + 0.55f * std::min(1.f, static_cast<float>(i) / (kSpots * 0.6f));
                const float rr = ic.r * (0.08f + 0.09f * rnd()) * (0.55f + 0.45f * born);
                const float u = rnd() - .5f, v = rnd();
                float x, y;
                if (ic.hw > 0.f) { x = ic.cx + u * 2.f * (ic.hw + ic.r * .5f) * spread; y = ic.cy - ic.r + rr * (0.7f + v); }
                else {
                    const float ang = -1.5708f + u * 2.7f * spread, dist = ic.r - rr * (0.8f + v);
                    x = ic.cx + std::cos(ang) * dist; y = ic.cy + std::sin(ang) * dist;
                }
                float a = 0.72f * born;
                if (fall >= 0.f) { y += fall * fall * ic.r * (2.2f + rnd()); x += (rnd() - .5f) * fall * ic.r; a *= 1.f - fall; }
                else rnd(), rnd();
                if (look == 1) { DrawSnowflakeCrystal(dc, dcWrap.d, x, y, rr * 1.7f, v * 3.14f, a); continue; }   // small crystals
                const float wide = look == 2 ? 1.5f : 1.f, tall = look == 2 ? 0.6f : 0.82f;   // flat drifts, or round flakes
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y + rr * 0.18f), rr * wide, rr * tall), dcWrap.d->Brush(shade, a * 0.55f));
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), rr * wide, rr * tall), dcWrap.d->Brush(snow, a));
            }
        }
    }
    if (globalFreeze > 0.05f || g_snowSim.HasActiveParticles()) {
        const bool cardSnowOn = (SnowWhere() & 2) != 0;
        const int maxCardSpots = cardSnowOn ? std::max(1, static_cast<int>(std::lround(32.f * SnowAmountK()))) : 0;
        std::vector<ankh_snow::SnowRect> obstacles;
        obstacles.reserve(g_boardRects.size());
        for (const auto& br : g_boardRects) {
            if (br.first == DbCircle) continue;
            const ankh_snow::SnowRect ob{br.first, static_cast<float>(br.second.left), static_cast<float>(br.second.top),
                                         static_cast<float>(br.second.right), static_cast<float>(br.second.bottom)};
            obstacles.push_back(ob);
            if (cardSnowOn && globalFreeze > 0.05f && SnowFreezeFor(br.first, nowMs) > 0.5f && g_snowSim.SettleCard(br.first, maxCardSpots, nowMs))
                slowSnow = true;
            // A2: mouse passing over a card's top edge knocks its snow down to the card below or reservoir
            if (cardSnowOn && !pageMoving && moving &&
                mouse.x >= br.second.left && mouse.x <= br.second.right &&
                std::abs(mouse.y - br.second.top) <= g_ui.S(14)) {
                if (g_snowSim.KnockCardSnow(ob, nowMs, static_cast<uint32_t>(br.first * 7919 + nowMs), g_snowBudget)) {
                    ramping = true;
                }
            }
        }
        // A3: smooth clamped timestep so waking from idle never stutters or jumps
        const float simDt = (dt <= 0.f || dt > 0.05f) ? 0.016f : dt;
        if (g_snowSim.Step(simDt, static_cast<float>(W), static_cast<float>(H), obstacles, maxCardSpots, nowMs)) {
            ramping = true;
        }

        const COLORREF snowCol = RGB(246, 251, 255), shadeCol = RGB(205, 226, 238);
        // A2: draw settled snow spots along card top edges using the exact same spot/crystal style as buttons
        if (cardSnowOn && globalFreeze > 0.05f) {
            for (const auto& ob : obstacles) {
                const int spots = g_snowSim.CardSpots(ob.id);
                if (spots <= 0) continue;
                const float cw = ob.right - ob.left;
                if (cw < 40.f) continue;
                const int look = std::abs(ob.id) % 3;
                uint32_t sd = static_cast<uint32_t>(ob.id * 2654435761u + 313u);
                auto rnd = [&sd]() -> float { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return static_cast<float>(sd & 0xFFFFu) / 65535.f; };
                for (int i = 0; i < spots; ++i) {
                    const float sx = ob.left + 14.f + rnd() * std::max(10.f, cw - 28.f);
                    const float sy = ob.top + 1.5f + rnd() * 3.0f;
                    const float rr = 1.6f + rnd() * 1.4f;
                    const float a = 0.72f * std::min(1.f, globalFreeze);
                    if (look == 1) { DrawSnowflakeCrystal(dc, dcWrap.d, sx, sy, rr * 1.55f, rnd() * 3.14f, a); continue; }
                    const float wide = look == 2 ? 1.5f : 1.f, tall = look == 2 ? 0.6f : 0.82f;
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(sx, sy + rr * 0.18f), rr * wide, rr * tall), dcWrap.d->Brush(shadeCol, a * 0.55f));
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(sx, sy), rr * wide, rr * tall), dcWrap.d->Brush(snowCol, a));
                }
            }
        }

        for (const auto& pt : g_snowSim.Particles()) {
            if (!pt.active) continue;
            if (pt.look == 1) { DrawSnowflakeCrystal(dc, dcWrap.d, pt.x, pt.y, pt.r * 1.55f, pt.x * 0.08f, pt.alpha); continue; }
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pt.x, pt.y + pt.r * 0.18f), pt.r, pt.r * 0.85f), dcWrap.d->Brush(shadeCol, pt.alpha * 0.5f));
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pt.x, pt.y), pt.r, pt.r * 0.85f), dcWrap.d->Brush(snowCol, pt.alpha));
        }

        // A1: smooth connected top edge for the bottom reservoir (quadratic Bezier path, no blocky rectangles)
        if (g_snowSim.Reservoir().MaxCurrentHeight() > 0.35f) {
            const auto& bins = g_snowSim.Reservoir().Bins();
            const size_t nBins = bins.size();
            const float binW = static_cast<float>(W) / static_cast<float>(nBins);
            const float fAlpha = std::max(0.25f, globalFreeze);
            auto* resBr = dcWrap.d->Brush(snowCol, 0.42f * fAlpha);
            auto* resTop = dcWrap.d->Brush(shadeCol, 0.25f * fAlpha);

            ComPtr<ID2D1PathGeometry> fillPath, topPath;
            ComPtr<ID2D1GeometrySink> fillSink, topSink;
            if (SUCCEEDED(dcWrap.d->f->CreatePathGeometry(&fillPath)) && SUCCEEDED(fillPath->Open(&fillSink)) &&
                SUCCEEDED(dcWrap.d->f->CreatePathGeometry(&topPath)) && SUCCEEDED(topPath->Open(&topSink))) {
                auto ptAt = [&](size_t idx) {
                    const float x = (static_cast<float>(idx) + 0.5f) * binW;
                    const float y = static_cast<float>(H) - bins[idx];
                    return D2D1::Point2F(x, y);
                };
                const D2D1_POINT_2F p0 = D2D1::Point2F(0.f, static_cast<float>(H) - bins[0]);
                fillSink->BeginFigure(D2D1::Point2F(0.f, static_cast<float>(H)), D2D1_FIGURE_BEGIN_FILLED);
                fillSink->AddLine(p0);
                topSink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
                for (size_t b = 0; b + 1 < nBins; ++b) {
                    const D2D1_POINT_2F cur = ptAt(b);
                    const D2D1_POINT_2F nxt = ptAt(b + 1);
                    const D2D1_POINT_2F mid = D2D1::Point2F((cur.x + nxt.x) * 0.5f, (cur.y + nxt.y) * 0.5f);
                    fillSink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(cur, mid));
                    topSink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(cur, mid));
                }
                const D2D1_POINT_2F pEnd = D2D1::Point2F(static_cast<float>(W), static_cast<float>(H) - bins[nBins - 1]);
                fillSink->AddLine(pEnd);
                fillSink->AddLine(D2D1::Point2F(static_cast<float>(W), static_cast<float>(H)));
                fillSink->EndFigure(D2D1_FIGURE_END_CLOSED);
                topSink->AddLine(pEnd);
                topSink->EndFigure(D2D1_FIGURE_END_OPEN);
                if (SUCCEEDED(fillSink->Close()) && SUCCEEDED(topSink->Close())) {
                    dc->FillGeometry(fillPath.Get(), resBr);
                    dc->DrawGeometry(topPath.Get(), resTop, 1.25f);
                }
            }
        }
    }
    if (GetForegroundWindow() != g_wnd) { ramping = false; slowSnow = false; }   // behind another window: it waits, no frames
    if (ramping) BoardSpinIn(16, true);   // 4.2.5: snow moves at 60, also while the mouse rests; only while something is freezing, warming or falling: a smooth fade
    else if (slowSnow) BoardSpinIn(10000);   // the full coat adds one of 24 dots about every 10 s; don't repaint unchanged snow twice a second
}

void DrawDecemberSnow(Ctx&) {}   // moved to DrawWinterFrostOverlay() in PaintScene so frost & snowflakes draw over the header & center circle!

void PageDashboardBoard(Ctx& c, const Cache& s) {
    g_boardRects.clear();
    g_snowIconCaps.clear();
    g_frostCutCx = 0.f; g_frostCutCy = 0.f; g_frostCutR = 0.f;
    DrawBoardBar(c);
    const std::vector<DashItem> items = BoardItems();
    if (items.empty()) { StatePanel(c, L"\xE710", L"The dashboard is empty", L"Press Edit dashboard, then Add widget."); return; }
    const int gap = c.S(12);
    const bool narrow = c.w < c.S(820);

    // 4.0 Engineered Cockpit Layout: Big Central Scan & Tools Hub surrounded by 4 carved corner cards + 2 sleek bottom cards.
    const bool hasCockpit = !narrow && !g_boardEdit && Cfg().Bool(L"dashboard.circular", true) &&
        DashBoardFind(items, DbAnubis) >= 0 &&
        DashBoardFind(items, DbTelemetry) >= 0 && DashBoardFind(items, DbHealth) >= 0;

    if (!hasCockpit) g_boardResting = false;   // the centre circle is not drawn: nothing to hold still
    if (hasCockpit) {
        const int topY = c.y;
        // owner: the dashboard must not scroll. The page height is what is drawn + gap + 20, so leave exactly that much of the window free.
        const int availH = std::max<int>(c.S(340), (c.clip.bottom - (c.y + g_scroll[ScrollSlot()]) - gap - c.S(12)));
        const int botH = std::clamp(availH * 22 / 100, c.S(96), c.S(136));
        const int cockpitH = availH - botH - gap;
        const int midX = c.x + c.w / 2;
        const int midY = topY + cockpitH / 2;
        const int hubR = std::clamp(cockpitH * 36 / 100, c.S(112), c.S(164));
        const float fcx = static_cast<float>(midX), fcy = static_cast<float>(midY);
        const float cutR = static_cast<float>(hubR + gap);
        g_frostCutCx = fcx; g_frostCutCy = fcy; g_frostCutR = cutR;
        const int cornerIndent = static_cast<int>(cutR * 0.88f);
        const int halfGap = gap / 2;
        const int rad = c.S(22);

        // 1. Top-Left Carved Card: Anubis AI Chat
        const RECT tl{c.x, topY, midX - halfGap, midY - halfGap};
        g_boardRects.push_back({DbAnubis, tl});
        if (c.Visible(tl)) {
            BoardCarvedCard(c, tl, rad, col::panel, col::border, fcx, fcy, cutR);
            BoardAnubisChatCockpit(c, tl, cornerIndent, fcx, fcy, cutR);
        }

        // 2. Top-Right Carved Card: Anubis Watch + Google Ping
        const RECT tr{midX + halfGap, topY, c.x + c.w, midY - halfGap};
        g_boardRects.push_back({99, tr});
        if (c.Visible(tr)) {
            BoardCarvedCard(c, tr, rad, col::panel, col::border, fcx, fcy, cutR);
            BoardAnubisWatch(c, tr, cornerIndent, false, fcx, fcy, cutR);
        }

        // 3. Bottom-Left Carved Card: Live Telemetry
        const RECT bl{c.x, midY + halfGap, midX - halfGap, topY + cockpitH};
        g_boardRects.push_back({DbTelemetry, bl});
        if (c.Visible(bl)) {
            BoardCarvedCard(c, bl, rad, col::panel, col::border, fcx, fcy, cutR);
            BoardTelemetry(c, bl, cornerIndent, fcx, fcy, cutR);
        }

        // 4. Bottom-Right Carved Card: Magic Mods (31+ circles flowing around the carved corner)
        const RECT br{midX + halfGap, midY + halfGap, c.x + c.w, topY + cockpitH};
        g_boardRects.push_back({DbHealth, br});
        if (c.Visible(br)) {
            BoardCarvedCard(c, br, rad, col::panel, col::borderHi, fcx, fcy, cutR);
            BoardWindhawkMods(c, br, s, fcx, fcy, cutR);
        }

        // 5. Centerpiece: Big Translucent Scan & Quick Tools Hub
        const RECT hub{midX - hubR, midY - hubR, midX + hubR, midY + hubR};
        g_boardRects.push_back({DbCircle, hub});
        if (c.Visible(hub)) {
            if (c.dc.d2d()) {
                const D2D1_ELLIPSE hubEl = D2D1::Ellipse(D2D1::Point2F(fcx, fcy), static_cast<float>(hubR), static_cast<float>(hubR));
                const float hubAlpha = ActiveTheme().isUltraGlass ? 0.24f : 0.34f;
                c.dc.d->dc->FillEllipse(hubEl, c.dc.d->Brush(col::panel, hubAlpha));
                c.dc.d->dc->DrawEllipse(hubEl, c.dc.d->Brush(col::borderHi, 0.55f), 1.2f);
            } else {
                Round(c.dc, hub, hubR * 2, col::panel, col::borderHi);
            }
            BoardCircle(c, hub, s, false);
            if (c.dc.d2d()) {   // the big circle's own rim catches the mouse light
                const POINT cur = c.dc.d->cursorLocal;
                const bool near_ = cur.x >= 0 && std::hypot(cur.x - fcx, cur.y - fcy) <= hubR + kGlowReach;
                float mx = fcx, my = fcy;
                const float lit = CardHoverGlow(hub, cur, near_, mx, my);
                if (lit > .01f) {
                    const float rad = std::atan2(my - fcy, mx - fcx), a = rad * 57.29578f;
                    const COLORREF white = Mix(col::accent, RGB(255, 255, 255), 0.65);
                    SoftRimLight(c, fcx, fcy, static_cast<float>(hubR - 1), a, lit);
                    c.dc.d->Halo(fcx + std::cos(rad) * hubR * .78f, fcy + std::sin(rad) * hubR * .78f, hubR * .45f, white, .20f * lit);
                }
            }
        }

        // 6. Bottom Strip: Quick Workspace (left) + Devices & Magic Engine (right)
        const int botY = topY + cockpitH + gap;
        const RECT bLeft{c.x, botY, midX - halfGap, botY + botH};
        const RECT bRight{midX + halfGap, botY, c.x + c.w, botY + botH};
        g_boardRects.push_back({DbQuick, bLeft});
        if (c.Visible(bLeft)) {
            Round(c.dc, bLeft, rad, col::panel, col::border);
            BoardQuickCard(c, bLeft);
        }
        g_boardRects.push_back({DbDevices, bRight});
        if (c.Visible(bRight)) {
            Round(c.dc, bRight, rad, col::panel, col::border);
            BoardDevicesAndEngine(c, bRight, s);
        }
        c.y = botY + botH + gap;
        {   // R2 (Modern): Top consumers & hung apps card
            const RECT tc{c.x, c.y, c.x + c.w, c.y + c.S(92)};
            if (c.Visible(tc)) {
                ak_ui::DrawTopConsumersCard(c, tc, arabicUi, g_usage.ramTotal, g_usage.diskFree, g_usage.diskTotal,
                                            [] { NavGo(PApps); }, [] { NavGo(PStorage); });
            }
            c.y += c.S(92) + gap;
        }
        DrawDecemberSnow(c);
        return;
    }

    const std::vector<DashCell> cells = DashBoardPack(items, narrow);
    const int unit = std::max(c.S(120), (c.w - 2 * gap) / 3);
    const int count = static_cast<int>(items.size());
    // 4.0: Fit all 3 visible rows cleanly into the window at its natural size without awkward clipping.
    float fit = 1.f;
    {
        int natSum = 0, rows = 0;
        for (size_t at = 0; at < cells.size() && rows < 3;) {
            size_t end = at; while (end < cells.size() && cells[end].row == cells[at].row) ++end;
            if (items[cells[at].item].id == DbMonitors) { at = end; continue; }
            int rowH = 0;
            for (size_t k = at; k < end; ++k) { const int span = cells[k].span; rowH = std::max(rowH, BoardCardHeight(c, items[cells[k].item].id, span == 3 ? c.w : span * unit + (span - 1) * gap)); }
            natSum += rowH;
            ++rows; at = end;
        }
        if (rows >= 2 && natSum > 0) {
            const int avail = c.clip.bottom - (c.y + g_scroll[ScrollSlot()]) - c.S(8) - (rows - 1) * gap;
            if (avail > 0 && avail < natSum) fit = std::clamp(static_cast<float>(avail) / static_cast<float>(natSum), 0.76f, 1.f);
        }
    }
    int boardRow = 0;
    for (size_t at = 0; at < cells.size();) {
        size_t end = at; while (end < cells.size() && cells[end].row == cells[at].row) ++end;
        if (items[cells[at].item].id == DbMonitors) {   // lays itself out and moves c.y on
            const int top = c.y;
            if (g_dashCustomizeOpen) DrawDashCustomizer(c, s);
            DrawCustomDashboardMonitors(c, s);
            if (c.y - top < c.S(60)) c.y = top + c.S(96);
            const RECT r{c.x, top, c.x + c.w, c.y - c.S(4)};
            if (g_boardEdit && !g_dashCustomizeOpen) { g_boardRects.push_back({DbMonitors, r}); BoardEditOverlay(c, r, DbMonitors, cells[at].item, count, 3); }
            else g_boardRects.push_back({DbMonitors, r});
            c.y += gap;
            at = end; continue;
        }
        int h = 0;
        std::vector<int> widths;
        for (size_t k = at; k < end; ++k) {
            const int span = cells[k].span;
            const int w = span == 3 ? c.w : span * unit + (span - 1) * gap;
            widths.push_back(w);
            h = std::max(h, BoardCardHeight(c, items[cells[k].item].id, w));
        }
        if (boardRow++ < 3) h = static_cast<int>(h * fit);
        for (size_t k = at; k < end; ++k) {
            const int id = items[cells[k].item].id;
            const int x = c.x + cells[k].col * (unit + gap);
            const RECT r{x, c.y, cells[k].col + cells[k].span >= 3 ? c.x + c.w : x + widths[k - at], c.y + h};
            g_boardRects.push_back({id, r});
            if (!c.Visible(r)) continue;
            Round(c.dc, r, c.S(22), col::panel, id == DbCircle || id == DbHealth ? col::borderHi : col::border);
            switch (id) {
            case DbTelemetry: BoardTelemetry(c, r); break;
            case DbHealth: BoardWindhawkMods(c, r, s); break;
            case DbDevices: BoardDevicesAndEngine(c, r, s); break;
            case DbStudio: BoardStudio(c, r, s); break;
            case DbQuick: BoardQuickCard(c, r); break;
            case DbCircle: BoardCircle(c, r, s); break;
            case DbAnubis: BoardAnubis(c, r); break;
            case DbDetective: BoardDetective(c, r); break;
            case DbProfile: BoardProfiles(c, r); break;
            }
            if (g_boardEdit) BoardEditOverlay(c, r, id, cells[k].item, count, items[cells[k].item].span);
        }
        c.y += h + gap;
        at = end;
    }
    if (g_boardDrag >= 0) {   // the name follows the pointer while a card is dragged
        const std::wstring label = std::wstring(L"Move: ") + kBoardNames[g_boardDrag];
        const int w = TextWidth(c.dc, label, c.u.f.small) + c.S(24);
        const RECT tag{c.u.mouse.x + c.S(14), c.u.mouse.y + c.S(10), c.u.mouse.x + c.S(14) + w, c.u.mouse.y + c.S(38)};
        Round(c.dc, tag, c.S(22), col::overlay, col::accent);
        Text(c.dc, label, tag, c.u.f.small, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}
