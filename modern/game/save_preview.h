// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ares_screenshot.h"
#include <algorithm>
#include <filesystem>

namespace SavePreview {
using AresScreenshot::Image;
using AresScreenshot::Header;
using Path=std::filesystem::path;
struct Settings {
    bool enabled=true;
    int width=320, preview=200;
    void Set(bool on,int capture,int display) {
        enabled=on;
        width=std::clamp(capture,96,640);
        preview=std::clamp(display,120,420);
    }
};
inline Settings config;
inline Path Thumb(const Path& save) {
    return save.parent_path()/L"Thumbs"/(save.stem().wstring()+L".bmp");
}

// One sample per thumbnail pixel. Do not copy the full render target or its padding.
inline bool Sample(Image& image,const void* source,int pitch,int w,int h,int width,bool rgb565=true) {
    if (!source || w<16 || h<16 || w>32768 || h>32768 || pitch<w*2 || width<96 || width>640) return false;
    const int height=std::clamp((width*h+w/2)/w,1,640);
    if (!image.Prepare(width,height,2,rgb565?0xf800:0x7c00,rgb565?0x7e0:0x3e0,31)) return false;
    const auto stride=image.header.info.biSizeImage/height;
    for (int y=0;y<height;++y) {
        const auto* src=static_cast<const unsigned char*>(source)+size_t(y*h/height)*pitch;
        auto* dst=image.pixels.get()+stride*y;
        for (int x=0;x<width;++x) std::memcpy(dst+2*x,src+2*(x*w/width),2);
        if (width&1) std::memset(dst+2*width,0,2);
    }
    return true;
}

inline void Publish(const Path& save,const Image& image) noexcept {
    try {
        const auto file=Thumb(save);
        if (!image.pixels) { DeleteFileW(file.c_str()); return; }
        if (!CreateDirectoryW(file.parent_path().c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return;
        LARGE_INTEGER tick{};
        QueryPerformanceCounter(&tick);
        auto temp=file;
        temp+=L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(tick.QuadPart)+L".tmp";
        if (image.Write(temp.c_str())) {
            if (MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING)) return;
            DeleteFileW(temp.c_str());
        }
        // The save has already changed. An old preview would describe another game.
        DeleteFileW(file.c_str());
    } catch (...) {} // An optional sidecar cannot fail the save.
}

inline Image Read(const Path& save) noexcept {
    Image image;
    try {
        const auto file=Thumb(save);
        HANDLE in=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
            OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (in==INVALID_HANDLE_VALUE) return {};
        Header hd{};
        DWORD bytes{};
        LARGE_INTEGER length{};
        const auto& b=hd.info;
        const bool ok=GetFileSizeEx(in,&length) && ReadFile(in,&hd,sizeof hd,&bytes,nullptr) &&
            bytes==sizeof hd && hd.file.bfType==0x4d42 && hd.file.bfOffBits==sizeof hd &&
            b.biSize==sizeof b && b.biBitCount==16 && b.biPlanes==1 && b.biCompression==BI_BITFIELDS &&
            b.biWidth>=96 && b.biWidth<=640 && b.biHeight<0 && b.biHeight>=-640 &&
            hd.blue==31 && ((hd.red==0xf800 && hd.green==0x7e0) || (hd.red==0x7c00 && hd.green==0x3e0)) &&
            image.Prepare(b.biWidth,-b.biHeight,2,hd.red,hd.green,hd.blue) &&
            image.header.file.bfSize==length.QuadPart && hd.file.bfSize==length.QuadPart &&
            image.header.info.biSizeImage==b.biSizeImage &&
            ReadFile(in,image.pixels.get(),b.biSizeImage,&bytes,nullptr) && bytes==b.biSizeImage;
        CloseHandle(in);
        if (!ok) return {};
    } catch (...) { return {}; }
    return image;
}

Image Capture();
inline const Image* menu=nullptr;
struct MenuFrame {
    Image image;
    const Image* previous=menu;
    explicit MenuFrame(bool active) {
        if (active && config.enabled && !menu) { image=Capture(); menu=&image; }
    }
    ~MenuFrame() { menu=previous; }
};
}
