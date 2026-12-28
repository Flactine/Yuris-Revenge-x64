// SPDX-License-Identifier: GPL-3.0-or-later
int CheckChrono(Device& owner)
{
    constexpr int w = 149, h = 93, left = 13, top = 9, duration = 30;
    constexpr double pi = 3.14159265358979323846;
    std::array<float, 10240> sine{};
    for (unsigned i = 0; i < sine.size(); ++i) sine[i] = float(std::sin(i * (pi / 4096.0)));
    constexpr std::array emptyRow{SpriteRasterRow{}};
    Dx11SpriteRaster frozenRaster, raster;
    Scene source(w, h + 7, 0);
    for (unsigned i = 0; i < source.depth.size(); ++i) {
        source.color[i / w * source.stride + i % w] =
            i / w < h ? static_cast<unsigned short>(i * 19937u) : 0xf81f;
    }
    // Generate the frozen SRV in a separate raster. A source-only UI rectangle
    // distinguishes sampling the finished scene from sampling its base plane.
    source.command = {33, 20, 19, 7, 0, 0, 0, 0, 0x0ca7, SceneRasterMode::Solid, 0};
    auto initial = source.Native({1});
    initial.rows = emptyRow;
    allocationCount = uploadCount = 0;
    auto* frozen = frozenRaster.Render(*owner.device.Get(), *owner.context.Get(), initial);
    if (!frozen) return Fail("chrono", "render frozen scene");
    auto snapshot = source;
    for (int y = 20; y < 27; ++y)
        std::fill_n(snapshot.color.data() + y * snapshot.stride + 33, 19, 0x0ca7);
    if (CheckPixels(owner, *frozen, snapshot, "frozen source")) return 1;

    Scene base(left + w + 5, top + h + 11, 0x2471);
    base.command.mode = SceneRasterMode::Chrono;
    auto expected = base;
    std::vector<SpriteRasterCommand> commands;
    const auto input = [&](bool withSource) {
        auto frame = base.Native({1});
        frame.commands = commands;
        frame.rows = emptyRow;
        frame.bytes = {};
        frame.tables = {};
        if (withSource) frame.chrono = {frozen, sine, source.width, source.height};
        return frame;
    };
    const auto white = [](unsigned pixel, unsigned alpha) {
        unsigned r = (pixel >> 11) & 31, g = (pixel >> 5) & 63, b = pixel & 31;
        r += ((31 - r) * alpha) >> 8;
        g += ((63 - g) * alpha) >> 8;
        b += ((31 - b) * alpha) >> 8;
        return static_cast<unsigned short>((r << 11) | (g << 5) | b);
    };
    const auto fade = [&](unsigned alpha) {
        commands.push_back({left, top, w, h, 0, 0, 0, 0, alpha, SceneRasterMode::WhiteBlend, 0});
        for (int y = top; y < top + h; ++y) {
            for (int x = left; x < left + w; ++x) {
                auto& pixel = expected.color[y * base.stride + x];
                pixel = white(pixel, alpha);
            }
        }
    };
    const auto overlay = [&](int y, unsigned short color) {
        commands.push_back({123, y, 17, 4, 0, 0, 0, 0, color, SceneRasterMode::Solid, 0});
        for (int row = y; row < y + 4; ++row)
            std::fill_n(expected.color.data() + row * base.stride + 123, 17, color);
    };
    const auto rotate = [&](int remaining, bool forward, bool chop) {
        const unsigned saved = _mm_getcsr();
        _mm_setcsr((saved & ~_MM_ROUND_MASK) | (chop ? _MM_ROUND_TOWARD_ZERO : _MM_ROUND_NEAREST));
        const int step = forward ? remaining : duration - remaining;
        const unsigned alpha = step * 255 / duration;
        volatile float velocity = 0, factor = 0;
        for (int i = 0; i < step; ++i) {
            velocity = float(velocity + 0.002);
            factor = factor + velocity;
        }
        // ion.cpp FUN_0053C0A0 and fastmath.cpp use individual float operations.
        // Keep all rounding boundaries, including the order of the angle products.
        const float angleFactor = factor;
        const float cx = float(w / 2), cy = float(h / 2);
        volatile float radiusSquared = cx * cx + cy * cy;
        for (int row = 0; row < h; ++row) {
            const float y = row - cy;
            for (int col = 0; col < w; ++col) {
                const float x = col - cx;
                volatile float fraction = (x * x + y * y) / radiusSquared;
                volatile float falloff = 1.0f - fraction;
                falloff = falloff * 5.0f;
                volatile float angle = angleFactor * falloff;
                angle = angle * falloff;
                volatile float scaled = angle * float(8192.0 / pi);
                const int phase = int(scaled);
                int si = (phase / 2) % 8192;
                int ci = si + 2048;
                if ((phase & 1) && si < 8191) ++si;
                if ((phase & 1) && ci < 10239) ++ci;
                volatile float cosX = sine[ci] * x, cosY = sine[ci] * y;
                volatile float sinX = sine[si] * x, sinY = sine[si] * y;
                volatile float u = cosX + sinY, v = cosY - sinX;
                u = u + cx;
                v = v + cy;
                // The x64 WWMath::Float_To_Long cast always truncates.
                const int sx = std::clamp(int(u), 0, w - 1), sy = std::clamp(int(v), 0, h - 1);
                expected.color[(top + row) * base.stride + left + col] =
                    white(snapshot.color[sy * snapshot.stride + sx], alpha);
            }
        }
        _mm_setcsr(saved);
        commands.push_back({left, top, w, h, 0, std::bit_cast<unsigned>(angleFactor), unsigned(chop),
            0, alpha, SceneRasterMode::Chrono, 0});
    };
    const auto rejected = [&](SpriteRasterInput bad) {
        allocationCount = uploadCount = 0;
        return !raster.Render(*owner.device.Get(), *owner.context.Get(), bad) && !allocationCount && !uploadCount;
    };
    fade(137);
    const auto full = base.PlaneBytes();
    if (CheckRender(raster, owner, expected, input(false), {full, full, full}, "white blend without source")) return 1;
    commands.back().tint = 256;
    if (!rejected(input(false))) return Fail("white blend", "accepted invalid alpha");

    commands.clear();
    expected = base;
    rotate(duration, false, false);
    if (!rejected(input(false))) return Fail("chrono", "accepted missing source");
    auto bad = input(true);
    bad.chrono.sine = bad.chrono.sine.first(10239);
    if (!rejected(bad)) return Fail("chrono", "accepted truncated sine table");
    bad = input(true);
    --bad.chrono.width;
    if (!rejected(bad)) return Fail("chrono", "accepted mismatched source pitch");
    bad = input(true);
    bad.chrono.height = h - 1;
    if (!rejected(bad)) return Fail("chrono", "accepted short source");
    commands.back().shadeOffset = 0x7fc00000u;
    if (!rejected(input(true))) return Fail("chrono", "accepted NaN angle");
    commands.back().shadeOffset = 0;
    commands.back().paletteOffset = 2;
    if (!rejected(input(true))) return Fail("chrono", "accepted invalid rounding mode");
    commands.back().paletteOffset = 0;
    if (CheckRender(raster, owner, expected, input(true), {}, "chrono identity retry and status bar")) return 1;

    // Keep the same command count and rectangle, but switch whether the last
    // command belongs in the regular bins. A chrono pass owns no bin entries.
    const auto effect = commands.back();
    const SpriteRasterCommand clear{left, top, w, h, 0, 0, 0, 0, 0, SceneRasterMode::WhiteBlend, 0};
    commands.assign(255, SpriteRasterCommand::Base_Update(0, 0, 0));
    commands.push_back(clear);
    if (CheckRender(raster, owner, base, input(false), {}, "bin source before chrono")) return 1;
    commands.back() = effect;
    if (CheckRender(raster, owner, expected, input(true), {}, "switch to dedicated chrono") ||
        CheckRender(raster, owner, expected, input(true), {}, "reuse dedicated chrono")) return 1;
    commands.back() = clear;
    if (CheckRender(raster, owner, base, input(false), {}, "restore ordinary bins after chrono")) return 1;

    commands.clear();
    rotate(duration, true, false);
    allocationCount = uploadCount = 0;
    ComPtr<ID3D11ShaderResourceView> target = raster.Render(*owner.device.Get(), *owner.context.Get(), input(true));
    if (!target || uploadCount || CheckPixels(owner, *target.Get(), expected, "chrono full alpha"))
        return Fail("chrono", "full-alpha transition");
    bad = input(true);
    bad.chrono.source = target.Get();
    if (!rejected(bad)) return Fail("chrono", "accepted feedback from the destination");

    for (bool chop : {false, true}) {
        for (bool forward : {false, true}) {
            commands.clear();
            expected = base;
            rotate(11, forward, chop);
            if (CheckRender(raster, owner, expected, input(true), {}, chop ? "chrono chop" : "chrono nearest")) return 1;
            overlay(39, 0xa831);
            rotate(5, forward, chop);
            overlay(47, 0x1485);
            fade(91);
            overlay(53, 0xc047);
            if (CheckRender(raster, owner, expected, input(true), {}, "chrono resample, UI and white blend")) return 1;
        }
    }
    return CheckPixels(owner, *frozen, snapshot, "chrono source remains frozen");
}
