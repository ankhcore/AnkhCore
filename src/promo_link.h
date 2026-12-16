// promo_link.h - 4.1.0.3 (owner): the header button the owner controls from a file on GitHub, with no new version.
// 4.1.0.5 (owner): sponsors. promo.json on main of ankhcore/AnkhCore:
//   {"enabled": true, "sponsors": [
//      {"name": "Shop", "note": "Thanks", "links": [{"platform": "website", "url": "https://..."}, {"platform": "facebook", "url": "https://..."}]},
//      {"name": "Other", "links": [...]} ]}
// Each sponsor: a name, an optional short note and up to 4 link icons (4.1.0.5 itself shows 3). The first one sits in the header; with the mouse
// on it, the others drop down under it the same way. A sponsor with "enabled": false is skipped.
// The 4.1.0.3 form {"enabled": true, "platform": "...", "name": "...", "url": "...", "note": "..."} still works (one sponsor, one link).
// platform: website, facebook, instagram, youtube, tiktok, whatsapp, telegram, x, email, github, patreon, paypal.
// 4.1.0.7 (owner): a link may carry "tip" (the word shown with the mouse on its icon; without it the platform's own name);
// a sponsor may carry "place": "header" (default) or "about" (a row of buttons on the About page instead).
// enabled false, or the file gone = no button.
// Included from app.cpp after eng_appupdate.h and the UI helpers.
#pragma once

void HoverStorySet(const std::wstring& key, const std::wstring& icon, const std::wstring& title, const std::wstring& desc, bool on, int scene);   // mod_preview.h
struct PromoLink { std::wstring platform, url, tip; };
struct PromoSponsor { std::wstring name, note; std::vector<PromoLink> links; bool about = false, anubis = false; };   // anubis: "place": "anubis" (his profile)
// 4.1.0.7 (owner): the header has AnkhCore's own buttons (YouTube, GitHub, Support with Patreon/PayPal) and every other sponsor
// lives on the About page, unless promo.json gives it "place": "header". An entry with "legacy": true is only for older versions.
inline std::wstring g_promoTip; inline RECT g_promoTipAt{};   // the hovered icon's word, drawn after the page
inline std::mutex g_promoMx;
inline std::vector<PromoSponsor> g_promo;
inline std::atomic<bool> g_promoBusy{false};
inline ULONGLONG g_promoAt = 0;
inline RECT g_promoHead{}, g_promoDrop{};   // where the header pill and the drop-down were last drawn
inline int g_promoRight = 0, g_promoTop = 0;

inline std::string PromoField(const std::string& j, const char* key) {
    const std::string k = std::string("\"") + key + "\"";
    size_t p = j.find(k); if (p == std::string::npos) return {};
    p = j.find(':', p + k.size()); if (p == std::string::npos) return {};
    p = j.find_first_not_of(" \t\r\n", p + 1); if (p == std::string::npos) return {};
    if (j[p] != '"') { const size_t e = j.find_first_of(",}\r\n \t", p); return j.substr(p, e == std::string::npos ? std::string::npos : e - p); }
    std::string v;
    for (++p; p < j.size() && j[p] != '"'; ++p) { if (j[p] == '\\' && p + 1 < j.size()) ++p; v.push_back(j[p]); }
    return v;
}
// The objects of the array named `key` (top level of `j`), as text, braces matched, strings respected.
inline std::vector<std::string> PromoObjects(const std::string& j, const char* key) {
    std::vector<std::string> out;
    const size_t k = j.find(std::string("\"") + key + "\"");
    if (k == std::string::npos) return out;
    size_t p = j.find('[', k);
    if (p == std::string::npos) return out;
    int depth = 0; bool str = false; size_t start = 0;
    for (++p; p < j.size(); ++p) {
        const char c = j[p];
        if (str) { if (c == '\\') ++p; else if (c == '"') str = false; continue; }
        if (c == '"') str = true;
        else if (c == '{') { if (depth++ == 0) start = p; }
        else if (c == '}') { if (--depth == 0) out.push_back(j.substr(start, p - start + 1)); }
        else if (c == ']' && depth == 0) break;
    }
    return out;
}
inline bool PromoUrlOk(const std::string& u) { return u.rfind("https://", 0) == 0 || u.rfind("mailto:", 0) == 0; }

// Asks at most every 5 minutes, off the UI thread. A network failure keeps what is shown.
inline void PromoRefresh() {
    const ULONGLONG now = GetTickCount64();
    if (kTestBuild || g_promoBusy.load() || (g_promoAt && now - g_promoAt < 5 * 60 * 1000)) return;
    g_promoAt = now; g_promoBusy = true;
    std::thread([] {
        int status = 0; std::string body;
        const bool ok = ak::AuHttpGet("https://raw.githubusercontent.com/ankhcore/AnkhCore/main/promo.json", status, &body, nullptr, 32 * 1024);
        if (ok && (status == 200 || status == 404)) {
            std::vector<PromoSponsor> list;
            if (status == 200 && PromoField(body, "enabled") == "true") {
                const auto sponsors = PromoObjects(body, "sponsors");
                for (const std::string& o : sponsors) {
                    if (PromoField(o, "enabled") == "false" || PromoField(o, "legacy") == "true" || list.size() >= 6) continue;
                    PromoSponsor s; s.name = Utf8ToW(PromoField(o, "name")).substr(0, 24); s.note = Utf8ToW(PromoField(o, "note")).substr(0, 40);
                    const std::string place = PromoField(o, "place");
                    s.anubis = place == "anubis";
                    s.about = place != "header" && !s.anubis;   // 4.1.0.7: About unless the header or Anubis's profile is asked for
                    for (const std::string& l : PromoObjects(o, "links")) {
                        const std::string u = PromoField(l, "url");
                        if (PromoUrlOk(u) && s.links.size() < 4) s.links.push_back({Lower(Utf8ToW(PromoField(l, "platform"))), Utf8ToW(u), Utf8ToW(PromoField(l, "tip")).substr(0, 48)});
                    }
                    if (!s.name.empty() && !s.links.empty()) list.push_back(std::move(s));
                }
                if (sponsors.empty()) {   // the 4.1.0.3 form
                    const std::string url = PromoField(body, "url");
                    PromoSponsor s; s.name = Utf8ToW(PromoField(body, "name")).substr(0, 24); s.note = Utf8ToW(PromoField(body, "note")).substr(0, 40);
                    if (PromoUrlOk(url) && !s.name.empty()) { s.links.push_back({Lower(Utf8ToW(PromoField(body, "platform"))), Utf8ToW(url), L""}); list.push_back(std::move(s)); }
                }
            }
            { std::lock_guard<std::mutex> lk(g_promoMx); g_promo = std::move(list); }
            if (g_wnd) InvalidateRect(g_wnd, nullptr, FALSE);
        }
        g_promoBusy = false;
    }).detach();
}

inline COLORREF PromoTone(const std::wstring& p) {
    return p == L"facebook" ? RGB(24, 119, 242) : p == L"youtube" ? RGB(255, 40, 40) : p == L"whatsapp" ? RGB(37, 211, 102) :
           p == L"tiktok" ? RGB(255, 60, 110) : p == L"instagram" ? RGB(225, 48, 108) : p == L"telegram" ? RGB(42, 171, 238) :
           p == L"x" ? RGB(120, 120, 120) : p == L"patreon" ? RGB(255, 66, 77) : p == L"paypal" ? RGB(0, 112, 186) :
           p == L"github" ? RGB(110, 84, 148) : col::accent;
}
inline std::wstring PromoTipOf(const PromoLink& l) {
    if (!l.tip.empty()) return l.tip;
    const std::wstring& p = l.platform;
    return p == L"patreon" ? L"Support monthly on Patreon" : p == L"paypal" ? L"Donate with PayPal" : p == L"facebook" ? L"Facebook" :
           p == L"whatsapp" ? L"WhatsApp" : p == L"github" ? L"GitHub" : p == L"youtube" ? L"YouTube" : p == L"instagram" ? L"Instagram" :
           p == L"tiktok" ? L"TikTok" : p == L"telegram" ? L"Telegram" : p == L"x" ? L"X" : p == L"email" ? L"Email" : L"Website";
}
inline void PromoGlyph(const std::wstring& p, const wchar_t*& g, bool& symbol) {
    symbol = true;
    if (p == L"facebook") { g = L"f"; symbol = false; } else if (p == L"youtube") { g = L"\x25B6"; symbol = false; }
    else if (p == L"tiktok") { g = L"\x266A"; symbol = false; } else if (p == L"x") { g = L"X"; symbol = false; }
    else if (p == L"telegram") { g = L"\x2708"; symbol = false; } else if (p == L"whatsapp") g = L"\xE717";
    else if (p == L"instagram") g = L"\xE722"; else if (p == L"email") g = L"\xE715";
    else if (p == L"patreon") g = L"\xEB51"; else if (p == L"paypal") g = L"\xE8C7"; else if (p == L"github") g = L"\xE943"; else g = L"\xE774";
}
inline void PromoOpen(const std::wstring& url) { if (!TestGuard(L"Open a link")) ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }

// One sponsor pill ending at `right`: [icons][name][note]. Returns its rect (empty when it does not fit after minLeft).
inline RECT PromoPill(Dc dc, const PromoSponsor& s, int right, int top, int bottom, int minLeft, bool allowNote) {
    const int h = bottom - top, pad = g_ui.S(6), icon = h - 2 * pad;
    const int icons = static_cast<int>(s.links.size()) * (icon + g_ui.S(4));
    const int nameW = TextWidth(dc, s.name, g_ui.f.small);
    int noteW = (!allowNote || s.note.empty()) ? 0 : TextWidth(dc, s.note, g_ui.f.small) + g_ui.S(8);
    int w = pad + icons + g_ui.S(4) + nameW + noteW + g_ui.S(14);
    if (right - w - g_ui.S(238) < minLeft) { w -= noteW; noteW = 0; }   // the search box keeps its room
    if (right - w < minLeft) return RECT{};
    const RECT r{right - w, top, right, bottom};
    const bool hov = g_ui.Over(r);
    Round(dc, r, g_ui.S(28), hov ? col::panel2 : col::panel, hov ? col::borderHi : col::border);   // the search box's pill
    int x = r.left + pad;
    for (const PromoLink& l : s.links) {
        const RECT ic{x, top + pad, x + icon, top + pad + icon};
        const COLORREF tone = PromoTone(l.platform);
        const bool on = g_ui.Over(ic);
        if (on) { g_promoTip = PromoTipOf(l); g_promoTipAt = ic; }
        Round(dc, ic, icon, Mix(col::panel, tone, on ? .95 : .65), Mix(col::panel, tone, on ? .95 : .65));
        const wchar_t* g; bool symbol; PromoGlyph(l.platform, g, symbol);
        Text(dc, g, ic, symbol ? g_ui.f.icon : g_ui.f.btn, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        x += icon + g_ui.S(4);
    }
    bool rtl = false; for (wchar_t ch : s.note) if (ch >= 0x0590 && ch <= 0x08FF) rtl = true;   // an Arabic note reads from the right
    const int textLeft = x + g_ui.S(2);
    const int nameLeft = rtl ? textLeft : textLeft + noteW, noteLeft = rtl ? textLeft + nameW + g_ui.S(8) : textLeft;
    if (noteW) Text(dc, s.note, RECT{noteLeft, top, noteLeft + noteW - g_ui.S(6), bottom}, g_ui.f.small, hov ? col::text : col::sub, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    Text(dc, s.name, RECT{nameLeft, top, nameLeft + nameW + g_ui.S(4), bottom}, g_ui.f.small, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    // the pill opens the first link; each icon opens its own (added after, so it wins)
    const std::wstring first = s.links.front().url;
    g_ui.Add(r, [first] { PromoOpen(first); });
    x = r.left + pad;
    for (const PromoLink& l : s.links) {
        const std::wstring url = l.url;
        g_ui.Add(RECT{x, top + pad, x + icon, top + pad + icon}, [url] { PromoOpen(url); });
        x += icon + g_ui.S(4);
    }
    return r;
}

// 4.1.0.7 (owner): AnkhCore's own buttons in the header: YouTube (the tutorials), GitHub, and Support, which opens a small menu
// with Patreon and PayPal. Each icon says what it does with the mouse on it.
inline bool g_supportOpen = false;
inline RECT g_supportMenu{};   // g_supportBtn is declared in anubis_ui.h (the activity pill sits under it)
inline int PromoOwnDraw(Dc dc, int right, int top, int bottom, int minLeft) {
    const int h = bottom - top, pad = g_ui.S(5), icon = h - 2 * pad;
    const std::wstring sup = L"Support";
    const int supW = TextWidth(dc, sup, g_ui.f.small) + icon + g_ui.S(22);
    const int w = pad + 2 * (icon + g_ui.S(4)) + supW + pad;
    if (right - w < minLeft) { g_supportBtn = RECT{}; return right; }
    const RECT r{right - w, top, right, bottom};
    Round(dc, r, g_ui.S(28), col::panel, col::border);
    struct Own { const wchar_t* platform; const wchar_t* tip; const wchar_t* url; };
    const Own own[2] = {{L"youtube", L"AnkhCore tutorials on YouTube", kLinks[3].url}, {L"github", L"AnkhCore on GitHub (releases, source, issues)", kGitHubLink.url}};
    int x = r.left + pad;
    for (const Own& o : own) {
        const RECT ic{x, top + pad, x + icon, top + pad + icon};
        const COLORREF tone = PromoTone(o.platform);
        const bool on = g_ui.Over(ic);
        if (on) { g_promoTip = o.tip; g_promoTipAt = ic; }
        if (on) HoverStorySet(std::wstring(L"own:") + o.platform, o.platform == std::wstring(L"youtube") ? L"\xE714" : L"\xE943",
                              o.platform == std::wstring(L"youtube") ? L"YouTube" : L"GitHub", o.tip, false, -1);
        Round(dc, ic, icon, Mix(col::panel, tone, on ? .95 : .65), Mix(col::panel, tone, on ? .95 : .65));
        const wchar_t* g; bool symbol; PromoGlyph(o.platform, g, symbol);
        Text(dc, g, ic, symbol ? g_ui.f.icon : g_ui.f.btn, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        const std::wstring url = o.url;
        g_ui.Add(ic, [url] { PromoOpen(url); });
        x += icon + g_ui.S(4);
    }
    g_supportBtn = RECT{x, top + pad, r.right - pad, top + pad + icon};
    const bool on = g_ui.Over(g_supportBtn) || g_supportOpen;
    const COLORREF heart = PromoTone(L"patreon");
    Round(dc, g_supportBtn, icon, Mix(col::panel, heart, on ? .55 : .28), Mix(col::panel, heart, on ? .9 : .55));
    Text(dc, L"\xEB51", RECT{g_supportBtn.left + g_ui.S(4), g_supportBtn.top, g_supportBtn.left + g_ui.S(4) + icon, g_supportBtn.bottom}, g_ui.f.icon, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    Text(dc, sup, RECT{g_supportBtn.left + icon + g_ui.S(6), g_supportBtn.top, g_supportBtn.right - g_ui.S(6), g_supportBtn.bottom}, g_ui.f.small, col::text, DT_VCENTER | DT_SINGLELINE);
    if (g_ui.Over(g_supportBtn) && !g_supportOpen) { g_promoTip = L"Support AnkhCore: Patreon or PayPal"; g_promoTipAt = g_supportBtn; }
    if (g_ui.Over(g_supportBtn)) HoverStorySet(L"own:support", L"\xEB51", L"Support AnkhCore", L"Patreon or PayPal. Click to choose.", false, -1);
    g_ui.Add(g_supportBtn, [] { g_supportOpen = !g_supportOpen; InvalidateRect(g_wnd, nullptr, FALSE); });
    return r.left - g_ui.S(10);
}
// The Support menu, drawn over the page: Patreon and PayPal. It closes when the mouse leaves it and the button.
inline void PromoSupportMenuDraw(Dc dc) {
    if (!g_supportOpen || g_supportBtn.right <= g_supportBtn.left) { g_supportOpen = false; g_supportMenu = RECT{}; return; }
    const int rowH = g_ui.S(40), w = g_ui.S(250), gap = g_ui.S(6);
    RECT cr; GetClientRect(g_wnd, &cr);
    const int l = std::clamp(static_cast<int>(g_supportBtn.right) - w, g_ui.S(6), static_cast<int>(cr.right) - w - g_ui.S(6));
    const RECT m{l, g_supportBtn.bottom + gap, l + w, g_supportBtn.bottom + gap + 2 * rowH + g_ui.S(12)};
    const RECT keep{std::min(m.left, g_supportBtn.left), g_supportBtn.top, std::max(m.right, g_supportBtn.right), m.bottom};
    if (!g_ui.Over(keep) && g_supportMenu.right > g_supportMenu.left) { g_supportOpen = false; g_supportMenu = RECT{}; return; }   // the mouse left it
    g_supportMenu = m;
    Round(dc, m, g_ui.S(18), col::overlay, col::borderHi);
    g_ui.Add(m, [] {});
    struct Item { const wchar_t* platform; const wchar_t* title; const wchar_t* desc; const wchar_t* url; };
    const Item items[2] = {{L"patreon", L"Patreon", L"Monthly support", kSupportLinks[0].url}, {L"paypal", L"PayPal", L"A one-time donation", kSupportLinks[1].url}};
    int y = m.top + g_ui.S(6);
    for (const Item& it : items) {
        const RECT row{m.left + g_ui.S(6), y, m.right - g_ui.S(6), y + rowH};
        const bool on = g_ui.Over(row);
        const COLORREF tone = PromoTone(it.platform);
        if (on) Round(dc, row, g_ui.S(14), Mix(col::overlay, tone, .25), Mix(col::overlay, tone, .6));
        const int ic = rowH - g_ui.S(10);
        const RECT icr{row.left + g_ui.S(6), row.top + g_ui.S(5), row.left + g_ui.S(6) + ic, row.top + g_ui.S(5) + ic};
        Round(dc, icr, ic, Mix(col::panel, tone, .85), Mix(col::panel, tone, .85));
        const wchar_t* g; bool symbol; PromoGlyph(it.platform, g, symbol);
        Text(dc, g, icr, symbol ? g_ui.f.icon : g_ui.f.btn, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        Text(dc, it.title, RECT{icr.right + g_ui.S(10), row.top + g_ui.S(3), row.right, row.top + rowH / 2 + g_ui.S(2)}, g_ui.f.small, col::text, DT_BOTTOM | DT_SINGLELINE);
        Text(dc, it.desc, RECT{icr.right + g_ui.S(10), row.top + rowH / 2 + g_ui.S(1), row.right, row.bottom - g_ui.S(2)}, g_ui.f.tiny, col::sub, DT_TOP | DT_SINGLELINE);
        const std::wstring url = it.url;
        g_ui.Add(row, [url] { g_supportOpen = false; PromoOpen(url); });
        y += rowH + g_ui.S(2);
    }
}

// Draws the first sponsor ending at `right`; returns the new right edge for whatever comes before it.
inline int PromoDraw(Dc dc, int right, int top, int bottom, int minLeft) {
    PromoRefresh();
    g_promoTip.clear();
    right = PromoOwnDraw(dc, right, top, bottom, minLeft);
    std::vector<PromoSponsor> list; { std::lock_guard<std::mutex> lk(g_promoMx); for (const auto& s : g_promo) if (!s.about && !s.anubis) list.push_back(s); }
    g_promoHead = RECT{};
    if (list.empty()) return right;
    const RECT r = PromoPill(dc, list.front(), right, top, bottom, minLeft, true);
    if (r.right <= r.left) return right;
    g_promoHead = r; g_promoRight = right; g_promoTop = bottom + g_ui.S(6);
    if (list.size() > 1) {   // a small count tells that more sponsors drop down under it
        const std::wstring more = L"+" + std::to_wstring(list.size() - 1);
        const int cw = TextWidth(dc, more, g_ui.f.tiny) + g_ui.S(10);
        const RECT c{r.right - cw, r.top - g_ui.S(6), r.right + g_ui.S(2), r.top + g_ui.S(10)};
        Round(dc, c, g_ui.S(16), Mix(col::panel, col::accent, .55), Mix(col::panel, col::accent, .8));
        Text(dc, more, c, g_ui.f.tiny, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    return r.left - g_ui.S(10);
}
// After the page: with the mouse on the header pill (or on the list), the other sponsors drop down under it, same pills.
inline void PromoTipDraw(Dc dc) {
    if (g_promoTip.empty() || !g_ui.Over(g_promoTipAt)) return;
    const int w = TextWidth(dc, g_promoTip, g_ui.f.small) + g_ui.S(20), h = g_ui.S(26);
    const int cx = (g_promoTipAt.left + g_promoTipAt.right) / 2;
    RECT cr; GetClientRect(g_wnd, &cr);
    const int l = std::clamp(cx - w / 2, g_ui.S(6), static_cast<int>(cr.right) - w - g_ui.S(6));
    const RECT r{l, g_promoTipAt.bottom + g_ui.S(8), l + w, g_promoTipAt.bottom + g_ui.S(8) + h};
    Round(dc, r, g_ui.S(16), col::overlay, col::borderHi);
    Text(dc, g_promoTip, r, g_ui.f.small, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}
inline void PromoDrawLate(Dc dc) {
    std::vector<PromoSponsor> list; { std::lock_guard<std::mutex> lk(g_promoMx); for (const auto& s : g_promo) if (!s.about && !s.anubis) list.push_back(s); }
    const bool open = list.size() > 1 && g_promoHead.right > g_promoHead.left &&
                      (g_ui.Over(g_promoHead) || (g_promoDrop.right > g_promoDrop.left && g_ui.Over(g_promoDrop)));
    if (!open) { g_promoDrop = RECT{}; PromoSupportMenuDraw(dc); if (!g_supportOpen) PromoTipDraw(dc); return; }
    const int h = g_promoHead.bottom - g_promoHead.top, gap = g_ui.S(6);
    RECT all{g_promoHead.left, g_promoHead.bottom, g_promoHead.right, g_promoHead.bottom};
    int y = g_promoTop;
    for (size_t i = 1; i < list.size(); ++i) {
        const RECT r = PromoPill(dc, list[i], g_promoRight, y, y + h, 0, true);
        if (r.right <= r.left) continue;
        all.left = std::min(all.left, r.left); all.bottom = r.bottom;
        y += h + gap;
    }
    g_promoDrop = all;   // includes the gap under the header pill, so the list stays open on the way down
    PromoSupportMenuDraw(dc);
    PromoTipDraw(dc);
}
// About page: the sponsors placed there, each a titled row of buttons (one per link, named by its word).
// 4.1.0.7: a link as a tile: coloured round icon and its name.
inline void PromoTile(Dc dc, const RECT& r, const std::wstring& platform, const std::wstring& label, const std::wstring& url) {
    const bool on = g_ui.Over(r);
    const COLORREF tone = PromoTone(platform);
    Round(dc, r, g_ui.S(16), on ? Mix(col::panel2, tone, .18) : col::panel2, on ? Mix(col::border, tone, .7) : col::border);
    const int ic = (r.bottom - r.top) - g_ui.S(14);
    const RECT icr{r.left + g_ui.S(8), r.top + g_ui.S(7), r.left + g_ui.S(8) + ic, r.top + g_ui.S(7) + ic};
    Round(dc, icr, ic, Mix(col::panel, tone, on ? .95 : .75), Mix(col::panel, tone, on ? .95 : .75));
    const wchar_t* g; bool symbol; PromoGlyph(platform, g, symbol);
    Text(dc, g, icr, symbol ? g_ui.f.icon : g_ui.f.btn, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    Text(dc, label, RECT{icr.right + g_ui.S(10), r.top, r.right - g_ui.S(8), r.bottom}, g_ui.f.text, on ? col::text : col::sub, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    g_ui.Add(r, [url] { PromoOpen(url); });
}
// About page (owner): left, AnkhCore's and the developer's own buttons; right, the sponsors' place (from promo.json).
inline void PromoAboutPanels(Ctx& c) {
    PromoRefresh();
    struct L { const wchar_t* platform; const wchar_t* label; const wchar_t* url; };
    const L mine[7] = {{L"facebook", L"AnkhCore page", kLinks[0].url}, {L"facebook", L"Developer (As3aD)", kLinks[1].url}, {L"whatsapp", L"WhatsApp", kLinks[2].url},
                       {L"youtube", L"YouTube tutorials", kLinks[3].url}, {L"github", L"GitHub", kGitHubLink.url},
                       {L"patreon", L"Patreon", kSupportLinks[0].url}, {L"paypal", L"PayPal", kSupportLinks[1].url}};
    std::vector<PromoSponsor> list; { std::lock_guard<std::mutex> lk(g_promoMx); for (const auto& s : g_promo) if (s.about) list.push_back(s); }
    const int gap = c.S(16), colW = (c.w - gap) / 2, tileH = c.S(46), tGap = c.S(8), head = c.S(58), pad = c.S(16);
    const int tileW = (colW - 2 * pad - tGap) / 2;
    const int leftH = head + 4 * (tileH + tGap) + pad;
    int rightH = head + pad;
    for (const auto& s : list) rightH += c.S(34) + ((static_cast<int>(s.links.size()) + 1) / 2) * (tileH + tGap) + c.S(6);
    if (list.empty()) rightH += c.S(90);
    const int H = std::max(leftH, rightH);
    const RECT lp{c.x, c.y, c.x + colW, c.y + H}, rp{c.x + colW + gap, c.y, c.x + c.w, c.y + H};
    Round(c.dc, lp, c.S(24), col::panel, col::border);
    Round(c.dc, rp, c.S(24), col::panel, col::border);
    Text(c.dc, L"AnkhCore & the developer", RECT{lp.left + pad, lp.top + c.S(12), lp.right - pad, lp.top + c.S(36)}, c.u.f.h2, col::text, DT_SINGLELINE | DT_VCENTER);
    Text(c.dc, L"Follow, ask, learn, or support the work.", RECT{lp.left + pad, lp.top + c.S(34), lp.right - pad, lp.top + c.S(52)}, c.u.f.small, col::sub, DT_SINGLELINE | DT_VCENTER);
    for (int i = 0; i < 7; ++i) {
        const int x = lp.left + pad + (i % 2) * (tileW + tGap), y = lp.top + head + (i / 2) * (tileH + tGap);
        PromoTile(c.dc, RECT{x, y, x + tileW, y + tileH}, mine[i].platform, mine[i].label, mine[i].url);
    }
    Text(c.dc, L"Sponsors", RECT{rp.left + pad, rp.top + c.S(12), rp.right - pad, rp.top + c.S(36)}, c.u.f.h2, col::text, DT_SINGLELINE | DT_VCENTER);
    Text(c.dc, L"The people and shops who help AnkhCore. Thank you.", RECT{rp.left + pad, rp.top + c.S(34), rp.right - pad, rp.top + c.S(52)}, c.u.f.small, col::sub, DT_SINGLELINE | DT_VCENTER);
    int y = rp.top + head;
    if (list.empty()) {
        const RECT e{rp.left + pad, y, rp.right - pad, y + c.S(80)};
        Round(c.dc, e, c.S(16), col::panel2, col::border);
        Text(c.dc, L"\xE734  The sponsors' place. Your name could be here.", e, c.u.f.text, col::faint, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    for (const auto& s : list) {
        Text(c.dc, s.name + (s.note.empty() ? L"" : L"  \x00B7  " + s.note), RECT{rp.left + pad, y, rp.right - pad, y + c.S(28)}, c.u.f.text, col::text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
        y += c.S(34);
        const int sw = (rp.right - rp.left - 2 * pad - tGap) / 2;
        for (size_t i = 0; i < s.links.size(); ++i) {
            const int x = rp.left + pad + static_cast<int>(i % 2) * (sw + tGap), ty = y + static_cast<int>(i / 2) * (tileH + tGap);
            PromoTile(c.dc, RECT{x, ty, x + sw, ty + tileH}, s.links[i].platform, PromoTipOf(s.links[i]), s.links[i].url);
        }
        y += ((static_cast<int>(s.links.size()) + 1) / 2) * (tileH + tGap) + c.S(6);
    }
    c.y += H + c.S(16);
}
inline void PromoAbout(Ctx& c) {
    std::vector<PromoSponsor> list; { std::lock_guard<std::mutex> lk(g_promoMx); for (const auto& s : g_promo) if (s.about) list.push_back(s); }
    for (const PromoSponsor& s : list) {
        Section(c, s.name, s.note);
        std::vector<BtnSpec> b;
        for (const PromoLink& l : s.links) { const std::wstring url = l.url; b.push_back({PromoTipOf(l), Btn::Secondary, true, [url] { PromoOpen(url); }}); }
        Buttons(c, b);
    }
}
