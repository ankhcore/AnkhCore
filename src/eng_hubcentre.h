// eng_hubcentre.h - 3.9.0: the live centre of the navigation circle, the pure part. When nothing is wrong the centre keeps the page icon;
// when a reading in the ring is in trouble the centre shows the worst one instead, so the circle tells something without being opened.
// Only readings that exist take part: a missing reading is never "the worst" and never "fine".
#pragma once
#include <string>
#include <vector>

namespace ak {

struct HubFact { int id = -1; int level = 0; int pct = -1; };   // level: 0 normal / unknown, 1 warning, 2 error

// The index of the fact the centre should show, or -1 when everything is calm (the centre keeps its icon).
inline int HubCentrePick(const std::vector<HubFact>& f) {
    int best = -1;
    for (int i = 0; i < static_cast<int>(f.size()); ++i) {
        if (f[i].level < 1 || f[i].pct < 0) continue;
        if (best < 0 || f[i].level > f[best].level || (f[i].level == f[best].level && f[i].pct > f[best].pct)) best = i;
    }
    return best;
}

// What the preview strip adds for one page: its live reading, or nothing.
inline std::wstring HubLiveLine(const std::wstring& name, const std::wstring& value) {
    if (name.empty() || value.empty() || value == L"not available") return {};
    return name + L" " + value;
}

}  // namespace ak
