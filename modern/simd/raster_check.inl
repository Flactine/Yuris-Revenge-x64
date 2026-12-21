// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside the test's anonymous namespace. These reference loops
// mirror the legacy integer rules, including the non-normalized 255/256 sum.
void ReferenceBlend(unsigned short* dst, std::size_t n, unsigned short color, unsigned weight) noexcept
{
    for (std::size_t i = 0; i < n; ++i) {
        const auto channel = [&](unsigned m) {
            return (((color & m) * weight + (dst[i] & m) * (255 - weight)) >> 8) & m;
        };
        dst[i] = static_cast<unsigned short>(channel(0xf800) | channel(0x7e0) | channel(31));
    }
}

void ReferenceReplace(unsigned short* dst, const unsigned char* src, std::size_t n) noexcept
{
    for (std::size_t i = 0; i < n; ++i) if (src[i] != 254) dst[i] = src[i];
}

void ReferenceDarken(unsigned short* dst, const unsigned char* src, std::size_t n) noexcept
{
    for (std::size_t i = 0; i < n; ++i) {
        if (src[i] <= 127) dst[i] = static_cast<unsigned short>(std::max(dst[i] + src[i] - 127, 0));
    }
}

void ReferenceTint(const unsigned char* rgb, unsigned short* dst, const bool* mask, TintFactors f) noexcept
{
    dst[0] = 0;
    for (int i = 1; i < 256; ++i) {
        const auto channel = [&](int c, int weight) {
            return std::clamp((rgb[3 * i + c] * (mask[i] ? weight : f.intensity)) >> 12, 0, 255);
        };
        dst[i] = static_cast<unsigned short>((channel(0, f.red) >> 3 << 11) |
            (channel(1, f.green) >> 2 << 5) | (channel(2, f.blue) >> 3));
    }
}

template<class Pixel>
void ReferenceKey(void* dest, const void* src, std::size_t n, unsigned short key) noexcept
{
    for (std::size_t i = 0; i < n; ++i) {
        Pixel c;
        std::memcpy(&c, static_cast<const unsigned char*>(src) + sizeof(c)*i, sizeof(c));
        if (c != key) std::memcpy(static_cast<unsigned char*>(dest) + sizeof(c)*i, &c, sizeof(c));
    }
}

void ReferenceGlyph(unsigned short* dst, const unsigned char* mask, std::size_t n, unsigned short ink) noexcept
{
    for (std::size_t i = 0; i < n; ++i) dst[i] = YR::Text::Blend565(dst[i], ink, mask[i]);
}

constexpr RasterKernels reference{ReferenceTint, ReferenceBlend, ReferenceReplace, ReferenceDarken,
    ReferenceKey<unsigned char>, ReferenceKey<unsigned short>, ReferenceGlyph};

template<class Pixel>
void CheckKeyCopy(unsigned char* end, unsigned char* sourceEnd)
{
    constexpr int size = sizeof(Pixel);
    unsigned char expected[1024];
    const auto fn = size == 1 ? reference.copy8 : reference.copy16;
    for (const auto key : {0, size == 1 ? 0xfe : 0xf81f}) {
        for (int n = 0; n <= 383; ++n) {
            const int bytes = n * size;
            auto* a = end - bytes - (n & 1);
            auto* b = sourceEnd - bytes - ((n >> 1) & 1);
            std::memset(a - 1, 0x77, bytes + 1 + (n & 1));
            std::memset(expected, 0x77, bytes);
            for (int i = 0; i < n; ++i) {
                const Pixel color = static_cast<Pixel>((i % 3) ? (i * 631 + n) : key);
                std::memcpy(b + i * size, &color, size);
            }
            const bool copied = TryKeyCopy<size>(a, b, n, static_cast<unsigned short>(key));
            CHECK(copied == (bytes >= 64));
            if (copied) fn(expected, b, n, static_cast<unsigned short>(key));
            CHECK(a[-1] == 0x77 && (!(n & 1) || a[bytes] == 0x77));
            CHECK(!std::memcmp(a, expected, bytes));
        }
    }
    CHECK(!TryKeyCopy<size>(end - 512, end - 513, 128));
    CHECK(!TryKeyCopy<size>(end - 513, end - 512, 128));
}

void CheckGlyph(unsigned short* end, unsigned char* sourceEnd)
{
    unsigned short expected[513];
    for (int n = 1; n <= 513; ++n) {
        auto* dst = end - n;
        auto* mask = sourceEnd - n;
        dst[-1] = 0x5311;
        for (int i = 0; i < n; ++i) {
            dst[i] = expected[i] = static_cast<unsigned short>(i*1537 + n);
            mask[i] = static_cast<unsigned char>(n - i - 1);
        }
        const auto ink = static_cast<unsigned short>(n * 1559);
        ReferenceGlyph(expected, mask, n, ink);
        YR::Text::BlendGlyphRow(dst, mask, n, ink);
        CHECK(dst[-1] == 0x5311 && std::equal(dst, end, expected));
    }
    // Exhaust every channel value, foreground/background pair and coverage.
    const auto color = [](int v) { return static_cast<unsigned short>(((v & 31) << 11) | (v << 5) | (31 - (v & 31))); };
    auto* mask = sourceEnd - 256;
    for (int i = 0; i < 256; ++i) mask[i] = static_cast<unsigned char>(i);
    for (int bg = 0; bg < 64; ++bg) {
        for (int fg = 0; fg < 64; ++fg) {
            std::fill_n(end - 256, 256, color(bg));
            std::fill_n(expected, 256, color(bg));
            ReferenceGlyph(expected, mask, 256, color(fg));
            raster.glyph(end - 256, mask, 256, color(fg));
            CHECK(std::equal(end - 256, end, expected));
        }
    }
}

void CheckRaster(unsigned short* end, unsigned char* sourceEnd)
{
    unsigned short expected[768];
    CheckKeyCopy<unsigned char>(reinterpret_cast<unsigned char*>(end), sourceEnd);
    CheckKeyCopy<unsigned short>(reinterpret_cast<unsigned char*>(end), sourceEnd);
    CheckGlyph(end, sourceEnd);
    auto* rgb = sourceEnd - 768;
    bool mask[256];
    for (unsigned i = 0; i < 768; ++i) rgb[i] = static_cast<unsigned char>(i * 71 + 23);
    for (const TintFactors f : {TintFactors{32767, -32768, 4096, 97}, TintFactors{1, 3131, 5700, -1},
            TintFactors{6251, 4095, 9957, 8192}}) {
        for (int k = 0; k < 3; ++k) {
            for (unsigned i = 0; i < 256; ++i) mask[i] = k == 1 || (k == 2 && i % 5 != 2);
            ReferenceTint(rgb, expected, mask, f);
            end[-257] = 0x1234;
            raster.tint(rgb, end - 256, mask, f);
            CHECK(end[-257] == 0x1234 && std::equal(end - 256, end, expected));
        }
    }
    for (int n = 0; n <= 513; ++n) {
        auto* dst = end - n;
        const auto* src = sourceEnd - n;
        dst[-1] = 0x8123;
        for (int i = 0; i < n; ++i)
            dst[i] = expected[i] = static_cast<unsigned short>(i * 523 + n);
        ReferenceReplace(expected, src, n);
        raster.replace(dst, src, n);
        CHECK(dst[-1] == 0x8123 && std::equal(dst, end, expected));
        // Check high alpha values independently from shroud replacement.
        for (int i = 0; i < n; ++i)
            dst[i] = expected[i] = static_cast<unsigned short>(i % 2 ? 65535 - i : (n + i) % 128);
        ReferenceDarken(expected, src, n);
        raster.darken(dst, src, n);
        CHECK(dst[-1] == 0x8123 && std::equal(dst, end, expected));
        const auto weight = n & 255;
        ReferenceBlend(expected, n, 0x725a, weight);
        raster.blend(dst, n, 0x725a, weight);
        CHECK(dst[-1] == 0x8123 && std::equal(dst, end, expected));
    }
    // Every RGB565 destination and opacity, including zero and full weight.
    std::vector<unsigned short> colors(65536);
    auto* dst = end - colors.size();
    for (unsigned w = 0; w < 256; ++w) {
        for (unsigned i = 0; i < colors.size(); ++i) dst[i] = colors[i] = static_cast<unsigned short>(i);
        const auto tint = static_cast<unsigned short>(w * 971);
        ReferenceBlend(colors.data(), colors.size(), tint, w);
        raster.blend(dst, colors.size(), tint, w);
        CHECK(std::equal(dst, end, colors.begin()));
    }
}

template<class Fn>
double RowTime(Fn run)
{
    double times[9]{};
    for (int i = 0; i <= 9; ++i) {
        const auto start = std::chrono::steady_clock::now();
        for (int j = 0; j < 8192; ++j) run();
        const auto elapsed = std::chrono::steady_clock::now() - start;
        if (i) times[i - 1] = std::chrono::duration<double, std::nano>(elapsed).count() / 8192;
    }
    std::sort(times, times + 9);
    return times[4];
}

void BenchmarkRaster(const char* name, const RasterKernels& ops)
{
    unsigned short dst[2048]{};
    unsigned char rgb[768];
    bool flags[256];
    for (unsigned i = 0; i < 768; ++i) rgb[i] = static_cast<unsigned char>(i * 71);
    for (unsigned i = 0; i < 256; ++i) flags[i] = i % 5 != 0;
    const auto tint = RowTime([&] { ops.tint(rgb, dst, flags, {4096, 8192, 3584, 3072}); });
    const auto blend = RowTime([&] { ops.blend(dst, 192, 0x439a, 153); });
    const auto panel = RowTime([&] { ops.blend(dst, 1920, 0x439a, 153); });
    const auto replace = RowTime([&] { ops.replace(dst, rgb, 60); });
    const auto darken = RowTime([&] { ops.darken(dst, rgb, 60); });
    std::printf("%s ns tint=%.2f blend192=%.2f blend1920=%.2f shroud60=%.2f fog60=%.2f\n",
        name, tint, blend, panel, replace, darken);
    unsigned short image[192];
    for (unsigned i = 0; i < 192; ++i) image[i] = (i % 3) ? static_cast<unsigned short>(i * 971) : 0;
    const auto c8 = RowTime([&] { ops.copy8(dst, image, 192, 0); });
    const auto c16 = RowTime([&] { ops.copy16(dst, image, 192, 0); });
    const auto glyph = RowTime([&] { ops.glyph(dst, rgb, 16, 0x1234); });
    const auto run = RowTime([&] { ops.glyph(dst, rgb, 64, 0x1234); });
    std::printf("%s ui copy8=%.2f copy16=%.2f glyph16=%.2f glyph64=%.2f\n", name, c8, c16, glyph, run);
}
