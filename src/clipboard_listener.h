// AnkhCore 2027 — Win32 Event-Driven Clipboard Listener & Privacy Guard.
// Uses AddClipboardFormatListener (zero CPU polling) and respects Windows clipboard privacy formats
// (ExcludeClipboardContentFromMonitorProcessing, CanIncludeInClipboardHistory) + app blacklist.
#pragma once
#include "eng_clipboard.h"
#include "eng_text_sanitize.h"
#include <wincodec.h>
#include <vector>

namespace ak {

inline const wchar_t* kDefaultClipboardBlacklist =
    L"KeePass.exe,KeePassXC.exe,1Password.exe,Bitwarden.exe,LastPass.exe,Dashlane.exe";

inline std::wstring ClipProcessNameOfWindow(HWND w) {
    if (!w) return {};
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (!pid) return {};
    HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hp) return {};
    wchar_t buf[MAX_PATH]{};
    DWORD len = MAX_PATH;
    std::wstring name;
    if (QueryFullProcessImageNameW(hp, 0, buf, &len) && len > 0) {
        name = NameOf(std::wstring(buf, len));
    }
    CloseHandle(hp);
    return name;
}

inline bool ClipIsProcessBlacklisted(const std::wstring& exeName, const std::wstring& blacklistCsv) {
    if (exeName.empty() || blacklistCsv.empty()) return false;
    const std::wstring target = Lower(ClipTrim(exeName));
    for (const auto& item : Split(blacklistCsv, L',')) {
        const std::wstring pat = Lower(ClipTrim(item));
        if (!pat.empty() && pat == target) return true;
    }
    return false;
}

inline bool ClipHasPrivacyExclusionFlag() {
    static const UINT fmtExclude = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    if (fmtExclude && IsClipboardFormatAvailable(fmtExclude)) return true;

    static const UINT fmtCanInclude = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    if (fmtCanInclude && IsClipboardFormatAvailable(fmtCanInclude)) {
        if (OpenClipboard(nullptr)) {
            bool blocked = false;
            if (HANDLE h = GetClipboardData(fmtCanInclude)) {
                if (const DWORD* p = static_cast<const DWORD*>(GlobalLock(h))) {
                    if (*p == 0) blocked = true;
                    GlobalUnlock(h);
                }
            }
            CloseClipboard();
            if (blocked) return true;
        }
    }
    return false;
}

inline bool ClipEncodeDibToPng(const BITMAPINFO* bmi, size_t dibSize, std::vector<uint8_t>& outPng, uint32_t& outW, uint32_t& outH) {
    if (!bmi || dibSize < sizeof(BITMAPINFOHEADER)) return false;
    const BITMAPINFOHEADER& ih = bmi->bmiHeader;
    if (ih.biWidth <= 0 || ih.biHeight == 0) return false;
    outW = static_cast<uint32_t>(ih.biWidth);
    outH = static_cast<uint32_t>(ih.biHeight < 0 ? -ih.biHeight : ih.biHeight);
    if (outW > 8192 || outH > 8192) return false;

    HDC hdc = GetDC(nullptr);
    if (!hdc) return false;
    const int colors = ih.biClrUsed ? static_cast<int>(ih.biClrUsed)
        : (ih.biBitCount <= 8 ? (1 << ih.biBitCount) : 0);
    const size_t hdrBytes = ih.biSize + static_cast<size_t>(colors) * sizeof(RGBQUAD)
        + (ih.biCompression == BI_BITFIELDS ? 12 : 0);
    if (hdrBytes > dibSize) { ReleaseDC(nullptr, hdc); return false; }

    const uint8_t* bits = reinterpret_cast<const uint8_t*>(bmi) + hdrBytes;
    HBITMAP hbmp = CreateDIBitmap(hdc, &ih, CBM_INIT, bits, bmi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, hdc);
    if (!hbmp) return false;

    bool ok = false;
    IWICImagingFactory* factory = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) && factory) {
        IWICBitmap* wicBmp = nullptr;
        if (SUCCEEDED(factory->CreateBitmapFromHBITMAP(hbmp, nullptr, WICBitmapUseAlpha, &wicBmp)) && wicBmp) {
            IStream* stream = nullptr;
            if (SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) && stream) {
                IWICBitmapEncoder* enc = nullptr;
                if (SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) && enc) {
                    if (SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache))) {
                        IWICBitmapFrameEncode* frame = nullptr;
                        if (SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) && frame) {
                            if (SUCCEEDED(frame->Initialize(nullptr)) &&
                                SUCCEEDED(frame->SetSize(outW, outH)) &&
                                SUCCEEDED(frame->WriteSource(wicBmp, nullptr)) &&
                                SUCCEEDED(frame->Commit()) &&
                                SUCCEEDED(enc->Commit())) {
                                STATSTG st{};
                                if (SUCCEEDED(stream->Stat(&st, STATFLAG_NONAME)) && st.cbSize.QuadPart > 0 && st.cbSize.QuadPart <= 16ULL * 1024 * 1024) {
                                    HGLOBAL hg = nullptr;
                                    if (SUCCEEDED(GetHGlobalFromStream(stream, &hg)) && hg) {
                                        if (const void* ptr = GlobalLock(hg)) {
                                            outPng.assign(static_cast<const uint8_t*>(ptr),
                                                          static_cast<const uint8_t*>(ptr) + static_cast<size_t>(st.cbSize.QuadPart));
                                            GlobalUnlock(hg);
                                            ok = true;
                                        }
                                    }
                                }
                            }
                            frame->Release();
                        }
                    }
                    enc->Release();
                }
                stream->Release();
            }
            wicBmp->Release();
        }
        factory->Release();
    }
    DeleteObject(hbmp);
    return ok;
}

class ClipboardListener {
public:
    bool Start(HWND wnd) {
        if (!wnd || attached_) return false;
        attached_ = AddClipboardFormatListener(wnd) != FALSE;
        if (attached_) hwnd_ = wnd;
        return attached_;
    }

    void Stop() {
        if (attached_ && hwnd_) {
            RemoveClipboardFormatListener(hwnd_);
        }
        attached_ = false;
        hwnd_ = nullptr;
    }

    void IgnoreSequence(DWORD seq) { ignoreSeq_ = seq; }

    uint64_t OnClipboardUpdate(ClipboardStore& store, const ClipboardPolicy& policy,
                               bool enabled, bool paused, uint64_t pausedUntilSec,
                               bool captureImages, const std::wstring& blacklistCsv) {
        if (!enabled || PrivacyOn()) return 0;
        const uint64_t now = ClipNowUnixSec();
        if (paused || (pausedUntilSec > 0 && now < pausedUntilSec)) return 0;

        const DWORD seq = GetClipboardSequenceNumber();
        if (seq != 0 && seq == ignoreSeq_) {
            ignoreSeq_ = 0;
            return 0;
        }

        if (ClipHasPrivacyExclusionFlag()) return 0;

        HWND owner = GetClipboardOwner();
        if (!owner) owner = GetForegroundWindow();
        const std::wstring sourceApp = ClipProcessNameOfWindow(owner);
        if (ClipIsProcessBlacklisted(sourceApp, blacklistCsv)) return 0;

        bool opened = false;
        for (int attempt = 0; attempt < 3; ++attempt) {
            if (OpenClipboard(hwnd_)) { opened = true; break; }
            Sleep(8);
        }
        if (!opened) return 0;

        uint64_t recordedId = 0;
        if (IsClipboardFormatAvailable(CF_UNICODETEXT)) {
            if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
                if (const wchar_t* p = static_cast<const wchar_t*>(GlobalLock(h))) {
                    const size_t maxChars = policy.maxTextChars + 1;
                    const size_t len = wcsnlen(p, maxChars);
                    if (len > 0 && len <= policy.maxTextChars) {
                        std::wstring text(p, len);
                        if (Lower(sourceApp) == L"msedge.exe") text = StripInvisibleAiMarkers(text);
                        recordedId = store.RecordText(text, sourceApp, now, policy);
                    }
                    GlobalUnlock(h);
                }
            }
        } else if (captureImages && IsClipboardFormatAvailable(CF_DIB)) {
            if (HANDLE h = GetClipboardData(CF_DIB)) {
                const size_t sz = GlobalSize(h);
                if (const BITMAPINFO* bmi = static_cast<const BITMAPINFO*>(GlobalLock(h))) {
                    std::vector<uint8_t> png;
                    uint32_t w = 0, hImg = 0;
                    const bool encOk = ClipEncodeDibToPng(bmi, sz, png, w, hImg);
                    GlobalUnlock(h);
                    if (encOk) {
                        recordedId = store.RecordImage(png, w, hImg, sourceApp, now, policy);
                    }
                }
            }
        }

        CloseClipboard();
        return recordedId;
    }

private:
    HWND hwnd_ = nullptr;
    bool attached_ = false;
    DWORD ignoreSeq_ = 0;
};

inline bool ClipWriteTextWithGuard(HWND owner, const std::wstring& text, ClipboardListener* listener) {
    if (!OpenClipboard(owner)) return false;
    bool ok = false;
    if (EmptyClipboard()) {
        const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
        if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
            if (void* p = GlobalLock(g)) {
                memcpy(p, text.c_str(), bytes);
                GlobalUnlock(g);
                ok = SetClipboardData(CF_UNICODETEXT, g) != nullptr;
            }
            if (!ok) GlobalFree(g);
        }
    }
    CloseClipboard();
    if (ok && listener) {
        listener->IgnoreSequence(GetClipboardSequenceNumber());
    }
    return ok;
}

// Puts a stored PNG back on the clipboard as a bitmap.
inline bool ClipWritePngWithGuard(HWND owner, const std::string& png, ClipboardListener* listener) {
    if (png.empty()) return false;
    IWICImagingFactory* f = nullptr; IWICStream* st = nullptr; IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICFormatConverter* cv = nullptr;
    HBITMAP bmp = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) && SUCCEEDED(f->CreateStream(&st)) &&
        SUCCEEDED(st->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(png.data())), static_cast<DWORD>(png.size()))) &&
        SUCCEEDED(f->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, &dec)) && SUCCEEDED(dec->GetFrame(0, &fr)) &&
        SUCCEEDED(f->CreateFormatConverter(&cv)) && SUCCEEDED(cv->Initialize(fr, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        UINT w = 0, h = 0; cv->GetSize(&w, &h);
        if (w && h && w <= 8192 && h <= 8192) {
            BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), static_cast<LONG>(w), -static_cast<LONG>(h), 1, 32, BI_RGB};
            void* bits = nullptr; HDC dc = GetDC(nullptr);
            bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            ReleaseDC(nullptr, dc);
            if (bmp && FAILED(cv->CopyPixels(nullptr, w * 4, w * 4 * h, static_cast<BYTE*>(bits)))) { DeleteObject(bmp); bmp = nullptr; }
        }
    }
    if (cv) cv->Release(); if (fr) fr->Release(); if (dec) dec->Release(); if (st) st->Release(); if (f) f->Release();
    if (!bmp) return false;
    bool ok = false;
    if (OpenClipboard(owner)) {
        // CF_BITMAP takes a device-dependent bitmap
        HBITMAP ddb = static_cast<HBITMAP>(CopyImage(bmp, IMAGE_BITMAP, 0, 0, 0));
        if (ddb && EmptyClipboard()) ok = SetClipboardData(CF_BITMAP, ddb) != nullptr;
        if (!ok && ddb) DeleteObject(ddb);
        CloseClipboard();
    }
    DeleteObject(bmp);
    if (ok && listener) listener->IgnoreSequence(GetClipboardSequenceNumber());
    return ok;
}

inline void ClipSendCtrlV() {
    INPUT in[4]{};
    in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = VK_CONTROL;
    in[1].type = INPUT_KEYBOARD; in[1].ki.wVk = 'V';
    in[2].type = INPUT_KEYBOARD; in[2].ki.wVk = 'V'; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3].type = INPUT_KEYBOARD; in[3].ki.wVk = VK_CONTROL; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

} // namespace ak
