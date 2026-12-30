// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "blit.h"
#include "bsurface.h"
#include "dsurface.h"
#include "rlerle.h"

#include "game/gpu_sprite_test.h"

#include <d3d11sdklayers.h>

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

#include "replay_selection_check.inc"

constexpr int Width = 160;
constexpr int ShapeWidth = 20, ShapeHeight = 6;
constexpr int IncomingDepth = 12000;
constexpr unsigned short HalfMask = 0x7bef, QuarterMask = 0x39e7;
const Rect Shape(0, 0, ShapeWidth, ShapeHeight);
const Rect TopLeftClip(118, 8, 42, 12);
const Rect RightEdge(143, 7, ShapeWidth, ShapeHeight);
const Rect LeftClipped(-2, -1, ShapeWidth, ShapeHeight);

enum class Delivery { Gpu, PendingReplay, PublishedReplay, NeighborWrite, CroppedCopy, ContainedCopy, WarpFirst, ConsecutiveWarp, OffsetClip };

bool Require(bool ok, const char* message)
{
    if (!ok) std::fprintf(stderr, "%s\n", message);
    return ok;
}

bool Compare(std::span<const unsigned> expected, std::span<const unsigned> actual)
{
    if (expected.size() != actual.size()) return false;
    for (unsigned i = 0; i < expected.size(); ++i) {
        if (expected[i] == actual[i]) continue;
        std::fprintf(stderr, "(%u,%u) expected Z/RGB565 %08X, got %08X\n",
            i % Width, i / Width, expected[i], actual[i]);
        return false;
    }
    return true;
}

template<int Height = 24>
struct Fixture {
    using RleFramePixels = std::array<unsigned, Width * Height>;
    inline static const Rect Screen{0, 0, Width, Height};
    std::unique_ptr<DSurface> target{DSurface::Create_Memory_Surface(Width, Height)};
    std::unique_ptr<DSurface> visible{DSurface::Create_Memory_Surface(Width, Height)};
    ZBuffer depth{Screen};
    ABuffer alpha{Screen};
    alignas(unsigned short) std::array<std::array<unsigned char, 20>, ShapeHeight> encoded;
    std::array<signed char, ShapeWidth * ShapeHeight> zShape;
    BSurface source{ShapeWidth, ShapeHeight, 1, encoded.data()};
    BSurface signedDepth{ShapeWidth, ShapeHeight, 1, zShape.data()};
    Dx11SpriteRaster raster;

    Fixture()
    {
        encoded.fill({20, 0, 2, 0, 4, 3, 4, 5, 0, 2, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15});
        for (unsigned i = 0; i < zShape.size(); ++i) zShape[i] = static_cast<int>(i % 7) * 23 - 69;
        depth.Pan(-3, 0, 0);
        alpha.Pan(-1, 0, 0);
        DepthBuffer = &depth;
        AlphaBuffer = &alpha;
        VisibleSurface = visible.get();
        CompositeSurface = target.get();
    }

    ~Fixture()
    {
        batch.frameActive = false;
        Clear_Batch();
        published.commands.clear();
        published.surface = nullptr;
        TileSurface = VisibleSurface = CompositeSurface = nullptr;
        AlphaBuffer = nullptr;
        DepthBuffer = nullptr;
    }

    bool Reset(bool markTransparentColumn, int mappedRows)
    {
        batch.frameActive = false;
        Clear_Batch();
        published.commands.clear();
        if (!target || !visible || target->Stride() != Width * 2) return false;
        for (auto* surface : {target.get(), visible.get()}) {
            auto* pixels = static_cast<unsigned short*>(surface->Lock());
            if (!pixels) return false;
            for (int i = 0; i < Width * Height; ++i) pixels[i] = 0x3186u ^ (i * 7919u);
            surface->Unlock();
        }
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const auto z = y >= mappedRows || (x >= Width - 2 && y == RightEdge.Y) ? 0xffff
                    : IncomingDepth + ((x + y) % 5 - 2) * 45;
                depth.Set(depth.Get_Buffer_Offset({x, y}), 1, z);
                const auto a = markTransparentColumn && x == RightEdge.X + 1 ? 0xffff : (x % 4) * 85;
                alpha.Set(alpha.Get_Buffer_Offset({x, y}), 1, a);
            }
        }
        return true;
    }

    bool Draw_Warp(const RLEBlitter& blitter, const Rect& clip, const Rect& dest, bool shaped)
    {
        return RLE_Blit(*target, clip, dest, source, Shape, Shape, blitter,
            IncomingDepth - depth.Get_Scroll_Delta(clip.Y + (std::max)(0, dest.Y)),
            ZGRAD_GROUND, 1000, 0, shaped ? &signedDepth : nullptr, {0, 0}, 0x001f);
    }

    bool Fill(const Rect& area, unsigned short color, bool capture)
    {
        return capture ? Try_Queue_Fill(*target, area, color) : target->Fill_Rect(area, color);
    }

    bool Publish_Shared(std::size_t count)
    {
        SpriteCopyScope copy(visible.get(), Screen, target.get(), Screen);
        if (!visible->Blit_From(Screen, *target, Screen)) return false;
        copy.Commit();
        return published.commands.size() == count;
    }

    bool Discard_Replaced_View()
    {
        if (!Reset(false, Height)) return false;
        batch.frameActive = true;
        if (!Fill(Screen, 0xff00, true) || batch.pending.empty()) return false;
        batch.frameActive = false;
        Discard_Battlefield_Frame();
        if (!batch.pending.empty() || batch.terrain.tile || batch.base.tile) return false;
        const auto* pixels = static_cast<const unsigned short*>(target->Lock());
        if (!pixels) return false;
        const bool unchanged = *pixels == 0x3186;
        target->Unlock();
        return unchanged;
    }

    bool Check_Shared(ID3D11Device& device, ID3D11DeviceContext& context, const RleFramePixels& expected)
    {
        // The live ring has a different physical origin. Check every logical
        // sample used by these three paths before replay consumes the snapshot.
        if (published.alpha.size() != expected.size()) return Require(false, "missing shared lighting");
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const auto live = *reinterpret_cast<const unsigned short*>(alpha.Get_Buffer_Offset({x, y}));
                if (published.alpha[y * Width + x] != live) return Require(false, "shared lighting mismatch");
            }
        }
        RleFramePixels actual{};
        return Readback(device, context, actual) && Compare(expected, actual)
            && Read_CPU(*visible, actual, true) && Compare(expected, actual)
            && Read_CPU(*target, actual) && Compare(expected, actual);
    }

    bool Masked_Lights(ID3D11Device& device, ID3D11DeviceContext& context)
    {
        if (!Reset(false, Height)) return false;
        RleFramePixels expected{};
        if (!Read_CPU(*target, expected)) return false;
        batch.frameActive = true;
        const SpriteBatchScope scope(target.get());
        auto mask = encoded;
        BSurface light(ShapeWidth, ShapeHeight, 1, mask.data());
        // Overlap tinted and dim lights, with a nonzero source origin and
        // clipped left/top edges. Each packed mask row has 13 bytes.
        for (unsigned flags : {2u, 5u, 12u}) {
            if (!Try_Queue_Spotlight(*target, Screen, {-2, -1, 15, 5},
                    light, Shape, {3, 1, 15, 5}, flags)) return false;
            for (int y = 0; y < 4; ++y) {
                for (int x = 0; x < 13; ++x) {
                    auto& value = expected[y * Width + x];
                    value = (value & 0xffff0000u) | Spotlight565(value, mask[y + 2][x + 5], flags);
                }
            }
        }
        mask.fill({});
        return batch.pending.size() == 3 && Publish_Shared(3) && Check_Shared(device, context, expected);
    }

    bool Raw_Effects(ID3D11Device& device, ID3D11DeviceContext& context, const unsigned short* palette)
    {
        BlitTransDarkenZRead<unsigned short> shadow(HalfMask);
        BlitTransLucent25AlphaZRead<unsigned short> light(palette, 2, QuarterMask);
        BlitTransLucent50AlphaZRead<unsigned short> half(palette, 2, HalfMask);
        BlitTransLucent75AlphaZRead<unsigned short> dark(palette, 2, QuarterMask);
        const Blitter* effects[]{&shadow, &light, &half, &dark};
        RleFramePixels expected{};
        for (bool capture : {false, true}) {
            if (!Reset(false, Height)) return false;
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            // Reuse the source between overlapping draws, including clipped
            // zero indices, occluded pixels and both ends of the depth ring.
            auto pixels = encoded;
            BSurface raw(ShapeWidth, ShapeHeight, 1, pixels.data());
            if (!Fill(Screen, 0x6753, capture)) return false;
            for (int i = 0; i < 4; ++i) {
                pixels[2][5] = 21 + i;
                const auto pos = i & 1 ? RightEdge : LeftClipped;
                if (!Bit_Blit(*target, Screen, pos, raw, Shape, Shape, *effects[i],
                        IncomingDepth - depth.Get_Scroll_Delta((std::max)(0, pos.Y)),
                        ZGRAD_GROUND, 1000, 0x1234, 0)) return false;
            }
            pixels.fill({});
            if (capture) {
                if (!Require(batch.pending.size() == 5, "raw effect replayed prior draws") ||
                    !Publish_Shared(5) || !Check_Shared(device, context, expected)) return false;
            } else if (!Read_CPU(*target, expected)) return false;
        }
        return true;
    }

    bool Shared(ID3D11Device& device, ID3D11DeviceContext& context, const RLEBlitter& blitter,
        bool self, bool overlap)
    {
        // The compressed rows occupy 120 bytes. X=60 is exactly adjacent,
        // X=59 would overwrite the last two tokens while decoding row zero.
        const Rect dest = self ? Rect(overlap ? 59 : 60, 0, ShapeWidth, ShapeHeight) : LeftClipped;
        const Rect clip = self ? Screen : Rect(0, 8, Width, Height - 8);
        const Point2D zpoint = self ? Point2D(0, 0) : Point2D(1, overlap ? 7 : 0);
        const Rect edit = self ? Rect(1, 0, 1, 1) : Rect(3, overlap ? 8 : 1, 1, 1);
        RleFramePixels expected{}, actual{};
        for (bool capture : {false, true}) {
            if (!Reset(false, Height) || !depth.Fill(0xffff)) return false;
            if (self) {
                void* data = target->Lock();
                if (!data) return false;
                std::memcpy(data, encoded.data(), sizeof(encoded));
                target->Unlock();
            }
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            // An unrelated pending write must survive a disjoint capture.
            // The write to the borrowed input must be observed immediately.
            if (!Fill({121, 21, 3, 1}, 0x7345, capture)
                || !Fill(edit, self ? 0x000f : 0x807f, capture)) return false;
            Surface& from = self ? static_cast<Surface&>(*target) : source;
            Surface& shape = self ? static_cast<Surface&>(signedDepth) : *target;
            if (!RLE_Blit(*target, clip, dest, from, Shape, Shape, blitter,
                IncomingDepth - depth.Get_Scroll_Delta(clip.Y), ZGRAD_GROUND, 1000, 0, &shape, zpoint)
                || from.Is_Locked() || shape.Is_Locked() || target->Is_Locked()) return false;
            if (capture && !Require(batch.pending.size() == 2 &&
                batch.pending.back().command.Ordered_RLE() == overlap &&
                batch.pending.back().command.mode == SceneRasterMode::Blend50 &&
                batch.pending.back().command.depthWrite, "shared RLE draw did not stay queued")) return false;
            if (!Fill(edit, 0xe0e0, capture)) return false;
            if (!capture) {
                if (!Read_CPU(*target, expected)) return false;
                continue;
            }
            if (!Publish_Shared(3)) return false;
            if (overlap) {
                // Negative control: replace just the live byte address with
                // its captured value. The original CPU image must disagree.
                auto& cmd = published.commands[1];
                auto& field = self ? published.rows[cmd.firstRow + cmd.height - 1].pixelCount : cmd.voxelY;
                const unsigned saved = field;
                field = 0;
                if (!Require(saved && Readback(device, context, actual) && actual != expected,
                        "stale RLE snapshot passed the negative control")) return false;
                field = saved;
                ++cmd.voxelX;
                if (!Require(!Readback(device, context, actual), "odd ordered RLE pitch accepted")) return false;
                --cmd.voxelX;
                auto& row = published.rows[cmd.firstRow];
                const auto offset = row.rleOffset;
                row.rleOffset = unsigned(published.bytes.size() * sizeof(unsigned)) - row.rleSize + 1;
                if (!Require(!Readback(device, context, actual), "truncated ordered RLE accepted")) return false;
                row.rleOffset = offset;
            }
            if (!Check_Shared(device, context, expected)) return false;
        }
        return true;
    }

    bool Shared_Crop(ID3D11Device& device, ID3D11DeviceContext& context, const RLEBlitter& blitter,
        bool doubleAlias)
    {
        // Clip all four sides. The odd top skip flips Warp, and the leading
        // transparent run carries three extra columns past the left edge.
        const Rect clip(62, 8, 15, 4);
        const Rect header(0, 0, 1, 1), sample(2, 1, 1, 1);
        RleFramePixels expected{};
        for (bool capture : {false, true}) {
            if (!Reset(false, Height)) return false;
            auto* data = static_cast<unsigned short*>(target->Lock());
            if (!data) return false;
            std::memcpy(data, encoded.data(), sizeof(encoded));
            data[0] = 0xffff; // Only the preceding fill supplies the real skip length.
            target->Unlock();
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            if (!Fill({121, 21, 3, 1}, 0x7345, capture)
                || !Fill(header, sizeof(encoded[0]), capture)
                || (doubleAlias && !Fill(sample, 0x807f, capture))) return false;
            Surface& shape = doubleAlias ? static_cast<Surface&>(*target) : signedDepth;
            if (!RLE_Blit(*target, clip, LeftClipped, *target, Shape, Shape, blitter,
                    IncomingDepth - depth.Get_Scroll_Delta(clip.Y), ZGRAD_GROUND, 1000, 0, &shape, {0, 0})
                || target->Is_Locked() || shape.Is_Locked()) return false;
            if (capture && !Require(batch.pending.size() == 2 && batch.rows.size() >= 4
                && batch.pending.back().command.width == clip.Width
                && batch.pending.back().command.height == clip.Height, "shared cropped RLE was replayed")) return false;
            // Overwrite both borrowed inputs before publication.
            if (!Fill({10, 0, 10, 1}, 0xdead, capture)
                || (doubleAlias && !Fill(sample, 0xffff, capture))) return false;
            if (!capture) {
                if (!Read_CPU(*target, expected)) return false;
                continue;
            }
            if (!Publish_Shared(doubleAlias ? 4u : 3u) || !Check_Shared(device, context, expected)) return false;
        }
        return true;
    }

    bool Ordered(ID3D11Device& device, ID3D11DeviceContext& context, const RLEBlitter& blitter)
    {
        // The very first color store changes both the two final indices
        // and the Z byte read again by a writing blitter. Later rows borrow
        // bytes from the preceding output at half the RGB565 row stride.
        const Rect dest(59, 0, ShapeWidth, ShapeHeight);
        RleFramePixels expected{};
        for (bool capture : {false, true}) {
            if (!Reset(false, Height)) return false;
            auto* data = target->Lock();
            if (!data) return false;
            std::memcpy(data, encoded.data(), sizeof(encoded));
            target->Unlock();
            depth.Set(depth.Get_Buffer_Offset(dest.Top_Left()), 1, 0xffff);
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            if (!RLE_Blit(*target, Screen, dest, *target, Shape, Shape, blitter,
                    IncomingDepth - depth.Get_Scroll_Delta(0), ZGRAD_GROUND, 1000, 0, target.get(), dest.Top_Left())
                || target->Is_Locked()) return false;
            if (!capture) {
                if (!Read_CPU(*target, expected)) return false;
                continue;
            }
            if (batch.pending.size() != 1 || !batch.pending.front().command.Ordered_RLE()) return false;
            if (!Publish_Shared(1) || !Check_Shared(device, context, expected)) return false;
        }
        return true;
    }

    bool Large_Ordered(ID3D11Device& device, ID3D11DeviceContext& context, bool self)
    {
        // 512 rows exactly fill one walk. Row 1024 reads colors written
        // in the first dispatch as tokens, or in the second as signed Z.
        constexpr int columns = 128, rows = 1025;
        constexpr int end = (columns + 2) * (rows - 1);
        static_assert(columns * 512 == SpriteRasterCommand::OrderedByteLimit && end % (2 * Width) == 0);
        const Rect shape(0, 0, columns, rows);
        const Rect dest(1, self ? end / (2 * Width) : 0, columns, rows);
        std::vector<unsigned char> stream((columns + 2) * rows, 1);
        for (int y = 0; y < rows; ++y) {
            auto* line = stream.data() + (columns + 2) * y;
            line[0] = columns + 2;
            line[1] = 0;
            if (y % 7 == 3) {
                line[2] = 0;
                line[3] = 2;
            }
        }
        BSurface external(columns, rows, 1, stream.data());
        std::array<unsigned short, 512> colors{};
        colors.fill(0x2345);
        colors[1] = colors[257] = 0x0202;
        RLEBlitTransXlatAlphaZReadWrite<unsigned short> body(colors.data(), 2);
        auto expected = std::make_unique<RleFramePixels>();
        auto actual = std::make_unique<RleFramePixels>();
        for (bool capture : {false, true}) {
            if (!Reset(false, Height) || !depth.Fill(0xffff)) return false;
            if (self) {
                void* pixels = target->Lock();
                if (!pixels) return false;
                std::memcpy(pixels, stream.data(), stream.size());
                target->Unlock();
            }
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            Surface& from = self ? static_cast<Surface&>(*target) : external;
            if (!RLE_Blit(*target, Screen, dest, from, shape, shape, body,
                    IncomingDepth - depth.Get_Scroll_Delta(dest.Y), ZGRAD_GROUND, 1000, 0,
                    self ? nullptr : target.get(), dest.Top_Left()) || target->Is_Locked()) return false;
            if (!capture) {
                if (!Read_CPU(*target, *expected)) return false;
                continue;
            }
            if (!Require(batch.pending.size() == 1 && batch.pending.front().command.Ordered_RLE(),
                    "large ordered RLE fell back") || !Publish_Shared(1)) return false;
            auto& cmd = published.commands.front();
            auto& row = published.rows[cmd.firstRow + rows - 1];
            auto& alias = self ? row.pixelCount : cmd.voxelY;
            const unsigned saved = alias;
            alias = 0;
            const auto last = (dest.Y + rows - 1) * Width + dest.X;
            if (!Require(saved && Readback(device, context, *actual) && (*expected)[last] != (*actual)[last],
                    "stale cross-dispatch byte went unnoticed")) return false;
            alias = saved;
            const auto size = published.rows.front().rleSize;
            published.rows.front().rleSize = SpriteRasterCommand::OrderedByteLimit + 1;
            if (!Require(!Readback(device, context, *actual), "oversized single RLE row accepted")) return false;
            published.rows.front().rleSize = size;
            if (!Readback(device, context, *actual) || !Compare(*expected, *actual)
                || !Read_CPU(*visible, *actual, true) || !Compare(*expected, *actual)
                || !Read_CPU(*target, *actual) || !Compare(*expected, *actual)) return false;
        }
        return true;
    }

    bool Pan_Depth_Stream(ID3D11Device& device, ID3D11DeviceContext& context, bool neighbors)
    {
        // Row 1024 reads the low signed byte of row 512, across two dispatch
        // boundaries. Both surrounding commands overlap the ordered draw.
        constexpr int columns = 128, rows = 1025, cut = 513;
        constexpr unsigned background = 0x3186;
        static_assert(cut * columns > SpriteRasterCommand::OrderedByteLimit);
        const Rect shape(0, 0, columns, rows), dest(1, 0, columns, rows);
        std::vector<unsigned char> stream((columns + 2) * rows, 1);
        for (int y = 0; y < rows; ++y) {
            auto* row = stream.data() + (columns + 2) * y;
            row[0] = columns + 2;
            row[1] = 0;
        }
        stream[(columns + 2) * (cut - 1) + 4] = 0;
        stream[(columns + 2) * (cut - 1) + 5] = 2;
        BSurface external(columns, rows, 1, stream.data());
        std::array<unsigned short, 512> colors{};
        colors.fill(0x0202);
        RLEBlitTransXlatAlphaZReadWrite<unsigned short> body(colors.data(), 2);
        RLEBlitTransDarkenZReadWrite<unsigned short> shade(HalfMask);
        std::unique_ptr<DSurface> other(DSurface::Create_Memory_Surface(Width, Height));
        if (!other) return false;
        TileSurface = target.get();
        CompositeSurface = other.get();
        auto expected = std::make_unique<RleFramePixels>();
        auto actual = std::make_unique<RleFramePixels>();
        for (bool capture : {false, true}) {
            if (!Reset(false, Height) || !target->Fill(background) || !depth.Fill(0xffff)) return false;
            depth.Set(depth.Get_Buffer_Offset({dest.X + 1, cut - 1}), 1, 0);
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            const auto neighbor = [&](int x, int y) {
                return RLE_Blit(*target, Screen, {x, y, ShapeWidth, ShapeHeight}, source, Shape, Shape, shade,
                    IncomingDepth - 500 - depth.Get_Scroll_Delta(y), ZGRAD_GROUND, 1000, 0, &signedDepth, {0, 0});
            };
            if ((neighbors && !neighbor(3, cut + 1)) ||
                !RLE_Blit(*target, Screen, dest, external, shape, shape, body,
                    IncomingDepth - depth.Get_Scroll_Delta(0), ZGRAD_GROUND, 1000, 0, target.get(), dest.Top_Left())
                || (neighbors && !neighbor(1, cut - 1))) return false;
            if (!capture && !Read_CPU(*target, *expected)) return false;
        }
        const auto copy = [](Surface* to, Surface* from) {
            SpriteCopyScope scope(to, Screen, from, Screen);
            if (!to->Blit_From(Screen, *from, Screen)) return false;
            scope.Commit();
            return true;
        };
        const auto count = neighbors ? 3u : 1u;
        const Rect from(0, cut, Width, Height - cut);
        if (batch.pending.size() != count || !copy(CompositeSurface, TileSurface)
            || !copy(VisibleSurface, CompositeSurface) || published.commands.size() != count
            || !Readback(device, context, *actual, true) || !Compare(*expected, *actual)
            || Begin_Terrain_Frame(Screen, false) || !Pan_Terrain_Frame(from - Point2D(0, cut), from)) return false;
        if (!Require(batch.pending.size() == count && batch.pending[neighbors ? 1 : 0].command.Cropped_RLE(),
                "large ordered edge replayed during pan")) return false;
        depth.Pan(0, cut, 0xffff);
        alpha.Pan(0, cut, 127);
        CompositeSurface = target.get();
        TileSurface = other.get();
        std::memmove(expected->data(), expected->data() + Width * cut, Width * (Height - cut) * sizeof(unsigned));
        std::fill_n(expected->data() + Width * (Height - cut), Width * cut, 0xffff0000u | background);
        if (!copy(CompositeSurface, TileSurface) || !copy(VisibleSurface, CompositeSurface)
            || published.commands.size() != count || !published.prefix.id
            || !Readback(device, context, *actual, true) || !Compare(*expected, *actual)) return false;
        const auto& cmd = published.commands[neighbors ? 1 : 0];
        auto& packed = published.bytes[cmd.Crop_Word() + 4 + 2 * columns * (cut - 1)];
        const auto saved = packed;
        packed &= 0xffff;
        const auto last = (rows - cut - 1) * Width + dest.X;
        if (!Require(Readback(device, context, *actual) && (*actual)[last] != (*expected)[last],
                "late signed Z ignored hidden write")) return false;
        packed = saved;
        const auto before = published.bytes;
        const auto prefix = published.prefix;
        const auto* storage = published.bytes.data();
        const auto unchanged = [&] {
            // CPU replay transfers the immutable stream to the terrain
            // cache. Check the actual backing after recovering its prefix.
            if (!published.terrainVersions.HasIdle()) return false;
            YR::Display::SpriteDetail::SceneStreams parked;
            const auto proof = published.terrainVersions.Resume(parked, published.Terrain_Map(),
                prefix, published.publication, 0);
            return proof.id == prefix.id && parked.bytes.data() == storage && parked.bytes == before;
        };
        const bool ok = Readback(device, context, *actual) && Compare(*expected, *actual)
            && Read_CPU(*visible, *actual, true) && Compare(*expected, *actual)
            && Require(unchanged(), "replay did not retain the original cropped RLE bytes")
            && Read_CPU(*TileSurface, *actual) && Compare(*expected, *actual)
            && Read_CPU(*CompositeSurface, *actual) && Compare(*expected, *actual) && batch.bytes == before;
        TileSurface = nullptr;
        return ok;
    }

    bool Changed_Run(ID3D11Device& device, ID3D11DeviceContext& context)
    {
        // The first store shortens [0,3] to [0,1]. The next two opaque
        // indices include byte 6, beyond the original five-byte row.
        const Rect shape(0, 0, 4, 1);
        std::array<unsigned short, 512> colors{};
        colors[1] = colors[257] = 0x0301;
        colors[3] = colors[259] = 0x4567;
        colors[5] = colors[261] = 0x8055;
        RLEBlitTransXlatAlphaZReadWrite<unsigned short> body(colors.data(), 2);
        RleFramePixels expected{};
        for (bool capture : {false, true}) {
            if (!Reset(false, Height) || !depth.Fill(0xffff)) return false;
            auto* data = target->Lock();
            if (!data) return false;
            const unsigned char stream[]{5, 0, 1, 0, 3, 0, 5};
            std::memcpy(data, stream, sizeof(stream));
            target->Unlock();
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            if (!RLE_Blit(*target, Screen, {2, 0, 4, 1}, *target, shape, shape, body,
                    IncomingDepth - depth.Get_Scroll_Delta(0), ZGRAD_GROUND, 1000, 0, nullptr, {0, 0})) return false;
            if (!capture) {
                if (!Read_CPU(*target, expected) || (expected[5] & 0xffff) != 0x8055) return false;
                continue;
            }
            if (!Publish_Shared(1) || !published.commands.front().Ordered_RLE()
                || !Check_Shared(device, context, expected)) return false;
        }
        return true;
    }

    bool Mutable_Header(ID3D11Device& device, ID3D11DeviceContext& context, const RLEBlitter& blitter,
        bool sameRow, bool blocked, bool interior = false)
    {
        // The first pixel can halve its own or the second row's length
        // (20 -> 10). A blocked store leaves the original jump in place.
        const int header = sameRow ? 0 : 20;
        const Rect size(0, 0, interior ? 2 : 1, sameRow ? 2 : 3);
        const Rect dest(header / 2 - int(interior), 0, size.Width, size.Height);
        RleFramePixels expected{}, actual{};
        for (bool capture : {false, true}) {
            if (!Reset(false, Height) || !depth.Fill(0xffff)) return false;
            auto* data = static_cast<unsigned char*>(target->Lock());
            if (!data) return false;
            std::memcpy(data, encoded.data(), sizeof(encoded));
            if (interior) data[3] = 2; // The second opaque pixel owns the next header.
            data[header + 22] = 0;
            data[header + 23] = static_cast<unsigned char>(size.Width);
            target->Unlock();
            if (blocked) depth.Set(depth.Get_Buffer_Offset({header / 2, 0}), 1, 0);
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            if (!RLE_Blit(*target, Screen, dest, *target, size, size, blitter,
                    IncomingDepth - depth.Get_Scroll_Delta(0), ZGRAD_GROUND, 1000, 0, &signedDepth, {0, 0})
                || target->Is_Locked() || signedDepth.Is_Locked() || batch.capturing) return false;
            if (!capture) {
                if (!Read_CPU(*target, expected) ||
                    ((expected[(size.Height - 1) * Width + dest.X] >> 16) == 0xffff) != blocked) return false;
                continue;
            }
            if (!Publish_Shared(1) || !published.commands.front().Ordered_RLE()) return false;
            // Force the original 20-byte jump throughout the stream.
            const auto live = published.rows;
            unsigned jump = 0;
            for (auto& row : published.rows) {
                if (!row.firstColumn) continue;
                row.rleOffset += jump + 2;
                row.firstColumn = row.pixelCount = 0;
                jump += 20;
            }
            if (jump != 40) return false;
            if (!Readback(device, context, actual) ||
                !Require((expected == actual) == blocked, "fixed jump control failed")) return false;
            published.rows = live;
            auto& first = published.rows[sameRow ? 0 : 1];
            ++first.rleOffset;
            if (!Require(!Readback(device, context, actual), "unaligned RLE stream accepted")) return false;
            --first.rleOffset;
            first.pixelCount = SpriteRasterCommand::AliasOrigin + unsigned(size.Height - 1) * target->Stride();
            if (!Require(!Readback(device, context, actual), "forward RLE header accepted")) return false;
            first = live[sameRow ? 0 : 1];
            --published.rows.back().firstColumn;
            if (!Require(!Readback(device, context, actual), "inconsistent RLE stream accepted")) return false;
            published.rows = live;
            if (!Check_Shared(device, context, expected)) return false;
        }
        return true;
    }

    bool Header_Chain(ID3D11Device& device, ID3D11DeviceContext& context, const RLEBlitter& blitter,
        bool blocked, bool pan = false)
    {
        // A passing first store changes 320 to 160. The intervening row
        // skips all 64 columns and jumps 480, rejoining the original walk.
        // Blocking just row 511 flips which path crosses the dispatch cut.
        constexpr int columns = 64, rows = 516;
        static_assert(2 * columns * 512 == SpriteRasterCommand::OrderedByteLimit);
        const Rect shape(0, 0, columns, rows);
        std::unique_ptr<DSurface> other;
        if (pan) {
            other.reset(DSurface::Create_Memory_Surface(Width, Height));
            if (!other) return false;
            TileSurface = target.get();
            CompositeSurface = other.get();
        }
        const auto copy = [](Surface* to, Surface* from) {
            SpriteCopyScope scope(to, Screen, from, Screen);
            if (!to->Blit_From(Screen, *from, Screen)) return false;
            scope.Commit();
            return true;
        };
        auto expected = std::make_unique<RleFramePixels>();
        auto actual = std::make_unique<RleFramePixels>();
        for (bool capture : {false, true}) {
            if (!Reset(false, Height) || !depth.Fill(0xffff)) return false;
            auto* data = static_cast<unsigned char*>(target->Lock());
            if (!data) return false;
            for (int y = 0; y < rows; ++y) {
                auto* line = data + y * 2 * Width;
                std::memset(line, 1, 2 * Width);
                line[0] = 64;
                line[1] = 1;
                line[Width] = 224;
                line[Width + 1] = 1;
                line[Width + 2] = 0;
                line[Width + 3] = columns;
            }
            if (pan && capture) {
                // The uncovered part keeps its original backing colors.
                std::memmove(expected->data(), expected->data() + Width * 512,
                    Width * (Height - 512) * sizeof(unsigned));
                for (int i = Width * (Height - 512); i < Width * Height; ++i)
                    (*expected)[i] = 0xffff0000u | reinterpret_cast<unsigned short*>(data)[i];
            }
            target->Unlock();
            depth.Set(depth.Get_Buffer_Offset({0, 0}), 1, 0);
            if (blocked) depth.Set(depth.Get_Buffer_Offset({0, 511}), 1, 0);
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            if (!RLE_Blit(*target, Screen, shape, *target, shape, shape, blitter,
                    IncomingDepth - depth.Get_Scroll_Delta(0), ZGRAD_GROUND, 1000, 0, target.get(), {0, 0})
                || target->Is_Locked() || batch.capturing) return false;
            if (!capture) {
                if (!Read_CPU(*target, *expected)
                    || !Require(((*expected)[512 * Width] >> 16 == 0xffff) != blocked,
                        "header chain did not take both paths")) return false;
                continue;
            }
            if (!Require(batch.pending.size() == 1 && batch.pending.front().command.Ordered_RLE(),
                    "second mutable RLE jump fell back")) return false;
            if (pan) {
                const Rect from(0, 512, Width, Height - 512);
                if (!copy(CompositeSurface, TileSurface) || !copy(VisibleSurface, CompositeSurface)
                    || Begin_Terrain_Frame(Screen, false) || !Pan_Terrain_Frame(from - Point2D(0, 512), from)
                    || batch.pending.size() != 1 || !batch.pending.front().command.Cropped_RLE()) return false;
                depth.Pan(0, 512, 0xffff);
                alpha.Pan(0, 512, 127);
                CompositeSurface = target.get();
                TileSurface = other.get();
                if (!copy(CompositeSurface, TileSurface) || !copy(VisibleSurface, CompositeSurface)
                    || published.commands.size() != 1) return false;
            } else if (!Publish_Shared(1)) return false;
            if (!Readback(device, context, *actual, pan) || !Compare(*expected, *actual)
                || !Read_CPU(*visible, *actual, true) || !Compare(*expected, *actual)
                || !Read_CPU(*target, *actual) || !Compare(*expected, *actual)
                || (pan && (!Read_CPU(*other, *actual) || !Compare(*expected, *actual)))) return false;
            TileSurface = nullptr;
        }
        return true;
    }

    bool Odd_Headers(ID3D11Device& device, ID3D11DeviceContext& context, const RLEBlitter& shadow, bool invalid)
    {
        // Each odd header straddles two darkened pixels. Either, both, or
        // neither store can pass Z, so 640 can also become 576, 384 or 320.
        // The actual walk is 0 -> 9 -> 329 -> 649 -> 969.
        const Rect shape(0, 0, 2, 5), dest(4, 0, 2, 5);
        RleFramePixels expected{}, actual{};
        for (bool capture : {false, true}) {
            if (!Reset(false, Height) || !depth.Fill(0xffff)) return false;
            auto* data = static_cast<unsigned char*>(target->Lock());
            if (!data) return false;
            const auto header = [&](unsigned at, unsigned length) {
                data[at] = static_cast<unsigned char>(length);
                data[at + 1] = static_cast<unsigned char>(length >> 8);
                data[at + 2] = 2;
                data[at + 3] = 1;
            };
            header(0, 9);
            for (unsigned at : {9u, 329u, 649u}) header(at, 640);
            for (unsigned at : {393u, 397u, 401u, 585u, 589u, 593u, 713u, 717u, 905u, 909u,
                     977u, 985u, 1033u, 1037u, 1225u, 1229u, 1289u, 1293u}) header(at, 4);
            header(969, invalid ? 0xffffu : 16u);
            data[971] = 0;
            data[972] = 2;
            target->Unlock();
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            if (RLE_Blit(*target, Screen, dest, *target, shape, shape, shadow,
                    IncomingDepth - depth.Get_Scroll_Delta(0), ZGRAD_GROUND, 1000, 0, &signedDepth, {0, 0}) == invalid
                || target->Is_Locked() || signedDepth.Is_Locked() || batch.capturing) return false;
            if (!capture) {
                if (!Read_CPU(*target, expected) || (expected[3 * Width + 4] >> 16) == 0xffff
                    || (expected[4 * Width + 4] >> 16) != 0xffff) return false;
            } else if (invalid) {
                if (!batch.pending.empty() || !batch.rows.empty() || !batch.bytes.empty()
                    || !Read_CPU(*target, actual) || !Compare(expected, actual)) return false;
            } else if (!Require(Publish_Shared(1), "odd header stream was replayed") || !published.commands.front().Ordered_RLE()
                || !Check_Shared(device, context, expected)) return false;
        }
        return true;
    }

    bool Invalid_Jump(const RLEBlitter& shadow)
    {
        if (!Reset(false, Height) || !depth.Fill(0xffff)) return false;
        auto* data = static_cast<unsigned char*>(target->Lock());
        if (!data) return false;
        std::memcpy(data, encoded.data(), sizeof(encoded));
        data[30] = data[31] = 255;
        target->Unlock();
        // A changed jump leads to an invalid third row. Preserve the two
        // preceding writes and the failure result, without leaving a batch.
        batch.frameActive = true;
        const SpriteBatchScope scope(target.get());
        const Rect size(0, 0, 1, 3);
        if (RLE_Blit(*target, Screen, {10, 0, 1, 3}, *target, size, size, shadow,
                IncomingDepth - depth.Get_Scroll_Delta(0), ZGRAD_GROUND, 1000, 0, &signedDepth, {0, 0})
            || target->Is_Locked() || signedDepth.Is_Locked() || batch.capturing
            || !batch.pending.empty() || !batch.rows.empty() || !batch.bytes.empty()) return false;
        return *reinterpret_cast<const unsigned short*>(depth.Get_Buffer_Offset({10, 0})) != 0xffff
            && *reinterpret_cast<const unsigned short*>(depth.Get_Buffer_Offset({10, 1})) != 0xffff
            && *reinterpret_cast<const unsigned short*>(depth.Get_Buffer_Offset({10, 2})) == 0xffff;
    }

    bool Invalid_Shared(const RLEBlitter& blitter)
    {
        if (!Reset(false, Height)) return false;
        batch.frameActive = true;
        const SpriteBatchScope scope(target.get());
        const Rect clip(0, 8, Width, Height - 8);
        const auto rejected = [&](Surface& from, Point2D point) {
            return !RLE_Blit(*target, clip, LeftClipped, from, Shape, Shape, blitter,
                    0, ZGRAD_GROUND, 1000, 0, target.get(), point)
                && !target->Is_Locked() && !from.Is_Locked() && !batch.capturing && batch.pending.empty()
                && batch.rows.empty() && batch.bytes.empty();
        };
        const auto badSkip = [&](unsigned short bytes) {
            auto* header = static_cast<unsigned short*>(target->Lock());
            if (!header) return false;
            *header = bytes;
            target->Unlock();
            return rejected(*target, {0, 0});
        };
        return rejected(source, {-3, 0}) && rejected(source, {0, Height - 2})
            && badSkip(0xffff) && badSkip(Width * Height * 2 - 1);
    }

    bool Failed_Lock(const RLEBlitter& blitter)
    {
        struct Unavailable : BSurface {
            using BSurface::BSurface;
            void* Lock(Point2D) const override { return nullptr; }
        } unavailable(ShapeWidth, ShapeHeight, 1, encoded.data());
        if (!Reset(false, Height)) return false;
        batch.frameActive = true;
        const SpriteBatchScope scope(target.get());
        const Rect dest(60, 8, ShapeWidth, ShapeHeight);
        return !RLE_Blit(*target, Screen, dest, unavailable, Shape, Shape, blitter,
                0, ZGRAD_GROUND, 1000, 0, target.get(), {0, 0})
            && !RLE_Blit(*target, Screen, dest, *target, Shape, Shape, blitter,
                0, ZGRAD_GROUND, 1000, 0, &unavailable, {0, 0})
            && !target->Is_Locked() && !batch.capturing && batch.pending.empty();
    }

    bool Readback(ID3D11Device& device, ID3D11DeviceContext& context, RleFramePixels& result, bool retained = false)
    {
        const SpriteLockScope suppress(visible.get());
        const void* pixels = visible->Lock();
        if (!pixels) return false;
        NativeScenePlanes planes{pixels, static_cast<std::size_t>(visible->Stride()), published.depth, published.alpha};
        if (retained) planes.terrain = published.prefix;
        auto* view = raster.Render(device, context, {Width, Height, {}, {}, published.commands,
            published.rows, published.bytes, published.tables, {}, planes});
        visible->Unlock();
        if (!view) return false;

        ComPtr<ID3D11Resource> resource;
        view->GetResource(&resource);
        ComPtr<ID3D11Buffer> buffer;
        if (FAILED(resource.As(&buffer))) return false;
        D3D11_BUFFER_DESC desc{};
        buffer->GetDesc(&desc);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
        ComPtr<ID3D11Buffer> staging;
        if (FAILED(device.CreateBuffer(&desc, nullptr, &staging))) return false;
        context.CopyResource(staging.Get(), buffer.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
        std::memcpy(result.data(), mapped.pData, sizeof(result));
        context.Unmap(staging.Get(), 0);
        return true;
    }

    bool Draw(ID3D11Device& device, ID3D11DeviceContext& context, const RLEBlitter& blitter,
        SceneRasterMode mode, Delivery delivery, bool capture, RleFramePixels& frame, bool writes = false)
    {
        const bool consecutive = delivery == Delivery::ConsecutiveWarp;
        const bool contained = delivery == Delivery::ContainedCopy;
        const bool crop = delivery == Delivery::CroppedCopy || contained;
        const Rect copyArea = crop ? Rect(0, 0, Width, RightEdge.Y + ShapeHeight) : Screen;
        if (!Reset(!consecutive, contained ? copyArea.Height : Height)) return false;
        batch.frameActive = capture;
        const SpriteBatchScope batchScope(target.get());
        const Rect neighbor(0, 8, 2, 1);
        const bool warpFirst = delivery == Delivery::WarpFirst;
        if (!warpFirst && !Fill(neighbor, 0xffdf, capture)) return false;
        if (delivery == Delivery::OffsetClip) {
            // The source clip's nonzero origin makes both legacy margins
            // negative. The Z pointer retains its independent signed offset.
            const Rect sourceClip(2, 1, ShapeWidth - 2, ShapeHeight - 1);
            if (!RLE_Blit(*target, Screen, RightEdge, source, sourceClip, Shape, blitter,
                IncomingDepth - depth.Get_Scroll_Delta(RightEdge.Y), ZGRAD_GROUND, 1000, 0,
                &signedDepth, {2, 1}, 0x001f)) return false;
        } else if (contained) {
            // X=142 alternates offsets 3,0. Earlier rows wrap, but the last
            // row stays inside the copy. At X=143 the final offset is 1.
            if (!Draw_Warp(blitter, Screen, RightEdge - Point2D(1, 0), true)) return false;
        } else if (!Draw_Warp(blitter, Screen, RightEdge, false)) return false;
        if (capture && !Require(!batch.pending.empty() && batch.pending.back().command.mode == mode
                && batch.pending.back().command.depthWrite == unsigned(writes)
                && (!Is_Blend(mode) || batch.pending.back().command.Unlit()),
                "RLE did not queue in the expected mode")) return false;
        if (capture && delivery == Delivery::Gpu && Is_Blend(mode)) {
            // RightEdge is clipped on the right. Its first index is opaque,
            // followed by a run of four transparent pixels. Preserve both
            // pending commands and render them through the ordinary GPU path.
            const Point2D gap(RightEdge.X + 1, RightEdge.Y);
            const auto expected = static_cast<unsigned short>(0x3186u ^ ((gap.Y * Width + gap.X) * 7919u));
            const auto count = batch.pending.size();
            if (!Require(target->Get_Pixel(gap) == expected && batch.pending.size() == count,
                "read inside a clipped RLE gap materialized the sprite")) return false;
        }
        if (delivery == Delivery::NeighborWrite) {
            const SpriteAccessScope access(target.get(), neighbor);
            if (capture && !Require(batch.pending.empty(), "neighbor write left its Warp pending")) return false;
            auto* pixel = static_cast<unsigned short*>(target->Lock(neighbor.Top_Left()));
            if (!pixel) return false;
            *pixel = 0xf800;
            target->Unlock();
        }

        if (consecutive) {
            if (!Draw_Warp(blitter, Rect(135, 8, 25, 12), LeftClipped, true)) return false;
        } else if (!crop && !warpFirst) {
            // A normal operation between two Warp commands and another after them.
            if (!Fill(Rect(126, 9, 22, 3), 0x7fff, capture)
                || !Draw_Warp(blitter, TopLeftClip, LeftClipped, true)
                || !Fill(Rect(119, 11, 6, 3), 0xfd00, capture)) return false;
        }
        if (delivery == Delivery::PendingReplay) Flush_Sprite_Batch();
        {
            SpriteCopyScope copy(visible.get(), copyArea, target.get(), copyArea);
            if (!visible->Blit_From(copyArea, *target, copyArea)) return false;
            copy.Commit();
        }
        if (capture && contained) {
            // A write to the first omitted row must leave both the pending
            // command and its published copy on the GPU.
            const Rect outside(0, copyArea.Height, 1, 1);
            const SpriteAccessScope pending(target.get(), outside);
            const SpriteAccessScope presented(visible.get(), outside);
            if (!Require(batch.pending.size() == 2 && published.commands.size() == 2,
                    "contained Warp replayed despite zero final offset")) return false;
            return Readback(device, context, frame);
        }
        if (capture && crop && !Require(batch.pending.empty() && published.commands.empty(),
                "copy split the Warp from its last sampled row")) return false;
        if (capture && !crop && delivery != Delivery::PendingReplay) {
            const auto expected = warpFirst ? 1u : consecutive || delivery == Delivery::NeighborWrite ? 3u : 5u;
            if (!Require(published.commands.size() == expected, "unexpected published Warp batch size")) return false;
            if (delivery != Delivery::PublishedReplay) return Readback(device, context, frame);
            // Access a sampled pixel outside the original draw rectangle.
            const SpriteAccessScope access(visible.get(), Rect(Is_Warp(mode) ? 0 : RightEdge.X, 10, 2, 1));
            if (!Require(published.commands.empty(), "published neighbor access did not materialize Warp")) return false;
        }

        return Read_CPU(*visible, frame, capture && delivery == Delivery::PublishedReplay);
    }

    bool Read_CPU(Surface& surface, RleFramePixels& frame, bool fromPublished = false)
    {
        const auto* pixels = static_cast<const unsigned short*>(surface.Lock());
        if (!pixels) return false;
        if (fromPublished && (!published.commands.empty() || published.depth.size() != frame.size())) {
            surface.Unlock();
            return Require(false, "published RLE replay incomplete");
        }
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const auto z = fromPublished ? published.depth[y * Width + x]
                    : *reinterpret_cast<const unsigned short*>(depth.Get_Buffer_Offset({x, y}));
                frame[y * Width + x] = (static_cast<unsigned>(z) << 16) | pixels[y * Width + x];
            }
        }
        surface.Unlock();
        return true;
    }

    bool Pan_Stream(ID3D11Device& device, ID3D11DeviceContext& context)
    {
        constexpr unsigned background = 0x3186;
        std::unique_ptr<DSurface> other(DSurface::Create_Memory_Surface(Width, Height));
        if (!other) return false;
        TileSurface = target.get();
        CompositeSurface = other.get();
        const auto copy = [](Surface* to, Surface* from) {
            SpriteCopyScope scope(to, Screen, from, Screen);
            if (!to->Blit_From(Screen, *from, Screen)) return false;
            scope.Commit();
            return true;
        };
        // Row zero rewrites the final transparent count at byte 104.
        // Row two samples the color of (62,1) through the half-stride Z alias.
        std::array<unsigned short, 512> colors{};
        colors.fill(0x0202);
        colors[2] = colors[258] = 0x0303;
        RLEBlitTransXlatAlphaZReadWrite<unsigned short> body(colors.data(), 2);
        const Rect dest(52, 0, ShapeWidth, ShapeHeight);
        RleFramePixels expected{}, actual{};
        for (bool capture : {false, true}) {
            if (!Reset(false, Height) || !target->Fill(background) || !depth.Fill(0xffff)) return false;
            void* data = target->Lock();
            if (!data) return false;
            std::memcpy(data, encoded.data(), sizeof(encoded));
            target->Unlock();
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            if (!RLE_Blit(*target, Screen, dest, *target, Shape, Shape, body,
                    IncomingDepth - depth.Get_Scroll_Delta(0), ZGRAD_GROUND, 1000, 0, target.get(), {62, 0}))
                return false;
            if (!capture && !Read_CPU(*target, expected)) return false;
        }
        if (!copy(CompositeSurface, TileSurface) || !copy(VisibleSurface, CompositeSurface)
            || published.commands.size() != 1 || !published.commands.front().Ordered_RLE()) return false;
        if (!published.prefix.id || !Readback(device, context, actual, true) || !Compare(expected, actual)) return false;
        const auto rows = batch.rows.size();
        // First remove the top row, then the right edge. The second pan
        // must retain the first edge as well as the new live Z dependency.
        for (const auto shift : {Point2D(0, 1), Point2D(60 - Width, 0)}) {
            const Rect from = Intersect(Screen, Screen + shift);
            if (Begin_Terrain_Frame(Screen, false) || batch.pending.size() != 1) return false;
            if (shift.Y) {
                // Abort late in edge capture. The same pending command must
                // still succeed on retry, with its immutable prefix intact.
                auto& draw = batch.pending.front();
                const auto bytes = batch.bytes.size();
                auto& a = *Blit_Wrap_A_Buffer(draw.target.alpha + ShapeWidth - 1);
                const auto saved = a;
                a = 256;
                const bool clipped = Clip_For_Pan(draw, from);
                a = saved;
                if (!Require(!clipped && batch.bytes.size() == bytes && batch.rows.size() == rows &&
                        !draw.command.Cropped_RLE() && Bounds(draw.command) == dest, "partial RLE edge survived failure"))
                    return false;
            }
            if (!Pan_Terrain_Frame(from - shift, from)) return false;
            depth.Pan(shift.X, shift.Y, 0xffff);
            alpha.Pan(shift.X, shift.Y, 127);
            auto* previous = CompositeSurface;
            CompositeSurface = static_cast<DSurface*>(TileSurface);
            TileSurface = previous;
            const auto before = expected;
            expected.fill(0xffff0000u | background);
            for (int y = from.Y; y < from.Y + from.Height; ++y) {
                std::copy_n(before.data() + y * Width + from.X, from.Width,
                    expected.data() + (y - shift.Y) * Width + from.X - shift.X);
            }
            if (batch.pending.size() != 1 || !batch.pending.front().command.Cropped_RLE()
                || batch.rows.size() != rows || !copy(CompositeSurface, TileSurface)
                || !copy(VisibleSurface, CompositeSurface) || published.commands.size() != 1) return false;
            const auto crop = published.commands.front().Crop_Word();
            if (!Readback(device, context, actual, true) || !Compare(expected, actual)) return false;
            const auto slot = shift.Y ? 0u : ShapeWidth + 2u;
            auto& pixel = published.bytes[crop + 4 + 2 * slot];
            const auto saved = pixel;
            pixel &= 0xffff;
            if (!Require(Readback(device, context, actual) && actual != expected,
                    shift.Y ? "hidden token store ignored" : "hidden Z store ignored")) return false;
            pixel = saved;
            ++published.bytes[crop + 3];
            if (!Require(!Readback(device, context, actual), "truncated hidden row accepted")) return false;
            --published.bytes[crop + 3];
            if (!Readback(device, context, actual, true) || !Compare(expected, actual)
                || !Read_CPU(*visible, actual, true) || !Compare(expected, actual)) return false;
        }
        const bool ok = Read_CPU(*CompositeSurface, actual) && Compare(expected, actual)
            && Read_CPU(*TileSurface, actual) && Compare(expected, actual);
        TileSurface = nullptr;
        CompositeSurface = target.get();
        return ok;
    }

    bool Pan(ID3D11Device& device, ID3D11DeviceContext& context, const RLEBlitter& blitter, bool shared = false)
    {
        constexpr unsigned background = 0x3186;
        std::unique_ptr<DSurface> other(DSurface::Create_Memory_Surface(Width, Height));
        if (!other) return false;
        TileSurface = target.get();
        CompositeSurface = other.get();
        const auto draw = [&](bool capture) {
            if (!Reset(false, Height) || !target->Fill(background) || !depth.Fill(0xffff)) return false;
            batch.frameActive = capture;
            const SpriteBatchScope scope(target.get());
            if (shared) {
                const Rect clip(0, Height - 5, Width, 5);
                return RLE_Blit(*target, clip, LeftClipped, source, Shape, Shape, blitter,
                    IncomingDepth - depth.Get_Scroll_Delta(clip.Y), ZGRAD_GROUND, 1000, 0,
                    target.get(), {1, clip.Y - 1});
            }
            return Draw_Warp(blitter, Screen, LeftClipped, true);
        };
        const auto copy = [](Surface* to, Surface* from) {
            SpriteCopyScope scope(to, Screen, from, Screen);
            if (!to->Blit_From(Screen, *from, Screen)) return false;
            scope.Commit();
            return true;
        };
        RleFramePixels expected{}, actual{};
        if (!draw(false) || !Read_CPU(*target, expected) || !draw(true)
            || !copy(CompositeSurface, TileSurface) || !copy(VisibleSurface, CompositeSurface)
            || published.commands.size() != 1) return false;
        const auto bytes = batch.bytes.size();
        if (shared) {
            // A bottom cut simply stops the walk. The following left cut
            // hides the first opaque store used by the surviving Z samples.
            if (!published.commands.front().Ordered_RLE() || Begin_Terrain_Frame(Screen, false)
                || !Pan_Terrain_Frame({0, 1, Width, Height - 1}, {0, 0, Width, Height - 1})) return false;
            depth.Pan(0, -1, 0xffff);
            alpha.Pan(0, -1, 127);
            auto* previous = CompositeSurface;
            CompositeSurface = static_cast<DSurface*>(TileSurface);
            TileSurface = previous;
            std::memmove(expected.data() + Width, expected.data(), (Height - 1) * Width * sizeof(unsigned));
            if (batch.pending.size() != 1 || batch.bytes.size() != bytes || batch.pending.front().command.height != 4
                || !copy(CompositeSurface, TileSurface) || !copy(VisibleSurface, CompositeSurface)
                || published.commands.size() != 1 || !Readback(device, context, actual) || !Compare(expected, actual)
                || !Read_CPU(*visible, actual, true) || !Compare(expected, actual)
                || Begin_Terrain_Frame(Screen, false)
                || !Pan_Terrain_Frame({0, 0, Width - 4, Height}, {4, 0, Width - 4, Height})) return false;
            depth.Pan(4, 0, 0xffff);
            alpha.Pan(4, 0, 127);
            previous = CompositeSurface;
            CompositeSurface = static_cast<DSurface*>(TileSurface);
            TileSurface = previous;
            for (int y = 0; y < Height; ++y) {
                auto* line = expected.data() + y * Width;
                std::memmove(line, line + 4, (Width - 4) * sizeof(*line));
                std::fill_n(line + Width - 4, 4, 0xffff0000u | background);
            }
            if (!Require(batch.pending.size() == 1 && batch.pending.front().command.Cropped_RLE()
                    && batch.bytes.size() == bytes + 4 + 2 * 4 * 4, "ordered left cut lost its edge")
                || !copy(CompositeSurface, TileSurface) || !copy(VisibleSurface, CompositeSurface)
                || published.commands.size() != 1) return false;
            const unsigned crop = published.commands.front().Crop_Word();
            auto& pixel = published.bytes[crop + 4 + 2 * 3];
            const unsigned saved = pixel;
            pixel &= 0xffff; // Reject the hidden store. A retained sample must change.
            if (!Require(Readback(device, context, actual) && actual != expected, "lost edge store unnoticed"))
                return false;
            pixel = saved;
            ++published.bytes[crop + 2];
            if (!Require(!Readback(device, context, actual), "out-of-bounds left cut accepted")) return false;
            --published.bytes[crop + 2];
            if (!Readback(device, context, actual) || !Compare(expected, actual)
                || !Read_CPU(*visible, actual, true) || !Compare(expected, actual)
                || !Read_CPU(*TileSurface, actual) || !Compare(expected, actual)
                || !Read_CPU(*CompositeSurface, actual) || !Compare(expected, actual)) return false;
            TileSurface = nullptr;
            CompositeSurface = target.get();
            return true;
        }
        // Original skip of two overshoots by three. Cut inside that remainder,
        // then inside a second transparent run, then through opaque pixels.
        unsigned cut = 0;
        for (int dx : {1, 6, 2}) {
            cut += dx;
            if (Begin_Terrain_Frame(Screen, false) ||
                !Pan_Terrain_Frame({0, 0, Width - dx, Height}, {dx, 0, Width - dx, Height})) return false;
            depth.Pan(dx, 0, 0xffff);
            alpha.Pan(dx, 0, 127);
            auto* previous = CompositeSurface;
            CompositeSurface = static_cast<DSurface*>(TileSurface);
            TileSurface = previous;
            if (!Require(batch.pending.size() == 1 && batch.bytes.size() == bytes,
                    "signed RLE pan replayed or copied pixels")
                || !copy(CompositeSurface, TileSurface) || !copy(VisibleSurface, CompositeSurface)
                || published.commands.size() != 1) return false;
            const auto& row = published.rows[published.commands.front().firstRow];
            if (row.leadSkip != 2 || row.firstColumn != cut || row.depthOffset == SpriteRasterRow::FlatDepth)
                return false;
            for (int y = 0; y < Height; ++y) {
                auto* line = expected.data() + y * Width;
                std::memmove(line, line + dx, (Width - dx) * sizeof(*line));
                std::fill_n(line + Width - dx, dx, 0xffff0000u | background);
            }
            if (!Readback(device, context, actual) || !Compare(expected, actual)) return false;
        }
        const auto& command = published.commands.front();
        auto& row = published.rows[command.firstRow];
        const auto offset = row.depthOffset;
        row.depthOffset = unsigned(published.bytes.size() * sizeof(unsigned)) - command.width;
        if (!Require(!Readback(device, context, actual), "truncated pre-pan Z span accepted")) return false;
        row.depthOffset = offset;
        row.firstColumn = 65535;
        if (!Require(!Readback(device, context, actual), "oversized depth cut accepted")) return false;
        row.firstColumn = cut;
        const bool ok = Read_CPU(*visible, actual, true) && Compare(expected, actual)
            && Read_CPU(*CompositeSurface, actual) && Compare(expected, actual);
        TileSurface = nullptr;
        CompositeSurface = target.get();
        return ok;
    }
};
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    if (!Check_Replay_Selection()) return 1;
    const bool software = !std::strcmp(argv[1], "warp");
    const auto driver = software ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    auto create = [&](UINT flags) {
        return D3D11CreateDevice(nullptr, driver, nullptr, flags, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context);
    };
    HRESULT result = create(D3D11_CREATE_DEVICE_DEBUG);
    if (result == DXGI_ERROR_SDK_COMPONENT_MISSING) result = create(0);
    if (FAILED(result) || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return software ? 1 : 77;

    {
        Fixture<1441> large;
        if (!Require(large.Discard_Replaced_View(), "camera change replayed a retired view")) return 1;
        for (bool self : {false, true}) {
            if (!Require(large.Large_Ordered(*device.Get(), *context.Get(), self),
                    self ? "large shared stream failed" : "large shared depth failed")) return 1;
        }
    }
    for (bool neighbors : {false, true}) {
        Fixture<1441> pan;
        if (!Require(pan.Pan_Depth_Stream(*device.Get(), *context.Get(), neighbors),
                neighbors ? "overlapping ordered pan failed" : "large ordered pan failed")) return 1;
    }
    {
        Fixture<520> chain;
        RLEBlitTransDarkenZReadWrite<unsigned short> halve(HalfMask);
        std::array<unsigned short, 512> palette{};
        palette.fill(160);
        RLEBlitTransXlatAlphaZReadWrite<unsigned short> replace(palette.data(), 2);
        std::array<unsigned short, 256> black{};
        RLEBlitTransLucent50ZReadWrite<unsigned short> blend(black.data(), HalfMask);
        for (bool blocked : {false, true}) {
            if (!Require(chain.Header_Chain(*device.Get(), *context.Get(), halve, blocked)
                    && chain.Header_Chain(*device.Get(), *context.Get(), replace, blocked)
                    && chain.Header_Chain(*device.Get(), *context.Get(), blend, blocked, true),
                    "chained RLE header writes failed")) return 1;
        }
    }
    Fixture<> fixture;
    if (!Require(fixture.Masked_Lights(*device.Get(), *context.Get()), "cropped spotlight replay failed")) return 1;
    std::array<unsigned short, 512> palette;
    for (unsigned i = 0; i < 256; ++i) {
        palette[i] = i * 1979u;
        palette[256 + i] = 0xffffu ^ (i * 1979u);
    }
    if (!Require(fixture.Raw_Effects(*device.Get(), *context.Get(), palette.data()),
            "raw shadow and blend capture failed")) return 1;
    RLEBlitTransLucent25AlphaZReadWarp<unsigned short> lit25(palette.data(), 2, QuarterMask);
    RLEBlitTransLucent50AlphaZReadWarp<unsigned short> lit50(palette.data(), 2, HalfMask);
    RLEBlitTransLucent75AlphaZReadWarp<unsigned short> lit75(palette.data(), 2, QuarterMask);
    RLEBlitTransLucent25ZReadWarp<unsigned short> unlit25(palette.data(), QuarterMask);
    RLEBlitTransLucent50ZReadWarp<unsigned short> unlit50(palette.data(), HalfMask);
    RLEBlitTransLucent75ZReadWarp<unsigned short> unlit75(palette.data(), QuarterMask);
    RLEBlitTransLucent25ZRead<unsigned short> blend25(palette.data(), QuarterMask);
    RLEBlitTransLucent50ZRead<unsigned short> blend50(palette.data(), HalfMask);
    RLEBlitTransLucent75ZRead<unsigned short> blend75(palette.data(), QuarterMask);
    RLEBlitTransLucent50ZReadWrite<unsigned short> write50(palette.data(), HalfMask);
    for (bool self : {false, true}) {
        for (bool overlap : {false, true}) {
            if (!fixture.Shared(*device.Get(), *context.Get(), write50, self, overlap)) {
                std::fprintf(stderr, "Shared RLE failed, self=%d overlap=%d\n", self, overlap);
                return 1;
            }
        }
    }
    if (!Require(fixture.Failed_Lock(write50), "shared RLE lock cleanup failed")) return 1;
    for (bool both : {false, true}) {
        if (!Require(fixture.Shared_Crop(*device.Get(), *context.Get(), write50, both)
            && fixture.Shared_Crop(*device.Get(), *context.Get(), lit50, both),
            "shared RLE four-edge crop failed")) return 1;
    }
    if (!Require(fixture.Invalid_Shared(write50), "out-of-bounds shared input accepted")) return 1;
    struct Case { SceneRasterMode mode; const RLEBlitter* blitter; bool write = false; };
    const Case cases[]{{SceneRasterMode::Warp25, &lit25}, {SceneRasterMode::Warp50, &lit50},
        {SceneRasterMode::Warp75, &lit75}, {SceneRasterMode::Warp25Unlit, &unlit25},
        {SceneRasterMode::Warp50Unlit, &unlit50}, {SceneRasterMode::Warp75Unlit, &unlit75},
        {SceneRasterMode::Blend25, &blend25}, {SceneRasterMode::Blend50, &blend50},
        {SceneRasterMode::Blend75, &blend75}, {SceneRasterMode::Blend50, &write50, true}};
    for (const auto& test : cases) {
        for (const auto delivery : {Delivery::Gpu, Delivery::PendingReplay, Delivery::PublishedReplay,
                 Delivery::NeighborWrite, Delivery::CroppedCopy, Delivery::ContainedCopy, Delivery::WarpFirst,
                 Delivery::ConsecutiveWarp, Delivery::OffsetClip}) {
            if (Is_Blend(test.mode) && (delivery == Delivery::NeighborWrite || delivery == Delivery::CroppedCopy ||
                delivery == Delivery::ContainedCopy)) continue;
            Fixture<>::RleFramePixels expected{}, actual{};
            if (!fixture.Draw(*device.Get(), *context.Get(), *test.blitter, test.mode, delivery, false, expected)
                || !fixture.Draw(*device.Get(), *context.Get(), *test.blitter, test.mode, delivery, true, actual, test.write)
                || !Compare(expected, actual)) {
                std::fprintf(stderr, "Warp mode %u, delivery %d\n", static_cast<unsigned>(test.mode),
                    static_cast<int>(delivery));
                return 1;
            }
        }
    }

    RLEBlitTransXlatAlphaZReadWrite<unsigned short> body(palette.data(), 2);
    RLEBlitTransDarkenZReadWrite<unsigned short> shadow(HalfMask);
    for (const RLEBlitter* test : std::array<const RLEBlitter*, 6>{
             &body, &shadow, &lit25, &unlit75, &blend50, &write50}) {
        if (!Require(fixture.Ordered(*device.Get(), *context.Get(), *test),
                "ordered dual RLE input failed")) return 1;
    }
    std::array<unsigned short, 512> lengths{};
    lengths[2] = lengths[258] = 10;
    RLEBlitTransXlatAlphaZReadWrite<unsigned short> replaceLength(lengths.data(), 2);
    for (bool sameRow : {false, true}) {
        for (bool blocked : {false, true}) {
            if (!Require(fixture.Mutable_Header(*device.Get(), *context.Get(), shadow, sameRow, blocked)
                    && fixture.Mutable_Header(*device.Get(), *context.Get(), replaceLength, sameRow, blocked),
                    "mutable RLE header failed")) return 1;
        }
    }
    if (!Require(fixture.Invalid_Jump(shadow), "mutable RLE header rollback failed")) return 1;
    lengths.fill(10);
    for (bool blocked : {false, true}) {
        if (!Require(fixture.Mutable_Header(*device.Get(), *context.Get(), replaceLength, false, blocked, true),
                "interior palette header failed")) return 1;
    }
    for (bool invalid : {false, true}) {
        if (!Require(fixture.Odd_Headers(*device.Get(), *context.Get(), shadow, invalid),
                "odd RLE header chain or rollback failed")) return 1;
    }
    if (!Require(fixture.Changed_Run(*device.Get(), *context.Get()), "mutable RLE run failed")) return 1;
    for (const RLEBlitter* test : std::array<const RLEBlitter*, 4>{&body, &shadow, &blend25, &write50}) {
        Fixture<> pan;
        if (!Require(pan.Pan(*device.Get(), *context.Get(), *test), "signed RLE terrain pan failed")) return 1;
    }
    {
        Fixture<> pan;
        if (!Require(pan.Pan(*device.Get(), *context.Get(), write50, true), "ordered RLE terrain pan failed")) return 1;
    }
    {
        Fixture<> pan;
        if (!Require(pan.Pan_Stream(*device.Get(), *context.Get()), "ordered top/right pan failed")) return 1;
    }

    ComPtr<ID3D11InfoQueue> debug;
    if (SUCCEEDED(device.As(&debug))) {
        const auto count = debug->GetNumStoredMessages();
        for (UINT64 i = 0; i < count; ++i) {
            SIZE_T size = 0;
            if (FAILED(debug->GetMessage(i, nullptr, &size))) return 1;
            const auto storage = std::make_unique<std::byte[]>(size);
            auto* message = reinterpret_cast<D3D11_MESSAGE*>(storage.get());
            if (FAILED(debug->GetMessage(i, message, &size))) return 1;
            if (message->Severity <= D3D11_MESSAGE_SEVERITY_WARNING) {
                std::fprintf(stderr, "D3D11: %s\n", message->pDescription);
                return 1;
            }
        }
    }
    std::printf("PASS: six RLE Warp and four unlit blends, native GPU, both replays, signed terrain pans, "
        "shared top skip, ordered aliases across dispatches, stale-input controls, chained and odd headers, "
        "cropped cursor carry, rollback, bounds, "
        "lock failures, cropped phases, ordered four-edge pans and 65664 hidden pixels with overlapping draws "
        "(%s, debug %s).\n",
        argv[1], debug ? "on" : "unavailable");
    return 0;
}
