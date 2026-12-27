// SPDX-License-Identifier: GPL-3.0-or-later
#include "ares_pcx_colors.h"
#include "gpu_page_art.h"
#include "pcx_picture_owner.h"
#include "text_icon.h"
#include <array>

static void CheckPcxColors()
{
    using namespace YR::Display;
    auto copyColors = [](const Surface& owner, const Rect& source, const void* current, std::size_t pitch,
                         std::span<BGRA8> output) {
        const auto view = AresUI::BorrowPictureColors(owner, source, current, pitch);
        if (!view.pixels || output.size() != std::size_t(source.Width) * source.Height) return false;
        for (int y = 0; y < source.Height; ++y)
            std::copy_n(view.pixels + std::size_t(y) * view.stride, source.Width,
                        output.data() + std::size_t(y) * source.Width);
        return true;
    };
    struct Restore {
        bool value = requestRgb888;
        int rl = DSurface::RedLeft, rr = DSurface::RedRight, gl = DSurface::GreenLeft, gr = DSurface::GreenRight,
            bl = DSurface::BlueLeft, br = DSurface::BlueRight;
        ~Restore()
        {
            requestRgb888 = value;
            DSurface::RedLeft = rl;
            DSurface::RedRight = rr;
            DSurface::GreenLeft = gl;
            DSurface::GreenRight = gr;
            DSurface::BlueLeft = bl;
            DSurface::BlueRight = br;
        }
    } restore;
    DSurface::RedLeft = 3;
    DSurface::RedRight = 11;
    DSurface::GreenLeft = 2;
    DSurface::GreenRight = 5;
    DSurface::BlueLeft = 3;
    DSurface::BlueRight = 0;
    char folder[MAX_PATH]{}, path[MAX_PATH]{};
    Verify(GetTempPathA(MAX_PATH, folder) && _snprintf_s(path, MAX_PATH, _TRUNCATE, "%syr-pcx-colors-%lu-%llu.pcx",
                                                         folder, GetCurrentProcessId(), GetTickCount64()) > 0,
           "PCX color test path");
    const auto write = [&](bool planar, bool page = false) {
        std::vector<unsigned char> data(128);
        data[0] = 10;
        data[1] = 5;
        data[2] = 1;
        data[3] = 8;
        data[8] = 2;
        data[10] = 1;
        data[65] = planar ? 3 : 1;
        data[66] = 4;
        if (page) {
            // 800x600 page, image-wide runs split at PCX scanline boundaries.
            // The first and last row differ only by their authored low bits.
            data[8] = 31;
            data[9] = 3;
            data[10] = 87;
            data[11] = 2;
            data[66] = 32;
            data[67] = 3;
            for (int y = 0; y < 600; ++y) {
                for (int plane = 0; plane < (planar ? 3 : 1); ++plane) {
                    const int base[] = {16, 40, 8};
                    for (int x = 0; x < 800; x += 63) {
                        data.push_back(static_cast<unsigned char>(0xc0 | (std::min)(63, 800 - x)));
                        data.push_back(static_cast<unsigned char>((planar ? base[plane] : 1) + (y & 1)));
                    }
                }
            }
        }
        if (planar && !page) {
            const unsigned char rows[][12] = {{16, 17, 255, 0, 40, 41, 0, 0, 8, 9, 255, 0},
                                              {0, 17, 16, 0, 0, 41, 40, 0, 0, 9, 8, 0}};
            for (const auto& row : rows)
                for (auto c : row) {
                    if (c >= 0xc0) data.push_back(0xc1);
                    data.push_back(c);
                }
        } else if (!planar) {
            const unsigned char indices[] = {0, 1, 2, 0, 3, 1, 0, 0};
            if (!page) data.insert(data.end(), std::begin(indices), std::end(indices));
            data.push_back(12);
            const auto palette = data.size();
            data.resize(palette + 768);
            data[palette + 3] = 16;
            data[palette + 4] = 40;
            data[palette + 5] = 8;
            data[palette + 6] = 17;
            data[palette + 7] = 41;
            data[palette + 8] = 9;
        }
        HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        DWORD written{};
        const bool ok = WriteFile(file, data.data(), DWORD(data.size()), &written, nullptr) && written == data.size();
        CloseHandle(file);
        return ok;
    };
    std::array<BGRA8, 6> colors;
    requestRgb888 = false;
    Verify(write(false), "write indexed PCX low-bit fixture");
    {
        std::unique_ptr<Surface> legacy(AresUI::LoadPagePicture(path));
        auto* pixels = legacy ? legacy->Lock() : nullptr;
        Verify(pixels && !copyColors(*legacy, Rect(0, 0, 3, 2), pixels, legacy->Stride(), colors),
               "default565 allocates no PCX provenance");
        if (pixels) legacy->Unlock();
    }
    requestRgb888 = true;
    {
        std::unique_ptr<Surface> image(AresUI::LoadPagePicture(path));
        auto* pixels = image ? static_cast<unsigned short*>(image->Lock()) : nullptr;
        Verify(pixels && pixels[1] == pixels[2] &&
                   copyColors(*image, Rect(0, 0, 3, 2), pixels, image->Stride(), colors) &&
                   colors[1].word == 0xff102808u && colors[2].word == 0xff112909u,
               "indexed PCX keeps distinct source low bits and opaque colors");
        if (pixels) {
            std::array<BGRA8, 2> clipped;
            Verify(copyColors(*image, Rect(1, 0, 2, 1), pixels + 1, image->Stride(), clipped) &&
                       clipped[0].word == 0xff102808u && clipped[1].word == 0xff112909u,
                   "clipped PCX query uses supplied row origin");
            const auto prior = pixels[1];
            pixels[1] ^= 1;
            Verify(!copyColors(*image, Rect(0, 0, 3, 2), pixels, image->Stride(), colors),
                   "PCX pixel rewrite rejects original colors");
            pixels[1] = prior;
            Verify(!copyColors(*image, Rect(0, 0, 3, 2), pixels, 5, colors) &&
                       !copyColors(*image, Rect(0, 0, 3, 2), pixels, ~std::size_t{}, colors),
                   "PCX short or overflowing pitch rejected");
            image->Unlock();
        }
        YR::Text::Icon icon;
        icon.file = path;
        icon.height = 2;
        YR::Text::LoadTextIcon(icon);
        auto* iconPixels = icon.image ? static_cast<unsigned short*>(icon.image->Lock()) : nullptr;
        Verify(iconPixels && iconPixels[0] == 0 && iconPixels[3] == 1 &&
                   copyColors(*icon.image, Rect(0, 0, 3, 2), iconPixels, icon.image->Stride(), colors) &&
                   colors[3].word == 0xff000000u,
               "indexed PCX icon retains zero-key mask and visible black");
        if (iconPixels) icon.image->Unlock();
        icon.image.reset();
        icon.height = 4;
        YR::Text::LoadTextIcon(icon);
        std::array<BGRA8, 24> scaled;
        iconPixels = icon.image ? static_cast<unsigned short*>(icon.image->Lock()) : nullptr;
        Verify(iconPixels && copyColors(*icon.image, Rect(0, 0, 6, 4), iconPixels, icon.image->Stride(), scaled) &&
                   scaled[2].word == 0xff102808u && scaled[4].word == 0xff112909u,
               "text-icon nearest-neighbor scale retains PCX provenance");
        if (iconPixels) icon.image->Unlock();
        BSurface foreign(3, 2, 2);
        Verify(!copyColors(foreign, Rect(0, 0, 3, 2), colors.data(), 12, colors),
               "foreign BSurface has no inferred provenance");
    }
    Verify(DeleteFileA(path), "release indexed PCX fixture");
    Verify(write(true), "write planar PCX low-bit fixture");
    {
        YR::Text::Icon icon;
        icon.file = path;
        icon.height = 2;
        YR::Text::LoadTextIcon(icon);
        auto* pixels = icon.image ? static_cast<unsigned short*>(icon.image->Lock()) : nullptr;
        Verify(pixels && pixels[0] == pixels[1] && pixels[2] == 0 && pixels[3] == 1 &&
                   copyColors(*icon.image, Rect(0, 0, 3, 2), pixels, icon.image->Stride(), colors) &&
                   colors[0].word == 0xff102808u && colors[1].word == 0xff112909u && colors[2].word == 0xffff00ffu,
               "planar PCX keeps low bits while magenta zero key and visible black follow legacy pixels");
        if (pixels) icon.image->Unlock();
    }
    Verify(DeleteFileA(path), "release planar PCX fixture");
    // Destructor removes the index; a surviving test snapshot must not retain
    // an owner or leave a stale entry at a later allocator reuse.
    auto registry = AresUI::PcxDetail::Sources();
    const auto entries = registry->owners.size(), bytes = registry->bytes;
    AresUI::PcxDetail::Snapshot* source = nullptr;
    auto owned = AresUI::PcxDetail::Create(2, 2, source);
    const Surface* identity = owned.get();
    Verify(source && registry->owners.contains(identity), "PCX owner registers once");
    Verify(!AresUI::HasPictureColors(*owned), "unsealed PCX source cannot authorize uploads");
    owned.reset();
    Verify(!registry->owners.contains(identity) && registry->owners.size() == entries && registry->bytes == bytes,
           "PCX owner teardown removes identity and restores budget");
    const auto prior = registry->bytes;
    registry->bytes = AresUI::PcxDetail::Registry::Limit;
    auto fallback = AresUI::PcxDetail::Create(2, 2, source);
    registry->bytes = prior;
    Verify(!source && !AresUI::HasPictureColors(*fallback), "PCX budget exhaustion retains original surface only");
    auto large = AresUI::PcxDetail::Create(513, 1, source);
    Verify(!source && !AresUI::HasPictureColors(*large), "ordinary icons remain size bounded");
    const auto providers = uiColors888;
    Bind_Ui_Color_Sources888();
    for (bool planar : {false, true}) {
        Verify(write(planar, true), "write PCX loading page");
        PageCommands page;
        {
            std::unique_ptr<Surface> image(AresUI::LoadPagePicture(path));
            Verify(image && Page_Bitmap(page, Rect(0, 0, 800, 600), *image), "load and record large PCX");
        }
        Verify(DeleteFileA(path), "release PCX page file");
        Verify(page.storage.size() == 800 * 600 / 2 && page.storage888.size() == 800 * 600 && page.ops.size() == 1 &&
                   page.ops[0].skip == 1 && page.storage888.front().word == 0xff102808u &&
                   page.storage888.back().word == 0xff112909u && registry->bytes == prior,
               "page-owned colors survive PCX teardown without increasing the 565 packet");
        page.Clear();
        Verify(page.storage888.empty(), "page reset drops high image data");
    }
    uiColors888 = providers;
    registry->bytes = AresUI::PcxDetail::Registry::PageLimit;
    auto capped = AresUI::PcxDetail::Create(800, 600, source, true);
    Verify(!source, "page budget exhaustion falls back to the original decoder");
    auto cappedIcon = AresUI::PcxDetail::Create(2, 2, source);
    registry->bytes = prior;
    Verify(!source, "larger page allocation cannot underflow the icon budget");
}
