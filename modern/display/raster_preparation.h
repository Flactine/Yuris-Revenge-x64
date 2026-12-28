// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "raster_bins.h"
#include "../task_workers.h"

#include <atomic>
#include <cassert>
#include <cstring>
#include <new>
#include <utility>

namespace YR::Display::RasterBins {

enum class PreparationMode : unsigned { Disabled, DuringUpload, BeforeLogic };

// Written on the presenting thread only. Counts submitted work, not
// elapsed time or successful flips. Workers do not touch diagnostics.
struct StagedCounts {
    std::uint64_t staged{}, ready{}, late{}, changed{};
};
inline thread_local StagedCounts stagedCounts;

inline PreparationMode Mode() noexcept
{
    static const auto mode = [] {
        char value[2]{};
        DWORD_PTR process = 0, system = 0;
        if (GetEnvironmentVariableA("YR_X64_GPU_PREPARE", value, sizeof value) != 1 ||
            (value[0] != '1' && value[0] != '2') || !GetProcessAffinityMask(GetCurrentProcess(), &process, &system)
            || !(process & (process - 1))) return PreparationMode::Disabled;
        return value[0] == '2' ? PreparationMode::BeforeLogic : PreparationMode::DuringUpload;
    }();
    return mode;
}

// A single detached packet for all presenters. No surface, D3D object,
// simulation object, or pointer into a caller's span can reach the worker.
// Two independent users pin the packet. A late result can only be discarded,
// never consumed by a later submission, including after device replacement.
class Preparation;
class PreparationSlot final {
    friend class Preparation;
    friend struct PreparationTest;
    static constexpr unsigned Owner = 1, Worker = 2, Closing = 4;
    static constexpr unsigned MaxCommands = 65536, MaxCells = 65536, MaxRefs = 1u << 20;
    static constexpr auto IgnoreOrder = [](unsigned, Footprint) { return true; };

    std::atomic<unsigned> users{};
    std::atomic<bool> cancel{};
    PTP_WORK work{};
    Grid grid{0, 0};
    std::vector<Footprint> layout;
    std::vector<CommandBin> bins;
    std::vector<std::uint16_t> indices;
    bool complete{};
    unsigned control{};

    static void CALLBACK Compute(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK) noexcept
    {
        auto& slot = *static_cast<PreparationSlot*>(context);
        Workers::Scope scope(slot.control);
        // The owner reserves both outputs before publishing Worker. Even on
        // cancellation the packet stays private until the last user leaves.
        if (slot.users.load(std::memory_order_acquire) == (Owner | Worker)) {
            const auto stopped = [&] { return slot.cancel.load(std::memory_order_relaxed); };
            slot.complete = !stopped() && BuildLayout(slot.grid, std::span<const Footprint>(slot.layout),
                slot.bins, slot.indices, IgnoreOrder, nullptr, stopped);
        }
        slot.users.fetch_and(~Worker, std::memory_order_release);
    }

    bool Acquire(Grid requested, std::size_t commands) noexcept
    {
        if (Workers::Depth || !commands || commands > MaxCommands || !requested.size || requested.size > MaxCells)
            return false;
        unsigned free = 0;
        if (!users.compare_exchange_strong(free, Owner, std::memory_order_acquire)) return false;
        try {
            if (!work) work = Workers::SharedPool().Create(Compute, this, 1);
            if (work) {
                if (commands > layout.capacity()) layout.reserve(std::bit_ceil(unsigned(commands)));
                layout.resize(commands);
                grid = requested;
                return true;
            }
        } catch (const std::bad_alloc&) {}
        users.store(0, std::memory_order_release);
        return false;
    }

public:
    PreparationSlot() = default;
    PreparationSlot(const PreparationSlot&) = delete;
    PreparationSlot& operator=(const PreparationSlot&) = delete;
    ~PreparationSlot() { Drain(); }

    // Only after detaching the window, before destroying the presenter.
    // No rendering or device-loss path waits for a worker, even on failure.
    void Drain() noexcept
    {
        unsigned state = users.load(std::memory_order_acquire);
        do {
            if (state & (Owner | Closing)) return;
        } while (!users.compare_exchange_weak(state, state | Closing, std::memory_order_acq_rel));
        if (work) {
            cancel.store(true, std::memory_order_relaxed);
            Workers::SharedPool().Close(std::exchange(work, nullptr));
        }
        std::vector<Footprint>().swap(layout);
        std::vector<CommandBin>().swap(bins);
        std::vector<std::uint16_t>().swap(indices);
        users.store(0, std::memory_order_release);
    }
};

inline PreparationSlot& SharedPreparation() noexcept
{
    static PreparationSlot slot;
    return slot;
}

inline bool InViewport(const SpriteRasterCommand& c, unsigned width, unsigned height) noexcept
{
    return unsigned(c.x) < width && unsigned(c.y) < height && c.width > 0 && c.height > 0
        && unsigned(c.width) <= width - c.x && unsigned(c.height) <= height - c.y;
}

// Submission-thread state belongs to the raster/device. Cache hits and small
// frames neither wake a worker nor spend the cooldown on a cheap frame.
class PreparationSchedule {
    unsigned misses{}, cooldown{};
public:
    bool Available() const noexcept { return cooldown == 0; }

    bool TryNext() noexcept
    {
        if (!cooldown) return true;
        --cooldown;
        return false;
    }

    void Finish(bool ready) noexcept
    {
        if (ready) misses = 0;
        else if (++misses == 3) {
            misses = 0;
            cooldown = 8;
        }
    }
};

class Preparation final {
    PreparationSlot* slot{};
    unsigned references{};
    unsigned pixelsAcross{}, pixelsDown{};

    void Release() noexcept
    {
        if (auto* packet = std::exchange(slot, nullptr)) {
            packet->cancel.store(true, std::memory_order_relaxed);
            packet->users.fetch_and(~PreparationSlot::Owner, std::memory_order_release);
        }
    }

public:
    enum class Result { Serial, Ready, Late };
    Preparation() = default;
    Preparation(const Preparation&) = delete;
    Preparation& operator=(const Preparation&) = delete;
    ~Preparation() { Release(); }

    // Move the first command walk ahead of row validation on a known
    // cache miss. Only bounded geometry is needed for the detached job.
    // Validation and the device check may still reject this submission.
    bool Start(PreparationSlot& packet, unsigned width, unsigned height,
        std::span<const SpriteRasterCommand> commands) noexcept
    {
        if (slot || width > 16384 || height > 16384 ||
            !packet.Acquire({width, height}, commands.size())) return false;
        const auto decline = [&] {
            packet.users.store(0, std::memory_order_release);
            return false;
        };
        unsigned n = 0;
        auto* next = packet.layout.data();
        for (const auto& c : commands) {
            if (!InViewport(c, width, height)) return decline();
            const auto bounds = Footprint::Of(c);
            *next++ = bounds;
            // At most MaxCells per command, stop before accumulating more.
            n += unsigned(bounds.right - bounds.left) * unsigned(bounds.bottom - bounds.top);
            if (n > PreparationSlot::MaxRefs) return decline();
        }
        if (!n) return decline();
        try {
            if (packet.grid.size > packet.bins.capacity())
                packet.bins.reserve(std::bit_ceil(unsigned(packet.grid.size)));
            if (n > packet.indices.capacity()) packet.indices.reserve(std::bit_ceil(n));
        } catch (const std::bad_alloc&) {
            return decline();
        }
        slot = &packet;
        references = n;
        pixelsAcross = width;
        pixelsDown = height;
        slot->complete = false;
        slot->control = _mm_getcsr();
        slot->cancel.store(false, std::memory_order_relaxed);
        slot->users.store(PreparationSlot::Owner | PreparationSlot::Worker, std::memory_order_release);
        SubmitThreadpoolWork(slot->work);
        return true;
    }

    bool Active() const noexcept { return slot != nullptr; }

    // The worker owns only the detached layout. Move its single owner pin
    // between stages without a release/acquire gap or a second footprint copy.
    bool Take(Preparation& source) noexcept
    {
        if (Active() || !source.Active()) return false;
        slot = std::exchange(source.slot, nullptr);
        references = source.references;
        pixelsAcross = source.pixelsAcross;
        pixelsDown = source.pixelsDown;
        return true;
    }

    void Discard() noexcept { Release(); }
    bool Matches(unsigned width, unsigned height, std::size_t count) const noexcept
    {
        // Equal grid sizes are insufficient for partially covered edge bins.
        return slot && pixelsAcross == width && pixelsDown == height && slot->layout.size() == count;
    }
    const Footprint* Layout() const noexcept { return slot ? slot->layout.data() : nullptr; }

    // Only after full validation and resident cache invalidation. Allocate
    // the serial fallback before any fallible scene restore or GPU upload.
    void PrepareOutputs(std::vector<CommandBin>& bins, std::vector<std::uint16_t>& indices,
        Footprint* record) const
    {
        assert(slot);
        bins.resize(slot->grid.size);
        indices.resize(references);
        if (record) std::memcpy(record, slot->layout.data(), slot->layout.size() * sizeof(Footprint));
    }

    Result Resolve(std::vector<CommandBin>& bins, std::vector<std::uint16_t>& indices) noexcept
    {
        if (!Active()) return Result::Serial;
        const bool ready = slot->users.load(std::memory_order_acquire) == PreparationSlot::Owner &&
            slot->complete;
        if (ready) {
            bins.swap(slot->bins);
            indices.swap(slot->indices);
            // A preceding serial scene may have used much larger buffers.
            if (slot->bins.capacity() > PreparationSlot::MaxCells) std::vector<CommandBin>().swap(slot->bins);
            if (slot->indices.capacity() > PreparationSlot::MaxRefs) std::vector<std::uint16_t>().swap(slot->indices);
        } else {
            slot->cancel.store(true, std::memory_order_relaxed);
            // Same immutable input, disjoint output. Ordered passes are
            // already complete and must not be appended a second time.
            const bool built = BuildLayout(slot->grid, std::span<const Footprint>(slot->layout), bins, indices,
                PreparationSlot::IgnoreOrder, nullptr, [] { return false; });
            assert(built); // Both index limits were checked and the output preallocated.
            (void)built;
        }
        Release();
        return ready ? Result::Ready : Result::Late;
    }
};

} // namespace YR::Display::RasterBins
