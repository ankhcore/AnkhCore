#pragma once
#include <windows.h>
#include <wincodec.h>
#include <string>
#include <vector>

// Items N4 & N6:
// - N4: "Wake Anubis" first-time onboarding model (zero-setup features first + 2 optional checkboxes).
// - N6: Look Sharing (image path + portable code) & One-Click Preset Bundles with Undo snapshot.

namespace ankh_bundles {

// N4: "صحّي أنوبيس" first-time screen state
struct WakeAnubisOption {
    std::wstring id;
    bool checked = false; // Optional, user decides
    std::wstring titleAr;
    std::wstring titleEn;
    std::wstring descAr;
    std::wstring descEn;
};

struct WakeAnubisModel {
    std::wstring readyNowTitleAr = L"شغّال فوراً بدون أي إعداد";
    std::wstring readyNowTitleEn = L"Works right away with zero setup";
    std::vector<std::wstring> zeroSetupFeaturesAr = {
        L"قراءة فورية لحرارة وأداء الجهاز (المعالج، الرام، القرص)",
        L"أوامر سريعة بالعامية المصرية والتنقل داخل عنخ كور",
        L"حماية المودات التلقائية والتراجع عن التغييرات"
    };
    std::vector<std::wstring> zeroSetupFeaturesEn = {
        L"Instant local PC telemetry (CPU, RAM, GPU, Disk)",
        L"Quick Egyptian Arabic & English commands and navigation",
        L"Automatic Mod Guard and instant Undo timeline"
    };
    std::vector<WakeAnubisOption> optionalSteps = {
        {L"thoth_ext", false,
         L"تفعيل إضافة المتصفح (Thoth) من داخل البرنامج",
         L"Enable browser extension (Thoth) from inside the app",
         L"تُحمَّل محلياً من حزمة عنخ كور بدون متاجر خارجية.",
         L"Loaded locally from AnkhCore package — no external store required."},
        {L"free_voice_key", false,
         L"إضافة مفتاح مجاني لصوت أنوبيس (Gemini / Groq)",
         L"Add a free voice key (Gemini / Groq)",
         L"اختياري تماماً — يمكنك إضافته لاحقاً من إعدادات أنوبيس.",
         L"Completely optional — you can add it anytime later in Anubis settings."}
    };
};

// N6: One-Click Preset Bundles (Theme + Mod Pack + Profile) with Undo
struct PresetBundle {
    std::wstring id;
    std::wstring nameAr;
    std::wstring nameEn;
    std::wstring themeId;
    std::wstring modPackId;
    std::wstring profileId;
};

struct PresetBundleSnapshot {
    std::wstring prevThemeId;
    std::wstring prevModPackId;
    std::wstring prevProfileId;
    bool valid = false;
};

inline const std::vector<PresetBundle>& BuiltinPresetBundles() {
    static const std::vector<PresetBundle> kBundles = {
        {L"gaming_full", L"وضع الألعاب الكامل", L"Full Gaming Bundle", L"Cyber Egypt", L"Performance", L"Gaming"},
        {L"pharaoh_focus", L"وضع التركيز الفرعوني", L"Pharaoh Focus Bundle", L"Pharaoh Gold", L"Egyptian", L"Creation"},
        {L"cinema_calm", L"وضع السينما الهادئ", L"Calm Cinema Bundle", L"Obsidian", L"Calm", L"Cinema"}
    };
    return kBundles;
}

inline PresetBundleSnapshot CaptureBundleSnapshot(const std::wstring& curTheme, const std::wstring& curModPack, const std::wstring& curProfile) {
    return {curTheme, curModPack, curProfile, true};
}

// N6: Look Sharing (image + code)
struct LookSharePackage {
    std::wstring lookName;
    std::wstring shareCode;      // e.g. ANKH-LOOK-v1:...
    std::wstring previewPngPath; // exported card/screenshot image path
};

inline std::wstring EncodeLookShareCode(const std::wstring& lookName, const std::wstring& themeId, const std::wstring& modPackId) {
    return L"ANKH-LOOK-v1|" + lookName + L"|" + themeId + L"|" + modPackId;
}

inline bool DecodeLookShareCode(const std::wstring& code, std::wstring& lookName, std::wstring& themeId, std::wstring& modPackId) {
    const std::wstring prefix = L"ANKH-LOOK-v1|";
    if (code.rfind(prefix, 0) != 0) return false;
    const size_t p1 = prefix.size();
    const size_t p2 = code.find(L'|', p1);
    if (p2 == std::wstring::npos) return false;
    const size_t p3 = code.find(L'|', p2 + 1);
    if (p3 == std::wstring::npos) return false;
    lookName = code.substr(p1, p2 - p1);
    themeId = code.substr(p2 + 1, p3 - (p2 + 1));
    modPackId = code.substr(p3 + 1);
    return !lookName.empty() && !themeId.empty();
}

// A4: Shareable v2 code carrying exact PortableLook parameters with ZERO personal data
inline std::wstring EncodeLookShareCodeV2(const std::wstring& themeId, int material, int tint, int blur, int motion, int glow) {
    return L"ANKH-LOOK-v2|" + themeId + L"|" + std::to_wstring(material) + L"|" + std::to_wstring(tint) + L"|" +
           std::to_wstring(blur) + L"|" + std::to_wstring(motion) + L"|" + std::to_wstring(glow);
}

inline bool DecodeLookShareCodeV2(const std::wstring& code, std::wstring& themeId, int& material, int& tint, int& blur, int& motion, int& glow) {
    const std::wstring prefix = L"ANKH-LOOK-v2|";
    if (code.rfind(prefix, 0) != 0) return false;
    std::vector<std::wstring> parts;
    for (size_t s = prefix.size(); s <= code.size();) {
        size_t e = code.find(L'|', s);
        if (e == std::wstring::npos) e = code.size();
        parts.push_back(code.substr(s, e - s));
        if (e == code.size()) break;
        s = e + 1;
    }
    if (parts.size() != 6 || parts[0].empty()) return false;
    themeId = parts[0];
    material = _wtoi(parts[1].c_str());
    tint = _wtoi(parts[2].c_str());
    blur = _wtoi(parts[3].c_str());
    motion = _wtoi(parts[4].c_str());
    glow = _wtoi(parts[5].c_str());
    return material >= 0 && material <= 4 && tint >= 5 && tint <= 92 && blur >= 0 && blur <= 2 && motion >= 0 && motion <= 2 && glow >= 0 && glow <= 3;
}

// A4: Export a clean 480x270 PNG swatch preview of the look (zero personal data)
inline bool SaveLookPreviewPng(const std::wstring& filePath, COLORREF bg, COLORREF panel, COLORREF accent,
                               const std::wstring& themeId, int material, int tintPct) {
    constexpr int W = 480, H = 270;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HDC mem = CreateCompatibleDC(nullptr);
    HBITMAP dib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib || !bits) {
        if (dib) DeleteObject(dib);
        if (mem) DeleteDC(mem);
        return false;
    }
    HGDIOBJ oldBmp = SelectObject(mem, dib);

    auto fillRc = [&](RECT r, COLORREF c) {
        HBRUSH b = CreateSolidBrush(c);
        FillRect(mem, &r, b);
        DeleteObject(b);
    };
    fillRc({0, 0, W, H}, bg);
    fillRc({24, 24, W - 24, H - 24}, panel);
    fillRc({24, 24, W - 24, 32}, accent);

    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, RGB(242, 244, 248));
    HFONT fTitle = CreateFontW(-24, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    HFONT fSub = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(mem, fTitle);
    RECT tr{44, 54, W - 44, 96};
    DrawTextW(mem, (L"AnkhCore Look  \x00B7  " + themeId).c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(mem, fSub);
    SetTextColor(mem, accent);
    const std::wstring sub = L"Material " + std::to_wstring(material) + L"  \x00B7  Tint " + std::to_wstring(tintPct) + L"%";
    RECT sr{44, 102, W - 44, 134};
    DrawTextW(mem, sub.c_str(), -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    const std::wstring code = EncodeLookShareCodeV2(themeId, material, tintPct, 1, 0, 2);
    SetTextColor(mem, RGB(180, 190, 205));
    RECT cr{44, 196, W - 44, 230};
    DrawTextW(mem, code.c_str(), -1, &cr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(mem, oldFont);
    DeleteObject(fTitle);
    DeleteObject(fSub);

    bool ok = false;
    IWICImagingFactory* fac = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac))) && fac) {
        IWICStream* stream = nullptr;
        IWICBitmapEncoder* enc = nullptr;
        IWICBitmapFrameEncode* frame = nullptr;
        if (SUCCEEDED(fac->CreateStream(&stream)) &&
            SUCCEEDED(stream->InitializeFromFilename(filePath.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(fac->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
            SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) &&
            SUCCEEDED(frame->Initialize(nullptr)) &&
            SUCCEEDED(frame->SetSize(W, H))) {
            WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
            if (SUCCEEDED(frame->SetPixelFormat(&fmt)) &&
                SUCCEEDED(frame->WritePixels(H, W * 4, W * H * 4, static_cast<BYTE*>(bits))) &&
                SUCCEEDED(frame->Commit()) &&
                SUCCEEDED(enc->Commit())) {
                ok = true;
            }
        }
        if (frame) frame->Release();
        if (enc) enc->Release();
        if (stream) stream->Release();
        fac->Release();
    }

    SelectObject(mem, oldBmp);
    DeleteObject(dib);
    DeleteDC(mem);
    return ok;
}

} // namespace ankh_bundles
