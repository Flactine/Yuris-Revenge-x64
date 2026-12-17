// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "game/ares_screenshot.h"

static void ScreenshotChecks()
{
    using namespace AresScreenshot;
    SYSTEMTIME time{2026, 4, 0, 8, 16, 30, 5, 19};
    AresScreenshot::Name name;
    Filename(name, time);
    Check(!std::wcscmp(name, L"SCRN.20260408-163005-00019.BMP"), "local Ares screenshot timestamp");

    Image image;
    Check(!image.Prepare(0, 2, 2, 0xf800, 0x7e0, 31) &&
        !image.Prepare(INT_MAX, INT_MAX, 4, 0xff0000, 0xff00, 0xff) &&
        !image.Prepare(1, 1, 2, 0xf800, 0x7e0, 0x3f), "reject empty, overflowing and overlapping BMP masks");
    const unsigned char rows[] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20};
    const unsigned char expected[] = {11,12,13,14,15,16,0,0,1,2,3,4,5,6,0,0};
    const bool ready = image.Prepare(3, 2, 2, 0xf800, 0x7e0, 0x1f);
    Check(ready && !image.Copy(rows, 5) && image.Copy(rows + 10, -10) &&
        !std::memcmp(image.pixels.get(), expected, sizeof(expected)),
        "BMP copy respects negative pitch, odd width and zero padding");
    if (!ready) return;
    wchar_t path[80];
    swprintf_s(path, L"yr-bmp-test-%lu.BMP", GetCurrentProcessId());
    const bool created = image.Write(path);
    Check(created, "write an isolated BMP");
    if (created) {
        Check(!image.Write(path), "existing screenshots are never overwritten");
        HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL, nullptr);
        AresScreenshot::Header header{};
        unsigned char payload[sizeof(expected)]{};
        DWORD got = 0;
        Check(file != INVALID_HANDLE_VALUE && ReadFile(file, &header, sizeof(header), &got, nullptr) &&
            got == 66 && header.file.bfType == 0x4d42 && header.file.bfSize == 82 &&
            header.file.bfOffBits == 66 && header.info.biHeight == -2 && header.info.biWidth == 3 &&
            header.info.biBitCount == 16 && header.info.biCompression == BI_BITFIELDS &&
            header.green == 0x7e0 && ReadFile(file, payload, sizeof(payload), &got, nullptr) &&
            got == sizeof(payload) && !std::memcmp(payload, expected, sizeof(payload)),
            "BMP file header and top-down 565 pixels round trip");
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        Check(DeleteFileW(path), "close screenshot file");
    }
    Check(image.Prepare(2, 2, 4, 0xff0000, 0xff00, 0xff) && image.Copy(rows, 8) &&
        image.header.info.biBitCount == 32 && !std::memcmp(image.pixels.get(), rows, 16),
        "tight 32-bit RGB rows retain native masks");

    // Inspect the handoff without touching any real SCRN files. Only read
    // the worker's observations after draining or destroying the writer.
    static wchar_t target[MAX_PATH];
    const DWORD length = GetFullPathNameW(name, MAX_PATH, target, nullptr);
    if (!length || length >= MAX_PATH) return; // production forces inline I/O here
    static DWORD writerThread;
    static int writes;
    static bool intact;
    writes = 0;
    const auto inspect = [](Image const &shot, wchar_t const *file) {
        ++writes;
        writerThread = GetCurrentThreadId();
        intact = !std::wcscmp(file, target) && shot.pixels && shot.pixels[0] == 1 &&
            shot.pixels[15] == 16 && shot.header.info.biBitCount == 32;
        return intact;
    };
    using Result = AresScreenshot::Writer::Result;
    {
        AresScreenshot::Writer writer(inspect);
        Check(writer.Submit(image, time, false) == Result::Saved && image.pixels &&
            writerThread == GetCurrentThreadId(), "no worker keeps the original screenshot inline");
        const auto bytes = image.header.info.biSizeImage;
        image.header.info.biSizeImage = AresScreenshot::Writer::MaxBytes + 1;
        Check(writer.Submit(image, time, true) == Result::Saved && image.pixels &&
            writerThread == GetCurrentThreadId(), "over-budget screenshot stays inline");
        image.header.info.biSizeImage = bytes;
        Check(writer.Submit(image, time, true) == Result::Queued && !image.pixels,
            "worker takes exclusive ownership of captured pixels");
        Check(writer.Submit(image, time, true) == Result::Failed, "no replay of a moved screenshot");
        Check(image.Prepare(1, 1, 2, 0xf800, 0x7e0, 0x1f), "producer can reuse its image");
    }
    Check(writes == 3 && intact && writerThread != GetCurrentThreadId(),
        "normal shutdown drains the independent screenshot with its original path and data");
}
