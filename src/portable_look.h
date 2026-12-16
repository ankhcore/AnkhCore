#pragma once
#include <sstream>
#include <string>

// Supported portable look fields (no file paths, scripts, or personal/system data):
// - ANKTHEME1 (legacy, 7 fields): id, material (0..4), tint (5..92), blur (0..2),
//   color (-1 or 0..0xffffff), strength (0..100), motion (0..2).
// - ANKTHEME2 (expanded, 12 fields): adds glow (0..3), clearBg (0..100),
//   clearFrost (0..100), clearBlur (0..40), lightEffects (0..1).
struct PortableLook {
    std::wstring id;
    int material = 0, tint = 55, blur = 1, color = -1, strength = 0, motion = 0;
    int glow = 2, clearBg = 30, clearFrost = 60, clearBlur = 14, lightEffects = 0;
    bool Valid() const {
        const bool known = id == L"windows-glass" || id == L"classic" || id == L"anubis-hud" ||
            id == L"aether-glass" || id == L"versa-glass" || id == L"neutral-glass" ||
            id == L"behance-dark" || id == L"futuristic-scifi" || id == L"obsidian-2075";
        return known && material >= 0 && material <= 4 && tint >= 5 && tint <= 92 && blur >= 0 && blur <= 2 &&
            color >= -1 && color <= 0xffffff && strength >= 0 && strength <= 100 && motion >= 0 && motion <= 2 &&
            glow >= 0 && glow <= 3 && clearBg >= 0 && clearBg <= 100 && clearFrost >= 0 && clearFrost <= 100 &&
            clearBlur >= 0 && clearBlur <= 40 && lightEffects >= 0 && lightEffects <= 1;
    }
    std::string EncodeV1() const {
        if (!Valid()) return {};
        std::ostringstream out;
        std::string key;
        for (wchar_t c : id) key.push_back(static_cast<char>(c)); // Valid() accepts ASCII identifiers only.
        out << "ANKTHEME1 " << key << ' ' << material << ' ' << tint << ' '
            << blur << ' ' << color << ' ' << strength << ' ' << motion << '\n';
        return out.str();
    }
    std::string Encode() const {
        if (!Valid()) return {};
        std::ostringstream out;
        std::string key;
        for (wchar_t c : id) key.push_back(static_cast<char>(c)); // Valid() accepts ASCII identifiers only.
        out << "ANKTHEME2 " << key << ' ' << material << ' ' << tint << ' '
            << blur << ' ' << color << ' ' << strength << ' ' << motion << ' '
            << glow << ' ' << clearBg << ' ' << clearFrost << ' ' << clearBlur << ' ' << lightEffects << '\n';
        return out.str();
    }
    static bool Decode(const std::string& data, PortableLook& result) {
        if (data.size() > 256) return false;
        std::istringstream in(data);
        std::string magic, theme, trailing;
        PortableLook value{};
        if (!(in >> magic >> theme >> value.material >> value.tint >> value.blur >> value.color >> value.strength >> value.motion))
            return false;
        if (magic == "ANKTHEME1") {
            if (in >> trailing) return false;
        } else if (magic == "ANKTHEME2") {
            if (!(in >> value.glow >> value.clearBg >> value.clearFrost >> value.clearBlur >> value.lightEffects) || (in >> trailing))
                return false;
        } else {
            return false;
        }
        value.id.assign(theme.begin(), theme.end());
        if (!value.Valid()) return false;
        result = value;
        return true;
    }
};
