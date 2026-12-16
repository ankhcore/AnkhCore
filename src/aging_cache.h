#pragma once

#include <cstddef>
#include <cstdint>

namespace ak {

// Throttle stale-entry cleanup for render-loop caches. Map values expose an
// unsigned `at` timestamp (GetTickCount64-compatible).
template <class Map>
size_t PruneAgedEntries(Map& entries, uint64_t now, uint64_t staleAfterMs,
                        size_t startAbove, uint64_t intervalMs, uint64_t& lastPruneAt) {
    if (entries.size() <= startAbove) return 0;
    if (lastPruneAt && now >= lastPruneAt && now - lastPruneAt < intervalMs) return 0;
    lastPruneAt = now;

    size_t removed = 0;
    for (auto it = entries.begin(); it != entries.end();) {
        const uint64_t touchedAt = static_cast<uint64_t>(it->second.at);
        if (now >= touchedAt && now - touchedAt >= staleAfterMs) {
            it = entries.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

} // namespace ak
