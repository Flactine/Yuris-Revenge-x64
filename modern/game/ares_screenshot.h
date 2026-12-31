// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include "dsurface.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
#include "game/gpu_sprite_batch.h"
#include "game/battle_capture.h"
#endif
#include "../windows_file.h"
#include "cpu_policy.h"
#include "debug_log.h"
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <memory>
#include <new>
#include <utility>

namespace AresScreenshot {
#pragma pack(push, 1)
struct Header {
    BITMAPFILEHEADER file;
    BITMAPINFOHEADER info;
    DWORD red, green, blue;
};
#pragma pack(pop)
static_assert(sizeof(Header) == 66);

struct Image {
    Header header{};
    std::unique_ptr<unsigned char[]> pixels;

    bool Prepare(int width, int height, int bytes, DWORD r, DWORD g, DWORD b)
    {
        pixels.reset();
        if (width <= 0 || height <= 0 || (bytes != 2 && bytes != 4) || !r || !g || !b ||
            (r & g) || (r & b) || (g & b) || (bytes == 2 && (r | g | b) > 0xffffu)) return false;
        const uint64_t row = uint64_t(width) * bytes;
        const uint64_t stride = (row + 3) & ~uint64_t(3);
        if (row > INT_MAX || stride > (MAXDWORD - sizeof(Header)) / height) return false;
        const DWORD size = static_cast<DWORD>(stride * height);
        pixels.reset(new (std::nothrow) unsigned char[size]);
        if (!pixels) return false;
        header.file.bfType = 0x4d42;
        header.file.bfOffBits = sizeof(Header);
        header.file.bfSize = sizeof(Header) + size;
        header.info.biSize = sizeof(BITMAPINFOHEADER);
        header.info.biWidth = width;
        header.info.biHeight = -height;
        header.info.biPlanes = 1;
        header.info.biBitCount = WORD(8 * bytes);
        header.info.biCompression = BI_BITFIELDS;
        header.info.biSizeImage = size;
        header.red = r;
        header.green = g;
        header.blue = b;
        return true;
    }

    bool Copy(const void *source, int pitch)
    {
        if (!pixels || !source) return false;
        const auto *src = static_cast<const unsigned char *>(source);
        const int height = -header.info.biHeight;
        const size_t row = size_t(header.info.biWidth) * (header.info.biBitCount / 8);
        const size_t stride = header.info.biSizeImage / height;
        if (size_t(pitch < 0 ? -int64_t(pitch) : pitch) < row) return false;
        if (pitch > 0 && size_t(pitch) == row && row == stride) {
            std::memcpy(pixels.get(), src, header.info.biSizeImage);
        } else {
            // Copy only the visible bytes. An odd-width 16-bit BMP needs two zero pad bytes.
            for (int y = 0; y < height; ++y) {
                auto *dst = pixels.get() + y * stride;
                std::memcpy(dst, src + int64_t(y) * pitch, row);
                if (stride != row) std::memset(dst + row, 0, stride - row);
            }
        }
        return true;
    }

    bool Write(wchar_t const *path) const
    {
        if (!pixels) return false;
        HANDLE file = YR::Win::OpenFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        const bool ok = WriteFile(file, &header, sizeof(header), &written, nullptr) && written == sizeof(header) &&
            WriteFile(file, pixels.get(), header.info.biSizeImage, &written, nullptr) && written == header.info.biSizeImage;
        if (CloseHandle(file) && ok) return true;
        DeleteFileW(path);
        SetLastError(ERROR_WRITE_FAULT);
        return false;
    }
};

using Name = wchar_t[96];
inline void Filename(Name &name, SYSTEMTIME const &t)
{
    swprintf_s(name, L"SCRN.%04u%02u%02u-%02u%02u%02u-%05u.BMP",
        t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
}

inline bool Save(Image const &image, wchar_t const *path)
{
    if (image.Write(path)) return true;
    if (GetLastError() != ERROR_FILE_EXISTS) return false;
    // One bounded retry for simultaneous captures, without probing prior names.
    LARGE_INTEGER counter{};
    QueryPerformanceCounter(&counter);
    wchar_t alternate[MAX_PATH + 48];
    swprintf_s(alternate, L"%.*ls-%lu-%lld.BMP", int(std::wcslen(path) - 4), path,
        GetCurrentProcessId(), counter.QuadPart);
    return image.Write(alternate);
}

// One game-thread producer, one owned BMP. No surface, game object or
// current-directory lookup crosses into the system thread pool.
class Writer {
    using Output = bool (*)(Image const &, wchar_t const *);
    Output output;
    PTP_WORK work = nullptr;
    std::atomic<bool> busy{false};
    Image pending;
    wchar_t path[MAX_PATH];

    static void CALLBACK Run(PTP_CALLBACK_INSTANCE, void *context, PTP_WORK)
    {
        auto &self = *static_cast<Writer *>(context);
        if (!self.output(self.pending, self.path))
            YR::DebugLog::Message("Screen capture failed.\n");
        self.pending.pixels.reset();
        self.busy.store(false, std::memory_order_release);
    }

public:
    static constexpr DWORD MaxBytes = 32u * 1024 * 1024;
    enum class Result { Queued, Saved, Failed };

    explicit Writer(Output save = Save) : output(save) {}
    Writer(const Writer &) = delete;
    Writer &operator=(const Writer &) = delete;

    void Drain()
    {
        if (work) WaitForThreadpoolWorkCallbacks(work, FALSE);
    }

    ~Writer()
    {
        Drain();
        if (work) CloseThreadpoolWork(work);
    }

    Result Submit(Image &image, SYSTEMTIME const &time, bool allowWorker)
    {
        if (!image.pixels) return Result::Failed;
        Name name;
        Filename(name, time);
        wchar_t resolved[MAX_PATH];
        const DWORD n = GetFullPathNameW(name, MAX_PATH, resolved, nullptr);
        const bool absolute = n && n < MAX_PATH;
        const bool full = busy.load(std::memory_order_acquire);
        // An earlier write must complete even if this one is forced serial.
        // Capture has already released the surface and restored the mouse.
        if (full) Drain();
        if (!full && allowWorker && absolute && image.header.info.biSizeImage <= MaxBytes) {
            if (!work) work = CreateThreadpoolWork(Run, this, nullptr);
            if (work) {
                std::memcpy(path, resolved, (n + 1) * sizeof(wchar_t));
                pending = std::move(image);
                busy.store(true, std::memory_order_relaxed);
                SubmitThreadpoolWork(work);
                return Result::Queued;
            }
        }
        return output(image, absolute ? resolved : name) ? Result::Saved : Result::Failed;
    }
};

inline bool Submit(Image &image)
{
    static Writer writer; // CRT teardown drains accepted writes on normal exit.
    SYSTEMTIME time{};
    GetLocalTime(&time);
    const bool parallel = YR::Cpu::AllowWorker(L"YR_X64_SERIAL_SCREENSHOT");
    return writer.Submit(image, time, parallel) != Writer::Result::Failed;
}

inline bool Capture_Surface(HWND window, DSurface &surface, Image &image)
{
    RECT client{};
    if (!window || IsIconic(window) || !GetClientRect(window, &client) ||
        client.right <= 0 || client.bottom <= 0) return false;
    const auto bounds = surface.Get_Rect();
    int x = 0, y = 0, width = bounds.Width, height = bounds.Height;
    // DX11 scales the full memory frame. DirectDraw can back the client
    // with a larger desktop or an off-screen primary, both needing clipping.
    if (WindowedMode && surface.Is_Direct_Draw()) {
        POINT origin{};
        if (!DSurface::Client_To_Surface(window, &origin)) return false;
        x = MAX(0, origin.x);
        y = MAX(0, origin.y);
        width = MIN(width, origin.x + client.right) - x;
        height = MIN(height, origin.y + client.bottom) - y;
    }
    DWORD r = 0xf800, g = 0x07e0, b = 0x001f;
    if (surface.Is_Direct_Draw()) {
        DDPIXELFORMAT format{};
        format.dwSize = sizeof(format);
        auto *dd = surface.Get_DD_Surface();
        if (!dd || dd->GetPixelFormat(&format) != DD_OK || !(format.dwFlags & DDPF_RGB)) return false;
        r = format.dwRBitMask;
        g = format.dwGBitMask;
        b = format.dwBBitMask;
    }
    const int bytes = surface.Bytes_Per_Pixel();
    if (!image.Prepare(width, height, bytes, r, g, b)) return false;
    // Resolve all deferred sprites before copying. The writer owns only
    // image.pixels. Keeping a permanent pixel-borrow tag for this one local
    // read would disable incremental color updates until surface destruction.
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
    const void *src = YR::Display::Lock_Frame_Copy(surface, Point2D(x, y));
#else
    const void *src = surface.Lock(Point2D(x, y));
#endif
    if (!src) return false;
    const bool copied = bytes == surface.Bytes_Per_Pixel() && image.Copy(src, surface.Stride());
    const Rect unchanged(0, 0, 0, 0);
    return surface.Unlock_Region(&unchanged) && copied;
}

// Shared screenshot selection: a failed preferred read must never retain a
// partial/stale image or prevent the original surface fallback.
template<class Preferred, class Fallback>
inline bool CapturePreferred(Image& image, Preferred&& preferred, Fallback&& fallback)
{
    image.pixels.reset();
    if (preferred(image) && image.pixels) return true;
    image.pixels.reset();
    return fallback(image);
}

inline bool CopyBGRA(Image& image, const void* pixels, unsigned width, unsigned height, std::size_t pitch)
{
    if (!pixels || width > INT_MAX || height > INT_MAX || pitch > INT_MAX) return false;
    return image.Prepare(int(width), int(height), 4, 0xff0000, 0xff00, 0xff) && image.Copy(pixels, int(pitch));
}

using PreferredCapture = bool (*)(HWND, Image&);
inline bool Capture(HWND window, DSurface& surface, Image& image, PreferredCapture preferred = nullptr)
{
    RECT client{};
    if (!window || IsIconic(window) || !GetClientRect(window, &client) ||
        client.right <= 0 || client.bottom <= 0) return false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
    const auto stamp = YR::Display::battleCapture.Read();
    const auto current = [&] { return stamp == YR::Display::battleCapture.Read(); };
#else
    const auto current = [] { return true; };
#endif
    // The preferred path can pump messages. Never fall back through a
    // reference to the old page or submit a partially superseded image.
    if (CapturePreferred(image, [&](Image& output) { return preferred && preferred(window, output); },
        [&](Image& output) { return current() && Capture_Surface(window, surface, output); }) && current()) return true;
    image.pixels.reset();
    return false;
}
}
