// SPDX-License-Identifier: GPL-3.0-or-later
#include "ares_ui.h"
#include "loading_background.h"
#include "dsurface.h"
#include "surface.h"
#include <memory>
#include <cstring>
#include <vector>

#include "pcx_colors_check.inc"

static void CheckPcxBackdrop()
{
    CheckPcxColors();
    char temp[MAX_PATH]{}, file[MAX_PATH]{};
    const auto length = GetTempPathA(MAX_PATH, temp);
    Verify(length && length < MAX_PATH && _snprintf_s(file, MAX_PATH, _TRUNCATE,
        "%syr-pcx-%lu-%llu.PCX", temp, GetCurrentProcessId(), GetTickCount64()) > 0,
        "temporary PCX test path");

    // A literal stream with no high-bit escapes is valid RLE and exercises
    // the previous 1 MiB ceiling. White last pixel catches premature EOF.
    enum class Stream { Literal, Runs, Truncated, PaletteMissing, RowOverflow };
    auto test = [&](int width, int height, int stride, bool cached, bool valid, const char* reason,
                    Stream stream = Stream::Literal) {
        const size_t pixels = size_t(stride) * height;
        std::vector<unsigned char> data(128 + pixels + 769);
        auto word = [&](size_t i, int n) {
            data[i] = static_cast<unsigned char>(n);
            data[i + 1] = static_cast<unsigned char>(n >> 8);
        };
        data[0] = 10; data[1] = 5; data[2] = 1; data[3] = 8;
        word(8, width - 1);
        word(10, height - 1);
        data[65] = 1;
        word(66, stride);
        const auto end = 128 + pixels;
        if (valid) {
            data[128 + width - 1] = 1;
            data[128 + stride * (height - 1)] = 1;
        }
        data[end - 1] = 1;
        data[end] = 12;
        data[end + 4] = data[end + 5] = data[end + 6] = 255;
        if (stream == Stream::Runs) {
            size_t offset = 128;
            for (int y = 0; y < height; ++y) {
                int left = stride - (y == height - 1);
                while (left > 0) {
                    const int run = (std::min)(63,left);
                    data[offset++] = static_cast<unsigned char>(0xc0 | run);
                    data[offset++] = 0;
                    left -= run;
                }
            }
            data[offset++] = 1;
            std::memmove(data.data()+offset,data.data()+end,769);
            data.resize(offset+769);
        }
        if (stream == Stream::Truncated) data[end-1] = 0xc1;
        if (stream == Stream::PaletteMissing) data[end] = 0;
        if (stream == Stream::RowOverflow) data[128+stride-1] = 0xc2;

        HANDLE out = CreateFileA(file, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, nullptr);
        if (out==INVALID_HANDLE_VALUE) std::printf("PCX fixture creation error: %lu\n",GetLastError());
        Verify(out != INVALID_HANDLE_VALUE, "exclusive PCX fixture creation");
        DWORD written{};
        const bool writtenAll = WriteFile(out, data.data(), DWORD(data.size()), &written, nullptr) &&
            written == data.size();
        CloseHandle(out);
        bool matched = false;
        if (writtenAll) {
            std::unique_ptr<Surface> page(cached ? nullptr : AresUI::LoadPagePicture(file));
            auto* image = cached ? AresUI::Picture(file) : page.get();
            matched = valid ? image && image->Get_Width() == width && image->Get_Height() == height &&
                image->Get_Pixel(Point2D(0, 0)) == 0 &&
                image->Get_Pixel(Point2D(width - 1, height - 1)) ==
                    static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(255, 255, 255)) : !image;
            if (matched && valid && !cached && width == 1920) {
                using namespace YR::Display;
                const auto white = static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(255,255,255));
                const Rect panel(560,280,800,520);
                BSurface screen(1920,1080,2);
                screen.Fill(0x1111);
                matched = DrawPagePCX(screen,file,panel.Top_Left(),panel) &&
                    screen.Get_Pixel(Point2D(0,0)) == 0 &&
                    screen.Get_Pixel(Point2D(1919,0)) == white &&
                    screen.Get_Pixel(Point2D(0,1079)) == white &&
                    screen.Get_Pixel(Point2D(1919,1079)) == white;
                PageCommands recording;
                BSurface square(960,960,2);
                PageCapture capture(&square,&recording);
                matched = matched && DrawPagePCX(square,file,panel.Top_Left(),panel) &&
                    recording.ops.size() == 1 && recording.ops[0].x == 0 && recording.ops[0].y == 210 &&
                    recording.ops[0].w == 960 && recording.ops[0].h == 540 &&
                    recording.ops[0].sourceWidth == 1920 && recording.ops[0].sourceHeight == 1080;
            }
            if (matched && valid && !cached && width == 1024) {
                using namespace YR::Display;
                const Rect panel(560,280,800,520);
                BSurface screen(1920,1080,2);
                screen.Fill(0x1111);
                matched = DrawPagePCX(screen,file,panel.Top_Left(),panel) &&
                    screen.Get_Pixel(Point2D(447,156))==0x1111 &&
                    screen.Get_Pixel(Point2D(448,156))==0 &&
                    screen.Get_Pixel(Point2D(1471,923))==static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(255,255,255)) &&
                    screen.Get_Pixel(Point2D(1472,923))==0x1111;
                PageCommands recording;
                PageCapture capture(&screen,&recording);
                matched = matched && DrawPagePCX(screen,file,panel.Top_Left(),panel) && recording.ops.size()==1 &&
                    recording.ops[0].x==448 && recording.ops[0].y==156 && recording.ops[0].w==1024 && recording.ops[0].h==768;
            }
            if (cached) AresUI::ResetAssets();
        }
        const bool removed = DeleteFileA(file) != FALSE;
        Verify(removed && matched, reason);
    };
    test(354, 100, 354, true, true, "354x100 cached PCX");
    test(256, 128, 256, true, true, "cached HUD art taller than 100");
    test(1024,768,1024,false,true,"1024x768 PCX remains native and centered at 1080p in software and capture");
    test(1920, 1080, 1920, true, false, "large images bypass HUD cache");
    test(1920, 1080, 1920, false, true, "1920x1080 PCX above 1 MiB: software corners and centered 960x540 capture");
    test(3840, 2160, 3840, false, true, "4K loading PCX reload without stale cache");
    test(3840, 2160, 3840, false, true, "4K scanline runs", Stream::Runs);
    test(1280, 720, 1280, false, false, "truncated final run rejected", Stream::Truncated);
    test(1280, 720, 1280, false, false, "missing palette rejected", Stream::PaletteMissing);
    test(1280, 720, 1280, false, false, "run spilling across rows rejected", Stream::RowOverflow);
    test(8194, 2, 8194, false, false, "oversized loading PCX width rejected");
    test(2, 8193, 2, false, false, "oversized loading PCX height rejected");
    test(1920, 2, 1918, false, false, "short loading PCX scanline rejected");
}
