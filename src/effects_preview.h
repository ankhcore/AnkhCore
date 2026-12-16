#pragma once
// F17: In-app Effects Preview (before/after comparison, cancel without writing to system/Cfg,
// and explicit reporting of effects that cannot be simulated in-app).
#include <algorithm>
#include <string>
#include <vector>
#include "material.h"
#include "theme.h"

namespace ak {

struct EffectsPreviewSnapshot {
    int material = MatAcrylic;
    int clearBg = kClearBgDefault;
    int clearFrost = kClearFrostDefault;
    int clearBlur = kClearBlurDefault;
    int cardColor = -1;
    int cardTint = 0;

    bool operator==(const EffectsPreviewSnapshot& o) const {
        return material == o.material && clearBg == o.clearBg && clearFrost == o.clearFrost &&
               clearBlur == o.clearBlur && cardColor == o.cardColor && cardTint == o.cardTint;
    }
    bool operator!=(const EffectsPreviewSnapshot& o) const { return !(*this == o); }
};

struct EffectsPreviewState {
    bool active = false;
    EffectsPreviewSnapshot before;
    EffectsPreviewSnapshot after;

    void Begin(const EffectsPreviewSnapshot& current) {
        active = true;
        before = current;
        after = current;
    }
    void Cancel() {
        active = false;
        after = before;
    }
    bool HasChanges() const { return active && before != after; }
};

struct PreviewCapabilityNote {
    std::wstring en;
    std::wstring ar;
    bool nonSimulatable = true;
};

// Returns clear explanations of what cannot be simulated inside the in-app preview card.
inline std::vector<PreviewCapabilityNote> EffectsNonSimulatableNotes(const MaterialInput& env, const EffectsPreviewSnapshot& snap) {
    std::vector<PreviewCapabilityNote> notes;
    const Material resolved = ResolveMaterial({snap.material, env.transparencyOn, env.highContrast, env.batterySaver, env.onBattery, env.frostedOnBattery, env.build});
    if (resolved != snap.material) {
        if (!env.transparencyOn || env.highContrast || env.batterySaver) {
            notes.push_back({
                L"Windows currently turns off transparency (Transparency effects off, High Contrast, or Battery Saver), so live blur cannot be simulated here and falls back to Solid.",
                L"يعطّل ويندوز الشفافية حاليًا (إيقاف تأثيرات الشفافية أو التباين العالي أو موفر البطارية)، لذا لا يمكن محاكاة الضبابية الحية هنا وتعود للون الثابت.",
                true
            });
        } else if (env.build < kSystemBackdropBuild) {
            notes.push_back({
                L"Windows 10 does not support Windows 11 Acrylic/Mica backdrop composition; preview falls back to Wallpaper Glass.",
                L"ويندوز 10 لا يدعم خلفية Acrylic/Mica الخاصة بويندوز 11؛ ستظهر المعاينة بزجاج الخلفية بدلًا منها.",
                true
            });
        }
    }
    notes.push_back({
        L"Hardware GPU adapter switching and system-wide Explorer/Ptah visual mods cannot be simulated inside this card; they require applying and/or restarting.",
        L"تبديل بطاقة الرسوميات وتعديلات المستكشف/بتاح على مستوى النظام لا يمكن محاكاتها داخل هذه البطاقة؛ تتطلب التطبيق أو إعادة التشغيل.",
        true
    });
    return notes;
}

}  // namespace ak
