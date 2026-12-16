// AnkhCore — UI kit shared by the setup and the control center: neon-blue
// palette, fonts, GDI drawing helpers, WIC images, the animated logo
// (tint, glow, pulse, glitch) and immediate-mode widgets.
#pragma once
#include "base.h"
#include "gfx.h"
#include "anim.h"
#include "op_progress.h"
#include "brand_logo.h"
#include "theme.h"
#include "aging_cache.h"
#include "font_metrics.h"
#include "ui_ar.h"

namespace ak {

// ---------------------------------------------------------------- palette (Dual Theme System: Neutral Windows Glass [default] + Classic AnkhCore)
namespace col {
inline const ThemeSpec kT0 = WindowsGlassTheme();
inline COLORREF bg = kT0.bg, side = kT0.side, panel = kT0.panel, panel2 = kT0.panel2,
                border = kT0.border, borderHi = kT0.borderHi, accent = kT0.accent, accentDim = kT0.accentDim,
                accentDeep = kT0.accentDeep, text = kT0.text, sub = kT0.sub, faint = kT0.faint,
                ok = kT0.ok, warn = kT0.warn, err = kT0.err, track = kT0.track, overlay = kT0.overlay;
}
inline void ApplyTheme(const std::wstring& id) {
    const ThemeSpec t = ThemeById(id);
    MutableActiveTheme() = t;
    col::bg = t.bg; col::side = t.side; col::panel = t.panel; col::panel2 = t.panel2;
    col::border = t.border; col::borderHi = t.borderHi; col::accent = t.accent; col::accentDim = t.accentDim;
    col::accentDeep = t.accentDeep; col::text = t.text; col::sub = t.sub; col::faint = t.faint;
    col::ok = t.ok; col::warn = t.warn; col::err = t.err; col::track = t.track; col::overlay = t.overlay;
}

struct Fonts { HFONT title, h1, h2, text, small, tiny, btn, icon, iconBig; };
inline bool FontInstalled(const wchar_t* face) {
    HDC d = GetDC(nullptr); LOGFONTW lf{}; lf.lfCharSet = DEFAULT_CHARSET; wcsncpy_s(lf.lfFaceName, face, _TRUNCATE);
    bool found = false;
    EnumFontFamiliesExW(d, &lf, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) -> int { *reinterpret_cast<bool*>(p) = true; return 0; }, reinterpret_cast<LPARAM>(&found), 0);
    ReleaseDC(nullptr, d);
    return found;
}
inline bool& LegacyFontsForced() { static bool v = false; return v; }   // test build: exercises the Windows 10 font path
inline bool HasVariableTextFont() { static const bool installed = FontInstalled(L"Segoe UI Variable Text"); return installed; }
inline bool HasFluentIconFont() { static const bool installed = FontInstalled(L"Segoe Fluent Icons"); return installed; }
inline const wchar_t* GlyphMemory() { return HasFluentIconFont() && !LegacyFontsForced() ? L"\xEEA0" : L"\xE950"; }   // not in Segoe MDL2
inline int g_uiFontScalePct = 100;   // V4-6: user-adjustable font scale (90..125%)
inline Fonts MakeFonts(int dpi) {
    const bool variable = !LegacyFontsForced() && HasVariableTextFont(), fluent = !LegacyFontsForced() && HasFluentIconFont();
    const wchar_t* display = variable ? L"Segoe UI Variable Display" : L"Segoe UI", *body = variable ? L"Segoe UI Variable Text" : L"Segoe UI", *icons = fluent ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
    const int sc = std::clamp(g_uiFontScalePct, 90, 125);
    auto f = [&](int px, int w, const wchar_t* face) {
        const int spx = std::max(9, px * sc / 100);
        return CreateFontW(ScaledFontHeight(spx, dpi), 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
    };
    return {f(28, FW_SEMIBOLD, display), f(26, FW_SEMIBOLD, display), f(16, FW_SEMIBOLD, display), f(13, FW_NORMAL, body),
            f(12, FW_NORMAL, body), f(11, FW_NORMAL, body), f(13, FW_SEMIBOLD, body),
            f(16, FW_NORMAL, icons), f(22, FW_NORMAL, icons)};
}

inline COLORREF Mix(COLORREF a, COLORREF b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    return RGB(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t, GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t,
               GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t);
}
inline void FillRect2(Dc dc, const RECT& r, COLORREF c) {
    if (dc.d2d()) { dc.d->dc->FillRectangle(D2DRect(r), dc.d->Brush(c)); return; }
    HBRUSH b = CreateSolidBrush(c); FillRect(dc.hdc, &r, b); DeleteObject(b);
}
// vertical gradient fill (top -> bottom)
inline void VGrad(Dc dc, const RECT& r, COLORREF top, COLORREF bot) {
    if (dc.d2d()) {
        const auto t = D2D1::Point2F(static_cast<float>(r.left), static_cast<float>(r.top)), b = D2D1::Point2F(static_cast<float>(r.left), static_cast<float>(r.bottom));
        if (auto* g = dc.d->Gradient(top, 1.f, bot, 1.f, t, b)) dc.d->dc->FillRectangle(D2DRect(r), g);
        return;
    }
    TRIVERTEX v[2] = {
        { r.left,  r.top,    (USHORT)(GetRValue(top) << 8), (USHORT)(GetGValue(top) << 8), (USHORT)(GetBValue(top) << 8), 0 },
        { r.right, r.bottom, (USHORT)(GetRValue(bot) << 8), (USHORT)(GetGValue(bot) << 8), (USHORT)(GetBValue(bot) << 8), 0 }
    };
    GRADIENT_RECT gr = { 0, 1 };
    GradientFill(dc.hdc, v, 2, &gr, 1, GRADIENT_FILL_RECT_V);
}
// How see-through a palette surface is on the glass renderer (GDI has no alpha, so it stays opaque there).
inline float GlassAlpha(COLORREF c) { return ThemeGlassAlpha(c); }
inline void FillGlass(Dc dc, const RECT& r, COLORREF c, float alpha) {
    if (dc.d2d()) dc.d->dc->FillRectangle(D2DRect(r), dc.d->Brush(c, alpha)); else FillRect2(dc, r, c);
}
inline void Halo(Dc dc, int cx, int cy, int radius, COLORREF c, float alpha) {
    if (dc.d2d()) dc.d->Halo(static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(radius), c, alpha);
}
// `rad` keeps the GDI meaning (the corner ellipse's diameter), so Direct2D uses rad / 2.
// 2.9.8: the Clear material draws a blurred piece of the wallpaper under every glass card (set by the application; null elsewhere)
inline void (*g_cardBackdropHook)(Dc, const RECT&, int) = nullptr;

// Anubis HUD (J.A.R.V.I.S. style): 4 razor-sharp optical electric-cyan corner laser brackets + top/bottom edge laser flares.
inline void DrawHudCorners(Dc dc, const D2D1_RECT_F& q, float rr, COLORREF glowCol, float intensity = 1.f) {
    if (!dc.d2d()) return;
    const float w = q.right - q.left, h = q.bottom - q.top;
    if (w < 36.f || h < 28.f) return;
    const COLORREF hotCyan = Mix(glowCol, RGB(225, 252, 255), 0.65);
    // Razor-thin outer optical bloom (1px soft rim)
    dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left - .5f, q.top - .5f, q.right + .5f, q.bottom + .5f), rr + .5f, rr + .5f),
                                   dc.d->Brush(glowCol, 0.16f * intensity), 2.0f);
    // Tight corner micro-flares (no fat cartoon circles)
    const float cr = std::min(16.f, std::min(w, h) * 0.20f);
    dc.d->Halo(q.left + rr * 0.35f,  q.top + rr * 0.35f,    cr, glowCol, 0.22f * intensity);
    dc.d->Halo(q.right - rr * 0.35f, q.top + rr * 0.35f,    cr, glowCol, 0.22f * intensity);
    dc.d->Halo(q.left + rr * 0.35f,  q.bottom - rr * 0.35f, cr, glowCol, 0.14f * intensity);
    dc.d->Halo(q.right - rr * 0.35f, q.bottom - rr * 0.35f, cr, glowCol, 0.14f * intensity);
    // Crisp 1.1px laser bracket arms along top/bottom and left/right edges
    const float armX = std::min(w * 0.18f, 34.f), armY = std::min(h * 0.20f, 18.f);
    const float xL = q.left + rr * 0.65f, xR = q.right - rr * 0.65f;
    const float yT = q.top + .5f, yB = q.bottom - .5f;
    ID2D1Brush* bHot = dc.d->Brush(hotCyan, std::min(1.f, 0.85f * intensity));
    ID2D1Brush* bMid = dc.d->Brush(glowCol, std::min(1.f, 0.50f * intensity));
    dc.d->dc->DrawLine(D2D1::Point2F(xL, yT), D2D1::Point2F(xL + armX, yT), bHot, 1.15f);
    dc.d->dc->DrawLine(D2D1::Point2F(xR - armX, yT), D2D1::Point2F(xR, yT), bHot, 1.15f);
    dc.d->dc->DrawLine(D2D1::Point2F(xL, yB), D2D1::Point2F(xL + armX * 0.80f, yB), bMid, 1.0f);
    dc.d->dc->DrawLine(D2D1::Point2F(xR - armX * 0.80f, yB), D2D1::Point2F(xR, yB), bMid, 1.0f);
    const float yTL = q.top + rr * 0.65f, yBL = q.bottom - rr * 0.65f;
    dc.d->dc->DrawLine(D2D1::Point2F(q.left + .5f, yTL), D2D1::Point2F(q.left + .5f, yTL + armY), bHot, 1.15f);
    dc.d->dc->DrawLine(D2D1::Point2F(q.right - .5f, yTL), D2D1::Point2F(q.right - .5f, yTL + armY), bHot, 1.15f);
    dc.d->dc->DrawLine(D2D1::Point2F(q.left + .5f, yBL - armY * 0.75f), D2D1::Point2F(q.left + .5f, yBL), bMid, 1.0f);
    dc.d->dc->DrawLine(D2D1::Point2F(q.right - .5f, yBL - armY * 0.75f), D2D1::Point2F(q.right - .5f, yBL), bMid, 1.0f);
}

// 45-degree Chamfered / Cut-Corner Polygon (for Futuristic Sci-Fi cards and Anubis HUD command tabs).
inline void DrawChamfered(Dc dc, const RECT& r, int cutPx, COLORREF fill, float fillAlpha, COLORREF border, float borderAlpha = 0.85f) {
    if (!dc.d2d()) {
        HBRUSH b = CreateSolidBrush(fill); HPEN p = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ ob = SelectObject(dc.hdc, b), op = SelectObject(dc.hdc, p);
        RoundRect(dc.hdc, r.left, r.top, r.right, r.bottom, cutPx * 2, cutPx * 2);
        SelectObject(dc.hdc, ob); SelectObject(dc.hdc, op); DeleteObject(b); DeleteObject(p);
        return;
    }
    const float c = std::min(static_cast<float>(cutPx), std::min(r.right - r.left, r.bottom - r.top) * 0.35f);
    const float l = static_cast<float>(r.left) + .5f, t = static_cast<float>(r.top) + .5f;
    const float ri = static_cast<float>(r.right) - .5f, b = static_cast<float>(r.bottom) - .5f;
    ComPtr<ID2D1PathGeometry> g; ComPtr<ID2D1GeometrySink> s;
    if (FAILED(dc.d->f->CreatePathGeometry(&g)) || FAILED(g->Open(&s))) return;
    // Asymmetric sci-fi chamfer: deeper top-left & bottom-right cuts, crisp small top-right & bottom-left cuts
    const float c2 = c * 0.45f;
    const D2D1_POINT_2F pts[8] = {
        {l + c, t}, {ri - c2, t}, {ri, t + c2}, {ri, b - c},
        {ri - c, b}, {l + c2, b}, {l, b - c2}, {l, t + c}
    };
    s->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
    s->AddLines(pts + 1, 7);
    s->EndFigure(D2D1_FIGURE_END_CLOSED);
    s->Close();
    dc.d->dc->FillGeometry(g.Get(), dc.d->Brush(fill, fillAlpha));
    if (border != fill) {
        dc.d->dc->DrawGeometry(g.Get(), dc.d->Brush(border, borderAlpha), 1.2f);
        // Bright corner ticks on the two main chamfered diagonals
        const COLORREF hi = ActiveTheme().borderHi;
        dc.d->dc->DrawLine(pts[7], pts[0], dc.d->Brush(hi, 0.92f), 2.0f);
        dc.d->dc->DrawLine(pts[3], pts[4], dc.d->Brush(hi, 0.92f), 2.0f);
    }
}

inline float g_roundFillAlpha = -1.f;   // 4.0: >= 0 overrides the fill opacity of the next Round() calls (the Sidebar's own card glass)
inline float g_cardFillOpacity = -1.f;  // A1: >= 0 overrides card & panel fill opacity independently from whole-window opacity
// 4.0.3.8 (owner): smooth fade-in and fade-out for card hover glow so lighting glides away gracefully instead of snapping off.
inline bool g_glowPending = false;   // a light is still fading: draw another frame
inline bool g_motionOff = false;     // A8: MotionOff snaps hover glow immediately with 0 extra frames
struct CardHoverState { float v = 0.f; float mx = 0.f, my = 0.f; uint64_t at = 0; };
constexpr float kGlowReach = 320.f;
inline ULONGLONG g_pageOpenedAt = 0;   // 4.1.0.5: when the page on screen was opened (menu icons pop in from then)
inline int g_glowKeyDy = 0;   // 4.1.0.5: the page scroll while a page draws: a card keeps its light while the page scrolls
// 4.1.0.7 (owner): the lamp button on Home: how strong the mouse light on the cards is (0 = off, which also skips its work)
// and its colour style (0 the theme's own, 1 AnkhCore ice, 2 Pharaoh gold, 3 Cyber neon, 4 Crystal), the same as the glow mod.
inline float g_cardGlowK = 1.f;
inline int g_cardGlowStyle = 0;
inline COLORREF CardGlowColor(COLORREF accent) {
    switch (g_cardGlowStyle) {
        case 1: return RGB(168, 234, 251);
        case 2: return RGB(255, 224, 130);
        case 3: return RGB(0, 245, 212);
        case 4: return RGB(248, 250, 252);
        default: return Mix(accent, RGB(255, 255, 255), 0.55);
    }
}
inline float CardHoverGlow(const RECT& r, POINT cur, bool hovered, float& outMx, float& outMy) {
    static std::unordered_map<uint64_t, CardHoverState> s_map;
    static uint64_t s_lastMapPruneAt = 0;
    PruneAgedEntries(s_map, GetTickCount64(), 2000, 256, 1000, s_lastMapPruneAt);
    const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(r.left)) << 32) ^
                         (static_cast<uint64_t>(static_cast<uint32_t>(r.top + g_glowKeyDy)) * 2654435761ull) ^
                         (static_cast<uint64_t>(static_cast<uint32_t>(r.right - r.left)) << 16);
    const uint64_t now = GetTickCount64();
    auto& st = s_map[key];
    const float ky = static_cast<float>(g_glowKeyDy);   // the spot is kept in page coordinates
    if (st.at == 0) { st.at = now; st.mx = (r.left + r.right) * 0.5f; st.my = (r.top + r.bottom) * 0.5f + ky; }
    const float dt = std::min(0.08f, static_cast<float>(now - st.at) / 1000.f);
    st.at = now;
    float target = 0.f;
    // 4.1.0.7 (owner: "the light jumps from place to place"): one light for the whole window. It glides after the mouse once
    // per frame, and every card shows that same light, so moving from card to card it travels across instead of starting
    // again at the mouse in the next card.
    // one light per window (main window, Sidebar, Mini...): their mouse positions are in different coordinates
    struct WinLight { float mx = -1.f, my = -1.f; uint64_t at = 0; };
    static std::unordered_map<HWND, WinLight> s_lights;
    WinLight& wl = s_lights[g_glowPaintWnd];
    float& s_mx = wl.mx; float& s_my = wl.my; uint64_t& s_at = wl.at;
    // 4.1.5.6 (owner: "the light around the circle drifts off to the left as if another mouse outside the page caught it"):
    // a picture drawn with no mouse (g_ignoreCursor: cached frost, off-screen passes) hands in (-10000, -10000), and the
    // shared light glided towards it for that frame. Only a real mouse position moves the light.
    RECT client{};
    const bool realCur = cur.x > -5000 && cur.y > -5000 && g_glowPaintWnd &&
                         GetClientRect(g_glowPaintWnd, &client) && PtInRect(&client, cur) != 0;
    if (s_at != now && realCur) {
        const float sdt = s_at ? std::min(0.05f, static_cast<float>(now - s_at) / 1000.f) : 0.f;
        // in window coordinates: the page (scrolled) and the header (not scrolled) read the same light
        if (s_mx < 0.f) { s_mx = static_cast<float>(cur.x); s_my = static_cast<float>(cur.y); }
        const float sk = 1.f - std::exp(-sdt * 9.f);
        s_mx += (static_cast<float>(cur.x) - s_mx) * sk;
        s_my += (static_cast<float>(cur.y) - s_my) * sk;
        s_at = now;
    }
    if (realCur && (std::fabs(cur.x - s_mx) > .5f || std::fabs(cur.y - s_my) > .5f)) g_glowPending = true;
    if (hovered) {
        st.mx = s_mx; st.my = s_my + ky;
        const float dx = std::max({static_cast<float>(r.left - cur.x), 0.f, static_cast<float>(cur.x - r.right)});
        const float dy = std::max({static_cast<float>(r.top - cur.y), 0.f, static_cast<float>(cur.y - r.bottom)});
        target = std::max(0.f, 1.f - std::sqrt(dx * dx + dy * dy) / kGlowReach);   // dimmer the farther the mouse is
    }
    if (g_motionOff) {
        st.v = target;
        if (hovered) { st.mx = s_mx; st.my = s_my + ky; }
        outMx = st.mx; outMy = st.my - ky;
        return st.v;
    }
    if (st.v < target) st.v = std::min(target, st.v + dt / 0.45f);
    else st.v = std::max(target, st.v - dt / 1.3f);   // slow fade-out
    if (st.v != target) g_glowPending = true;
    outMx = st.mx; outMy = st.my - ky;
    // Ease-out curve for natural glass lighting decay
    return st.v * st.v * (3.f - 2.f * st.v);
}

inline void Round(Dc dc, const RECT& r, int rad, COLORREF fill, COLORREF border) {
    if (dc.d2d()) {
        const bool isCard = (fill == col::panel || fill == col::panel2 || fill == col::overlay || fill == col::side) || g_roundFillAlpha >= 0.f;   // 4.0: the Sidebar's tinted cards get the same gradient edge and sheen
        const bool hud = ActiveTheme().isHud && !g_hubActive;   // 3.9.0: with the circle the cards keep their round corners
        const int effRad = (hud && isCard && rad >= 20) ? std::min(rad, 16) : rad;
        const float rr = std::min(effRad / 2.0f, std::min(r.right - r.left, r.bottom - r.top) / 2.0f);
        const D2D1_RECT_F q = D2DRect(r);
        const bool chamfer = ActiveTheme().isChamfered && !g_hubActive && isCard && (r.right - r.left > 48) && (r.bottom - r.top > 28);
        const bool ultraGlass = ActiveTheme().isUltraGlass && isCard;
        if (dc.d->logCards && fill == col::panel) dc.d->cardLog.push_back(q);
        if (g_cardBackdropHook && (fill == col::panel || fill == col::panel2 || fill == col::side)) g_cardBackdropHook(dc, r, effRad);
        if (chamfer) {
            const float cf = (g_roundFillAlpha >= 0.f) ? g_roundFillAlpha : (g_cardFillOpacity >= 0.f ? std::clamp(g_cardFillOpacity, 0.05f, 1.0f) : 0.52f);
            DrawChamfered(dc, r, std::max(8, static_cast<int>(rr * 0.95f)), fill, cf, border == col::border ? col::accent : border, 0.78f);
            return;
        }
        if (isCard && border == col::border) {
            const GlassLayerSpec gl = GlassLayer(fill == col::overlay ? GlassLevel::Overlay : fill == col::panel2 ? GlassLevel::Elevated : GlassLevel::Surface);
            const COLORREF sh = ActiveTheme().isClassic ? RGB(2, 6, 18) : RGB(0, 0, 0);
            const float sa = ActiveTheme().isClassic ? .14f : gl.shadowAlpha;
            if (ActiveTheme().isClassic) {
                dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left - 1, q.top, q.right + 1, q.bottom + 2), rr, rr), dc.d->Brush(sh, sa), 9.f);
            } else {
                dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left - .5f, q.top + 1.f, q.right + .5f, q.bottom + 2.5f), rr, rr), dc.d->Brush(sh, sa * .42f), 4.f);
                dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left - 1.5f, q.top + 1.5f, q.right + 1.5f, q.bottom + 4.f), rr + 1.f, rr + 1.f), dc.d->Brush(sh, sa * .18f), 8.f);
            }
        }
        const float baseFillAlpha = ultraGlass ? (fill == col::overlay ? 0.62f : fill == col::panel2 ? 0.40f : fill == col::side ? 0.34f : 0.30f)
                              : (hud && isCard) ? (fill == col::overlay ? 0.68f : fill == col::panel2 ? 0.58f : fill == col::side ? 0.48f : 0.48f)
                              : GlassAlpha(fill);
        const float customCardAlpha = (isCard && g_cardFillOpacity >= 0.f)
                              ? (fill == col::overlay ? std::clamp(g_cardFillOpacity + 0.20f, 0.15f, 1.0f) : std::clamp(g_cardFillOpacity, 0.05f, 1.0f))
                              : baseFillAlpha;
        dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(q, rr, rr), dc.d->Brush(fill, g_roundFillAlpha >= 0.f ? g_roundFillAlpha : customCardAlpha));
        const float cw = q.right - q.left, ch = q.bottom - q.top;
        const POINT cur = dc.d->cursorLocal;
        const bool cardHovered = isCard && cw > 22.f && ch > 20.f &&
            cur.x >= q.left - kGlowReach && cur.x <= q.right + kGlowReach && cur.y >= q.top - kGlowReach && cur.y <= q.bottom + kGlowReach;
        float glowMx = (q.left + q.right) * 0.5f, glowMy = (q.top + q.bottom) * 0.5f;
        const float hovT = (isCard && cw > 22.f && ch > 20.f && g_cardGlowK > 0.f) ? CardHoverGlow(r, cur, cardHovered, glowMx, glowMy) * g_cardGlowK : 0.f;
        if (isCard && cw > 22.f && ch > 20.f) {
            // Subtle top-left glass sheen on every card
            if (auto* sg = dc.d->Gradient(RGB(255, 255, 255), hud ? 0.03f : 0.035f, RGB(255, 255, 255), 0.0f,
                                          D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.left + cw * 0.45f, q.top + ch * 0.55f))) {
                dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(q, rr, rr), sg);
            }
            // Interactive glass sheen that follows the mouse cursor and smoothly fades out on leave
            if (hovT > 0.01f) {
                ComPtr<ID2D1Layer> clipL;
                ComPtr<ID2D1RoundedRectangleGeometry> clipG;
                if (SUCCEEDED(dc.d->f->CreateRoundedRectangleGeometry(D2D1::RoundedRect(q, rr, rr), &clipG)) &&
                    SUCCEEDED(dc.d->dc->CreateLayer(&clipL))) {
                    dc.d->dc->PushLayer(D2D1::LayerParameters(q, clipG.Get()), clipL.Get());
                    dc.d->Halo(glowMx, glowMy, std::max(cw, ch) * 0.60f, CardGlowColor(col::accent), 0.14f * hovT);
                    if (g_cardGlowStyle == 3)   // Cyber: a second, violet light beside the first
                        dc.d->Halo(glowMx + cw * 0.12f, glowMy + ch * 0.10f, std::max(cw, ch) * 0.40f, RGB(155, 93, 229), 0.09f * hovT);
                    dc.d->dc->PopLayer();
                }
            }
        }
        if (border != fill) {
            const GlassLayerSpec gl = GlassLayer(fill == col::overlay ? GlassLevel::Overlay : fill == col::panel2 ? GlassLevel::Elevated : GlassLevel::Surface);
            ID2D1Brush* edge = nullptr;
            if (isCard && (border == col::border || border == col::borderHi)) {
                const COLORREF hiCol = hovT > 0.01f && g_cardGlowStyle ? CardGlowColor(col::accent) : Mix(col::accent, RGB(255, 255, 255), 0.42);
                const float baseHi = border == col::borderHi ? 0.58f : 0.42f;
                if (hovT > 0.01f) {
                    // owner: the light on the edge is round and centred on the mouse. A straight gradient towards the far corner lit the
                    // two ends of a wide button and left the middle dark when the mouse stood in the middle.
                    const float reach = std::max(cw * 0.55f, ch * 1.4f) + 24.f;
                    edge = static_cast<ID2D1Brush*>(dc.d->Radial(hiCol, baseHi + (0.80f - baseHi) * hovT, col::border, 0.14f + 0.04f * hovT, glowMx, glowMy, reach));
                    if (!edge) {
                        const float ox = (glowMx < (q.left + q.right) * 0.5f) ? q.right : q.left;
                        const float oy = (glowMy < (q.top + q.bottom) * 0.5f) ? q.bottom : q.top;
                        edge = static_cast<ID2D1Brush*>(dc.d->Gradient(hiCol, baseHi + (0.80f - baseHi) * hovT, col::border, 0.14f + 0.04f * hovT,
                                                                       D2D1::Point2F(glowMx, glowMy), D2D1::Point2F(ox, oy)));
                    }
                } else {
                    edge = static_cast<ID2D1Brush*>(dc.d->Gradient(hiCol, baseHi, col::border, 0.14f,
                                                                   D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.left + cw * 0.35f, q.bottom)));
                }
            } else if (border == col::border || (hud && border == col::borderHi)) {
                if (hud && isCard) {
                    edge = static_cast<ID2D1Brush*>(dc.d->Gradient(col::borderHi, border == col::borderHi ? .68f : .48f, col::border, .28f, D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.left, q.bottom)));
                } else if (ultraGlass) {
                    edge = static_cast<ID2D1Brush*>(dc.d->Gradient(RGB(255, 255, 255), .32f, col::borderHi, .10f, D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.left, q.bottom)));
                } else {
                    edge = ActiveTheme().isClassic
                         ? static_cast<ID2D1Brush*>(dc.d->Gradient(col::accent, .35f, col::bg, .10f, D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.left, q.bottom)))
                         : static_cast<ID2D1Brush*>(dc.d->Gradient(RGB(255, 255, 255), gl.topEdgeAlpha, RGB(255, 255, 255), gl.bottomEdgeAlpha, D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.left, q.bottom)));
                }
            }
            if (!edge) edge = dc.d->Brush(border);
            dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f), std::max(0.f, rr - .5f), std::max(0.f, rr - .5f)), edge, 1.0f + 0.25f * hovT);
            if (hud && isCard && (q.right - q.left > 72.f) && (q.bottom - q.top > 38.f)) {
                const COLORREF cGlow = (border == col::border || border == col::borderHi) ? col::accent : border;
                DrawHudCorners(dc, q, rr, cGlow, fill == col::panel2 ? 1.10f : 0.85f);
            }
        }
        return;
    }
    HBRUSH b = CreateSolidBrush(fill); HPEN p = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(dc.hdc, b), op = SelectObject(dc.hdc, p);
    RoundRect(dc.hdc, r.left, r.top, r.right, r.bottom, rad, rad);
    SelectObject(dc.hdc, ob); SelectObject(dc.hdc, op); DeleteObject(b); DeleteObject(p);
}
inline void Ellipse2(Dc dc, const RECT& r, COLORREF fill, COLORREF border) {
    if (dc.d2d()) {
        const float rx = (r.right - r.left) / 2.0f, ry = (r.bottom - r.top) / 2.0f;
        const D2D1_ELLIPSE e = D2D1::Ellipse(D2D1::Point2F(r.left + rx, r.top + ry), rx, ry);
        dc.d->dc->FillEllipse(e, dc.d->Brush(fill));
        if (border != fill) dc.d->dc->DrawEllipse(D2D1::Ellipse(e.point, std::max(0.f, rx - .5f), std::max(0.f, ry - .5f)), dc.d->Brush(border));
        return;
    }
    HBRUSH b = CreateSolidBrush(fill); HPEN p = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(dc.hdc, b), op = SelectObject(dc.hdc, p);
    Ellipse(dc.hdc, r.left, r.top, r.right, r.bottom);
    SelectObject(dc.hdc, ob); SelectObject(dc.hdc, op); DeleteObject(b); DeleteObject(p);
}
inline void Line(Dc dc, int x0, int y0, int x1, int y1, COLORREF c, int w = 1) {
    if (dc.d2d()) {
        const float o = (w & 1) ? 0.5f : 0.f;   // odd widths sit on the pixel centre, so straight lines stay crisp
        dc.d->dc->DrawLine(D2D1::Point2F(x0 + o, y0 + o), D2D1::Point2F(x1 + o, y1 + o), dc.d->Brush(c), static_cast<float>(w));
        return;
    }
    HPEN p = CreatePen(PS_SOLID, w, c); HGDIOBJ op = SelectObject(dc.hdc, p);
    MoveToEx(dc.hdc, x0, y0, nullptr); LineTo(dc.hdc, x1, y1); SelectObject(dc.hdc, op); DeleteObject(p);
}
// Horizontal gradient bar (GDI: the end colour, flat).
inline void BarFill(Dc dc, const RECT& r, int rad, COLORREF from, COLORREF to) {
    if (dc.d2d()) {
        const D2D1_RECT_F q = D2DRect(r); const float rr = std::min(rad / 2.0f, (q.bottom - q.top) / 2.0f);
        if (auto* g = dc.d->Gradient(from, 1.f, to, 1.f, D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.right, q.top))) dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(q, rr, rr), g);
        return;
    }
    Round(dc, r, rad, to, to);
}
// Border only, for frames over a background that is already drawn.
inline void Outline(Dc dc, const RECT& r, int rad, COLORREF c) {
    if (dc.d2d()) {
        const D2D1_RECT_F q = D2DRect(r); const float rr = std::max(0.f, std::min(rad / 2.0f, (q.bottom - q.top) / 2.0f) - .5f);
        dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f), rr, rr), dc.d->Brush(c));
        return;
    }
    Round(dc, r, rad, col::side, c);
}
inline void Text(Dc dc, const std::wstring& s, RECT r, HFONT f, COLORREF c, UINT fmt = DT_LEFT | DT_TOP | DT_SINGLELINE) {
    if (UiArabicText(s)) {
        fmt |= DT_RTLREADING;
        if (!(fmt & DT_CENTER)) fmt |= DT_RIGHT;
    }
    if (dc.d2d()) {
        if (s.empty()) return;
        if (auto l = dc.d->Layout(s, f, static_cast<float>(r.right - r.left), static_cast<float>(r.bottom - r.top), fmt))
            dc.d->dc->DrawTextLayout(D2D1::Point2F(static_cast<float>(r.left), static_cast<float>(r.top)), l.Get(), dc.d->Brush(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return;
    }
    SelectObject(dc.hdc, f); SetTextColor(dc.hdc, c); SetBkMode(dc.hdc, TRANSPARENT);
    DrawTextW(dc.hdc, s.c_str(), -1, &r, fmt | DT_NOPREFIX);
}
inline int TextHeight(Dc dc, const std::wstring& s, int width, HFONT f) {
    if (s.empty()) return 0;
    if (dc.d2d()) {
        DWRITE_TEXT_METRICS m{};
        auto l = dc.d->Layout(s, f, static_cast<float>(width), 100000.f, DT_WORDBREAK);
        return l && SUCCEEDED(l->GetMetrics(&m)) ? static_cast<int>(ceilf(m.height)) : 0;
    }
    SelectObject(dc.hdc, f); RECT r{0, 0, width, 0};
    DrawTextW(dc.hdc, s.c_str(), -1, &r, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
    return r.bottom;
}
inline int TextWidth(Dc dc, const std::wstring& s, HFONT f) {
    if (dc.d2d()) {
        DWRITE_TEXT_METRICS m{};
        auto l = dc.d->Layout(s, f, 100000.f, 1000.f, DT_SINGLELINE);
        return l && SUCCEEDED(l->GetMetrics(&m)) ? static_cast<int>(ceilf(m.widthIncludingTrailingWhitespace)) : 0;
    }
    SelectObject(dc.hdc, f); SIZE sz{}; GetTextExtentPoint32W(dc.hdc, s.c_str(), static_cast<int>(s.size()), &sz); return sz.cx;
}

// ---------------------------------------------------------------- images (WIC)
struct Image32 { HBITMAP bmp = nullptr; int w = 0, h = 0; };
// EXIF / TIFF orientation (1..8) of a decoded frame, 1 when the file has none (FT-1 / B01: previews follow the picture's own
// orientation tag, as Explorer and the wallpaper do; the file is never modified).
inline UINT PictureOrientation(IWICBitmapFrameDecode* fr) {
    IWICMetadataQueryReader* q = nullptr; UINT o = 1;
    if (SUCCEEDED(fr->GetMetadataQueryReader(&q)) && q) {
        for (const wchar_t* name : {L"System.Photo.Orientation", L"/app1/ifd/{ushort=274}", L"/ifd/{ushort=274}"}) {
            PROPVARIANT pv; PropVariantInit(&pv);
            if (SUCCEEDED(q->GetMetadataByName(name, &pv)) && (pv.vt == VT_UI2 || pv.vt == VT_UI1 || pv.vt == VT_UI4) && pv.uiVal >= 1 && pv.uiVal <= 8) { o = pv.uiVal; PropVariantClear(&pv); break; }
            PropVariantClear(&pv);
        }
        q->Release();
    }
    return o;
}
// The WIC transform that shows a picture stored with EXIF orientation `o` upright.
inline WICBitmapTransformOptions PictureOrientationTransform(UINT o) {
    switch (o) {
    case 2: return WICBitmapTransformFlipHorizontal;
    case 3: return WICBitmapTransformRotate180;
    case 4: return WICBitmapTransformFlipVertical;
    case 5: return static_cast<WICBitmapTransformOptions>(WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal);
    case 6: return WICBitmapTransformRotate90;
    case 7: return static_cast<WICBitmapTransformOptions>(WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal);
    case 8: return WICBitmapTransformRotate270;
    default: return WICBitmapTransformRotate0;
    }
}
inline Image32 DecodeImage(const uint8_t* data, size_t size, int maxW, int maxH, bool cover = false) {
    Image32 out;
    IWICImagingFactory* f = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) return out;
    IWICStream* s = nullptr; IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICBitmapFlipRotator* fl = nullptr;
    IWICFormatConverter* cv = nullptr; IWICBitmapScaler* sc = nullptr; IWICBitmapClipper* cl = nullptr;
    UINT w0 = 0, h0 = 0;
    if (SUCCEEDED(f->CreateStream(&s)) && SUCCEEDED(s->InitializeFromMemory(const_cast<BYTE*>(data), static_cast<DWORD>(size))) &&
        SUCCEEDED(f->CreateDecoderFromStream(s, nullptr, WICDecodeMetadataCacheOnLoad, &dec)) && SUCCEEDED(dec->GetFrame(0, &fr))) {
        IWICBitmapSource* upright = fr;   // the stored picture, turned by its orientation tag when it has one
        const UINT orient = PictureOrientation(fr);
        if (orient > 1 && SUCCEEDED(f->CreateBitmapFlipRotator(&fl)) && SUCCEEDED(fl->Initialize(fr, PictureOrientationTransform(orient)))) upright = fl;
        if (SUCCEEDED(upright->GetSize(&w0, &h0)) && w0 && h0 && SUCCEEDED(f->CreateFormatConverter(&cv)) &&
            SUCCEEDED(cv->Initialize(upright, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
            const double k = cover ? std::max(static_cast<double>(maxW) / w0, static_cast<double>(maxH) / h0)
                                   : std::min(static_cast<double>(maxW) / w0, static_cast<double>(maxH) / h0);
            const UINT w = std::max<UINT>(1, static_cast<UINT>(w0 * k + 0.5)), h = std::max<UINT>(1, static_cast<UINT>(h0 * k + 0.5));
            IWICBitmapSource* src = cv;
            if (SUCCEEDED(f->CreateBitmapScaler(&sc)) && SUCCEEDED(sc->Initialize(cv, w, h, WICBitmapInterpolationModeFant))) src = sc;
            UINT ow = w, oh = h;
            if (cover && (w > static_cast<UINT>(maxW) || h > static_cast<UINT>(maxH))) {
                WICRect rc{static_cast<INT>((w - std::min<UINT>(w, maxW)) / 2), static_cast<INT>((h - std::min<UINT>(h, maxH)) / 2),
                           static_cast<INT>(std::min<UINT>(w, maxW)), static_cast<INT>(std::min<UINT>(h, maxH))};
                if (SUCCEEDED(f->CreateBitmapClipper(&cl)) && SUCCEEDED(cl->Initialize(src, &rc))) { src = cl; ow = rc.Width; oh = rc.Height; }
            }
            BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = static_cast<LONG>(ow);
            bi.bmiHeader.biHeight = -static_cast<LONG>(oh); bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
            void* bits = nullptr;
            HBITMAP bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (bmp && SUCCEEDED(src->CopyPixels(nullptr, ow * 4, ow * oh * 4, static_cast<BYTE*>(bits)))) { out.bmp = bmp; out.w = static_cast<int>(ow); out.h = static_cast<int>(oh); }
            else if (bmp) DeleteObject(bmp);
        }
    }
    if (cl) cl->Release(); if (sc) sc->Release(); if (cv) cv->Release(); if (fl) fl->Release(); if (fr) fr->Release(); if (dec) dec->Release(); if (s) s->Release();
    f->Release();
    return out;
}
inline bool ResourceBytes(const wchar_t* name, const uint8_t*& data, size_t& size) {
    HRSRC r = FindResourceW(nullptr, name, MAKEINTRESOURCEW(10));
    if (!r) return false;
    data = static_cast<const uint8_t*>(LockResource(LoadResource(nullptr, r)));
    size = SizeofResource(nullptr, r);
    return data && size;
}
inline Image32 LoadImageRes(const wchar_t* name, int maxW, int maxH, bool cover = false) {
    const uint8_t* d; size_t n;
    return ResourceBytes(name, d, n) ? DecodeImage(d, n, maxW, maxH, cover) : Image32{};
}
inline void DrawImage(Dc dc, const Image32& im, int x, int y, BYTE alpha = 255) {
    if (!im.bmp) return;
    if (dc.d2d()) {
        if (ID2D1Bitmap* b = dc.d->DibBitmap(im.bmp))
            dc.d->dc->DrawBitmap(b, D2D1::RectF(static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + im.w), static_cast<float>(y + im.h)), alpha / 255.f);
        return;
    }
    HDC mem = CreateCompatibleDC(dc.hdc); HGDIOBJ old = SelectObject(mem, im.bmp);
    BLENDFUNCTION bf{AC_SRC_OVER, 0, alpha, AC_SRC_ALPHA};
    GdiAlphaBlend(dc.hdc, x, y, im.w, im.h, mem, 0, 0, im.w, im.h, bf);
    SelectObject(mem, old); DeleteDC(mem);
}

// ---------------------------------------------------------------- logo effects
struct Px { std::vector<uint32_t> p; int w = 0, h = 0; };
struct Canvas { HBITMAP bmp = nullptr; uint32_t* bits = nullptr; int w = 0, h = 0; };
inline Px ToPixels(const Image32& im) {
    Px out; DIBSECTION ds{};
    if (!im.bmp || !GetObjectW(im.bmp, sizeof(ds), &ds) || !ds.dsBm.bmBits) return out;
    out.w = im.w; out.h = im.h; out.p.resize(static_cast<size_t>(im.w) * im.h);
    const auto* src = static_cast<const uint8_t*>(ds.dsBm.bmBits);
    for (int y = 0; y < im.h; ++y) memcpy(&out.p[static_cast<size_t>(y) * im.w], src + static_cast<size_t>(y) * ds.dsBm.bmWidthBytes, im.w * 4);
    return out;
}
inline Canvas MakeCanvas(int w, int h) {
    Canvas c; BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    c.bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (c.bmp) { c.bits = static_cast<uint32_t*>(bits); c.w = w; c.h = h; }
    return c;
}
inline uint32_t Hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
inline float Rand01(uint32_t x) { return (Hash(x) & 0xFFFFFF) / 16777215.0f; }
inline uint32_t PackPx(int b, int g, int r, int a) {
    return static_cast<uint32_t>(std::min(b, 255)) | (static_cast<uint32_t>(std::min(g, 255)) << 8) |
           (static_cast<uint32_t>(std::min(r, 255)) << 16) | (static_cast<uint32_t>(std::min(a, 255)) << 24);
}
// Grey tone map (white = line core) -> neon blue with the gradient kept.
inline Px TintNeon(const Px& src) {
    Px out = src;
    for (auto& v : out.p) {
        const int a = v >> 24; if (!a) { v = 0; continue; }
        const float shade = std::min(1.0f, ((v >> 16) & 255) / static_cast<float>(a));
        const float k = 0.35f + 0.65f * shade, m = shade * shade * shade * 0.55f;
        const float r = (0 * k) * (1 - m) + 170 * m, g = (150 * k) * (1 - m) + 235 * m, b = (255 * k) * (1 - m) + 255 * m;
        v = PackPx(static_cast<int>(b * a / 255), static_cast<int>(g * a / 255), static_cast<int>(r * a / 255), a);
    }
    return out;
}
inline Px MakeGlow(const Px& src, int pad, int radius) {
    const int w = src.w + 2 * pad, h = src.h + 2 * pad;
    std::vector<float> a(static_cast<size_t>(w) * h, 0.0f), t(a.size());
    for (int y = 0; y < src.h; ++y) for (int x = 0; x < src.w; ++x) a[static_cast<size_t>(y + pad) * w + x + pad] = (src.p[static_cast<size_t>(y) * src.w + x] >> 24) / 255.0f;
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) {
            float s = 0; const float* row = &a[static_cast<size_t>(y) * w];
            for (int x = -radius; x <= radius; ++x) s += row[std::clamp(x, 0, w - 1)];
            for (int x = 0; x < w; ++x) { t[static_cast<size_t>(y) * w + x] = s / (2 * radius + 1); s += row[std::min(x + radius + 1, w - 1)] - row[std::max(x - radius, 0)]; }
        }
        for (int x = 0; x < w; ++x) {
            float s = 0;
            for (int y = -radius; y <= radius; ++y) s += t[static_cast<size_t>(std::clamp(y, 0, h - 1)) * w + x];
            for (int y = 0; y < h; ++y) { a[static_cast<size_t>(y) * w + x] = s / (2 * radius + 1); s += t[static_cast<size_t>(std::min(y + radius + 1, h - 1)) * w + x] - t[static_cast<size_t>(std::max(y - radius, 0)) * w + x]; }
        }
    }
    Px out; out.w = w; out.h = h; out.p.resize(a.size());
    for (size_t i = 0; i < a.size(); ++i) { const int v = static_cast<int>(std::min(1.0f, a[i] * 1.6f) * 255); out.p[i] = PackPx(255 * v / 255, 160 * v / 255, 0, v); }
    return out;
}
struct FxParams { float bright = 1.0f, glow = 0.0f, glitch = 0.0f; uint32_t seed = 0; };
inline void Compose(const Px& src, const Px* glow, Canvas& dst, int pad, const FxParams& fx) {
    const int W = dst.w, H = dst.h;
    const int bright = static_cast<int>(std::clamp(fx.bright, 0.0f, 1.0f) * 256), glowK = static_cast<int>(std::clamp(fx.glow, 0.0f, 1.0f) * 256);
    const float g = std::clamp(fx.glitch, 0.0f, 1.0f);
    const int split = g > 0 ? static_cast<int>(g * src.w * 0.035f * (Rand01(fx.seed * 7 + 1) < 0.5f ? -1 : 1)) : 0;
    const int maxShift = static_cast<int>(g * src.w * 0.12f);
    const int band = std::max(2, static_cast<int>(src.h / (8 + Rand01(fx.seed + 3) * 18)));
    const int bandOff = static_cast<int>(Rand01(fx.seed + 5) * band);
    auto fetch = [&](int x, int y) -> uint32_t { return (x < 0 || y < 0 || x >= src.w || y >= src.h) ? 0u : src.p[static_cast<size_t>(y) * src.w + x]; };
    for (int y = 0; y < H; ++y) {
        uint32_t* out = dst.bits + static_cast<size_t>(y) * W;
        const int sy = y - pad;
        int dx = 0, rowBright = bright;
        if (g > 0) {
            const uint32_t b = static_cast<uint32_t>((y + bandOff) / band) * 2654435761u ^ fx.seed;
            if (Rand01(b) < 0.10f + 0.45f * g) dx = static_cast<int>((Rand01(b + 11) * 2 - 1) * maxShift);
            if (Rand01(b + 23) < 0.08f * g) rowBright = 0;
            if (y & 1) rowBright = rowBright * (256 - static_cast<int>(70 * g)) / 256;
        }
        const uint32_t* grow = glow ? &glow->p[static_cast<size_t>(y) * W] : nullptr;
        for (int x = 0; x < W; ++x) {
            const int sx = x - pad - dx;
            int r, gg, b, a;
            if (!split) { const uint32_t v = fetch(sx, sy); b = v & 255; gg = (v >> 8) & 255; r = (v >> 16) & 255; a = v >> 24; }
            else {
                const uint32_t vr = fetch(sx + split, sy), vg = fetch(sx, sy), vb = fetch(sx - split, sy);
                r = (vr >> 16) & 255; gg = (vg >> 8) & 255; b = vb & 255;
                a = std::max({static_cast<int>(vr >> 24), static_cast<int>(vg >> 24), static_cast<int>(vb >> 24), r, gg, b});
            }
            r = r * rowBright >> 8; gg = gg * rowBright >> 8; b = b * rowBright >> 8; a = a * rowBright >> 8;
            if (grow && glowK) { const uint32_t q = grow[x]; r += ((q >> 16) & 255) * glowK >> 8; gg += ((q >> 8) & 255) * glowK >> 8; b += (q & 255) * glowK >> 8; a += (q >> 24) * glowK >> 8; }
            out[x] = PackPx(b, gg, r, a);
        }
    }
}
inline float GlitchBurst(double t, float base, float peak) {
    const uint32_t slot = static_cast<uint32_t>(t / 0.28);
    const float r = Rand01(slot * 977 + 13);
    if (r < 0.45f) return base + (peak - base) * (0.5f + 0.5f * Rand01(static_cast<uint32_t>(t / 0.05) + 101));
    if (r < 0.70f) return base * 0.5f;
    return 0.0f;
}
// Logo.jpg is artwork on a black field. Owner decision 2026-11-13: only the glowing symbol shows. Each pixel keeps
// its own colour and its opacity is its brightness (light added to a dark surface), so the black field vanishes
// and nothing of the drawing is recoloured, redrawn or cropped.
inline void LightOnDark(uint32_t* p, size_t n) {
    for (size_t i = 0; i < n; ++i) { const uint32_t r = (p[i] >> 16) & 255, g = (p[i] >> 8) & 255, b = p[i] & 255; p[i] = (std::max(r, std::max(g, b)) << 24) | (p[i] & 0x00FFFFFFu); }
}
// The animated background logo (A + Eye of Horus, neon blue).
struct Logo {
    Px px, glow; Canvas canvas; int pad = 0; DWORD start = GetTickCount();
    // tint=false keeps the image's own colours (the official ankh mark is never recoloured)
    void Load(const wchar_t* res, int w, int h, bool tint = true) {
        Image32 im = LoadImageRes(res, w, h);
        if (!im.bmp) return;
        px = tint ? TintNeon(ToPixels(im)) : ToPixels(im); DeleteObject(im.bmp);
        pad = px.w / 6; glow = MakeGlow(px, pad, std::max(3, px.w / 28));
        canvas = MakeCanvas(px.w + 2 * pad, px.h + 2 * pad);
        restCached = false;
    }
    // mode: 0 rest (breathing), 1 busy (glitch bursts), 2 success, 3 error flash
    // breathe=false: rest is a still frame (no 30 fps repaint needed while idle); it is composed once and reused.
    bool restCached = false;
    void Draw(Dc dc, int cx, int cy, int mode, float restMax = 1.0f, bool breathe = true) {
        if (!canvas.bmp) return;
        const double t = (GetTickCount() - start) / 1000.0;
        const bool still = mode == 0 && !breathe;
        const float p = still ? 0.5f : 0.5f + 0.5f * sinf(static_cast<float>(t * 2.0 * 3.14159265 / 3.2));
        if (still && restCached) { Blit(dc, cx, cy, false); return; }
        restCached = still;
        FxParams fx;
        if (mode == 1) { fx.bright = 0.78f + 0.12f * p; fx.glow = 0.30f + 0.25f * p; fx.glitch = GlitchBurst(t, 0.15f, 0.8f); fx.seed = Hash(static_cast<uint32_t>(t / 0.05) + 17); }
        else if (mode == 2) { fx.bright = 0.8f; fx.glow = 0.2f + 0.25f * p; }
        else if (mode == 3) { fx.bright = 0.7f; fx.glow = 0.2f; fx.glitch = 0.5f + 0.4f * Rand01(static_cast<uint32_t>(t / 0.05)); fx.seed = Hash(static_cast<uint32_t>(t / 0.05)); }
        else if (still) { fx.bright = restMax; fx.glow = 0.22f * restMax; }   // the brand mark at rest: full strength, never dimmed
        else { fx.bright = (0.18f + 0.36f * p) * restMax; fx.glow = (0.05f + 0.38f * p) * restMax; }
        Compose(px, &glow, canvas, pad, fx);
        Blit(dc, cx, cy);
    }
    void Blit(Dc dc, int cx, int cy, bool changed = true) { DrawPixels(dc, this, canvas.bmp, canvas.bits, canvas.w, canvas.h, cx - canvas.w / 2, cy - canvas.h / 2, changed); }
};

// ---------------------------------------------------------------- immediate-mode widgets
struct Hit { RECT r; std::function<void()> click; };
// 4.1.0.7 (owner): AnkhCore locked after Anubis was insulted twice: only these places take a click (the Anubis chat, the window buttons)
inline bool g_banned = false;
inline std::vector<RECT> g_banAllow;
inline void (*g_banTap)() = nullptr;
struct Ui {
    HWND wnd = nullptr; int dpi = 96; Fonts f{}; POINT mouse{-1, -1}; bool down = false;
    std::vector<Hit> hits; Animator* anim = nullptr;
    std::vector<Hit> alts;   // 4.1.0.5 (owner): the second action of an icon (long press or right click), usually its page   // motion: null in the setup (values jump)
    int keyDy = 0;   // page scroll while a page draws: tween ids follow the content, not the screen position (else scrolling re-targets another control's animation)
    float Tween(int a, int b, int kind, bool on, int ms = 120, Ease e = Ease::OutCubic) { return anim ? anim->To(AnimId(a, b + keyDy, kind), on ? 1.f : 0.f, ms, e) : (on ? 1.f : 0.f); }
    int S(int v) const { return MulDiv(v, dpi, 96); }
    RECT R(int x, int y, int w, int h) const { return RECT{S(x), S(y), S(x + w), S(y + h)}; }
    bool Over(const RECT& r) const { return PtInRect(&r, mouse) != 0; }
    void Add(const RECT& r, std::function<void()> fn) { hits.push_back({r, std::move(fn)}); }
    bool Click(POINT p) {
        if (g_banned) {
            bool ok = false;
            for (const RECT& r : g_banAllow) if (PtInRect(&r, p)) ok = true;
            if (!ok) { if (g_banTap) g_banTap(); return true; }
        }
        for (auto it = hits.rbegin(); it != hits.rend(); ++it)
            if (PtInRect(&it->r, p)) { auto fn = it->click; if (fn) fn(); return true; }
        return false;
    }
    bool OverAny() const { for (const auto& h : hits) if (PtInRect(&h.r, mouse)) return true; return false; }
    void AddAlt(const RECT& r, std::function<void()> fn) { alts.push_back({r, std::move(fn)}); }
    std::function<void()> AltAt(POINT p) const {
        if (g_banned) return {};
        for (auto it = alts.rbegin(); it != alts.rend(); ++it) if (PtInRect(&it->r, p)) return it->click;
        return {};
    }
};
// Pill toggle (Windows 11 style) in neon blue.
inline void DrawToggle(Ui& u, Dc dc, int x, int y, bool on, bool enabled, bool hover) {
    const int w = u.S(42), h = u.S(22);
    RECT tr{x, y, x + w, y + h};
    const float t = u.Tween(x, y, 1, on, 240, Ease::Spring);   // the knob slides on a spring
    const bool classic = ActiveTheme().isClassic;
    const COLORREF offF = hover ? col::panel2 : col::track, onF = hover ? (classic ? RGB(40, 196, 255) : RGB(236, 239, 245)) : col::accent;
    const COLORREF fill = !enabled ? col::track : t <= 0.f ? offF : t >= 1.f ? onF : Mix(col::track, onF, t);
    Round(dc, tr, h, fill, on && enabled ? col::accent : col::border);
    const int k = u.S(14), ky = y + (h - k) / 2, x0 = x + u.S(4), x1 = x + w - k - u.S(4), kx = x0 + static_cast<int>((x1 - x0) * t);
    RECT kr{kx, ky, kx + k, ky + k};
    if (on && enabled) Halo(dc, kx + k / 2, ky + k / 2, k, classic ? RGB(200, 240, 255) : RGB(255, 255, 255), classic ? .35f : .18f);
    Ellipse2(dc, kr, !enabled ? col::faint : on ? col::bg : col::sub, !enabled ? col::faint : on ? col::bg : col::sub);
}
inline void DrawCheck(Ui& u, Dc dc, int x, int y, bool on, bool enabled, bool hover) {
    const int s = u.S(20);
    RECT r{x, y, x + s, y + s};
    Round(dc, r, u.S(6), on && enabled ? col::accent : (hover ? col::panel2 : col::panel), on && enabled ? col::accent : (hover ? col::borderHi : col::border));
    if (on) Text(dc, L"\xE73E", r, u.f.icon, enabled ? col::bg : col::faint, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}
enum class Btn { Primary, Secondary, Danger, Ghost };
inline float g_btnGlowK = 1.f;   // 4.1.0.5: the glow setting (Appearance), set each frame by the paint
inline void DrawButton(Ui& u, Dc dc, const RECT& r, const std::wstring& label, Btn kind, bool enabled, bool hover) {
    const bool classic = ActiveTheme().isClassic;
    const bool hud = ActiveTheme().isHud;
    COLORREF fill, border, text;
    switch (kind) {
        case Btn::Primary: fill = !enabled ? col::track : hover ? (classic || hud ? RGB(40, 196, 255) : RGB(236, 239, 245)) : col::accent; border = fill; text = enabled ? (hud ? RGB(245, 252, 255) : col::bg) : col::faint; break;
        case Btn::Danger: fill = hover && enabled ? RGB(68, 28, 32) : col::panel; border = enabled ? col::err : col::border; text = enabled ? col::err : col::faint; break;
        case Btn::Ghost: fill = hover && enabled ? col::panel2 : col::panel; border = col::border; text = enabled ? col::text : col::faint; break;
        default: fill = hover && enabled ? col::panel2 : col::panel; border = enabled ? (hover ? col::borderHi : col::border) : col::border; text = enabled ? (classic ? col::accent : col::text) : col::faint;
    }
    const float ht = u.Tween(r.left, r.top, 2, hover && enabled);
    if (kind == Btn::Primary && enabled && dc.d2d()) {
        const float t = static_cast<float>(r.top), b = static_cast<float>(r.bottom), rr = u.S(20) / 2.f;
        const D2D1_RECT_F q = D2DRect(r);
        if (classic) {
            if (ht > .01f) Halo(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, (r.right - r.left) * 3 / 5, col::accent, .16f * ht);
            const COLORREF topC = Mix(col::accent, RGB(40, 196, 255), ht);
            const COLORREF botC = RGB(0, 134, 214);
            if (auto* g = dc.d->Gradient(topC, 1.f, botC, 1.f, D2D1::Point2F(0, t), D2D1::Point2F(0, b)))
                dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(q, rr, rr), g);
            dc.d->dc->DrawLine(D2D1::Point2F(r.left + rr, t + .5f), D2D1::Point2F(r.right - rr, t + .5f), dc.d->Brush(RGB(200, 240, 255), .45f));
        } else {
            // 4.0.3.8 (owner): cohesive translucent glowing glass primary button (no opaque blue brick on glass UI!)
            const COLORREF glowCol = col::accent;
            Halo(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, std::max<int>(r.right - r.left, r.bottom - r.top) * 2 / 3, glowCol, .16f + .14f * ht);
            const float fillA = 0.18f + 0.14f * ht;
            if (auto* g = dc.d->Gradient(Mix(col::panel2, glowCol, 0.35), fillA + 0.08f, Mix(col::panel, glowCol, 0.18), fillA, D2D1::Point2F(0, t), D2D1::Point2F(0, b)))
                dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(q, rr, rr), g);
            dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f), std::max(0.f, rr - .5f), std::max(0.f, rr - .5f)),
                                           dc.d->Brush(Mix(glowCol, RGB(255, 255, 255), 0.25), .68f + .28f * ht), 1.35f);
            text = Mix(col::text, RGB(255, 255, 255), 0.25);
        }
    } else {
        // 4.1.0.5 (owner): every button answers the mouse like the circles on the Dashboard: a soft light grows around it
        if (enabled && ht > .01f && dc.d2d() && !classic) Halo(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, std::max<int>(r.right - r.left, r.bottom - r.top) * 3 / 5, kind == Btn::Danger ? col::err : col::accent, .13f * ht * g_btnGlowK);
        Round(dc, r, u.S(20), fill, (enabled && ht > .01f && !classic) ? Mix(border, kind == Btn::Danger ? col::err : col::accent, .55 * ht) : border);
    }
    Text(dc, label, r, u.f.btn, text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

// 4.0.3.8: Translucent glowing glass pill button for active dashboard controls (Sidebar: on, Mini: on, Scan)
inline void DrawGlassGlowButton(Ui& u, Dc dc, const RECT& r, const std::wstring& label, bool active, COLORREF tone, bool hover) {
    const float ht = u.Tween(r.left, r.top, 2, hover);
    if (dc.d2d()) {
        const float t = static_cast<float>(r.top), b = static_cast<float>(r.bottom), rr = u.S(20) / 2.f;
        const D2D1_RECT_F q = D2DRect(r);
        if (active || ht > .01f) {
            const float haloA = active ? (.20f + .12f * ht) : (.16f * ht);
            Halo(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, std::max<int>(r.right - r.left, r.bottom - r.top) * 2 / 3, tone, haloA);
        }
        const float topA = active ? (0.24f + 0.10f * ht) : (0.14f + 0.10f * ht);
        const float botA = active ? (0.14f + 0.08f * ht) : (0.08f + 0.08f * ht);
        const COLORREF topC = active ? Mix(col::panel2, tone, 0.36) : Mix(col::panel2, tone, 0.12 * ht);
        const COLORREF botC = active ? Mix(col::panel, tone, 0.18) : col::panel;
        if (auto* g = dc.d->Gradient(topC, topA, botC, botA, D2D1::Point2F(0, t), D2D1::Point2F(0, b)))
            dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(q, rr, rr), g);
        const COLORREF rimCol = active ? Mix(tone, RGB(255, 255, 255), 0.20) : (hover ? tone : col::border);
        const float rimA = active ? (0.78f + 0.20f * ht) : (0.40f + 0.35f * ht);
        dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f), std::max(0.f, rr - .5f), std::max(0.f, rr - .5f)),
                                       dc.d->Brush(rimCol, rimA), active ? 1.45f : 1.05f);
        Text(dc, label, r, u.f.btn, active ? Mix(col::text, tone, 0.32) : (hover ? col::text : col::sub), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        Round(dc, r, u.S(20), active ? Mix(col::panel2, tone, .20) : col::panel, active ? tone : col::border);
        Text(dc, label, r, u.f.btn, active ? tone : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}
// 2.8.3: a button whose colour is a status (for example the Scan button turning green when the last scan was good). Same shape and text as the others.
inline void DrawStatusButton(Ui& u, Dc dc, const RECT& r, const std::wstring& label, COLORREF tone, bool enabled, bool hover) {
    const COLORREF fill = !enabled ? col::track : hover ? Mix(tone, RGB(255, 255, 255), .18) : tone;
    Round(dc, r, u.S(20), fill, fill);
    Text(dc, label, r, u.f.btn, enabled ? col::bg : col::faint, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}
// Progress bar with theme-adaptive styling and a smooth moving reflection ("liquid" shine) while active.
// pct < 0 (kProgressUnknown): the length of the work is not known, so a band travels along the track instead of a fill.
inline void DrawProgress(Ui& u, Dc dc, const RECT& r, int pct, bool active, bool failed) {
    const ThemeLayout lay = ActiveTheme().layout;
    const bool hud = (ActiveTheme().isHud || ActiveTheme().isChamfered) && !g_hubActive;
    const bool glass = ActiveTheme().isUltraGlass;
    const bool exec = (lay == ThemeLayout::BehanceExec);
    const int rad = hud ? std::min<int>(static_cast<int>(r.bottom - r.top), u.S(4)) : static_cast<int>(r.bottom - r.top);
    Round(dc, r, rad, col::track, hud ? Mix(col::track, col::borderHi, 0.55) : (glass ? Mix(col::track, RGB(255, 255, 255), 0.14) : col::track));
    const ProgressFill pf = ProgressFillFor(pct, r.right - r.left, GetTickCount(), rad);
    if (pf.band) {
        if (active && !failed && pf.right - pf.left >= rad) {
            RECT b{r.left + pf.left, r.top, r.left + pf.right, r.bottom};
            if (hud && dc.d2d()) {
                const float rr = rad / 2.f;
                dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2DRect(b), rr, rr), dc.d->Brush(col::accent, .36f), 3.5f);
                BarFill(dc, b, rad, RGB(0, 175, 255), RGB(175, 248, 255));
            } else if (glass && dc.d2d()) {
                BarFill(dc, b, rad, col::accent, RGB(196, 236, 255));
            } else {
                Round(dc, b, rad, col::accent, col::accent);
            }
        }
        return;
    }
    if (pf.right > 0) {
        RECT f = r; f.right = r.left + pf.right;
        if (dc.d2d() && !failed) {
            const float rr = rad / 2.f;
            const D2D1_RECT_F fq = D2DRect(f);
            if (hud) {
                dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(fq, rr, rr), dc.d->Brush(col::accent, .32f), 3.5f);
                BarFill(dc, f, rad, RGB(0, 155, 255), RGB(165, 248, 255));
                // Segmented tactical ticks across HUD/Cockpit bar
                const int step = std::max(4, u.S(8));
                for (int tx = f.left + step; tx < f.right - 2; tx += step)
                    dc.d->dc->DrawLine(D2D1::Point2F(static_cast<float>(tx), fq.top), D2D1::Point2F(static_cast<float>(tx), fq.bottom), dc.d->Brush(col::bg, .42f), 1.2f);
                Halo(dc, f.right - std::max<int>(2, rad / 2), (f.top + f.bottom) / 2, std::max<int>(8, static_cast<int>(r.bottom - r.top) * 2), RGB(180, 250, 255), .38f);
            } else if (glass) {
                const COLORREF endC = (lay == ThemeLayout::AetherTopDock) ? RGB(145, 240, 255) : RGB(167, 139, 250);
                BarFill(dc, f, rad, col::accent, endC);
                dc.d->dc->DrawLine(D2D1::Point2F(fq.left + rr, fq.top + .6f), D2D1::Point2F(std::max(fq.left + rr, fq.right - rr), fq.top + .6f), dc.d->Brush(RGB(255, 255, 255), .55f), 1.f);
            } else if (exec) {
                BarFill(dc, f, rad, Mix(col::accent, RGB(99, 102, 241), .45), col::accent);
                dc.d->dc->FillRectangle(D2D1::RectF(std::max(fq.left, fq.right - 3.f), fq.top, fq.right, fq.bottom), dc.d->Brush(RGB(230, 245, 255), .90f));
            } else {
                Round(dc, f, rad, col::accent, col::accent);
            }
        } else {
            Round(dc, f, rad, failed ? col::err : col::accent, failed ? col::err : col::accent);
        }
        if (active && !failed) {
            const int w = u.S(60), span = f.right - f.left + w;
            const int x = f.left - w + static_cast<int>((GetTickCount() % 1400) / 1400.0 * span);
            for (int i = 0; i < w; ++i) {
                const int xx = x + i; if (xx < f.left + 2 || xx >= f.right - 2) continue;
                const double a = sin(3.14159 * i / w);
                Line(dc, xx, f.top + 1, xx, f.bottom - 1, Mix(col::accent, RGB(255, 255, 255), a * 0.52));
            }
        }
    }
}
inline void DrawDot(Dc dc, int x, int y, int s, COLORREF c) { RECT r{x, y, x + s, y + s}; Ellipse2(dc, r, c, c); }

// Double-buffered paint helper.
struct Paint {
    HWND h; PAINTSTRUCT ps{}; HDC wdc = nullptr, dc = nullptr; HBITMAP bmp = nullptr; HGDIOBJ old = nullptr; RECT cr{};
    explicit Paint(HWND w) : h(w) {
        wdc = BeginPaint(h, &ps); GetClientRect(h, &cr);
        dc = CreateCompatibleDC(wdc); bmp = CreateCompatibleBitmap(wdc, cr.right, cr.bottom); old = SelectObject(dc, bmp);
        SetStretchBltMode(dc, HALFTONE);
    }
    ~Paint() {
        BitBlt(wdc, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right - ps.rcPaint.left, ps.rcPaint.bottom - ps.rcPaint.top, dc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
        SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); EndPaint(h, &ps);
    }
};
inline void SetupWindowLook(HWND h) {
    const int round = 2; DwmSetWindowAttribute(h, 33, &round, sizeof(round));
    const BOOL dark = TRUE; DwmSetWindowAttribute(h, 20, &dark, sizeof(dark));
    const COLORREF border = col::accentDeep; DwmSetWindowAttribute(h, 34, &border, sizeof(border));
}
inline int SystemDpi() { HDC dc = GetDC(nullptr); const int d = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96; if (dc) ReleaseDC(nullptr, dc); return d > 0 ? d : 96; }

// ---------------------------------------------------------------- floating intro (Anubis, glitches out)
struct Intro { HWND wnd = nullptr; Px img; Canvas canvas; int pad = 0; DWORD start = 0; };
inline Intro& IntroS() { static Intro i; return i; }
constexpr DWORD kIntroIn = 700, kIntroHold = 1300, kIntroOut = 950;
inline void IntroFrame() {
    Intro& in = IntroS();
    const DWORD t = GetTickCount() - in.start;
    FxParams fx;
    if (t < kIntroIn) { const float a = static_cast<float>(t) / kIntroIn; fx.bright = a * a * (3 - 2 * a); }
    else if (t < kIntroIn + kIntroHold) { fx.bright = 1.0f; const DWORD h = t - kIntroIn; if (h > kIntroHold - 260 && h < kIntroHold - 200) { fx.glitch = 0.35f; fx.seed = t / 40; } }
    else {
        const float uu = std::min(1.0f, static_cast<float>(t - kIntroIn - kIntroHold) / kIntroOut);
        fx.glitch = 0.35f + 0.65f * uu; fx.seed = Hash(t / 45 + 7); fx.bright = 1.0f - uu * uu;
        if (Rand01(t / 45 + 999) < 0.18f * uu) fx.bright *= 0.25f;
    }
    Compose(in.img, nullptr, in.canvas, in.pad, fx);
    HDC screen = GetDC(nullptr); HDC mem = CreateCompatibleDC(screen); HGDIOBJ old = SelectObject(mem, in.canvas.bmp);
    BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; POINT src{0, 0}; SIZE sz{in.canvas.w, in.canvas.h};
    UpdateLayeredWindow(in.wnd, screen, nullptr, &sz, mem, &src, 0, &bf, ULW_ALPHA);
    SelectObject(mem, old); DeleteDC(mem); ReleaseDC(nullptr, screen);
}
inline LRESULT CALLBACK IntroProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) {
        IntroFrame();
        if (GetTickCount() - IntroS().start >= kIntroIn + kIntroHold + kIntroOut) { KillTimer(h, 1); DestroyWindow(h); }
        return 0;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}
inline void RunIntro(HINSTANCE inst, const wchar_t* res) {
    Intro& in = IntroS();
    const int dpi = SystemDpi();
    Image32 im = LoadImageRes(res, MulDiv(340, dpi, 96), MulDiv(340, dpi, 96));
    if (!im.bmp) return;
    in.img = ToPixels(im); DeleteObject(im.bmp);
    if (in.img.p.empty()) return;
    in.pad = in.img.w / 7;
    in.canvas = MakeCanvas(in.img.w + 2 * in.pad, in.img.h + 2 * in.pad);
    if (!in.canvas.bmp) return;
    WNDCLASSEXW wc{sizeof(wc)}; wc.lpfnWndProc = IntroProc; wc.hInstance = inst; wc.lpszClassName = L"AnkhCoreIntro";
    RegisterClassExW(&wc);
    const int x = (GetSystemMetrics(SM_CXSCREEN) - in.canvas.w) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - in.canvas.h) / 2;
    in.wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT, wc.lpszClassName, L"AnkhCore", WS_POPUP,
                             x, y, in.canvas.w, in.canvas.h, nullptr, nullptr, inst, nullptr);
    if (!in.wnd) { DeleteObject(in.canvas.bmp); return; }
    in.start = GetTickCount();
    IntroFrame();
    ShowWindow(in.wnd, SW_SHOWNOACTIVATE);
    SetTimer(in.wnd, 1, 15, nullptr);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    DeleteObject(in.canvas.bmp);
}

// ---------------------------------------------------------------- drawing context (immediate mode)
struct Ctx {
    Dc dc; Ui& u; int x, y, w; RECT clip; bool busy = false;
    bool allowRowGrid = false;
    bool gridOpen = false;
    int gridRowTop = 0, gridCol0H = 0, gridExpectedY = 0;
    int S(int v) const { return u.S(v); }
    bool Visible(const RECT& r) const { return r.bottom > clip.top && r.top < clip.bottom; }
    inline void Hit(const RECT& r, std::function<void()> fn) {
        RECT i; if (IntersectRect(&i, &r, &clip)) u.Add(i, std::move(fn));
    }
    // Long press or right click on the same place: the second action (call it after Hit for that place).
    inline void HitAlt(const RECT& r, std::function<void()> fn) {
        RECT i; if (IntersectRect(&i, &r, &clip)) u.AddAlt(i, std::move(fn));
    }
    bool Hover(const RECT& r) const { RECT i; return IntersectRect(&i, &r, &clip) && u.Over(i); }
};
inline void Section(Ctx& c, const std::wstring& rawTitle, const std::wstring& rawSub = L"") {
    const auto& title = UiLabel(rawTitle);
    const auto& sub = UiLabel(rawSub);
    if (UiArabicText(title)) {
        c.gridOpen = false;
        c.y += c.S(10);
        const bool hud = ActiveTheme().isHud || ActiveTheme().isChamfered;
        const bool modern = !ActiveTheme().isClassic;
        if (modern) {
            RECT bar{c.x + c.w - c.S(4), c.y + c.S(4), c.x + c.w, c.y + c.S(22)};
            if (hud) Halo(c.dc, bar.left + c.S(2), (bar.top + bar.bottom) / 2, c.S(12), col::accent, .28f);
            Round(c.dc, bar, c.S(4), col::accent, col::accent);
            Text(c.dc, title, RECT{c.x, c.y, c.x + c.w - c.S(12), c.y + c.S(28)}, c.u.f.h2, col::text, DT_RTLREADING | DT_RIGHT | DT_SINGLELINE | DT_END_ELLIPSIS);
            const int tw = TextWidth(c.dc, title, c.u.f.h2);
            const int rx1 = c.x + c.w - c.S(22) - tw;
            if (rx1 > c.x + c.S(24)) {
                const int ly = c.y + c.S(14);
                Line(c.dc, c.x + c.S(8), ly, rx1, ly, Mix(col::panel, hud ? col::accent : col::border, hud ? .38 : .55));
                if (hud) DrawDot(c.dc, c.x + c.S(3), ly - c.S(2), c.S(5), col::accent);
            }
        } else {
            Text(c.dc, title, RECT{c.x, c.y, c.x + c.w, c.y + c.S(28)}, c.u.f.h2, col::text, DT_RTLREADING | DT_RIGHT | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        c.y += c.S(28);
        if (!sub.empty()) {
            int h = TextHeight(c.dc, sub, c.w, c.u.f.small);
            Text(c.dc, sub, RECT{c.x, c.y, c.x + c.w, c.y + h}, c.u.f.small, col::sub, DT_WORDBREAK | DT_RIGHT | (UiArabicText(sub) ? DT_RTLREADING : 0));
            c.y += h + c.S(4);
        }
        c.y += c.S(8);
        return;
    }
    c.gridOpen = false;
    c.y += c.S(10);
    const bool hud = ActiveTheme().isHud || ActiveTheme().isChamfered;
    const bool modern = !ActiveTheme().isClassic;
    if (modern) {
        RECT bar{c.x, c.y + c.S(4), c.x + c.S(4), c.y + c.S(22)};
        if (hud) Halo(c.dc, bar.left + c.S(2), (bar.top + bar.bottom) / 2, c.S(12), col::accent, .28f);
        Round(c.dc, bar, c.S(4), col::accent, col::accent);
        Text(c.dc, title, RECT{c.x + c.S(12), c.y, c.x + c.w, c.y + c.S(26)}, c.u.f.h2, col::text);
        const int tw = TextWidth(c.dc, title, c.u.f.h2);
        const int lx0 = c.x + c.S(22) + tw;
        if (lx0 < c.x + c.w - c.S(24)) {
            const int ly = c.y + c.S(14);
            Line(c.dc, lx0, ly, c.x + c.w - c.S(8), ly, Mix(col::panel, hud ? col::accent : col::border, hud ? .38 : .55));
            if (hud) DrawDot(c.dc, c.x + c.w - c.S(8), ly - c.S(2), c.S(5), col::accent);
        }
    } else {
        Text(c.dc, title, RECT{c.x, c.y, c.x + c.w, c.y + c.S(26)}, c.u.f.h2, col::text);
    }
    c.y += c.S(26);
    if (!sub.empty()) { const int h = TextHeight(c.dc, sub, c.w, c.u.f.small); Text(c.dc, sub, RECT{c.x, c.y, c.x + c.w, c.y + h}, c.u.f.small, col::sub, DT_WORDBREAK); c.y += h + c.S(4); }
    c.y += c.S(8);
}
inline void Chip(Ctx& c, int x, int y, const std::wstring& s, COLORREF color, bool dot = false) {
    const int dotPad = dot ? c.S(10) : 0;
    const int w = TextWidth(c.dc, s, c.u.f.tiny) + c.S(16) + dotPad;
    const int h = c.S(19);
    RECT r{x, y, x + w, y + h};
    const bool classic = ActiveTheme().isClassic;
    const bool hud = ActiveTheme().isHud;
    const bool muted = (color == col::sub || color == col::faint);
    const COLORREF fill = classic ? Mix(col::panel, color, 0.16) : hud ? Mix(col::bg, color, muted ? 0.12 : 0.20) : (muted ? Mix(col::panel, col::panel2, 0.55) : Mix(col::panel, color, 0.14));
    const COLORREF bdr = classic ? Mix(col::panel, color, 0.6) : hud ? Mix(col::panel, color, muted ? 0.40 : 0.72) : (muted ? Mix(col::panel, col::border, 0.35) : Mix(col::panel, color, 0.28));
    if (c.dc.d2d() && !classic) {
        const float rr = h / 2.f;
        const D2D1_RECT_F q = D2DRect(r);
        c.dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(q, rr, rr), c.dc.d->Brush(fill, hud ? 0.82f : (muted ? 0.55f : 0.72f)));
        c.dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f), rr - .5f, rr - .5f), c.dc.d->Brush(bdr, hud ? 0.85f : (muted ? 0.45f : 0.65f)));
    } else {
        Round(c.dc, r, h, fill, bdr);
    }
    if (dot) DrawDot(c.dc, x + c.S(7), y + (h - c.S(5)) / 2, c.S(5), color);
    Text(c.dc, s, RECT{r.left + dotPad, r.top, r.right, r.bottom}, c.u.f.tiny, color, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}
struct BtnSpec { std::wstring label; Btn kind; bool enabled; std::function<void()> fn; };
// Generic row: title, description, chips; right side: toggle, checkbox or buttons.
struct RowSpec {
    std::wstring title, desc; std::vector<std::pair<std::wstring, COLORREF>> chips;
    int toggle = -1; bool enabled = true; std::function<void()> onToggle;   // toggle: -1 none, 0/1 state
    std::vector<BtnSpec> buttons; std::wstring right; COLORREF rightColor = col::sub;
    int check = -1; std::function<void()> onCheck; const wchar_t* icon = nullptr; COLORREF iconColor = col::accent;
};
// Chips flow left to right and wrap inside `width`. Returns the number of lines; `place` (when given) gets each chip's offset.
inline int ChipFlow(Ctx& c, const std::vector<std::pair<std::wstring, COLORREF>>& chips, int width,
                    const std::function<void(size_t, int, int, bool)>& place = nullptr) {
    int x = 0, line = 0;
    for (size_t i = 0; i < chips.size(); ++i) {
        const auto& ch = chips[i];
        const bool isLive = (ch.second == col::ok && (ch.first == L"Live" || ch.first.find(L"active") != std::wstring::npos || ch.first == L"Active"));
        const int w = TextWidth(c.dc, ch.first, c.u.f.tiny) + c.S(isLive ? 26 : 16);
        if (x > 0 && x + w > width) { x = 0; ++line; }
        if (place) place(i, x, line, isLive);
        x += w + c.S(8);
    }
    return chips.empty() ? 0 : line + 1;
}
inline void Row(Ctx& c, const RowSpec& source) {
    RowSpec localized;
    if (arabicUi) {
        localized = source;
        localized.title = UiLabel(source.title);
        localized.desc = UiLabel(source.desc);
        for (auto& ch : localized.chips) ch.first = UiLabel(ch.first);
        for (auto& b : localized.buttons) b.label = UiLabel(b.label);
    }
    const RowSpec& r = arabicUi ? localized : source;
    int rightW = 0;
    if (r.toggle >= 0) rightW = c.S(60);
    for (const auto& b : r.buttons) rightW += std::max(c.S(96), TextWidth(c.dc, b.label, c.u.f.btn) + c.S(28)) + c.S(8);
    if (!r.right.empty()) rightW += TextWidth(c.dc, r.right, c.u.f.small) + c.S(16);

    const int gap = c.S(12);
    const int colW = (c.w - gap) / 2;
    const int lead = c.S(18) + (r.check >= 0 ? c.S(32) : 0) + (r.icon ? c.S(46) : 0);
    // a half-width card is only used when its chips fit on one line there; a busy row gets the full width
    const bool useGrid = c.allowRowGrid && c.w >= c.S(720) && r.buttons.size() <= 1 &&
                         r.desc.size() <= 165 && r.desc.find(L'\n') == std::wstring::npos &&
                         ChipFlow(c, r.chips, colW - lead - rightW - c.S(18)) <= 1;
    const bool isCol1 = useGrid && c.gridOpen && (c.y == c.gridExpectedY);
    const int rowX = useGrid ? ((isCol1 != arabicUi) ? (c.x + colW + gap) : c.x) : c.x;
    const int rowW = useGrid ? colW : c.w;
    const int rowY = (useGrid && isCol1) ? c.gridRowTop : c.y;

    const int lx = rowX + c.S(18) + (r.check >= 0 ? c.S(32) : 0) + (r.icon ? c.S(46) : 0);
    const int tw = std::max(c.S(80), rowW - (lx - rowX) - rightW - c.S(18));
    const int descH = TextHeight(c.dc, r.desc, tw, c.u.f.small);
    const int chipLines = ChipFlow(c, r.chips, tw);
    int h = std::max(c.S(useGrid ? 84 : 60), c.S(14) + c.S(22) + descH + c.S(14) + chipLines * c.S(23));
    if (useGrid && isCol1) h = std::max(h, c.gridCol0H);

    // Reflect rectangles before drawing and hit testing. Keep the glyphs themselves upright.
    const auto leftAt = [=](int x, int width) { return arabicUi ? rowX + rowW - (x - rowX) - width : x; };
    const auto place = [&](RECT rect) {
        const int width = rect.right - rect.left;
        rect.left = leftAt(rect.left, width);
        rect.right = rect.left + width;
        return rect;
    };
    RECT box{rowX, rowY, rowX + rowW, rowY + h};
    if (c.Visible(box)) {
        const bool hov = c.Hover(box);
        const float ht = c.u.Tween(rowX, rowY, 6, hov, 130, Ease::OutCubic);
        const bool hud = ActiveTheme().isHud;
        if (c.dc.d2d() && !ActiveTheme().isClassic) {
            Round(c.dc, box, c.S(28), col::panel, col::border);
            if (ht > .01f && !ActiveTheme().isChamfered) {
                const D2D1_RECT_F q = D2DRect(box);
                const float rr = std::min(c.S(28) / 2.f, (q.bottom - q.top) / 2.f);
                c.dc.d->dc->FillRoundedRectangle(D2D1::RoundedRect(q, rr, rr), c.dc.d->Brush(hud ? col::accent : RGB(255, 255, 255), (hud ? 0.065f : 0.048f) * ht));
                const COLORREF rimCol = hud ? col::borderHi : RGB(255, 255, 255);
                if (auto* eg = c.dc.d->Gradient(rimCol, (hud ? 0.45f : 0.22f) * ht, rimCol, (hud ? 0.12f : 0.04f) * ht, D2D1::Point2F(q.left, q.top), D2D1::Point2F(q.left, q.bottom)))
                    c.dc.d->dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f), std::max(0.f, rr - .5f), std::max(0.f, rr - .5f)), eg);
            } else if (ht > .01f && ActiveTheme().isChamfered) {
                DrawChamfered(c.dc, box, c.S(12), col::accent, 0.07f * ht, col::borderHi, 0.55f * ht);
            }
        } else {
            Round(c.dc, box, c.S(28), hov ? col::panel2 : col::panel, hov ? Mix(col::border, col::accent, 0.35) : col::border);
        }
        if (r.check >= 0) {
            const int cy = rowY + (h - c.S(20)) / 2;
            DrawCheck(c.u, c.dc, leftAt(rowX + c.S(18), c.S(20)), cy, r.check == 1, r.enabled, hov);
            c.Hit(place(RECT{rowX, rowY, lx, rowY + h}), r.onCheck);
        }
        if (r.icon) {
            const int ibSz = c.S(34), ibX = leftAt(lx - c.S(44), ibSz), ibY = rowY + (h - ibSz) / 2;
            RECT ib{ibX, ibY, ibX + ibSz, ibY + ibSz};
            if (hud && c.dc.d2d()) {
                Halo(c.dc, ibX + ibSz / 2, ibY + ibSz / 2, ibSz * 3 / 4, r.iconColor, 0.20f);
                Round(c.dc, ib, c.S(16), Mix(col::bg, r.iconColor, 0.14), Mix(col::border, r.iconColor, 0.78));
            } else {
                Round(c.dc, ib, c.S(16), col::overlay, Mix(col::border, r.iconColor, 0.38));
            }
            Text(c.dc, r.icon, ib, c.u.f.icon, r.iconColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        int ty = rowY + c.S(13);
        Text(c.dc, r.title, place(RECT{lx, ty, lx + tw, ty + c.S(22)}), c.u.f.btn, r.enabled ? col::text : col::faint, DT_SINGLELINE | DT_END_ELLIPSIS);
        ty += c.S(22);
        if (descH) { Text(c.dc, r.desc, place(RECT{lx, ty, lx + tw, ty + descH}), c.u.f.small, col::sub, DT_WORDBREAK); ty += descH + c.S(4); }
        ChipFlow(c, r.chips, tw, [&](size_t i, int dx, int line, bool isLive) {
            const int chipX = arabicUi ? leftAt(lx + dx, TextWidth(c.dc, r.chips[i].first, c.u.f.tiny) + c.S(isLive ? 26 : 16)) : lx + dx;
            Chip(c, chipX, ty + line * c.S(23), r.chips[i].first, r.chips[i].second, isLive);
        });
        int rx = rowX + rowW - c.S(18);
        if (r.toggle >= 0) {
            rx -= c.S(42);
            RECT tr{rx, rowY + (h - c.S(22)) / 2, rx + c.S(42), rowY + (h + c.S(22)) / 2};
            tr = place(tr);
            DrawToggle(c.u, c.dc, tr.left, tr.top, r.toggle == 1, r.enabled && !c.busy, c.Hover(tr));
            if (r.enabled && r.onToggle) c.Hit(place(RECT{rx - c.S(10), rowY, rx + c.S(52), rowY + h}), r.onToggle);
            rx -= c.S(18);
        }
        for (auto it = r.buttons.rbegin(); it != r.buttons.rend(); ++it) {
            const int bw = std::max(c.S(96), TextWidth(c.dc, it->label, c.u.f.btn) + c.S(28));
            RECT br{rx - bw, rowY + (h - c.S(34)) / 2, rx, rowY + (h + c.S(34)) / 2};
            const bool en = it->enabled && !c.busy;
            br = place(br);
            DrawButton(c.u, c.dc, br, it->label, it->kind, en, c.Hover(br));
            if (en && it->fn) c.Hit(br, it->fn);
            rx -= bw + c.S(8);
        }
        if (!r.right.empty()) {
            const int w = TextWidth(c.dc, r.right, c.u.f.small);
            Text(c.dc, r.right, place(RECT{rx - w, rowY, rx, rowY + h}), c.u.f.small, r.rightColor, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
    }
    if (!useGrid) {
        c.y = rowY + h + c.S(8);
        c.gridOpen = false;
    } else if (!isCol1) {
        c.gridOpen = true;
        c.gridRowTop = rowY;
        c.gridCol0H = h;
        c.y = rowY + h + c.S(10);
        c.gridExpectedY = c.y;
    } else {
        c.gridOpen = false;
        c.y = c.gridRowTop + std::max(c.gridCol0H, h) + c.S(10);
    }
}
inline void Buttons(Ctx& c, const std::vector<BtnSpec>& bs) {
    c.gridOpen = false;
    int x = c.x;
    for (const auto& b : bs) {
        const int bw = std::min(c.w, std::max(c.S(120), TextWidth(c.dc, UiLabel(b.label), c.u.f.btn) + c.S(32)));
        if (x > c.x && x + bw > c.x + c.w) { x = c.x; c.y += c.S(46); }   // wrap instead of running off the page
        RECT br{x, c.y, x + bw, c.y + c.S(38)};
        if (arabicUi) { br.right = c.x+c.w-(x-c.x); br.left = br.right-bw; }
        if (c.Visible(br)) { const bool en = b.enabled && !c.busy; DrawButton(c.u, c.dc, br, UiLabel(b.label), b.kind, en, c.Hover(br)); if (en && b.fn) c.Hit(br, b.fn); }
        x += bw + c.S(10);
    }
    c.y += c.S(38) + c.S(12);
}
inline void Para(Ctx& c, const std::wstring& source, HFONT f, COLORREF color) {
    const auto& s = UiLabel(source);
    c.gridOpen = false;
    const int h = TextHeight(c.dc, s, c.w, f);
    Text(c.dc, s, RECT{c.x, c.y, c.x + c.w, c.y + h}, f, color, DT_WORDBREAK);
    c.y += h + c.S(10);
}

}  // namespace ak
