// v4_ui_architecture.h - ANKHCORE V4 UI/UX EVOLUTION (Items 01-50) pure Win32-ready models & 2075 design tokens.
// Preserves AnkhCore identity (Dark Obsidian, Turquoise/Violet ambient glow, Glassmorphism, Gold edges) + Modern/Classic profiles.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ak::v4 {

// ================================================================
// 01-10: LAYOUT & NAVIGATION
// ================================================================
struct AdaptiveSidebarState {
    bool collapsed = false;
    int expandedWidthPx = 236;
    int collapsedWidthPx = 64;
    int minWidthPx = 180;
    int maxWidthPx = 320;

    int CurrentWidth() const { return collapsed ? collapsedWidthPx : expandedWidthPx; }
    void SetExpandedWidth(int w) { expandedWidthPx = std::clamp(w, minWidthPx, maxWidthPx); }
    void ToggleCollapse() { collapsed = !collapsed; }
};

struct BreadcrumbNode {
    int pageId = -1;
    std::wstring labelEn;
    std::wstring labelAr;
};

struct NavMemoryEntry {
    int pageId = 0;
    int scrollY = 0;
    std::wstring activeFilter;
    std::wstring activeQuery;
};

class NavigationMemory {
public:
    void PushVisit(int pageId, const std::wstring& labelEn, const std::wstring& labelAr, size_t maxRecent = 6) {
        if (!history_.empty() && history_.back() == pageId) return;
        history_.push_back(pageId);
        if (history_.size() > 32) history_.erase(history_.begin());

        recent_.erase(std::remove_if(recent_.begin(), recent_.end(),
            [pageId](const BreadcrumbNode& n) { return n.pageId == pageId; }), recent_.end());
        recent_.insert(recent_.begin(), {pageId, labelEn, labelAr});
        if (recent_.size() > maxRecent) recent_.resize(maxRecent);
    }
    void SavePageState(int pageId, int scrollY, const std::wstring& filter, const std::wstring& query) {
        states_[pageId] = {pageId, scrollY, filter, query};
    }
    bool RestorePageState(int pageId, NavMemoryEntry& out) const {
        auto it = states_.find(pageId);
        if (it == states_.end()) return false;
        out = it->second;
        return true;
    }
    bool CanGoBack() const { return history_.size() > 1; }
    int PopBack() {
        if (!CanGoBack()) return history_.empty() ? 0 : history_.back();
        history_.pop_back();
        return history_.back();
    }
    const std::vector<BreadcrumbNode>& RecentlyVisited() const { return recent_; }

private:
    std::vector<int> history_;
    std::vector<BreadcrumbNode> recent_;
    std::map<int, NavMemoryEntry> states_;
};

// ================================================================
// 11-20: SHORTCUTS, KEYBOARD NAV & QUICK WORKSPACE
// ================================================================
struct QuickWorkspaceSlot {
    std::wstring id;
    std::wstring titleEn;
    std::wstring titleAr;
    std::wstring commandId;  // maps to cmd_palette / eng_actions
    bool pinned = true;
};

struct KeyboardNavCursor {
    int focusedIndex = 0;
    int itemCount = 0;
    int columns = 1;

    void MoveNext() { if (itemCount > 0) focusedIndex = (focusedIndex + 1) % itemCount; }
    void MovePrev() { if (itemCount > 0) focusedIndex = (focusedIndex - 1 + itemCount) % itemCount; }
    void MoveDown() { if (itemCount > 0) focusedIndex = std::min(itemCount - 1, focusedIndex + std::max(1, columns)); }
    void MoveUp()   { if (itemCount > 0) focusedIndex = std::max(0, focusedIndex - std::max(1, columns)); }
};

// ================================================================
// 21-30: PERFORMANCE & SMOOTHNESS (Win32 Viewport Culling & Caching)
// ================================================================
struct ViewportRange {
    int firstVisible = 0;
    int lastVisible = 0;   // inclusive
};

// Win32 Virtualized List equivalent: only render cards intersecting [scrollY, scrollY + viewportH] + 1 overscan row
inline ViewportRange ComputeViewportCullRange(int totalItems, int columns, int rowHeightPx, int scrollY, int viewportH) {
    if (totalItems <= 0 || rowHeightPx <= 0 || columns <= 0) return {0, -1};
    const int firstRow = std::max(0, (scrollY / rowHeightPx) - 1);
    const int lastRow = ((scrollY + std::max(1, viewportH)) / rowHeightPx) + 1;
    const int firstIdx = std::min(totalItems - 1, firstRow * columns);
    const int lastIdx = std::min(totalItems - 1, (lastRow + 1) * columns - 1);
    return {firstIdx, lastIdx};
}

template <typename T>
class SmartTtlCache {
public:
    void Put(const std::wstring& key, const T& val, uint64_t nowMs, uint64_t ttlMs = 5000) {
        entries_[key] = {val, nowMs + ttlMs};
    }
    bool Get(const std::wstring& key, uint64_t nowMs, T& out) const {
        auto it = entries_.find(key);
        if (it == entries_.end() || nowMs > it->second.expiresAtMs) return false;
        out = it->second.value;
        return true;
    }
    void Invalidate(const std::wstring& key) { entries_.erase(key); }
    void Clear() { entries_.clear(); }

private:
    struct Entry { T value; uint64_t expiresAtMs = 0; };
    std::map<std::wstring, Entry> entries_;
};

// Motion budget: clamps frame delta & respects reducedMotion so animations stay smooth without CPU/GPU spikes
inline float ComputeBudgetedProgress(float current, float target, float dtMs, float speedPerSec, bool reducedMotion) {
    if (reducedMotion) return target;
    const float clampedDt = std::clamp(dtMs, 0.0f, 33.3f) / 1000.0f;  // cap at 30fps step
    const float step = speedPerSec * clampedDt;
    if (current < target) return std::min(target, current + step);
    if (current > target) return std::max(target, current - step);
    return target;
}

// ================================================================
// 31-40: 2075 VISUAL DESIGN & AESTHETICS TOKENS (AnkhCore Identity)
// ================================================================
struct V4DesignTokens {
    // Core Obsidian & Glass surfaces (0xAARRGGBB)
    uint32_t bgVoid          = 0xFF0A0D14;  // Deep obsidian canvas
    uint32_t bgGlassSurface  = 0xCC131926;  // Translucent card layer (80% alpha)
    uint32_t bgGlassElevated = 0xE01A2233;  // Side drawer / modal / toast
    // Identity Accents
    uint32_t accentTurquoise = 0xFF2EE6D6;  // Primary interactive cyan-turquoise
    uint32_t accentViolet    = 0xFF8B5CF6;  // Secondary nebula violet
    uint32_t accentGold      = 0xFFD4AF37;  // Pharaonic AnkhCore gold rim
    // Contrast-safe Typography (WCAG AA >= 4.5:1 on bgGlassSurface)
    uint32_t textPrimary     = 0xFFF3F6FC;
    uint32_t textSecondary   = 0xFFB0BBD0;
    uint32_t textMuted       = 0xFF7D8AA3;
    // Semantic Status
    uint32_t statusOk        = 0xFF22C55E;
    uint32_t statusWarn      = 0xFFF59E0B;
    uint32_t statusErr       = 0xFFEF4444;
    // Spatial Geometry & Motion (2075 disciplined hierarchy)
    int radiusCardPx         = 14;
    int radiusPillPx         = 999;
    int spacingUnitPx        = 8;
    float maxAmbientGlow     = 0.38f;       // Clamped so lighting serves content, never competes
    int transitionFastMs     = 140;
    int transitionDrawerMs   = 220;
};

// ================================================================
// 41-50: FLEXIBILITY, MODULAR DASHBOARD & PERSONALIZATION
// ================================================================
struct DashboardWidgetSlot {
    std::wstring widgetId;
    std::wstring titleEn;
    std::wstring titleAr;
    bool visible = true;
    int order = 0;
    int colSpan = 1;  // 1 or 2
};

class ModularDashboardLayout {
public:
    void SetWidgets(std::vector<DashboardWidgetSlot> w) { widgets_ = std::move(w); NormalizeOrder(); }
    const std::vector<DashboardWidgetSlot>& Widgets() const { return widgets_; }

    bool MoveWidget(const std::wstring& id, int newIndex) {
        int cur = -1;
        for (size_t i = 0; i < widgets_.size(); ++i) if (widgets_[i].widgetId == id) { cur = static_cast<int>(i); break; }
        if (cur < 0 || newIndex < 0 || newIndex >= static_cast<int>(widgets_.size()) || cur == newIndex) return false;
        auto item = widgets_[static_cast<size_t>(cur)];
        widgets_.erase(widgets_.begin() + cur);
        widgets_.insert(widgets_.begin() + newIndex, item);
        NormalizeOrder();
        return true;
    }
    bool SetWidgetVisible(const std::wstring& id, bool vis) {
        for (auto& w : widgets_) if (w.widgetId == id) { w.visible = vis; return true; }
        return false;
    }

private:
    void NormalizeOrder() {
        for (size_t i = 0; i < widgets_.size(); ++i) widgets_[i].order = static_cast<int>(i);
    }
    std::vector<DashboardWidgetSlot> widgets_;
};

struct AppearanceProfile {
    std::wstring name;
    bool isClassicMode = false;   // Modern vs Classic independent settings
    int blurStrength = 2;         // 0=off, 1=light, 2=full glass
    float transparency = 0.85f;
    float glowIntensity = 0.35f;
    float fontScale = 1.0f;       // Accessibility: 1.0 .. 1.35
    bool highContrast = false;
    bool reducedMotion = false;
};

inline AppearanceProfile MakeClampedProfile(AppearanceProfile p) {
    p.blurStrength = std::clamp(p.blurStrength, 0, 2);
    p.transparency = std::clamp(p.transparency, 0.30f, 1.0f);
    p.glowIntensity = std::clamp(p.glowIntensity, 0.0f, 0.45f);
    p.fontScale = std::clamp(p.fontScale, 0.90f, 1.35f);
    return p;
}

}  // namespace ak::v4
