#pragma once
#include <cstdint>
#include <algorithm>
#include <mutex>
#include <string>
#include <string_view>

class GameBoostCloseSession {
public:
    std::uint64_t Next() {
        std::lock_guard<std::mutex> lock(mutex_);
        return ++generation_;
    }

    template <class Fn> bool Run(std::uint64_t generation, Fn action) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (generation != generation_) return false;
        action();
        return true;
    }

private:
    std::mutex mutex_;
    std::uint64_t generation_ = 0;
};

// Record a reversible system change before making it. If the process exits between the write and the next line,
// the persisted journal still tells Game Mode what to restore.
template <class Save, class Change>
bool GameBoostJournalBeforeChange(std::wstring& journal, std::wstring_view id, Save save, Change change) {
    if (id.empty() || id.find(L'|') != std::wstring_view::npos) return false;
    const std::wstring tag = L"|" + std::wstring(id) + L"|";
    if (journal.find(tag) != std::wstring::npos) return false;
    const std::wstring previous = journal;
    journal += tag;
    if (!save(journal)) {
        journal = previous;
        return false;
    }
    if (change()) return true;
    if (save(previous)) journal = previous;   // if cleanup cannot be saved, keep the durable recovery entry
    return false;
}

template <class Query, class IsPending, class Clock, class Delay>
bool GameBoostWaitForState(std::uint32_t desired, std::uint32_t timeoutMs, Query query, IsPending pending, Clock now, Delay delay) {
    const std::uint64_t started = now();
    for (;;) {
        const std::uint32_t state = query();
        if (state == desired) return true;
        const std::uint64_t elapsed = now() - started;
        if (!pending(state) || elapsed >= timeoutMs) return false;
        delay(static_cast<std::uint32_t>(std::min<std::uint64_t>(200, timeoutMs - elapsed)));
    }
}
