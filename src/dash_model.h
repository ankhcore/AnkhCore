// dash_model.h - 3.8: the widget board of the Dashboard: which cards, in what order, how wide. Pure, so it is unit-tested.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace ak {

enum DashBlockId { DbTelemetry = 0, DbHealth, DbDevices, DbStudio, DbQuick, DbCircle, DbMonitors, DbAnubis, DbDetective, DbProfile, kDashBlockCount };   // 3.9.0: the slow-PC check and the work profiles are cards too

// span = thirds of the page width (1..3). The monitor cards lay themselves out, so they always take the whole width.
struct DashItem { int id = 0; int span = 1; };

inline int DashMinSpan(int id) { return id == DbMonitors ? 3 : (id == DbAnubis || id == DbDetective) ? 2 : 1; }   // 3.8.2: his card is chat + watch panel: two thirds at least
inline int DashClampSpan(int id, int span) { return std::clamp(span, DashMinSpan(id), 3); }

// The layout of a new board: the circle in the middle of the page, between the cards.
inline std::vector<DashItem> DashBoardDefault() {
    // 4.0: Engineered Cockpit layout: Anubis AI + Watch, Central Scan & Tools Hub,
    // Live Telemetry, Magic Mods, Quick Workspace, Devices & Magic Engine.
    return {{DbAnubis, 2}, {DbCircle, 1}, {DbTelemetry, 1}, {DbHealth, 1}, {DbQuick, 1}, {DbDevices, 1}};
}
inline std::wstring DashBoardText(const std::vector<DashItem>& items) {
    if (items.empty()) return L"-";   // "everything removed" is a choice and must not read as "never chosen"
    std::wstring t;
    for (const auto& i : items) { if (!t.empty()) t += L","; t += std::to_wstring(i.id) + L":" + std::to_wstring(i.span); }
    return t;
}
// "0:2,5:1" -> cards in the saved order, each once; unknown ids and damaged entries are skipped. Nothing saved -> the default.
inline std::vector<DashItem> DashBoardParse(const std::wstring& text) {
    if (text == L"-") return {};
    std::vector<DashItem> out;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find(L',', at);
        if (end == std::wstring::npos) end = text.size();
        const std::wstring part = text.substr(at, end - at);
        at = end + 1;
        const size_t colon = part.find(L':');
        if (colon == std::wstring::npos || colon == 0 || colon + 1 >= part.size() || colon > 3 || part.size() - colon > 3) continue;
        bool digits = true;
        for (size_t k = 0; k < part.size(); ++k) if (k != colon && (part[k] < L'0' || part[k] > L'9')) digits = false;
        if (!digits) continue;
        const int id = std::stoi(part.substr(0, colon)), span = std::stoi(part.substr(colon + 1));
        if (id >= kDashBlockCount) continue;
        if (std::any_of(out.begin(), out.end(), [id](const DashItem& i) { return i.id == id; })) continue;
        out.push_back({id, DashClampSpan(id, span)});
    }
    return out.empty() ? DashBoardDefault() : out;
}
inline int DashBoardFind(const std::vector<DashItem>& items, int id) {
    for (size_t i = 0; i < items.size(); ++i) if (items[i].id == id) return static_cast<int>(i);
    return -1;
}
// Takes the card at `from` out and puts it at position `to`.
inline std::vector<DashItem> DashBoardMove(std::vector<DashItem> items, int from, int to) {
    const int n = static_cast<int>(items.size());
    if (from < 0 || from >= n) return items;
    to = std::clamp(to, 0, n - 1);
    const DashItem it = items[from];
    items.erase(items.begin() + from);
    items.insert(items.begin() + to, it);
    return items;
}
inline std::vector<DashItem> DashBoardToggle(std::vector<DashItem> items, int id) {
    const int at = DashBoardFind(items, id);
    if (at >= 0) items.erase(items.begin() + at);
    else if (id >= 0 && id < kDashBlockCount) items.push_back({id, id == DbMonitors || id == DbQuick || id == DbAnubis ? 3 : id == DbTelemetry ? 2 : 1});
    return items;
}
// The Anubis card arrived after boards were already saved: it goes to the top once, until the person arranges the board again.
inline std::vector<DashItem> DashBoardWithAnubis(std::vector<DashItem> items) {
    if (DashBoardFind(items, DbAnubis) < 0) items.insert(items.begin(), {DbAnubis, 3});
    return items;
}

// The middle circle is drawn only while the Anubis, telemetry and health cards are all on the board. A board saved by an
// older version can miss one, so the missing ones are added once. An emptied board stays empty.
inline std::vector<DashItem> DashBoardWithCockpit(std::vector<DashItem> items) {
    if (items.empty()) return items;
    for (const int id : {DbAnubis, DbTelemetry, DbHealth})
        if (DashBoardFind(items, id) < 0) items.push_back({id, DashClampSpan(id, 1)});
    return items;
}

// One placed card: its column (0..2) and the thirds it really covers on this page.
struct DashCell { int item = 0, row = 0, col = 0, span = 1; };
// Cards fill rows left to right. A card that does not fit starts the next row, and the last card of a row widens to the
// edge, so the page never has a hole. A narrow window gives every card its own row.
inline std::vector<DashCell> DashBoardPack(const std::vector<DashItem>& items, bool narrow) {
    std::vector<DashCell> out;
    int row = 0, used = 0;
    auto closeRow = [&] { if (used > 0) { out.back().span += 3 - used; ++row; used = 0; } };
    for (size_t i = 0; i < items.size(); ++i) {
        const int span = narrow ? 3 : DashClampSpan(items[i].id, items[i].span);
        if (used + span > 3) closeRow();
        out.push_back({static_cast<int>(i), row, used, span});
        used += span;
        if (used == 3) { ++row; used = 0; }
    }
    closeRow();
    return out;
}

}  // namespace ak
