// eng_preset.h - 4.0: Shareable .acpreset bundle (theme + icon theme + cursor scheme + orbit profile + SHA-256 verification).
#pragma once
#include "base.h"
#include "json_min.h"
#include <string>

namespace ak {

struct AnkhPreset {
    int version = 1;
    std::wstring name;
    std::wstring author;
    std::wstring appTheme;        // e.g. "anubis-hud", "classic"
    std::wstring iconTheme;       // e.g. "hud-evolution"
    std::wstring cursorScheme;    // e.g. "As3aD"
    std::wstring orbitProfile;    // e.g. "productivity"
    std::wstring workProfile;     // e.g. "development"
};

inline std::wstring PresetEsc(const std::wstring& s) {
    std::wstring out;
    for (wchar_t c : s) {
        if (c == L'\\') out += L"\\\\";
        else if (c == L'"') out += L"\\\"";
        else out += c;
    }
    return out;
}

inline std::string PresetPayloadJson(const AnkhPreset& p) {
    std::wstring o = L"{\"version\":1,\"name\":\"" + PresetEsc(p.name) + L"\",\"author\":\"" + PresetEsc(p.author) +
                     L"\",\"appTheme\":\"" + PresetEsc(p.appTheme) + L"\",\"iconTheme\":\"" + PresetEsc(p.iconTheme) +
                     L"\",\"cursorScheme\":\"" + PresetEsc(p.cursorScheme) + L"\",\"orbitProfile\":\"" + PresetEsc(p.orbitProfile) +
                     L"\",\"workProfile\":\"" + PresetEsc(p.workProfile) + L"\"}";
    return WToUtf8(o);
}

inline std::string SerializePreset(const AnkhPreset& p) {
    const std::string payload = PresetPayloadJson(p);
    const std::string hash = Sha256Hex(reinterpret_cast<const uint8_t*>(payload.data()), payload.size());
    return "{\"preset\":" + payload + ",\"sha256\":\"" + hash + "\"}";
}

inline bool ParsePreset(const std::string& jsonUtf8, AnkhPreset& out, std::wstring& err) {
    JVal root;
    if (!JsonParse(jsonUtf8, root) || !root.Is(JVal::Obj)) { err = L"Invalid preset JSON"; return false; }
    const JVal* pObj = root.Get("preset");
    const JVal* sha = root.Get("sha256");
    if (!pObj || !pObj->Is(JVal::Obj) || !sha || !sha->Is(JVal::Str)) { err = L"Missing preset or sha256"; return false; }
    auto str = [&](const char* k) -> std::wstring {
        const JVal* v = pObj->Get(k);
        return (v && v->Is(JVal::Str)) ? Utf8ToW(v->s) : L"";
    };
    out.name = str("name");
    out.author = str("author");
    out.appTheme = str("appTheme");
    out.iconTheme = str("iconTheme");
    out.cursorScheme = str("cursorScheme");
    out.orbitProfile = str("orbitProfile");
    out.workProfile = str("workProfile");

    const std::string expectedPayload = PresetPayloadJson(out);
    const std::string computed = Sha256Hex(reinterpret_cast<const uint8_t*>(expectedPayload.data()), expectedPayload.size());
    if (computed != sha->s) {
        err = L"Preset integrity check failed (SHA-256 mismatch)";
        return false;
    }
    return true;
}

}  // namespace ak
