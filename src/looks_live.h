#pragma once
#include "wake_and_bundles.h"
#include "faces_profiles.h"

inline ankh_bundles::PresetBundleSnapshot g_bundleSnap;
inline PortableLook g_bundleUndoLook{};
#include "portable_look.h"

PortableLook CurrentPortableLook() {
    return {ActiveTheme().id, Cfg().Int(L"appearance.material", MatAcrylic, 0, 4),
        Cfg().Int(L"appearance.tint", kTintDefault, 5, 92), Cfg().Int(L"appearance.blur", 1, 0, 2),
        Cfg().Int(L"appearance.cardColor", -1, -1, 0xffffff), Cfg().Int(L"appearance.cardTint", 0, 0, 100),
        Cfg().Int(L"appearance.motion", MotionFull, 0, 2),
        Cfg().Int(L"appearance.glow", 2, 0, 3),
        ClearBgPct(Cfg().Int(L"appearance.clearBg", kClearBgDefault, 0, 100)),
        ClearBgPct(Cfg().Int(L"appearance.clearFrost", kClearFrostDefault, 0, 100)),
        ClearBlurPx(Cfg().Int(L"appearance.clearBlur", kClearBlurDefault, 0, kClearBlurMax)),
        Cfg().Bool(L"appearance.lightEffects", false) ? 1 : 0};
}
bool StorePortableLook(const PortableLook& v) {
    return Cfg().RestoreEntries(std::vector<LookUndoEntry>{
        {L"appearance.theme", 's', v.id},
        {L"appearance.material", 'i', std::to_wstring(v.material)},
        {L"appearance.tint", 'i', std::to_wstring(v.tint)},
        {L"appearance.blur", 'i', std::to_wstring(v.blur)},
        {L"appearance.cardColor", 'i', std::to_wstring(v.color)},
        {L"appearance.cardTint", 'i', std::to_wstring(v.strength)},
        {L"appearance.motion", 'i', std::to_wstring(v.motion)},
        {L"appearance.glow", 'i', std::to_wstring(v.glow)},
        {L"appearance.clearBg", 'i', std::to_wstring(v.clearBg)},
        {L"appearance.clearFrost", 'i', std::to_wstring(v.clearFrost)},
        {L"appearance.clearBlur", 'i', std::to_wstring(v.clearBlur)},
        {L"appearance.lightEffects", 'b', v.lightEffects ? L"true" : L"false"}
    });
}
void UsePortableLook(const PortableLook& v, const std::wstring& name) {
    if (!v.Valid() || g_selftest) return;
    const auto motionName = v.motion == 0 ? (arabicUi ? L"كاملة" : L"full")
        : v.motion == 1 ? (arabicUi ? L"مخففة" : L"reduced") : (arabicUi ? L"متوقفة" : L"off");
    const auto msg = arabicUi
        ? (L"تطبيق «" + name + L"» على عنخ كور؟\nالتخطيط: " + UiLabel(ThemeById(v.id).name) + L"  •  الشفافية: "
            + std::to_wstring(v.tint) + L"%  •  الحركة: " + motionName + L"\nيمكنك التراجع من صفحة النشاط.")
        : (L"Apply " + name + L" to AnkhCore? Layout: " + v.id + L". Tint " + std::to_wstring(v.tint)
            + L"%. Motion: " + motionName + L". You can undo this in Activity.");
    if (MessageBoxW(g_wnd, msg.c_str(), kProductFull, MB_YESNO | MB_DEFBUTTON2) != IDYES) return;
    EndThemeTrial(false);
    SnapshotLookForUndo(name);
    if (!StorePortableLook(v)) {
        AddToast(arabicUi ? L"تعذّر حفظ المظهر." : L"Could not save the look.", col::err, 0);
    }
    ApplyLookNow();
}
void PortableLookFile(bool save) {
    if (g_selftest || TestGuard(L"Portable appearance file")) return;
    wchar_t path[MAX_PATH]{};
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner = g_wnd;
    dialog.lpstrFilter = L"AnkhCore appearance (*.anktheme)\0*.anktheme\0\0";
    dialog.lpstrFile = path;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrDefExt = L"anktheme";
    dialog.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (save) {
        if (!GetSaveFileNameW(&dialog)) return;
        const auto data = CurrentPortableLook().Encode();
        if (data.empty() || !WriteAtomic(path, reinterpret_cast<const uint8_t*>(data.data()), data.size()))
            AddToast(arabicUi ? L"تعذّر حفظ ملف الثيم." : L"Could not save the theme file.", col::err, 0);
        else AddToast(arabicUi ? L"تم حفظ المظهر." : L"Appearance saved.", col::ok, 0);
    } else {
        if (!GetOpenFileNameW(&dialog)) return;
        std::ifstream file(path, std::ios::binary);
        char buf[257];
        file.read(buf, sizeof(buf));
        PortableLook v{};
        if (file.bad() || !PortableLook::Decode(std::string(buf, static_cast<size_t>(file.gcount())), v)) {
            AddToast(arabicUi ? L"ملف ثيم غير مدعوم أو تالف." : L"Unsupported or invalid theme file.", col::err, 0);
            return;
        }
        UsePortableLook(v, arabicUi ? L"مظهر مستورد" : L"Imported look");
    }
}
void BoardSave(const std::vector<DashItem>& items);
void PortableLooks(Ctx& c) {
    Section(c, L"AnkhCore looks", L"Presets change this app only. Save your layout, material, tint and motion as an .anktheme file. The 30 second trial applies to layout cards above.");
    struct Preset { const wchar_t* name; PortableLook value; };
    static const Preset choices[] = {
        {L"Ankh Original", {L"aether-glass", MatClear, 25, 2, 0x05080f, 20, MotionFull, 2, 30, 60, 14, 0}},
        {L"Pharaoh Gold",  {L"anubis-hud", MatClear, 50, 2, 0x241807, 64, MotionFull, 2, 38, 62, 14, 0}},
        {L"Nile Glass",    {L"versa-glass", MatClear, 32, 2, 0x125375, 42, MotionFull, 2, 30, 60, 14, 0}},
        {L"Obsidian",      {L"behance-dark", MatClear, 80, 1, 0x080a0f, 78, MotionReduced, 1, 45, 70, 12, 0}},
        {L"Horus",         {L"neutral-glass", MatClear, 48, 2, 0x3b3322, 46, MotionReduced, 2, 32, 60, 14, 0}},
        {L"Cyber Egypt",   {L"futuristic-scifi", MatClear, 42, 2, 0x1d1e54, 48, MotionFull, 2, 30, 60, 14, 0}},
        {L"Pure Windows",  {L"windows-glass", MatAcrylic, 55, 1, -1, 0, MotionReduced, 1, 30, 60, 14, 0}},
        {L"Performance",   {L"classic", MatSolid, 92, 0, -1, 0, MotionOff, 0, 100, 0, 0, 1}}
    };
    const auto cur = CurrentPortableLook();
    for (size_t i = 0; i < std::size(choices); i += 2) {
        std::vector<BtnSpec> pair;
        for (size_t j = i; j < i + 2; ++j) {
            const auto& p = choices[j];
            const bool active = cur.id == p.value.id && cur.material == p.value.material && cur.motion == p.value.motion && cur.color == p.value.color;
            pair.push_back({p.name, active ? Btn::Primary : Btn::Secondary, true, [j] { UsePortableLook(choices[j].value, choices[j].name); }});
        }
        Buttons(c, pair);
    }
    Buttons(c, {{L"Save look", Btn::Secondary, g_trialTheme.empty(), [] { PortableLookFile(true); }},
                {L"Import look", Btn::Secondary, true, [] { PortableLookFile(false); }},
                {arabicUi ? L"نسخ كود المظهر" : L"Copy share code", Btn::Secondary, true, [] {
                    const auto curL = CurrentPortableLook();
                    const std::wstring code = ankh_bundles::EncodeLookShareCodeV2(
                        curL.id.empty() ? L"aether-glass" : curL.id, curL.material, curL.tint, curL.blur, curL.motion, curL.glow);
                    if (OpenClipboard(g_wnd)) {
                        EmptyClipboard();
                        const size_t bytes = (code.size() + 1) * sizeof(wchar_t);
                        if (HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
                            if (void* p = GlobalLock(hg)) { memcpy(p, code.c_str(), bytes); GlobalUnlock(hg); }
                            SetClipboardData(CF_UNICODETEXT, hg);
                        }
                        CloseClipboard();
                        AddToast(arabicUi ? L"تم نسخ كود مشاركة المظهر (بدون أي بيانات شخصية)." : L"Look share code copied (no personal data).", col::ok, 0);
                    }
                }},
                {arabicUi ? L"تصدير صورة المظهر" : L"Export look PNG", Btn::Secondary, true, [] {
                    if (g_selftest || TestGuard(L"Export look PNG")) return;
                    wchar_t path[MAX_PATH] = L"ankhcore-look.png";
                    OPENFILENAMEW dialog{sizeof(dialog)};
                    dialog.hwndOwner = g_wnd;
                    dialog.lpstrFilter = L"PNG image (*.png)\0*.png\0\0";
                    dialog.lpstrFile = path;
                    dialog.nMaxFile = MAX_PATH;
                    dialog.lpstrDefExt = L"png";
                    dialog.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;
                    if (!GetSaveFileNameW(&dialog)) return;
                    const auto curL = CurrentPortableLook();
                    const bool ok = ankh_bundles::SaveLookPreviewPng(path, col::bg, col::panel, col::accent, curL.id, curL.material, curL.tint);
                    AddToast(ok ? (arabicUi ? L"تم تصدير صورة المظهر." : L"Look preview PNG saved.")
                                : (arabicUi ? L"تعذر حفظ صورة المظهر." : L"Could not save look PNG."), ok ? col::ok : col::err, 0);
                }},
                {arabicUi ? L"استقبال كود مظهر" : L"Import share code", Btn::Secondary, true, [] {
                    std::wstring code;
                    if (OpenClipboard(g_wnd)) {
                        if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
                            if (const wchar_t* s = static_cast<const wchar_t*>(GlobalLock(h))) {
                                if (wcsncmp(s, L"ANKH-LOOK-v", 11) == 0) code = s;
                                GlobalUnlock(h);
                            }
                        }
                        CloseClipboard();
                    }
                    if (code.empty() && !PromptText(arabicUi ? L"استقبال كود مظهر" : L"Import look code",
                                                     arabicUi ? L"الصق كود المظهر (ANKH-LOOK-v2|...):" : L"Paste look code (ANKH-LOOK-v2|...):", code)) return;
                    std::wstring tid; int mat = 0, tint = 50, blur = 1, mot = 0, glow = 2;
                    PortableLook next = CurrentPortableLook();
                    if (ankh_bundles::DecodeLookShareCodeV2(code, tid, mat, tint, blur, mot, glow)) {
                        next.id = tid; next.material = mat; next.tint = tint; next.blur = blur; next.motion = mot; next.glow = glow;
                    } else {
                        std::wstring name, modPack;
                        if (!ankh_bundles::DecodeLookShareCode(code, name, tid, modPack)) {
                            AddToast(arabicUi ? L"كود المظهر غير صحيح." : L"Invalid look share code.", col::err, 0);
                            return;
                        }
                        next.id = tid;
                    }
                    if (!next.Valid()) { AddToast(arabicUi ? L"إعدادات المظهر غير مدعومة." : L"Unsupported look settings.", col::err, 0); return; }
                    g_bundleUndoLook = CurrentPortableLook();
                    g_bundleSnap = ankh_bundles::CaptureBundleSnapshot(g_bundleUndoLook.id, L"", L"");
                    UsePortableLook(next, arabicUi ? L"مظهر مستلم بالكود" : L"Shared look");
                }}});

    // N5: the three faces. Each one arranges the Dashboard and wears its look, only after a yes. Power and fans are not touched.
    {
        static std::vector<BtnSpec> faces; faces.clear();
        for (int f = 0; f < 3; ++f) {
            const auto face = ankh_faces::DefaultFaceConfig(static_cast<ankh_faces::FaceId>(f));
            const size_t look = f == 0 ? 5 : f == 1 ? 1 : 2;   // Cyber Egypt / Pharaoh Gold / Nile Glass
            const PortableLook worn = choices[look].value;
            const std::wstring name = arabicUi ? face.nameAr : face.nameEn;
            faces.push_back({name, Btn::Secondary, true, [face, worn, name] {
                if (!Confirm((arabicUi ? face.summaryAr : face.summaryEn) + (arabicUi ? L"\n\nأرتّب الداشبورد وألبّسه الشكل ده؟" : L"\n\nArrange the Dashboard and wear this look?"), L"Apply")) return;
                std::vector<DashItem> items;
                for (int id : face.dashboardBlocks) items = DashBoardToggle(std::move(items), id);
                Cfg().SetBool(L"dashboard.boardOn", true);
                BoardSave(items);
                UsePortableLook(worn, name.c_str());
            }});
        }
        Buttons(c, faces);
    }

    // N6: One-Click Preset Bundles with Undo
    {
        const auto& bundles = ankh_bundles::BuiltinPresetBundles();
        std::vector<BtnSpec> bBtns;
        for (size_t i = 0; i < bundles.size(); ++i) {
            const auto& b = bundles[i];
            const size_t themeIdx = (i == 0) ? 5 : (i == 1) ? 1 : 3; // Cyber Egypt / Pharaoh Gold / Obsidian
            const PortableLook targetLook = choices[themeIdx].value;
            bBtns.push_back({arabicUi ? b.nameAr : b.nameEn, Btn::Secondary, true, [i, targetLook] {
                g_bundleUndoLook = CurrentPortableLook();
                g_bundleSnap = ankh_bundles::CaptureBundleSnapshot(g_bundleUndoLook.id, L"", L"");
                UsePortableLook(targetLook, arabicUi ? ankh_bundles::BuiltinPresetBundles()[i].nameAr : ankh_bundles::BuiltinPresetBundles()[i].nameEn);
            }});
        }
        if (g_bundleSnap.valid) {
            bBtns.push_back({arabicUi ? L"تراجع عن الحزمة" : L"Undo bundle", Btn::Primary, true, [] {
                if (!g_bundleSnap.valid) return;
                UsePortableLook(g_bundleUndoLook, arabicUi ? L"استعادة المظهر السابق" : L"Restored previous look");
                g_bundleSnap.valid = false;
            }});
        }
        Buttons(c, bBtns);
    }
}
