// SPDX-License-Identifier: GPL-3.0-or-later
// Linked with the game ZBuffer and publication queue. A pointer borrowed
// before the far clear remains writable even after several publications.
int CheckDepthRing(Device& owner, D3D_DRIVER_TYPE driver)
{
    constexpr int w = 632, h = 568;
    const Rect full(0, 0, w, h);
    SceneFormat::Set565();
    std::unique_ptr<DSurface> src(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> dst(DSurface::Create_Memory_Surface(w, h));
    if (!src || !dst) return Fail("depth ring", "surfaces");
    unsigned failed = 0;
    for (auto [start, dx] : {std::pair{-15, -13}, {6, -13}, {0, 13}, {-2, 4}, {0, 4}, {0, -4}}) {
        ZBuffer ring(full);
        ring.Pan(start, 0, 0xffff);
        const auto at = [&](int x, int y) {
            return reinterpret_cast<unsigned short*>(ring.Get_Buffer_Offset({x, y}));
        };
        const int x = dx > 0 ? w - dx : 0;
        const int old = (x + dx + w) % w;
        auto* first = at(old, dx > 0 ? 1 : h - 1);
        auto* last = at(old, dx > 0 ? 0 : h - 2);
        auto* survivor = at(w / 2, h / 2);
        DepthRingWrites writes;
        if (!ring.Fill(0xffff)) return Fail("depth ring", "far baseline");
        const bool watched = writes.Read(ring);
        if (watched && !writes.Empty()) return Fail("depth ring", "unexpected dirty pages after clear");
        *first = 18;
        *last = 19;
        *survivor = 99;
        SurfaceWork work;
        surfaceWork = &work;
        ring.Pan(dx, 0, 0xffff);
        surfaceWork = nullptr;
        ring.Copy_To(dst.get(), full);
        if (at(x, 0) != first || at(x, h - 1) != last || *first != 0xffff || *last != 0xffff ||
            *at(w / 2 - dx, h / 2) != 99 || dst->Get_Pixel({x, 0}) != 0xffff ||
            dst->Get_Pixel({x, h - 1}) != 0xffff || dst->Get_Pixel({w / 2 - dx, h / 2}) != 99 ||
            (watched && (!work.fill.pixels || work.fill.pixels >= unsigned(h * std::abs(dx))))) {
            std::fprintf(stderr, "depth pan start=%d dx=%d raw=%u,%u fill=%zu\n",
                start, dx, *first, *last, work.fill.pixels);
            ++failed;
        }
        ring.Pan(0, 3, 0xffff);
        ring.Pan(w + 1, 0, 0xffff);
        if (*survivor != 0xffff || ring.Get_Scroll() != ZBUFFER_MAX)
            return Fail("depth pan", "large pan did not reset");
    }
    if (failed) return Fail("depth pan", "raw aliases or exposed columns");

    ZBuffer z(full);
    ABuffer alpha(full);
    DepthBuffer = &z;
    AlphaBuffer = &alpha;
    CompositeSurface = src.get();
    VisibleSurface = dst.get();
    struct Cleanup {
        ~Cleanup()
        {
            Clear_Batch();
            batch.frameActive = false;
            Forget_Sprite_Surface(VisibleSurface);
            VisibleSurface = CompositeSurface = nullptr;
            DepthBuffer = nullptr;
            AlphaBuffer = nullptr;
        }
    } cleanup;
    if (!src->Fill_Rect(full, 0x3456) || !alpha.Fill(127)) return Fail("depth ring", "base fill");
    DepthRingWrites writes;
    const bool watched = writes.Read(z);
    std::puts(watched ? "Depth ring uses write watch." : "Depth ring uses ordinary storage or dense fallback.");
    Scene scene(w, h, 0);
    scene.command.mode = SceneRasterMode::Spark;
    std::fill(scene.color.begin(), scene.color.end(), 0x3456);
    std::fill(scene.depth.begin(), scene.depth.end(), 0xffff);
    std::fill(scene.alpha.begin(), scene.alpha.end(), 127);
    Dx11SpriteRaster raster;
    unsigned revision = 0;
    const auto submit = [&](Device& gpu, const char* stage, std::initializer_list<unsigned> expected) {
        SpriteLockScope lock(dst.get());
        const auto* base = dst->Lock();
        published.changes.revision = ++revision;
        const SpriteRasterInput input{w, h, {}, {}, published.commands, published.rows, published.bytes,
            published.tables, {}, {base, std::size_t(dst->Stride()), published.depth, published.alpha,
                published.changes, nullptr, published.depthContent, published.World_Rect()}};
        const int result = CheckRender(raster, gpu, scene, input, expected, stage);
        dst->Unlock();
        published.changes = {0, revision};
        return result;
    };
    const auto capture = [&](int dx = 0, int dy = 0) {
        Clear_Batch();
        batch.frameActive = true;
        Set_Scene_Pan(-dx, -dy);
        if (!Try_Queue_Spark(*src, scene.command.x, scene.command.y, SpriteZ, 255, 0, 0))
            return Fail("depth ring", "queue spark");
        SpriteCopyScope copy(dst.get(), full, src.get(), full);
        if (!copy.Copy_Visible_Base()) return Fail("depth ring", "visible copy");
        copy.Commit();
        if (published.commands.size() != 1 || (!published.depth.empty() &&
            ((watched && !published.depthBands) || published.depth != scene.depth))) return Fail("depth ring", "snapshot");
        return 0;
    };
    z.Pan(-2, 0, 0xffff);
    auto* alias = reinterpret_cast<unsigned short*>(z.Get_Buffer_Offset({scene.command.x, scene.command.y}));
    const int index = scene.command.y * w + scene.command.x;
    if (capture() || !published.depth.empty() || submit(owner, "watched far", {})) return 1;
    scene.depth[index] = *alias = 99;
    if (capture() || submit(owner, "watched occluder", {2}) ||
        capture() || submit(owner, "resident occluder", {})) return 1;
    z.Pan(4, 0, 0xffff);
    scene.depth[index] = 0xffff;
    scene.depth[index - 4] = 99;
    if (capture(4) || submit(owner, "crossed ring", {10})) return 1;
    scene.depth[index - 4] = *alias = 18;
    if (capture()) return 1; // Miss this presentation, then edit through the same old pointer.
    scene.depth[index - 4] = *alias = 19;
    if (capture() || submit(owner, "missed sparse Z", {2})) return 1;
    Device replacement;
    if (FAILED(replacement.Create(driver))) return Fail("depth ring", "replacement device");
    Release_Sprite_Device();
    *alias = 0xffff; // Recovery must use the immutable snapshot, not this edit.
    if (submit(replacement, "recover sparse Z", {published.depthContent.Area() * 2})) return 1;
    scene.depth[index - 4] = 0xffff;
    if (capture() || !published.depth.empty() || submit(replacement, "return to far", {})) return 1;

    // One physical page contains both logical ends. Old aliases remain
    // writable after the clear that arms write watch.
    auto* rawAlpha = static_cast<unsigned short*>(alpha.Get_Surface()->Lock());
    alpha.Get_Surface()->Unlock();
    alpha.Pan(2, 0, 127);
    if (!alpha.Fill(127)) return Fail("alpha ring", "neutral fill");
    RingWritePages pages;
    const bool alphaWatched = AlphaSurface::Read(alpha, pages);
    if (alphaWatched && !pages.Empty()) return Fail("alpha ring", "baseline pages");
    rawAlpha[1] = scene.alpha.back() = 13;
    rawAlpha[2] = scene.alpha.front() = 17;
    const auto checkAlpha = [&](int dy = 0) {
        return capture(0, dy) || published.alpha != scene.alpha;
    };
    if (checkAlpha() || (alphaWatched && !published.alphaBands) ||
        submit(replacement, "alpha spans seam", {2, 2}) || checkAlpha() ||
        submit(replacement, "unchanged watched alpha", {})) return 1;
    if (!alpha.Fill(127)) return Fail("alpha ring", "clear old bands");
    scene.alpha.front() = scene.alpha.back() = 127;
    constexpr int mid = h / 2 * w + w / 2;
    rawAlpha[mid + 2] = scene.alpha[mid] = 5;
    if (checkAlpha()) return Fail("alpha ring", "new location");
    rawAlpha[mid + 2] = scene.alpha[mid] = 8;
    if (checkAlpha() || submit(replacement, "missed sparse alpha", {2, 2, 2})) return 1;
    alpha.Pan(0, 3, 127);
    scene.alpha[mid] = 127;
    scene.alpha[mid - 3 * w] = 8;
    if (checkAlpha(3) || submit(replacement, "sparse alpha pan", {8})) return 1;
    // More than 16 pages forces a dense copy. The next sparse snapshot
    // must first erase every departed value, including outside its bands.
    if (!alpha.Fill(51)) return Fail("alpha ring", "dense fill");
    std::fill(scene.alpha.begin(), scene.alpha.end(), 51);
    if (checkAlpha() || published.alphaBands) return Fail("alpha ring", "dense fallback");
    if (!alpha.Fill(127)) return Fail("alpha ring", "re-arm");
    std::fill(scene.alpha.begin(), scene.alpha.end(), 127);
    rawAlpha[w * h - 1] = scene.alpha[w * h - 3 - 3 * w] = 9;
    if (checkAlpha() || (alphaWatched && !published.alphaBands)) return Fail("alpha ring", "dense to sparse");
    rawAlpha[w * h - 1] = 127;
    if (capture() || !published.alpha.empty() || published.alphaBands) return Fail("alpha ring", "last edit gone");
    {
        // A page may extend beyond the bottom of a cropped mapping. An
        // adjacent column must not participate in partial-width comparisons.
        PublishedScene cropped;
        cropped.width = w;
        cropped.height = h;
        cropped.alphaPatches.SetSize(w, h);
        cropped.mapped = {0, 0, w, h - 2};
        const auto first = alpha.Get_Buffer_Offset({0, 1});
        auto* outside = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({0, h - 1}));
        *outside = 81;
        Publish_Alpha(cropped, first, {0, 1, w, h - 2});
        if (!cropped.alpha.empty()) return Fail("alpha ring", "read past mapped rows");
        auto* adjacent = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({w - 1, 1}));
        *adjacent = 3;
        cropped.mapped = {0, 0, w - 1, h - 2};
        Publish_Alpha(cropped, first, {0, 1, w - 1, h - 2});
        if (!cropped.alpha.empty()) return Fail("alpha ring", "read adjacent column");
        *reinterpret_cast<unsigned short*>(first) = 69;
        Publish_Alpha(cropped, first, {0, 1, w - 1, h - 2});
        if (cropped.alphaBands || cropped.alpha.empty() || cropped.alpha.front() != 69 ||
            cropped.alpha[w - 1] != 127 || cropped.changes.alpha.Area() != 1)
            return Fail("alpha ring", "partial row fallback");
        if (!alpha.Fill(127)) return Fail("alpha ring", "restore cropped test");
    }
    std::puts(alphaWatched ? "PASS alpha ring: write watch, seam, missed frame, pan, dense fallback and re-arm."
                           : "PASS alpha ring: ordinary allocation fallback.");

    // One written page straddles logical rows h-1 and 0. A small wipe at the
    // end must preserve the first sample. The larger wipe then removes it.
    auto* base = static_cast<unsigned short*>(z.Get_Surface()->Lock());
    z.Get_Surface()->Unlock();
    base[1] = scene.depth.back() = 11;
    base[2] = scene.depth.front() = 12;
    if (capture() || published.depth.empty()) return Fail("depth ring", "surface alias");
    z.Update({w - 1, h - 1, 1, 1});
    scene.depth.back() = 0xffff;
    if (capture() || published.depth.empty() || base[1] != 0xffff || base[2] != 12)
        return Fail("depth ring", "small wipe");
    z.Update({0, 0, 200, 100});
    if (capture() || !published.depth.empty() || base[2] != 0xffff)
        return Fail("depth ring", "large wipe");

    // A dense CPU plane cannot fit the watched list. Keep the old clear path.
    if (!z.Fill(23)) return Fail("depth ring", "dense fill");
    z.Pan(-13, -3, 0xffff);
    z.Copy_To(src.get(), full);
    if (src->Get_Pixel({12, h - 1}) != 0xffff || src->Get_Pixel({w - 1, 2}) != 0xffff ||
        src->Get_Pixel({13, 3}) != 23 || z.Get_Scroll() != ZBUFFER_MAX + 3)
        return Fail("depth ring", "dense diagonal pan");
    std::puts("PASS depth ring: six borrowed aliases, Copy_To, sparse pan, missed frame, recovery and dense fallback.");
    return 0;
}

// Compare the production publication paths on one allocation. A write of
// 127 to 17 distinct pages exhausts the watch budget without changing the
// logical image. A full clear restores the sparse path for the next sample.
int BenchmarkAlpha()
{
    using Clock = std::chrono::steady_clock;
    constexpr int w = 1920, h = 1080;
    const Rect full(0, 0, w, h);
    ABuffer ring(full);
    auto* prior = std::exchange(AlphaBuffer, &ring);
    struct Restore {
        ABuffer* value;
        ~Restore() { AlphaBuffer = value; }
    } restore{prior};
    auto first = ring.Get_Buffer_Offset({0, 0});
    auto* pixels = reinterpret_cast<unsigned short*>(first);
    constexpr unsigned repeat = 64;
    for (unsigned edits : {0u, 1u, 8u, 16u, 17u}) {
        PublishedScene scenes[2];
        double times[2][9]{};
        for (unsigned round = 0; round <= 9; ++round) {
            for (unsigned order = 0; order < 2; ++order) {
                const unsigned id = order ^ (round & 1);
                auto& scene = scenes[id];
                scene.width = w;
                scene.height = h;
                scene.mapped = full;
                scene.alphaPatches.SetSize(w, h);
                if (!ring.Fill(127)) return Fail("bench alpha", "neutral fill");
                RingWritePages pages;
                if (!AlphaSurface::Read(ring, pages)) return Fail("bench alpha", "write watch unavailable");
                if (!id) {
                    for (unsigned p = 0; p <= RingWritePages::Limit; ++p)
                        static_cast<volatile unsigned short*>(pixels)[p * RingWritePages::PageBytes / 2] = 127;
                    if (AlphaSurface::Read(ring, pages)) return Fail("bench alpha", "expected dense path");
                }
                const auto stamp = [&](unsigned tick) {
                    for (unsigned i = 0; i < edits; ++i) pixels[(100 + i * 53) * w + 600] = 8 + (tick & 1);
                };
                stamp(0);
                Publish_Alpha(scene, first, full);
                const auto start = Clock::now();
                for (unsigned tick = 1; tick <= repeat; ++tick) {
                    scene.changes.alpha = {};
                    stamp(tick);
                    Publish_Alpha(scene, first, full);
                }
                const auto duration = Clock::now() - start;
                if (round) times[id][round - 1] = std::chrono::duration<double, std::micro>(duration).count() / repeat;
                if (bool(scene.alphaBands) != (id && edits && edits <= RingWritePages::Limit))
                    return Fail("bench alpha", "unexpected bands");
            }
            if (scenes[0].alpha != scenes[1].alpha || scenes[0].changes.alpha.Area() != scenes[1].changes.alpha.Area())
                return Fail("bench alpha", "snapshot or damage mismatch");
        }
        for (auto& sample : times) std::sort(sample, sample + 9);
        std::printf("Alpha edits=%u full=%.3f watch=%.3f us\n", edits, times[0][4], times[1][4]);
    }
    return 0;
}
