// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ares_pcx_colors.h"
#include "bsurface.h"
#include "display/scene_color.h"
#include <cstring>
#include <map>
#include <limits>
#include <memory>
#include <vector>

namespace AresUI::PcxDetail {
struct Snapshot {
    int width, height;
    bool sealed = false;
    std::vector<YR::Display::BGRA8> colors;
    std::vector<unsigned short> native;
    Snapshot(int w, int h) : width(w), height(h), colors(std::size_t(w) * h), native(std::size_t(w) * h) {}
};
struct Registry {
    // Weak entries never keep an image or its source palette alive. Owner
    // construction/destruction maintains the index, without cache scans.
    std::map<const Surface*, std::weak_ptr<Snapshot>> owners;
    std::size_t bytes = 0;
    static constexpr std::size_t Limit = 32u * 1024 * 1024;
    static constexpr std::size_t PageLimit = 64u * 1024 * 1024;
};
inline std::shared_ptr<Registry>& Sources()
{
    static std::shared_ptr<Registry> value;
    return value;
}
class PictureOwner final : public BSurface {
    // Each owner keeps the registry alive through static cache teardown.
    std::shared_ptr<Registry> registry;
    std::shared_ptr<Snapshot> snapshot;
    std::size_t bytes;

  public:
    PictureOwner(int w, int h, std::shared_ptr<Registry> r)
        : BSurface(w, h, 2), registry(std::move(r)), snapshot(std::make_shared<Snapshot>(w, h)),
          bytes(std::size_t(w) * h * (sizeof(YR::Display::BGRA8) + sizeof(unsigned short)))
    {
        registry->owners.emplace(this, snapshot);
        registry->bytes += bytes;
    }
    ~PictureOwner() override
    {
        registry->owners.erase(this);
        registry->bytes -= bytes;
    }
    Snapshot* Source() const { return snapshot.get(); }
};
inline std::unique_ptr<BSurface> Create(int w, int h, Snapshot*& snapshot, bool page = false)
{
    snapshot = nullptr;
    // The ordinary 565 decoder performs no registry lookup, allocations or
    // extra pixel work. Loading artwork can use the original 8192 edge
    // limit while sharing a bounded owner registry with the smaller icons.
    const int edge = page ? 8192 : 512;
    if (YR::Display::requestRgb888 && w > 0 && h > 0 && w <= edge && h <= edge) {
        try {
            auto& index = Sources();
            if (!index) index = std::make_shared<Registry>();
            auto registry = index;
            const auto bytes = std::size_t(w) * h * (sizeof(YR::Display::BGRA8) + sizeof(unsigned short));
            const auto budget = page ? Registry::PageLimit : Registry::Limit;
            if (registry->bytes <= budget && bytes <= budget - registry->bytes) {
                auto image = std::make_unique<PictureOwner>(w, h, std::move(registry));
                snapshot = image->Source();
                return image;
            }
        } catch (const std::bad_alloc&) { /* Optional source only; original decoder remains available. */
        }
    }
    return std::make_unique<BSurface>(w, h, 2);
}
inline std::shared_ptr<Snapshot> Find(const Surface& owner)
{
    if (!YR::Display::requestRgb888) return {};
    const auto registry = Sources();
    if (!registry) return {};
    const auto found = registry->owners.find(&owner);
    return found == registry->owners.end() ? std::shared_ptr<Snapshot>{} : found->second.lock();
}
inline PictureColorsView Borrow(const Surface& owner, const Rect& source, const void* current, std::size_t pitch)
{
    if (!YR::Display::requestRgb888 || !current || source.X < 0 || source.Y < 0 || source.Width <= 0 ||
        source.Height <= 0 || pitch < std::size_t(source.Width) * 2)
        return {};
    const auto snapshot = Find(owner);
    if (!snapshot || !snapshot->sealed || source.X > snapshot->width - source.Width ||
        source.Y > snapshot->height - source.Height ||
        pitch > std::size_t((std::numeric_limits<std::ptrdiff_t>::max)()) / std::size_t(source.Height))
        return {};
    const auto* pixels = static_cast<const unsigned char*>(current);
    // Verify only rows about to be sampled. PictureOwner keeps the sealed
    // snapshot alive until unlock, so the queue can copy directly from it.
    const auto first = std::size_t(source.Y) * snapshot->width + source.X;
    for (int y = 0; y < source.Height; ++y) {
        const auto at = first + std::size_t(y) * snapshot->width;
        if (std::memcmp(snapshot->native.data() + at, pixels + std::size_t(y) * pitch, std::size_t(source.Width) * 2))
            return {};
    }
    return {snapshot->colors.data() + first, unsigned(snapshot->width)};
}
} // namespace AresUI::PcxDetail
