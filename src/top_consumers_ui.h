#pragma once
// R2: Flicker-free Top Consumers (CPU/RAM/Disk) & Hung Apps dashboard card (Presentation layer).
// Uses anubis_answers.h + eng_procintel.h with background cached sampling (3s TTL, zero paint flicker).
#include "ui.h"
#include "anubis_answers.h"
#include "eng_procintel.h"
#include <atomic>
#include <mutex>
#include <thread>

namespace ak_ui {
using namespace ak;

struct TopConsumersData {
    std::wstring topRamName = L"—";
    std::wstring topRamVal = L"—";
    std::wstring topThreadName = L"—";
    std::wstring topThreadVal = L"—";
    std::wstring hungLabel = L"0";
    std::wstring hungDetail;
    int hungCount = 0;
    bool ready = false;
};

struct TopConsumersState {
    std::mutex mx;
    TopConsumersData data;
    uint64_t lastFetchMs = 0;
    std::atomic<bool> fetching{false};
};

inline TopConsumersState g_topCons;

inline void RefreshTopConsumersAsync(HWND wnd, uint64_t ramTotal) {
    const uint64_t now = GetTickCount64();
    {
        std::lock_guard<std::mutex> lk(g_topCons.mx);
        if (g_topCons.data.ready && (now - g_topCons.lastFetchMs) < 3000) return;
    }
    if (g_topCons.fetching.exchange(true)) return;
    std::thread([wnd, ramTotal, now] {
        TopConsumersData next;
        const auto raw = ProcCollectLive();
        const auto inv = ProcBuildInventory(raw, ProcContextLive());
        if (!inv.groups.empty()) {
            const auto& g = inv.groups.front();
            next.topRamName = g.name;
            const double pct = ramTotal ? (100.0 * static_cast<double>(g.workingSet) / static_cast<double>(ramTotal)) : -1.0;
            next.topRamVal = std::to_wstring(g.workingSet >> 20) + L" MB" + (pct >= 0 ? L" (" + AnubisPercent(pct) + L")" : L"");
        }
        // Highest-thread active app (Adjustable/Caution) as CPU-activity proxy without blocking 500ms per-PID delta
        const ProcEntry* bestAct = nullptr;
        for (const auto& e : inv.entries) {
            if (e.cls == ProcClass::Self || e.cls == ProcClass::Critical) continue;
            if (!bestAct || e.raw.threads > bestAct->raw.threads) bestAct = &e;
        }
        if (bestAct) {
            next.topThreadName = bestAct->raw.name;
            next.topThreadVal = std::to_wstring(bestAct->raw.threads) + L" thr";
        }
        const auto hung = ProcCollectHungWindows();
        next.hungCount = static_cast<int>(hung.size());
        next.hungLabel = std::to_wstring(next.hungCount);
        if (!hung.empty()) next.hungDetail = hung.front().name;
        next.ready = true;
        {
            std::lock_guard<std::mutex> lk(g_topCons.mx);
            g_topCons.data = std::move(next);
            g_topCons.lastFetchMs = now;
        }
        g_topCons.fetching.store(false);
        if (wnd && IsWindow(wnd)) PostMessageW(wnd, WM_NULL, 0, 0);
    }).detach();
}

inline void DrawTopConsumersCard(Ctx& c, const RECT& r, bool arabic, uint64_t ramTotal, uint64_t diskFree, uint64_t diskTotal,
                                 std::function<void()> onApps, std::function<void()> onStorage) {
    RefreshTopConsumersAsync(g_wnd, ramTotal);
    TopConsumersData d;
    {
        std::lock_guard<std::mutex> lk(g_topCons.mx);
        d = g_topCons.data;
    }
    Round(c.dc, r, c.S(22), col::panel, d.hungCount > 0 ? col::err : col::border);
    Text(c.dc, arabic ? L"أعلى المستهلكين والبرامج المعلّقة" : L"Top consumers & hung apps",
         RECT{r.left + c.S(16), r.top + c.S(10), r.right - c.S(16), r.top + c.S(32)}, c.u.f.btn, col::text, DT_VCENTER | DT_SINGLELINE);

    const int pad = c.S(14), gap = c.S(8), cols = (r.right - r.left) >= c.S(560) ? 4 : 2;
    const int cw = (r.right - r.left - 2 * pad - (cols - 1) * gap) / cols;
    const int ch = cols == 4 ? (r.bottom - r.top - c.S(46)) : (r.bottom - r.top - c.S(52)) / 2;
    const double diskUsedPct = diskTotal > 0 ? 100.0 * static_cast<double>(diskTotal - diskFree) / static_cast<double>(diskTotal) : -1.0;

    struct Tile { std::wstring label, name, val; COLORREF tone; std::function<void()> click; };
    const Tile tiles[4] = {
        {arabic ? L"أعلى رام" : L"Top RAM", d.ready ? d.topRamName : L"\x2026", d.ready ? d.topRamVal : L"\x2026", col::accent, onApps},
        {arabic ? L"أعلى نشاط" : L"Top Activity", d.ready ? d.topThreadName : L"\x2026", d.ready ? d.topThreadVal : L"\x2026", col::ok, onApps},
        {arabic ? L"القرص" : L"Disk Used", L"System C:", diskUsedPct >= 0 ? AnubisPercent(diskUsedPct) : L"—", diskUsedPct >= 90 ? col::err : diskUsedPct >= 80 ? col::warn : col::ok, onStorage},
        {arabic ? L"معلّق" : L"Hung Apps", d.hungCount > 0 ? d.hungDetail : (arabic ? L"لا يوجد" : L"None"), d.ready ? d.hungLabel : L"0", d.hungCount > 0 ? col::err : col::ok, onApps}
    };
    for (int i = 0; i < 4; ++i) {
        const int col = i % cols, row = i / cols;
        const RECT tr{r.left + pad + col * (cw + gap), r.top + c.S(38) + row * (ch + gap), r.left + pad + col * (cw + gap) + cw, r.top + c.S(38) + row * (ch + gap) + ch};
        const bool hov = c.Hover(tr);
        Round(c.dc, tr, c.S(12), hov ? col::accentDeep : col::panel2, hov ? tiles[i].tone : col::border);
        Text(c.dc, tiles[i].label, RECT{tr.left + c.S(10), tr.top + c.S(4), tr.right - c.S(10), tr.top + c.S(20)}, c.u.f.tiny, col::sub, DT_VCENTER | DT_SINGLELINE);
        Text(c.dc, tiles[i].name + L" · " + tiles[i].val, RECT{tr.left + c.S(10), tr.top + c.S(20), tr.right - c.S(10), tr.bottom - c.S(4)}, c.u.f.small, tiles[i].tone, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (tiles[i].click) c.Hit(tr, tiles[i].click);
    }
}

}  // namespace ak_ui
