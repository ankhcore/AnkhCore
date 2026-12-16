#pragma once
// One newest-first list of appearance snapshots and recorded system changes. Both are read from their own stored files.
#include "journal_view.h"
#include <algorithm>

namespace ak {

enum class TimelineResult { Done, Partly, Undone, Recorded, Saved };
// lookAge: which saved appearance snapshot this is (0 the newest), -1 none. op: index of the system operation, -1 none.
struct TimelineItem { std::wstring time, title; bool look = false; TimelineResult result = TimelineResult::Saved; int lookAge = -1, op = -1; };

// lookLabels: "YYYY-MM-DD HH:MM:SS  label", as SnapshotLookForUndo writes them. An item without a readable time goes last.
inline std::vector<TimelineItem> BuildTimeline(const std::vector<std::wstring>& lookLabels, const JournalView* system, size_t limit) {
    std::vector<TimelineItem> all;
    for (size_t i = 0; i < lookLabels.size(); ++i) {
        const auto& label = lookLabels[i];
        const int age = static_cast<int>(lookLabels.size() - 1 - i);   // the labels come oldest first
        if (JournalTimeSeconds(label) >= 0 && label.size() > 21) all.push_back({label.substr(0,19), label.substr(21), true, TimelineResult::Saved, age});
        else all.push_back({L"", label, true, TimelineResult::Saved, age});
    }
    if (system) for (size_t i = 0; i < system->ops.size(); ++i) {
        const auto& op = system->ops[i];
        const TimelineResult r = op.informational ? TimelineResult::Recorded : op.active && op.undone ? TimelineResult::Partly
                                 : op.active ? TimelineResult::Done : TimelineResult::Undone;
        all.push_back({JournalTimeSeconds(op.time) >= 0 ? op.time.substr(0,19) : L"", op.title, false, r, -1, static_cast<int>(i)});
    }
    std::stable_sort(all.begin(), all.end(), [](const TimelineItem& a, const TimelineItem& b) { return a.time > b.time; });
    if (all.size() > limit) all.resize(limit);
    return all;
}

}  // namespace ak
