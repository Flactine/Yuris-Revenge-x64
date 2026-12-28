// SPDX-License-Identifier: GPL-3.0-or-later
// Keep the CPU oracle independent of the bin builder. Reuse the same command
// addresses and count across geometry, order, failure and target changes.
int CheckResidentBins(Device& owner, Device& replacement)
{
    constexpr auto stage = "resident bins";
    char setting[2]{};
    const bool enabled = GetEnvironmentVariableA("YR_X64_GPU_BIN_CACHE", setting, sizeof setting) != 1 ||
        setting[0] != '0';
    DWORD_PTR process{}, system{};
    const bool prepare = GetEnvironmentVariableA("YR_X64_GPU_PREPARE", setting, sizeof setting) == 1 &&
        (setting[0] == '1' || setting[0] == '2') &&
        GetProcessAffinityMask(GetCurrentProcess(), &process, &system) && (process & (process - 1));
    Dx11SpriteRaster raster;
    Scene scene(89, 49, 0x4175);
    // Exercise the same failure/retry sequence with a large batch. Each
    // opaque 8x8 glyph consumes eight real row descriptors.
    constexpr std::array mask{0xffu};
    std::vector<SpriteRasterRow> rows(prepare ? 32769 : 1, {0, 1, SpriteRasterRow::FlatDepth});
    rows.front() = {}; // Solid commands use an empty row.
    std::vector<SpriteRasterCommand> commands;
    if (prepare) {
        for (int i = 0; i < 4096; ++i) {
            if (i == 2048) {
                // Split the ordered dispatch in the middle. The line has
                // no bin entries and is behind every depth in this scene.
                rows[0] = {0, 0, 0, 0, 1, 0, 1};
                commands.push_back({20, 28, 2, 2, 0, 0x3f800000u, 8, 65535, 0xff0000,
                    SceneRasterMode::DepthAntialiasLine, 0});
            }
            commands.push_back({i % 80, 21 + i / 80 % 20, 8, 8, 1u + 8u * unsigned(i), 0, 0, 0, 0x4000u + unsigned(i),
                SceneRasterMode::GlyphMask, 0});
        }
    }
    for (int i = 0; i < 256; ++i) {
        commands.push_back({i % 32, 12 + i / 32, 1, 1, 0, 0, 0, 0, 0x8000u + unsigned(i),
            SceneRasterMode::Solid, 0});
    }
    auto& a = commands[commands.size() - 2];
    auto& b = commands.back();
    a.x = b.x = a.y = b.y = 2;
    a.width = b.width = 3;
    static unsigned uploaded, prepared;
    Set_Index_Upload_Check([](unsigned bytes) noexcept { uploaded += bytes; });
    Set_Bin_Preparation_Check([](bool) noexcept { ++prepared; });
    struct Reset { ~Reset() { Set_Index_Upload_Check(nullptr); Set_Bin_Preparation_Check(nullptr); } } reset;
    unsigned frame = 0;
    Device* current = &owner;
    auto input = [&] {
        auto source = scene.Native({++frame});
        source.rows = rows;
        if (prepare) source.bytes = mask;
        source.commands = commands;
        return source;
    };
    Dx11SpriteRaster* activeRaster = &raster;
    auto check = [&](bool hit, const char* reason, RasterBins::Preparation* staged = nullptr) {
        auto expected = scene;
        expected.command.mode = SceneRasterMode::Solid;
        for (const auto& command : commands) {
            if (command.mode == SceneRasterMode::DepthAntialiasLine) continue;
            for (int y = command.y; y < command.y + command.height; ++y)
                std::fill_n(expected.color.data() + y * scene.stride + command.x, command.width,
                    static_cast<unsigned short>(command.tint));
        }
        uploaded = prepared = allocationCount = uploadCount = 0;
        auto source = input();
        source.stagedBins = staged;
        auto* output = activeRaster->Render(*current->device.Get(), *current->context.Get(), source);
        if (!output || (uploaded == 0) != (enabled && hit)) return Fail(stage, reason);
        if (prepared > 1 || ((!prepare || (enabled && hit)) && prepared)) return Fail(stage, "unexpected preparation");
        return CheckPixels(*current, *output, expected, reason);
    };
    if (check(false, "first upload")) return 1;
    if (prepare) {
        if (!prepared) return Fail(stage, "preparation was not exercised");
        // Cross a bin boundary, then fail validation after geometry capture.
        // The previous layout must remain resident and usable.
        commands[0].x = 32;
        rows.back().rleSize = 0;
        RasterFailure failure{};
        if (raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), input(), failure) ||
            failure != RasterFailure::InvalidInput) return Fail(stage, "invalid row accepted");
        commands[0].x = 0;
        rows.back().rleSize = 1;
        if (check(true, "validation failure discarded resident layout")) return 1;
    }
    ++b.x;
    b.tint = 0xabcd;
    if (check(true, "motion within one bin")) return 1;
    std::swap(a, b);
    if (check(true, "reordered overlapping commands")) return 1;
    b.x = 14;
    if (check(false, "right edge entered next bin") || check(true, "stable after horizontal move")) return 1;
    b.height = 8;
    if (check(false, "vertical coverage changed") || check(true, "stable after resize")) return 1;
    std::swap(a, b);
    if (check(false, "ordinal changed bins") || check(true, "stable after reorder")) return 1;

    // Force failure between CPU bin construction and the actual upload. A
    // retry may not claim the old GPU buffer already has this new layout.
    struct MissingAlpha final : NativeAlphaSource {
        ID3D11ShaderResourceView* Resolve(ID3D11Device&, ID3D11DeviceContext&, unsigned, unsigned) noexcept override
        { return nullptr; }
    } missing;
    b.x = 49;
    auto failed = input();
    failed.planes.alpha = {};
    failed.planes.alphaSource = &missing;
    RasterFailure reason{};
    if (raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), failed, reason) ||
        reason != RasterFailure::Alpha) return Fail(stage, "failure before upload not exercised");
    if (check(false, "retry after alpha failure") || check(true, "reuse after retry")) return 1;
    scene = Scene(90, 49, 0x3117);
    if (check(false, "target size changed") || check(true, "stable after target change")) return 1;
    // Three misses suspend tracking for eight eligible batches, including
    // the third miss itself. The first new snapshot still needs an upload.
    for (int i = 0; i < 3; ++i) {
        b.x = i % 2 ? 65 : 33;
        if (check(false, "continuous motion")) return 1;
    }
    for (int i = 0; i < 8; ++i) if (check(false, "backoff and reseed")) return 1;
    if (check(true, "reuse did not resume")) return 1;
    current = &replacement;
    if (check(false, "new device used stale buffers") || check(true, "new device layout")) return 1;
    if (prepare) {
        // Each case owns a fresh schedule and packet. Neither readiness nor
        // worker timing is asserted: Ready and serial fallback must agree
        // with the same independent per-command CPU pixel oracle above.
        const auto stagedCase = [&](unsigned mutation, const char* label) {
            Dx11SpriteRaster stagedRaster;
            activeRaster = &stagedRaster;
            const auto eligible = [&] {
                return stagedRaster.Can_Stage_Bins(unsigned(scene.width), unsigned(scene.height),
                    commands.size(), rows.size());
            };
            if (eligible()) return Fail(stage, "uninitialized raster allowed staging");
            if (check(false, "staging warmup")) return 1;
            scene = Scene(scene.width + 1, 49, 0x3117);
            if (!eligible()) return Fail(stage, "eligible miss did not allow staging");
            RasterBins::PreparationSlot packet;
            RasterBins::Preparation task;
            if (!task.Start(packet, unsigned(scene.width) + (mutation == 3), unsigned(scene.height), commands))
                return Fail(stage, "staged task did not start");
            if (mutation == 1) {
                // A HUD rewrite retains the allocation, dimensions and count
                // while changing the last ordinal's bin footprint.
                b.x = b.x == 33 ? 65 : 33;
                b.tint ^= 0x17;
            } else if (mutation == 2) {
                // Identical command counts cannot validate a stale ordered
                // footprint snapshot after the producer reorders commands.
                std::swap(commands.front(), b);
            }
            if (check(false, label, &task)) return 1;
            if (task.Active()) return Fail(stage, "staged task survived its submission");
            if (enabled && eligible()) return Fail(stage, "cache hit allowed staging");
            if (check(true, "cache reuse after staged submission")) return 1;
            // Return directly to the ordinary path with changed geometry.
            // The consumed packet must not leak into this later submission.
            b.x = b.x == 33 ? 65 : 33;
            if (check(false, "ordinary submission after staged task")) return 1;
            if (mutation == 2) std::swap(commands.front(), b);
            return 0;
        };
        if (stagedCase(0, "early scheduled bins") ||
            stagedCase(1, "staged HUD rewrite fallback") ||
            stagedCase(2, "staged ordinal footprint mismatch fallback") ||
            stagedCase(3, "staged target mismatch uses ordinary path")) return 1;
        activeRaster = &raster;
        std::puts("PASS staged bins: early scheduling, cache suppression, HUD rewrite, ordered footprints and ordinary fallback.");
    }
    if (prepare) std::puts("PASS detached bins: geometry, invalid row, cache hit, alpha failure, device and retry.");
    std::puts("PASS bin layout: motion, order, failed upload, viewport, device and adaptive recovery.");
    return 0;
}
