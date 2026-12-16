// AnkhCore Quick Orbit — pure radial geometry, angular sector hit-testing, and multi-monitor clamping.
// Unit-tested in tests/test_base.cpp.
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include <windows.h>

namespace ak {

constexpr float kOrbitPi = 3.14159265358979323846f;

struct OrbitSlotPos {
    float x = 0.f;
    float y = 0.f;
    float angleRad = 0.f;
};

// Computes item centers around (cx, cy), starting at top (-pi/2) and going clockwise.
inline std::vector<OrbitSlotPos> OrbitComputeSlots(float cx, float cy, int count, float radius, float animScale = 1.f, float extraRotRad = 0.f) {
    std::vector<OrbitSlotPos> out;
    if (count <= 0) return out;
    out.reserve(count);
    const float step = (2.f * kOrbitPi) / static_cast<float>(count);
    const float r = radius * animScale;
    for (int i = 0; i < count; ++i) {
        const float ang = -kOrbitPi * 0.5f + step * static_cast<float>(i) + extraRotRad;
        out.push_back({cx + std::cos(ang) * r, cy + std::sin(ang) * r, ang});
    }
    return out;
}

// Angular sector hit-testing with central deadzone. Returns -1 if in deadzone or beyond maxRadius.
inline int OrbitHitTestSector(float px, float py, float cx, float cy, int count, float deadzone, float maxRadius) {
    if (count <= 0) return -1;
    const float dx = px - cx;
    const float dy = py - cy;
    const float dist = std::sqrt(dx * dx + dy * dy);
    if (dist < deadzone || dist > maxRadius) return -1;

    const float step = (2.f * kOrbitPi) / static_cast<float>(count);
    // Shift angle so slice 0 is centered at -pi/2 (top)
    float ang = std::atan2(dy, dx) + kOrbitPi * 0.5f + step * 0.5f;
    while (ang < 0.f) ang += 2.f * kOrbitPi;
    while (ang >= 2.f * kOrbitPi) ang -= 2.f * kOrbitPi;
    int idx = static_cast<int>(ang / step);
    if (idx < 0) idx = 0;
    if (idx >= count) idx = count - 1;
    return idx;
}

// Clamps the square overlay window of size `winSize` inside `bounds` (monitor work area),
// returning the window top-left position and keeping the ring inside screen edges.
struct OrbitPlacement {
    int winX = 0;
    int winY = 0;
    float centerX = 0.f;
    float centerY = 0.f;
};

inline OrbitPlacement OrbitClampPlacement(POINT cursor, int winSize, const RECT& bounds, bool clamp) {
    int wx = cursor.x - winSize / 2;
    int wy = cursor.y - winSize / 2;
    if (clamp) {
        const int maxX = bounds.right - winSize;
        const int maxY = bounds.bottom - winSize;
        if (maxX >= bounds.left) wx = std::clamp(wx, static_cast<int>(bounds.left), maxX);
        if (maxY >= bounds.top) wy = std::clamp(wy, static_cast<int>(bounds.top), maxY);
    }
    return {wx, wy, static_cast<float>(winSize) * 0.5f, static_cast<float>(winSize) * 0.5f};
}

}  // namespace ak
