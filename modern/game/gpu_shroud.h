// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display/dx11_sprite_raster.h"
#include "display/dx11_shroud_mask.h"
#include "shroud_blit.h"
#include "raster_buffer_address.h"

#include <optional>
#include <cstdint>

class Tactical;

namespace YR::Display {

// The live ring may retain deferred writes across background and pan passes.
bool Shroud_Frame_Ready() noexcept;
void Shroud_Reset(ABuffer& alpha, bool uniform) noexcept;
void Shroud_Flush(ABuffer& alpha) noexcept;
bool Shroud_Pan(ABuffer& alpha, int x, int y) noexcept;
std::optional<Raster::ShroudMaskScope> Capture_Shroud(ABuffer* alpha, const Rect& viewport, bool eligible = true) noexcept;
void Capture_Lit_Shroud(Tactical& tactical, Raster::ShroudMaskTarget& target,
    const Rect& clip, const Point2D* cell = nullptr);

// Callers passing deferred=true queue a draw, or resolve the same rectangle before its CPU fallback.
RasterBufferAddress Shroud_Offset(ABuffer& alpha, Point2D origin, int width, int height, bool deferred) noexcept;
void Shroud_Read(const Rect& screen) noexcept;
bool Shroud_Deferred() noexcept;
// Only returns true for complete, black coverage in the live tactical ring.
bool Fully_Shrouded(const Rect& screen) noexcept;

struct ShroudImage;

// Immutable CPU ownership and placement, independent of a device cache.
struct ShroudSnapshot {
    std::shared_ptr<const ShroudImage> image;
    Rect source{0, 0, 0, 0};
    Point2D origin{0, 0};

    bool Matches(const ShroudSnapshot& other) const noexcept
    {
        return image == other.image && source == other.source &&
            origin.X == other.origin.X && origin.Y == other.origin.Y;
    }
};

// The presenter uses this copy under the scene mutex or as exclusive
// owner of the sealed draw stream, never concurrently with its publisher.
// Neither the SHP assets nor the live ABuffer are borrowed by the snapshot.
class PublishedShroud final : public NativeAlphaSource {
public:
    PublishedShroud();
    ~PublishedShroud();
    PublishedShroud(PublishedShroud&&) noexcept;
    PublishedShroud& operator=(PublishedShroud&&) noexcept;
    bool Capture(const Rect& source, const Rect& mapped) noexcept;
    // Call on the device owner thread under the publication handoff. The
    // producer keeps its CPU snapshot; only the consumer owns the GPU cache.
    void Lend_To(PublishedShroud& consumer) noexcept;
    void Restore_From(PublishedShroud& consumer) noexcept;
    bool Same_Loan(const PublishedShroud& consumer) const noexcept
    {
        return deviceEpoch == consumer.deviceEpoch && snapshot.Matches(consumer.snapshot);
    }
    void Reset() noexcept;
    void Release_Device() noexcept
    {
        ++deviceEpoch;
        mask.reset();
        owner = nullptr;
        rendered.reset();
    }
    NativeAlphaSource* Source() noexcept { return snapshot.image ? this : nullptr; }
    void Replay(std::span<unsigned short> alpha, unsigned width) const noexcept;
    ID3D11ShaderResourceView* Resolve(ID3D11Device& device, ID3D11DeviceContext& context,
        unsigned width, unsigned height) noexcept override;

private:
    ShroudSnapshot snapshot;
    std::uint64_t deviceEpoch{};
    std::unique_ptr<Dx11ShroudMask> mask;
    ID3D11Device* owner = nullptr;
    unsigned maskWidth = 0;
    unsigned maskHeight = 0;
    std::shared_ptr<const ShroudImage> rendered;
};

} // namespace YR::Display
