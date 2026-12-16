// hub_layout.h - 3.3: the geometry and the saved lists of the navigation circle. Pure, so it is unit-tested.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace ak {

enum class HubPos { Bottom = 0, Top = 1, Side = 2, Free = 3 };   // Free: wherever the person dragged it

// "4,0,2" -> {4,0,2}: only valid ids, each once, in the saved order (nothing is added).
inline std::vector<int> HubListParse(const std::wstring& text, int count, size_t maxItems = 64) {
    std::vector<int> out;
    int v = -1;
    auto take = [&] { if (v >= 0 && v < count && out.size() < maxItems && std::find(out.begin(), out.end(), v) == out.end()) out.push_back(v); v = -1; };
    for (wchar_t ch : text) {
        if (ch >= L'0' && ch <= L'9') v = std::min(100000, (v < 0 ? 0 : v * 10) + (ch - L'0'));
        else take();
    }
    take();
    return out;
}
inline std::wstring HubListText(const std::vector<int>& list) {
    std::wstring t;
    for (int i : list) { if (!t.empty()) t += L","; t += std::to_wstring(i); }
    return t;
}
// Adds the id at the end, or removes it. `minItems` is never undercut and `maxItems` never exceeded.
inline std::vector<int> HubListToggle(std::vector<int> list, int id, size_t minItems, size_t maxItems) {
    const auto it = std::find(list.begin(), list.end(), id);
    if (it != list.end()) { if (list.size() > minItems) list.erase(it); }
    else if (list.size() < maxItems) list.push_back(id);
    return list;
}
// Screen degrees (0 = right, clockwise) of item i of n: an arc above the circle, below it, or to its right.
inline double HubAngle(HubPos pos, int i, int n) {
    const double from = pos == HubPos::Bottom ? 186.0 : pos == HubPos::Top ? 174.0 : -86.0;
    const double to = pos == HubPos::Bottom ? 354.0 : pos == HubPos::Top ? 6.0 : 86.0;
    return n <= 1 ? (from + to) / 2 : from + (to - from) * i / (n - 1);
}
struct HubPoint { int x = 0, y = 0; };
// Where menu button i of n goes when the circle can be anywhere in a w x h window whose top `head` pixels are the title bar.
// With room all around: a full ring from the top. Near an edge or a corner a ring would crowd, so the buttons form a tidy
// grid beside the circle (or above / below it), always inside the window. `clear` is the distance kept from the circle.
inline HubPoint HubFreePoint(HubPoint hub, int w, int h, int head, int radius, int clear, int itemSize, int i, int n) {
    const double pi = 3.14159265358979;
    const int need = radius + itemSize;
    if (hub.x >= need && hub.x <= w - need && hub.y >= head + need && hub.y <= h - need) {
        const double a = (-90.0 + 360.0 * i / std::max(1, n)) * pi / 180.0;
        return {hub.x + static_cast<int>(std::cos(a) * radius), hub.y + static_cast<int>(std::sin(a) * radius)};
    }
    const int cw = itemSize * 7 / 4, rh = itemSize * 4 / 3;
    const int cols = std::max(1, std::min(n > 8 ? 4 : 3, w / cw)), rows = (n + cols - 1) / cols;
    const int bw = cols * cw, bh = rows * rh;
    const bool leftSide = hub.x < w / 3, rightSide = hub.x > w * 2 / 3;
    int left = leftSide ? hub.x + clear : rightSide ? hub.x - clear - bw : hub.x - bw / 2;
    int top = (leftSide || rightSide) ? hub.y - bh / 2 : (hub.y > h / 2 ? hub.y - clear - bh : hub.y + clear);
    left = std::max(0, std::min(left, w - bw));
    top = std::max(head, std::min(top, h - bh));
    return {left + (i % cols) * cw + cw / 2, top + (i / cols) * rh + rh / 2 - itemSize / 8};
}

// The pages of one section, as a block of pills clear of the section arc: rows of up to `perRow` above / below the arc, or one column beside it.
inline std::vector<HubPoint> HubPagePlaces(HubPos pos, int n, HubPoint hub, int radius, int width, int pillW, int rowH, int clearance) {
    std::vector<HubPoint> out;
    if (n <= 0) return out;
    if (pos == HubPos::Side) {
        const int x = std::min(width - pillW / 2 - 8, hub.x + radius + clearance + pillW / 2);
        for (int k = 0; k < n; ++k) out.push_back({x, hub.y + static_cast<int>((k - (n - 1) / 2.0) * rowH)});
        return out;
    }
    const int perRow = std::max(1, std::min(4, (width - 16) / std::max(1, pillW + 8)));
    const int rows = (n + perRow - 1) / perRow;
    for (int k = 0; k < n; ++k) {
        const int row = k / perRow, inRow = std::min(perRow, n - row * perRow);
        const int x = width / 2 + static_cast<int>(((k % perRow) - (inRow - 1) / 2.0) * (pillW + 8));
        const int y = pos == HubPos::Bottom ? hub.y - radius - clearance - (rows - 1 - row) * rowH : hub.y + radius + clearance + row * rowH;
        out.push_back({x, y});
    }
    return out;
}
// Which of `n` equal ring segments (starting at the top, clockwise) the point is on; -1 when it is not on the ring band.
inline int HubRingHit(int dx, int dy, int inner, int outer, int n) {
    const double d = std::sqrt(static_cast<double>(dx) * dx + static_cast<double>(dy) * dy);
    if (n <= 0 || d < inner || d > outer) return -1;
    double a = std::atan2(static_cast<double>(dy), static_cast<double>(dx)) * 180.0 / 3.14159265358979 + 90.0;
    if (a < 0 && a > -1e-6) a = 0;   // straight up is the start of the first segment, not the end of the last
    if (a < 0) a += 360.0;
    return std::min(n - 1, static_cast<int>(a / (360.0 / n)));
}

}  // namespace ak
