#include "game_boost_session.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main() {
    GameBoostCloseSession session;
    int sent = 0;
    const auto first = session.Next();
    assert(session.Run(first, [&] { ++sent; }));
    session.Next();
    assert(!session.Run(first, [&] { ++sent; }));
    const auto restarted = session.Next();
    assert(!session.Run(first, [&] { ++sent; }));
    assert(session.Run(restarted, [&] { ++sent; }));
    assert(sent == 2);
    std::puts("PASS: Game Mode rejects stale close work after stop and restart");

    std::wstring journal, durable;
    bool disabled = false;
    assert(GameBoostJournalBeforeChange(journal, L"local@explorer-reveal-glow",
        [&](const std::wstring& next) { durable = next; return true; },
        [&] { assert(durable == L"|local@explorer-reveal-glow|"); disabled = true; return true; }));
    assert(disabled && journal == durable);   // a crash after the registry write still leaves its undo record
    assert(!GameBoostJournalBeforeChange(journal, L"local@explorer-reveal-glow",
        [&](const std::wstring& next) { durable = next; return true; }, [&] { return false; }));   // never duplicates entries

    std::wstring unsaved;
    bool touched = false;
    assert(!GameBoostJournalBeforeChange(unsaved, L"mouse-trail",
        [&](const std::wstring&) { return false; }, [&] { touched = true; return true; }));
    assert(unsaved.empty() && !touched);   // do not change the mod when recovery cannot be persisted

    std::wstring failedChange, failedDurable;
    int saves = 0;
    assert(!GameBoostJournalBeforeChange(failedChange, L"wobbly-windows",
        [&](const std::wstring& next) { ++saves; if (saves == 2) return false; failedDurable = next; return true; },
        [] { return false; }));
    assert(failedChange == L"|wobbly-windows|" && failedDurable == failedChange);   // retain undo if cleanup save fails
    std::puts("PASS: Game Mode persists mod recovery before every registry change");

    std::uint64_t clock = 0;
    std::vector<std::uint32_t> states{2, 2, 4};   // pending -> pending -> running
    size_t stateAt = 0;
    assert(GameBoostWaitForState(4, 1000,
        [&] { return states[std::min(stateAt++, states.size() - 1)]; },
        [](uint32_t value) { return value == 2; }, [&] { return clock; },
        [&](uint32_t ms) { clock += ms; }));
    assert(stateAt == 3 && clock == 400);

    clock = 0;
    assert(!GameBoostWaitForState(4, 450,
        [] { return 2u; }, [](uint32_t value) { return value == 2; }, [&] { return clock; },
        [&](uint32_t ms) { clock += ms; }));
    assert(clock == 450);   // a stuck service stays in the recovery list after the bounded wait

    clock = 0;
    assert(!GameBoostWaitForState(4, 1000,
        [] { return 1u; }, [](uint32_t value) { return value == 2; }, [&] { return clock; },
        [&](uint32_t ms) { clock += ms; }));   // stopped is not reported as running
    std::puts("PASS: Game Mode waits for verified service transitions with a timeout");
}
