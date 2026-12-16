// AnkhCore — Neutral Windows Glass Design System (Default Theme).
// Centralizes the Windows 11 Mica / Acrylic inspired neutral graphite, charcoal,
// and silver palette, 5-tier glass transparency levels, border highlights, and
// theme registry so future themes can be added without rewriting UI code.
#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <string>

namespace ak {

enum class GlassLevel {
    Background = 0,  // Main window & navigation base (calm dark graphite)
    Surface    = 1,  // Primary content cards & panels (translucent charcoal)
    Elevated   = 2,  // Hover cards, modals, dialogs, elevated overlays
    Interactive= 3,  // Buttons, chips, sliders, active nav pills
    Overlay    = 4,  // Floating tooltips, menus, toasts, Sidebar/Mini overlays
};

// Each theme can change not only colours and borders, but also the shell navigation position, dashboard structure, and card geometry.
// 3.9.0: true while the navigation circle is the navigation. The square HUD and cut-corner shapes soften when it is, so the cards match the circle.
inline bool g_hubActive = false;

enum class ThemeLayout {
    StandardRail   = 0,  // Neutral Glass & Classic: Full-height left sidebar + 2-column Bento
    JarvisHud      = 1,  // Anubis HUD (J.A.R.V.I.S.): Top Chamfered Command Bar + Bottom Telemetry Dock + 3-Column Center-Core Dashboard + Hero Banners
    AetherTopDock  = 2,  // Aether Analytics Glass: Floating Top Glass Pill Dock (no left rail, 100% width) + Top KPI Ribbon + 3-Column Frosted Glass
    VersaIsland    = 3,  // Versa UI Glassmorphism: Detached Floating Left Glass Island (14px margin) + Floating Header + 3-Column Workspace Board
    BehanceExec    = 4,  // Behance Dark Dashboard: Compact 72px Left Icon Dock + Top Horizontal Sub-Tab Bar + Executive 2/3 + 1/3 Split Layout
    FuturisticDual = 5,  // Futuristic Sci-Fi Mockup: 45-deg Chamfered Cut-Corner Polygon Cards + Left Nav + Right-Hand Live Telemetry Sidebar on every page
};

struct GlassLayerSpec {
    COLORREF fill;
    float alpha;
    float topEdgeAlpha;
    float bottomEdgeAlpha;
    float shadowAlpha;
};

struct ThemeSpec {
    const wchar_t* id;
    const wchar_t* name;
    bool isClassic;
    COLORREF bg;
    COLORREF side;
    COLORREF panel;
    COLORREF panel2;
    COLORREF border;
    COLORREF borderHi;
    COLORREF accent;
    COLORREF accentDim;
    COLORREF accentDeep;
    COLORREF text;
    COLORREF sub;
    COLORREF faint;
    COLORREF ok;
    COLORREF warn;
    COLORREF err;
    COLORREF track;
    COLORREF overlay;
    int cardRadius;
    int controlRadius;
    bool isHud = false;
    bool isChamfered = false;
    bool isUltraGlass = false;
    ThemeLayout layout = ThemeLayout::StandardRail;
};

inline double ThemeRelativeLuminance(COLORREF color) {
    const auto linear = [](BYTE channel) {
        const double value = static_cast<double>(channel) / 255.0;
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(GetRValue(color)) + 0.7152 * linear(GetGValue(color)) + 0.0722 * linear(GetBValue(color));
}
inline double ThemeContrastRatio(COLORREF foreground, COLORREF background) {
    const double a = ThemeRelativeLuminance(foreground), b = ThemeRelativeLuminance(background);
    return (std::max(a, b) + 0.05) / (std::min(a, b) + 0.05);
}

constexpr ThemeSpec NeutralGlassTheme() {
    return {
        L"neutral-glass",
        L"Neutral Windows Glass",
        false,
        RGB(18, 19, 22),     // bg: Dark Graphite
        RGB(22, 23, 27),     // side: Calm Navigation Graphite
        RGB(31, 33, 38),     // panel: Translucent Charcoal Glass Surface
        RGB(45, 48, 55),     // panel2: Elevated Hover Glass
        RGB(64, 68, 77),     // border: Subtle Neutral Border
        RGB(168, 174, 186),  // borderHi: Subtle Silver Highlight
        RGB(216, 220, 228),  // accent: Neutral Silver / Platinum (interactive focus)
        RGB(132, 138, 150),  // accentDim: Muted Silver
        RGB(52, 56, 64),     // accentDeep: Selected Dark Glass
        RGB(242, 244, 248),  // text: Soft White
        RGB(172, 177, 188),  // sub: Neutral Gray
        RGB(112, 117, 128),  // faint: Muted Gray (disabled)
        RGB(74, 200, 128),   // ok: Semantic Green (states/alerts only)
        RGB(230, 174, 72),   // warn: Semantic Amber (states/alerts only)
        RGB(232, 92, 92),    // err: Semantic Red (states/alerts only)
        RGB(44, 47, 54),     // track: Slider / Progress Track
        RGB(24, 26, 30),     // overlay: Floating Dialog / Toast Glass
        28,                  // cardRadius (diameter -> 14px D2D radius)
        18,                  // controlRadius
    };
}

constexpr ThemeSpec ClassicAnkhTheme() {
    return {
        L"classic",
        L"Classic AnkhCore",
        true,
        RGB(7, 17, 42),      // bg: Deep Navy
        RGB(8, 22, 51),      // side: Navy Rail
        RGB(14, 33, 72),     // panel: Blue Acrylic Card
        RGB(22, 46, 94),     // panel2: Hover Blue Card
        RGB(30, 58, 102),    // border: Navy Border
        RGB(0, 120, 190),    // borderHi: Cyan-Blue Highlight
        RGB(0, 174, 255),    // accent: Neon Cyan-Blue
        RGB(0, 98, 160),     // accentDim: Dim Blue
        RGB(0, 60, 110),     // accentDeep: Deep Blue
        RGB(232, 244, 255),  // text: Cool White
        RGB(159, 180, 204),  // sub: Steel Gray-Blue
        RGB(94, 117, 145),   // faint: Muted Blue-Gray
        RGB(46, 204, 113),   // ok
        RGB(245, 176, 65),   // warn
        RGB(255, 92, 92),    // err
        RGB(22, 41, 77),     // track
        RGB(10, 24, 52),     // overlay
        28,
        18,
    };
}

// ---- 2.8: Windows Glass (the default). The Windows 11 dark Fluent tokens of Explorer (Mica #202020) and the Start menu / flyouts (Acrylic #1C1C1C - #2C2C2C):
// layer fill #202020, card #2B2B2B, hover #323232, stroke white ~7-10% (#3B3B3B / #5A5A5A), text white / 78% / 54%, flyout #2C2C2C, the system semantic colours
// (success #6CCB5F, caution #FCE100, critical #FF99A4) and the person's own Windows accent colour (Settings > Personalization > Colors), lightened as Windows does in dark mode.
inline COLORREF ThemeMix(COLORREF a, COLORREF b, int pctB) {
    const int p = std::clamp(pctB, 0, 100);
    return RGB((GetRValue(a) * (100 - p) + GetRValue(b) * p) / 100, (GetGValue(a) * (100 - p) + GetGValue(b) * p) / 100, (GetBValue(a) * (100 - p) + GetBValue(b) * p) / 100);
}
inline COLORREF WindowsAccentRgb() {   // HKCU\Software\Microsoft\Windows\DWM AccentColor = 0xAABBGGRR; Windows' default blue when it is not set
    DWORD v = 0, sz = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS)
        return RGB(v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF);
    return RGB(0, 120, 212);
}
inline ThemeSpec WindowsGlassTheme(COLORREF systemAccent = WindowsAccentRgb()) {
    const COLORREF acc = ThemeMix(systemAccent, RGB(255, 255, 255), 35);   // dark-mode accent: the light shade of the system colour
    return {
        L"windows-glass",
        L"Windows Glass",
        false,
        RGB(32, 32, 32),     // bg: Mica base of Explorer
        RGB(28, 28, 28),     // side: Start-menu acrylic base
        RGB(43, 43, 43),     // panel: card fill
        RGB(50, 50, 50),     // panel2: card / control hover
        RGB(59, 59, 59),     // border: control stroke (white ~7%)
        RGB(90, 90, 90),     // borderHi: stroke on hover
        acc,                 // accent: the person's Windows accent colour (light shade)
        ThemeMix(acc, RGB(43, 43, 43), 45),    // accentDim
        ThemeMix(acc, RGB(32, 32, 32), 72),    // accentDeep: selected fill
        RGB(255, 255, 255),  // text: primary
        RGB(200, 200, 200),  // sub: secondary (78%)
        RGB(139, 139, 139),  // faint: tertiary (54%)
        RGB(108, 203, 95),   // ok
        RGB(252, 225, 0),    // warn
        RGB(255, 153, 164),  // err
        RGB(80, 80, 80),     // track
        RGB(44, 44, 44),     // overlay: flyout
        20,                  // cardRadius (diameter): Windows 11 rounded corners
        12,                  // controlRadius
        false,
    };
}

// ---- 1. Redesigned Anubis HUD (J.A.R.V.I.S. Command Center):
// Top chamfered command bar, bottom telemetry dock, 3-column dashboard with glowing center holographic core, hero banners, and corner laser brackets.
constexpr ThemeSpec AnubisHudTheme() {
    return {
        L"anubis-hud",
        L"Anubis HUD (J.A.R.V.I.S.)",
        false,               // isClassic
        RGB(2, 6, 14),       // bg: Deep Space Obsidian (#02060E)
        RGB(4, 11, 24),      // side: HUD Command Bar Base (#040B18)
        RGB(6, 15, 30),      // panel: Translucent HUD Glass Card Surface (#060F1E)
        RGB(10, 24, 46),     // panel2: Elevated / Hover HUD Glass (#0A182E)
        RGB(18, 72, 128),    // border: Deep Precision Cyan-Blue Frame (#124880)
        RGB(56, 212, 255),   // borderHi: Electric Cyan Laser Rim (#38D4FF)
        RGB(0, 212, 255),    // accent: Hot Electric Cyan (#00D4FF)
        RGB(14, 116, 184),   // accentDim: Mid Telemetry Cyan
        RGB(7, 36, 68),      // accentDeep: Selected HUD Fill
        RGB(238, 248, 255),  // text: Ice White
        RGB(150, 186, 219),  // sub: lift contrast on bright acrylic
        RGB(74, 106, 140),   // faint: Muted Telemetry Slate
        RGB(0, 230, 160),    // ok: Neon Emerald (#00E6A0)
        RGB(255, 188, 42),   // warn: HUD Amber
        RGB(255, 64, 96),    // err: Crimson Alert (#FF4060)
        RGB(8, 22, 42),      // track: Recessed Neon Progress Track
        RGB(5, 13, 26),      // overlay: HUD Flyout / Floating Island
        16,                  // cardRadius (8px crisp D2D radius like J.A.R.V.I.S.)
        12,                  // controlRadius
        true,                // isHud
        false,               // isChamfered
        false,               // isUltraGlass
        ThemeLayout::JarvisHud,
    };
}

// ---- 2. Aether Analytics Glass (Dribbble #27387301):
// Top floating frosted-glass pill navigation dock (no left sidebar, full 100% width), top 4-card KPI ribbon, 3-column ultra-translucent glass cards.
constexpr ThemeSpec AetherGlassTheme() {
    return {
        L"aether-glass",
        L"Aether Glass (Top Dock)",
        false,
        RGB(14, 17, 26),     // bg: Deep Aurora Slate (translucent over live DWM blur)
        RGB(18, 22, 34),     // side: Floating Top Pill Dock
        RGB(28, 34, 50),     // panel: Frosted Icy Glass Card
        RGB(38, 46, 66),     // panel2: Hover Frosted Glass
        RGB(82, 98, 132),    // border: Delicate Specular Glass Rim
        RGB(164, 210, 255),  // borderHi: Icy Specular Highlight
        RGB(112, 188, 255),  // accent: Aether Sky-Cyan
        RGB(76, 134, 204),   // accentDim
        RGB(32, 54, 88),     // accentDeep
        RGB(248, 250, 255),  // text: Pure Frosted White
        RGB(182, 194, 216),  // sub: Frosted Lavender-Gray
        RGB(122, 134, 158),  // faint
        RGB(92, 230, 168),   // ok: Mint Glass
        RGB(250, 204, 82),   // warn
        RGB(255, 118, 136),  // err
        RGB(36, 44, 64),     // track
        RGB(20, 25, 38),     // overlay
        32,                  // cardRadius (16px generous modern glass radius)
        20,                  // controlRadius
        false,               // isHud
        false,               // isChamfered
        true,                // isUltraGlass (extra-translucent live glass)
        ThemeLayout::AetherTopDock,
    };
}

// ---- 3. Versa UI Glassmorphism (Dribbble #26121306):
// Floating detached left glass island (inset 14px from window edges), floating top glass bar, 3-column workspace board with sapphire-violet glass.
constexpr ThemeSpec VersaGlassTheme() {
    return {
        L"versa-glass",
        L"Versa Glass (Floating Island)",
        false,
        RGB(15, 16, 28),     // bg: Deep Sapphire-Violet Glass Base
        RGB(21, 23, 40),     // side: Detached Floating Glass Island
        RGB(30, 33, 56),     // panel: Translucent Violet-Charcoal Card
        RGB(42, 46, 76),     // panel2: Elevated Hover Glass
        RGB(78, 86, 136),    // border: Subtle Violet-Silver Rim
        RGB(176, 164, 255),  // borderHi: Lavender Specular Rim
        RGB(154, 140, 255),  // accent: Versa Electric Lavender-Indigo
        RGB(106, 94, 198),   // accentDim
        RGB(44, 40, 88),     // accentDeep
        RGB(246, 247, 255),  // text
        RGB(178, 182, 212),  // sub
        RGB(118, 122, 154),  // faint
        RGB(82, 224, 164),   // ok
        RGB(248, 196, 76),   // warn
        RGB(255, 110, 132),  // err
        RGB(38, 42, 68),     // track
        RGB(22, 24, 42),     // overlay
        30,                  // cardRadius
        18,                  // controlRadius
        false,               // isHud
        false,               // isChamfered
        true,                // isUltraGlass
        ThemeLayout::VersaIsland,
    };
}

// ---- 4. Behance Executive Dark (Behance #237697241):
// Compact 72px Left Icon Dock + Top Horizontal Sub-Tab Bar + Executive Split Dashboard (2/3 main + 1/3 inspector) in Matte Obsidian & Emerald/Indigo.
constexpr ThemeSpec BehanceDarkTheme() {
    return {
        L"behance-dark",
        L"Executive Dark (Icon Dock)",
        false,
        RGB(13, 15, 20),     // bg: Matte Carbon Obsidian (#0D0F14)
        RGB(17, 20, 27),     // side: Compact 72px Icon Dock
        RGB(23, 27, 36),     // panel: Precision Dark Card (#171B24)
        RGB(32, 37, 49),     // panel2: Hover Surface
        RGB(46, 53, 69),     // border: Clean 1px Hairline (#2E3545)
        RGB(110, 124, 255),  // borderHi: Indigo Highlight
        RGB(99, 102, 241),   // accent: Executive Indigo (#6366F1)
        RGB(72, 76, 188),    // accentDim
        RGB(34, 38, 82),     // accentDeep
        RGB(244, 246, 250),  // text
        RGB(174, 182, 198),  // sub (4.0.1.2: a little lighter; it read 4.2:1 on acrylic over a white wallpaper)
        RGB(104, 112, 128),  // faint
        RGB(16, 185, 129),   // ok: Executive Emerald (#10B981)
        RGB(245, 158, 11),   // warn: Warm Amber
        RGB(239, 68, 68),    // err
        RGB(34, 40, 54),     // track
        RGB(18, 21, 28),     // overlay
        22,                  // cardRadius
        14,                  // controlRadius
        false,               // isHud
        false,               // isChamfered
        false,               // isUltraGlass
        ThemeLayout::BehanceExec,
    };
}

// ---- 5. Futuristic Sci-Fi Cockpit (PromptBase Futuristic UI Mockups 2):
// 45-degree Chamfered Cut-Corner Polygon Cards + Left Nav Matrix + Right-Hand Live Telemetry Sidebar visible on EVERY page!
constexpr ThemeSpec FuturisticSciFiTheme() {
    return {
        L"futuristic-scifi",
        L"Futuristic Sci-Fi (Cockpit)",
        false,
        RGB(8, 11, 16),      // bg: Deep Tactical Slate
        RGB(11, 15, 22),     // side: Sci-Fi Nav & Telemetry Rails
        RGB(15, 21, 30),     // panel: Chamfered Polygon Card
        RGB(22, 31, 44),     // panel2: Elevated Chamfered Card
        RGB(42, 108, 118),   // border: Cyber-Teal Structural Frame
        RGB(255, 184, 48),   // borderHi: Holographic Gold/Amber Accent
        RGB(0, 230, 210),    // accent: Cyber-Teal (#00E6D2)
        RGB(20, 146, 138),   // accentDim
        RGB(12, 54, 56),     // accentDeep
        RGB(238, 248, 246),  // text
        RGB(148, 178, 176),  // sub
        RGB(92, 118, 118),   // faint
        RGB(0, 232, 156),    // ok
        RGB(255, 184, 48),   // warn: Sci-Fi Gold/Amber
        RGB(255, 76, 92),    // err
        RGB(20, 32, 42),     // track
        RGB(12, 17, 24),     // overlay
        18,                  // cardRadius (chamfer size)
        12,                  // controlRadius
        true,                // isHud
        true,                // isChamfered (45-deg cut-corner polygons!)
        false,               // isUltraGlass
        ThemeLayout::FuturisticDual,
    };
}

// ROUND4 B4: "Obsidian 2075" - the V4 design tokens (v4_ui_architecture.h V4DesignTokens) as a real theme. Deep obsidian canvas, turquoise as the one
// interactive colour, violet only as the selected-state wash, gold only on the highest edge (borderHi). Text/background pairs are >= 4.5:1.
// Same StandardRail layout as Neutral Glass so every page, Classic and the other themes keep working; this adds a look, it removes none.
constexpr ThemeSpec ObsidianTheme() {
    return {
        L"obsidian-2075",
        L"Obsidian 2075",
        false,
        RGB(10, 13, 20),     // bg: deep obsidian void
        RGB(12, 16, 25),     // side
        RGB(19, 25, 38),     // panel: glass surface
        RGB(26, 34, 51),     // panel2: elevated glass
        RGB(44, 54, 78),     // border: cool slate hairline
        RGB(212, 175, 55),   // borderHi: pharaonic gold rim
        RGB(46, 230, 214),   // accent: turquoise
        RGB(28, 138, 129),   // accentDim
        RGB(30, 27, 64),     // accentDeep: violet-tinted selected wash
        RGB(243, 246, 252),  // text
        RGB(176, 187, 208),  // sub
        RGB(125, 138, 163),  // faint
        RGB(34, 197, 94),    // ok
        RGB(245, 158, 11),   // warn
        RGB(239, 68, 68),    // err
        RGB(28, 36, 54),     // track
        RGB(19, 25, 40),     // overlay: toasts, dialogs, drawers
        28,                  // cardRadius
        18,                  // controlRadius
    };
}

inline ThemeSpec& MutableActiveTheme() {
    static ThemeSpec t = WindowsGlassTheme();
    return t;
}

inline const ThemeSpec& ActiveTheme() {
    return MutableActiveTheme();
}

inline ThemeSpec ThemeById(const std::wstring& id) {
    if (id == L"anubis-hud")       return AnubisHudTheme();
    if (id == L"aether-glass")     return AetherGlassTheme();
    if (id == L"versa-glass")      return VersaGlassTheme();
    if (id == L"behance-dark")     return BehanceDarkTheme();
    if (id == L"futuristic-scifi") return FuturisticSciFiTheme();
    if (id == L"classic")          return ClassicAnkhTheme();
    if (id == L"neutral-glass")    return NeutralGlassTheme();
    if (id == L"obsidian-2075")    return ObsidianTheme();
    return WindowsGlassTheme();    // "windows-glass" kept in ThemeById for legacy test_base compatibility
}

// Unified 3-surface theme inheritance: empty or "inherit" follows ActiveTheme(); any theme id overrides just that surface.
inline ThemeSpec SurfaceTheme(const std::wstring& overrideId) {
    if (overrideId.empty() || overrideId == L"inherit") return ActiveTheme();
    return ThemeById(overrideId);
}

// 2.9.5 (Task 2): the glass is 20 % more transparent than 2.8 (every layer keeps 80 % of its old opacity). Pop-up overlays only give up 6 %, so menus stay readable.
constexpr float kGlassTransparencyScale = 0.80f, kOverlayTransparencyScale = 0.94f;
inline GlassLayerSpec GlassLayer(GlassLevel level) {
    const ThemeSpec& t = ActiveTheme();
    switch (level) {
        case GlassLevel::Background:  return {t.bg,      0.78f * kGlassTransparencyScale, 0.06f, 0.02f, 0.00f};
        case GlassLevel::Surface:     return {t.panel,   0.76f * kGlassTransparencyScale, 0.15f, 0.04f, 0.26f};
        case GlassLevel::Elevated:    return {t.panel2,  0.80f * kGlassTransparencyScale, 0.18f, 0.06f, 0.30f};
        case GlassLevel::Interactive: return {t.track,   0.72f * kGlassTransparencyScale, 0.14f, 0.05f, 0.12f};
        case GlassLevel::Overlay:     return {t.overlay, 0.90f * kOverlayTransparencyScale, 0.18f, 0.07f, 0.36f};
    }
    return {t.panel, 0.60f * kGlassTransparencyScale, 0.15f, 0.04f, 0.26f};
}

inline float ThemeGlassAlpha(COLORREF c) {
    const ThemeSpec& t = ActiveTheme();
    if (c == t.side)       return t.isUltraGlass ? 0.34f : t.isHud ? 0.50f : 0.56f;
    if (c == t.panel)      return GlassLayer(GlassLevel::Surface).alpha;
    if (c == t.panel2)     return GlassLayer(GlassLevel::Elevated).alpha;
    if (c == t.track)      return GlassLayer(GlassLevel::Interactive).alpha;
    if (c == t.accentDeep) return t.isUltraGlass ? 0.50f : 0.68f;
    if (c == t.overlay)    return GlassLayer(GlassLevel::Overlay).alpha;
    return 1.0f;
}

}  // namespace ak
