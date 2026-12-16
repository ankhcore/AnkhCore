#pragma once
#include <string>

namespace ak {
inline bool IsInvisibleAiMarker(wchar_t c) {
    // Keep U+200C/U+200D: Persian/Arabic orthography can use those joiners.
    return c == 0x200B || c == 0x2060 ||
           (c >= 0x2061 && c <= 0x2064) || (c >= 0x2066 && c <= 0x2069) || c == 0xFEFF;
}
inline std::wstring StripInvisibleAiMarkers(const std::wstring& text) {
    std::wstring out; out.reserve(text.size());
    for (wchar_t c : text) if (!IsInvisibleAiMarker(c)) out.push_back(c);
    return out;
}
inline std::string StripInvisibleAiMarkersUtf8(std::string text) {
    static constexpr const char* markers[] = {
        "\xE2\x80\x8B", "\xE2\x81\xA0",
        "\xE2\x81\xA1", "\xE2\x81\xA2", "\xE2\x81\xA3", "\xE2\x81\xA4",
        "\xE2\x81\xA6", "\xE2\x81\xA7", "\xE2\x81\xA8", "\xE2\x81\xA9", "\xEF\xBB\xBF"
    };
    for (const char* marker : markers) {
        const std::string value(marker);
        for (size_t at = 0; (at = text.find(value, at)) != std::string::npos;) text.erase(at, value.size());
    }
    return text;
}
}
