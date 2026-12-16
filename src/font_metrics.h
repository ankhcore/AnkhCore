#pragma once

#include <windows.h>
#include <algorithm>

namespace ak {

// Negative logical font height, scaled for the target window's DPI. A failed
// DPI lookup falls back to 96 so CreateFontW never silently selects defaults.
inline int ScaledFontHeight(int logicalPixels, int dpi) {
    const int px = std::max(1, logicalPixels);
    const int effectiveDpi = dpi > 0 ? dpi : 96;
    return -MulDiv(px, effectiveDpi, 96);
}

} // namespace ak
