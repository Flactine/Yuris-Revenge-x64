// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "abuffer.h"
#include "game/gpu_shroud.h"
#include "game/view_cull.h"
#include "game/frame_cost.h"
#include "display/dx11_shroud_mask.h"
#include "display/gpu_path_trace.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <new>
#include <unordered_map>
#include <utility>
#include <vector>

namespace YR::Display {
namespace {
using Raster::ShroudStamp;
using Raster::ShroudOp;
constexpr unsigned Frames = 47;
constexpr int Tile = BlackTile::Size;
// Limit history between CPU checkpoints, including many small pans or a large
// number of overlapping dirty stamps. A uniform reset drops the chain for free.
constexpr unsigned MaxBatches = 128;
constexpr unsigned MaxStamps = 65536;
constexpr unsigned MaxPixels = 1u << 24;
constexpr unsigned MaxTileLinks = 1u << 19;

// Replaying a requested tile, an aborted capture or a lost device never needs GPU readback.
// The same writer handles the live physical ring and a linear, published scene.
struct Output {
    unsigned short* base;
    unsigned size;
    unsigned first;
    unsigned pitch;

    void Draw(const ShroudStamp& stamp, const Rect& area) const noexcept
    {
        unsigned offset = first + area.Y * pitch + area.X;
        const int sourceX = stamp.source.X + (area.X - stamp.area.X);
        const int sourceY = stamp.source.Y + (area.Y - stamp.area.Y);
        if (offset >= size) offset -= size;
        for (int y = 0; y < area.Height; ++y) {
            unsigned i = offset;
            const auto* src = stamp.pixels.empty() ? nullptr : stamp.pixels.data()
                + static_cast<std::size_t>(sourceY + y) * stamp.stride + sourceX;
            for (int x = 0; x < area.Width; ++x) {
                if (!src) base[i] = 127;
                else if (stamp.op == ShroudOp::Copy) base[i] = src[x];
                else if (stamp.op == ShroudOp::Replace) {
                    if (src[x] != 0xfe) base[i] = src[x];
                } else if (stamp.op == ShroudOp::Darken) {
                    if (src[x] <= 127) base[i] = static_cast<unsigned short>((std::max)(0, base[i] + src[x] - 127));
                } else {
                    const int tx = stamp.tile.X + area.X - stamp.area.X + x;
                    const int ty = stamp.tile.Y + area.Y - stamp.area.Y + y;
                    const int half = 2 * (std::min)(ty, 30 - ty);
                    if (stamp.op == ShroudOp::Light || (tx >= 30 - half && tx < 30 + half)) {
                        base[i] = static_cast<unsigned short>((std::min)(255, base[i] * src[x] / 127));
                    }
                }
                if (++i == size) i = 0;
            }
            offset += pitch;
            if (offset >= size) offset -= size;
        }
    }
};
} // namespace

struct ShroudImage {
    Rect bounds;
    std::shared_ptr<const ShroudImage> previous;
    // A CPU recovery checkpoint breaks the history chain. Recognize a still
    // resident immediate predecessor without keeping that retired chain alive.
    std::weak_ptr<const ShroudImage> checkpointParent;
    Point2D pan{0, 0};
    unsigned first = 0, batches = 1, count = 0, bytes = 0;
    std::vector<unsigned char> seed;
    std::vector<std::vector<unsigned char>> lights;
    std::vector<ShroudStamp> stamps;
    std::array<std::vector<unsigned char>, 2 * Frames> pixels;
};

namespace {
// Traverse only the delta since the last resolved image. For a missed frame,
// cropped publication or device recovery, translate each older batch into the
// surviving overlap. Earlier pixels outside it must never reappear on a reverse pan.
template<class Draw>
bool Visit(const ShroudImage& image, const ShroudImage* stop, Rect clip, Point2D offset, Draw& draw)
{
    if (&image == stop || !clip.Is_Valid()) return true;
    if (image.previous) {
        const auto& b = image.bounds;
        const Rect older = Intersect(clip + image.pan, Rect(0, 0, b.Width, b.Height));
        if (!Visit(*image.previous, stop, older, offset - image.pan, draw)) return false;
    }
    for (auto stamp : image.stamps) {
        const auto area = Intersect(stamp.area, clip);
        if (!area.Is_Valid()) continue;
        stamp.source += area.Top_Left() - stamp.area.Top_Left();
        if (stamp.op == ShroudOp::TileLight) stamp.tile += area.Top_Left() - stamp.area.Top_Left();
        stamp.area = area + offset;
        if (!draw(stamp, image)) return false;
    }
    return true;
}

struct Capture final : Raster::ShroudMaskTarget {
    ABuffer* cleared = nullptr;
    ABuffer* pending = nullptr;
    Output output{};
    std::shared_ptr<ShroudImage> image, spare;
    std::bitset<2 * Frames> used;
    std::array<const unsigned char*, 2 * Frames> originals{};
    struct Slot { unsigned index; int stride; };
    std::unordered_map<const unsigned char*, Slot> lightSlots;
    struct Cell { int first = -1, last = -1; BlackTile coverage; };
    struct Link { const ShroudImage* batch; unsigned stamp; int next; Point2D shift; };
    std::vector<Cell> cells;
    std::vector<Link> links;
    int columns = 0;
    const ShroudImage* indexed = nullptr;
    unsigned indexedCount = 0;
    unsigned anchor = 0;
    bool start = false, seed = false, fresh = true, panOnly = false;

    bool Begin(ABuffer& alpha, const Rect& bounds) noexcept
    {
        start = pending != &alpha || !panOnly;
        panOnly = false;
        if (pending == &alpha) return true;
        if (pending) Flush();
        fresh = true;
        seed = cleared != &alpha;
        const auto address = alpha.Get_Buffer_Offset({0, 0});
        if (!address) return false;
        const auto n = static_cast<unsigned>(bounds.Width * bounds.Height);
        auto* base = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_End()) - n;
        output = {base, n, static_cast<unsigned>(reinterpret_cast<unsigned short*>(address) - base),
            static_cast<unsigned>(bounds.Width)};
        anchor = output.first;
        pending = &alpha;
        return true;
    }

    // Start lazily. A pass without a dirty cell neither extends the chain nor
    // snapshots a CPU plane. Raw CPU writes require one checked byte seed,
    // including literal 0xfe (which is transparent only in a replace stamp).
    bool Open()
    {
        if (!start) return true;
        auto previous = fresh ? nullptr : image;
        std::weak_ptr<const ShroudImage> checkpointParent;
        if (previous && (previous->batches >= MaxBatches || previous->count >= MaxStamps ||
            previous->bytes >= MaxPixels)) {
            Materialize();
            if (!pending) return false;
            checkpointParent = previous;
            previous.reset();
            fresh = seed = true;
        }
        if (!previous) {
            cells.clear();
            links.clear();
            indexed = nullptr;
            anchor = output.first;
            // Keep reusable full-draw storage, never a retired delta chain.
            if (image && image->previous && image.use_count() != 1) image.reset();
            if (image && image.use_count() != 1) image.swap(spare);
            if (!image || image.use_count() != 1) image = std::make_shared<ShroudImage>();
        } else {
            image = std::make_shared<ShroudImage>();
        }
        image->previous = previous;
        image->checkpointParent = std::move(checkpointParent);
        image->pan = {0, 0};
        image->bounds = pending->Get_Bounds();
        // Sprite and terrain planes address screen X directly, even for a
        // left sidebar. Only Y is relative to the tactical top.
        image->bounds.X = 0;
        image->first = output.first;
        image->batches = previous ? previous->batches + 1 : 1;
        image->count = previous ? previous->count : 0;
        image->bytes = previous ? previous->bytes : 0;
        image->stamps.clear();
        image->lights.clear();
        if (!lightSlots.empty()) lightSlots.clear();
        used.reset();
        if (seed) {
            if (output.size > MaxPixels) return false;
            image->seed.resize(output.size);
            const auto copy = [](unsigned char* dest, const unsigned short* src, unsigned count) {
                unsigned high = 0;
                for (unsigned i = 0; i < count; ++i) {
                    high |= src[i];
                    dest[i] = static_cast<unsigned char>(src[i]);
                }
                return high <= 255;
            };
            const unsigned tail = output.size - output.first;
            if (!copy(image->seed.data(), output.base + output.first, tail) ||
                !copy(image->seed.data() + tail, output.base, output.first)) return false;
            const auto& b = image->bounds;
            image->stamps.push_back({{0, 0, b.Width, b.Height}, {0, 0}, b.Width, image->seed,
                Raster::ShroudAsset::Shroud, 0, Raster::ShroudOp::Copy});
            seed = false;
        }
        if (Gpu_Path_Output()) {
            Trace_Gpu_Path("shroud", previous ? "delta" : image->stamps.empty() ? "clear" : "seed",
                image->stamps.size(), image->stamps.empty() ? 0 : output.size);
        }
        fresh = start = false;
        return true;
    }

    bool Record(ShroudStamp stamp)
    {
        const bool light = stamp.op == ShroudOp::Light || stamp.op == ShroudOp::TileLight;
        if (stamp.frame < 0 || (!light && stamp.frame >= static_cast<int>(Frames)) ||
            !Open() || image->count >= 2 * MaxStamps) return false;
        if (light) {
            // Several objects or clipped cells can share the same light frame.
            const auto [slot, added] = lightSlots.try_emplace(stamp.pixels.data(),
                Slot{static_cast<unsigned>(image->lights.size()), stamp.stride});
            const auto index = slot->second.index;
            if (added) {
                if (stamp.pixels.size() > MaxPixels - image->bytes) return false;
                image->lights.emplace_back(stamp.pixels.begin(), stamp.pixels.end());
                image->bytes += static_cast<unsigned>(stamp.pixels.size());
            } else if (slot->second.stride != stamp.stride || stamp.pixels.size() != image->lights[index].size()) {
                return false;
            }
            stamp.frame = index;
            stamp.pixels = image->lights[index];
        } else if (!stamp.pixels.empty()) {
            const auto slot = stamp.frame + (stamp.asset == Raster::ShroudAsset::Fog ? Frames : 0);
            auto& pixels = image->pixels[slot];
            if (!used[slot]) {
                if (stamp.pixels.size() > MaxPixels - image->bytes) return false;
                pixels.assign(stamp.pixels.begin(), stamp.pixels.end());
                image->bytes += static_cast<unsigned>(pixels.size());
                originals[slot] = stamp.pixels.data();
                used.set(slot);
            } else if (originals[slot] != stamp.pixels.data() || pixels.size() != stamp.pixels.size()) {
                // Different sources cannot share an asset/frame slot in one atlas.
                return false;
            }
            stamp.pixels = pixels;
        }
        image->stamps.push_back(stamp);
        ++image->count;
        return true;
    }

    void Stamp(const ShroudStamp& input) noexcept override
    {
        try {
            if (pending && Record(input)) return;
        } catch (const std::bad_alloc&) {}
        Flush();
        output.Draw(input, input.area);
    }

    void Clear_Rect(const Rect& area) noexcept override
    {
        Stamp({area, {0, 0}, 0, {}, Raster::ShroudAsset::Shroud, 0, Raster::ShroudOp::Replace});
    }

    bool Pan(int x, int y)
    {
        if (!pending || fresh) return false;
        start = true;
        if (!Open()) return false;
        image->stamps.reserve(image->stamps.size() + 2);
        const int w = image->bounds.Width, h = image->bounds.Height;
        const int first = static_cast<int>(output.first) + x + y * w;
        image->first = output.first = (first + w * h) % (w * h);
        image->pan = {x, y};
        if (!image->previous) {
            // A checkpoint taken just before this pan still has the old origin.
            auto& base = image->stamps.front();
            base.area = Intersect(base.area, base.area - image->pan);
            base.source = base.area.Top_Left() + image->pan;
        }
        if (x) Clear_Rect({x < 0 ? 0 : w - x, 0, std::abs(x), h});
        if (y) Clear_Rect({x < 0 ? -x : 0, y < 0 ? 0 : h - y, w - std::abs(x), std::abs(y)});
        panOnly = true;
        return true;
    }

    template<class Visit>
    void For_Tiles(const Rect& area, Visit visit)
    {
        for (int y = area.Y / Tile; y <= (area.Y + area.Height - 1) / Tile; ++y) {
            for (int x = area.X / Tile; x <= (area.X + area.Width - 1) / Tile; ++x) {
                visit(cells[y * columns + x], x, y);
            }
        }
    }

    // Logical rows may straddle the ring end. Index them relative to the
    // first batch, so a pan changes only the new stamps and read coordinates.
    template<class Piece>
    void Split(const Rect& area, unsigned first, Piece piece)
    {
        if (first == anchor) return piece(area, Point2D(0, 0));
        const int w = image->bounds.Width, h = image->bounds.Height;
        const int pos = (first + output.size - anchor + area.Y * w + area.X) % output.size;
        const int x = pos % w, y = pos / w;
        const auto column = [&](int left, int top, int width, int sourceX) {
            if (!width) return;
            const int rows = (std::min)(area.Height, h - top);
            const Point2D shift(left - sourceX, top - area.Y);
            piece(Rect(left, top, width, rows), shift);
            if (rows < area.Height) piece(Rect(left, 0, width, area.Height - rows), shift - Point2D(0, h));
        };
        const int width = (std::min)(area.Width, w - x);
        column(x, y, width, area.X);
        column(0, y + 1 == h ? 0 : y + 1, area.Width - width, area.X + width);
    }

    bool Index(const ShroudImage& batch)
    {
        if (indexed != &batch && batch.previous && !Index(*batch.previous)) return false;
        const auto begin = indexed == &batch ? indexedCount : 0;
        for (unsigned i = begin; i < batch.stamps.size(); ++i) {
            // A CPU seed is already present in the physical ring.
            if (batch.stamps[i].op == Raster::ShroudOp::Copy) continue;
            const auto& area = batch.stamps[i].area;
            // At most two extra boundary tiles per axis after splitting a
            // wrapped rectangle. Avoid growing the index on pathological overlap.
            if ((area.Width / Tile + 3) * (area.Height / Tile + 3) > MaxTileLinks - links.size()) return false;
            Split(area, batch.first, [&](Rect part, Point2D shift) {
                For_Tiles(part, [&](Cell& cell, int, int) {
                    const int index = static_cast<int>(links.size());
                    links.push_back({&batch, i, -1, shift});
                    if (cell.first == -1) cell.first = index;
                    else links[cell.last].next = index;
                    cell.last = index;
                });
            });
        }
        indexed = &batch;
        indexedCount = static_cast<unsigned>(batch.stamps.size());
        return true;
    }

    void Restore() noexcept
    {
        // Allocation failure may leave an incomplete index with some tiles
        // already consumed. Reconstruct from the immutable base exactly once.
        std::fill_n(output.base, output.size, 127);
        auto draw = [&](const ShroudStamp& stamp, const ShroudImage&) {
            output.Draw(stamp, stamp.area);
            return true;
        };
        Visit(*image, nullptr, {0, 0, image->bounds.Width, image->bounds.Height}, {0, 0}, draw);
    }

    // A visibility query can stop resolving as soon as one tile is mixed.
    // Ordinary CPU reads always resolve the entire requested rectangle.
    template<bool CheckBlack = false>
    bool Read(const Rect& area) noexcept
    {
        if (fresh) return false;
        if (indexed != image.get() || indexedCount != image->stamps.size()) {
            bool ready = false;
            try {
                if (cells.empty()) {
                    columns = (image->bounds.Width + Tile - 1) / Tile;
                    cells.resize(columns * ((image->bounds.Height + Tile - 1) / Tile));
                }
                ready = Index(*image);
            } catch (const std::bad_alloc&) {}
            if (!ready) {
                Restore();
                pending = nullptr;
                return false;
            }
        }
        bool black = true;
        Split(area, output.first, [&](Rect part, Point2D) {
            For_Tiles(part, [&](Cell& cell, int x, int y) {
                if constexpr (CheckBlack) {
                    if (!black) return;
                } else if (cell.first == -1) return;
                const auto& b = image->bounds;
                const Rect tile(x * Tile, y * Tile, (std::min)(Tile, b.Width - x * Tile),
                    (std::min)(Tile, b.Height - y * Tile));
                if (cell.first != -1) {
                    cell.coverage.Invalidate();
                    for (int i = cell.first; i != -1; i = links[i].next) {
                        const auto& link = links[i];
                        const auto& stamp = link.batch->stamps[link.stamp];
                        auto out = output;
                        out.first = link.batch->first;
                        out.Draw(stamp, Intersect(stamp.area, tile - link.shift));
                    }
                    cell.first = -1;
                }
                if constexpr (CheckBlack) {
                    black = cell.coverage.Test(output.base, output.size, output.pitch, anchor,
                        tile.X, tile.Y, tile.Width, tile.Height);
                }
            });
        });
        return black;
    }

    void Materialize() noexcept
    {
        if (fresh) return;
        const Rect all(0, 0, image->bounds.Width, image->bounds.Height);
        if (cells.empty()) {
            auto draw = [&](const ShroudStamp& stamp, const ShroudImage&) {
                if (stamp.op != Raster::ShroudOp::Copy) output.Draw(stamp, stamp.area);
                return true;
            };
            Visit(*image, nullptr, all, {0, 0}, draw);
        } else {
            Read(all);
        }
    }

    void Flush() noexcept
    {
        if (pending && !fresh && Gpu_Path_Output()) {
            const GpuReplayAccess access{"Shroud.Flush", 0, 0, image->bounds.Width, image->bounds.Height};
            Trace_Gpu_Path("shroud", "flush", image->count, 0, 0, &access);
        }
        if (pending) Materialize();
        pending = nullptr;
    }
};

thread_local Capture capture;
} // namespace

void Shroud_Reset(ABuffer& alpha, bool uniform) noexcept
{
    if (capture.pending == &alpha) capture.pending = nullptr;
    capture.cleared = uniform ? &alpha : nullptr;
}

bool Shroud_Pan(ABuffer& alpha, int x, int y) noexcept
{
    if (capture.pending != &alpha) return false;
    try {
        return capture.Pan(x, y);
    } catch (const std::bad_alloc&) { return false; }
}

void Shroud_Flush(ABuffer& alpha) noexcept
{
    if (capture.cleared == &alpha) capture.cleared = nullptr;
    if (capture.pending == &alpha) capture.Flush();
}

std::optional<Raster::ShroudMaskScope> Capture_Shroud(ABuffer* alpha, const Rect& viewport, bool eligible) noexcept
{
    if (!alpha || alpha != AlphaBuffer || !eligible || !Shroud_Frame_Ready()) return {};
    const auto& bounds = alpha->Get_Bounds();
    if (!bounds.Is_Valid() || bounds.X < 0 || bounds.Y < 0 || !viewport.Is_Valid() ||
        viewport.X < bounds.X || viewport.X - bounds.X > bounds.Width - viewport.Width ||
        viewport.Y != bounds.Y || viewport.Height > bounds.Height) return {};
    if (!capture.Begin(*alpha, bounds)) return {};
    return std::optional<Raster::ShroudMaskScope>(std::in_place, *alpha, capture);
}

bool Shroud_Deferred() noexcept
{
    return capture.pending && !capture.fresh;
}

RasterBufferAddress Shroud_Offset(ABuffer& alpha, Point2D origin, int width, int height, bool deferred) noexcept
{
    if (capture.pending == &alpha && !capture.fresh) {
        const auto& bounds = capture.image->bounds;
        if (origin.X >= 0 && origin.Y >= 0 && width > 0 && height > 0 &&
            origin.X <= bounds.Width - width && origin.Y <= bounds.Height - height) {
            if (!deferred) capture.Read({origin.X, origin.Y, width, height});
            const auto& ring = capture.output;
            unsigned i = ring.first + origin.Y * ring.pitch + origin.X;
            if (i >= ring.size) i -= ring.size;
            return reinterpret_cast<RasterBufferAddress>(ring.base + i);
        }
    }
    return alpha.Get_Buffer_Offset(origin);
}

bool Fully_Shrouded(const Rect& screen) noexcept
{
    if (!ShroudCullScope::world || !Shroud_Deferred() || capture.pending != AlphaBuffer) return false;
    const auto& bounds = capture.image->bounds;
    if (!screen.Is_Valid() || screen.X < 0 || screen.Y < bounds.Y ||
        screen.X > bounds.Width - screen.Width || screen.Y - bounds.Y > bounds.Height - screen.Height) return false;

    const auto area = screen - bounds.Top_Left();
    // Resolve just the touched physical tiles. Never stall for a GPU readback.
    FrameCost::Add(FrameCost::ShroudChecks);
    const bool hidden = capture.Read<true>(area);
    if (hidden) FrameCost::Add(FrameCost::ShroudCulls);
    return hidden;
}

void Shroud_Read(const Rect& screen) noexcept
{
    if (!Shroud_Deferred()) return;
    const auto& bounds = capture.image->bounds;
    auto area = Intersect(screen, bounds);
    if (area.Is_Valid()) {
        area.Y -= bounds.Y;
        capture.Read(area);
    }
}

PublishedShroud::PublishedShroud() = default;
PublishedShroud::~PublishedShroud() = default;
PublishedShroud::PublishedShroud(PublishedShroud&&) noexcept = default;
PublishedShroud& PublishedShroud::operator=(PublishedShroud&&) noexcept = default;

void PublishedShroud::Lend_To(PublishedShroud& consumer) noexcept
{
    if (&consumer == this) return;
    // This handoff and any retirement of a previous consumer cache belong
    // to the device owner, never to the CPU preparation worker.
    consumer.Reset();
    consumer.snapshot = snapshot;
    consumer.deviceEpoch = deviceEpoch;
    consumer.mask = std::move(mask);
    consumer.owner = std::exchange(owner, nullptr);
    consumer.maskWidth = std::exchange(maskWidth, 0);
    consumer.maskHeight = std::exchange(maskHeight, 0);
    consumer.rendered = std::move(rendered);
}

void PublishedShroud::Restore_From(PublishedShroud& consumer) noexcept
{
    if (&consumer == this) return;
    // Release_Device also invalidates a loan when the CPU picture survives
    // device recovery. Never replace a cache produced during the loan.
    if (Same_Loan(consumer) && !mask && !owner && !rendered) {
        mask = std::move(consumer.mask);
        owner = std::exchange(consumer.owner, nullptr);
        maskWidth = std::exchange(consumer.maskWidth, 0);
        maskHeight = std::exchange(consumer.maskHeight, 0);
        rendered = std::move(consumer.rendered);
    }
    consumer.Reset();
}

bool PublishedShroud::Capture(const Rect& plane, const Rect& mapped) noexcept
{
    snapshot.image.reset();
    if (!Shroud_Deferred()) return false;
    const auto& bounds = capture.image->bounds;
    if (!plane.Is_Valid() || plane.X < 0 || plane.Y < bounds.Y ||
        plane.X > bounds.Width - plane.Width || plane.Y - bounds.Y > bounds.Height - plane.Height ||
        mapped.X < 0 || mapped.Y < 0 || mapped.Width != plane.Width || mapped.Height != plane.Height) {
        capture.Flush();
        return false;
    }
    const auto local = plane - bounds.Top_Left();
    if (snapshot.source != local || snapshot.origin.X != mapped.X || snapshot.origin.Y != mapped.Y) rendered.reset();
    snapshot.image = capture.image;
    snapshot.source = local;
    snapshot.origin = mapped.Top_Left();
    capture.start = true;
    capture.panOnly = false;
    return true;
}

void PublishedShroud::Reset() noexcept
{
    snapshot.image.reset();
    Release_Device();
}

void PublishedShroud::Replay(std::span<unsigned short> alpha, unsigned width) const noexcept
{
    if (!snapshot.image || !width || static_cast<unsigned>(snapshot.origin.X) + snapshot.source.Width > width ||
        static_cast<unsigned>(snapshot.origin.Y) + snapshot.source.Height > alpha.size() / width) return;
    std::fill(alpha.begin(), alpha.end(), 127);
    const Output out{alpha.data(), static_cast<unsigned>(alpha.size()), 0, width};
    auto draw = [&](const ShroudStamp& stamp, const ShroudImage&) {
        out.Draw(stamp, stamp.area);
        return true;
    };
    Visit(*snapshot.image, nullptr, snapshot.source, snapshot.origin - snapshot.source.Top_Left(), draw);
}

ID3D11ShaderResourceView* PublishedShroud::Resolve(ID3D11Device& device, ID3D11DeviceContext& context,
    unsigned width, unsigned height) noexcept
{
    if (!snapshot.image || static_cast<unsigned>(snapshot.origin.X) + snapshot.source.Width > width ||
        static_cast<unsigned>(snapshot.origin.Y) + snapshot.source.Height > height) return nullptr;
    if (!mask || owner != &device || maskWidth != width || maskHeight != height) {
        try {
            mask = std::make_unique<Dx11ShroudMask>();
        } catch (const std::bad_alloc&) { return nullptr; }
        if (FAILED(mask->Initialize(device, context, width, height))) {
            mask.reset();
            return nullptr;
        }
        owner = &device;
        maskWidth = width;
        maskHeight = height;
        rendered.reset();
    } else if (rendered == snapshot.image) {
        return mask->View();
    }
    const auto& b = snapshot.image->bounds;
    const bool checkpoint = rendered && !snapshot.image->previous && snapshot.image->checkpointParent.lock() == rendered;
    bool reuse = checkpoint || (rendered && snapshot.image->previous == rendered);
    if (reuse && (snapshot.image->pan.X || snapshot.image->pan.Y)) {
        // A cropped scene has no pixels just outside its window. Rebuild the
        // visible subset from the retained commands in that case.
        const Rect all(0, 0, b.Width, b.Height);
        const auto keep = Intersect(all, all + snapshot.image->pan) + snapshot.origin;
        reuse = snapshot.source == all && SUCCEEDED(mask->Move(keep, keep.Top_Left() - snapshot.image->pan));
    }
    if (!reuse) mask->Fill();
    const ShroudImage* batch = nullptr;
    auto draw = [&](const ShroudStamp& stamp, const ShroudImage& current) {
        // The CPU seed remains authoritative for replay and device recovery.
        // After a successful GPU move the overlap already contains that seed.
        if (reuse && checkpoint && stamp.op == ShroudOp::Copy && stamp.pixels.data() == current.seed.data())
            return true;
        // Distinct batches may contain different bytes in the same atlas slot.
        if (batch && batch != &current && FAILED(mask->Apply())) return false;
        batch = &current;
        if (stamp.pixels.empty()) mask->Clear_Rect(stamp.area);
        else mask->Stamp(stamp);
        // The software seed has its own budget. A large plane can use the
        // entire byte atlas, so submit it separately if the next frames need it.
        if (stamp.op == ShroudOp::Copy && current.bytes > MaxPixels - stamp.pixels.size()) {
            return SUCCEEDED(mask->Apply());
        }
        return true;
    };
    if (!Visit(*snapshot.image, reuse ? rendered.get() : nullptr, snapshot.source, snapshot.origin - snapshot.source.Top_Left(), draw) ||
        FAILED(mask->Apply())) {
        mask.reset();
        return nullptr;
    }
    rendered = snapshot.image;
    return mask->View();
}

} // namespace YR::Display
