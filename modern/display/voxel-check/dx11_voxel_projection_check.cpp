// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_sprite_raster.h"
#include "dx11_voxel_raster.h"
#include "voxel_pose.h"
#include "voxel_bake_check.h"
#include "voxel_raster.h"

#include <d3d11.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <vector>

#include "always.h"
#include "voxlib.h"

extern "C" {
short VoxelPixelDeltaTable[VOXEL_BITMAP_WIDTH][2];
unsigned char VoxelNormalTranslateTable[VOXEL_PALETTE_SIZE];
unsigned char VoxelPaletteTranslateTable[MAX_PALETTE_LOOKUP_ENTRIES][VOXEL_PALETTE_SIZE];
unsigned char VoxelDrawBuffer[VOXEL_BITMAP_WIDTH * VOXEL_BITMAP_HEIGHT];
}

namespace {

using Microsoft::WRL::ComPtr;
using YR::Display::Dx11SpriteRaster;
using YR::Display::Dx11VoxelRaster;
using YR::Display::SceneRasterMode;
using YR::Display::SpriteRasterCommand;
using YR::Display::SpriteRasterInput;
using YR::Display::SpriteRasterRow;
using YR::Display::VoxelProjectionInput;
using Output = std::array<std::uint8_t, Dx11VoxelRaster::Pixels>;

constexpr std::uint32_t FixedXY(unsigned x, unsigned y)
{
    return ((y & 0xffff) << 16) | (x & 0xffff);
}

struct Fixture {
    Fixture(unsigned xCount, unsigned yCount, unsigned zCount, bool reverse, bool lighting)
    {
        const unsigned columns = xCount * yCount;
        // Deliberately unaligned tables exercise raw little-endian loads.
        input.startTable = 1;
        input.endTable = input.startTable + columns * 4 + 1;
        input.columnData = input.endTable + columns * 4 + 1;
        data.resize(input.columnData, 0xff);
        input.xCount = xCount;
        input.yCount = yCount;
        input.zCount = zCount;
        input.startIndex = 0;
        input.strideX = 1;
        input.strideY = xCount;
        input.reverse = reverse;
        input.lighting = lighting;
        input.origin = FixedXY(0xfe80, 0x18ff);
        input.stepX = FixedXY(0x0030, 0xfffe);
        input.stepY = FixedXY(0xfe80, 0x0100);
        input.stepZ = FixedXY(0x0180, 0x00e0);
    }

    void AddColumn(unsigned index, std::initializer_list<std::uint8_t> spans)
    {
        const auto begin = static_cast<std::int32_t>(data.size() - input.columnData);
        data.insert(data.end(), spans);
        const auto end = static_cast<std::int32_t>(data.size() - input.columnData - 1);
        std::memcpy(data.data() + input.startTable + 4 * index, &begin, 4);
        std::memcpy(data.data() + input.endTable + 4 * index, &end, 4);
    }

    VoxelProjectionInput View()
    {
        input.bytes = data;
        input.normalShades = VoxelNormalTranslateTable;
        input.palette = {reinterpret_cast<const std::uint8_t*>(&VoxelPaletteTranslateTable), sizeof(VoxelPaletteTranslateTable)};
        return input;
    }

    Output Software() const
    {
        const auto toXY = [](unsigned xy) {
            return Vector3i16{static_cast<unsigned short>(xy), static_cast<unsigned short>(xy >> 16), 0};
        };
        VoxelFuncArgumentStruct args{
            const_cast<unsigned char*>(data.data() + input.startTable),
            const_cast<unsigned char*>(data.data() + input.endTable),
            const_cast<unsigned char*>(data.data() + input.columnData),
            input.startIndex, input.strideX, input.strideY,
            {toXY(input.origin), toXY(input.stepX), toXY(input.stepY), toXY(input.stepZ)},
            static_cast<unsigned char>(input.xCount), static_cast<unsigned char>(input.yCount),
            static_cast<unsigned char>(input.zCount)};
        std::ranges::fill(VoxelDrawBuffer, 0);
        const auto project = input.colorOnly ? (input.reverse ? Draw_Voxel_Reverse_ASM : Draw_Voxel_Regular_ASM)
            : input.lighting
            ? (input.reverse ? Draw_Voxel_Reverse_Lighting_Normals_ASM : Draw_Voxel_Regular_Lighting_Normals_ASM)
            : (input.reverse ? Draw_Voxel_Reverse_Normals_ASM : Draw_Voxel_Regular_Normals_ASM);
        project(&args);
        Output result;
        std::ranges::copy(VoxelDrawBuffer, result.begin());
        return result;
    }

    std::vector<std::uint8_t> data;
    VoxelProjectionInput input{};
};

template<class Check>
bool Check_Staging(ID3D11Device& device, ID3D11DeviceContext& context, ID3D11ShaderResourceView& view,
    Check check)
{
    ComPtr<ID3D11Resource> target;
    view.GetResource(target.GetAddressOf());
    ComPtr<ID3D11Buffer> buffer;
    if (FAILED(target.As(&buffer))) return false;

    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    ComPtr<ID3D11Buffer> staging;
    if (FAILED(device.CreateBuffer(&desc, nullptr, staging.GetAddressOf()))) return false;
    context.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map))) return false;

    const bool matches = check(std::span{static_cast<const std::uint32_t*>(map.pData),
        desc.ByteWidth / sizeof(std::uint32_t)});
    context.Unmap(staging.Get(), 0);
    return matches;
}

bool Compare(ID3D11Device& device, ID3D11DeviceContext& context, ID3D11ShaderResourceView& view,
    std::span<const Output> software)
{
    return Check_Staging(device, context, view, [&](std::span<const std::uint32_t> projected) {
        if (projected.size() < software.size() * Dx11VoxelRaster::Pixels) return false;
        for (std::size_t slot = 0; slot < software.size(); ++slot) {
            for (std::size_t i = 0; i < software[slot].size(); ++i) {
                const unsigned color = projected[slot * Dx11VoxelRaster::Pixels + i] & 255;
                if (color != software[slot][i]) {
                    std::fprintf(stderr, "Slot %zu at (%zu,%zu) returned %u instead of %u\n",
                        slot, i % Dx11VoxelRaster::Width, i / Dx11VoxelRaster::Width, color, software[slot][i]);
                    return false;
                }
            }
        }
        return true;
    });
}

bool CheckColorOnly(ID3D11Device& device, ID3D11DeviceContext& context)
{
    Fixture forward{2, 1, 7, false, false};
    forward.input.colorOnly = true;
    forward.AddColumn(0, {1, 3, 10, 0, 42, 3, 1, 2, 36, 77, 2});
    forward.AddColumn(1, {0, 2, 14, 15, 2, 5, 0, 0});
    auto reverse = forward;
    reverse.input.reverse = true;
    // Mixed VXL files share the part's light tables. Never interpret the
    // following color or the run terminator as a normal.
    reverse.input.lighting = true;
    const std::array software{forward.Software(), reverse.Software()};
    const std::array inputs{forward.View(), reverse.View()};
    Output replay;
    for (unsigned i = 0; i < inputs.size(); ++i) {
        YR::Display::Replay_Voxel_Projection(inputs[i], replay);
        if (replay != software[i]) return false;
    }
    Dx11VoxelRaster raster;
    auto* view = raster.Project(device, context, inputs);
    return view && Compare(device, context, *view, software);
}

bool CheckProjection(ID3D11Device& device, ID3D11DeviceContext& context)
{
    for (unsigned color = 0; color < VOXEL_PALETTE_SIZE; ++color) {
        VoxelNormalTranslateTable[color] = color;
        for (unsigned shade = 0; shade < MAX_PALETTE_LOOKUP_ENTRIES; ++shade) {
            VoxelPaletteTranslateTable[shade][color] = (color * 3 + shade * 17) & 255;
        }
    }

    Fixture forwards{3, 2, 4, false, true};
    forwards.AddColumn(0, {1, 2, 9, 3, 10, 5, 2, 1, 0, 0});
    forwards.AddColumn(2, {0, 4, 13, 31, 0, 0, 85, 255, 17, 12, 4});
    forwards.AddColumn(3, {0, 0, 0, 0, 2, 20, 2, 40, 2, 2, 2, 0, 0});
    forwards.AddColumn(5, {0, 2, 11, 11, 16, 16}); // truncated

    Fixture backwards{3, 2, 4, true, true};
    backwards.data = forwards.data;
    backwards.input.startIndex = 5;
    backwards.input.strideX = -1;
    backwards.input.strideY = -3;

    Fixture collision{5, 2, 1, false, false};
    collision.input.stepX = collision.input.stepY = collision.input.stepZ = 0;
    collision.input.origin = FixedXY(0xff00, 0xff00);
    collision.AddColumn(0, {0, 1, 50, 10, 1});
    collision.AddColumn(8, {0, 1, 60, 15, 1});
    collision.AddColumn(9, {0, 1, 0, 15, 1});

    Fixture depthLimit{1, 1, 255, false, false};
    depthLimit.AddColumn(0, {254, 1, 73, 0, 1});

    const std::array software{forwards.Software(), backwards.Software(), collision.Software(), depthLimit.Software()};
    const std::array inputs{forwards.View(), backwards.View(), collision.View(), depthLimit.View()};
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        Output replay;
        YR::Display::Replay_Voxel_Projection(inputs[i], replay);
        if (replay != software[i]) {
            std::fprintf(stderr, "Software replay differs from the x64 voxel raster in slot %zu\n", i);
            return false;
        }
    }

    Dx11VoxelRaster raster;
    auto* view = raster.Project(device, context, inputs);
    if (!view || !Compare(device, context, *view, software)) return false;

    Fixture empty{1, 1, 1, false, true};
    const std::array emptyInput{empty.View()};
    const std::array<Output, 1> emptySoftware{empty.Software()};
    view = raster.Project(device, context, emptyInput);
    if (!view || !Compare(device, context, *view, emptySoftware)) return false;

    auto invalid = forwards.View();
    invalid.startTable = static_cast<unsigned>(invalid.bytes.size()) - 1;
    return !raster.Project(device, context, {&invalid, 1});
}

bool CheckResidentProjection(Dx11VoxelRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context,
    std::span<const VoxelProjectionInput> inputs, const char* label)
{
    auto* view = raster.Project(device, context, inputs);
    std::vector<Output> software(inputs.size());
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        YR::Display::Replay_Voxel_Projection(inputs[i], software[i]);
    }
    if (view && Compare(device, context, *view, software)) return true;
    std::fprintf(stderr, "Model residency projection failed for %s\n", label);
    return false;
}

bool CheckResidencyStats(const Dx11VoxelRaster& raster, unsigned models, unsigned bytes,
    std::uint64_t uploads, std::uint64_t uploadedBytes, const char* label)
{
    const auto stats = raster.Get_Residency_Stats();
    if (stats.models == models && stats.bytes == bytes && stats.uploads == uploads
        && stats.uploadedBytes == uploadedBytes) return true;

    std::fprintf(stderr, "%s: got %u resident models (%u bytes) and %llu uploads (%llu bytes), "
        "expected %u (%u bytes) and %llu (%llu bytes)\n", label,
        stats.models, stats.bytes, static_cast<unsigned long long>(stats.uploads),
        static_cast<unsigned long long>(stats.uploadedBytes), models, bytes,
        static_cast<unsigned long long>(uploads), static_cast<unsigned long long>(uploadedBytes));
    return false;
}

bool CheckModelReuse(ID3D11Device& device, ID3D11DeviceContext& context, IDXGIAdapter* adapter, D3D_DRIVER_TYPE driver)
{
    constexpr unsigned storedBytes = 1024;
    Fixture model{1, 1, 1, false, false};
    model.AddColumn(0, {0, 1, 10, 3, 1});
    model.data.resize(storedBytes - 1); // Exercise a padded model and a change outside the cache samples.
    Fixture copy = model;
    auto plain = model.View();
    auto lit = copy.View();
    lit.lighting = true;
    lit.origin = FixedXY(0x1200, 0x3400);

    std::array<std::uint8_t, 256> normals{};
    std::array<std::uint8_t, 32 * 256> palette{};
    normals[3] = 2;
    palette[2 * 256 + 10] = 90;
    palette[9 * 256 + 10] = 24;
    lit.normalShades = normals;
    lit.palette = palette;
    auto alternatePalette = palette;
    alternatePalette[9 * 256 + 10] = 41;
    auto alternate = lit;
    alternate.reverse = true;
    alternate.origin = FixedXY(0x4500, 0x6700);
    alternate.palette = alternatePalette;

    Dx11VoxelRaster raster;
    const auto check = [&](const auto& inputs, unsigned uploads, const char* label) {
        return CheckResidentProjection(raster, device, context, inputs, label)
            && CheckResidencyStats(raster, uploads, uploads * storedBytes, uploads, uploads * storedBytes, label);
    };
    if (!check(std::array{plain, lit}, 1, "identical bytes at distinct addresses")) return false;
    plain.origin = FixedXY(0x5600, 0x7800);
    if (!check(std::array{lit, plain}, 1, "later call, transform and slot reorder")) return false;

    palette[2 * 256 + 10] = 117;
    if (!check(std::array{plain, lit}, 1, "palette changed in place")) return false;
    normals[3] = 9;
    if (!check(std::array{alternate, plain, lit, alternate}, 1, "normals changed and lighting interleaved")) return false;

    model.data[plain.columnData + 2] = 63;
    if (!check(std::array{lit, plain, alternate, plain}, 2, "model changed in place and both versions drawn")) return false;
    model.data[plain.columnData + 2] = 10;
    if (!check(std::array{plain, lit}, 2, "original model bytes restored")) return false;

    ComPtr<ID3D11Device> rebuilt;
    ComPtr<ID3D11DeviceContext> rebuiltContext;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    // The power-saving path uses UNKNOWN and must also specify the adapter on reset.
    if (FAILED(D3D11CreateDevice(adapter, driver, nullptr, 0, &level, 1, D3D11_SDK_VERSION,
            rebuilt.GetAddressOf(), nullptr, rebuiltContext.GetAddressOf()))) {
        std::fputs("Could not create the replacement D3D11 device\n", stderr);
        return false;
    }
    if (!CheckResidentProjection(raster, *rebuilt.Get(), *rebuiltContext.Get(), std::array{lit, plain}, "replacement device")
        || !CheckResidencyStats(raster, 1, storedBytes, 1, storedBytes, "replacement device")) return false;

    std::puts("Model reuse: one 1024-byte upload across repeat, transform and lighting changes; "
        "one new upload for changed bytes and one on the replacement device");
    return true;
}

YR::Display::VoxelModelHandle Freeze(std::span<const std::uint8_t> bytes)
{
    return YR::Display::VoxelModel::Read(static_cast<unsigned>(bytes.size()), [&](auto* dst) {
        std::memcpy(dst, bytes.data(), bytes.size());
        return true;
    });
}

bool CheckBakedPart(ID3D11Device& device, ID3D11DeviceContext& context, YR::Display::VoxelProjectionPart part)
{
    using namespace YR::Display::VoxelBake;
    auto source = Freeze(part.layer.bytes);
    part.layer.bytes = source->Bytes();
    part.layer.model = &source;
    Workspace workspace;
    Oracle oracle;
    std::vector<Texel> atlas;
    Tile tile;
    return workspace.Bake(part, atlas, tile) && oracle.Part(device, context, atlas, tile, part);
}

// Optional offscreen comparison. Timestamp complete submissions without
// including a staging copy or a CPU wait between projections.
bool TimeTransient(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11VoxelRaster& raster, std::span<const VoxelProjectionInput> inputs, const char* label)
{
    ComPtr<ID3D11Query> interval, start, end;
    D3D11_QUERY_DESC desc{D3D11_QUERY_TIMESTAMP_DISJOINT};
    if (FAILED(device.CreateQuery(&desc, interval.GetAddressOf()))) return false;
    desc.Query = D3D11_QUERY_TIMESTAMP;
    if (FAILED(device.CreateQuery(&desc, start.GetAddressOf())) ||
        FAILED(device.CreateQuery(&desc, end.GetAddressOf()))) return false;
    constexpr unsigned samples = 48;
    context.Begin(interval.Get());
    context.End(start.Get());
    for (unsigned i = 0; i < samples; ++i)
        if (!raster.Project(device, context, inputs, Dx11VoxelRaster::Reads::CompositeBounds)) return false;
    context.End(end.Get());
    context.End(interval.Get());
    context.Flush();
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT clock{};
    UINT64 t0{}, t1{};
    const auto wait = [&](ID3D11Query* query, auto& result) {
        for (unsigned i = 0; i < 5000; ++i) {
            const auto hr = context.GetData(query, &result, sizeof(result), D3D11_ASYNC_GETDATA_DONOTFLUSH);
            if (hr != S_FALSE) return hr == S_OK;
            Sleep(1);
        }
        return false;
    };
    if (!wait(interval.Get(), clock) || clock.Disjoint || !clock.Frequency ||
        !wait(start.Get(), t0) || !wait(end.Get(), t1)) return false;
    std::printf("%s: %.2f us per %zu projections\n", label, 1e6 * (t1 - t0) / clock.Frequency / samples, inputs.size());
    return true;
}

bool CheckTransientBatch(ID3D11Device& device, ID3D11DeviceContext& context, bool timing)
{
    using namespace YR::Display;
    Fixture model{36, 36, 4, false, false};
    for (unsigned i = 0; i < 36*36; ++i)
        model.AddColumn(i, {0, 4, 2, 1, 4, 1, 5, 1, std::uint8_t(i % 5 ? 7 : 0), 1, 4});
    auto layer = model.View();
    auto source = Freeze(layer.bytes);
    layer.model = &source;
    layer.bytes = source->Bytes();
    layer.origin = FixedXY(86 << 8, 90 << 8);
    layer.stepX = FixedXY(256, 128);
    layer.stepY = FixedXY(0xff00, 128);
    layer.stepZ = FixedXY(0, 0xff00);
    std::array<std::uint8_t, 512> remap{};
    for (unsigned i = 0; i < remap.size(); ++i) remap[i] = std::uint8_t(29 + (i >> 8) + 3 * i);
    std::array<VoxelProjectionPart, 24> parts{};
    std::array<VoxelProjectionInput, 24> inputs{};
    for (unsigned i = 0; i < inputs.size(); ++i) {
        auto& part = parts[i];
        part = {layer, 45, 78, 80, 56, 9 + i, 20 + i};
        part.layer.stepX += FixedXY(i + 1, i);
        part.remapIndex = (i & 1) != 0;
        inputs[i].parts = {&part, 1};
        inputs[i].indexTranslation = remap;
        inputs[i].shadowRadius = i % 4;
    }
    Dx11VoxelRaster cached, scratch;
    auto seed = parts.front();
    seed.layer = layer;
    auto warm = inputs.front();
    warm.parts = {&seed, 1};
    cached.Begin_Atlas_Scene(1);
    if (!CheckResidentProjection(cached, device, context, {&warm, 1}, "seed page") ||
        cached.Get_Residency_Stats().atlasBakes != 1) return false;
    cached.Begin_Atlas_Scene(0);
    {
        // Four different SRVs, strides, shade tables and widths in one dispatch.
        // The second pair uses a new VPL on the next replay.
        std::array<VoxelModelHandle, 4> models;
        std::array<VoxelProjectionPart, 4> group{};
        std::array<VoxelProjectionInput, 4> poses{};
        std::array<std::array<std::uint8_t, 256>, 4> shades{};
        std::array<std::uint8_t, 8192> palette{};
        for (unsigned i = 0; i < palette.size(); ++i) palette[i] = std::uint8_t(1 + (i + 11 * (i >> 8)) % 254);
        auto other = palette;
        for (auto& value : other) value ^= 0x40;
        for (unsigned i = 0; i < group.size(); ++i) {
            const unsigned n = 1 + 64 * i;
            Fixture body{n, 1, 1, i % 2 != 0, true};
            body.AddColumn(n - 1, {0, 1, std::uint8_t(10 + i), 3, 1});
            auto& p = group[i];
            p = seed;
            p.layer = body.View();
            models[i] = Freeze(p.layer.bytes);
            p.layer.model = &models[i];
            p.layer.bytes = models[i]->Bytes();
            p.layer.stepX = FixedXY(256, 0);
            p.layer.origin = FixedXY(((81u - n) & 255u) << 8, 86 << 8);
            p.layer.normalType = 4;
            shades[i][3] = std::uint8_t(i + 1);
            p.layer.normalShades = shades[i];
            p.layer.palette = palette;
            poses[i].parts = {&p, 1};
            poses[i].indexTranslation = remap;
            if (i == 1) poses[i].incident = {2,1,0};
            if (i == 2) poses[i].gloss = {1,0,0,1};
        }
        const auto base = cached.Get_Residency_Stats().columnGroups;
        if (!CheckResidentProjection(cached, device, context, poses, "distinct grouped VXL inputs") ||
            cached.Get_Residency_Stats().columnGroups != base + 1) return false;
        group[2].layer.palette = group[3].layer.palette = other;
        if (!CheckResidentProjection(cached, device, context, poses, "grouped VPL boundary") ||
            cached.Get_Residency_Stats().columnGroups != base + 3) return false;
    }
    const auto before = cached.Get_Residency_Stats().atlasDispatches;
    // 14 crops fit in a plane. The 15th must drain earlier readers.
    if (!CheckResidentProjection(cached, device, context, inputs, "compact plane rollover") ||
        cached.Get_Residency_Stats().atlasDispatches != before + 2) return false;
    if (timing) {
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<IDXGIAdapter> adapter;
        DXGI_ADAPTER_DESC info{};
        if (FAILED(device.QueryInterface(IID_PPV_ARGS(dxgi.GetAddressOf()))) ||
            FAILED(dxgi->GetAdapter(adapter.GetAddressOf())) || FAILED(adapter->GetDesc(&info))) return false;
        std::printf("Adapter: %ls\n", info.Description);
        if (!CheckResidentProjection(scratch, device, context, inputs, "scratch baseline")) return false;
        for (unsigned i = 0; i < 8; ++i) {
            const bool batch = (i % 4 == 1 || i % 4 == 2);
            if (!TimeTransient(device, context, batch ? cached : scratch, inputs, batch ? "batch" : "scratch")) return false;
        }
    }
    const auto after = cached.Get_Residency_Stats().atlasDispatches;
    // Combine hits and misses, overflowing the job count before the plane.
    for (auto& part : parts) part.width = 57;
    inputs[2] = inputs[17] = warm;
    if (!CheckResidentProjection(cached, device, context, inputs, "mixed hit and compact") ||
        cached.Get_Residency_Stats().atlasDispatches != after + 2 ||
        cached.Get_Residency_Stats().atlasHits != 2) return false;
    parts[10] = {parts[10].layer, 0, 0, 256, 256, 0, 0};
    if (!CheckResidentProjection(cached, device, context, inputs, "full plane between compact jobs") ||
        cached.Get_Residency_Stats().atlasDispatches != after + 5) return false;

    // Each tank needs three 4480-pixel crops. Four tanks fit per plane,
    // but there isn't room for the fifth even though its hull would fit.
    std::array<std::array<VoxelProjectionPart, 3>, 24> tanks{};
    remap[256 + 7] = 0; // A remapped zero hides the lower part. Raw zero exposes it.
    for (unsigned i = 0; i < inputs.size(); ++i) {
        for (unsigned j = 0; j < 3; ++j) {
            auto& part = tanks[i][j];
            part = seed;
            part.layer.stepX += FixedXY(i + 1 + j, i);
            part.destX += j * 5;
            part.destY += j * 3;
            part.remapIndex = j == 1;
        }
        inputs[i].parts = tanks[i];
        inputs[i].shadowRadius = i % 4;
    }
    const auto start = cached.Get_Residency_Stats().atlasDispatches;
    const auto beforeColumns = cached.Get_Residency_Stats();
    if (!CheckResidentProjection(cached, device, context, inputs, "overlapping hull turret barrel") ||
        cached.Get_Residency_Stats().atlasDispatches != start + 6 ||
        cached.Get_Residency_Stats().columnGroups != beforeColumns.columnGroups + 18 ||
        cached.Get_Residency_Stats().groupedParts != beforeColumns.groupedParts + 72) return false;
    if (timing) {
        for (unsigned i = 0; i < 8; ++i) {
            const bool batch = i % 4 == 1 || i % 4 == 2;
            cached.Single_Columns_For_Test(!batch);
            if (!TimeTransient(device, context, cached, inputs,
                batch ? "tank grouped" : "tank single")) return false;
        }
        cached.Single_Columns_For_Test(false);
    }
    const auto mixedStart = cached.Get_Residency_Stats().atlasDispatches;
    for (unsigned i = 0; i < inputs.size(); ++i) tanks[i][i % 3] = seed;
    if (!CheckResidentProjection(cached, device, context, inputs, "cached part at every depth") ||
        cached.Get_Residency_Stats().atlasDispatches != mixedStart + 4) return false;
    tanks[1][0] = parts[10]; // One full plane plus another miss forces scratch.
    return CheckResidentProjection(cached, device, context, std::span(inputs).first(3), "oversized tank in batch") &&
        cached.Get_Residency_Stats().mixedCompositions == 1;
}

bool CheckBakedTile(ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display;
    using namespace YR::Display::VoxelBake;
    Fixture model{1, 1, 1, false, true};
    model.AddColumn(0, {0, 1, 10, 3, 1});
    auto layer = model.View();
    auto source = Freeze(layer.bytes);
    layer.bytes = source->Bytes();
    layer.model = &source;
    layer.origin = FixedXY(255 << 8, 37 << 8);
    layer.depth = {72u << 8, 0, 0, 0, true};
    std::array<std::uint8_t, 256> normals{};
    std::array<std::uint8_t, 8192> palette{};
    normals[3] = 2;
    palette[2 * 256 + 10] = 47;
    layer.normalShades = normals;
    layer.palette = palette;
    // Only the neighbor at x=0 on the next row survives this crop.
    VoxelProjectionPart part{layer, 0, 38, 1, 1, 4, 7};
    part.remapIndex = true;
    std::array<std::uint8_t, 512> translation{};
    translation[256 + 47] = 55;
    translation[256 + 48] = 56;
    VoxelProjectionInput input{};
    input.parts = {&part, 1};
    input.indexTranslation = translation;
    Workspace workspace;
    Oracle oracle;
    std::vector<Texel> atlas;
    Tile tile;
    if (!workspace.Bake(part, atlas, tile) || tile.left || tile.top != 37 ||
        tile.width != 256 || tile.height != 2 || atlas.size() != 512 ||
        atlas[255].color != 10 || atlas[256].normal != 3 || atlas[256].z != 72) return false;
    const std::array order{&tile};
    Output output;
    const auto compare = [&](unsigned expected) {
        return Compose(atlas, order, input, output) && output[7 * 256 + 4] == expected
            && oracle.Part(device, context, atlas, tile, part)
            && oracle.Combined(device, context, atlas, order, input);
    };
    Dx11VoxelRaster cached;
    cached.Begin_Atlas_Scene(0);
    if (!CheckResidentProjection(cached, device, context, {&input, 1}, "forced atlas miss") ||
        cached.Get_Residency_Stats().atlasBakes) return false;
    cached.Begin_Atlas_Scene(1);
    if (!compare(55) || !CheckResidentProjection(cached, device, context, {&input, 1}, "cold page")) return false;
    normals[3] = 4;
    palette[4 * 256 + 10] = 48;
    if (!compare(56) || !CheckResidentProjection(cached, device, context, {&input, 1}, "relit page")) return false;
    // Keep the first part hot and project the second at a changed transform.
    auto other = part;
    other.layer.origin = FixedXY(8 << 8, 9 << 8);
    other.sourceX = 8;
    other.sourceY = 9;
    other.destX = 20;
    std::array pair{part, other};
    input.parts = pair;
    if (!CheckResidentProjection(cached, device, context, {&input, 1}, "mixed atlas and scratch")) return false;
    const auto stats = cached.Get_Residency_Stats();
    if (stats.atlasBakes != 1 || stats.atlasHits != 2 || stats.mixedCompositions != 1) return false;
    // The scratch projection changes the GPU light tables. Restore the
    // first palette for the baked part even when both use the same page.
    auto alternate = palette;
    alternate[4 * 256 + 10] = 47;
    pair[1] = pair[0];
    pair[1].layer.palette = alternate;
    pair[1].destX = 20;
    cached.Begin_Atlas_Scene();
    if (!CheckResidentProjection(cached, device, context, {&input, 1}, "mixed palettes") ||
        cached.Get_Residency_Stats().mixedCompositions != 2) return false;
    // Flush the old palette before assigning offsets for the new hull.
    // The turret is uncached and changes the bound lighting table.
    {
        auto cold = other;
        cold.destX = 22;
        cold.layer.depth = {};
        cold.layer.palette = palette;
        std::array first{part, cold};
        std::array next{pair[1], cold};
        std::array changes{input, input, input};
        changes[0].parts = first;
        changes[1].parts = next;
        changes[2].parts = first;
        const auto count = cached.Get_Residency_Stats().atlasDispatches;
        cached.Begin_Atlas_Scene(0);
        if (!CheckResidentProjection(cached, device, context, changes, "compact palette rollover") ||
            cached.Get_Residency_Stats().atlasDispatches != count + 3) return false;
    }
    input.parts = {&part, 1};
    translation[256 + 48] = 57;
    if (!CheckResidentProjection(cached, device, context, {&input, 1}, "changed remap")) return false;
    // Fill a run, change VPL mid-run, then force an ordinary scratch job.
    // Vary radius, remap, destination and size within the same dispatch.
    std::array<VoxelProjectionInput, 21> inputs;
    std::array<VoxelProjectionPart, 21> parts;
    auto changed = translation;
    changed[256 + 48] = 77;
    for (unsigned i = 0; i < inputs.size(); ++i) {
        parts[i] = part;
        parts[i].destX = 11 * i;
        parts[i].width = 1 + i;
        if (i == 18) parts[i].layer.palette = alternate;
        if (i == 19) parts[i].layer.model = nullptr;
        inputs[i] = input;
        inputs[i].parts = {&parts[i], 1};
        if (i & 1) inputs[i].indexTranslation = changed;
        inputs[i].shadowRadius = i % 4;
    }
    const auto before = cached.Get_Residency_Stats().atlasDispatches;
    if (!CheckResidentProjection(cached, device, context, inputs, "batched remap and shadow")
        || cached.Get_Residency_Stats().atlasDispatches != before + 4) return false;
    // A scratch job with another palette must not split or recolor two
    // independent atlas outputs on either side of it.
    parts[19].layer.palette = alternate;
    const std::array interleaved{inputs[17], inputs[19], inputs[20]};
    if (!CheckResidentProjection(cached, device, context, interleaved, "atlas across scratch")
        || cached.Get_Residency_Stats().atlasDispatches != before + 5) return false;
    palette[4 * 256 + 10] = 0;
    if (!compare(0) || !CheckResidentProjection(cached, device, context, {&input, 1}, "transparent page")) return false;

    output.fill(123);
    if (Compose(std::span(atlas).first(511), order, input, output)) return false;
    ++part.layer.origin;
    if (Compose(atlas, order, input, output)) return false;
    --part.layer.origin;
    auto reload = Freeze(layer.bytes);
    part.layer.model = &reload;
    part.layer.bytes = reload->Bytes();
    cached.Begin_Atlas_Scene();
    if (!CheckResidentProjection(cached, device, context, {&input, 1}, "reloaded page") ||
        cached.Get_Residency_Stats().atlasBakes != 2) return false;
    return !Compose(atlas, order, input, output) && std::ranges::all_of(output, [](auto c) { return c == 123; });
}

bool CheckAtlasLifetime(ID3D11Device& device, ID3D11DeviceContext& context, D3D_DRIVER_TYPE driver)
{
    using namespace YR::Display;
    // A 65 x 41 tile uses the large pool. Cross all eight blocks and
    // read back a newly written page from each before forcing eviction.
    Fixture model{2, 1, 1, false, false};
    model.AddColumn(0, {0, 1, 17, 0, 1});
    model.AddColumn(1, {0, 1, 17, 0, 1});
    auto layer = model.View();
    layer.stepX = FixedXY(64 << 8, 40 << 8);
    auto source = Freeze(layer.bytes);
    layer.bytes = source->Bytes();
    layer.model = &source;
    VoxelProjectionPart part{layer, 0, 0, 256, 256, 0, 0};
    std::array<std::uint8_t, 256> translation{};
    translation[17] = 19;
    VoxelProjectionInput input{};
    input.indexTranslation = translation;
    input.parts = {&part, 1};
    Dx11VoxelRaster raster;
    const auto draw = [&](unsigned i) {
        part.layer.origin = FixedXY(i % 128 << 8, i / 128 << 8);
        raster.Begin_Atlas_Scene(1);
        return CheckResidentProjection(raster, device, context, {&input, 1}, "atlas page replacement");
    };
    for (unsigned i = 0; i < 1024; ++i) if (!draw(i)) return false;
    // Page zero was touched. Page one must be replaced by the next miss.
    if (!draw(0) || !draw(1024) || !draw(0) || !draw(1)) return false;
    const auto stats = raster.Get_Residency_Stats();
    if (stats.atlasBakes != 1026 || stats.atlasHits != 2 || stats.uploads) return false;

    ComPtr<ID3D11Device> replacement;
    ComPtr<ID3D11DeviceContext> other;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDevice(nullptr, driver, nullptr, 0, &level, 1, D3D11_SDK_VERSION,
            &replacement, nullptr, &other))) return false;
    translation[17] = 23;
    raster.Begin_Atlas_Scene();
    if (!CheckResidentProjection(raster, *replacement.Get(), *other.Get(), {&input, 1}, "atlas device switch")
        || raster.Get_Residency_Stats().atlasBakes != 1 || raster.Get_Residency_Stats().atlasHits) return false;
    std::weak_ptr<const VoxelModel> weak = source;
    source.reset();
    return weak.expired();
}

bool CheckGenerations(ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display;
    static_assert(!VoxelModel::AllowsDiskCache);
    Fixture model{1, 1, 1, false, false};
    model.AddColumn(0, {0, 1, 10, 3, 1});
    model.data.resize(1023);
    auto old = model.View();
    auto first = Freeze(old.bytes), reload = Freeze(old.bytes);
    old.model = &first;
    old.bytes = first->Bytes();
    auto turned = old;
    turned.origin = FixedXY(0x2700, 0x3500);
    auto next = old;
    next.model = &reload;
    next.bytes = reload->Bytes();
    // Copying an input then changing the byte range must revoke the shortcut.
    auto external = old;
    external.bytes = model.data;
    model.data[external.columnData + 2] = 127;
    auto truncated = old;
    truncated.bytes = old.bytes.first(1022);
    if (!old.SourceModel() || external.SourceModel() || truncated.SourceModel()
        || VoxelPose::SameLayer(old, next) || !VoxelPose::SameLayer(old, old)) return false;
    std::weak_ptr<const VoxelModel> lifetime = first;
    {
        Dx11VoxelRaster raster;
        const std::array inputs{old, turned, next, external, old};
        if (!CheckResidentProjection(raster, device, context, inputs, "multiple VXL generations")
            || !CheckResidencyStats(raster, 3, 3072, 3, 3072, "multiple VXL generations")) return false;
        first.reset();
        if (lifetime.expired()) return false;
    }
    return lifetime.expired();
}

bool CheckModelCountLimit(ID3D11Device& device, ID3D11DeviceContext& context, bool registered)
{
    constexpr auto limit = Dx11VoxelRaster::MaxResidentModels;
    Fixture model{1, 1, 1, false, false};
    model.AddColumn(0, {0, 1, 1, 0, 1});
    auto input = model.View();
    const unsigned aligned = (static_cast<unsigned>(input.bytes.size()) + 3u) & ~3u;
    std::vector<std::vector<std::uint8_t>> bytes(limit + 1, model.data);
    std::vector<VoxelProjectionInput> inputs(limit + 1, input);
    std::vector<YR::Display::VoxelModelHandle> owners(limit + 1);
    for (unsigned i = 0; i <= limit; ++i) {
        bytes[i][0] = static_cast<std::uint8_t>(i);
        bytes[i][input.columnData + 2] = static_cast<std::uint8_t>(i % 251 + 1);
        inputs[i].bytes = bytes[i];
        if (registered) {
            owners[i] = Freeze(bytes[i]);
            inputs[i].bytes = owners[i]->Bytes();
            inputs[i].model = &owners[i];
        }
    }

    Dx11VoxelRaster raster;
    const auto slots = std::span{inputs};
    for (unsigned i = 0; i < limit; i += Dx11VoxelRaster::MaxSlots) {
        const auto count = (std::min)(limit - i, Dx11VoxelRaster::MaxSlots);
        if (!CheckResidentProjection(raster, device, context, slots.subspan(i, count), "filling the model cache")) return false;
    }
    if (!CheckResidencyStats(raster, limit, limit * aligned, limit, limit * aligned, "model count at capacity")) return false;
    const std::array reordered{inputs[0], inputs[limit], inputs[0], inputs[1]};
    if (!CheckResidentProjection(raster, device, context, reordered, "LRU replacement within a batch")) return false;
    return CheckResidencyStats(raster, limit, limit * aligned, limit + 2, (limit + 2) * aligned, "LRU model count");
}

bool CheckModelByteLimit(ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr auto aligned = (Dx11VoxelRaster::MaxResidentModelBytes / 3 & ~3u) + 4;
    Fixture model{1, 1, 1, false, false};
    model.AddColumn(0, {0, 1, 1, 0, 1});
    model.data.resize(aligned);
    const auto input = model.View();

    Dx11VoxelRaster raster;
    for (const auto color : {1u, 2u, 1u, 3u, 1u, 2u}) {
        model.data[0] = static_cast<std::uint8_t>(color);
        model.data[input.columnData + 2] = static_cast<std::uint8_t>(color);
        if (!CheckResidentProjection(raster, device, context, {&input, 1}, "model byte limit")) return false;
    }
    return CheckResidencyStats(raster, 2, 2 * aligned, 4, 4 * aligned, "LRU aligned bytes");
}

bool CheckScene(ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr unsigned width = 8;
    constexpr unsigned height = 4;
    constexpr unsigned voxelX = 23;
    constexpr unsigned voxelY = 41;
    constexpr auto pack = [](unsigned color, unsigned z) { return color | (z << 16); };
    constexpr auto at = [](unsigned x, unsigned y) { return y * width + x; };

    Fixture voxels{1, 2, 5, false, false};
    voxels.input.origin = FixedXY(voxelX << 8, voxelY << 8);
    voxels.input.stepY = FixedXY(0, 0x100);
    voxels.input.stepZ = FixedXY(0x100, 0);
    voxels.AddColumn(0, {0, 5, 15, 0, 22, 0, 0, 0, 33, 0, 55, 0, 5});
    voxels.AddColumn(1, {0, 2, 51, 0, 44, 0, 2});
    const std::array inputs{voxels.View()};

    constexpr std::array commands{
        SpriteRasterCommand{1, 1, 1, 1, 0, 0, 256, 0, 0},
        SpriteRasterCommand{1, 1, 5, 2, 1, 0, 256, 0, 3, SceneRasterMode::Voxel, 0, 0, voxelX, voxelY},
        SpriteRasterCommand{4, 1, 1, 1, 4, 0, 0, 0, 0, SceneRasterMode::Spotlight, 0},
        SpriteRasterCommand{2, 1, 1, 1, 3, 0, 256, 0, 0},
    };
    constexpr std::array rows{
        SpriteRasterRow{0, 1, SpriteRasterRow::FlatDepth, 7},
        SpriteRasterRow{0, 0, SpriteRasterRow::FlatDepth, 12},
        SpriteRasterRow{0, 0, SpriteRasterRow::FlatDepth, 24},
        SpriteRasterRow{1, 1, SpriteRasterRow::FlatDepth, 13},
        SpriteRasterRow{2, 1, SpriteRasterRow::FlatDepth},
    };
    constexpr std::array encoded{0x00800908u};

    std::array<unsigned, 768> tables{};
    tables[31] = 256;
    tables[256 + 8] = 0x00a0;
    tables[256 + 9] = 0x00c0;
    tables[256 + 15] = 0x0100;
    tables[256 + 22] = 0x0200;
    tables[256 + 44] = 0x0080;
    tables[256 + 51] = 0x0300;
    tables[256 + 55] = 0x0500;
    tables[256 + (256 | 33)] = 0x0440;

    std::array<unsigned, width * height> pixels;
    pixels.fill(pack(0x001f, 100));
    pixels[at(5, 1)] = pack(0x001f, 12);
    pixels[at(1, 2)] = pack(0x001f, 24);
    std::array<unsigned, width * height> alpha{};
    alpha[at(4, 1)] = 31;

    auto expected = pixels;
    expected[at(1, 1)] = pack(0x00a0, 7);   // Earlier sprite occludes the voxel.
    expected[at(2, 1)] = pack(0x00c0, 13);  // Later sprite still sees the original Z.
    expected[at(4, 1)] = pack(0x0664, 100); // Spotlight brightens the tinted voxel without changing Z.
    expected[at(2, 2)] = pack(0x0083, 100);

    const SpriteRasterInput scene{width, height, pixels, alpha, commands, rows, encoded, tables, inputs};
    Dx11SpriteRaster raster;
    const auto compare = [&](const SpriteRasterInput& input, const char* label) {
        auto* view = raster.Render(device, context, input);
        if (!view) {
            std::fprintf(stderr, "Could not compose %s\n", label);
            return false;
        }
        return Check_Staging(device, context, *view, [&](std::span<const std::uint32_t> result) {
            if (result.size() < expected.size()) return false;
            for (std::size_t i = 0; i < expected.size(); ++i) {
                if (result[i] != expected[i]) {
                    std::fprintf(stderr, "%s pixel (%zu,%zu) returned %08x instead of %08x\n",
                        label, i % width, i / width, result[i], expected[i]);
                    return false;
                }
            }
            return true;
        });
    };
    if (!compare(scene, "mixed SHP, VXL and spotlight scene")) return false;

    auto voxelOnly = scene;
    voxelOnly.commands = std::span{commands}.subspan(1, 1);
    voxelOnly.bytes = {};
    expected[at(1, 1)] = pack(0x0103, 100);
    expected[at(2, 1)] = pack(0x0203, 100);
    expected[at(4, 1)] = pack(0x0443, 100);
    if (!compare(voxelOnly, "VXL-only scene")) return false;

    // Cross both a raw-byte boundary and a slot boundary, take a Warp
    // snapshot of the preceding draw, then re-use an earlier atlas slot.
    std::vector<std::uint8_t> padded(1024 * 1024);
    std::ranges::copy(voxels.data, padded.begin());
    std::vector<VoxelProjectionInput> many(2 * Dx11VoxelRaster::MaxSlots + 1, inputs[0]);
    for (unsigned i = 0; i < 33; ++i) many[i].bytes = padded;
    std::vector<SpriteRasterCommand> ordered{commands[0]};
    for (unsigned i = 0; i < many.size(); ++i) {
        auto cmd = commands[1];
        cmd.voxelSlot = i;
        cmd.width = 2;
        cmd.height = 1;
        if (i == 32) {
            ordered.push_back({2, 1, 1, 1, 0, 0, 256, 0, 0x7bef, SceneRasterMode::Warp50, 0});
        }
        if (i >= 32) cmd.x = 3;
        ordered.push_back(cmd);
    }
    auto earlier = ordered.back();
    earlier.voxelSlot = 0;
    earlier.x = 6;
    earlier.width = 1;
    ordered.push_back(earlier);
    auto multi = scene;
    multi.voxels = many;
    multi.commands = ordered;
    expected[at(1, 1)] = pack(0x00a0, 7);
    expected[at(2, 1)] = pack(((0x00a0 >> 1) & 0x7bef) + ((0x0203 >> 1) & 0x7bef), 100);
    expected[at(3, 1)] = pack(0x0103, 100);
    tables[256 + (256 | 22)] = 0x0420;
    expected[at(4, 1)] = pack(0x0423, 100);
    expected[at(6, 1)] = pack(0x0103, 100);
    expected[at(2, 2)] = pixels[at(2, 2)];
    if (!compare(multi, "ordered VXL batches around Warp")) return false;
    many.back().zCount = 0;
    if (raster.Render(device, context, multi)) return false;
    many.back().zCount = inputs[0].zCount;
    return compare(multi, "VXL recovery after invalid late batch");
}

bool CheckLayeredPart(ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display;
    Fixture base{1, 1, 4, false, false}, overlay{1, 1, 4, false, false};
    base.input.origin = overlay.input.origin = FixedXY(20 << 8, 70 << 8);
    base.input.stepZ = overlay.input.stepZ = FixedXY(0x100, 0);
    base.AddColumn(0, {0, 4, 77, 0, 77, 0, 77, 0, 77, 0, 4});
    overlay.AddColumn(0, {0, 4, 11, 0, 22, 0, 0, 0, 44, 0, 4});
    std::array parts{VoxelProjectionPart{base.View(), 20, 70, 4, 1, 129, 125},
        VoxelProjectionPart{overlay.View(), 20, 70, 4, 1, 129, 125}};
    auto& part = parts.back();
    part.extra.count = 1;
    part.extra.data[0] = VoxelLayerTransform::From(part.layer);
    part.extra.data[0].origin -= 0x100; // The zero of layer two erases layer one's 22.
    std::array<std::uint8_t, 256> translation{};
    for (unsigned i = 0; i < translation.size(); ++i) translation[i] = static_cast<std::uint8_t>(i);
    VoxelProjectionInput input{};
    input.parts = parts;
    input.indexTranslation = translation;
    Output expected{}, replay;
    constexpr std::array<std::uint8_t, 4> row{22, 77, 44, 44};
    std::ranges::copy(row, expected.begin() + 125 * Dx11VoxelRaster::Width + 129);
    Replay_Voxel_Projection(input, replay);
    Dx11VoxelRaster raster;
    auto* view = raster.Project(device, context, {&input, 1});
    if (replay != expected || !view || !Compare(device, context, *view, {&expected, 1})) return false;

    // A direct VXL keeps the same zero overwrite but has no vehicle behind
    // it and no extra translation. Switch targets within the same batch.
    VoxelProjectionPart directPart{part.layer, 0, 0, Dx11VoxelRaster::Width, Dx11VoxelRaster::Height,
        0, 0, part.extra};
    VoxelProjectionInput direct{};
    direct.parts = {&directPart, 1};
    unsigned layers{};
    if (!Is_Valid_Voxel_Projection(direct, &layers) || layers != 2) return false;
    Output directExpected{};
    constexpr std::array<std::uint8_t, 5> directRow{11, 22, 0, 44, 44};
    std::ranges::copy(directRow, directExpected.begin() + 70 * Dx11VoxelRaster::Width + 19);
    Replay_Voxel_Projection(direct, replay);
    const std::array mixed{direct, input, direct};
    const std::array mixedExpected{directExpected, expected, directExpected};
    view = raster.Project(device, context, mixed);
    if (replay != directExpected || !view || !Compare(device, context, *view, mixedExpected)
        || raster.Get_Residency_Stats().uploads != 2) return false;
    directPart.width--;
    if (Is_Valid_Voxel_Projection(direct)) return false;
    direct.parts = parts;
    if (Is_Valid_Voxel_Projection(direct)) return false;

    // Layer count, rather than the number of separately copied blobs, limits the batch.
    std::array<VoxelProjectionInput, Dx11VoxelRaster::MaxLayers / 3 + 1> tooMany;
    tooMany.fill(input);
    if (raster.Project(device, context, tooMany)) return false;
    part.extra.count = VoxelExtraLayers::Max + 1;
    if (Is_Valid_Voxel_Projection(input)) return false;
    part.extra.count = 1;
    part.extra.data[0].columnData = UINT_MAX;
    if (Is_Valid_Voxel_Projection(input)) return false;
    // Three full layer lists on a single vehicle still use one output slot.
    // Alternate the last transform so dropping any tail breaks the comparison.
    std::array<VoxelLayerTransform, VoxelExtraLayers::Max + 1> transforms;
    transforms.fill(VoxelLayerTransform::From(part.layer));
    transforms[VoxelExtraLayers::Max - 1].origin -= 0x100;
    if (part.extra.Assign(transforms)
        || !part.extra.Assign(std::span(transforms).first(VoxelExtraLayers::Max))) return false;
    auto repeated = std::array{part, part, part};
    input.parts = repeated;
    part.extra = {};
    if (!Is_Valid_Voxel_Projection(input, &layers) || layers != 192) return false;
    expected.fill(0);
    constexpr std::array<std::uint8_t, 4> tail{22, 0, 44, 44};
    std::ranges::copy(tail, expected.begin() + 125 * Dx11VoxelRaster::Width + 129);
    Replay_Voxel_Projection(input, replay);
    view = raster.Project(device, context, {&input, 1});
    if (replay != expected || !view || !Compare(device, context, *view, {&expected, 1})) return false;

    // The second layer crosses the 24-bit last-writer limit. A high lane
    // must beat all old orders at x=20 and also write x=21.
    Fixture large{255, 255, 255, false, false};
    large.input.origin = FixedXY(20 << 8, 70 << 8);
    large.input.stepX = large.input.stepY = large.input.stepZ = 0;
    large.AddColumn(0, {0, 1, 17, 0, 1});
    large.AddColumn(255 * 255 - 1, {0, 2, 33, 0, 44, 0, 2});
    part.layer = large.View();
    part.extra.count = 1;
    part.extra.data[0] = VoxelLayerTransform::From(part.layer);
    part.extra.data[0].stepZ = 0x100;
    input.parts = {&part, 1};
    expected.fill(0);
    expected[125 * Dx11VoxelRaster::Width + 129] = 33;
    expected[125 * Dx11VoxelRaster::Width + 130] = 44;
    Replay_Voxel_Projection(input, replay);
    view = raster.Project(device, context, {&input, 1});
    return replay == expected && view && Compare(device, context, *view, {&expected, 1});
}

bool CheckBufferedDepth(ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display;
    // Lane 511 writes x=21 at depth 180. Lane 512 (next dispatch) writes
    // x=20 and unconditionally lowers x=21 to 90. The final layer can now
    // replace x=21 at depth 120. An independent max at each pixel would fail.
    Fixture model{3, 255, 3, false, false};
    model.input.origin = FixedXY(22 << 8, (70 << 8) + 255);
    model.input.stepX = FixedXY(0xff00, 0);
    model.input.stepY = model.input.stepZ = 0;
    model.AddColumn(511, {0, 1, 11, 0, 1});
    model.AddColumn(512, {0, 1, 22, 0, 1});
    auto first = model.View();
    first.depth = {14u << 8, 166u << 8, 0, 0, true};
    VoxelProjectionPart part{first, 0, 0, 256, 256, 0, 0};
    auto second = VoxelLayerTransform::From(first);
    second.depth.origin = 120u << 8;
    second.depth.stepX = 0;
    second.stepX = 0;
    second.reverse = true;
    second.origin = FixedXY(21 << 8, (70 << 8) + 255);
    second.startIndex = 2;
    second.strideX = -1;
    part.extra.count = 1;
    part.extra.data[0] = second;
    VoxelProjectionInput input{};
    input.parts = {&part, 1};
    Output expected{}, replay;
    expected[70 * 256 + 20] = expected[70 * 256 + 21] = expected[70 * 256 + 22] = 22;
    Replay_Voxel_Projection(input, replay);
    Dx11VoxelRaster raster;
    auto* view = raster.Project(device, context, {&input, 1});
    if (expected != replay || !view || !Compare(device, context, *view, {&expected, 1})) return false;
    view = raster.Project(device, context, {&input, 1});
    if (!view || !Compare(device, context, *view, {&expected, 1})
        || raster.Get_Residency_Stats().depthHits != 1) return false;
    if (!CheckBakedPart(device, context, part)) return false;
    // Same model and primary transform. A changed second layer must not
    // reuse the old plane, even when the first layer is identical.
    part.extra.data[0].origin = FixedXY(80 << 8, 70 << 8);
    Replay_Voxel_Projection(input, replay);
    view = raster.Project(device, context, {&input, 1});
    if (replay == expected || !view || !Compare(device, context, *view, {&replay, 1})
        || raster.Get_Residency_Stats().depthHits != 1) return false;
    part.extra.data[0].depth.enabled = false;
    return !Is_Valid_Voxel_Projection(input);
}

bool CheckAnimatedDepth(ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display;
    Fixture model{1, 1, 1, false, true};
    model.AddColumn(0, {0, 1, 7, 0, 1});
    auto layer = model.View();
    auto source = Freeze(layer.bytes);
    layer.model = &source;
    layer.bytes = source->Bytes();
    layer.origin = FixedXY(20 << 8, 30 << 8);
    layer.depth = {0x5500, 0, 0, 0, true};
    std::array<std::uint8_t, 256> shades{}, remap{};
    std::array<std::uint8_t, 32 * 256> palette{};
    layer.normalShades = shades;
    layer.palette = palette;
    palette[7] = 11;
    remap[11] = 19;
    remap[12] = 22;
    Dx11VoxelRaster raster;
    // Body fixed, last layer rotating. Recreate the overflow block on every
    // draw and alternate direct and translated output for the same pose.
    const auto check = [&](unsigned count, unsigned frame, bool translated, bool hit) {
        VoxelProjectionPart part{layer, 0, 0, 256, 256, 0, 0};
        std::array<VoxelLayerTransform, VoxelExtraLayers::Max> extra;
        std::fill_n(extra.begin(), count - 1, VoxelLayerTransform::From(layer));
        extra[count - 2].origin = FixedXY((40 + 2 * frame) << 8, 30 << 8);
        if (!part.extra.Assign(std::span(extra).first(count - 1))) return false;
        VoxelProjectionInput input{};
        input.parts = {&part, 1};
        if (translated) input.indexTranslation = remap;
        Output expected;
        Replay_Voxel_Projection(input, expected);
        if (expected[30 * 256 + 40 + 2 * frame] != (translated ? remap[palette[7]] : palette[7])) return false;
        const auto before = raster.Get_Residency_Stats().depthHits;
        auto* view = raster.Project(device, context, {&input, 1});
        return view && raster.Get_Residency_Stats().depthHits == before + hit
            && Compare(device, context, *view, {&expected, 1});
    };
    for (unsigned i = 0; i < 16; ++i)
        if (!check(4, i % 8, i >= 8, i >= 8)) return false;
    palette[7] = 12;
    // The geometry is reusable but this palette must be applied immediately.
    if (!check(4, 0, false, true)) return false;
    palette[7] = 11;
    remap[11] = 38;
    if (!check(4, 0, true, true) || !check(64, 0, false, false) || !check(64, 0, true, true)) return false;

    // Fill all four pages, promote the oldest entry, then evict its neighbor.
    Dx11VoxelRaster full;
    const auto visit = [&](unsigned x, bool hit) {
        layer.origin = FixedXY(x << 8, 30 << 8);
        const auto before = full.Get_Residency_Stats().depthHits;
        auto* view = full.Project(device, context, {&layer, 1});
        if (!view || full.Get_Residency_Stats().depthHits != before + hit) return false;
        if (!hit) return true;
        return Check_Staging(device, context, *view, [&](std::span<const unsigned> pixels) {
            return pixels[30 * 256 + x] == 0x550bu && pixels[30 * 256 + x + 1] == 0x550bu;
        });
    };
    for (unsigned i = 0; i < 128; ++i) if (!visit(i, false)) return false;
    return visit(0, true) && visit(128, false) && visit(0, true) && visit(1, false)
        && visit(32, true) && visit(64, true) && visit(127, true) && visit(128, true);
}

bool CheckDepthTiles(ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display;
    // Two bitsets per column, a partial tile, a dispatch boundary and rows
    // with the same owner. Verify both bytes, including linear x=255 writes.
    Fixture model{37, 17, 33, false, false};
    for (unsigned col = 0; col < 37 * 17; ++col) {
        if (col % 17 == 0) continue;
        model.AddColumn(col, {0, 33, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
            17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 33});
    }
    auto input = model.View();
    input.colorOnly = true;
    input.origin = FixedXY(42 << 8, 249 << 8);
    input.stepX = FixedXY(0xff00, 0);
    input.stepY = FixedXY(0, 0x4000);
    input.stepZ = FixedXY(0x80, 0x90);
    input.depth = {0x200, 0x7d00, 0x243, 0x371, true};
    Dx11VoxelRaster raster;
    const auto check = [&] {
        if (!CheckBakedPart(device, context, {input, 0, 0, 256, 256, 0, 0})) return false;
        std::vector<unsigned> expected(Dx11VoxelRaster::Pixels);
        for (unsigned col = 0; col < 37 * 17; ++col) {
            if (col % 17 == 0) continue;
            for (unsigned i = 0; i < 33; ++i) {
                const auto x = ((input.origin >> 8) - col % 37 + i / 2) & 255;
                const auto y = (249 + (col / 37) * 64 + ((i * 0x90) >> 8)) & 255;
                const auto z = ((input.depth.origin + (col % 37) * 0x7d00 + (col / 37) * 0x243 + i * 0x371) >> 8) & 255;
                const auto pixel = y * 256 + x;
                if (z <= (expected[pixel] >> 8)) continue;
                const auto color = input.reverse ? 33 - i : 1 + i;
                expected[pixel] = (z << 8) | color;
                if (pixel + 1 < expected.size()) expected[pixel + 1] = expected[pixel];
            }
        }
        const std::array pair{input, input};
        auto* view = raster.Project(device, context, pair);
        return view && Check_Staging(device, context, *view, [&](std::span<const unsigned> actual) {
            return actual.size() == expected.size() * 2
                && std::ranges::equal(actual.first(expected.size()), expected)
                && std::ranges::equal(actual.last(expected.size()), expected);
        });
    };
    if (!check() || !check() || raster.Get_Residency_Stats().depthHits != 3) return false;
    input.depth.origin = 0x8800;
    if (!check()) return false;
    input.origin = FixedXY(255 << 8, 249 << 8);
    input.reverse = true;
    if (!check() || raster.Get_Residency_Stats().depthHits != 5) return false;

    Fixture lit{1, 1, 1, false, true};
    lit.input.origin = FixedXY(9 << 8, 4 << 8);
    lit.AddColumn(0, {0, 1, 7, 0, 1});
    auto layer = lit.View();
    layer.depth = {0x5500, 0, 0, 0, true};
    std::array<unsigned char, 32 * 256> palette{};
    std::array<unsigned char, 256> normals{};
    layer.palette = palette;
    layer.normalShades = normals;
    const auto verify = [&](unsigned char value) {
        Output expected{};
        expected[4 * 256 + 9] = expected[4 * 256 + 10] = value;
        auto* view = raster.Project(device, context, {&layer, 1});
        return view && Compare(device, context, *view, {&expected, 1});
    };
    palette[7] = 1;
    if (!verify(1) || !verify(1)) return false;
    palette[7] = 2;
    palette[256 + 7] = 3;
    palette[256 + 8] = 4;
    if (!verify(2)) return false;
    normals[0] = 1;
    if (!verify(3)) return false;
    lit.data[layer.columnData + 2] = 8;
    return verify(4);
}

bool CheckLocalLighting(ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display;
    LocalLights lights;
    lights.Configure(true, 1);
    lights.Begin(10);
    lights.Add({150,110,8,150,110,8,80,0xffaa55,1.f});
    const auto right = lights.Incident(120,110,8);
    if (right.x < 4 || right.y || right.z || lights.Incident(120,110,140).Active() ||
        lights.Incident(120+16384,110,8).Active()) return false;
    lights.Begin(11);
    if (lights.Incident(120,110,8).Active()) return false;
    // Exercise the second and third mask words and a beam crossing x=0.
    for (int i=0; i<128; ++i) lights.Add({500,500,0,500,500,0,32,0xffffff,1.f});
    lights.Add({-10,0,8,-10,220,8,48,0x00ff00,1.f});
    const auto left = lights.Incident(0,110,8);
    if (left.x >= 0 || left.y || left.z || lights.Incident(120,110,8).Active()) return false;

    voxelLightNormals[3][1][0] = 1;
    voxelLightNormals[3][2][0] = -1;
    Fixture model{1,1,4,false,true};
    model.input.origin = FixedXY(20 << 8, 40 << 8);
    model.input.stepX = FixedXY(0x100,0);
    model.input.stepZ = FixedXY(0,0x100);
    model.AddColumn(0, {0,4,7,1,7,2,8,1,9,1,4});
    auto layer = model.View();
    std::array<unsigned char,32*256> palette{};
    std::array<unsigned char,256> normals{};
    layer.palette = palette;
    layer.normalShades = normals;
    layer.normalType = 4;
    palette[7] = 11;
    palette[9] = 13;
    for (int i=1; i<32; ++i) {
        palette[i*256+7] = 12;
        palette[i*256+8] = 14; // Must not turn a transparent pixel opaque.
    }
    Dx11VoxelRaster raster, cached;
    auto source = Freeze(layer.bytes);
    std::array<std::uint8_t, 256> translation{};
    for (unsigned i = 0; i < translation.size(); ++i) translation[i] = std::uint8_t(i);
    const auto verify = [&](VoxelIncidentLight light, int front, int back) {
        layer.incident = light;
        Output expected{};
        for (int offset=0; offset <= int(layer.depth.enabled); ++offset) {
            expected[40*256+20+offset] = std::uint8_t(front);
            expected[41*256+20+offset] = std::uint8_t(back);
            expected[43*256+20+offset] = 13; // Highlight cannot erase an opaque index.
        }
        auto* view = raster.Project(device,context,{&layer,1});
        if (!view || !Compare(device,context,*view,{&expected,1})) return false;
        VoxelProjectionPart part{layer, 0, 0, 256, 256, 0, 0};
        part.layer.bytes = source->Bytes();
        part.layer.model = &source;
        VoxelProjectionInput input{};
        input.indexTranslation = translation;
        input.parts = {&part, 1};
        input.incident = light;
        input.gloss = layer.gloss;
        cached.Begin_Atlas_Scene();
        view = cached.Project(device,context,{&input,1});
        if (!view || !Compare(device,context,*view,{&expected,1})) return false;
        if (layer.depth.enabled) return true;
        // Different transform key, same one-column result. Force the compact
        // projection path and verify that local light is applied exactly once.
        part.layer.stepY += 7;
        cached.Begin_Atlas_Scene(0);
        view = cached.Project(device,context,{&input,1});
        return view && Compare(device,context,*view,{&expected,1});
    };
    if (!verify({},11,11) || !verify(right,12,11) || !verify(left,11,12)) return false;
    layer.strideX = -1;
    if (!verify(right,11,12)) return false;
    layer.stepX = FixedXY(0xff00,0);
    layer.depth = {0x5500,0,0,0,true};
    if (!verify({},11,11) || !verify(right,12,11) || !verify(left,11,12) ||
        !verify({},11,11) || raster.Get_Residency_Stats().depthHits != 1) return false;
    layer.gloss={1,0,0,1};
    if (!verify({},12,11) || !verify({},12,11) || raster.Get_Residency_Stats().depthHits != 2) return false;
    layer.gloss={-1,0,0,1};
    if (!verify({},11,12)) return false;
    layer.gloss={};
    if (!verify({},11,11)) return false;
    // Compare full depth/color output with the ordinary ordered path. The
    // second layer faces the opposite way, so it needs its own light vector.
    {
        Dx11VoxelRaster ordered, baked;
        VoxelProjectionPart part{layer, 0, 0, 256, 256, 0, 0};
        part.layer.bytes = source->Bytes();
        auto second = VoxelLayerTransform::From(layer);
        second.origin += 16u << 8;
        second.strideX = 1;
        if (!part.extra.Assign({&second, 1})) return false;
        VoxelProjectionInput input{};
        input.parts = {&part, 1};
        std::vector<unsigned> reference;
        unsigned hits = 0;
        for (auto light : {right, left, VoxelIncidentLight{}, right}) {
            input.incident = light;
            input.gloss = hits == 2 ? VoxelGloss{1, 0, 0, 1} : VoxelGloss{};
            part.layer.model = nullptr;
            auto* view = ordered.Project(device, context, {&input, 1});
            if (!view || !Check_Staging(device, context, *view, [&](std::span<const unsigned> pixels) {
                reference.assign(pixels.begin(), pixels.end());
                return (pixels[40*256+20] & 255) && (pixels[40*256+36] & 255);
            })) return false;
            part.layer.model = &source;
            baked.Begin_Atlas_Scene();
            view = baked.Project(device, context, {&input, 1});
            if (!view || baked.Get_Residency_Stats().depthHits != hits ||
                !Check_Staging(device, context, *view, [&](std::span<const unsigned> pixels) {
                    return std::ranges::equal(reference, pixels);
                })) return false;
            ++hits;
        }
    }
    // Naval combat peaked at 112 planes. Vary per-draw illumination across
    // all reset words without regenerating geometry or sharing final colors.
    {
        VoxelProjectionPart part{layer, 20, 40, 2, 4, 20, 40};
        part.layer.bytes = source->Bytes();
        part.layer.model = &source;
        std::vector<VoxelProjectionInput> ships(112);
        // Software replay contains the base palette only. Check the same
        // directional colors as the individual GPU draws above.
        std::vector<Output> expected(ships.size());
        for (unsigned i = 0; i < ships.size(); ++i) {
            auto& ship = ships[i];
            ship.parts = {&part, 1};
            ship.indexTranslation = translation;
            if (i % 4 == 0) ship.gloss = {1,0,0,1};
            else if (i % 4 == 1) ship.incident = left;
            else if (i % 4 == 2) ship.incident = right;
            for (unsigned x : {20u, 21u}) {
                expected[i][40*256+x] = (i & 1) ? 11 : 12;
                expected[i][41*256+x] = i % 4 == 1 ? 12 : 11;
                expected[i][43*256+x] = 13;
            }
        }
        Dx11VoxelRaster fleet;
        fleet.Begin_Atlas_Scene(1);
        // Growing from 70 to 79 must reuse the same output allocation.
        const auto draw = [&](unsigned count) {
            return fleet.Project(device, context, std::span{ships}.first(count));
        };
        ComPtr<ID3D11ShaderResourceView> first = draw(70);
        if (!first || draw(79) != first.Get()) return false;
        auto* view = draw(unsigned(ships.size()));
        if (!view || view == first.Get() || !Compare(device, context, *view, expected)) return false;
        const auto stats = fleet.Get_Residency_Stats();
        if (stats.atlasBakes != 1 || stats.atlasHits != 70 + 79 + ships.size()-1) return false;
    }
    layer.normalType = 0;
    return verify(right,11,11) && cached.Get_Residency_Stats().atlasHits >= 8;
}

bool CheckFilteredPoses(ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display;
    Fixture hull{1, 1, 3, false, false};
    hull.input.origin = FixedXY(20 << 8, 70 << 8);
    hull.input.stepZ = FixedXY(0x100, 0);
    hull.AddColumn(0, {0, 3, 11, 0, 12, 0, 13, 0, 3});
    VoxelProjectionPart p{hull.View(),20,70,3,1,0,0};
    std::array parts{p,p,p};
    parts[1].destX=15; parts[1].destY=16;
    parts[2].destX=253; parts[2].destY=255;
    std::array<std::uint8_t,256> translation{};
    translation[0]=77; // Transparent gaps must not consult the remap.
    translation[11]=255;
    translation[12]=126;
    translation[13]=81;
    VoxelProjectionInput raw{};
    raw.parts=parts;
    raw.indexTranslation=translation;
    Output original{}, replay{};
    Replay_Voxel_Projection(raw, original);
    if (!original[0] || !original.back()) return false;

    auto copy = parts;
    auto other = raw;
    other.parts = copy;
    if (!VoxelPose::Same(raw,other,0) || VoxelPose::Same(raw,other,1)) return false;
    ++copy[1].layer.origin;
    if (VoxelPose::Same(raw,other,0)) return false;
    copy = parts;
    auto edited = hull.data;
    edited.back() ^= 1;
    copy[2].layer.bytes = edited;
    if (VoxelPose::Same(raw,other,0)) return false;
    // Matching silhouettes alone cannot identify the projected ground mask.
    {
        auto first = std::make_shared<VoxelShadowProjection>();
        first->columns = first->rows = 2;
        first->endOffsets = {1,2,3,4};
        first->contour = std::make_shared<VoxelProjectionInput>(raw);
        auto second = std::make_shared<VoxelShadowProjection>(*first);
        VoxelProjectionInput a{}, b{};
        a.shadow = first;
        b.shadow = second;
        if (!VoxelPose::Same(a,b,0)) return false;
        ++second->left;
        if (VoxelPose::Same(a,b,0)) return false;
        --second->left;
        ++second->endOffsets.back();
        if (VoxelPose::Same(a,b,0)) return false;
        --second->endOffsets.back();
        second->reusable = true;
        if (VoxelPose::Same(a,b,0)) return false;
        second->reusable = false;
        second->contour = std::make_shared<VoxelProjectionInput>(other);
        if (VoxelPose::Same(a,b,0)) return false;
    }
    VoxelWindow window;
    if (!window.Append(127,1) || window.Append(2,1) || !window.Append(1,1) || window.Append(1,0)) return false;
    window = {};
    if (!window.Append(192,1) || window.Append(1,1)) return false;
    window = {};
    for (unsigned slot=0; slot<Dx11VoxelRaster::MaxSlots; ++slot)
        if (!window.Append(1,1)) return false;
    if (window.Append(1,1)) return false;
    window = {};
    if (!window.Append(1,VoxelWindow::MaxBytes) || window.Append(1,0)) return false;

    Dx11VoxelRaster raster, cached;
    auto model = Freeze(p.layer.bytes);
    for (auto& part : parts) {
        part.layer.model = &model;
        part.layer.bytes = model->Bytes();
    }
    for (int r=1; r<=3; ++r) {
        auto filtered = raw;
        filtered.shadowRadius = r;
        // Independent 2-D reference: do not round either intermediate pass.
        Output expected{};
        const int side = r+1, divisor = side*side*side*side;
        for (int y=0; y<256; ++y) for (int x=0; x<256; ++x) {
            int sum = 0;
            for (int j=-r; j<=r; ++j) for (int i=-r; i<=r; ++i)
                if (unsigned(x+i)<256 && unsigned(y+j)<256)
                    sum += original[(y+j)*256+x+i]*(side-std::abs(i))*(side-std::abs(j));
            expected[y*256+x] = std::uint8_t((sum+divisor/2)/divisor);
        }
        Replay_Voxel_Projection(filtered,replay);
        if (replay != expected) return false;
        // Check stale scratch between a filtered shadow and an ordinary body.
        const std::array pair{filtered,raw};
        const std::array outputs{expected,original};
        // All four corners of the bounding rectangle are addressable here.
        // Swap slots without a clear: the body must erase the shadow fringe.
        const std::array swapped{raw,filtered};
        const std::array swappedOutputs{original,expected};
        for (auto* target : {&raster, &cached}) {
            if (target == &cached) cached.Begin_Atlas_Scene();
            auto* view = target->Project(device, context, pair);
            if (!view || !Compare(device, context, *view, outputs)) return false;
            view = target->Project(device, context, swapped, Dx11VoxelRaster::Reads::CompositeBounds);
            if (!view || !Compare(device, context, *view, swappedOutputs)) return false;
        }
    }
    if (cached.Get_Residency_Stats().atlasBakes != 1 || cached.Get_Residency_Stats().atlasHits != 35) return false;
    raw.shadowRadius = 4;
    return !Is_Valid_Voxel_Projection(raw);
}

bool CheckShadows(ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace YR::Display;
    Fixture hull{1, 1, 3, false, false};
    hull.input.origin = FixedXY(20 << 8, 70 << 8);
    hull.input.stepZ = FixedXY(0x100, 0);
    hull.AddColumn(0, {0, 3, 11, 0, 0, 0, 13, 0, 3});
    VoxelProjectionPart part{hull.View(), 20, 70, 3, 1, 129, 125};
    std::array<std::uint8_t, 256> colors{};
    colors[11] = 45;
    colors[13] = 46;
    auto body = std::make_shared<VoxelProjectionInput>();
    body->parts = {&part, 1};
    body->indexTranslation = colors;
    auto mask = std::make_shared<VoxelShadowProjection>();
    mask->origin = FixedXY(0xff80, 0x7fff);
    mask->stepX = FixedXY(0x0100, 0);
    mask->stepY = FixedXY(0, 0x0100);
    mask->columns = 3;
    mask->rows = 2;
    mask->endOffsets.resize(24);
    std::fill_n(mask->endOffsets.begin() + 12, 8, 0xff);
    mask->left = 129;
    mask->top = -2;
    mask->contour = body;
    mask->reusable = true;
    VoxelProjectionInput shadow{};
    shadow.shadow = mask;
    Output expected{}, replay;
    expected[127 * 256 + 255] = 1;
    expected[128 * 256] = 1; // Linear second pixel wraps onto the next row.
    expected[127 * 256 + 1] = 1; // The hole in the body remains shadowed.
    expected[128 * 256 + 1] = expected[128 * 256 + 2] = 1;
    Replay_Voxel_Projection(shadow, replay);
    if (expected != replay) return false;
    Dx11VoxelRaster raster;
    const std::array pair{*body, shadow};
    std::array<Output, 2> pairExpected{};
    pairExpected[0][125 * 256 + 129] = 45;
    pairExpected[0][125 * 256 + 131] = 46;
    pairExpected[1] = expected;
    auto* view = raster.Project(device, context, pair);
    if (!view || !Compare(device, context, *view, pairExpected)) return false;
    view = raster.Project(device, context, {&shadow, 1});
    const auto stats = raster.Get_Residency_Stats();
    if (!view || !Compare(device, context, *view, {&expected, 1})
        || stats.shadowProjections != 1 || stats.shadowHits != 1 || stats.contourReuses != 1) return false;

    auto plain = std::make_shared<VoxelShadowProjection>(*mask);
    plain->contour.reset();
    plain->reusable = false;
    VoxelProjectionInput plainInput{};
    plainInput.shadow = plain;
    auto filled = expected;
    filled[127 * 256] = filled[127 * 256 + 2] = 1;
    Dx11VoxelRaster rebuilt;
    const std::array separate{plainInput, shadow};
    const std::array detachedExpected{filled, expected};
    view = rebuilt.Project(device, context, separate);
    if (!view || !Compare(device, context, *view, detachedExpected)) return false;
    // Poison every plane, including the spare beyond the four reset words.
    // Check both sides of each word boundary and an untouched gap.
    Dx11VoxelRaster selective;
    auto uncached = std::make_shared<VoxelShadowProjection>(*mask);
    uncached->reusable = false;
    std::vector<VoxelProjectionInput> window(Dx11VoxelRaster::MaxSlots, *body);
    window[0].shadow = uncached;
    window[0].parts = {};
    window[0].indexTranslation = {};
    for (unsigned i : {31u,32u,63u,64u,95u,96u}) window[i] = plainInput;
    window.back() = window[0];
    view = selective.Project(device, context, window);
    if (!view) return false;
    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    constexpr unsigned size = Dx11VoxelRaster::Pixels;
    std::vector<unsigned> stale((window.size() + 1) * size, ~0u);
    context.UpdateSubresource(resource.Get(), 0, nullptr, stale.data(), 0, 0);
    view = selective.Project(device, context, window, Dx11VoxelRaster::Reads::CompositeBounds);
    if (!view || !Check_Staging(device, context, *view, [&](std::span<const std::uint32_t> pixels) {
        if (pixels.size() < stale.size() || pixels[size] != ~0u) return false;
        for (unsigned slot : {0u, 31u, 32u, 63u, 64u, 95u, 96u, 126u, 127u, 128u}) {
            const auto& ref = slot == 0 || slot == 127 ? expected :
                (slot == 126 || slot == 128 ? pairExpected[0] : filled);
            for (unsigned i = 0; i < size; ++i)
                if ((pixels[slot * size + i] & 255u) != ref[i]) return false;
        }
        return true;
    })) return false;
    plain->endOffsets.pop_back();
    return !Is_Valid_Voxel_Projection(plainInput);
}

bool CheckVehicleParts(ID3D11Device& device, ID3D11DeviceContext& context)
{
    Fixture hull{1, 1, 6, false, false};
    hull.input.origin = FixedXY(20 << 8, 70 << 8);
    hull.input.stepZ = FixedXY(0x100, 0);
    hull.AddColumn(0, {0, 6, 11, 0, 12, 0, 13, 0, 14, 0, 15, 0, 16, 0, 6});
    Fixture turret{1, 1, 3, false, false};
    turret.input.origin = FixedXY(18 << 8, 67 << 8);
    turret.input.stepZ = FixedXY(0x100, 0);
    turret.AddColumn(0, {0, 3, 21, 0, 0, 0, 22, 0, 3});
    Fixture barrel{1, 1, 3, true, false};
    barrel.input.origin = FixedXY(12 << 8, 66 << 8);
    barrel.input.stepZ = FixedXY(0x100, 0);
    barrel.AddColumn(0, {0, 3, 31, 0, 32, 0, 33, 0, 3});

    std::array<std::uint8_t, 256> translation{};
    for (unsigned i = 1; i < translation.size(); ++i) translation[i] = static_cast<std::uint8_t>(i + 80);
    translation[21] = 0; // A nonzero texel mapped to zero still replaces the earlier part.
    const YR::Display::VoxelProjectionPart hullPart{hull.View(), 20, 70, 6, 1, 129, 125};
    const YR::Display::VoxelProjectionPart turretPart{turret.View(), 18, 67, 3, 1, 131, 125};
    const YR::Display::VoxelProjectionPart barrelPart{barrel.View(), 13, 65, 2, 2, 133, 124};
    const std::array rear{hullPart, barrelPart, turretPart};
    const std::array front{hullPart, turretPart, barrelPart};
    VoxelProjectionInput rearView{}, frontView{};
    rearView.parts = rear;
    rearView.indexTranslation = translation;
    frontView.parts = front;
    frontView.indexTranslation = translation;

    Output rearExpected{}, frontExpected{};
    constexpr auto start = 125 * Dx11VoxelRaster::Width + 129;
    constexpr std::array<std::uint8_t, 6> rearRow{91, 92, 0, 94, 102, 111};
    constexpr std::array<std::uint8_t, 6> frontRow{91, 92, 0, 94, 112, 111};
    std::ranges::copy(rearRow, rearExpected.begin() + start);
    std::ranges::copy(frontRow, frontExpected.begin() + start);
    Output replay;
    YR::Display::Replay_Voxel_Projection(rearView, replay);
    if (rearExpected != replay) return false;
    YR::Display::Replay_Voxel_Projection(frontView, replay);
    if (frontExpected != replay) return false;

    // Fill the layer budget with 64 two-part slots. Exercise the baked path across
    // several dispatches, including a hole and a winning remap to zero.
    {
        auto body = Freeze(hullPart.layer.bytes);
        auto top = Freeze(turretPart.layer.bytes);
        std::array pair{hullPart, turretPart};
        pair[0].layer.bytes = body->Bytes();
        pair[0].layer.model = &body;
        pair[1].layer.bytes = top->Bytes();
        pair[1].layer.model = &top;
        auto two = frontView;
        two.parts = pair;
        std::vector<VoxelProjectionInput> full(Dx11VoxelRaster::MaxLayers / 2, two);
        Dx11VoxelRaster cached;
        cached.Begin_Atlas_Scene();
        if (!CheckResidentProjection(cached, device, context, full, "two-part full window")
            || !cached.Get_Residency_Stats().atlasDispatches) return false;
        full.back() = rearView;
        if (cached.Project(device, context, full)) return false; // 129 layers.
        full.assign(Dx11VoxelRaster::MaxSlots + 1, turret.View());
        if (cached.Project(device, context, full)) return false; // Over the slot limit.
    }
    Dx11VoxelRaster raster;
    const auto inputs = std::array{frontView, turret.View(), rearView, frontView};
    const std::array expected{frontExpected, turret.Software(), rearExpected, frontExpected};
    auto* texture = raster.Project(device, context, inputs);
    if (!texture || !Compare(device, context, *texture, expected)) return false;
    const std::array reversed{rearView, frontView};
    const std::array reorderedExpected{rearExpected, frontExpected};
    // Even if the scene only reads composite crops, the raw turret needs
    // a zero-filled plane. Reuse a slot previously populated by a hull.
    const std::array direct{turret.View(), rearView};
    // One raw plane out of four allocated uses the sparse reset. Slot 1
    // overwrites its entire composite bounds, leaving the preceding turret
    // outside that rectangle untouched. The FullSlot call below must erase it.
    auto croppedRear = rearExpected;
    croppedRear[67 * Dx11VoxelRaster::Width + 18] = 21;
    croppedRear[67 * Dx11VoxelRaster::Width + 20] = 22;
    const std::array directExpected{turret.Software(), croppedRear};
    texture = raster.Project(device, context, direct, Dx11VoxelRaster::Reads::CompositeBounds);
    if (!texture || !Compare(device, context, *texture, directExpected)) return false;
    texture = raster.Project(device, context, reversed);
    const auto alignedSize = [](const Fixture& part) { return (static_cast<unsigned>(part.data.size()) + 3u) & ~3u; };
    const auto residentBytes = alignedSize(hull) + alignedSize(turret) + alignedSize(barrel);
    std::array<VoxelProjectionInput, Dx11VoxelRaster::MaxLayers / front.size() + 1> overCapacity;
    overCapacity.fill(frontView);
    return texture && Compare(device, context, *texture, reorderedExpected)
        && CheckResidencyStats(raster, 3, residentBytes, 3, residentBytes, "vehicle part reuse across groups and draws")
        && !raster.Project(device, context, overCapacity);
}

} // namespace

int main(int argc, char** argv)
{
    const bool timing = argc == 3 && std::string_view(argv[2]) == "transient";
    if (argc != 2 && !timing) return 2;
    const std::string_view driver = argv[1];
    const bool lowPower = driver == "power-saving";
    if (driver != "warp" && driver != "hardware" && !lowPower) return 2;
    const bool hardware = driver != "warp";
    ComPtr<IDXGIAdapter1> preferred;
    if (lowPower) {
        ComPtr<IDXGIFactory6> factory;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) ||
            FAILED(factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_MINIMUM_POWER,
                IID_PPV_ARGS(&preferred)))) return 77;
    }
    const auto type = lowPower ? D3D_DRIVER_TYPE_UNKNOWN : hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDevice(preferred.Get(), type, nullptr, 0, &level, 1, D3D11_SDK_VERSION,
            device.GetAddressOf(), nullptr, context.GetAddressOf()))) {
        return hardware ? 77 : 1;
    }
    if (!CheckTransientBatch(*device.Get(), *context.Get(), timing)) {
        std::fputs("Transient voxel batch mismatch\n", stderr);
        return 1;
    }
    if (timing) return 0;
    if (!CheckProjection(*device.Get(), *context.Get())) return 1;
    if (!CheckColorOnly(*device.Get(), *context.Get())) {
        std::fputs("One-byte VXL projection mismatch\n", stderr);
        return 1;
    }
    if (!CheckModelReuse(*device.Get(), *context.Get(), preferred.Get(), type)) return 1;
    if (!CheckAnimatedDepth(*device.Get(), *context.Get())) {
        std::fputs("Animated depth cache mismatch\n", stderr);
        return 1;
    }
    if (!CheckBufferedDepth(*device.Get(), *context.Get()) || !CheckDepthTiles(*device.Get(), *context.Get())) {
        std::fputs("Buffered neighbor write, dispatch or layer order mismatch\n", stderr);
        return 1;
    }
    if (!CheckLocalLighting(*device.Get(), *context.Get())) {
        std::fputs("Local VXL direction, coverage or transient pose mismatch\n", stderr);
        return 1;
    }
    if (!CheckFilteredPoses(*device.Get(), *context.Get())) {
        std::fputs("Voxel pose or filtered projection mismatch\n", stderr);
        return 1;
    }
    if (!CheckShadows(*device.Get(), *context.Get())) {
        std::fputs("Voxel contour, cached shadow or detached shadow mismatch\n", stderr);
        return 1;
    }
    if (!CheckAtlasLifetime(*device.Get(), *context.Get(), hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP)) {
        std::fputs("Atlas eviction or lifetime check failed.\n", stderr);
        return 1;
    }
    if (!CheckBakedTile(*device.Get(), *context.Get())) {
        std::fputs("Baked tile crop, lighting or generation check failed.\n", stderr);
        return 1;
    }
    if (!CheckGenerations(*device.Get(), *context.Get())) return 1;
    if (!CheckModelCountLimit(*device.Get(), *context.Get(), false)) return 1;
    if (!CheckModelCountLimit(*device.Get(), *context.Get(), true)) return 1;
    if (!CheckModelByteLimit(*device.Get(), *context.Get())) return 1;
    if (!CheckScene(*device.Get(), *context.Get())) return 1;
    if (!CheckLayeredPart(*device.Get(), *context.Get())) {
        std::fputs("Layered vehicle overwrite or capacity check failed\n", stderr);
        return 1;
    }
    if (!CheckVehicleParts(*device.Get(), *context.Get())) {
        std::fputs("Vehicle part composition failed\n", stderr);
        return 1;
    }
    std::puts("LRU model replacement matched projected pixels at both the entry and byte limits");
    std::printf("%s VXL compute matched x64 production raster across 4 layers and atlas clearing\n",
        hardware ? "Hardware D3D11" : "WARP D3D11");
    std::puts("Mixed SHP and VXL composition and VXL-only composition matched expected color and depth");
    std::puts("Direct and composite VXL layer overwrite, order limits, crop, index translation, residency and replay matched");
    return 0;
}
