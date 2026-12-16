#pragma once
#include <windows.h>
#include <algorithm>

namespace ak {

// Clamps a window rectangle so it remains completely inside `work` (available monitor work area)
// while respecting minimum dimensions when the work area itself is large enough.
inline RECT ClampWindowRectToWorkArea(RECT wr, const RECT& work, int minW, int minH) {
    const int workW = std::max(1, static_cast<int>(work.right - work.left));
    const int workH = std::max(1, static_cast<int>(work.bottom - work.top));
    int w = std::max(std::min(minW, workW), static_cast<int>(wr.right - wr.left));
    int h = std::max(std::min(minH, workH), static_cast<int>(wr.bottom - wr.top));
    w = std::min(w, workW);
    h = std::min(h, workH);

    int x = static_cast<int>(wr.left);
    int y = static_cast<int>(wr.top);
    if (x + w > work.right) x = work.right - w;
    if (y + h > work.bottom) y = work.bottom - h;
    if (x < work.left) x = work.left;
    if (y < work.top) y = work.top;
    return RECT{x, y, x + w, y + h};
}

}  // namespace ak
