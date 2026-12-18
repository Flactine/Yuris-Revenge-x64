// SPDX-License-Identifier: GPL-3.0-or-later
void SpawnVoxelShadowChecks()
{
    using YR::Display::Draw_Shadow_Mask;
    constexpr size_t pixels = VOXEL_BITMAP_WIDTH * VOXEL_BITMAP_HEIGHT;
    auto *previous = EightBitSurface;
    std::vector<unsigned char> result(pixels + 2, 0x77);
    std::span<unsigned char, pixels> output(result.data() + 1, pixels);
    unsigned offsets[] = {0, 0, ~0u, 0, 0, 0, ~0u, 0};
    VoxelFuncArgumentStruct state{};
    state.EndOffset = reinterpret_cast<unsigned char*>(offsets);
    state.StrideX = 1;
    state.StrideY = 4;
    state.XSize = 4;
    state.YSize = 2;
    state.TransformMatrix[0].I = -256;
    state.TransformMatrix[0].J = -256;
    state.TransformMatrix[1].I = 256;
    state.TransformMatrix[2].J = 256;

    auto run = [&](Surface* surface, int left, int top) {
        std::fill(output.begin(), output.end(), 0x77);
        auto args = state;
        Draw_Shadow_Mask(args, surface, left, top, output);
        return args.StartIndex == 8 && result.front() == 0x77 && result.back() == 0x77;
    };
    Check(run(nullptr, 0, 0) && output.back() == 1 && output[0] == 1 &&
        output[255] == 1 && output[256] == 1 && output[4] == 0x77,
        "spawner shadow unmasked final pixel, skipped columns and 16-bit wrap");
    for (int bytes : {1, 2}) {
        std::vector<unsigned char> data(pixels * bytes, 0);
        for (size_t i = 0; i < pixels; ++i)
            if ((i % 7) < 3) data[(i + 1) * bytes - 1] = 1;
        BSurface contour(256, 256, bytes, data.data());
        EightBitSurface = &contour;
        std::vector<unsigned char> expected(pixels, 0x77);
        // Compute absolute positions independently of incremental 16-bit stepping.
        state.TransformMatrix[0].I = -128;
        state.TransformMatrix[0].J = -128;
        state.TransformMatrix[1].I = -319;
        state.TransformMatrix[1].J = 257;
        state.TransformMatrix[2].I = 384;
        state.TransformMatrix[2].J = 511;
        bool exact = true;
        for (int origin : {-3, 0, 1}) {
            std::fill(expected.begin(), expected.end(), 0x77);
            for (int i = 0; i < 8; ++i) {
                if (offsets[i] == ~0u) continue;
                const int x = static_cast<unsigned short>(-128 - 319 * (i % 4) + 384 * (i / 4)) >> 8;
                const int y = static_cast<unsigned short>(-128 + 257 * (i % 4) + 511 * (i / 4)) >> 8;
                const auto sample = size_t(static_cast<unsigned short>(y + origin)) * 256 +
                    static_cast<unsigned short>(x + origin);
                for (unsigned n = 0; n < 2; ++n) {
                    const auto dst = y * 256 + x + n;
                    if (dst < pixels) expected[dst] = sample + n >= pixels ||
                        !data[(sample + n + 1) * bytes - 1];
                }
            }
            exact &= run(&contour, origin, origin) && !contour.Is_Locked() &&
                std::equal(expected.begin(), expected.end(), output.begin());
        }
        EightBitSurface = previous;
        Check(exact, bytes == 1 ? "spawner shadow 8-bit CPU contour matches linear pairs" :
            "spawner shadow 16-bit CPU contour respects high bytes");
    }
    struct CustomMask final : BSurface {
        CustomMask() : BSurface(2, 1, 1) {}
        mutable int reads = 0;
        int Get_Pixel(const Point2D& point) const override {
            ++reads;
            return point.X == 1;
        }
    } custom;
    EightBitSurface = &custom;
    state.TransformMatrix[0].I = state.TransformMatrix[0].J = 0;
    state.TransformMatrix[1].I = 256;
    state.TransformMatrix[1].J = state.TransformMatrix[2].I = 0;
    state.TransformMatrix[2].J = 256;
    Check(run(&custom, 0, 0) && custom.reads == 3 && output[0] == 1 &&
        output[1] == 0 && output[2] == 1, "spawner shadow custom surfaces keep bounded virtual reads");
    EightBitSurface = previous;
}
