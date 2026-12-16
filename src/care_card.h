// care_card.h - 3.3: System Care on the Dashboard (scan, status, Fix and Fix all in place) and the memory (RAM) tool.
// It drives the same CareMgr, plan and cleaner as the System Care page; nothing here cleans by another road.
#pragma once

std::mutex g_ramMx;
std::wstring g_ramLast;               // what the last memory run measured
std::vector<RamUser> g_ramUsers;
ULONGLONG g_ramUsersAt = 0;

void FreeMemoryNow() {
    if (TestGuard(L"Free memory")) return;
    RunOp(L"Free memory", [] {
        const RamTrimResult r = RamTrimWorkingSets();
        const std::wstring t = RamResultText(r);
        LogI(L"Memory: " + t);
        { std::lock_guard<std::mutex> l(g_ramMx); g_ramLast = t; g_ramUsersAt = 0; }
        return true;
    });
}
// The memory section of the System Care page.
void DrawRamSection(Ctx& c) {
    Section(c, L"Memory (RAM)", L"Asks Windows to trim the memory that running programs hold and shows what available memory really did. It closes nothing. It does not make the PC faster by itself: Windows uses spare memory as cache, and programs take pages back when they need them.");
    const RamState now = RamNow();
    std::lock_guard<std::mutex> l(g_ramMx);
    {
        RowSpec r; r.icon = L"\xE950"; r.title = FormatBytes(now.Used()) + L" of " + FormatBytes(now.total) + L" in use (" + std::to_wstring(now.UsedPct()) + L"%)";
        r.desc = g_ramLast.empty() ? FormatBytes(now.available) + L" available now." : g_ramLast;
        r.buttons = {{L"Free memory now", Btn::Primary, !g_busy, [] { FreeMemoryNow(); }}};
        Row(c, r);
    }
    if (!g_ramUsersAt || GetTickCount64() - g_ramUsersAt > 5000) { g_ramUsers = RamReadTopUsers(5); g_ramUsersAt = GetTickCount64(); }
    for (const auto& u : g_ramUsers) {
        RowSpec r; r.icon = L"\xE71D"; r.title = u.name; r.desc = std::to_wstring(u.processes) + L" process(es)"; r.right = FormatBytes(u.bytes); r.rightColor = u.bytes > (1ull << 30) ? col::warn : col::sub;
        r.buttons = {{L"Manage", Btn::Ghost, true, [] { NavGo(PProcMgr); }}};
        Row(c, r);
    }
}

void CareFixOne(const CareFinding f) {
    if (TestGuard(L"System Care fix")) return;
    std::wstring text = L"Fix this now?\n\n\x2022 " + f.title + L" (" + FormatBytes(f.bytes) + L")\n" + f.evidence;
    text += f.kind == CareKind::BrokenShortcut ? L"\n\nThe broken shortcut is moved to a recovery folder; you can put it back from the System Care page."
            : f.irreversible ? L"\n\nDeleted files cannot be restored." : L"";
    if (f.cls == CareClass::Review) text += L"\n\nThis item is marked 'Review required': confirm only if you know you do not need it.";
    if (!Confirm(text, L"System Care", f.cls == CareClass::Review || f.irreversible)) return;
    const std::set<std::wstring> only = {f.id};
    Care().StartClean(CareIgnoreNow(), CareLiveBackend(), [](const CareFinding& x) { return CleanRecoveryDirFor(x.kind == CareKind::BrokenShortcut ? x.id : DataDir()); }, CareNotify, &only, true);
}
// What the card can act on: items safe to clean, items to review (one by one only) and program updates.
std::vector<CareFinding> CareCardItems(const CareView& v) {
    const std::set<std::wstring> ignore = CareIgnoreNow();
    std::vector<CareFinding> out;
    for (const auto& f : v.findings) {
        if (CareIsIgnored(ignore, f.id)) continue;
        const bool updates = f.kind == CareKind::ProgramUpdates && !UpdVisible(UpdUi().Snapshot()).empty();
        if (updates || ((f.kind == CareKind::CleanerItem || f.kind == CareKind::BrokenShortcut) && (f.cls == CareClass::Cleanable || f.cls == CareClass::Review) && (f.bytes > 0 || f.kind == CareKind::BrokenShortcut))) out.push_back(f);
    }
    std::stable_sort(out.begin(), out.end(), [](const CareFinding& a, const CareFinding& b) { return a.cls != b.cls ? static_cast<int>(a.cls) < static_cast<int>(b.cls) : a.bytes > b.bytes; });
    return out;
}
// Fix all: only what is safe without a decision (Cleanable items and broken shortcuts). Review items and updates keep their own button.
// alreadyConsented (4.0.2.5): Anubis calls this with true when the person already said "نضّف" or pressed his own
// "نضّف الآمن" choice — that press IS the confirmation, so no second modal dialog and no bringing the window
// forward; it runs quietly in the background. The System Care page's own button always asks (false, the default).
void CareFixAllSafe(bool alreadyConsented = false) {
    if (TestGuard(L"System Care fix all")) return;
    const CareView v = Care().Snapshot();
    std::set<std::wstring> ids; std::wstring list; uint64_t bytes = 0;
    for (const auto& f : CareCardItems(v)) if (f.cls == CareClass::Cleanable && f.kind != CareKind::ProgramUpdates) { ids.insert(f.id); bytes += f.bytes; if (ids.size() <= 10) list += L"\n  \x2022 " + f.title; }
    if (ids.empty()) return;
    if (ids.size() > 10) list += L"\n  \x2026 and " + std::to_wstring(ids.size() - 10) + L" more";
    if (!alreadyConsented && !Confirm(L"Fix " + std::to_wstring(ids.size()) + L" safe item(s), about " + FormatBytes(bytes) + L"?" + list + L"\n\nDeleted files cannot be restored. Broken shortcuts go to a recovery folder. Items to review are not touched.", L"System Care", true)) return;
    Care().StartClean(CareIgnoreNow(), CareLiveBackend(), [](const CareFinding& x) { return CleanRecoveryDirFor(x.kind == CareKind::BrokenShortcut ? x.id : DataDir()); }, CareNotify, &ids);
}

void DrawDashCareCard(Ctx& c, const RECT& r, const MonCard& mc, int shape, bool interactive) {
    DrawMonCardFrame(c, r, mc, shape, false);
    const CareView v = Care().Snapshot();
    const RECT body{r.left + c.S(14), r.top + c.S(40), r.right - c.S(14), r.bottom - c.S(10)};
    const bool busy = v.phase == 1 || v.phase == 3;
    auto button = [&](const RECT& b, const std::wstring& label, Btn kind, bool enabled, std::function<void()> fn) {
        DrawButton(c.u, c.dc, b, label, kind, enabled && interactive, interactive && c.Hover(b));
        if (enabled && interactive && fn) c.Hit(b, std::move(fn));
    };
    const int bh = c.S(30);
    const RECT foot{body.left, body.bottom - bh, body.right, body.bottom};
    const int third = (foot.right - foot.left - c.S(16)) / 3;
    const RECT b1{foot.left, foot.top, foot.left + third, foot.bottom}, b2{b1.right + c.S(8), foot.top, b1.right + c.S(8) + third, foot.bottom}, b3{b2.right + c.S(8), foot.top, foot.right, foot.bottom};
    const std::vector<CareFinding> items = v.phase >= 2 ? CareCardItems(v) : std::vector<CareFinding>();
    size_t safe = 0; for (const auto& f : items) if (f.cls == CareClass::Cleanable && f.kind != CareKind::ProgramUpdates) ++safe;

    std::wstring status; COLORREF statusColor = col::sub;
    if (v.phase == 1) status = L"Scanning " + std::to_wstring(v.total ? v.done * 100 / v.total : 0) + L"%  \x00B7  " + v.current;
    else if (v.phase == 3) status = L"Fixing " + std::to_wstring(v.done) + L" of " + std::to_wstring(v.total) + L"  \x00B7  " + v.current;
    else if (v.phase == 4) { status = v.report.summary; statusColor = v.report.failed ? col::warn : col::ok; }
    else if (v.phase == 2) { status = items.empty() ? L"Scan finished: nothing to fix." : std::to_wstring(items.size()) + L" item(s) found, " + std::to_wstring(safe) + L" safe to fix."; statusColor = items.empty() ? col::ok : col::warn; }
    else status = L"Not scanned yet. A scan only measures; nothing changes until you press Fix.";
    const int statusH = c.S(34);
    Text(c.dc, status, RECT{body.left, body.top, body.right, body.top + statusH}, c.u.f.small, statusColor, DT_WORDBREAK | DT_END_ELLIPSIS);
    int y = body.top + statusH + c.S(2);
    if (busy) {
        const RECT bar{body.left, y, body.right, y + c.S(8)};
        DrawProgress(c.u, c.dc, bar, v.total ? static_cast<int>(v.done * 100 / v.total) : 5, true, false);
        y += c.S(16);
    }
    const int rowH = c.S(34);
    if (v.phase == 2) {
        const int fit = std::max(0, static_cast<int>((foot.top - c.S(6) - y) / rowH));
        const int shown = static_cast<int>(items.size()) <= fit ? static_cast<int>(items.size()) : std::max(0, fit - 1);
        for (int i = 0; i < shown; ++i) {
            const CareFinding f = items[i];
            const bool updates = f.kind == CareKind::ProgramUpdates;
            const RECT row{body.left, y, body.right, y + rowH - c.S(4)};
            Round(c.dc, row, c.S(8), col::panel2, col::border);
            const int fw = c.S(60);
            DrawDot(c.dc, row.left + c.S(10), (row.top + row.bottom) / 2 - c.S(3), c.S(7), f.cls == CareClass::Review ? col::warn : updates ? col::accent : col::ok);
            Text(c.dc, f.title + (f.cls == CareClass::Review ? L"  (review)" : L""), RECT{row.left + c.S(24), row.top, row.right - fw - c.S(90), row.bottom}, c.u.f.tiny, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(c.dc, updates ? std::to_wstring(UpdVisible(UpdUi().Snapshot()).size()) + L" update(s)" : FormatBytes(f.bytes), RECT{row.right - fw - c.S(88), row.top, row.right - fw - c.S(8), row.bottom}, c.u.f.tiny, col::sub, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            button(RECT{row.right - fw - c.S(3), row.top + c.S(3), row.right - c.S(3), row.bottom - c.S(3)}, L"Fix", Btn::Secondary, !g_busy, [f, updates] { if (updates) UpdateAllPrograms(); else CareFixOne(f); });
            y += rowH;
        }
        if (shown < static_cast<int>(items.size()) && y + c.S(16) <= foot.top) Text(c.dc, L"+ " + std::to_wstring(items.size() - shown) + L" more: make this card taller, or open System Care.", RECT{body.left, y, body.right, y + c.S(18)}, c.u.f.tiny, col::faint, DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (y + c.S(34) < foot.top) {
        const RamState ram = RamNow();
        std::lock_guard<std::mutex> l(g_ramMx);
        Text(c.dc, g_ramLast.empty() ? L"Memory in use: " + std::to_wstring(ram.UsedPct()) + L"% (" + FormatBytes(ram.available) + L" available)" : g_ramLast,
             RECT{body.left, y, body.right, foot.top - c.S(6)}, c.u.f.tiny, col::sub, DT_WORDBREAK | DT_END_ELLIPSIS);
    }
    if (v.phase == 1) button(b1, L"Stop", Btn::Secondary, true, [] { Care().Cancel(); });
    else button(b1, v.phase >= 2 ? L"Scan again" : L"Scan", Btn::Primary, !busy && !g_busy, [] { CareStartScanHere(); });
    if (v.phase == 4) button(b2, L"Done", Btn::Secondary, true, [] { Care().Dismiss(); InvalidateRect(g_wnd, nullptr, FALSE); });
    else button(b2, safe ? L"Fix all (" + std::to_wstring(safe) + L")" : L"Fix all", Btn::Secondary, v.phase == 2 && safe > 0 && !g_busy, [] { CareFixAllSafe(); });
    button(b3, L"Free RAM", Btn::Secondary, !g_busy, [] { FreeMemoryNow(); });
}
