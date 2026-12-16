// eng_screen.h - 3.9.0: Screen Intelligence, the pure part. What a window shows, read from its UI Automation tree (its controls), not from pixels.
//
// Rules: only when the person asks; only the names of controls (buttons, links, menu items) and the kinds of fields; the TEXT INSIDE a field is
// never read, a password field is only counted, anything that looks like a secret is dropped, nothing is stored and nothing is sent online.
// No screenshot and no text recognition (OCR is not part of this version). Pure, so each rule is unit-tested.
#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "eng_memory.h"

namespace ak {

enum class ScrKind { Button, Link, Edit, Check, List, Menu, Text, Other };
struct ScrElement { ScrKind kind = ScrKind::Other; std::wstring name; bool password = false, offscreen = false, enabled = true; };
struct ScrSummary {
    std::wstring title, process;
    int total = 0, buttons = 0, fields = 0, passwordFields = 0, hidden = 0, disabled = 0;
    std::vector<std::wstring> buttonNames;   // visible, enabled, short, not secret-like, no duplicates
    std::vector<std::wstring> messages;      // visible text that reads like an error or a warning
    bool truncated = false;
};

inline bool ScrMessageLike(const std::wstring& name) {
    const std::wstring low = MemLower(name);
    static const wchar_t* const w[] = {L"error", L"failed", L"failure", L"not responding", L"cannot", L"can't", L"could not", L"unable", L"denied", L"warning", L"invalid", L"corrupt", L"crash", L"stopped working", L"timed out", L"no internet", L"not found",
                                       L"\x062E\x0637\x0623", L"\x0641\x0634\x0644", L"\x062A\x0639\x0630\x0631", L"\x062A\x062D\x0630\x064A\x0631", L"\x0645\x0634 \x0642\x0627\x062F\x0631", L"\x0644\x0627 \x064A\x0633\x062A\x062C\x064A\x0628"};
    for (const wchar_t* x : w) if (low.find(x) != std::wstring::npos) return true;
    return false;
}

inline ScrSummary ScreenSummarize(const std::wstring& title, const std::wstring& process, const std::vector<ScrElement>& els, size_t limit = 400) {
    ScrSummary s; s.title = title; s.process = process;
    for (const ScrElement& e : els) {
        if (s.total >= static_cast<int>(limit)) { s.truncated = true; break; }
        ++s.total;
        if (e.offscreen) { ++s.hidden; continue; }
        if (!e.enabled) ++s.disabled;
        if (e.kind == ScrKind::Edit) { ++s.fields; if (e.password) ++s.passwordFields; continue; }   // a field is counted; what is typed in it is never read
        std::wstring n = e.name; while (!n.empty() && n.back() == L' ') n.pop_back();
        if (n.empty() || n.size() > 120 || MemSecretLike(n)) continue;
        if ((e.kind == ScrKind::Text || e.kind == ScrKind::Other) && ScrMessageLike(n)) { if (std::find(s.messages.begin(), s.messages.end(), n) == s.messages.end() && s.messages.size() < 4) s.messages.push_back(n); continue; }
        if (e.kind == ScrKind::Button || e.kind == ScrKind::Link || e.kind == ScrKind::Check || e.kind == ScrKind::Menu) {
            ++s.buttons;
            if (e.enabled && n.size() <= 40 && s.buttonNames.size() < 12 && std::find(s.buttonNames.begin(), s.buttonNames.end(), n) == s.buttonNames.end()) s.buttonNames.push_back(n);
        }
    }
    return s;
}

// In Egyptian Arabic, for Anubis. Says what is there, never what to click.
inline std::wstring ScreenSpeech(const ScrSummary& s) {
    const std::wstring ltr = L"\x200E";
    if (s.total == 0) return L"ماقدرتش أقرا حاجة من النافذة دي. ممكن تكون برنامج مش بيدعم قراءة العناصر (لعبة أو فيديو مثلاً)، أو محمية. ما اتصورتش الشاشة ولا اتعمل OCR.";
    std::wstring t = L"النافذة: " + ltr + (s.title.empty() ? s.process : s.title) + ltr + (s.process.empty() || s.title.empty() ? L"" : L" (" + ltr + s.process + ltr + L")") + L"\n";
    t += L"فيها " + std::to_wstring(s.buttons) + L" زرار/رابط و" + std::to_wstring(s.fields) + L" خانة كتابة";
    if (s.passwordFields) t += L" (منهم " + std::to_wstring(s.passwordFields) + L" خانة باسورد، ما قريتش اللي مكتوب فيها)";
    t += L".";
    for (const auto& m : s.messages) t += L"\n⚠️ رسالة ظاهرة: " + ltr + m + ltr;
    if (!s.buttonNames.empty()) { t += L"\nأزرار ظاهرة: "; for (size_t i = 0; i < s.buttonNames.size(); ++i) t += (i ? L"، " : L"") + ltr + s.buttonNames[i] + ltr; }
    if (s.truncated) t += L"\n(النافذة كبيرة، قريت أول " + std::to_wstring(s.total) + L" عنصر بس.)";
    t += L"\nقريت أسماء العناصر بس، ومحتوى الخانات ما اتقراش ومفيش حاجة اتحفظت أو اتبعتت.";
    return t;
}

// The same, in English, for the page.
inline std::wstring ScreenText(const ScrSummary& s) {
    if (s.total == 0) return L"Nothing could be read from that window (it may be a game, a video or a protected program). No screenshot was taken and no text recognition was run.";
    std::wstring t = L"Window: " + (s.title.empty() ? s.process : s.title) + (s.process.empty() || s.title.empty() ? L"" : L" (" + s.process + L")") + L"\n";
    t += std::to_wstring(s.buttons) + L" buttons or links, " + std::to_wstring(s.fields) + L" input fields";
    if (s.passwordFields) t += L" (" + std::to_wstring(s.passwordFields) + L" password field(s): not read)";
    t += L".";
    for (const auto& m : s.messages) t += L"\nMessage on screen: " + m;
    if (!s.buttonNames.empty()) { t += L"\nVisible buttons: "; for (size_t i = 0; i < s.buttonNames.size(); ++i) t += (i ? L", " : L"") + s.buttonNames[i]; }
    if (s.truncated) t += L"\n(A large window: the first " + std::to_wstring(s.total) + L" controls were read.)";
    t += L"\nOnly control names were read. What is typed in a field is never read; nothing is stored or sent.";
    return t;
}

}  // namespace ak
