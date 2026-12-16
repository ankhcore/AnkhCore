// AnkhCore 3.1 utilities - Metadata Inspector. Reads only. The inspected file is never run or loaded as a program
// (programs are parsed as data; picture, audio and video details come from the Windows property system).
#pragma once
#include "image_converter.h"
#include "duplicate_finder.h"
#include "bulk_renamer.h"
#include <propsys.h>
#include <propkey.h>
#include <propvarutil.h>
#include <wintrust.h>
#include <softpub.h>
#include <wincrypt.h>
#pragma comment(lib, "propsys.lib")
#pragma comment(lib, "version.lib")
#pragma comment(lib, "wintrust.lib")
#pragma comment(lib, "crypt32.lib")

namespace ak::util {

struct MetaField { std::wstring label, value; };
struct MetaSection { std::wstring title; std::vector<MetaField> fields; };
struct MetaReport {
    std::wstring error, path;
    std::vector<MetaSection> sections;
    bool hasLocation = false;         // the picture says where it was taken
};
inline const std::wstring* MetaValue(const MetaReport& r, const wchar_t* section, const wchar_t* label) {
    for (const auto& s : r.sections)
        if (s.title == section)
            for (const auto& f : s.fields) if (f.label == label) return &f.value;
    return nullptr;
}
inline std::wstring FileTimeText(uint64_t t) { return FormatFileDate(t, L"yyyy-MM-dd HH:mm:ss"); }
inline std::wstring PeArchitectureName(WORD machine, bool managedAnyCpu) {
    if (managedAnyCpu) return L".NET, any processor";
    switch (machine) {
        case IMAGE_FILE_MACHINE_I386: return L"32-bit (x86)";
        case IMAGE_FILE_MACHINE_AMD64: return L"64-bit (x64)";
        case IMAGE_FILE_MACHINE_ARM64: return L"64-bit (ARM64)";
        case IMAGE_FILE_MACHINE_ARMNT: return L"32-bit (ARM)";
        default: return L"Unknown (0x" + Hex(reinterpret_cast<const uint8_t*>(&machine), 2) + L")";
    }
}
// The machine type from the file's headers. 0 = not a Windows program.
inline WORD PeMachine(const std::wstring& path) {
    HANDLE f = CreateFileW(Long(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return 0;
    WORD machine = 0; IMAGE_DOS_HEADER dos{}; DWORD got = 0;
    if (ReadFile(f, &dos, sizeof(dos), &got, nullptr) && got == sizeof(dos) && dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew > 0 && dos.e_lfanew < (1 << 24)) {
        LARGE_INTEGER at{}; at.QuadPart = dos.e_lfanew;
        struct { DWORD signature; IMAGE_FILE_HEADER file; } nt{};
        if (SetFilePointerEx(f, at, nullptr, FILE_BEGIN) && ReadFile(f, &nt, sizeof(nt), &got, nullptr) && got == sizeof(nt) && nt.signature == IMAGE_NT_SIGNATURE) machine = nt.file.Machine;
    }
    CloseHandle(f);
    return machine;
}
struct SignatureInfo { std::wstring state, signer; };
// Embedded Authenticode signature. Windows components signed only through a catalog show as "no embedded signature".
// No network is used (cached revocation data only).
inline SignatureInfo CheckSignature(const std::wstring& path) {
    SignatureInfo s;
    WINTRUST_FILE_INFO file{ sizeof(file) };
    file.pcwszFilePath = path.c_str();
    WINTRUST_DATA data{ sizeof(data) };
    data.dwUIChoice = WTD_UI_NONE;
    data.fdwRevocationChecks = WTD_REVOKE_NONE;
    data.dwUnionChoice = WTD_CHOICE_FILE;
    data.pFile = &file;
    data.dwStateAction = WTD_STATEACTION_VERIFY;
    data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    const LONG rc = WinVerifyTrust(static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &data);
    if (CRYPT_PROVIDER_DATA* prov = WTHelperProvDataFromStateData(data.hWVTStateData))
        if (CRYPT_PROVIDER_SGNR* signer = WTHelperGetProvSignerFromChain(prov, 0, FALSE, 0))
            if (CRYPT_PROVIDER_CERT* cert = WTHelperGetProvCertFromChain(signer, 0)) {
                wchar_t name[256]{};
                if (cert->pCert && CertGetNameStringW(cert->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, name, 256) > 1) s.signer = name;
            }
    data.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &data);
    s.state = rc == ERROR_SUCCESS ? L"Valid"
            : rc == TRUST_E_NOSIGNATURE ? L"No embedded signature"
            : rc == TRUST_E_BAD_DIGEST ? L"BROKEN: the file was changed after it was signed"
            : rc == CERT_E_EXPIRED ? L"Signed with an expired certificate"
            : rc == CERT_E_UNTRUSTEDROOT || rc == CERT_E_CHAINING ? L"Signed, but the certificate is not trusted"
            : rc == TRUST_E_EXPLICIT_DISTRUST ? L"The signer is explicitly distrusted"
            : L"Not verified";
    return s;
}
inline void AddField(MetaSection& s, const wchar_t* label, const std::wstring& value) { if (!value.empty()) s.fields.push_back({ label, value }); }
inline void AddSection(MetaReport& r, MetaSection& s) { if (!s.fields.empty()) r.sections.push_back(std::move(s)); }

// COM must be initialised on the calling thread. `withHash` reads the whole file.
inline MetaReport InspectFile(const std::wstring& path, bool withHash = false, const std::atomic<bool>* cancel = nullptr) {
    MetaReport r;
    r.path = FullPath(path);
    if (r.path.empty() || !FileExists(Long(r.path))) { r.error = L"The file does not exist."; return r; }
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExW(Long(r.path).c_str(), GetFileExInfoStandard, &a)) { r.error = L"The file cannot be read."; return r; }
    auto time = [](const FILETIME& t) { return FileTimeText((static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime); };
    MetaSection file{ L"File" };
    AddField(file, L"Name", NameOf(r.path));
    const uint64_t size = (static_cast<uint64_t>(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
    AddField(file, L"Size", FormatBytes(size) + L" (" + std::to_wstring(size) + L" bytes)");
    AddField(file, L"Created", time(a.ftCreationTime));
    AddField(file, L"Modified", time(a.ftLastWriteTime));
    if (withHash) {
        std::string digest;
        const HashStatus hs = HashFile(r.path, 0, digest, cancel);
        AddField(file, L"SHA-256", hs == HashStatus::Ok ? HashHex(digest) : L"Could not be read");
    }
    AddSection(r, file);

    Com<IPropertyStore> store;
    if (SUCCEEDED(SHGetPropertyStoreFromParsingName(r.path.c_str(), nullptr, GPS_BESTEFFORT, IID_PPV_ARGS(&store)))) {
        auto text = [&](const PROPERTYKEY& key) {
            std::wstring out;
            PROPVARIANT v; PropVariantInit(&v);
            if (SUCCEEDED(store->GetValue(key, &v)) && v.vt != VT_EMPTY) {
                PWSTR s = nullptr;
                if (SUCCEEDED(PSFormatForDisplayAlloc(key, v, PDFF_DEFAULT, &s)) && s) {
                    for (const wchar_t* c = s; *c; ++c) if (*c != 0x200E && *c != 0x200F && !(*c >= 0x202A && *c <= 0x202E)) out += *c;   // drop direction marks
                    CoTaskMemFree(s);
                }
                PropVariantClear(&v);
            }
            return out;
        };
        MetaSection image{ L"Picture" };
        AddField(image, L"Dimensions", text(PKEY_Image_Dimensions));
        AddField(image, L"Resolution (DPI)", text(PKEY_Image_HorizontalResolution));
        AddField(image, L"Bit depth", text(PKEY_Image_BitDepth));
        AddField(image, L"Color space", text(PKEY_Image_ColorSpace));
        AddField(image, L"Camera maker", text(PKEY_Photo_CameraManufacturer));
        AddField(image, L"Camera model", text(PKEY_Photo_CameraModel));
        AddField(image, L"Date taken", text(PKEY_Photo_DateTaken));
        AddField(image, L"Exposure time", text(PKEY_Photo_ExposureTime));
        AddField(image, L"F-stop", text(PKEY_Photo_FNumber));
        AddField(image, L"ISO", text(PKEY_Photo_ISOSpeed));
        AddField(image, L"Focal length", text(PKEY_Photo_FocalLength));
        AddSection(r, image);
        MetaSection location{ L"Location" };
        AddField(location, L"Latitude", text(PKEY_GPS_Latitude));
        AddField(location, L"Longitude", text(PKEY_GPS_Longitude));
        AddField(location, L"Altitude", text(PKEY_GPS_Altitude));
        r.hasLocation = !location.fields.empty();
        AddSection(r, location);
        MetaSection video{ L"Video" };
        const std::wstring vw = text(PKEY_Video_FrameWidth), vh = text(PKEY_Video_FrameHeight);
        if (!vw.empty() && !vh.empty()) AddField(video, L"Resolution", vw + L" x " + vh);
        AddField(video, L"Frame rate", text(PKEY_Video_FrameRate));
        AddField(video, L"Video bitrate", text(PKEY_Video_EncodingBitrate));
        AddField(video, L"Total bitrate", text(PKEY_Video_TotalBitrate));
        AddField(video, L"Video codec", text(PKEY_Video_Compression));
        AddSection(r, video);
        MetaSection media{ L"Audio and duration" };   // Windows reports the first audio stream only
        AddField(media, L"Duration", text(PKEY_Media_Duration));
        AddField(media, L"Audio codec", text(PKEY_Audio_Format));
        AddField(media, L"Channels", text(PKEY_Audio_ChannelCount));
        AddField(media, L"Sample rate", text(PKEY_Audio_SampleRate));
        AddField(media, L"Audio bitrate", text(PKEY_Audio_EncodingBitrate));
        AddSection(r, media);
    }

    const WORD machine = PeMachine(r.path);
    if (machine) {
        MetaSection app{ L"Program" };
        AddField(app, L"Architecture", PeArchitectureName(machine, false));
        DWORD ignored = 0;
        const DWORD n = GetFileVersionInfoSizeW(r.path.c_str(), &ignored);
        std::vector<BYTE> info(n);
        if (n && GetFileVersionInfoW(r.path.c_str(), 0, n, info.data())) {
            struct Lang { WORD language, page; };
            Lang* lang = nullptr; UINT len = 0;
            if (VerQueryValueW(info.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&lang), &len) && len >= sizeof(Lang)) {
                auto get = [&](const wchar_t* key) {
                    wchar_t q[96]; swprintf(q, 96, L"\\StringFileInfo\\%04x%04x\\%ls", lang->language, lang->page, key);
                    wchar_t* v = nullptr; UINT vl = 0;
                    return VerQueryValueW(info.data(), q, reinterpret_cast<void**>(&v), &vl) && vl ? std::wstring(v, wcsnlen(v, vl)) : std::wstring();
                };
                AddField(app, L"Product name", get(L"ProductName"));
                AddField(app, L"Product version", get(L"ProductVersion"));
                AddField(app, L"File version", get(L"FileVersion"));
                AddField(app, L"Company (as written in the file)", get(L"CompanyName"));
                AddField(app, L"Description", get(L"FileDescription"));
            }
        }
        const SignatureInfo sig = CheckSignature(r.path);
        AddField(app, L"Digital signature", sig.state);
        AddField(app, L"Signed by", sig.signer);
        AddSection(r, app);
    }

    Com<IWICImagingFactory> factory; Com<IWICBitmapDecoder> decoder; Com<IWICBitmapFrameDecode> frame;
    if (!machine && SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->CreateDecoderFromFilename(Long(r.path).c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame))) {
        MetaSection codec{ L"Image data" };
        UINT w = 0, h = 0, frames = 0, contexts = 0;
        if (SUCCEEDED(frame->GetSize(&w, &h))) AddField(codec, L"Pixels", std::to_wstring(w) + L" x " + std::to_wstring(h));
        if (SUCCEEDED(decoder->GetFrameCount(&frames)) && frames > 1) AddField(codec, L"Frames", std::to_wstring(frames));
        frame->GetColorContexts(0, nullptr, &contexts);
        AddField(codec, L"Embedded color profile", contexts ? L"Yes" : L"No");
        AddSection(r, codec);
    }
    return r;
}

}  // namespace ak::util
