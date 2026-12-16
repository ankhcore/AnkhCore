// AnkhCore 3.1 utilities - Image Converter (Windows Imaging Component). The original is never touched and nothing is overwritten.
// WebP can be READ when Windows has its WebP codec; Windows cannot WRITE WebP, so it is not offered as an output.
// Animated and multi-page images: only the first frame is converted.
#pragma once
#include "util_core.h"
#include <wincodec.h>
#include <wincodecsdk.h>   // the metadata block reader and writer
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "oleaut32.lib")

namespace ak::util {

enum class ImgFormat { Png, Jpeg, Bmp, Tiff };
inline const wchar_t* ImgExtension(ImgFormat f) { return f == ImgFormat::Png ? L"png" : f == ImgFormat::Jpeg ? L"jpg" : f == ImgFormat::Bmp ? L"bmp" : L"tif"; }
inline GUID ImgContainer(ImgFormat f) {
    return f == ImgFormat::Png ? GUID_ContainerFormatPng : f == ImgFormat::Jpeg ? GUID_ContainerFormatJpeg
         : f == ImgFormat::Bmp ? GUID_ContainerFormatBmp : GUID_ContainerFormatTiff;
}
struct ImgOptions {
    ImgFormat format = ImgFormat::Png;
    int quality = 90;                  // JPEG only, 1..100
    UINT maxWidth = 0, maxHeight = 0;  // fit inside; 0 = no limit
    int scalePercent = 100;            // applied before the limits
    bool allowEnlarge = false;
    bool keepMetadata = false;         // possible only when the output has the same format as a JPEG or TIFF input
    std::wstring outputDir;            // empty = next to the original
};
struct ImgResult {
    std::wstring error, output, note;
    UINT width = 0, height = 0;
    bool metadataKept = false;
};
// The output size: percentage first, then fit inside the limits, keeping the proportions.
inline void ImgTargetSize(UINT w, UINT h, const ImgOptions& o, UINT& outW, UINT& outH) {
    double s = std::max(1, o.scalePercent) / 100.0;
    if (o.maxWidth && w * s > o.maxWidth) s = static_cast<double>(o.maxWidth) / w;
    if (o.maxHeight && h * s > o.maxHeight) s = static_cast<double>(o.maxHeight) / h;
    if (!o.allowEnlarge && s > 1.0) s = 1.0;
    outW = std::max(1u, static_cast<UINT>(w * s + 0.5));
    outH = std::max(1u, static_cast<UINT>(h * s + 0.5));
}
template <class T> struct Com {
    T* p = nullptr;
    Com() = default; Com(const Com&) = delete;
    ~Com() { if (p) p->Release(); }
    T** operator&() { return &p; }
    T* operator->() const { return p; }
    operator T*() const { return p; }
};
// EXIF orientation (1..8) of a JPEG or TIFF frame; 1 when there is none.
inline USHORT ImgOrientation(IWICBitmapFrameDecode* frame) {
    Com<IWICMetadataQueryReader> q;
    if (FAILED(frame->GetMetadataQueryReader(&q))) return 1;
    for (const wchar_t* path : { L"/app1/ifd/{ushort=274}", L"/ifd/{ushort=274}" }) {
        PROPVARIANT v; PropVariantInit(&v);
        if (SUCCEEDED(q->GetMetadataByName(path, &v))) {
            const USHORT o = v.vt == VT_UI2 ? v.uiVal : 1;
            PropVariantClear(&v);
            return o >= 1 && o <= 8 ? o : 1;
        }
    }
    return 1;
}
inline WICBitmapTransformOptions ImgTransform(USHORT orientation) {
    switch (orientation) {
        case 2: return WICBitmapTransformFlipHorizontal;
        case 3: return WICBitmapTransformRotate180;
        case 4: return WICBitmapTransformFlipVertical;
        case 5: return static_cast<WICBitmapTransformOptions>(WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal);
        case 6: return WICBitmapTransformRotate90;
        case 7: return static_cast<WICBitmapTransformOptions>(WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal);
        case 8: return WICBitmapTransformRotate270;
        default: return WICBitmapTransformRotate0;
    }
}
constexpr uint64_t kMaxImagePixels = 200ull * 1000 * 1000;   // a larger picture would need gigabytes of memory

// COM must be initialised on the calling thread.
inline ImgResult ConvertImage(const std::wstring& input, const ImgOptions& o) {
    ImgResult r;
    const std::wstring src = FullPath(input);
    if (src.empty() || !FileExists(Long(src))) { r.error = L"The image does not exist."; return r; }
    const std::wstring dir = o.outputDir.empty() ? ParentOf(src) : FullPath(o.outputDir);
    std::wstring stem, ext; SplitName(NameOf(src), stem, ext);

    Com<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) { r.error = L"The Windows imaging component is not available."; return r; }
    Com<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(Long(src).c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder))) {
        r.error = ExtOf(src) == L"webp" ? L"Windows cannot read WebP here. The WebP Image Extensions from the Microsoft Store add it."
                                        : L"This file is not an image Windows can read.";
        return r;
    }
    Com<IWICBitmapFrameDecode> frame;
    UINT w = 0, h = 0, frames = 1;
    decoder->GetFrameCount(&frames);
    if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h) { r.error = L"The image is damaged."; return r; }
    if (static_cast<uint64_t>(w) * h > kMaxImagePixels) { r.error = L"The image is too large (over 200 megapixels)."; return r; }
    if (frames > 1) r.note = L"Only the first frame or page was converted. ";

    GUID inFormat{}; decoder->GetContainerFormat(&inFormat);
    const GUID outFormat = ImgContainer(o.format);
    const bool canKeep = o.keepMetadata && IsEqualGUID(inFormat, outFormat) && (o.format == ImgFormat::Jpeg || o.format == ImgFormat::Tiff);
    if (o.keepMetadata && !canKeep) r.note += L"Photo information (EXIF) can only be kept when a JPEG or TIFF stays in its format; it was left out. ";
    // When the orientation tag is dropped, the pixels are turned instead, so photos do not come out sideways.
    const USHORT orientation = canKeep ? 1 : ImgOrientation(frame);

    Com<IWICFormatConverter> bgra;
    if (FAILED(factory->CreateFormatConverter(&bgra)) ||
        FAILED(bgra->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) { r.error = L"The image's colour format is not supported."; return r; }
    Com<IWICBitmap> decoded;   // fully in memory: rotating straight from a JPEG decoder is extremely slow
    if (FAILED(factory->CreateBitmapFromSource(bgra, WICBitmapCacheOnLoad, &decoded))) { r.error = L"The image could not be decoded."; return r; }
    IWICBitmapSource* current = decoded;
    Com<IWICBitmapFlipRotator> rotator;
    if (orientation != 1) {
        if (FAILED(factory->CreateBitmapFlipRotator(&rotator)) || FAILED(rotator->Initialize(current, ImgTransform(orientation)))) { r.error = L"The image could not be rotated."; return r; }
        current = rotator;
        current->GetSize(&w, &h);
    }
    ImgTargetSize(w, h, o, r.width, r.height);
    Com<IWICBitmapScaler> scaler;
    if (r.width != w || r.height != h) {
        if (FAILED(factory->CreateBitmapScaler(&scaler)) || FAILED(scaler->Initialize(current, r.width, r.height, WICBitmapInterpolationModeFant))) { r.error = L"The image could not be resized."; return r; }
        current = scaler;
    }
    if (static_cast<uint64_t>(r.width) * r.height > kMaxImagePixels) { r.error = L"The requested size is too large."; return r; }
    const UINT stride = r.width * 4;
    std::vector<BYTE> pixels(static_cast<size_t>(stride) * r.height);
    if (FAILED(current->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.size()), pixels.data()))) { r.error = L"The image could not be processed."; return r; }
    const bool alpha = o.format == ImgFormat::Png || o.format == ImgFormat::Tiff;
    bool transparent = false;
    for (size_t i = 3; i < pixels.size() && !transparent; i += 4) transparent = pixels[i] != 255;
    if (!alpha && transparent) {   // JPEG and BMP have no transparency: lay the picture on white (not on black)
        for (size_t i = 0; i < pixels.size(); i += 4) {
            const int a = pixels[i + 3];
            for (int c = 0; c < 3; ++c) pixels[i + c] = static_cast<BYTE>((pixels[i + c] * a + 255 * (255 - a) + 127) / 255);
            pixels[i + 3] = 255;
        }
        r.note += L"The format has no transparency: transparent areas became white. ";
    }
    Com<IWICBitmap> final;
    if (FAILED(factory->CreateBitmapFromMemory(r.width, r.height, GUID_WICPixelFormat32bppBGRA, stride, static_cast<UINT>(pixels.size()), pixels.data(), &final))) { r.error = L"Not enough memory."; return r; }

    if (kTestBuild && !InTestArea(JoinPath(dir, L"x"))) { TestRefused(L"write an image in " + dir); r.error = L"Refused in the test build."; return r; }
    if (!MakeDirs(dir, nullptr)) { r.error = L"The output folder could not be created."; return r; }
    const std::wstring temp = UniquePath(dir, stem + L".ankh-converting");
    bool ok = false;
    {
        Com<IWICStream> stream; Com<IWICBitmapEncoder> encoder; Com<IWICBitmapFrameEncode> out; Com<IPropertyBag2> bag;
        ok = !temp.empty() && SUCCEEDED(factory->CreateStream(&stream)) && SUCCEEDED(stream->InitializeFromFilename(Long(temp).c_str(), GENERIC_WRITE)) &&
             SUCCEEDED(factory->CreateEncoder(outFormat, nullptr, &encoder)) && SUCCEEDED(encoder->Initialize(stream, WICBitmapEncoderNoCache)) &&
             SUCCEEDED(encoder->CreateNewFrame(&out, &bag));
        if (ok && o.format == ImgFormat::Jpeg && bag) {
            PROPBAG2 option{}; wchar_t optionName[] = L"ImageQuality"; option.pstrName = optionName;
            VARIANT v; VariantInit(&v); v.vt = VT_R4; v.fltVal = std::clamp(o.quality, 1, 100) / 100.0f;
            ok = SUCCEEDED(bag->Write(1, &option, &v));
        }
        ok = ok && SUCCEEDED(out->Initialize(bag)) && SUCCEEDED(out->SetSize(r.width, r.height));
        if (ok && canKeep) {
            Com<IWICMetadataBlockReader> reader; Com<IWICMetadataBlockWriter> writer;
            r.metadataKept = SUCCEEDED(frame->QueryInterface(IID_PPV_ARGS(&reader))) && SUCCEEDED(out->QueryInterface(IID_PPV_ARGS(&writer))) &&
                             SUCCEEDED(writer->InitializeFromBlockReader(reader));
            if (!r.metadataKept) r.note += L"The photo information could not be copied. ";
        }
        if (ok) {
            WICPixelFormatGUID pf = alpha && transparent ? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat24bppBGR;
            ok = SUCCEEDED(out->SetPixelFormat(&pf));
            Com<IWICFormatConverter> to;
            ok = ok && SUCCEEDED(factory->CreateFormatConverter(&to)) && SUCCEEDED(to->Initialize(final, pf, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)) &&
                 SUCCEEDED(out->WriteSource(to, nullptr)) && SUCCEEDED(out->Commit()) && SUCCEEDED(encoder->Commit());
        }
    }
    if (ok) {
        r.output = UniquePath(dir, stem + L"." + ImgExtension(o.format));
        ok = !r.output.empty() && MoveFileExW(Long(temp).c_str(), Long(r.output).c_str(), 0);
    }
    if (!ok) { if (!temp.empty()) DeleteFileW(Long(temp).c_str()); r.output.clear(); r.metadataKept = false; r.error = L"The converted image could not be written."; }
    return r;
}

}  // namespace ak::util
