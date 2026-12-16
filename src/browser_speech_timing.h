#pragma once

#include <cstdint>
namespace ak {

inline constexpr std::uint32_t kBrowserSpeechStartMs = 8000;   // no sound by then: the next voice speaks
inline constexpr std::uint32_t kBrowserSpeechPlaybackDeadlineMs = 170000;
inline constexpr std::uint32_t kBrowserSpeechWatchdogMs = 180000;
inline constexpr std::uint32_t kBrowserSpeechBridgeDeadlineMs = 185000;
static_assert(kBrowserSpeechPlaybackDeadlineMs < kBrowserSpeechWatchdogMs &&
              kBrowserSpeechWatchdogMs < kBrowserSpeechBridgeDeadlineMs);

} // namespace ak
