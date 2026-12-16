// hub_nav.h - 3.3: the navigation circle. One round button replaces the section bar and the status strip: a ring of live readings around it,
// the sections come out of it on an arc, and a section's pages fan out beyond them. Included from app.cpp. Every figure in the ring is a
// reading of this PC; a missing reading leaves its arc empty.
#pragma once

struct HubMetricView { std::wstring name, value; int pct = -1; COLORREF state = 0; int page = 0; };
constexpr int kHubMetricCount = 10;
const wchar_t* const kHubMetricNames[kHubMetricCount] = {L"Fans", L"CPU load", L"CPU temp", L"GPU load", L"GPU temp", L"Memory", L"System drive", L"Network", L"Battery", L"System Care"};
bool g_hubOpen = false;
int g_hubSection = -1, g_hubFocus = -1, g_hubPageFocus = -1;   // the open section; the item the keyboard is on
constexpr uint64_t kHubAnimId = 0x4855420000000001ull;

// 3.9.0: the circle is chosen per design. The Classic design is the classic one (the menu on the left, no navigation circle) unless the person turns the circle on there;
// every other design uses the circle unless the person chose the classic bars. The other circles (scan, readings) are not affected.
bool HubWanted() { return ActiveTheme().isClassic ? Cfg().Bool(L"nav.hubClassic", false) : Cfg().Bool(L"nav.hub", true); }
bool HubOn() { const bool on = !g_selftest && HubWanted(); g_hubActive = on; return on; }
bool HubVisible() { return HubOn() && (g_page != PDashboard || g_sectionScreen >= 0); }
HubPos HubPosition() { return static_cast<HubPos>(Cfg().Int(L"nav.hubPos", static_cast<int>(HubPos::Top), 0, 3)); }
int HubDiameterDip() { const int s = Cfg().Int(L"nav.hubSize", 1, 0, 2); return Cfg().Int(L"nav.hubDia", s == 0 ? 66 : s == 2 ? 96 : 80, 56, 160); }
int HubDiameter() { return g_ui.S(HubDiameterDip()); }
std::vector<int> HubRingList() { auto l = HubListParse(Cfg().Str(L"nav.hubRing", L"0,2,4,6,7"), kHubMetricCount, 8); if (l.empty()) l = {2}; return l; }
std::vector<int> HubChipList() { return HubListParse(Cfg().Str(L"nav.hubChips", L"0,2"), kHubMetricCount, 4); }       // left of the circle
std::vector<int> HubRightList() { return HubListParse(Cfg().Str(L"nav.hubChipsRight", L""), kHubMetricCount, 4); }  // right of it, before the favourites
// 4.0.3.8 (owner): default nav circle order places Anubis AI (10) right after Apps Manager (6)
std::vector<int> HubSectionOrderAll() {
    const std::wstring saved = Cfg().Str(L"nav.hubOrder", L"");
    return DashOrderParse(saved.empty() ? L"0,1,2,3,4,5,6,10,7,8,9" : saved, static_cast<int>(kNav.size()));
}
std::vector<int> HubHiddenSections() { return HubListParse(Cfg().Str(L"nav.hubHidden", L""), static_cast<int>(kNav.size())); }
// the buttons of the menu, in the person's order, without the ones they took out (never fewer than three)
std::vector<int> HubSectionOrder() {
    const std::vector<int> all = HubSectionOrderAll(), hidden = HubHiddenSections();
    std::vector<int> v;
    for (int s : all) if (std::find(hidden.begin(), hidden.end(), s) == hidden.end()) v.push_back(s);
    return v.size() >= 3 ? v : all;
}
void HubToggleSection(int section) {
    std::vector<int> hidden = HubHiddenSections();
    const auto it = std::find(hidden.begin(), hidden.end(), section);
    if (it != hidden.end()) hidden.erase(it);
    else if (kNav.size() - hidden.size() > 3) hidden.push_back(section);
    Cfg().SetStr(L"nav.hubHidden", HubListText(hidden)); Cfg().Save();
}
std::vector<int> HubPins() { return HubListParse(Cfg().Str(L"nav.hubPins", L""), PageCount, 4); }
// the strip of the window the circle lives in, so it never covers a page
int HubReserve() { return HubDiameter() + g_ui.S(18); }

HubMetricView HubMetric(int id) {
    const Usage& u = g_usage; const Readings& rd = g_read;
    HubMetricView m; m.name = kHubMetricNames[id]; m.value = L"not available"; m.page = PMonitor; m.state = col::faint;
    auto load = [&](double v) { if (v >= 0) { m.pct = static_cast<int>(std::clamp(v, 0.0, 100.0) + .5); m.value = std::to_wstring(m.pct) + L"%"; m.state = m.pct >= 92 ? col::err : m.pct >= 75 ? col::warn : col::accent; } };
    auto temp = [&](double t, bool cpu) { if (rd.present && t >= 0) { m.pct = static_cast<int>(std::clamp(t, 0.0, 100.0) + .5); m.value = NA(DispTemp(t), TempSuffix()); const auto st = TempState(cpu, t); m.state = st.second == col::faint ? col::ok : st.second; } };
    switch (id) {
    case 0: {
        double rpm = -1; bool live = false; for (const auto& f : rd.fans) if (f.rpm > rpm) { rpm = f.rpm; live = f.live; }
        double a = 0, b = 0, top = 6000; if (g_store.Get(SFan).MinMax(a, b)) top = std::max(3000.0, b * 1.1);
        if (rd.present && rpm >= 0) { m.pct = static_cast<int>(std::clamp(rpm / top * 100.0, 0.0, 100.0)); m.value = std::to_wstring(static_cast<int>(rpm)) + L" rpm"; m.state = live ? col::warn : col::faint; }
        m.page = PFan; break; }
    case 1: load(EffectiveCpuLoad(u.cpu, rd)); m.page = PProcMgr; break;   // who is using it
    case 2: temp(rd.cpuTemp, true); break;
    case 3: load(u.gpu >= 0 ? u.gpu : HelperReading(rd, rd.gpuLoad)); m.page = PHardware; break;
    case 4: temp(rd.gpuTemp, false); m.page = PHardware; break;
    case 5: load(u.ram >= 0 ? u.ram : HelperReading(rd, rd.ramLoad)); m.page = PProcMgr; break;
    case 6: if (u.diskTotal) { load(100.0 * static_cast<double>(u.diskTotal - u.diskFree) / static_cast<double>(u.diskTotal)); m.value += L" used"; } m.page = PStorage; break;
    case 7: if (g_netSel.valid && g_netSel.connected) { double a = 0, b = 0, top = 1024 * 1024; if (g_store.Get(SNetDown).MinMax(a, b)) top = std::max(1024.0, b * 1.1); m.pct = static_cast<int>(std::clamp(100.0 * g_netSel.down / top, 2.0, 100.0)); m.value = L"\x2193 " + NetRate(g_netSel.down); m.state = col::ok; } m.page = PNetwork; break;
    case 8: { SYSTEM_POWER_STATUS ps{}; if (GetSystemPowerStatus(&ps) && ps.BatteryLifePercent <= 100 && ps.BatteryFlag != 128) { m.pct = ps.BatteryLifePercent; m.value = std::to_wstring(m.pct) + L"%" + (ps.ACLineStatus == 1 ? L" charging" : L""); m.state = m.pct <= 15 ? col::err : m.pct <= 35 ? col::warn : col::ok; } m.page = PMonitor; break; }
    default: {
        const CareView v = Care().Snapshot();
        if (v.phase == 1 || v.phase == 3) { m.pct = v.total ? static_cast<int>(v.done * 100 / v.total) : 5; m.value = v.phase == 1 ? L"scanning" : L"fixing"; m.state = col::accent; }
        else if (v.phase >= 2) { const size_t n = CareCardItems(v).size(); m.pct = 100; m.value = n ? std::to_wstring(n) + L" to fix" : L"clean"; m.state = n ? col::warn : col::ok; }
        else m.value = L"not scanned";
        m.page = PSystemCare; break; }
    }
    return m;
}

void HubClose() { g_hubOpen = false; g_hubSection = -1; g_hubFocus = -1; g_hubPageFocus = -1; }

// ---------------------------------------------------------------- what a click in the middle does (the person's choice)
const wchar_t* const kHubClickNames[5] = {L"Open the circle menu", L"Go to the Dashboard", L"Search (Ctrl + K)", L"Ask Anubis", L"Scan this PC"};
int HubClickAction() { return Cfg().Int(L"nav.hubClick", 0, 0, 4); }
// On the Dashboard the buttons are already around the circle, so "open the menu" searches there instead.
int HubClickEffective(bool onBoard) { const int a = HubClickAction(); return onBoard && (a == 0 || a == 1) ? 2 : a; }
const wchar_t* HubClickName(bool onBoard) { const wchar_t* const shortName[5] = {L"Menu", L"Dashboard", L"Search", L"Ask Anubis", L"Scan"}; return shortName[HubClickEffective(onBoard)]; }
const wchar_t* HubClickGlyph() { const wchar_t* const g[5] = {L"\xE700", L"\xE80F", L"\xE721", L"\xE99A", L"\xE9D9"}; return g[HubClickEffective(true)]; }
void HubToggle();
void HubClickRun(bool onBoard) {
    switch (HubClickEffective(onBoard)) {
    case 0: HubToggle(); break;
    case 1: HubClose(); NavGo(PDashboard); break;
    case 2: HubClose(); CmdOpenPalette(); break;
    case 3: HubClose(); if (!TestGuard(L"Open Anubis")) OpenAnubisPrompt(); break;
    default: HubClose(); NavGo(PSystemCare); CareStartScanHere(); break;
    }
    InvalidateRect(g_wnd, nullptr, FALSE);
}

// ---------------------------------------------------------------- dragging the circle to any place
bool g_hubDragging = false;
POINT g_hubDragStart{}, g_hubDragOffset{}, g_hubDragAt{};
void HubToggle() { if (g_hubOpen) HubClose(); else { g_hubOpen = true; g_hubSection = -1; g_hubFocus = -1; } InvalidateRect(g_wnd, nullptr, FALSE); }
void HubOpenSection(int section) {
    if (kNav[section].pages.size() <= 1) { const int p = kNav[section].pages[0]; HubClose(); NavGo(p); return; }
    HubClose(); NavShowSection(section);
}
// Keyboard: Ctrl+Space opens and closes; arrows move; Enter opens; Esc goes back a level.
bool HubKey(WPARAM w) {
    if (!HubOn()) return false;
    if (w == VK_SPACE && (GetKeyState(VK_CONTROL) & 0x8000)) {
        if (HubVisible()) HubToggle();
        else CmdOpenPalette();
        return true;
    }
    if (!HubVisible()) return false;
    if (!g_hubOpen) return false;
    const std::vector<int> order = HubSectionOrder();
    const int n = static_cast<int>(order.size());
    if (w == VK_ESCAPE) HubClose();
    else if (w == VK_LEFT || w == VK_RIGHT) {
        const int step = (w == VK_RIGHT) == (HubPosition() != HubPos::Top) ? 1 : -1;
        g_hubFocus = g_hubFocus < 0 ? 0 : (g_hubFocus + step + n) % n;
    } else if (w == VK_UP || w == VK_DOWN) g_hubFocus = g_hubFocus < 0 ? 0 : (g_hubFocus + (w == VK_DOWN ? 1 : -1) + n) % n;
    else if (w == VK_RETURN) { if (g_hubFocus >= 0) HubOpenSection(order[g_hubFocus]); }
    else return false;
    InvalidateRect(g_wnd, nullptr, FALSE);
    return true;
}

// ---------------------------------------------------------------- what surrounds the circle, chosen from the circle itself
enum class HubSpotKind { Circle, Left, Right, Pin };
struct HubSpot { RECT r; HubSpotKind kind; int id; };
std::vector<HubSpot> g_hubSpots;   // rebuilt by every paint: what a right click can land on
int g_hubPeek = -1;                // wheel over the closed circle: which ring reading the centre shows (-1: the page icon)

const wchar_t* HubListKey(HubSpotKind k) { return k == HubSpotKind::Left ? L"nav.hubChips" : k == HubSpotKind::Right ? L"nav.hubChipsRight" : L"nav.hubPins"; }
std::vector<int> HubListOf(HubSpotKind k) { return k == HubSpotKind::Left ? HubChipList() : k == HubSpotKind::Right ? HubRightList() : HubPins(); }
void HubStore(const wchar_t* key, const std::vector<int>& list) { Cfg().SetStr(key, HubListText(list)); Cfg().Save(); }
// Puts a reading on one side (or takes it off if it is already there); one reading is never on both sides.
void HubToggleSide(HubSpotKind side, int id) {
    const HubSpotKind other = side == HubSpotKind::Left ? HubSpotKind::Right : HubSpotKind::Left;
    std::vector<int> mine = HubListOf(side), theirs = HubListOf(other);
    const bool had = std::find(mine.begin(), mine.end(), id) != mine.end();
    mine = HubListToggle(mine, id, 0, 4);
    if (!had) theirs.erase(std::remove(theirs.begin(), theirs.end(), id), theirs.end());
    HubStore(HubListKey(side), mine);
    HubStore(HubListKey(other), theirs);
}
void HubCustomizeMenu(const HubSpot* spot) {
    if (g_selftest) return;
    enum { kLeft = 100, kRight = 200, kRing = 300, kSwap = 400, kPin = 1000, kRemove = 2000, kMove = 2001, kAll = 2002,
           kClick = 2100, kSize = 2200, kLock = 2300, kHome = 2301, kOpen = 2302, kSection = 2400 };
    const std::vector<int> left = HubChipList(), right = HubRightList(), ring = HubRingList(), pins = HubPins();
    auto has = [](const std::vector<int>& v, int id) { return std::find(v.begin(), v.end(), id) != v.end(); };
    auto readings = [&](UINT base, const std::vector<int>& on, size_t max) {
        HMENU m = CreatePopupMenu();
        for (int id = 0; id < kHubMetricCount; ++id) {
            const bool sel = has(on, id);
            AppendMenuW(m, MF_STRING | (sel ? MF_CHECKED : 0) | (!sel && on.size() >= max ? MF_GRAYED : 0), base + id, kHubMetricNames[id]);
        }
        return m;
    };
    HMENU menu = CreatePopupMenu();
    if (spot && spot->kind != HubSpotKind::Circle) {
        const std::wstring name = spot->kind == HubSpotKind::Pin ? std::wstring(NavChildName(spot->id)) : std::wstring(kHubMetricNames[spot->id]);
        AppendMenuW(menu, MF_STRING, kRemove, (L"Remove \x201C" + name + L"\x201D").c_str());
        if (spot->kind != HubSpotKind::Pin) {
            AppendMenuW(menu, MF_STRING, kMove, spot->kind == HubSpotKind::Left ? L"Move to the right side" : L"Move to the left side");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(readings(kSwap, HubListOf(spot->kind), 99)), L"Replace with");
        }
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(readings(kLeft, left, 4)), L"Left of the circle");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(readings(kRight, right, 4)), L"Right of the circle");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(readings(kRing, ring, 8)), L"In the ring");
    HMENU fav = CreatePopupMenu();
    for (const auto& s : kNav) {
        HMENU sub = CreatePopupMenu();
        for (int p : s.pages) AppendMenuW(sub, MF_STRING | (has(pins, p) ? MF_CHECKED : 0) | (!has(pins, p) && pins.size() >= 4 ? MF_GRAYED : 0), kPin + p, NavChildName(p));
        AppendMenuW(fav, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), s.name);
    }
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(fav), L"Favourite pages (right side)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    HMENU click = CreatePopupMenu();
    for (int i = 0; i < 5; ++i) AppendMenuW(click, MF_STRING | (HubClickAction() == i ? MF_CHECKED : 0), kClick + i, kHubClickNames[i]);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(click), L"A click in the middle");
    HMENU buttons = CreatePopupMenu();
    const std::vector<int> hidden = HubHiddenSections();
    for (int s = 0; s < static_cast<int>(kNav.size()); ++s) AppendMenuW(buttons, MF_STRING | (has(hidden, s) ? 0 : MF_CHECKED), kSection + s, kNav[s].name);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(buttons), L"Buttons in the menu");
    HMENU size = CreatePopupMenu();
    const int sizes[5] = {60, 74, 88, 108, 136};
    const wchar_t* const sizeNames[5] = {L"Tiny", L"Small", L"Medium", L"Large", L"Huge"};
    for (int i = 0; i < 5; ++i) AppendMenuW(size, MF_STRING | (HubDiameterDip() == sizes[i] ? MF_CHECKED : 0), kSize + i, sizeNames[i]);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(size), L"Size");
    AppendMenuW(menu, MF_STRING | (Cfg().Bool(L"nav.hubLock", false) ? MF_CHECKED : 0), kLock, L"Lock its place (no dragging)");
    if (HubPosition() != HubPos::Top) AppendMenuW(menu, MF_STRING, kHome, L"Return to top centre");
    AppendMenuW(menu, MF_STRING, kOpen, L"Open the circle menu\tCtrl+Space");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kAll, L"Shape, colour, size and place\x2026");

    POINT pt; GetCursorPos(&pt); SetForegroundWindow(g_wnd);
    const HubSpot at = spot ? *spot : HubSpot{{}, HubSpotKind::Circle, -1};   // the menu pumps messages and the spots are rebuilt
    const int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, g_wnd, nullptr);
    DestroyMenu(menu);   // submenus go with it
    if (!cmd) return;
    if (cmd == kAll) { HubClose(); NavGo(PAppMaterial); return; }
    if (cmd == kOpen) { if (!g_hubOpen) HubToggle(); return; }
    SnapshotLookForUndo(L"Navigation circle");
    if (cmd >= kClick && cmd < kClick + 5) { Cfg().SetInt(L"nav.hubClick", cmd - kClick); Cfg().Save(); }
    else if (cmd >= kSize && cmd < kSize + 5) { Cfg().SetInt(L"nav.hubDia", sizes[cmd - kSize]); Cfg().Save(); }
    else if (cmd == kLock) { Cfg().SetBool(L"nav.hubLock", !Cfg().Bool(L"nav.hubLock", false)); Cfg().Save(); }
    else if (cmd == kHome) { Cfg().SetInt(L"nav.hubPos", static_cast<int>(HubPos::Top)); Cfg().Save(); }
    else if (cmd >= kSection && cmd < kSection + static_cast<int>(kNav.size())) HubToggleSection(cmd - kSection);
    else
    if (cmd >= kLeft && cmd < kLeft + kHubMetricCount) HubToggleSide(HubSpotKind::Left, cmd - kLeft);
    else if (cmd >= kRight && cmd < kRight + kHubMetricCount) HubToggleSide(HubSpotKind::Right, cmd - kRight);
    else if (cmd >= kRing && cmd < kRing + kHubMetricCount) HubStore(L"nav.hubRing", HubListToggle(ring, cmd - kRing, 1, 8));
    else if (cmd >= kPin && cmd < kPin + PageCount) HubStore(L"nav.hubPins", HubListToggle(pins, cmd - kPin, 0, 4));
    else if (cmd == kRemove) { auto v = HubListOf(at.kind); v.erase(std::remove(v.begin(), v.end(), at.id), v.end()); HubStore(HubListKey(at.kind), v); }
    else if (cmd == kMove) HubToggleSide(at.kind == HubSpotKind::Left ? HubSpotKind::Right : HubSpotKind::Left, at.id);
    else if (cmd >= kSwap && cmd < kSwap + kHubMetricCount) {
        const int to = cmd - kSwap;
        auto v = HubListOf(at.kind);
        const auto pos = std::find(v.begin(), v.end(), at.id);
        if (pos != v.end() && std::find(v.begin(), v.end(), to) == v.end()) {
            *pos = to;
            HubStore(HubListKey(at.kind), v);
            const HubSpotKind other = at.kind == HubSpotKind::Left ? HubSpotKind::Right : HubSpotKind::Left;
            auto o = HubListOf(other); o.erase(std::remove(o.begin(), o.end(), to), o.end()); HubStore(HubListKey(other), o);
        }
    }
    InvalidateRect(g_wnd, nullptr, FALSE);
}
bool HubRightClick(POINT p) {
    if (!HubVisible()) return false;
    for (auto it = g_hubSpots.rbegin(); it != g_hubSpots.rend(); ++it)
        if (PtInRect(&it->r, p)) { const HubSpot s = *it; HubCustomizeMenu(&s); return true; }
    return false;
}
// Open menu: the wheel walks the sections (Enter or a click opens). Closed: over the circle it walks the readings in the centre.
bool HubWheel(POINT p, int delta) {
    if (!HubVisible()) return false;
    const int step = delta < 0 ? 1 : -1;
    if (g_hubOpen) {
        const int n = static_cast<int>(kNav.size());
        g_hubFocus = g_hubFocus < 0 ? (step > 0 ? 0 : n - 1) : (g_hubFocus + step + n) % n;
    } else {
        bool over = false;
        for (const auto& s : g_hubSpots) if (s.kind == HubSpotKind::Circle && PtInRect(&s.r, p)) over = true;
        if (!over) return false;
        const int n = static_cast<int>(HubRingList().size());
        g_hubPeek = (g_hubPeek + 1 + step + n + 1) % (n + 1) - 1;   // -1 .. n-1
    }
    InvalidateRect(g_wnd, nullptr, FALSE);
    return true;
}

void DrawHubNav(Dc dc, const RECT& client) {
    g_hubSpots.clear();
    if (!HubVisible()) {
        if (g_hubOpen) HubClose();
        return;
    }
    const int speed = Cfg().Int(L"nav.hubSpeed", 1, 0, 2);
    const float t = g_anim.To(kHubAnimId, g_hubOpen ? 1.f : 0.f, g_hubOpen ? (speed == 0 ? 460 : speed == 2 ? 180 : 320) : 160, g_hubOpen ? Ease::Spring : Ease::OutCubic);
    const HubPos saved = HubPosition();
    const HubPos pos = g_hubDragging ? HubPos::Free : saved;
    const int D = HubDiameter(), R0 = D / 2, w = client.right, h = client.bottom;
    HubPoint hub = pos == HubPos::Bottom ? HubPoint{w / 2, h - R0 - g_ui.S(10)} : pos == HubPos::Top ? HubPoint{w / 2, g_ui.S(kHeader) + R0 + g_ui.S(4)} : HubPoint{R0 + g_ui.S(12), (g_ui.S(kHeader) + h) / 2};
    if (pos == HubPos::Free) {
        hub = g_hubDragging ? HubPoint{g_hubDragAt.x, g_hubDragAt.y}
                            : HubPoint{w * Cfg().Int(L"nav.hubX", 500, 0, 1000) / 1000, h * Cfg().Int(L"nav.hubY", 920, 0, 1000) / 1000};
        hub.x = std::clamp(hub.x, R0 + g_ui.S(6), std::max(R0 + g_ui.S(6), w - R0 - g_ui.S(6)));
        hub.y = std::clamp(hub.y, g_ui.S(kHeader) + R0, std::max(g_ui.S(kHeader) + R0, h - R0 - g_ui.S(6)));
    }
    const bool lowerHalf = hub.y > h / 2;   // where a bubble beside a free circle has room: above or below
    auto circle = [&](int cx, int cy, int r, COLORREF fill, COLORREF border) { Round(dc, RECT{cx - r, cy - r, cx + r, cy + r}, r * 2, fill, border); };

    if (t > .01f) {
        // the page behind steps back; a click on it closes the menu
        if (dc.d2d()) dc.d->dc->FillRectangle(D2DRect(client), dc.d->Brush(RGB(4, 8, 16), .58f * std::min(t, 1.f)));
        g_ui.Add(RECT{0, g_ui.S(kHeader) - g_ui.S(36), w, h}, [] { HubClose(); InvalidateRect(g_wnd, nullptr, FALSE); });
        const std::vector<int> order = HubSectionOrder();
        const int n = static_cast<int>(order.size());
        const int R = pos == HubPos::Side ? std::max(g_ui.S(150), std::min(g_ui.S(240), (h - g_ui.S(kHeader)) / 2 - g_ui.S(46))) : std::max(g_ui.S(150), std::min(g_ui.S(280), w / 2 - g_ui.S(64)));
        if (dc.d2d() && pos != HubPos::Free) {   // the track the sections ride on
            const float a0 = static_cast<float>(HubAngle(pos, 0, n)), a1 = static_cast<float>(HubAngle(pos, n - 1, n));
            DashArc(dc, static_cast<float>(hub.x), static_cast<float>(hub.y), R * std::min(t, 1.f), std::min(a0, a1), std::fabs(a1 - a0), col::accent, 1.4f, .35f * std::min(t, 1.f));
        }
        const int curSection = g_sectionScreen >= 0 ? g_sectionScreen : NavSectionOf(g_page);
        int pointed = -1;   // the section under the pointer or the keyboard: its pages are previewed
        for (int i = 0; i < n; ++i) {
            const int s = order[i];
            const float ti = std::clamp(t * 1.4f - i * .04f, 0.f, 1.08f);
            if (ti <= .02f) continue;
            const double a = HubAngle(pos, i, n) * 3.14159265 / 180.0;
            HubPoint to{hub.x + static_cast<int>(std::cos(a) * R), hub.y + static_cast<int>(std::sin(a) * R)};
            if (pos == HubPos::Free) to = HubFreePoint(hub, w, h, g_ui.S(kHeader), std::min(R, g_ui.S(210)), R0 + g_ui.S(30), g_ui.S(64), i, n);
            const int x = hub.x + static_cast<int>((to.x - hub.x) * ti), y = hub.y + static_cast<int>((to.y - hub.y) * ti);
            const int base = std::max(g_ui.S(6), static_cast<int>(g_ui.S(27) * std::min(ti, 1.f)));
            const RECT hit{x - base - g_ui.S(4), y - base - g_ui.S(4), x + base + g_ui.S(4), y + base + g_ui.S(4)};
            const bool hov = g_ui.Over(hit), open = false, here = curSection == s, key = g_hubFocus == i;
            const float grow = g_anim.To(kHubAnimId + 0x100 + s, hov || key ? 1.f : 0.f, 170);
            const int ir = base + static_cast<int>(g_ui.S(7) * grow);
            if (hov || key) pointed = s;
            if (grow > .02f) Halo(dc, x, y, ir + g_ui.S(18), col::accent, .55f * grow);
            else if (here) Halo(dc, x, y, ir + g_ui.S(12), col::accent, .30f);
            circle(x, y, ir, hov || key ? col::accentDeep : col::overlay, here || hov || key ? col::accent : col::borderHi);
            Text(dc, kNav[s].icon, hit, g_ui.f.iconBig, here || hov || key ? col::accent : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (ti > .75f) {
                const int lw = TextWidth(dc, kNav[s].name, g_ui.f.tiny) + g_ui.S(14);
                const RECT lr{x - lw / 2, y + ir + g_ui.S(2), x + lw / 2, y + ir + g_ui.S(20)};
                Round(dc, lr, g_ui.S(16), col::overlay, open ? col::accent : col::border);
                Text(dc, kNav[s].name, lr, g_ui.f.tiny, open || here ? col::accent : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                g_ui.Add(lr, [s] { HubOpenSection(s); });
            }
            g_ui.Add(hit, [s] { HubOpenSection(s); });
        }
        if (pointed >= 0 && t > .8f) {
            const auto& pages = kNav[pointed].pages;
            std::wstring what = pages.size() == 1 ? std::wstring(kPageSub[pages[0]]) : std::wstring();
            if (pages.size() == 1) for (int id = 0; id < kHubMetricCount; ++id) { const HubMetricView lm = HubMetric(id); if (lm.page == pages[0] && lm.pct >= 0) { const std::wstring ln = ak::HubLiveLine(lm.name, lm.value); if (!ln.empty()) what += L"  \x00B7  " + ln; break; } }   // 3.9.0: the live reading of that page
            for (size_t k = 0; pages.size() > 1 && k < pages.size() && k < 4; ++k) what += (k ? L"  \x00B7  " : L"") + std::wstring(NavChildName(pages[k]));
            if (pages.size() > 4) what += L"  \x00B7  +" + std::to_wstring(pages.size() - 4);
            const int pw = std::min(w - g_ui.S(40), TextWidth(dc, what, g_ui.f.small) + g_ui.S(32));
            const int cx = pos == HubPos::Side ? std::min(w - pw / 2 - g_ui.S(12), hub.x + R + g_ui.S(96) + pw / 2) : w / 2;
            const int cy = pos == HubPos::Free ? (lowerHalf ? g_ui.S(kHeader) + g_ui.S(30) : h - g_ui.S(30)) : pos == HubPos::Bottom ? hub.y - R - g_ui.S(70) : pos == HubPos::Top ? hub.y + R + g_ui.S(78) : hub.y;
            const RECT pr{cx - pw / 2, cy - g_ui.S(17), cx + pw / 2, cy + g_ui.S(17)};
            Round(dc, pr, g_ui.S(34), col::overlay, col::accent);
            Text(dc, what, pr, g_ui.f.small, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    // ---- the circle and its ring of readings
    const std::vector<int> ring = HubRingList();
    const int style = Cfg().Int(L"nav.hubRingStyle", 0, 0, 2), colour = Cfg().Int(L"nav.hubRingColor", 0, 0, 2);
    const int thickChoice = Cfg().Int(L"nav.hubThick", 1, 0, 2), gapChoice = Cfg().Int(L"nav.hubGap", 1, 0, 2);
    const float thick = static_cast<float>(g_ui.S(thickChoice == 0 ? 4 : thickChoice == 2 ? 9 : 6));
    const float gapDeg = gapChoice == 0 ? 5.f : gapChoice == 2 ? 18.f : 10.f;
    const int ringR = R0 - static_cast<int>(thick / 2) - 1, nr = static_cast<int>(ring.size());
    const int over = HubRingHit(g_ui.mouse.x - hub.x, g_ui.mouse.y - hub.y, ringR - static_cast<int>(thick) - g_ui.S(3), R0 + g_ui.S(5), nr);
    COLORREF alarm = col::accent; bool alarmed = false;
    for (int id : ring) { const HubMetricView m = HubMetric(id); if (m.state == col::err) { alarm = col::err; alarmed = true; break; } if (m.state == col::warn && id != 0) { alarm = col::warn; alarmed = true; } }
    const float near_ = g_anim.To(kHubAnimId + 1, std::hypot(static_cast<double>(g_ui.mouse.x - hub.x), static_cast<double>(g_ui.mouse.y - hub.y)) < R0 + g_ui.S(8) ? 1.f : 0.f, 200);
    Halo(dc, hub.x, hub.y, R0 + g_ui.S(g_hubOpen ? 26 : 14) + static_cast<int>(g_ui.S(10) * near_), alarm, ((g_hubOpen ? .40f : .18f) + .22f * near_ + (alarmed ? .14f : 0.f)) * GlowK());
    circle(hub.x, hub.y, R0 + g_ui.S(3), col::overlay, col::borderHi);
    static const COLORREF perMetric[kHubMetricCount] = {RGB(255, 196, 46), RGB(96, 165, 250), RGB(251, 146, 60), RGB(52, 211, 153), RGB(45, 212, 191), RGB(167, 139, 250), RGB(125, 200, 255), RGB(74, 222, 128), RGB(250, 204, 21), RGB(244, 114, 182)};
    for (int i = 0; i < nr; ++i) {
        const HubMetricView m = HubMetric(ring[i]);
        const COLORREF c = colour == 1 ? col::accent : colour == 2 ? perMetric[ring[i]] : m.state;
        const float span = 360.f / nr - gapDeg, from = -90.f + i * 360.f / nr + gapDeg / 2;
        const float lit = m.pct < 0 ? 0.f : span * static_cast<float>(RollValue(kHubAnimId + 0x200 + ring[i], m.pct)) / 100.f;
        const float grow = thick * .45f * g_anim.To(kHubAnimId + 0x300 + i, over == i || g_hubPeek == i ? 1.f : 0.f, 150);
        const float fx = static_cast<float>(hub.x), fy = static_cast<float>(hub.y), fr = static_cast<float>(ringR);
        if (style == 1) {   // ticks
            const int ticks = std::max(3, static_cast<int>(span / 8.f));
            for (int k = 0; k < ticks; ++k) {
                const bool on = m.pct >= 0 && k * 100 < m.pct * ticks;
                DashArc(dc, fx, fy, fr, from + k * span / ticks, span / ticks * .55f, on ? c : col::track, thick + grow);
            }
        } else if (style == 2) {   // two thin lines: the reading outside, the track inside
            DashArc(dc, fx, fy, fr - thick, from, span, col::track, std::max(1.5f, thick * .35f));
            DashArc(dc, fx, fy, fr, from, span, col::track, std::max(1.5f, thick * .35f), .6f);
            DashArc(dc, fx, fy, fr, from, lit, c, thick * .7f + grow);
        } else {
            DashArc(dc, fx, fy, fr, from, span, col::track, thick + grow);
            DashArc(dc, fx, fy, fr, from, lit, c, thick + grow);
        }
    }
    const int coreR = ringR - static_cast<int>(thick) - g_ui.S(4);
    const RECT core{hub.x - coreR, hub.y - coreR, hub.x + coreR, hub.y + coreR};
    const bool overCore = g_ui.Over(core) && over < 0;
    circle(hub.x, hub.y, coreR, overCore || g_hubOpen ? col::accentDeep : col::panel2, overCore || g_hubOpen ? col::accent : col::borderHi);
    int liveCentre = -1;
    if (Cfg().Int(L"nav.hubIcon", 0, 0, 2) == 2) {
        std::vector<ak::HubFact> facts;
        for (int id : ring) { const HubMetricView m = HubMetric(id); facts.push_back({id, m.state == col::err ? 2 : m.state == col::warn ? 1 : 0, m.pct}); }
        liveCentre = ak::HubCentrePick(facts);
    }
    const int shown = over >= 0 ? over : (!g_hubOpen && g_hubPeek < nr ? g_hubPeek : -1);
    if (shown >= 0 && !g_hubOpen) {   // the reading itself, large, in the middle of the circle
        const HubMetricView m = HubMetric(ring[shown]);
        std::wstring big = m.pct < 0 ? L"\x2014" : ring[shown] == 7 ? std::to_wstring(m.pct) + L"%" : m.value.substr(0, m.value.find(L' '));
        Text(dc, big, RECT{core.left, core.top + coreR / 3, core.right, hub.y + coreR / 6}, g_ui.f.btn, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
        Text(dc, m.name, RECT{core.left, hub.y + coreR / 8, core.right, core.bottom - coreR / 6}, g_ui.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    } else if (!g_hubOpen && Cfg().Int(L"nav.hubIcon", 0, 0, 2) == 2 && liveCentre >= 0) {   // 3.9.0: the worst reading of the ring, only while one is in trouble
        const HubMetricView m = HubMetric(ring[liveCentre]);
        const std::wstring big = ring[liveCentre] == 7 ? std::to_wstring(m.pct) + L"%" : m.value.substr(0, m.value.find(L' '));
        Text(dc, big, RECT{core.left, core.top + coreR / 3, core.right, hub.y + coreR / 6}, g_ui.f.btn, m.state, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
        Text(dc, m.name, RECT{core.left, hub.y + coreR / 8, core.right, core.bottom - coreR / 6}, g_ui.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    } else if (!g_hubOpen && Cfg().Int(L"nav.hubIcon", 0, 0, 2) == 1 && !g_brandLogoCompact.p.empty() && dc.d2d()) {
        const float sz = coreR * 1.45f;
        DrawPixelsPart(dc, &g_brandLogoCompact, g_brandLogoCompact.p.data(), g_brandLogoCompact.w, g_brandLogoCompact.h, D2D1::RectF(hub.x - sz / 2, hub.y - sz / 2, hub.x + sz / 2, hub.y + sz / 2),
                       D2D1::RectF(0, 0, static_cast<float>(g_brandLogoCompact.w), static_cast<float>(g_brandLogoCompact.h)), 1.f);
    } else Text(dc, g_hubOpen ? L"\xE8BB" : g_sectionScreen >= 0 ? kNav[g_sectionScreen].icon : kPageIcon[g_page], core, g_ui.f.iconBig, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    g_hubSpots.push_back({RECT{hub.x - R0 - g_ui.S(5), hub.y - R0 - g_ui.S(5), hub.x + R0 + g_ui.S(5), hub.y + R0 + g_ui.S(5)}, HubSpotKind::Circle, -1});
    // the square around the circle takes the click; which part was clicked is read from the pointer
    g_ui.Add(RECT{hub.x - R0 - g_ui.S(5), hub.y - R0 - g_ui.S(5), hub.x + R0 + g_ui.S(5), hub.y + R0 + g_ui.S(5)}, [hub, ringR, thick, R0, ring, w, h] {
        const int on = HubRingHit(g_ui.mouse.x - hub.x, g_ui.mouse.y - hub.y, ringR - static_cast<int>(thick) - g_ui.S(3), R0 + g_ui.S(5), static_cast<int>(ring.size()));
        auto act = [on, ring] {
            if (on >= 0) { const int page = HubMetric(ring[on]).page; HubClose(); NavGo(page); }
            else if (g_hubOpen) HubToggle();
            else HubClickRun(false);
        };
        if (g_hubOpen || Cfg().Bool(L"nav.hubLock", false) || GetKeyState(VK_LBUTTON) >= 0) { act(); return; }
        // press and move: the circle follows the pointer and stays where it is let go; press and release: the click
        g_hubDragStart = g_ui.mouse;
        g_hubDragOffset = POINT{g_ui.mouse.x - hub.x, g_ui.mouse.y - hub.y};
        g_dragging = true; SetCapture(g_wnd);
        g_dragFn = [] {
            if (!g_hubDragging && std::abs(g_ui.mouse.x - g_hubDragStart.x) + std::abs(g_ui.mouse.y - g_hubDragStart.y) < g_ui.S(10)) return;
            g_hubDragging = true;
            g_hubDragAt = POINT{g_ui.mouse.x - g_hubDragOffset.x, g_ui.mouse.y - g_hubDragOffset.y};
        };
        g_dragEnd = [act, w, h] {
            if (!g_hubDragging) { act(); return; }
            g_hubDragging = false;
            SnapshotLookForUndo(L"Navigation circle place");
            Cfg().SetInt(L"nav.hubPos", 3);
            Cfg().SetInt(L"nav.hubX", std::clamp(static_cast<int>(g_hubDragAt.x * 1000 / std::max(1, w)), 0, 1000));
            Cfg().SetInt(L"nav.hubY", std::clamp(static_cast<int>(g_hubDragAt.y * 1000 / std::max(1, h)), 0, 1000));
            Cfg().Save();
        };
    });
    auto bubble = [&](int x, int y, const std::wstring& text, COLORREF c, int anchor, std::function<void()> fn, const HubSpot* spot = nullptr) {   // anchor: -1 ends at x, 0 centred, 1 starts at x
        const int bw = TextWidth(dc, text, g_ui.f.tiny) + g_ui.S(22);
        const int left = anchor < 0 ? x - bw : anchor > 0 ? x : x - bw / 2;
        const RECT r{left, y - g_ui.S(13), left + bw, y + g_ui.S(13)};
        if (spot) g_hubSpots.push_back({r, spot->kind, spot->id});
        const bool lifted = fn && g_ui.Over(r);
        if (lifted) Halo(dc, (r.left + r.right) / 2, y, bw / 2 + g_ui.S(8), c, .28f);
        Round(dc, r, g_ui.S(26), lifted ? col::accentDeep : col::overlay, lifted ? col::accent : Mix(col::border, c, .7));
        Text(dc, text, r, g_ui.f.tiny, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (fn) g_ui.Add(r, std::move(fn));
        return bw;
    };
    if (over >= 0) {
        const HubMetricView m = HubMetric(ring[over]);
        const std::wstring t2 = m.name + L"  \x00B7  " + m.value;
        if (pos == HubPos::Side) bubble(hub.x - R0, hub.y - R0 - g_ui.S(18), t2, m.state, 1, nullptr);
        else bubble(hub.x, pos == HubPos::Bottom || (pos == HubPos::Free && lowerHalf) ? hub.y - R0 - g_ui.S(18) : hub.y + R0 + g_ui.S(18), t2, m.state, 0, nullptr);
    }
    if (!g_hubOpen && t < .05f) {
        // the person's own choice on each side of the circle: readings, then favourite pages on the right
        const std::vector<int> chips = HubChipList(), others = HubRightList(), pins = HubPins();
        int lx = hub.x - R0 - g_ui.S(14), rx = hub.x + R0 + g_ui.S(14), sy = hub.y + R0 + g_ui.S(18);
        auto reading = [&](int id, int x, int y, int anchor, HubSpotKind kind) {
            const HubMetricView m = HubMetric(id);
            const int page = m.page;
            const HubSpot spot{{}, kind, id};
            return bubble(x, y, m.name + L" " + m.value, m.state, anchor, [page] { NavGo(page); }, &spot);
        };
        if (pos != HubPos::Side) {
            for (int id : chips) {
                const HubMetricView m = HubMetric(id);
                if (lx - TextWidth(dc, m.name + L" " + m.value, g_ui.f.tiny) - g_ui.S(60) < 0) rx += reading(id, rx, hub.y, 1, HubSpotKind::Left) + g_ui.S(8);   // no room on the left of a dragged circle
                else lx -= reading(id, lx, hub.y, -1, HubSpotKind::Left) + g_ui.S(8);
            }
            for (int id : others) rx += reading(id, rx, hub.y, 1, HubSpotKind::Right) + g_ui.S(8);
            for (int p : pins) { const HubSpot spot{{}, HubSpotKind::Pin, p}; rx += bubble(rx, hub.y, NavChildName(p), col::accent, 1, [p] { NavGo(p); }, &spot) + g_ui.S(8); }
        } else {
            for (int p : pins) {
                const int rr = g_ui.S(18); const RECT b{hub.x - rr, sy, hub.x + rr, sy + 2 * rr};
                circle(hub.x, sy + rr, rr, g_ui.Over(b) ? col::accentDeep : col::overlay, col::borderHi);
                Text(dc, kPageIcon[p], b, g_ui.f.icon, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                g_hubSpots.push_back({b, HubSpotKind::Pin, p});
                g_ui.Add(b, [p] { NavGo(p); }); sy += 2 * rr + g_ui.S(8);
            }
        }
        // the visible way to the same menu a right click opens
        const int er = g_ui.S(13);
        const int ex = pos == HubPos::Side ? hub.x : std::max(er + g_ui.S(4), lx - er), ey = pos == HubPos::Side ? sy + er : hub.y;
        const RECT edit{ex - er, ey - er, ex + er, ey + er};
        circle(ex, ey, er, g_ui.Over(edit) ? col::accentDeep : col::overlay, g_ui.Over(edit) ? col::accent : col::border);
        Text(dc, L"\xE70F", edit, g_ui.f.icon, g_ui.Over(edit) ? col::accent : col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        g_ui.Add(edit, [] { HubCustomizeMenu(nullptr); });
        if (g_ui.Over(edit)) bubble(ex, pos == HubPos::Top ? ey + g_ui.S(30) : ey - g_ui.S(30), L"Choose what is around the circle", col::accent, pos == HubPos::Side ? 1 : 0, nullptr);
    }
    if (g_hubOpen && t > .8f) {
        if (pos == HubPos::Free) {   // above the circle (below it at the top of the window): never over the menu grid or past an edge
            const int half = (TextWidth(dc, L"Customize the circle", g_ui.f.tiny) + g_ui.S(22)) / 2;
            const int bx = std::clamp(hub.x, half + g_ui.S(6), std::max(half + g_ui.S(6), w - half - g_ui.S(6)));
            const int by = hub.y - R0 - g_ui.S(34) > g_ui.S(kHeader) ? hub.y - R0 - g_ui.S(18) : hub.y + R0 + g_ui.S(18);
            bubble(bx, by, L"Customize the circle", col::accent, 0, [] { HubCustomizeMenu(nullptr); });
        } else if (pos == HubPos::Side) bubble(hub.x - R0, hub.y + R0 + g_ui.S(20), L"Customize the circle", col::accent, 1, [] { HubCustomizeMenu(nullptr); });
        else bubble(hub.x + R0 + g_ui.S(14), hub.y, L"Customize the circle", col::accent, 1, [] { HubCustomizeMenu(nullptr); });
    }
}

// The settings of the circle, on the AnkhCore Appearance page. The circle itself, on screen, is the live preview.
void DrawHubSettings(Ctx& c) {
    Section(c, L"Navigation circle", L"One round button with a ring of live readings replaces the section bar and the status strip. Click it or press Ctrl + Space; right-click it to choose what surrounds it.");
    auto commit = [](const wchar_t* key, const std::wstring& text) { SnapshotLookForUndo(L"Navigation circle"); Cfg().SetStr(key, text); Cfg().Save(); InvalidateRect(g_wnd, nullptr, FALSE); };
    auto pick = [&](const wchar_t* label, const wchar_t* key, int def, std::initializer_list<const wchar_t*> names) {
        const int cur = Cfg().Int(key, def, 0, static_cast<int>(names.size()) - 1);
        std::vector<ChipOpt> v; int i = 0;
        for (const wchar_t* n : names) { v.push_back({n, cur == i, [key, i] { SnapshotLookForUndo(L"Navigation circle"); Cfg().SetInt(key, i); Cfg().Save(); }}); ++i; }
        Chips(c, label, v);
    };
    const bool on = HubWanted();
    auto setOn = [](bool v) { return std::function<void()>([v] { SnapshotLookForUndo(L"Navigation style"); Cfg().SetBool(ActiveTheme().isClassic ? L"nav.hubClassic" : L"nav.hub", v); Cfg().Save(); HubClose(); }); };
    Chips(c, L"Navigation", {ChipOpt{L"Circle", on, setOn(true)}, ChipOpt{L"Classic bars", !on, setOn(false)}});
    if (!on) return;
    pick(L"Place", L"nav.hubPos", static_cast<int>(HubPos::Top), {L"Bottom", L"Top", L"Left side", L"Where I drag it"});
    Slider(c, L"Size", HubDiameterDip(), 56, 160, L" px", [](int v) { Cfg().SetInt(L"nav.hubDia", std::clamp(v, 56, 160)); }, [] { Cfg().Save(); });
    {
        const bool locked = Cfg().Bool(L"nav.hubLock", false);
        auto lock = [](bool v) { return std::function<void()>([v] { Cfg().SetBool(L"nav.hubLock", v); Cfg().Save(); }); };
        Chips(c, L"Dragging", {ChipOpt{L"Drag it anywhere", !locked, lock(false)}, ChipOpt{L"Locked", locked, lock(true)}});
        const bool board = DashBoardOn();
        auto dash = [](bool v) { return std::function<void()>([v] { SnapshotLookForUndo(L"Dashboard design"); Cfg().SetBool(L"dashboard.boardOn", v); Cfg().Save(); }); };
        Chips(c, L"Dashboard", {ChipOpt{L"My widgets (circle in the middle)", board, dash(true)}, ChipOpt{L"The theme's design", !board, dash(false)}});
    }
    pick(L"Click in the middle", L"nav.hubClick", 0, {kHubClickNames[0], kHubClickNames[1], kHubClickNames[2], kHubClickNames[3], kHubClickNames[4]});
    pick(L"Centre", L"nav.hubIcon", 0, {L"Current page icon", L"AnkhCore logo", L"Live: the worst reading"});
    pick(L"Ring shape", L"nav.hubRingStyle", 0, {L"Smooth arcs", L"Ticks", L"Two lines"});
    pick(L"Ring colour", L"nav.hubRingColor", 0, {L"By state", L"Theme accent", L"One per reading"});
    pick(L"Thickness", L"nav.hubThick", 1, {L"Thin", L"Medium", L"Thick"});
    pick(L"Spacing", L"nav.hubGap", 1, {L"Close", L"Medium", L"Wide"});
    pick(L"Motion", L"nav.hubSpeed", 1, {L"Slow", L"Normal", L"Fast"});

    auto metricList = [&](const wchar_t* title, const wchar_t* key, const std::vector<int>& list, size_t minItems, size_t maxItems) {
        std::vector<ChipOpt> v;
        for (int id = 0; id < kHubMetricCount; ++id) {
            const bool sel = std::find(list.begin(), list.end(), id) != list.end();
            v.push_back({kHubMetricNames[id], sel, [key, list, id, minItems, maxItems, commit] { commit(key, HubListText(HubListToggle(list, id, minItems, maxItems))); }});
        }
        Chips(c, title, v);
        if (list.size() < 2) return;
        std::vector<ChipOpt> order;   // pressing a reading moves it one place earlier
        for (size_t i = 0; i < list.size(); ++i) order.push_back({(i ? L"\x25C0 " : L"") + std::wstring(kHubMetricNames[list[i]]), false, [key, list, i, commit] { if (!i) return; auto l = list; std::swap(l[i], l[i - 1]); commit(key, HubListText(l)); }});
        Chips(c, L"Order", order);
    };
    metricList(L"In the ring", L"nav.hubRing", HubRingList(), 1, 8);
    metricList(L"Left of it", L"nav.hubChips", HubChipList(), 0, 4);
    metricList(L"Right of it", L"nav.hubChipsRight", HubRightList(), 0, 4);
    Para(c, L"You can also right-click the circle, or anything beside it, to change what surrounds it.", c.u.f.small, col::sub);

    {
        const std::vector<int> hidden = HubHiddenSections();
        std::vector<ChipOpt> shown;
        for (int s = 0; s < static_cast<int>(kNav.size()); ++s)
            shown.push_back({kNav[s].name, std::find(hidden.begin(), hidden.end(), s) == hidden.end(), [s] { SnapshotLookForUndo(L"Navigation circle"); HubToggleSection(s); InvalidateRect(g_wnd, nullptr, FALSE); }});
        Chips(c, L"Buttons in the menu", shown);
    }
    const std::vector<int> order = HubSectionOrderAll();
    std::vector<ChipOpt> secs;
    for (size_t i = 0; i < order.size(); ++i) secs.push_back({(i ? L"\x25C0 " : L"") + std::wstring(kNav[order[i]].name), false, [order, i, commit] { if (!i) return; auto l = order; std::swap(l[i], l[i - 1]); commit(L"nav.hubOrder", HubListText(l)); }});
    Chips(c, L"Menu order", secs);

    const std::vector<int> pins = HubPins();
    std::vector<ChipOpt> fav;
    for (int p : pins) fav.push_back({std::wstring(NavChildName(p)) + L"  \x2715", true, [pins, p, commit] { commit(L"nav.hubPins", HubListText(HubListToggle(pins, p, 0, 4))); }});
    if (pins.size() < 4) fav.push_back({L"+ Add a favourite page\x2026", false, [pins, commit] {
        std::vector<std::wstring> names; std::vector<int> ids;
        for (const auto& s : kNav) for (int p : s.pages) if (std::find(pins.begin(), pins.end(), p) == pins.end()) { ids.push_back(p); names.push_back(NavChildName(p)); }
        const int k = PromptChoice(names, -1);
        if (k >= 0) commit(L"nav.hubPins", HubListText(HubListToggle(pins, ids[k], 0, 4))); }});
    Chips(c, L"Favourites", fav);
    Chips(c, L"Start over", {ChipOpt{L"Default circle", false, [] {
        SnapshotLookForUndo(L"Default circle");
        Cfg().SetInt(L"nav.hubPos", static_cast<int>(HubPos::Top));
        for (const wchar_t* k : {L"nav.hubSize", L"nav.hubIcon", L"nav.hubRingStyle", L"nav.hubRingColor", L"nav.hubThick", L"nav.hubGap", L"nav.hubSpeed"}) Cfg().SetInt(k, k == std::wstring(L"nav.hubSize") || k == std::wstring(L"nav.hubThick") || k == std::wstring(L"nav.hubGap") || k == std::wstring(L"nav.hubSpeed") ? 1 : 0);
        Cfg().SetStr(L"nav.hubRing", L"0,2,4,6,7"); Cfg().SetStr(L"nav.hubChips", L"0,2"); Cfg().SetStr(L"nav.hubChipsRight", L""); Cfg().SetStr(L"nav.hubOrder", L""); Cfg().SetStr(L"nav.hubPins", L""); Cfg().SetStr(L"nav.hubHidden", L"");
        Cfg().SetInt(L"nav.hubDia", 80); Cfg().SetInt(L"nav.hubClick", 0); Cfg().SetBool(L"nav.hubLock", false); Cfg().Save(); }}});
}

// What the window does when another program is in front: keep the Windows blur alive, fade the whole window, or leave it to Windows.
int InactiveMode() { return Cfg().Int(L"appearance.inactive", 0, 0, 2); }
void DrawInactiveSettings(Ctx& c) {
    Section(c, L"When AnkhCore is not the active window", L"Windows drops the blur behind a window that is not active, which leaves a flat surface. With Windows \"Transparency effects\" off or Battery saver on, there is no blur at all.");
    const int cur = InactiveMode();
    auto set = [](int v) { return std::function<void()>([v] { SnapshotLookForUndo(L"Inactive window"); Cfg().SetInt(L"appearance.inactive", v); Cfg().Save(); }); };
    Chips(c, L"Behaviour", {ChipOpt{L"Keep the blur", cur == 0, set(0)}, ChipOpt{L"Keep the blur and fade", cur == 1, set(1)}, ChipOpt{L"As Windows does", cur == 2, set(2)}});
    if (cur == 1) Slider(c, L"Opacity when inactive", Cfg().Int(L"appearance.inactivePct", 50, 20, 95), 20, 95, L" %", [](int v) { Cfg().SetInt(L"appearance.inactivePct", v); }, [] { Cfg().Save(); });
}
