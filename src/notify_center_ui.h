#pragma once
// V4-5: Unified Notification Center UI (Presentation layer).
// Stores bounded session history of real notifications from AddToast/AddToastAction and renders
// a filterable history panel + top-bar unread counter.
#include "ui.h"
#include "eng_notify.h"
#include <deque>
#include <sstream>
#include <string>

namespace ak_ui {
using namespace ak;

enum class NotifyCat { All = 0, System, Maintenance, PerfThermal, Security, Updates, RecentChanges, AnubisActions };

struct NotifyHistoryItem {
    std::wstring text;
    std::wstring timeStr;
    COLORREF color = 0;
    NotifyCat cat = NotifyCat::System;
    bool unread = true;
};

inline std::deque<NotifyHistoryItem> g_notifyHistory;
inline bool g_notifyCenterOpen = false;
inline NotifyCat g_notifyFilter = NotifyCat::All;

inline NotifyCat ClassifyNotifyCat(const std::wstring& s) {
    auto hasAny = [&](std::initializer_list<const wchar_t*> words) {
        for (const wchar_t* w : words) if (s.find(w) != std::wstring::npos) return true;
        return false;
    };
    if (hasAny({L"update", L"Update", L"تحديث", L"Beta", L"version"})) return NotifyCat::Updates;
    if (hasAny({L"Defender", L"Firewall", L"Security", L"أمان", L"حماية", L"blocked", L"حظر"})) return NotifyCat::Security;
    if (hasAny({L"CPU", L"GPU", L"RAM", L"Temp", L"Thermal", L"fan", L"Fan", L"حرارة", L"أداء", L"رام"})) return NotifyCat::PerfThermal;
    if (hasAny({L"Clean", L"Scan", L"Repair", L"Restore", L"Backup", L"تنظيف", L"فحص", L"صيانة"})) return NotifyCat::Maintenance;
    return NotifyCat::System;
}

inline const wchar_t* NotifyCatName(NotifyCat c, bool ar) {
    switch (c) {
    case NotifyCat::System:      return ar ? L"نظام" : L"System";
    case NotifyCat::Maintenance: return ar ? L"صيانة" : L"Maintenance";
    case NotifyCat::PerfThermal: return ar ? L"أداء وحرارة" : L"Perf & Thermal";
    case NotifyCat::Security:      return ar ? L"أمان" : L"Security";
    case NotifyCat::Updates:       return ar ? L"تحديثات" : L"Updates";
    case NotifyCat::RecentChanges: return ar ? L"تغييرات حديثة" : L"Recent Changes";
    case NotifyCat::AnubisActions: return ar ? L"إجراءات أنوبيس" : L"Anubis Actions";
    default:                       return ar ? L"الكل" : L"All";
    }
}

inline void NotifyCenterPush(const std::wstring& text, COLORREF color) {
    if (text.empty()) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[16]{};
    swprintf(buf, 16, L"%02u:%02u", st.wHour, st.wMinute);
    if (!g_notifyHistory.empty() && g_notifyHistory.front().text == text && g_notifyHistory.front().timeStr == buf) return;
    g_notifyHistory.push_front({text, buf, color, ClassifyNotifyCat(text), !g_notifyCenterOpen});
    if (g_notifyHistory.size() > 100) g_notifyHistory.pop_back();
}

inline int NotifyCenterUnreadCount() {
    int n = 0;
    for (const auto& it : g_notifyHistory) if (it.unread) ++n;
    return n;
}

inline void NotifyCenterMarkAllRead() {
    for (auto& it : g_notifyHistory) it.unread = false;
}

inline void NotifyCenterClear() {
    g_notifyHistory.clear();
}

inline void DrawNotifyCenterOverlay(Dc dc, const RECT& cr, bool arabicUi, Ui& ui, HWND wnd) {
    if (!g_notifyCenterOpen) return;
    ui.hits.clear(); ui.alts.clear();
    FillGlass(dc, cr, col::bg, .54f);
    const int pw = std::min<int>(ui.S(560), static_cast<int>(cr.right - cr.left) - ui.S(48));
    const int ph = std::min<int>(ui.S(520), static_cast<int>(cr.bottom - cr.top) - ui.S(64));
    const int px0 = (static_cast<int>(cr.right) - pw) / 2;
    const int py0 = (static_cast<int>(cr.bottom) - ph) / 2;
    const RECT panel{px0, py0, px0 + pw, py0 + ph};
    ui.Add(cr, [wnd] { g_notifyCenterOpen = false; InvalidateRect(wnd, nullptr, FALSE); });
    ui.Add(panel, [] {});
    Round(dc, panel, ui.S(26), col::overlay, ActiveTheme().isHud ? col::borderHi : col::border);

    // Header
    Text(dc, L"\xEA8F", RECT{px0 + ui.S(16), py0 + ui.S(14), px0 + ui.S(44), py0 + ui.S(42)}, ui.f.iconBig, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    const int unread = NotifyCenterUnreadCount();
    const std::wstring hdrTitle = (arabicUi ? L"مركز الإشعارات الموحد" : L"Notification Center") + (unread > 0 ? L" (" + std::to_wstring(unread) + L")" : L"");
    Text(dc, hdrTitle, RECT{px0 + ui.S(48), py0 + ui.S(14), px0 + pw - ui.S(268), py0 + ui.S(42)}, ui.f.h2, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    const RECT readBtn{px0 + pw - ui.S(260), py0 + ui.S(16), px0 + pw - ui.S(168), py0 + ui.S(40)};
    const bool hovRead = PtInRect(&readBtn, ui.mouse) != 0;
    Round(dc, readBtn, ui.S(12), hovRead ? col::panel2 : col::panel, hovRead ? col::accent : col::border);
    Text(dc, arabicUi ? L"قراءة الكل" : L"Mark read", readBtn, ui.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    ui.Add(readBtn, [wnd] { NotifyCenterMarkAllRead(); InvalidateRect(wnd, nullptr, FALSE); });
    const RECT clrBtn{px0 + pw - ui.S(162), py0 + ui.S(16), px0 + pw - ui.S(68), py0 + ui.S(40)};
    const bool hovClr = PtInRect(&clrBtn, ui.mouse) != 0;
    Round(dc, clrBtn, ui.S(12), hovClr ? col::panel2 : col::panel, hovClr ? col::accent : col::border);
    Text(dc, arabicUi ? L"مسح الكل" : L"Clear all", clrBtn, ui.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    ui.Add(clrBtn, [wnd] { NotifyCenterClear(); InvalidateRect(wnd, nullptr, FALSE); });
    const RECT closeBtn{px0 + pw - ui.S(60), py0 + ui.S(16), px0 + pw - ui.S(16), py0 + ui.S(40)};
    const bool hovClose = PtInRect(&closeBtn, ui.mouse) != 0;
    Round(dc, closeBtn, ui.S(12), hovClose ? col::panel2 : col::panel, hovClose ? col::accent : col::border);
    Text(dc, L"ESC", closeBtn, ui.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    ui.Add(closeBtn, [wnd] { g_notifyCenterOpen = false; InvalidateRect(wnd, nullptr, FALSE); });

    // Category filter chips (including R3: Recent Changes & Anubis Actions)
    int cx = px0 + ui.S(16), cy = py0 + ui.S(52);
    const NotifyCat cats[8] = {NotifyCat::All, NotifyCat::System, NotifyCat::Maintenance, NotifyCat::PerfThermal, NotifyCat::Security, NotifyCat::Updates, NotifyCat::RecentChanges, NotifyCat::AnubisActions};
    for (NotifyCat cat : cats) {
        const wchar_t* lbl = NotifyCatName(cat, arabicUi);
        const int cw = TextWidth(dc, lbl, ui.f.tiny) + ui.S(18);
        if (cx + cw > px0 + pw - ui.S(16)) { cx = px0 + ui.S(16); cy += ui.S(28); }
        const RECT ch{cx, cy, cx + cw, cy + ui.S(24)};
        const bool sel = (g_notifyFilter == cat), hov = PtInRect(&ch, ui.mouse) != 0;
        Round(dc, ch, ui.S(12), sel ? col::accentDeep : hov ? col::panel2 : col::panel, sel || hov ? col::accent : col::border);
        Text(dc, lbl, ch, ui.f.tiny, sel ? col::accent : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        ui.Add(ch, [cat, wnd] { g_notifyFilter = cat; InvalidateRect(wnd, nullptr, FALSE); });
        cx += cw + ui.S(6);
    }

    int ly = cy + ui.S(34);
    Line(dc, px0 + ui.S(16), ly, px0 + pw - ui.S(16), ly, col::border);
    ly += ui.S(10);

    int shown = 0;
    if (g_notifyFilter == NotifyCat::RecentChanges) {
        std::vector<uint8_t> raw;
        std::wstring text;
        if (ReadAll(DataDir() + L"\\Anubis\\system-snapshot-events.txt", raw) && !raw.empty())
            text = Utf8ToW(std::string(raw.begin(), raw.end()));
        std::wistringstream iss(text);
        std::wstring line;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == L'\r') line.pop_back();
            if (line.empty()) continue;
            const int rh = ui.S(42);
            if (ly + rh > py0 + ph - ui.S(14)) break;
            const RECT row{px0 + ui.S(16), ly, px0 + pw - ui.S(16), ly + rh};
            Round(dc, row, ui.S(12), col::panel2, col::border);
            DrawDot(dc, row.left + ui.S(12), (row.top + row.bottom) / 2 - ui.S(3), ui.S(7), col::accent);
            Text(dc, line, RECT{row.left + ui.S(26), row.top + ui.S(4), row.right - ui.S(12), row.bottom - ui.S(4)}, ui.f.small, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            ly += rh + ui.S(6);
            ++shown;
        }
    } else if (g_notifyFilter == NotifyCat::AnubisActions) {
        const std::string raw = AnubisActionHistoryRead(64u << 10);
        std::vector<std::wstring> lines;
        std::istringstream iss(raw);
        std::string line;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) lines.push_back(Utf8ToW(line));
        }
        for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
            // timestamp \t stage \t outcome \t pid \t start \t subject \t note
            std::vector<std::wstring> f;
            size_t at = 0;
            for (;;) {
                const size_t t = it->find(L'\t', at);
                f.push_back(it->substr(at, t == std::wstring::npos ? t : t - at));
                if (t == std::wstring::npos) break;
                at = t + 1;
            }
            if (f.size() < 7) continue;
            const int rh = ui.S(48);
            if (ly + rh > py0 + ph - ui.S(14)) break;
            const COLORREF tc = (f[2] == L"succeeded" || f[2] == L"approved") ? col::ok
                              : (f[2] == L"failed" || f[2] == L"declined") ? col::err : col::accent;
            const RECT row{px0 + ui.S(16), ly, px0 + pw - ui.S(16), ly + rh};
            Round(dc, row, ui.S(12), col::panel2, col::border);
            DrawDot(dc, row.left + ui.S(12), row.top + ui.S(18), ui.S(7), tc);
            Text(dc, f[1] + L" · " + f[2], RECT{row.left + ui.S(26), row.top + ui.S(4), row.right - ui.S(12), row.top + ui.S(20)}, ui.f.tiny, tc, DT_VCENTER | DT_SINGLELINE);
            Text(dc, f[5] + (f[6].empty() ? L"" : L" — " + f[6]), RECT{row.left + ui.S(26), row.top + ui.S(20), row.right - ui.S(12), row.bottom - ui.S(4)}, ui.f.small, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            ly += rh + ui.S(6);
            ++shown;
        }
    } else {
        for (const auto& item : g_notifyHistory) {
            if (g_notifyFilter != NotifyCat::All && item.cat != g_notifyFilter) continue;
            const int rh = ui.S(48);
            if (ly + rh > py0 + ph - ui.S(14)) break;
            const RECT row{px0 + ui.S(16), ly, px0 + pw - ui.S(16), ly + rh};
            Round(dc, row, ui.S(12), col::panel2, col::border);
            DrawDot(dc, row.left + ui.S(12), row.top + ui.S(18), ui.S(7), item.color ? item.color : col::accent);
            const wchar_t* cName = NotifyCatName(item.cat, arabicUi);
            Text(dc, item.timeStr + L"  ·  " + cName, RECT{row.left + ui.S(26), row.top + ui.S(4), row.right - ui.S(12), row.top + ui.S(20)}, ui.f.tiny, col::faint, DT_VCENTER | DT_SINGLELINE);
            Text(dc, item.text, RECT{row.left + ui.S(26), row.top + ui.S(20), row.right - ui.S(12), row.bottom - ui.S(4)}, ui.f.small, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            ly += rh + ui.S(6);
            ++shown;
        }
    }
    if (shown == 0) {
        Text(dc, arabicUi ? L"لا توجد إشعارات في هذا التصنيف حالياً." : L"No notifications in this category yet.",
             RECT{px0 + ui.S(20), ly + ui.S(24), px0 + pw - ui.S(20), ly + ui.S(60)}, ui.f.small, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

}  // namespace ak_ui
