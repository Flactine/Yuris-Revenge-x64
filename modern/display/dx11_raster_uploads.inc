// SPDX-License-Identifier: GPL-3.0-or-later
// Included after TerrainInput in dx11_sprite_raster.cpp. Only the immediate
// context owns these buffers. The second set is never a second queued frame.

#ifndef YR_MODERN_BUILD
thread_local HRESULT (*uploadReadyCheck)(unsigned slot) noexcept = nullptr;
#endif

bool RotateUploads() noexcept
{
#if defined(YR_MODERN_BUILD) && !defined(YR_ZEP_BENCHMARK)
    // Queue pressure alone did not predict a speedup in actual combat.
    // Keep the second buffer set exclusive to benchmarks.
    return false;
#else
#ifndef YR_MODERN_BUILD
    if (uploadReadyCheck) return true;
#endif
    static const bool enabled = [] {
        char option[2]{};
        return GetEnvironmentVariableA("YR_X64_UPLOAD_ROTATE", option, sizeof option) == 1 && option[0] == '1';
    }();
    return enabled;
#endif
}

// The terrain prefix survives growth. The foreground proof does not.
// Both formats use 32-bit entries, but they have independent allocation,
// publication and device lifetimes (including RGB888 budget fallback).
struct TableInput : TerrainInput {
    std::uint64_t snapshot{};
    unsigned entries{};

    bool Reserve(ID3D11Device& device, ID3D11DeviceContext& context, UINT count, std::uint64_t stream)
    {
        if (count > capacity) snapshot = 0;
        return TerrainInput::Reserve(device, context, count, sizeof(unsigned), stream);
    }

    void Remember(const TerrainStreamPrefix& stream) noexcept
    {
        snapshot = stream.tableSnapshotId;
        entries = stream.snapshotTables;
    }

    template<class T>
    std::size_t Upload(ID3D11DeviceContext& context, std::span<const T> values, const TerrainStreamPrefix& stream)
    {
        static_assert(sizeof(T) == sizeof(unsigned));
        const auto same = snapshot && snapshot == stream.tableSnapshotId && entries == stream.snapshotTables &&
            entries <= values.size();
        const auto uploaded = TerrainInput::Upload(context, values, stream.id,
            (std::min)(stream.tables, static_cast<unsigned>(values.size())), same ? entries : 0u);
        Remember(stream);
        return uploaded;
    }
};

// Each stream has its own immutable prefix. In particular a row snapshot
// from the other set must never make a stale foreground look up to date.
struct RasterStreams {
    TerrainInput commands, rows, bytes;
    TableInput tables;
    std::uint64_t rowSnapshotId{};
    unsigned snapshotRows{};
    ComPtr<ID3D11Query> completed;

    std::size_t Capacity() const noexcept
    {
        return commands.capacity * sizeof(SpriteRasterCommand) + rows.capacity * sizeof(SpriteRasterRow)
            + (std::size_t(bytes.capacity) + tables.capacity) * sizeof(unsigned);
    }

    std::size_t Required(const SpriteRasterInput& input) const noexcept
    {
        const auto size = [](const TerrainInput& b, auto values) {
            constexpr auto stride = sizeof(typename decltype(values)::element_type);
            return stride * NextCapacity(b.capacity, static_cast<UINT>(values.size()), UINT_MAX / stride);
        };
        return size(commands, input.commands) + size(rows, input.rows) +
            size(bytes, input.bytes) + size(tables, input.tables);
    }

    bool Reserve(ID3D11Device& device, ID3D11DeviceContext& context, const SpriteRasterInput& input)
    {
        const auto& stream = input.planes.terrain;
        // Growth keeps only the terrain. Lose the foreground proof even if
        // the next allocation or projection fails before the first upload.
        if (input.rows.size() > rows.capacity) rowSnapshotId = 0;
        return commands.Reserve(device, context, static_cast<UINT>(input.commands.size()),
                sizeof(SpriteRasterCommand), stream.commandId)
            && rows.Reserve(device, context, static_cast<UINT>(input.rows.size()), sizeof(SpriteRasterRow), stream.id)
            && bytes.Reserve(device, context, static_cast<UINT>(input.bytes.size()), sizeof(unsigned), stream.id, true)
            && tables.Reserve(device, context, static_cast<UINT>(input.tables.size()), stream.id);
    }

    HRESULT Poll(ID3D11DeviceContext& context, [[maybe_unused]] unsigned slot) const noexcept
    {
        if (!completed) return S_OK;
#ifndef YR_MODERN_BUILD
        if (uploadReadyCheck) return uploadReadyCheck(slot);
#endif
        return context.GetData(completed.Get(), nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH);
    }
};

struct RasterUploads {
    static constexpr std::size_t SpareLimit = 8u * 1024 * 1024;
    RasterStreams primary;
    std::unique_ptr<RasterStreams> spare;
    std::uint64_t scenario{};
    unsigned width{}, height{};
    bool second{}, failed{}, mark{};

    RasterStreams& Active() noexcept { return second ? *spare : primary; }

    void DiscardSpare() noexcept
    {
        spare.reset();
        second = false;
    }

    bool Reserve(ID3D11Device& device, ID3D11DeviceContext& context, const SpriteRasterInput& input)
    {
        const bool rotate = RotateUploads() && input.planes.color;
        auto* trace = RasterUploadTrace::Current();
        mark = !failed && (rotate || trace);
        if (!mark) {
            if (spare) DiscardSpare();
            if (primary.completed) primary.completed.Reset();
            return primary.Reserve(device, context, input);
        }

        const auto current = renderScenario.load(std::memory_order_acquire);
        if (width != input.width || height != input.height || current != scenario) {
            DiscardSpare();
            primary.completed.Reset();
            // A trace must not change the normal stream retention policy.
            if (rotate) {
                primary.rowSnapshotId = primary.tables.snapshot = 0;
                primary.commands.id = primary.rows.id = primary.bytes.id = primary.tables.id = 0;
            }
            width = input.width;
            height = input.height;
            scenario = current;
        }

        // Probe once, and only probe the other set when the last one is
        // pending. S_FALSE never triggers a wait, Flush or a retry loop.
        LARGE_INTEGER begin{}, end{};
        if (trace) QueryPerformanceCounter(&begin);
        const bool initial = !Active().completed;
        const HRESULT previous = Active().Poll(context, second);
        const bool checkOther = rotate && previous == S_FALSE;
        const HRESULT other = checkOther && spare ? (second ? primary : *spare).Poll(context, !second) : S_OK;
        if (trace) {
            QueryPerformanceCounter(&end);
            trace->probeTicks += end.QuadPart - begin.QuadPart;
            trace->prior = initial ? "new" : previous == S_OK ? "ready" : previous == S_FALSE ? "pending" : "unknown";
        }
        const char* selection = rotate ? "reuse" : "observe";
        if (FAILED(previous) || FAILED(other)) {
            failed = true;
            mark = false;
            DiscardSpare();
            primary.completed.Reset();
            selection = "query_failed";
        } else if (!rotate) {
            DiscardSpare();
        } else if (checkOther) {
            if (other == S_OK) {
                second = !second;
                selection = "switch";
            } else {
                second = false;
                selection = "both_pending";
            }
        }

        if (second) {
            const auto needed = spare ? spare->Required(input) :
                input.commands.size_bytes() + input.rows.size_bytes() + input.bytes.size_bytes() + input.tables.size_bytes();
            if (needed > SpareLimit) {
                DiscardSpare();
                selection = "budget";
            } else {
                if (!spare) spare.reset(new (std::nothrow) RasterStreams);
                if (!spare || !spare->Reserve(device, context, input)) {
                    // Optional storage may not turn a valid draw into a fallback.
                    DiscardSpare();
                    failed = true;
                    mark = false;
                    selection = "allocation";
                }
            }
        }
        if (!second && !primary.Reserve(device, context, input)) {
            if (!spare) return false;
            DiscardSpare();
            failed = true;
            mark = false;
            selection = "allocation";
            if (!primary.Reserve(device, context, input)) return false;
        }
        if (trace) {
            trace->selection = selection;
            trace->slot = second;
            trace->spareBytes = spare ? spare->Capacity() : 0;
        }
        return true;
    }

    void Submitted(ID3D11Device& device, ID3D11DeviceContext& context) noexcept
    {
        if (!mark) return;
        auto& event = Active().completed;
        if (!event) {
            const D3D11_QUERY_DESC desc{D3D11_QUERY_EVENT};
            if (FAILED(device.CreateQuery(&desc, event.GetAddressOf()))) {
                if (auto* trace = RasterUploadTrace::Current()) trace->selection = "query_failed";
                failed = true;
                DiscardSpare();
                primary.completed.Reset();
                return;
            }
        }
        context.End(event.Get());
    }
};
