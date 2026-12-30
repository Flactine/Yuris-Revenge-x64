// SPDX-License-Identifier: GPL-3.0-or-later
// Included by the game-linked, uninstrumented pending replay fixture.
namespace {
using namespace YR::Display;
struct ReplayPlane {
    static constexpr int width = 96, height = 40;
    Rect view{0, 0, width, height};
    ZBuffer depth{view};
    ABuffer alpha{view};
    ReplayPlane()
    {
        Clear_Batch();
        DepthBuffer = &depth;
        AlphaBuffer = &alpha;
        depth.Fill(65535);
        alpha.Fill(127);
        batch.tables.resize(512);
        for (unsigned i = 0; i < 256; ++i) batch.tables[256 + i] = 0x4000 + i;
    }
    ~ReplayPlane()
    {
        Clear_Batch();
        DepthBuffer = nullptr;
        AlphaBuffer = nullptr;
    }
    PendingDraw Draw(Surface& target, SceneRasterMode mode, int w, int h)
    {
        const Point2D at{20, 8};
        return {{at.X, at.Y, w, h, 0, 0, 256, 20, 0, mode, 1}, ReplayTarget::Planes(&target,
            reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset(at)), width,
            reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset(at)), width)};
    }
};

struct ReplayCopy : DSurface {
    ReplayCopy() : DSurface(96, 40) {}
    bool reject{};
    void* Lock(Point2D at = {0, 0}) const override
    {
        return reject ? nullptr : DSurface::Lock(at);
    }
};

#define CHECK_TRANSPARENT(x) do { if (!(x)) { std::fprintf(stderr, "transparent replay line %d: %s\n", \
    __LINE__, #x); return false; } } while (false)

bool CheckTransparentReplay()
{
    DSurface target(96, 40);
    ReplayCopy copy;
    ReplayPlane plane;
    // A leading skip of two overshoots into the visible row. A pan has
    // cropped one more column while retaining the original Z sequence.
    constexpr unsigned char raw[] = {0, 0, 3, 0, 0, 4, 0, 0};
    constexpr unsigned char encoded[] = {0, 5, 3, 0, 2, 4, 0, 4};
    const Rect hole(19, 8, 3, 2), copyHole(10, 3, 2, 2), ink(8, 4, 2, 1);
    for (auto mode : {SceneRasterMode::IndexedSprite, SceneRasterMode::LitSprite,
            SceneRasterMode::Blend50, SceneRasterMode::ShadowSprite}) {
        for (bool packed : {false, true}) {
            if ((packed && mode == SceneRasterMode::LitSprite) ||
                (!packed && mode == SceneRasterMode::IndexedSprite)) continue;
            target.Fill(0x1234);
            copy.Fill(0x1234);
            plane.depth.Fill(65535);
            batch.bytes.assign(4, 0);
            std::memcpy(batch.bytes.data(), packed ? raw : encoded, sizeof raw);
            const bool indexed = mode == SceneRasterMode::IndexedSprite;
            batch.rows.assign(2, SpriteRasterRow{0, 8, packed ? SpriteRasterRow::FlatDepth : 8u,
                20, packed ? 0 : 2, packed ? 0u : 1u, packed && !indexed ? 8u : 0u});
            auto draw = plane.Draw(target, mode, 8, 2);
            draw.mirror.surface = &copy;
            draw.mirror.x = 7;
            draw.mirror.y = 3;
            if (mode == SceneRasterMode::ShadowSprite) {
                draw.command.tint = 0x7bef;
                draw.command.depthWrite = 0;
            }
            // Record an independent whole-command result including both
            // color targets and Z, then repeat through the access path.
            auto sample = [&] {
                SpriteLockScope inspect(&target, &copy);
                std::array<unsigned short, 48> out{};
                for (int i = 0; i < 16; ++i) {
                    out[i] = target.Get_Pixel({20 + i % 8, 8 + i / 8});
                    out[i + 16] = copy.Get_Pixel({7 + i % 8, 3 + i / 8});
                    out[i + 32] = draw.target.depth[(i / 8) * plane.width + i % 8];
                }
                return out;
            };
            const auto before = sample();
            CHECK_TRANSPARENT(Replay(draw));
            auto expected = sample();
            CHECK_TRANSPARENT(expected[0] == before[0] && expected[2] != before[2]);
            target.Fill(0x1234);
            copy.Fill(0x1234);
            plane.depth.Fill(65535);
            batch.Queue(PendingDraw(draw));
            copy.reject = true;
            CHECK_TRANSPARENT(Materialize(&target, &hole, "check.left"));
            CHECK_TRANSPARENT(Materialize(&copy, &copyHole, "check.copy"));
            CHECK_TRANSPARENT(!Materialize(&copy, &ink, "check.reject"));
            copy.reject = false;
            CHECK_TRANSPARENT(batch.pending.size() == 1 && !batch.pending.front().selection.selected && sample() == before);
            // A real CPU write in a gap must survive the later replay, but
            // must not become a write to the mirrored target or the Z ring.
            CHECK_TRANSPARENT(target.Put_Pixel({20, 8}, 0x3210) && batch.pending.size() == 1);
            expected[0] = 0x3210;
            CHECK_TRANSPARENT(Materialize(&copy, &ink, "check.retry") && batch.pending.empty());
            CHECK_TRANSPARENT(sample() == expected);
        }
    }
    // A 65-byte stream starts with a hole but has ink at the very end.
    // Crossing the work budget or requesting a wider rectangle must trigger
    // ordinary replay. The bounded 64-byte case can defer the same gap.
    batch.bytes.assign(17, 0x01010101u);
    auto* tokens = reinterpret_cast<unsigned char*>(batch.bytes.data());
    tokens[0] = 0;
    tokens[1] = 9;
    for (unsigned length : {64u, 65u}) {
        const int width = int(length) + 7;
        plane.depth.Fill(65535);
        target.Fill(0);
        batch.rows.assign(1, SpriteRasterRow{0, length, SpriteRasterRow::FlatDepth, 20});
        batch.Queue(plane.Draw(target, SceneRasterMode::LitSprite, width, 1));
        CHECK_TRANSPARENT(target.Get_Pixel({20, 8}) == 0 && batch.pending.size() == (length == 64u));
        const Rect wide(20, 8, 9, 1);
        CHECK_TRANSPARENT(Materialize(&target, &wide, "check.wide") && batch.pending.empty());
        CHECK_TRANSPARENT(target.Get_Pixel({20 + width - 1, 8}) == 0x4001);
    }
    std::puts("PASS transparent replay: raw, RLE skip and pan, blend, shadow, copy, CPU write, Z, lock retry and work limits.");
    return true;
}

// The same binary input also runs against a pre-optimization queue with
// --bench-transparent. Only the actual pixel access is inside the timer.
bool TransparentCost(bool checkCounts)
{
    DSurface target(96, 40);
    ReplayPlane plane;
    constexpr unsigned count = 2048, overlap = 24;
    for (bool raw : {true, false}) {
        batch.bytes.assign(8, 0);
        auto* bytes = reinterpret_cast<unsigned char*>(batch.bytes.data());
        if (raw) bytes[16] = 7;
        else { bytes[1] = 16; bytes[2] = 7; bytes[4] = 15; }
        batch.rows.assign(20, SpriteRasterRow{0, raw ? 32u : 5u, SpriteRasterRow::FlatDepth, 20});
        const auto mode = raw ? SceneRasterMode::IndexedSprite : SceneRasterMode::LitSprite;
        const auto draw = plane.Draw(target, mode, 32, 20);
        for (bool ink : {false, true}) {
            std::array<double, 101> us{};
            std::size_t replayed = 0;
            for (int i = -5; i < int(us.size()); ++i) {
                batch.pending.clear();
                target.Fill(0);
                plane.depth.Fill(65535);
                for (unsigned j = 0; j < count - overlap; ++j)
                    batch.Queue({{int(j % 16), int(j % 40), 1, 1, 0, 0, 0, 0, 9, SceneRasterMode::Solid}, {&target}});
                for (unsigned j = 0; j < overlap; ++j) batch.Queue(PendingDraw(draw));
                const auto start = CostClock::now();
                const auto color = target.Get_Pixel({ink ? 36 : 35, 14});
                const double elapsed = ElapsedUs(start);
                if (i >= 0) us[i] = elapsed;
                replayed = count - batch.pending.size();
                CHECK_TRANSPARENT(color == (ink ? 0x4007 : 0));
                CHECK_TRANSPARENT(!checkCounts || replayed == (ink ? overlap : 0));
            }
            std::sort(us.begin(), us.end());
            std::printf("C9 source=%s sample=%s n=%u replayed=%zu p50_us=%.3f p95_us=%.3f\n",
                raw ? "raw" : "rle", ink ? "ink" : "gap", count, replayed, us[50], us[95]);
        }
    }
    return true;
}
#undef CHECK_TRANSPARENT
}
