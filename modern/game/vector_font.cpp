// SPDX-License-Identifier: GPL-3.0-or-later
#include "vector_font.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwrite_2.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace YR::Text {
namespace {
using Microsoft::WRL::ComPtr;
using Face = ComPtr<IDWriteFontFace>;

struct Entry {
    wchar_t ch{};
    int width{}, height{};
    Glyph result{};
    std::vector<unsigned char> pixels;
};

struct Font {
    ComPtr<IDWriteFactory2> factory;
    Face file, system;
    bool legacyWidths{};
    std::vector<unsigned char> scratch;
    // Zero means absent. A miss (including a missing character) occupies
    // one FIFO slot. Never search the cache, even on replacement.
    unsigned short index[65536]{};
    Entry cache[2048];
    unsigned next{};

    bool LoadFile(const wchar_t* path, unsigned faceIndex)
    {
        wchar_t full[MAX_PATH];
        const DWORD n = GetFullPathNameW(path, MAX_PATH, full, nullptr);
        ComPtr<IDWriteFontFile> source;
        if (!n || n >= MAX_PATH || FAILED(factory->CreateFontFileReference(full, nullptr, &source))) return false;
        BOOL supported;
        DWRITE_FONT_FILE_TYPE type;
        DWRITE_FONT_FACE_TYPE kind;
        UINT32 faces;
        if (FAILED(source->Analyze(&supported, &type, &kind, &faces)) || !supported || faceIndex >= faces) return false;
        auto* ref = source.Get();
        return SUCCEEDED(factory->CreateFontFace(kind, 1, &ref, faceIndex, DWRITE_FONT_SIMULATIONS_NONE, &file));
    }

    bool LoadFamily(const wchar_t* name, unsigned weight)
    {
        ComPtr<IDWriteFontCollection> fonts;
        ComPtr<IDWriteFontFamily> family;
        ComPtr<IDWriteFont> match;
        UINT32 id;
        BOOL found;
        return SUCCEEDED(factory->GetSystemFontCollection(&fonts, FALSE)) &&
            SUCCEEDED(fonts->FindFamilyName(name, &id, &found)) && found &&
            SUCCEEDED(fonts->GetFontFamily(id, &family)) &&
            SUCCEEDED(family->GetFirstMatchingFont(static_cast<DWRITE_FONT_WEIGHT>(weight),
                DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &match)) &&
            SUCCEEDED(match->CreateFontFace(&system));
    }

    bool Raster(Entry& entry, IDWriteFontFace* face)
    {
        const UINT32 code = entry.ch;
        UINT16 glyph;
        if (!face || FAILED(face->GetGlyphIndices(&code, 1, &glyph)) || !glyph) return false;
        DWRITE_FONT_METRICS metrics{};
        DWRITE_GLYPH_METRICS cell{};
        face->GetMetrics(&metrics);
        if (!metrics.designUnitsPerEm || !metrics.ascent ||
            FAILED(face->GetDesignGlyphMetrics(&glyph, 1, &cell)) || !cell.advanceWidth) return false;

        // Keep natural advances, with one pixel of spacing supplied by
        // BitFont. Only fixed-layout compatibility mode squeezes a wide face.
        constexpr int scale = 4;
        const int h = entry.height;
        const float em = float(h * scale);
        const float advance = em * cell.advanceWidth / metrics.designUnitsPerEm;
        const bool fixed = legacyWidths && entry.width;
        int w = fixed ? entry.width : std::clamp(int(std::ceil(advance / scale)) - 1, 1, h * 2);
        const int baseline = int(std::round(em * metrics.ascent / (metrics.ascent + metrics.descent)));
        DWRITE_MATRIX transform{fixed ? std::min(1.f, w * scale / advance) : 1.f, 0, 0, 1, 0, 0};
        DWRITE_GLYPH_RUN run{face, em, 1, &glyph, &advance, nullptr, FALSE, 0};
        ComPtr<IDWriteGlyphRunAnalysis> analysis;
        constexpr auto texture = DWRITE_TEXTURE_ALIASED_1x1;
        RECT ink{};
        const auto measure = [&] {
            return SUCCEEDED(factory->CreateGlyphRunAnalysis(&run, &transform, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                DWRITE_MEASURING_MODE_NATURAL, DWRITE_GRID_FIT_MODE_DISABLED, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE,
                0, 0, analysis.ReleaseAndGetAddressOf())) &&
                SUCCEEDED(analysis->GetAlphaTextureBounds(texture, &ink));
        };
        if (!measure()) return false;
        const int iw = ink.right - ink.left, ih = ink.bottom - ink.top;
        if (iw <= 0 || ih <= 0) {
            if (code != 32 && code != 0x3000 && code != 0xa0) return false;
            entry.result = {static_cast<unsigned char>(w), nullptr};
            return true;
        }
        // Negative bearings and wide overhangs must not cut off strokes.
        if (!fixed) w = std::max(w, std::min(h * 2, (iw + scale - 1) / scale));
        const int pitch = w * scale, rows = h * scale;
        if (iw > pitch || ih > rows) {
            const float fit = std::min(float(pitch) / iw, float(rows) / ih);
            transform.m11 *= fit;
            transform.m22 *= fit;
            if (!measure()) return false;
        }
        const int left = fixed ? ink.left - (pitch - int(ink.right - ink.left)) / 2 :
            std::clamp(0, std::min(int(ink.left), int(ink.right) - pitch), int(ink.left));
        const int top = std::clamp(-baseline, std::min(int(ink.top), int(ink.bottom) - rows), int(ink.top));
        const RECT box{left, top, left + pitch, top + rows};
        scratch.resize(pitch * rows);
        if (FAILED(analysis->CreateAlphaTexture(texture, &box, scratch.data(), pitch * rows))) return false;
        // Integrate coverage only on a cache miss. GPU uploads and CPU
        // replay use one byte per output pixel, not sixteen samples.
        entry.pixels.resize(w * h);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const auto* block = scratch.data() + scale * (y * pitch + x);
                unsigned sum = 0;
                for (int row = 0; row < scale; ++row) {
                    const auto* p = block + row * pitch;
                    sum += p[0] + p[1] + p[2] + p[3];
                }
                entry.pixels[y * w + x] = static_cast<unsigned char>((sum + 8) / 16);
            }
        }
        entry.result = {static_cast<unsigned char>(w), entry.pixels.data()};
        return true;
    }
};

thread_local std::unique_ptr<Font> font;
}

void Close() { font.reset(); }

bool Open(const wchar_t* family, const wchar_t* file, unsigned faceIndex, unsigned weight, bool legacyWidths)
{
    Close();
    auto fresh = std::unique_ptr<Font>(new (std::nothrow) Font);
    if (!fresh || FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory2),
            reinterpret_cast<IUnknown**>(fresh->factory.GetAddressOf())))) return false;
    fresh->legacyWidths = legacyWidths;
    if (file && *file) fresh->LoadFile(file, faceIndex);
    if (family && *family) fresh->LoadFamily(family, weight >= 1 && weight <= 999 ? weight : 400);
    if (!fresh->file && !fresh->system) return false;
    font = std::move(fresh);
    return true;
}

void Configure()
{
    constexpr auto path = L".\\YR-Font.ini";
    Close();
    if (!GetPrivateProfileIntW(L"Font", L"Enabled", 0, path)) return;
    wchar_t family[128], file[MAX_PATH];
    GetPrivateProfileStringW(L"Font", L"Family", L"Microsoft YaHei UI", family, 128, path);
    GetPrivateProfileStringW(L"Font", L"File", L"", file, MAX_PATH, path);
    if (!Open(family, file, GetPrivateProfileIntW(L"Font", L"FaceIndex", 0, path),
            GetPrivateProfileIntW(L"Font", L"Weight", 400, path),
            GetPrivateProfileIntW(L"Font", L"LegacyWidths", 0, path) != 0))
        OutputDebugStringW(L"YR-Font.ini: no usable DirectWrite face, retaining GAME.FNT.\n");
}

const Glyph* Lookup(wchar_t ch, int legacyWidth, int height)
{
    auto* f = font.get();
    if (!f || ch < 32 || (ch >= 0xd800 && ch <= 0xdfff) || legacyWidth < 0 ||
        legacyWidth > 128 || height < 4 || height > 64) return nullptr;
    auto& slot = f->index[ch];
    if (slot) {
        const auto& hit = f->cache[slot - 1];
        if (hit.height == height && hit.width == legacyWidth) return hit.result.width ? &hit.result : nullptr;
    } else {
        const unsigned id = f->next++ % std::size(f->cache);
        f->index[f->cache[id].ch] = 0;
        slot = static_cast<unsigned short>(id + 1);
    }
    auto& e = f->cache[slot - 1];
    e.ch = ch;
    e.width = legacyWidth;
    e.height = height;
    e.result = {};
    try {
        if (f->Raster(e, f->file.Get()) || f->Raster(e, f->system.Get())) return &e.result;
    } catch (const std::bad_alloc&) {}
    return nullptr;
}
} // namespace YR::Text
