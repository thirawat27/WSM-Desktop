#include "wsm/clipboard_image.hpp"

#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstring>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;

namespace wsm::services {
namespace {

struct Com {
    const bool ours = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    ~Com() { if (ours) CoUninitialize(); }
};

ComPtr<IWICImagingFactory> factory() {
    ComPtr<IWICImagingFactory> f;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
    return f;
}

constexpr UINT kMaxSide = 32767;
constexpr size_t kMaxPixels = 100'000'000;

}  // namespace

std::string png_of_bitmap(HBITMAP bitmap) {
    if (!bitmap) return {};
    Com com;
    const auto f = factory();
    if (!f) return {};
    ComPtr<IWICBitmap> source;
    ComPtr<IStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IWICFormatConverter> rows;
    UINT w = 0, h = 0;
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    // Windows programs leave the alpha of a bitmap empty: read as alpha, all of it would be clear.
    if (FAILED(f->CreateBitmapFromHBITMAP(bitmap, nullptr, WICBitmapIgnoreAlpha, &source)) || FAILED(source->GetSize(&w, &h)) ||
        !w || !h || static_cast<size_t>(w) * h > kMaxPixels ||
        FAILED(f->CreateFormatConverter(&rows)) ||
        FAILED(rows->Initialize(source.Get(), format, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) ||
        FAILED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
        FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) ||
        FAILED(frame->SetSize(w, h)) || FAILED(frame->SetPixelFormat(&format)) ||
        FAILED(frame->WriteSource(rows.Get(), nullptr)) || FAILED(frame->Commit()) || FAILED(encoder->Commit())) return {};
    STATSTG st{};
    HGLOBAL memory = nullptr;
    if (FAILED(stream->Stat(&st, STATFLAG_NONAME)) || FAILED(GetHGlobalFromStream(stream.Get(), &memory))) return {};
    const auto* p = static_cast<const char*>(GlobalLock(memory));
    if (!p) return {};
    std::string png(p, static_cast<size_t>(st.cbSize.QuadPart));
    GlobalUnlock(memory);
    return png;
}

std::string dib_of_png(const std::string& png) {
    if (png.size() < 8 || png.size() > 0x7fffffff) return {};
    Com com;
    const auto f = factory();
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> rows;
    UINT w = 0, h = 0;
    if (!f || FAILED(f->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(png.data())), static_cast<DWORD>(png.size()))) ||
        FAILED(f->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h || w > kMaxSide || h > kMaxSide ||
        static_cast<size_t>(w) * h > kMaxPixels || FAILED(f->CreateFormatConverter(&rows)) ||
        FAILED(rows->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return {};
    const size_t wide = static_cast<size_t>(w) * 4, stride = (static_cast<size_t>(w) * 3 + 3) & ~size_t{3};
    std::string px(wide * h, '\0');
    if (FAILED(rows->CopyPixels(nullptr, static_cast<UINT>(wide), static_cast<UINT>(px.size()), reinterpret_cast<BYTE*>(px.data())))) return {};
    std::string dib(sizeof(BITMAPINFOHEADER) + stride * h, '\0');
    BITMAPINFOHEADER head{};
    head.biSize = sizeof head;
    head.biWidth = static_cast<LONG>(w);
    head.biHeight = static_cast<LONG>(h);
    head.biPlanes = 1;
    head.biBitCount = 24;
    head.biSizeImage = static_cast<DWORD>(stride * h);
    std::memcpy(dib.data(), &head, sizeof head);
    for (UINT y = 0; y < h; ++y) {
        const auto* from = reinterpret_cast<const unsigned char*>(px.data()) + wide * y;
        auto* to = reinterpret_cast<unsigned char*>(dib.data()) + sizeof head + stride * (h - 1 - y);
        // On white, as programs without alpha show it.
        for (UINT x = 0; x < w; ++x, from += 4, to += 3)
            for (int k = 0; k < 3; ++k) to[k] = static_cast<unsigned char>(std::min(255, from[k] + 255 - from[3]));
    }
    return dib;
}

std::vector<uint8_t> bgra_of_png(const std::string& png, int& width, int& height, int most) {
    if (png.size() < 8 || png.size() > 0x7fffffff) return {};
    Com com;
    const auto f = factory();
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> rows;
    UINT w = 0, h = 0;
    if (!f || FAILED(f->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(png.data())), static_cast<DWORD>(png.size()))) ||
        FAILED(f->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h ||
        w > static_cast<UINT>(most) || h > static_cast<UINT>(most) || FAILED(f->CreateFormatConverter(&rows)) ||
        FAILED(rows->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return {};
    std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4);
    if (FAILED(rows->CopyPixels(nullptr, w * 4, static_cast<UINT>(px.size()), px.data()))) return {};
    width = static_cast<int>(w); height = static_cast<int>(h);
    return px;
}

}  // namespace wsm::services
