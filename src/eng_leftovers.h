#pragma once
#include "eng_remnants.h"
#include "eng_startup_read.h"

namespace ak {
struct LeftoverPreview { std::wstring path, evidence, classification; };
struct LeftoverReport { std::vector<LeftoverPreview> entries; std::vector<StartupReadItem> orphanStartup; };
struct LeftoverStartupImage { std::wstring name, source, resolvedImage; };

// Read-only preview: callers provide a completed uninstall scan and startup image-existence check.
inline LeftoverReport LeftoversPreview(const std::vector<RemCandidate>& candidates,
                                       const std::vector<LeftoverStartupImage>& startup,
                                       const std::function<bool(const std::wstring&)>& imageExists) {
    LeftoverReport r;
    for (const auto& c : candidates) r.entries.push_back({c.path, c.origin + L": " + c.reason,
        c.cls == RemClass::Safe ? L"safe candidate" : c.cls == RemClass::Confirm ? L"review" : L"protected"});
    for (const auto& s : startup) if (!s.resolvedImage.empty() && imageExists && !imageExists(s.resolvedImage))
        r.orphanStartup.push_back({s.name, s.source, L"Image path missing", -1});
    return r;
}
inline std::wstring LeftoversPreviewText(const LeftoverReport& r) {
    std::wstring out = L"Read-only preview; no files, registry entries, or startup settings changed.\r\n";
    for (const auto& e : r.entries) out += e.classification + L" — " + e.path + L" — " + e.evidence + L"\r\n";
    for (const auto& s : r.orphanStartup) out += L"orphan startup — " + s.name + L" — " + s.source + L"\r\n";
    return out;
}
} // namespace ak
