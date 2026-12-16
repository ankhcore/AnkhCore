#pragma once
// Removes secrets and personal paths from text that leaves this PC in a support report or bundle.
#include "base.h"
#include <regex>

namespace ak {

struct RedactIdentity { std::string profile, user, computer; };   // UTF-8

inline RedactIdentity CurrentIdentity() {
    RedactIdentity id;
    id.profile = WToUtf8(KnownFolder(FOLDERID_Profile));
    const auto slash = id.profile.find_last_of('\\');
    if (slash != std::string::npos) id.user = id.profile.substr(slash + 1);
    wchar_t name[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD n = static_cast<DWORD>(std::size(name));
    if (GetComputerNameW(name, &n)) id.computer = WToUtf8(name);
    return id;
}

inline void RedactAll(std::string& text, const std::string& what, const std::string& with) {
    if (what.size() < 3) return;   // too short to replace without damaging ordinary words
    const auto same = [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); };
    for (auto at = text.begin();;) {
        at = std::search(at, text.end(), what.begin(), what.end(), same);
        if (at == text.end()) return;
        const auto pos = at - text.begin();
        text.replace(pos, what.size(), with);
        at = text.begin() + pos + with.size();
    }
}

inline std::string RedactText(std::string text, const RedactIdentity& id) {
    // the profile folder as written plainly, inside JSON and with forward slashes
    std::string doubled, forward;
    for (const char c : id.profile) { doubled += c; if (c == '\\') doubled += c; forward += c == '\\' ? '/' : c; }
    if (!id.profile.empty()) for (const auto& form : {doubled, id.profile, forward}) RedactAll(text, form, "%USERPROFILE%");
    RedactAll(text, id.user, "%USERNAME%");
    RedactAll(text, id.computer, "%COMPUTERNAME%");
    using std::regex;
    static const regex named(R"RX(("[^"\r\n]*(?:key|token|secret|passw|credential|cookie|authorization|userName|nickname)[^"\r\n]*"\s*:\s*)"(?:[^"\\\r\n]|\\.)*")RX", regex::icase);
    static const regex tokens(R"RX(AIza[0-9A-Za-z_\-]{20,}|sk-[0-9A-Za-z_\-]{16,}|gsk_[0-9A-Za-z]{16,}|ghp_[0-9A-Za-z]{16,}|github_pat_[0-9A-Za-z_]{16,}|Bearer\s+[0-9A-Za-z._\-]{12,})RX");
    static const regex mail(R"RX([0-9A-Za-z._%+\-]+@[0-9A-Za-z.\-]+\.[A-Za-z]{2,})RX");
    static const regex query(R"RX((https?://[^\s"'<>?#]+)[?#][^\s"'<>]*)RX", regex::icase);
    // line by line: std::regex recurses with the length of what it scans
    std::string out;
    out.reserve(text.size());
    for (size_t pos = 0; pos < text.size();) {
        size_t nl = text.find('\n', pos);
        const size_t end = nl == std::string::npos ? text.size() : nl + 1;
        std::string line = text.substr(pos, end - pos);
        pos = end;
        if (line.size() > 2048) { out += "[long line removed]\r\n"; continue; }
        line = std::regex_replace(line, named, "$1\"[removed]\"");
        line = std::regex_replace(line, tokens, "[removed]");
        line = std::regex_replace(line, mail, "[email]");
        line = std::regex_replace(line, query, "$1?[removed]");
        out += line;
    }
    return out;
}

}  // namespace ak
