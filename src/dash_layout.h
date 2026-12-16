// dash_layout.h - the Dashboard monitor cards: the order the person chose and how many columns really fit.
// Pure (no window, no settings file), so it is unit-tested.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace ak {

// "3,0,1" -> a full order of the ids 0..count-1: the listed ones first, each once; anything unknown is dropped and anything missing is appended.
inline std::vector<int> DashOrderParse(const std::wstring& text, int count) {
    std::vector<int> out;
    std::vector<bool> used(static_cast<size_t>(std::max(0, count)), false);
    int v = -1;
    auto take = [&] { if (v >= 0 && v < count && !used[v]) { used[v] = true; out.push_back(v); } v = -1; };
    for (wchar_t ch : text) {
        if (ch >= L'0' && ch <= L'9') v = std::min(100000, (v < 0 ? 0 : v * 10) + (ch - L'0'));
        else take();
    }
    take();
    for (int i = 0; i < count; ++i) if (!used[i]) out.push_back(i);
    return out;
}
inline std::wstring DashOrderText(const std::vector<int>& order) {
    std::wstring t;
    for (int id : order) { if (!t.empty()) t += L","; t += std::to_wstring(id); }
    return t;
}
// Moves `id` one place earlier (step -1) or later (+1) among the SHOWN cards (bit set in `shownMask`); hidden cards keep their slots.
inline std::vector<int> DashOrderMove(std::vector<int> order, int id, int step, int shownMask) {
    const int n = static_cast<int>(order.size());
    const auto it = std::find(order.begin(), order.end(), id);
    if (it == order.end() || (step != 1 && step != -1)) return order;
    const int from = static_cast<int>(it - order.begin());
    for (int to = from + step; to >= 0 && to < n; to += step)
        if (shownMask & (1 << order[to])) { std::swap(order[from], order[to]); break; }
    return order;
}
// The chosen column count, lowered until every card is at least `minW` wide.
inline int DashFitCols(int width, int gap, int minW, int wanted) {
    const int fit = (width + gap) / std::max(1, minW + gap);
    return std::max(1, std::min(wanted, fit));
}

// 3.3: the free grid. Every card has its own place and size on a 12-column grid (rows grow downwards) and may have its own look.
constexpr int kDashGridCols = 12, kDashMinW = 2, kDashMaxH = 6, kDashMinH = 2, kDashMaxRow = 200;
struct DashCard {
    int x = 0, y = -1, w = 3, h = 2;   // y < 0: not placed yet
    int look = -1, color = -1;         // -1: follow the choice made for all cards
    int tab = 0;                       // the tab of a tabbed look
};
inline DashCard DashClampCard(DashCard c) {
    c.w = std::clamp(c.w, kDashMinW, kDashGridCols); c.h = std::clamp(c.h, kDashMinH, kDashMaxH);
    c.x = std::clamp(c.x, 0, kDashGridCols - c.w); c.y = std::clamp(c.y, -1, kDashMaxRow);
    c.look = std::clamp(c.look, -1, 63); c.color = std::clamp(c.color, -1, 15); c.tab = std::clamp(c.tab, 0, 7);
    return c;
}
inline bool DashOverlap(const DashCard& a, const DashCard& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }
inline bool DashFree(const std::vector<DashCard>& placed, const DashCard& c) {
    for (const auto& p : placed) if (DashOverlap(p, c)) return false;
    return true;
}
// Moves `c` (keeping its size) to the first free place in reading order.
inline DashCard DashFirstFree(const std::vector<DashCard>& placed, DashCard c) {
    for (int y = 0; y <= kDashMaxRow * 2; ++y)
        for (int x = 0; x + c.w <= kDashGridCols; ++x) { c.x = x; c.y = y; if (DashFree(placed, c)) return c; }
    return c;
}
// Places the shown cards without overlap. The card `pinned` keeps exactly the place it was given (the one being dragged or resized);
// the others keep their column and move down only as far as needed. Gaps the person left stay.
inline std::vector<DashCard> DashArrange(std::vector<DashCard> cards, unsigned shownMask, int pinned = -1) {
    std::vector<int> ids;
    for (int i = 0; i < static_cast<int>(cards.size()); ++i) { cards[i] = DashClampCard(cards[i]); if (shownMask & (1u << i)) ids.push_back(i); }
    std::stable_sort(ids.begin(), ids.end(), [&](int a, int b) {
        const bool ua = cards[a].y < 0, ub = cards[b].y < 0;
        if (ua != ub) return ub;   // unplaced cards come last
        if (cards[a].y != cards[b].y) return cards[a].y < cards[b].y;
        return cards[a].x < cards[b].x;
    });
    std::vector<DashCard> placed;
    if (pinned >= 0 && pinned < static_cast<int>(cards.size()) && (shownMask & (1u << pinned))) {
        if (cards[pinned].y < 0) cards[pinned].y = 0;
        placed.push_back(cards[pinned]);
    }
    for (int id : ids) {
        if (id == pinned) continue;
        DashCard c = cards[id];
        if (c.y < 0) c = DashFirstFree(placed, c);
        else while (!DashFree(placed, c)) ++c.y;
        cards[id] = c;
        placed.push_back(c);
    }
    return cards;
}
inline int DashRows(const std::vector<DashCard>& cards, unsigned shownMask) {
    int rows = 0;
    for (int i = 0; i < static_cast<int>(cards.size()); ++i) if ((shownMask & (1u << i)) && cards[i].y >= 0) rows = std::max(rows, cards[i].y + cards[i].h);
    return rows;
}
// The shown cards in reading order (used by narrow windows and by Tidy up).
inline std::vector<int> DashReadingOrder(const std::vector<DashCard>& cards, unsigned shownMask) {
    std::vector<int> ids;
    for (int i = 0; i < static_cast<int>(cards.size()); ++i) if (shownMask & (1u << i)) ids.push_back(i);
    std::stable_sort(ids.begin(), ids.end(), [&](int a, int b) { return cards[a].y != cards[b].y ? cards[a].y < cards[b].y : cards[a].x < cards[b].x; });
    return ids;
}
// Flows the cards in `order` from the top with no overlaps, keeping their sizes.
inline std::vector<DashCard> DashFlow(std::vector<DashCard> cards, const std::vector<int>& order, unsigned shownMask) {
    std::vector<DashCard> placed;
    for (int id : order) {
        if (id < 0 || id >= static_cast<int>(cards.size()) || !(shownMask & (1u << id))) continue;
        cards[id] = DashFirstFree(placed, DashClampCard(cards[id]));
        placed.push_back(cards[id]);
    }
    return cards;
}
inline std::wstring DashCardsText(const std::vector<DashCard>& cards) {
    std::wstring t;
    for (const auto& c : cards) {
        for (int v : {c.x, c.y, c.w, c.h, c.look, c.color}) t += std::to_wstring(v) + L",";
        t += std::to_wstring(c.tab) + L";";
    }
    return t;
}
// false = the text is not a saved grid of `count` cards.
inline bool DashCardsParse(const std::wstring& text, int count, std::vector<DashCard>& out) {
    std::vector<DashCard> r;
    size_t at = 0;
    while (at < text.size()) {
        const size_t end = text.find(L';', at);
        if (end == std::wstring::npos) return false;
        int v[7]{}; int n = 0, cur = 0, sign = 1; bool any = false;
        for (size_t i = at; i <= end; ++i) {
            const wchar_t ch = i < end ? text[i] : L',';
            if (ch == L'-' && !any) sign = -1;
            else if (ch >= L'0' && ch <= L'9') { cur = std::min(100000, cur * 10 + (ch - L'0')); any = true; }
            else if (ch == L',') { if (!any || n >= 7) return false; v[n++] = sign * cur; cur = 0; sign = 1; any = false; }
            else return false;
        }
        if (n != 7) return false;
        DashCard c; c.x = v[0]; c.y = v[1]; c.w = v[2]; c.h = v[3]; c.look = v[4]; c.color = v[5]; c.tab = v[6];
        r.push_back(DashClampCard(c));
        at = end + 1;
    }
    if (static_cast<int>(r.size()) != count) return false;
    out = std::move(r);
    return true;
}

}  // namespace ak
