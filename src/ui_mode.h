// ui_mode.h - which interface the person uses: Modern (the current look) or Classic (the original look).
// Only the choice lives here. The Classic skin itself is drawn by whoever flips kClassicReady; until then nothing asks and nothing shows.
// Included from app.cpp right after Confirm().
#pragma once

constexpr bool kClassicReady = true;    // Round 2, task A9: Classic interface enabled

enum class UiModeId { Modern = 0, Classic = 1 };

// Round 4: privacy mode is read by ak::PrivacyOn() (eng_privacy.h); the switch in Settings changes it here.
inline void PrivacySet(bool on) { Cfg().SetBool(L"privacy.mode", on); Cfg().Save(); LogI(on ? L"Privacy mode: on" : L"Privacy mode: off"); }

inline UiModeId UiMode() {
    if (!kClassicReady) return UiModeId::Modern;   // a saved Classic choice does nothing while there is no Classic skin
    return Cfg().Int(L"ui.mode", 0, 0, 1) == 1 ? UiModeId::Classic : UiModeId::Modern;
}
inline bool UiClassic() { return UiMode() == UiModeId::Classic; }

// Settings that belong to one interface only. Modern keeps its existing keys, so nothing saved before this update moves;
// Classic gets the same names with a "classic." in front: UiModeKey(L"appearance.dim") -> "classic.appearance.dim".
inline std::wstring UiModeKey(const wchar_t* base) { return UiClassic() ? std::wstring(L"classic.") + base : std::wstring(base); }

inline void UiSetMode(UiModeId m) {
    if (UiMode() == m && Cfg().Has(L"ui.mode")) return;
    Cfg().SetInt(L"ui.mode", m == UiModeId::Classic ? 1 : 0); Cfg().SetBool(L"ui.mode.asked", true); Cfg().Save();
    LogI(m == UiModeId::Classic ? L"Interface: Classic" : L"Interface: Modern");
    ApplyLookNow();
}

// Asked once after the update. Yes = Modern, the other button = Classic. The answer can be changed later in Settings > Appearance.
inline void UiAskMode() {
    if (!kClassicReady || kTestBuild || g_selftest || Cfg().Bool(L"ui.mode.asked", false)) return;
    const bool modern = Confirm(arabicUi
        ? L"اختار واجهة AnkhCore المفضلة لديك.\n\nModern (الزرار الأول): التصميم الجديد.\nClassic (إلغاء): التصميم الأصلي القديم.\n\nتقدر تغيّر اختيارك بعدين من الإعدادات."
        : L"Choose your AnkhCore interface.\n\nModern (first button): the new design.\nClassic (Cancel): the original design.\n\nYou can change it later in Settings.",
        L"Modern", false);
    UiSetMode(modern ? UiModeId::Modern : UiModeId::Classic);
}
