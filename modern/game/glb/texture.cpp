// SPDX-License-Identifier: GPL-3.0-or-later
#include "model.h"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <stdexcept>

namespace YR::Glb {
// Only Windows' PNG/JPEG decoders are used. Never resolve a file or URI.
Image DecodeImage(const unsigned char* data, unsigned size, bool png, size_t remaining)
{
    using Microsoft::WRL::ComPtr;
    auto verify=[](HRESULT h) {
        if (FAILED(h)) throw std::runtime_error("bad embedded PNG/JPEG");
    };
    const HRESULT result=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    struct Apartment {
        bool release;
        ~Apartment() { if (release) CoUninitialize(); }
    } guard{SUCCEEDED(result)};
    if (result!=RPC_E_CHANGED_MODE) verify(result);
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    verify(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                            IID_PPV_ARGS(&factory)));
    verify(factory->CreateStream(&stream));
    verify(stream->InitializeFromMemory(const_cast<BYTE*>(data),size));
    verify(CoCreateInstance(png ? CLSID_WICPngDecoder : CLSID_WICJpegDecoder,
                            nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&decoder)));
    verify(decoder->Initialize(stream.Get(),WICDecodeMetadataCacheOnDemand));
    verify(decoder->GetFrame(0,&frame));
    Image image;
    verify(frame->GetSize(&image.width,&image.height));
    if (!image.width || !image.height || image.width>4096 || image.height>4096 ||
        size_t(image.width)*image.height>remaining)
        throw std::runtime_error("embedded texture exceeds pixel budget");
    verify(factory->CreateFormatConverter(&converter));
    verify(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,
                                 nullptr,0,WICBitmapPaletteTypeCustom));
    image.rgba.resize(4*image.width*image.height);
    verify(converter->CopyPixels(nullptr,image.width*4,UINT(image.rgba.size()),image.rgba.data()));
    return image;
}
}
