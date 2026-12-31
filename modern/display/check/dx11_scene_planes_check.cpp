// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef YR_MODERN_BUILD
// The game-linked variant links the production queue with a replay allocation
// switch. Only the raster object uses the standalone upload hooks.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_rect.h"
#include "globals.h"
#include "goptions.h"
#include "ionblast.h"
#include "_rules.h"
#include "rules.h"
#include "scenario.h"
#include "infantry.h"
#include "wave.h"
#include "weapon.h"
#include "tactical.h"
extern Rect TacticalDimensions;
#include "game/gpu_sprite_test.h"
#include "game/gpu_world_frame.h"
#include "display/render_budget.h"
#include "game/common_scenario.h"
#include "display/check/actor_replay.h"
#include "display.h"
#include "game/gpu_radar.h"
#include "game/gpu_chrono.h"
#include "palette_bank.h"
#include <thread>
#include "game/gpu_depth_ring.h"
#include "game/gpu_alpha_surface.h"
#include "game/gpu_scene_effects.h"
#include "display/gpu_surface_trace.h"
#include "display/dx11_presenter.h"
#include "polygon.h"
#include "abuffer.h"
#include "dsurface.h"
#include "_surface.h"
extern HANDLE DAT_00B78168;
bool failReplayAllocation = false;
#endif
#include "../dx11_sprite_raster.h"
#include "../raster_preparation.h"
#include "../../game/gpu_row_snapshot.h"
#include "../../game/gpu_table_snapshot.h"
#include "../dx11_scene_effects.h"
#include "../bloom_settings.h"
#include "../raster_upload_trace.h"

#include <d3d11.h>
#include <d3d11_1.h>
#include <wrl/client.h>

#include <algorithm>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <xmmintrin.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <random>
#include <vector>

namespace YR::Display {
bool Check_Raster_Input(const SpriteRasterInput& input);
void Set_Native_Scene_Plane_Checks(void (*upload)(unsigned bytes) noexcept, bool (*allocate)() noexcept) noexcept;
void Set_Terrain_History_Check(void (*check)(unsigned, unsigned, unsigned) noexcept) noexcept;
void Set_Terrain_Stream_Check(void (*upload)(unsigned bytes) noexcept) noexcept;
void Set_Command_Upload_Check(void (*upload)(unsigned bytes) noexcept) noexcept;
void Set_Index_Upload_Check(void (*upload)(unsigned bytes) noexcept) noexcept;
void Set_Bin_Preparation_Check(void (*notify)(bool ready) noexcept) noexcept;
void Set_Upload_Phase_Check(void (*mark)(unsigned phase) noexcept) noexcept;
void Set_Upload_Ready_Check(HRESULT (*poll)(unsigned slot) noexcept) noexcept;
void Set_Batch_Buffer_Check(HRESULT (*allocate)(UINT bytes) noexcept) noexcept;
}

namespace {

using Microsoft::WRL::ComPtr;
using namespace YR::Display;

constexpr unsigned SpriteZ = 100;
constexpr unsigned Unlit = 0xf800;
constexpr unsigned Lit = 0x07e0;
constexpr std::array rows{SpriteRasterRow{0, 1, SpriteRasterRow::FlatDepth, SpriteZ}};
constexpr std::array bytes{1u};
constexpr auto tables = [] {
    std::array<unsigned, 768> table{};
    table[17] = 256;
    table[257] = Unlit;
    table[513] = Lit;
    return table;
}();

std::array<unsigned, 3 * 64> uploads{};
unsigned uploadCount = 0;
unsigned allocationCount = 0;
unsigned allocationLimit = 3;

void CountUpload(unsigned size) noexcept
{
    if (uploadCount < uploads.size()) uploads[uploadCount] = size;
    ++uploadCount;
}

bool AllowAllocation() noexcept
{
    return ++allocationCount <= allocationLimit;
}

int Fail(const char* stage, const char* reason)
{
    std::fprintf(stderr, "%s: %s\n", stage, reason);
    return 1;
}

int CheckAllocations(unsigned expected, const char* stage)
{
    if (allocationCount == expected) return 0;
    std::fprintf(stderr, "%s: expected %u allocation attempts, got %u\n", stage, expected, allocationCount);
    return 1;
}

struct Device {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;

    HRESULT Create(D3D_DRIVER_TYPE driver, bool benchmark = false)
    {
        // A hybrid laptop may default to its integrated GPU. Only explicit
        // measurements select an adapter. Do not alter game or CI preferences.
        ComPtr<IDXGIAdapter1> selected;
        char id[10]{};
        const auto count = benchmark && driver == D3D_DRIVER_TYPE_HARDWARE ?
            GetEnvironmentVariableA("YR_X64_BENCH_ADAPTER", id, sizeof(id)) : 0;
        if (count) {
            const auto parse = [](const char* s, unsigned& value) {
                const auto result = std::from_chars(s, s + 4, value, 16);
                return result.ec == std::errc{} && result.ptr == s + 4;
            };
            unsigned vendor, product;
            if (count != 9 || id[4] != ':' || !parse(id, vendor) || !parse(id + 5, product)) return E_INVALIDARG;
            ComPtr<IDXGIFactory1> factory;
            HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()));
            if (FAILED(hr)) return hr;
            for (UINT i = 0; ; ++i) {
                hr = factory->EnumAdapters1(i, selected.ReleaseAndGetAddressOf());
                if (FAILED(hr)) return hr;
                DXGI_ADAPTER_DESC1 desc{};
                if (SUCCEEDED(selected->GetDesc1(&desc)) && desc.VendorId == vendor && desc.DeviceId == product)
                    break;
            }
            driver = D3D_DRIVER_TYPE_UNKNOWN;
        }
        constexpr D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
        return D3D11CreateDevice(selected.Get(), driver, nullptr, 0, &level, 1, D3D11_SDK_VERSION,
            device.GetAddressOf(), nullptr, context.GetAddressOf());
    }
};

struct Scene {
    Scene(unsigned w, unsigned h, unsigned short colorSeed)
        : width(w), height(h), stride(w + 5), color(stride * h, 0xdead), depth(w * h), alpha(w * h),
          command{static_cast<int>(w) - 2, static_cast<int>(h) - 2, 1, 1, 0, 0, 256, 0, 0,
              SceneRasterMode::LitSprite, 0}
    {
        for (unsigned i = 0; i < depth.size(); ++i) {
            color[i / width * stride + i % width] = static_cast<unsigned short>(colorSeed + i);
            depth[i] = static_cast<unsigned short>(250 + i);
        }
    }

    unsigned PackedBase(unsigned i) const
    {
        return (unsigned(depth[i]) << 16) | color[i / width * stride + i % width];
    }

    SpriteRasterInput Input() const
    {
        return {width, height, {}, {}, std::span(&command, 1), rows, bytes, tables};
    }

    SpriteRasterInput Native(NativeSceneChanges changes) const
    {
        auto input = Input();
        input.planes = {color.data(), stride * sizeof(unsigned short), depth, alpha, changes};
        return input;
    }

    unsigned PlaneBytes() const { return width * height * sizeof(unsigned short); }

    unsigned width;
    unsigned height;
    unsigned stride;
    std::vector<unsigned short> color;
    std::vector<unsigned short> depth;
    std::vector<unsigned short> alpha;
    SpriteRasterCommand command;
};

int CheckPixels(Device& owner, ID3D11ShaderResourceView& view, const Scene& scene, const char* stage,
    std::optional<unsigned> highSprite = {})
{
    ComPtr<ID3D11Resource> resource;
    view.GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Buffer> output;
    if (FAILED(resource.As(&output))) return Fail(stage, "query output buffer");
    D3D11_BUFFER_DESC desc{};
    output->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    desc.StructureByteStride = 0;
    ComPtr<ID3D11Buffer> staging;
    if (FAILED(owner.device->CreateBuffer(&desc, nullptr, staging.GetAddressOf()))) return Fail(stage, "create staging buffer");
    owner.context->CopyResource(staging.Get(), output.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    if (FAILED(owner.context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map))) return Fail(stage, "map staging buffer");

    const auto* actual = static_cast<const unsigned*>(map.pData);
    const unsigned sprite = scene.command.y * scene.width + scene.command.x;
    int result = 0;
    for (unsigned i = 0; i < scene.depth.size(); ++i) {
        auto expected = scene.PackedBase(i);
        if (scene.command.mode == SceneRasterMode::LitSprite && i == sprite && scene.depth[i] > SpriteZ) {
            expected = (expected & 0xffff0000u) | (scene.alpha[i] == 17 ? Lit : Unlit);
        }
        if (scene.command.mode == SceneRasterMode::Spark && i == sprite && scene.depth[i] > SpriteZ && scene.alpha[i]) {
            const unsigned red = scene.alpha[i] < 127 ? (255u * scene.alpha[i]) >> 7 : 255u;
            expected = (expected & 0xffff0000u) | ((red >> 3) << 11);
        }
        if (highSprite)
            expected = i == sprite ? *highSprite : BGRA8::Pack(RGB8::Display565(static_cast<unsigned short>(expected))).word;
        if (actual[i] == expected) continue;
        std::fprintf(stderr, "%s at (%u,%u): expected %08X, got %08X\n", stage,
            i % scene.width, i / scene.width, expected, actual[i]);
        result = 1;
        break;
    }
    owner.context->Unmap(staging.Get(), 0);
    return result;
}

int CheckRender(Dx11SpriteRaster& raster, Device& owner, const Scene& scene,
    const SpriteRasterInput& input, std::initializer_list<unsigned> expected, const char* stage)
{
    uploadCount = 0;
    allocationCount = 0;
    auto* view = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
    if (!view) return Fail(stage, "render failed");
    if (uploadCount != expected.size() || !std::equal(expected.begin(), expected.end(), uploads.begin())) {
        std::fprintf(stderr, "%s: %u uploads, first sizes", stage, uploadCount);
        for (unsigned i = 0; i < (std::min)(uploadCount, unsigned(uploads.size())); ++i)
            std::fprintf(stderr, " %u", uploads[i]);
        std::fputc('\n', stderr);
        return Fail(stage, "unexpected plane upload counts or byte sizes");
    }
    return CheckPixels(owner, *view, scene, stage);
}

bool CanClearRect(Device& owner)
{
    ComPtr<ID3D11DeviceContext1> extended;
    D3D11_FEATURE_DATA_D3D11_OPTIONS options{};
    return SUCCEEDED(owner.device->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS, &options, sizeof(options)))
        && options.ClearView && SUCCEEDED(owner.context.As(&extended));
}

int CheckColorClear(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(19, 11, 0x3520);
    constexpr ScenePlaneRect world{1, 1, 18, 10};
    constexpr ScenePlaneRect last{17, 9, 18, 10};
    const auto full = scene.PlaneBytes();
    std::fill(scene.depth.begin(), scene.depth.end(), 0xffffu);
    for (unsigned y = world.top; y < world.bottom; ++y) {
        std::fill_n(scene.color.data() + y * scene.stride + world.left, world.right - world.left, 0x39e7);
    }
    auto input = scene.Native({1});
    input.planes.depthContent = ScenePlaneRect{};
    input.planes.world = world;
    if (CheckRender(raster, owner, scene, input, {38, 38, 18, 18, full}, "uniform world with four borders")) return 1;
    --scene.command.x;
    scene.color[9 * scene.stride + 17] = 0x0777;
    input.planes.changes = {2, 1, last};
    if (CheckRender(raster, owner, scene, input, {2}, "one RGB565 edit over a GPU fill")) return 1;
    input.planes.changes = {4, 3};
    if (CheckRender(raster, owner, scene, input, {full, full}, "mixed last row after a missed revision")) return 1;
    for (unsigned y = world.top; y < world.bottom; ++y) {
        std::fill_n(scene.color.data() + y * scene.stride + world.left, world.right - world.left, 0xf81f);
    }
    input.planes.changes = {5, 4, world};
    if (CheckRender(raster, owner, scene, input,
        CanClearRect(owner) ? std::initializer_list<unsigned>{} : std::initializer_list<unsigned>{306},
        "world-only fill preserves resident borders")) return 1;
    std::fill(scene.color.begin(), scene.color.end(), 0);
    input.planes.world = {0, 0, scene.width, scene.height};
    input.planes.changes = {6, 5, input.planes.world};
    if (CheckRender(raster, owner, scene, input, {}, "black world after mixed frame")) return 1;
    input.planes.world.bottom++;
    uploadCount = 0;
    if (raster.Render(*owner.device.Get(), *owner.context.Get(), input) || uploadCount)
        return Fail("invalid world", "accepted or modified a plane");
    return 0;
}

int CheckPauseFooter(Device& owner, Device& replacement)
{
    Dx11SpriteRaster raster;
    Scene scene(19, 11, 0x3510);
    constexpr ScenePlaneRect world{0, 0, 16, 9}, footer{0, 9, 16, 11};
    // The primary is padded. The pause page has a different pitch, including
    // the sidebar to the right of the two retained rows.
    std::fill(scene.depth.begin(), scene.depth.end(), 0xffffu);
    for (unsigned y = 0; y < world.bottom; ++y)
        std::fill_n(scene.color.data() + y * scene.stride, world.right, 0x39e7);
    auto primary = scene.color;
    std::array<unsigned short, 19 * 11> pause{};
    for (unsigned y = footer.top; y < footer.bottom; ++y)
        for (unsigned x = 0; x < footer.right; ++x)
            scene.color[y * scene.stride + x] = pause[y * scene.width + x] = static_cast<unsigned short>(0xe000 + y * 19 + x);
    auto input = scene.Native({1});
    auto& planes = input.planes;
    planes.color = primary.data();
    planes.depth = {};
    planes.world = world;
    planes.pausePixels = pause.data();
    planes.pauseArea = footer;
    const auto full = scene.PlaneBytes();
    if (CheckRender(raster, owner, scene, input, {12, 64, 54, full}, "pause footer after world clear")
        || CheckRender(raster, owner, scene, input, {}, "reuse retained pause footer")) return 1;

    planes.changes = {2, 1, {15, 9, 17, 11}};
    pause[10 * 19 + 15] = scene.color[10 * scene.stride + 15] = 0x7723;
    primary[9 * scene.stride + 16] = scene.color[9 * scene.stride + 16] = 0x1234;
    if (CheckRender(raster, owner, scene, input, {4, 4}, "edit across footer and sidebar")) return 1;
    ScenePlanePatches patches;
    patches.SetSize(scene.width, scene.height);
    planes.changes = {3, 2};
    patches.Add(planes.changes.color, {0, 0, 1, 1});
    patches.Add(planes.changes.color, {15, 10, 16, 11});
    primary[0] = scene.color[0] = 0x0821;
    pause[10 * 19 + 15] = scene.color[10 * scene.stride + 15] = 0x9923;
    if (CheckRender(raster, owner, scene, input, {2, 2}, "sparse world and footer edits")
        || CheckRender(raster, replacement, scene, input, {342, 12, 64, full}, "restore footer on new device")) return 1;
    planes.changes = {4, 3};
    if (CheckRender(raster, replacement, scene, input, {}, "unchanged footer after recovery")) return 1;

    const auto rejected = [&](ScenePlaneRect area, ScenePlaneRect kept = {}) {
        planes.pauseArea = area;
        planes.keepColor = kept;
        uploadCount = 0;
        return !raster.Render(*replacement.device.Get(), *replacement.context.Get(), input) && !uploadCount;
    };
    if (!rejected({0, 9, 20, 11}) || !rejected({0, 8, 16, 11}) || !rejected(footer, footer))
        return Fail("invalid pause footer", "accepted an out-of-bounds or overlapping source");
    planes.pausePixels = nullptr;
    if (!rejected(footer)) return Fail("pause footer", "accepted a missing page");
    planes.pauseArea = {};
    planes.changes = {5, 4, footer};
    scene.color = primary;
    return CheckRender(raster, replacement, scene, input, {64}, "return footer to primary");
}

int CheckAlphaSwitch(Device& owner)
{
    struct Mask : NativeAlphaSource {
        ComPtr<ID3D11ShaderResourceView> view;
        ID3D11ShaderResourceView* Resolve(ID3D11Device&, ID3D11DeviceContext&, unsigned, unsigned) noexcept override
        {
            return view.Get();
        }
    } mask;
    Dx11SpriteRaster raster;
    Scene scene(19, 11, 0x12ad);
    const auto full = scene.PlaneBytes();
    constexpr unsigned sprite = 9 * 19 + 17;
    scene.alpha[sprite] = 17;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = scene.width;
    desc.Height = scene.height;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R16_UINT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const D3D11_SUBRESOURCE_DATA data{scene.alpha.data(), scene.width * 2};
    ComPtr<ID3D11Texture2D> texture;
    if (FAILED(owner.device->CreateTexture2D(&desc, &data, &texture)) ||
        FAILED(owner.device->CreateShaderResourceView(texture.Get(), nullptr, &mask.view)))
        return Fail("external alpha", "create mask");
    const auto deferred = [&](NativeSceneChanges changes) {
        auto input = scene.Native(changes);
        input.planes.alpha = {};
        input.planes.alphaSource = &mask;
        return input;
    };
    if (CheckRender(raster, owner, scene, deferred({1}), {full, full}, "start on deferred alpha")) return 1;
    scene.alpha[sprite] = 0;
    allocationCount = allocationLimit = uploadCount = 0;
    if (raster.Render(*owner.device.Get(), *owner.context.Get(), scene.Native({2, 1})) ||
        allocationCount != 1 || uploadCount) return Fail("alpha allocation", "modified color or depth");
    allocationLimit = 3;
    if (CheckRender(raster, owner, scene, scene.Native({2, 1}), {full}, "retry only CPU alpha")) return 1;
    scene.alpha[sprite] = 17;
    scene.color[0] = 0x1337;
    if (CheckRender(raster, owner, scene, deferred({3, 2, {0, 0, 1, 1}}), {2}, "alpha switch with color edit"))
        return 1;
    if (CheckRender(raster, owner, scene, scene.Native({3}), {full}, "same revision source switch")) return 1;
    return CheckRender(raster, owner, scene, scene.Native({4, 3}), {}, "resident CPU alpha");
}

int CheckTerrainStream(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(19, 11, 0x4532);
    auto input = scene.Native({1});
    input.planes.terrain = {1, 1, 1, unsigned(tables.size())};
    constexpr unsigned original = sizeof(rows) + sizeof(bytes) + sizeof(tables);
    constexpr unsigned suffix = sizeof(SpriteRasterRow) + 2 * sizeof(unsigned);
    static unsigned uploaded;
    Set_Terrain_Stream_Check([](unsigned n) noexcept { uploaded += n; });
    const auto render = [&](unsigned expected, const char* stage) {
        uploaded = 0;
        auto* view = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
        if (!view || uploaded != expected) return Fail(stage, "terrain stream byte count");
        return CheckPixels(owner, *view, scene, stage);
    };
    if (render(original, "upload first terrain stream")) return 1;
    --scene.command.x;
    if (render(0, "move without transferring terrain data")) return 1;
    std::array moreRows{rows.front(), rows.front()};
    std::array moreBytes{1u, 0u};
    auto moreTables = std::vector<unsigned>(tables.begin(), tables.end());
    moreTables.push_back(0);
    input.rows = moreRows;
    input.bytes = moreBytes;
    input.tables = moreTables;
    if (render(suffix, "grow buffers preserving old prefix") ||
        render(suffix, "transient suffix remains mutable")) return 1;
    input.planes.terrain = {1, 2, 2, unsigned(moreTables.size())};
    if (render(suffix, "extend immutable prefix") || render(0, "reuse extended prefix")) return 1;
    input.planes.terrain.id = 2;
    if (render(original + suffix, "replace stream in same storage")) return 1;
    ++input.planes.terrain.rows;
    if (raster.Render(*owner.device.Get(), *owner.context.Get(), input))
        return Fail("invalid stream", "accepted out of bounds prefix");
    input.planes.terrain = {};
    if (render(original + suffix, "untracked foreground")) return 1;
    Set_Terrain_Stream_Check(nullptr);
    return 0;
}

int CheckScroll(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(19, 11, 0x3520);
    const auto full = scene.PlaneBytes();
    scene.alpha[7 * 19 + 14] = 17;
    if (CheckRender(raster, owner, scene, scene.Native({1}), {full, full, full}, "initial pan baseline")) return 1;
    const auto pan = [&](NativeSceneChanges change) {
        const auto old = scene;
        const auto& m = change.scroll;
        for (unsigned y = m.source.top; y < m.source.bottom; ++y) {
            for (unsigned x = m.source.left; x < m.source.right; ++x) {
                const auto dx = m.x + x - m.source.left, dy = m.y + y - m.source.top;
                scene.color[dy * scene.stride + dx] = old.color[y * scene.stride + x];
                scene.depth[dy * scene.width + dx] = old.depth[y * scene.width + x];
                scene.alpha[dy * scene.width + dx] = old.alpha[y * scene.width + x];
            }
        }
        return scene.Native(change);
    };
    NativeSceneChanges move{2, 1};
    move.scroll = {{1, 1, 16, 9}, 4, 3, ScenePlaneScroll::All};
    allocationLimit = 0;
    if (CheckRender(raster, owner, scene, pan(move), {full, full, full}, "scratch allocation fallback")) return 1;
    allocationLimit = 3;
    move = {3, 2};
    move.scroll = {{4, 3, 19, 11}, 1, 1, ScenePlaneScroll::All};
    if (CheckRender(raster, owner, scene, pan(move), {}, "reverse scroll") ||
        CheckAllocations(1, "first scratch") ||
        CheckRender(raster, owner, scene, scene.Native(move), {}, "do not scroll twice")) return 1;
    move = {4, 3, {5, 3, 6, 4}};
    move.scroll = {{1, 1, 16, 9}, 4, 3, ScenePlaneScroll::All};
    auto input = pan(move);
    scene.color[3 * scene.stride + 5] = 0xdead;
    if (CheckRender(raster, owner, scene, input, {2}, "apply CPU edit after scroll") ||
        CheckAllocations(0, "reused scroll scratch")) return 1;
    move = {6, 5};
    move.scroll = {{4, 3, 19, 11}, 1, 1, ScenePlaneScroll::All};
    if (CheckRender(raster, owner, scene, pan(move), {full, full, full}, "missed pan rebuild")) return 1;
    move.scroll.x = 9;
    uploadCount = 0;
    if (raster.Render(*owner.device.Get(), *owner.context.Get(), scene.Native(move)) || uploadCount)
        return Fail("scroll bounds", "invalid destination accepted");
    return 0;
}

int CheckTerrainExtra(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(19, 11, 0);
    constexpr ScenePlaneRect full{0, 0, 19, 11}, patch{17, 9, 19, 10};
    constexpr std::array extraBytes{0x01010001u, 0x04030201u};
    constexpr std::array extraRows{SpriteRasterRow{0, 4, 4, 300, 0, 0, 4}};
    std::fill(scene.color.begin(), scene.color.end(), 0x1234);
    std::fill(scene.depth.begin(), scene.depth.end(), 0xffffu);
    scene.alpha[9 * 19 + 15] = scene.alpha[0] = 17;
    scene.depth[9 * 19 + 17] = 302;
    scene.depth[9 * 19 + 18] = 304;
    scene.command = {15, 9, 4, 1, 0, 0, 256, 300, 0, SceneRasterMode::TerrainExtraDepth};
    auto input = scene.Native({1});
    input.rows = extraRows;
    input.bytes = extraBytes;
    input.planes.world = full;
    input.planes.depthContent = patch;
    // The transparent second index leaves both planes alone. The third
    // sample is behind the CPU occluder, the fourth wins at equal depth.
    auto expected = scene;
    expected.color[9 * scene.stride + 15] = Lit;
    expected.color[9 * scene.stride + 18] = Unlit;
    expected.depth[9 * 19 + 15] = 301;
    if (CheckRender(raster, owner, expected, input, {4, scene.PlaneBytes()}, "extra TMP crossing a bin")) return 1;
    // Repeat through a native terrain-only dispatch, including the partial
    // right/bottom group. Already materialized rows must preserve CPU edits.
    const SpriteRasterCommand material{0, 0, 19, 11, 1, 0, 256, 0, 0, SceneRasterMode::Terrain, 0,
        SpriteRasterCommand::NoVoxel, 0, SpriteRasterCommand::MaterializedLight};
    const std::array layers{material, material, material, scene.command};
    std::array<SpriteRasterRow, 12> tileRows{};
    tileRows[0] = extraRows.front();
    std::fill(tileRows.begin() + 1, tileRows.end(), SpriteRasterRow{0, 4, 4, 0, 0, 15, 4});
    auto layered = input;
    layered.rows = tileRows;
    layered.commands = layers;
    layered.planes.changes = {2, 1};
    layered.planes.terrain = {1, 12, 2, unsigned(tables.size()), 4, 1};
    if (CheckRender(raster, owner, expected, layered, {}, "native TMP prefix with extra depth") ||
        CheckRender(raster, owner, expected, layered, {}, "seed terrain history") ||
        CheckRender(raster, owner, expected, layered, {}, "reuse terrain history")) return 1;
    // The command stream is unchanged. Change all three native inputs.
    scene.alpha[9 * 19 + 15] = 0;
    scene.color[9 * scene.stride + 16] = 0x2468;
    scene.depth[9 * 19 + 18] = 299;
    expected.color[9 * scene.stride + 15] = Unlit;
    expected.color[9 * scene.stride + 16] = 0x2468;
    expected.color[9 * scene.stride + 18] = 0x1234;
    expected.depth[9 * 19 + 18] = 299;
    layered.planes.changes = {3, 2, {16,9,17,10}, {18,9,19,10}, {15,9,16,10}};
    if (CheckRender(raster, owner, expected, layered, {2,2,2}, "invalidate changed native pixels")) return 1;
    scene.command.x = scene.command.y = 0;
    scene.depth[9 * 19 + 17] = scene.depth[9 * 19 + 18] = 0xffffu;
    input.planes.changes = {4, 3, {}, patch};
    input.planes.depthContent = ScenePlaneRect{};
    expected = scene;
    expected.color[0] = Lit;
    expected.color[2] = expected.color[3] = Unlit;
    expected.depth[0] = 301;
    expected.depth[2] = 303;
    expected.depth[3] = 304;
    return CheckRender(raster, owner, expected, input, {}, "scrolled extra TMP after Z clear");
}

int CheckDepthClear(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(19, 11, 0x2345);
    const auto full = scene.PlaneBytes();
    const ScenePlaneRect all{0, 0, scene.width, scene.height};
    constexpr ScenePlaneRect occluder{17, 9, 18, 10};
    constexpr unsigned sprite = 9 * 19 + 17;
    const auto check = [&](NativeSceneChanges changes, ScenePlaneRect content,
                           std::initializer_list<unsigned> expected, const char* stage) {
        auto input = scene.Native(changes);
        input.planes.depthContent = content;
        return CheckRender(raster, owner, scene, input, expected, stage);
    };
    std::fill(scene.depth.begin(), scene.depth.end(), 0xffffu);
    if (check({1}, {}, {full, full}, "initial far depth without Z upload")) return 1;
    scene.depth[sprite] = 99;
    if (check({2, 1, {}, occluder}, occluder, {2}, "one closer pixel under a sprite")) return 1;
    scene.depth[sprite] = 0xffffu;
    if (check({3, 2, {}, occluder}, {}, {}, "clear previous occluder")) return 1;
    --scene.command.x;
    if (check({4, 3}, {}, {}, "move sprite after clear")) return 1;
    scene.depth.back() = 0;
    constexpr ScenePlaneRect corner{18, 10, 19, 11};
    if (check({6, 5}, corner, {full, 2, full}, "rebuild sparse Z after missed revision")) return 1;
    scene.depth[sprite] = 37;
    constexpr ScenePlaneRect both{17, 9, 19, 11};
    if (check({7, 6, {}, occluder}, both, {2}, "keep unchanged corner occluder")) return 1;
    scene.depth.back() = 0xffffu;
    if (check({8, 7, {}, all}, occluder, {2}, "clear and restore unchanged depth island")) return 1;
    auto invalid = scene.Native({9, 8});
    invalid.planes.depthContent = {0, 0, 20, 11};
    uploadCount = 0;
    if (raster.Render(*owner.device.Get(), *owner.context.Get(), invalid) || uploadCount)
        return Fail("invalid depth content", "accepted or modified a plane");
    scene.depth[sprite] = 0xffffu;
    return check({9, 8, {}, all}, {}, {}, "retry full depth clear");
}

#ifdef YR_MODERN_BUILD
struct SceneFormat : DSurface {
    static void Set565()
    {
        RedLeft = BlueLeft = 3;
        GreenLeft = 2;
        RedRight = 11;
        GreenRight = 5;
        BlueRight = 0;
        PrimaryColorMode = COLORMODE_565;
    }
};

#include "dx11_world_frame_check.inc"

int CheckPublication(Device& owner)
{
    SceneFormat::Set565();
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    Dx11SpriteRaster raster;
    constexpr int w = 67, h = 13;
    const Rect visible(0, 0, w, h), ring(0, 1, w, h - 1);
    Scene scene(w, h, 0x2345);
    scene.command.mode = SceneRasterMode::Spark;
    std::unique_ptr<DSurface> source(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> dest(DSurface::Create_Memory_Surface(w, h));
    if (!source || !dest) return Fail("publication", "memory surface");
    ZBuffer z(ring);
    ABuffer alpha(ring);
    DepthBuffer = &z;
    AlphaBuffer = &alpha;
    CompositeSurface = source.get();
    VisibleSurface = dest.get();
    struct Reset {
        ~Reset()
        {
            Clear_Batch();
            batch.frameActive = false;
            Forget_Sprite_Surface(VisibleSurface);
            VisibleSurface = CompositeSurface = nullptr;
            DepthBuffer = nullptr;
            AlphaBuffer = nullptr;
        }
    } reset;
    {
        SpriteLockScope outer(source.get(), dest.get());
        {
            SpriteLockScope inner(dest.get());
            if (Requires_Access(source.get()) || Requires_Access(dest.get()))
                return Fail("nested borrow", "prepared operand lost");
            inner.Require_Access(dest.get());
            if (!Requires_Access(dest.get()) || Requires_Access(source.get()))
                return Fail("nested borrow", "retry affected the other operand");
        }
        if (lockScope != &outer || Requires_Access(source.get()))
            return Fail("nested borrow", "parent scope lost");
    }
    if (!Requires_Access(source.get()) || !Requires_Access(dest.get()))
        return Fail("nested borrow", "borrow escaped its scope");
    auto* pixels = static_cast<unsigned short*>(source->Lock());
    if (!pixels || !z.Fill(0xffff) || !alpha.Fill(127)) return Fail("publication", "initialize planes");
    for (int y = 0; y < h; ++y)
        std::copy_n(scene.color.data() + y * scene.stride, w, pixels + y * (source->Stride() / 2));
    source->Unlock();
    unsigned revision = 0;
    const auto check = [&](const char* stage, std::initializer_list<unsigned> expected, bool submit = true,
                           Point2D motion = {0, 0}) {
        Clear_Batch();
        batch.frameActive = true;
        Set_Scene_Pan(motion.X, motion.Y);
        if (!Try_Queue_Spark(*source, scene.command.x, scene.command.y, SpriteZ, 255, 0, 0))
            return Fail(stage, "queue spark");
        {
            SpriteCopyScope copy(dest.get(), visible, source.get(), visible);
            if (!copy.Copy_Visible_Base()) return Fail(stage, "copy base");
            copy.Commit();
        }
        if (published.commands.size() != 1) return Fail(stage, "publish command");
        if ((motion.X || motion.Y) && published.changes.scroll.planes != ScenePlaneScroll::All)
            return Fail(stage, "missing scene plane movement");
        Clear_Batch();
        batch.frameActive = false;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                scene.depth[y * w + x] = y ? *reinterpret_cast<unsigned short*>(z.Get_Buffer_Offset({x, y - 1})) : 0xffff;
                scene.alpha[y * w + x] = y ? *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({x, y - 1})) : 127;
            }
        }
        const bool allFar = std::ranges::all_of(scene.depth, [](unsigned z) { return z == 0xffffu; });
        if (allFar ? !published.depth.empty() : published.depth != scene.depth)
            return Fail(stage, "expected implicit far depth or exact live occluders");
        const bool neutral = std::ranges::all_of(scene.alpha, [](unsigned a) { return a == 127; });
        if (neutral ? !published.alpha.empty() : published.alpha != scene.alpha)
            return Fail(stage, "expected implicit neutral alpha or exact live samples");
        if (!submit) return 0;
        SpriteLockScope lock(dest.get());
        const auto* color = dest->Lock();
        if (!color) return Fail(stage, "visible lock");
        published.changes.revision = ++revision;
        const SpriteRasterInput input{w, h, {}, {}, published.commands, published.rows, published.bytes,
            published.tables, {}, {color, std::size_t(dest->Stride()), published.depth, published.alpha,
                published.changes, nullptr, published.depthContent, published.World_Rect()}};
        const int result = CheckRender(raster, owner, scene, input, expected, stage);
        dest->Unlock();
        published.changes = {0, revision};
        return result;
    };
    const auto full = scene.PlaneBytes();
    if (check("publish clear ring", {full}) || published.depth.capacity() || published.alpha.capacity() ||
        CheckAllocations(1, "only color for clear Z and alpha") || check("reuse clear ring", {})) return 1;
    const auto paint = [&](int x, int y, unsigned short value) {
        scene.color[y * scene.stride + x] = value;
        return source->Put_Pixel({x, y}, value);
    };
    if (!paint(0, 0, 0x1414) || !paint(w - 1, 0, 0x2577) || !paint(w - 1, h - 1, 0x2828))
        return Fail("sparse RGB565", "write corners");
    if (check("nonuniform RGB565 corners including two on one row", {2, 2, 2})) return 1;
    if (!paint(0, h - 1, 0x1717) || check("skip RGB565 submission", {}, false) ||
        !paint(w - 1, 0, 0xd6b5) || check("retain disjoint edits across missed RGB565 submission", {2, 2}) ||
        check("static nonuniform RGB565", {})) return 1;
    // A 31-pixel gap stays inside the first upload. The next 32 equal
    // pixels separate the last edit even though the row starts unaligned.
    for (int pass = 0; pass < 2; ++pass) {
        for (int x : {1, 33, 66}) {
            if (!paint(x, 2, scene.color[2 * scene.stride + x] ^ 0x0101))
                return Fail("RGB565 gap boundary", "write pixel");
        }
        if (check("RGB565 gap boundary", {66, 2})) return 1;
    }
    z.Pan(-3, 0, 0xffff);
    z.Pan(0, -1, 0xffff);
    alpha.Pan(-5, 0, 127);
    alpha.Pan(0, -1, 127);
    *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({0, 0})) = 0xfe;
    *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({w - 1, h - 2})) = 0x1234;
    if (check("independent Alpha ring corners", {2, 2}) ||
        published.alpha[w] != 0xfe || published.alpha.back() != 0x1234) return 1;
    if (check("unchanged explicit alpha", {}) || CheckAllocations(0, "reuse explicit alpha")) return 1;
    *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({scene.command.x, scene.command.y - 1})) = 0;
    if (check("zero alpha suppresses spark", {2})) return 1;
    *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({scene.command.x, scene.command.y - 1})) = 56;
    if (check("dim spark at wrapped alpha", {2})) return 1;
    if (!alpha.Fill(127) || check("restore sparse alpha", {})) return 1;
    auto* bottomAlpha = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({w - 1, h - 2}));
    auto* topAlpha = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({3, 0}));
    *bottomAlpha = 9;
    if (check("fresh alpha with long neutral prefix", {2})) return 1;
    *topAlpha = 42;
    if (check("retained alpha adds top edit", {2})) return 1;
    *topAlpha = 127;
    if (check("clear old alpha inside neutral prefix", {2})) return 1;
    *bottomAlpha = 127;
    if (check("last alpha edit gone", {})) return 1;
    if (Clear_Depth_Rows(z.Get_Buffer_Offset({0, 0}), ring) != ring.Height)
        return Fail("pan", "clear prefix missed the wrap");
    z.Set(z.Get_Buffer_Offset({scene.command.x, scene.command.y - 1}), 1, 99);
    if (check("wrapped Z occlusion", {2})) return 1;
    *reinterpret_cast<unsigned short*>(z.Get_Buffer_Offset({0, 0})) = 18;
    z.Set(z.Get_Buffer_Offset({w - 1, 0}), 1, 53);
    if (check("distant Z updates with borrowed write", {2, 2})) return 1;
    z.Set(z.Get_Buffer_Offset({w - 1, 0}), 1, 0xffff);
    if (check("local Z clear with two surviving occluders",
        CanClearRect(owner) ? std::initializer_list<unsigned>{} : std::initializer_list<unsigned>{2})) return 1;
    z.Set(z.Get_Buffer_Offset({3, 0}), 3, 20);
    if (check("Z island", {6})) return 1;
    z.Set(z.Get_Buffer_Offset({3, 0}), 1, 0xffff);
    if (check("skip first Z clear", {}, false)) return 1;
    z.Set(z.Get_Buffer_Offset({5, 0}), 1, 0xffff);
    if (check("preserve unchanged Z inside merged clears", {6})) return 1;
    z.Set(z.Get_Buffer_Offset({1, 0}), 1, 7);
    if (check("missed publication", {}, false)) return 1;
    z.Fill(0xffff);
    if (check("remove both occluders", {})) return 1;
    z.Set(z.Get_Buffer_Offset({w - 1, h - 2}), 1, 0);
    if (check("last depth sample", {2})) return 1;
    for (int y = 1; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            *reinterpret_cast<unsigned short*>(z.Get_Buffer_Offset({x, y - 1})) = 200 + y * w + x;
            *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({x, y - 1})) = 20 + x + y;
        }
    }
    if (check("seed two independent physical rings", {w * (h - 1) * 2, w * (h - 1) * 2})) return 1;
    if (CheckWorldFrame(owner, *dest, scene)) return 1;
    const auto previous = scene;
    z.Pan(-3, -1, 0xffff);
    alpha.Pan(-3, -1, 127);
    for (int y = 2; y < h; ++y)
        for (int x = 3; x < w; ++x)
            if (!paint(x, y, previous.color[(y - 1) * previous.stride + x - 3])) return 1;
    if (!paint(6, 2, 0x9421)) return 1;
    if (CanClearRect(owner)) {
        if (check("diagonal pan preserves edits, ring origins and top border",
            {2, 134, 66}, true, {3, 1})) return 1;
    } else if (check("diagonal pan without ClearView",
        {2, 134, 66, 134, 66}, true, {3, 1})) return 1;
    if (!alpha.Fill(127) || !z.Fill(0xffff) || check("clear shifted rings", {})) return 1;
    Clear_Batch();
    z.Fill(1);
    // Ordinary CPU access must never expose the uncomposited base. Exercise
    // the same snapshot through a timeout, allocation failure and retry.
    const auto blocked = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!blocked) return Fail("replay", "timeout event");
    const auto previousMutex = DAT_00B78168;
    DAT_00B78168 = blocked;
    const auto* timedOut = dest->Lock();
    std::thread(Release_Sprite_Device).join();
    Release_Sprite_Device();
    DAT_00B78168 = previousMutex;
    CloseHandle(blocked);
    if (!pendingDeviceReset.load()) return Fail("device loss", "lost deferred invalidation");
    if (timedOut) dest->Unlock();
    failReplayAllocation = true;
    const auto* failed = dest->Lock();
    if (failed) dest->Unlock();
    const bool wrote = dest->Put_Pixel({scene.command.x, scene.command.y}, 0x1234);
    failReplayAllocation = false;
    if (timedOut || failed || wrote || dest->Is_Locked() || published.commands.size() != 1) {
        std::printf("timeout granted=%d, allocation failure granted=%d, write accepted=%d\n",
            timedOut != nullptr, failed != nullptr, wrote);
        return Fail("replay", "incomplete visible scene exposed");
    }
    const auto* replay = static_cast<const unsigned short*>(dest->Lock());
    if (!replay) return Fail("replay", "visible lock");
    const auto pixel = replay[scene.command.y * (dest->Stride() / 2) + scene.command.x];
    dest->Unlock();
    if (pixel != Unlit || !published.commands.empty()) return Fail("replay", "used live depth");
    if (check("republish after replay", {full, full})) return 1;
    Clear_Batch();
    batch.frameActive = false;
    if (!source->Fill_Rect(visible, 0)) return Fail("publication", "blank source");
    std::fill(scene.color.begin(), scene.color.end(), 0);
    if (check("clear RGB565 beneath spark", {w * 2})) return 1;
    if (!source->Put_Pixel({w - 1, h - 1}, 0x1234)) return Fail("publication", "last color write");
    scene.color[(h - 1) * scene.stride + w - 1] = 0x1234;
    if (check("packed RGB565 mismatch on last pixel", {2}) || published.fallback.capacity())
        return Fail("publication", "allocated detached recovery frame during a normal submit");
    if (!z.Fill(0xffff) || check("borrowed recovery", {})) return 1;
    SpriteLockScope lock(dest.get());
    const auto* base = static_cast<const unsigned short*>(dest->Lock());
    if (!base) return Fail("borrowed recovery", "visible lock");
    Dx11Presenter unavailable;
    const auto pitch = std::size_t(dest->Stride());
    Rgb565FrameView frame{base, w, h, pitch};
    long error = S_OK;
    const auto commandCount = published.commands.size();
    const auto spark = scene.command.y * (pitch / 2) + scene.command.x;
    const auto before = base[spark];
    failReplayAllocation = true;
    const bool stopped = Try_Present_Sprites(unavailable, frame, true, error);
    failReplayAllocation = false;
    if (pendingDeviceReset.load() || published.changes.previousRevision) {
        dest->Unlock();
        return Fail("device loss", "stale revision after deferred reset");
    }
    if (!stopped || error != E_OUTOFMEMORY || !commandCount || published.commands.size() != commandCount ||
        !published.depth.empty() || frame.pixels != base || frame.pitch != pitch || base[spark] != before) {
        dest->Unlock();
        return Fail("borrowed recovery", "failed allocation consumed the pending scene");
    }
    // A renderer switch can be the next reader after failed hardware
    // recovery. A second allocation failure must leave the retry intact.
    failReplayAllocation = true;
    const auto versionBeforeRetry = published.publication.Version();
    const bool wasGPU = std::exchange(renderBudget.useGPU, false);
    const bool stalled = Try_Present_Sprites(unavailable, frame, false, error);
    renderBudget.useGPU = wasGPU;
    failReplayAllocation = false;
    if (!stalled || error != E_OUTOFMEMORY || published.publication.Version() != versionBeforeRetry ||
        published.surface != dest.get() || published.commands.size() != commandCount || !published.depth.empty() ||
        frame.pixels != base || frame.pitch != pitch || base[spark] != before) {
        dest->Unlock();
        return Fail("switched recovery", "allocation failure lost commands or changed borrowed pixels");
    }
    const bool handled = Try_Present_Sprites(unavailable, frame, true, error);
    const bool recovered = !handled && FAILED(error) && published.commands.empty() &&
        frame.pixels == base && frame.pitch == pitch && !published.fallback.capacity() &&
        base[scene.command.y * (pitch / 2) + scene.command.x] == Unlit &&
        base[(h - 1) * (pitch / 2) + w - 1] == 0x1234;
    // After a replay skips draws, a software-only paint may be the first
    // borrower. With no hardware scope to retire the old publication it must
    // still expose the freshly repainted base, never get stuck on S_FALSE.
    published.Dispatch_Base(0, 0);
    published.changes = {41, 40};
    published.uploaded = true;
    YR::ECS::RetireWorldViews();
    error = S_OK;
    const bool software = !Try_Present_Sprites(unavailable, frame, true, error) &&
        published.publication.Current() && !published.uploaded && published.commands.empty() &&
        !published.changes.previousRevision && frame.pixels == base;
    dest->Unlock();
    if (!software) return Fail("seek recovery", "stale publication blocked a software paint");
    return recovered && !dest->Is_Locked() ? 0 : Fail("borrowed recovery", "retry did not replay or release the lock");
}
// Manual game-linked baseline: fixed viewport, one spark and one changing base
// pixel. Keep this producer/consumer boundary usable by the R1 ownership test.
int BenchmarkPublication(Device& owner, bool sealed)
{
    using Clock = std::chrono::steady_clock;
    constexpr unsigned warmup = 16, samples = 401;
    constexpr int w = 1280, h = 720;
    SceneFormat::Set565();
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    const Rect visible(0, 0, w, h), ring(0, 1, w, h - 1);
    Scene scene(w, h, 0x2345);
    scene.command.mode = SceneRasterMode::Spark;
    std::fill(scene.depth.begin(), scene.depth.end(), 0xffff);
    std::fill(scene.alpha.begin(), scene.alpha.end(), 127);
    std::unique_ptr<DSurface> source(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> dest(DSurface::Create_Memory_Surface(w, h));
    if (!source || !dest) return Fail("publication bench", "memory surfaces");
    ZBuffer z(ring);
    ABuffer alpha(ring);
    DepthBuffer = &z;
    AlphaBuffer = &alpha;
    CompositeSurface = source.get();
    VisibleSurface = dest.get();
    struct Reset {
        ~Reset()
        {
            Clear_Batch();
            batch.frameActive = false;
            Forget_Sprite_Surface(VisibleSurface);
            VisibleSurface = CompositeSurface = nullptr;
            DepthBuffer = nullptr;
            AlphaBuffer = nullptr;
        }
    } reset;
    auto* pixels = static_cast<unsigned short*>(source->Lock());
    if (!pixels) return Fail("publication bench", "initial color lock");
    if (!z.Fill(0xffff) || !alpha.Fill(127)) {
        source->Unlock();
        return Fail("publication bench", "initialize planes");
    }
    z.Set(z.Get_Buffer_Offset({31, 30}), 1, 200);
    *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({31, 30})) = 17;
    scene.depth[31 * w + 31] = 200;
    scene.alpha[31 * w + 31] = 17;
    for (int y = 0; y < h; ++y)
        std::copy_n(scene.color.data() + y * scene.stride, w, pixels + y * (source->Stride() / 2));
    source->Unlock();
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    DXGI_ADAPTER_DESC description{};
    if (FAILED(owner.device.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter)) ||
        FAILED(adapter->GetDesc(&description))) return Fail("publication bench", "adapter identity");
    std::printf("publication adapter=%ls vendor=%04X device=%04X luid=%08lX:%08lX size=%dx%d color=565\n",
        description.Description, description.VendorId, description.DeviceId,
        static_cast<unsigned long>(description.AdapterLuid.HighPart), description.AdapterLuid.LowPart, w, h);
    ComPtr<ID3D11Query> event;
    const D3D11_QUERY_DESC query{D3D11_QUERY_EVENT};
    if (FAILED(owner.device->CreateQuery(&query, &event))) return Fail("publication bench", "event");
    const D3D11_QUERY_DESC range{D3D11_QUERY_TIMESTAMP_DISJOINT}, stamp{D3D11_QUERY_TIMESTAMP};
    ComPtr<ID3D11Query> interval, begin, end;
    if (FAILED(owner.device->CreateQuery(&range, &interval)) || FAILED(owner.device->CreateQuery(&stamp, &begin)) ||
        FAILED(owner.device->CreateQuery(&stamp, &end))) return Fail("publication bench", "timestamp queries");
    Dx11SpriteRaster raster;
    ID3D11ShaderResourceView* output = nullptr;
    WorldFrameSlot slot;
    std::array<double, samples> publish{}, prepare{}, submit{}, cpu{}, gpu{}, wait{};
    unsigned measured = 0;
    std::size_t commandTotal = 0, rowTotal = 0, planeTotal = 0, copied = 0;
    const auto micros = [](auto duration) { return std::chrono::duration<double, std::micro>(duration).count(); };
    for (unsigned i = 0; i < warmup + samples; ++i) {
        Clear_Batch();
        batch.frameActive = false;
        // Deterministic sparse CPU base edit, outside the measured publication.
        const auto value = static_cast<unsigned short>(0x1234 ^ (i & 1));
        if (!source->Put_Pixel({17, 19}, value)) return Fail("publication bench", "sparse edit");
        scene.color[19 * scene.stride + 17] = value;
        batch.frameActive = true;
        Set_Scene_Pan(0, 0);
        if (!Try_Queue_Spark(*source, scene.command.x, scene.command.y, SpriteZ, 255, 0, 0))
            return Fail("publication bench", "queue spark");
        const auto start = Clock::now();
        {
            SpriteCopyScope copy(dest.get(), visible, source.get(), visible);
            if (!copy.Copy_Visible_Base()) return Fail("publication bench", "copy visible base");
            copy.Commit();
        }
        const auto publishedAt = Clock::now();
        Clear_Batch();
        batch.frameActive = false;
        if (published.commands.size() != 1) return Fail("publication bench", "missing command");
        SpriteLockScope lock(dest.get());
        const auto* color = dest->Lock();
        if (!color) return Fail("publication bench", "visible lock");
        published.changes.revision = i + 1;
        Clock::time_point preparedAt, submitAt, submittedAt;
        const auto draw = [&](const SpriteRasterInput& input, const SceneColors888*) {
            preparedAt = Clock::now();
            owner.context->Begin(interval.Get());
            owner.context->End(begin.Get());
            submitAt = Clock::now();
            output = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
            submittedAt = Clock::now();
            owner.context->End(end.Get());
            owner.context->End(interval.Get());
            return output ? S_OK : E_FAIL;
        };
        const Rgb565FrameView frame{color, w, h, std::size_t(dest->Stride())};
        const auto prepareAt = Clock::now();
        HRESULT result = E_FAIL;
        if (sealed) {
            if (!slot.TrySubmit(published, frame, false, WorldFrameTarget::Current(w, h), result, draw)) {
                dest->Unlock();
                return Fail("publication bench", "sealed path skipped");
            }
        } else {
            const SpriteRasterInput input{w, h, {}, {}, published.commands, published.rows, published.bytes,
                published.tables, {}, {color, frame.pitch, published.depth, published.alpha,
                    published.changes, nullptr, published.depthContent, published.World_Rect(), published.prefix}};
            result = draw(input, nullptr);
        }
        const auto completedAt = Clock::now();
        dest->Unlock();
        if (result != S_OK) return Fail("publication bench", "raster submission");
        if (i >= warmup) {
            const auto j = i - warmup;
            publish[j] = micros(publishedAt - start);
            prepare[j] = micros(preparedAt - prepareAt);
            submit[j] = micros(submittedAt - submitAt);
            cpu[j] = micros(completedAt - start);
            commandTotal += published.commands.size();
            rowTotal += published.rows.size();
            copied += slot.CopiedBytes();
            planeTotal += published.depth.size() * 2 + published.alpha.size() * 2;
        }
        published.uploaded = true;
        published.changes = {0, i + 1};
        // Serialize outside both CPU intervals; this is not a throughput or GPU timer.
        const auto waitingAt = Clock::now();
        owner.context->End(event.Get());
        owner.context->Flush();
        HRESULT status;
        while ((status = owner.context->GetData(event.Get(), nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH)) == S_FALSE) {
            if (Clock::now() - waitingAt > std::chrono::seconds(5)) return Fail("publication bench", "event timeout");
            Sleep(0);
        }
        if (status != S_OK) return Fail("publication bench", "event read");
        if (i >= warmup) wait[i - warmup] = micros(Clock::now() - waitingAt);
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT timing{};
        UINT64 first = 0, last = 0;
        const auto read = [&](ID3D11Query* q, auto& value) {
            return owner.context->GetData(q, &value, sizeof(value), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK;
        };
        if (i >= warmup && read(interval.Get(), timing) && !timing.Disjoint && timing.Frequency &&
            read(begin.Get(), first) && read(end.Get(), last) && last >= first)
            gpu[measured++] = double(last - first) * 1.0e6 / double(timing.Frequency);
    }
    if (CheckPixels(owner, *output, scene, "publication bench final frame")) return 1;
    std::printf("publication mode=%s warmup=%u samples=%u sparse_pixels_per_frame=1 commands_total=%zu rows_total=%zu depth_alpha_view_bytes_total=%zu copied_color_bytes=%zu",
        sealed ? "sealed" : "direct", warmup, samples, commandTotal, rowTotal, planeTotal, copied);
    const auto report = [](const char* name, auto& values, unsigned count) {
        std::sort(values.begin(), values.begin() + count);
        std::printf(" %s_us_p50=%.2f %s_us_p95=%.2f %s_us_p99=%.2f", name, values[count / 2],
            name, values[count * 95 / 100], name, values[count * 99 / 100]);
    };
    report("publish", publish, samples);
    report("prepare", prepare, samples);
    report("raster_cpu", submit, samples);
    report("publish_to_submit_cpu", cpu, samples);
    report("flush_wait", wait, samples);
    std::printf(" gpu_samples=%u", measured);
    if (measured) report("raster_gpu", gpu, measured);
    std::putchar('\n');
    return 0;
}
#include "dx11_depth_ring_check.inc"
#include "dx11_chrono_game_check.inc"
#include "dx11_ripple_game_check.inc"
#include "dx11_wave_game_check.inc"
#endif

#include "dx11_wave_check.inc"
#include "dx11_ripple_check.inc"
#include "dx11_chrono_check.inc"

int CheckWideRle(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(544, 4, 0x4210);
    scene.command = {5, 0, 513, 4, 0, 0, 256, 120, 0, SceneRasterMode::LitSprite, 1};
    auto expected = scene;
    expected.command.mode = SceneRasterMode::Solid; // CheckPixels uses the prepared planes verbatim.
    std::array<SpriteRasterRow, 4> descriptors{};
    std::array<unsigned, 4 * 320> stream{};
    auto* data = reinterpret_cast<unsigned char*>(stream.data());
    for (unsigned y = 0; y < scene.height; ++y) {
        const unsigned start = y * 1280 + y;
        const unsigned samples = start + 640;
        unsigned end = start;
        // The clipped lead finishes inside a transparent run. Later runs
        // straddle both aligned source loads and destination block edges.
        data[end++] = 0;
        data[end++] = 7;
        for (unsigned src = 0; src < 540; ++src) {
            const unsigned x = src + 4;
            data[samples + src] = src % 2 ? 0xf9 : 6;
            if (src == 31 || src == 112 || src == 389) {
                data[end++] = 0;
                data[end++] = 21;
                src += 20;
                continue;
            }
            data[end++] = 1;
            if (x < 11 || x >= 524) continue;
            const unsigned dest = 5 + x - 11;
            expected.color[y * scene.stride + dest] = Unlit;
            expected.depth[y * scene.width + dest] = src % 2 ? 127 : 114;
        }
        descriptors[y] = {start, end - start, samples, 120, 3, 11};
    }
    auto input = scene.Native({1});
    input.rows = descriptors;
    input.bytes = stream;
    auto* view = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
    if (!view) return Fail("wide RLE", "render failed");
    return CheckPixels(owner, *view, expected, "wide RLE aligned skips, runs and signed Z");
}

int CheckBaseDispatch(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(7, 5, 0x359a);
    scene.command = SpriteRasterCommand::Base_Update(0, 0, 0);
    auto input = scene.Native({1});
    RasterFailure failure{};
    const auto render = [&] {
        return raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), input, failure);
    };
    input.commands = {};
    if (render() || failure != RasterFailure::InvalidInput) return Fail("empty scene", "unexpected result");
    input = scene.Native({1});
    auto* view = render();
    if (!view || failure != RasterFailure::None || CheckPixels(owner, *view, scene, "identity base"))
        return Fail("base dispatch", "changed color or depth");
    input.planes.changes = {3, 2};
    input.planes.keepColor = {2, 2, 4, 4};
    if (render() || failure != RasterFailure::MissingOutput) return Fail("retention", "wrong failure stage");
    input.planes.keepColor = {};
    scene.color[3] ^= 0x1234;
    view = render();
    if (!view || failure != RasterFailure::None) return Fail("retention", "fresh submit failed");
    if (CheckPixels(owner, *view, scene, "fresh base after stale output")) return 1;

    // No emitters in this scene. Only a captured exposure other than one
    // can require a light plane. Exercise the opposite live setting both ways.
    struct RestoreSettings {
        BloomSettings saved = Get_Bloom_Settings();
        ~RestoreSettings() { Set_Bloom_Settings(saved); }
    } restore;
    BloomSettings captured{};
    captured.enabled = true;
    captured.exposure = 1.25f;
    Set_Bloom_Settings({});
    input.planes.changes = {4, 3};
    if (!raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), input, failure, nullptr, &captured) ||
            !raster.Emission_View()) return Fail("sealed bloom", "lost the captured exposure");
    Set_Bloom_Settings(captured);
    captured.enabled = false;
    input.planes.changes = {5, 4};
    if (!raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), input, failure, nullptr, &captured) ||
            raster.Emission_View()) return Fail("sealed bloom", "used the live exposure");
    return 0;
}

int CheckUploadDispatch()
{
    auto* const parent = RasterUploadTrace::Current();
    const auto thread = GetCurrentThread();
    BOOLEAN before{}, after{};
    const bool available = QueryThreadProfiling(thread, &before) == ERROR_SUCCESS;
    {
        RasterUploadTrace trace(true);
        const auto initial = trace.ReadDispatch();
        if (available && before && initial.switches >= 0)
            return Fail("upload dispatch", "borrowed a different profiler");
        {
            RasterUploadTrace nested(true);
            if (nested.ReadDispatch().switches >= 0 || RasterUploadTrace::Current() != &nested)
                return Fail("upload dispatch", "nested trace stole its parent's counters");
        }
        if (RasterUploadTrace::Current() != &trace)
            return Fail("upload dispatch", "nested trace did not restore its parent");
        // A real wait verifies that the counter interval surrounds the
        // upload callback. A machine without profiling can still trace bytes.
        const auto result = RasterUploadTrace::Measure<&RasterUploadTrace::images>([] {
            Sleep(2);
            return std::size_t{17};
        });
        const auto total = trace.ReadDispatch();
        const auto& part = trace.images.dispatch;
        if (result != 17 || trace.images.bytes != result || trace.rows.dispatch.switches)
            return Fail("upload dispatch", "lost or misattributed the traced callback");
        if (total.switches >= 0 && (!part.switches || total.switches < part.switches ||
            (total.reasons & part.reasons) != part.reasons))
            return Fail("upload dispatch", "lost context switches or wait reasons");
    }
    if (RasterUploadTrace::Current() != parent ||
        (available && (QueryThreadProfiling(thread, &after) != ERROR_SUCCESS || before != after)))
        return Fail("upload dispatch", "did not restore the profiling state");
    return 0;
}

// Exercise buffer growth and missed publications independently of row
// storage. Inspect the actual upload sizes and read the GPU output back.
int CheckRowSnapshots(Device& owner)
{
    Scene scene(11, 9, 0x1234);
    constexpr unsigned count = 2050;
    scene.command.firstRow = count - 1;
    auto hidden = scene;
    hidden.command.mode = SceneRasterMode::Solid;
    auto input = scene.Native({1});
    std::vector<SpriteRasterRow> snapshot, source(count, rows.front());
    TerrainStreamPrefix prior{};
    const auto publish = [&] {
        TerrainStreamPrefix next{1, 1, 1, unsigned(tables.size())};
        PublishSpriteRows(snapshot, source, prior, next);
        input.planes.terrain = prior = next;
    };
    static unsigned uploaded;
    Set_Terrain_Stream_Check([](unsigned n) noexcept { uploaded += n; });
    struct Reset { ~Reset() { Set_Terrain_Stream_Check(nullptr); } } reset;
    const auto render = [&](Dx11SpriteRaster& raster, unsigned changed, const Scene& expected,
                            const char* stage, unsigned extra = 0) {
        input.rows = snapshot;
        uploaded = 0;
        RasterUploadTrace trace;
        auto* view = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
        if (!view || uploaded != changed * sizeof(SpriteRasterRow) + extra)
            return Fail(stage, "unexpected snapshot upload");
        if (trace.images.bytes != (extra ? sizeof(bytes) : 0) || trace.tables.bytes != (extra ? sizeof(tables) : 0))
            return Fail(stage, "image or table upload included retained data");
        return CheckPixels(owner, *view, expected, stage);
    };
    constexpr unsigned art = sizeof(bytes) + sizeof(tables);
    Dx11SpriteRaster raster;
    publish();
    if (!prior.rowSnapshotId || render(raster, count, scene, "first row snapshot", art)) return 1;
    publish();
    if (render(raster, 0, scene, "same row snapshot")) return 1;
    source.back().baseZ = 10000;
    publish();
    if (render(raster, 1, hidden, "last row changed") ||
        render(raster, 0, hidden, "same publication twice")) return 1;
    ++source[1].baseZ;
    publish(); // The device never saw this revision.
    source.back().baseZ = SpriteZ;
    publish();
    if (render(raster, count - 1, scene, "missed changed prefix")) return 1;
    snapshot.push_back(rows.front()); // Appended HUD forces buffer growth.
    if (render(raster, count, scene, "grow past retained terrain") ||
        render(raster, 1, scene, "HUD stays transient")) return 1;
    publish();
    if (snapshot.size() != count || render(raster, 0, scene, "drop HUD")) return 1;
    Dx11SpriteRaster replacement;
    if (render(replacement, count, scene, "replace row buffers", art)) return 1;
    const auto reject = [&] {
        RasterFailure reason{};
        auto* view = raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), input, reason);
        input.planes.terrain = prior;
        return !view && reason == RasterFailure::InvalidInput;
    };
    ++input.planes.terrain.snapshotRows;
    if (!reject()) return Fail("row snapshot", "oversized snapshot");
    ++input.planes.terrain.matchingRows;
    if (!reject()) return Fail("row snapshot", "oversized match");
    input.planes.terrain.previousRowSnapshotId = 0;
    if (!reject()) return Fail("row snapshot", "missing predecessor");
    prior = {};
    publish();
    return render(raster, count - 1, scene, "lost CPU history");
}

int CheckTableSnapshots(Device& owner)
{
    Scene scene(11, 9, 0x1234);
    auto input = scene.Native({1});
    constexpr unsigned shades = 256, count = 4096, full = (shades + count) * 4, tail = count * 4;
    std::vector<unsigned> packed(shades + count), output;
    std::copy(tables.begin(), tables.end(), packed.begin());
    std::vector<BGRA8> colors(count);
    colors[1] = BGRA8::Pack({254, 1, 2});
    SceneColors888 source, published;
    TerrainStreamPrefix prior{};
    const auto publish = [&](unsigned hud = 0, bool cache = true) {
        source.Reset();
        source.Capture(std::span(packed).first(shades), 0, SceneColors888::Role::Shades);
        source.Capture(packed, shades, SceneColors888::Role::Palette, colors);
        TerrainStreamPrefix next{1, 1, 1, shades};
        PublishSpriteTables(output, published, packed, source, prior, next, cache);
        if (hud) {
            output.resize(packed.size() + hud, unsigned(Lit));
            published.AppendHud(output, packed.size());
        }
        input.tables = output;
        input.planes.terrain = prior = next;
    };
    const auto check = [&](Dx11SpriteRaster& raster, unsigned low, unsigned high, const char* stage,
                           bool budget = true) {
        RasterUploadTrace trace;
        ColorOutput888 extra{published, budget ? ColorOutput888::DefaultBudget : 0u};
        RasterFailure failure{};
        auto* view = raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), input, failure, &extra);
        if (!view || trace.tables.bytes != low || trace.high.bytes != high || extra.uploadedBytes != high ||
            extra.status != (budget ? ColorStatus888::Ready : ColorStatus888::Budget)) {
            std::fprintf(stderr, "  low=%zu high=%zu status=%u failure=%u\n",
                trace.tables.bytes, trace.high.bytes, unsigned(extra.status), unsigned(failure));
            return Fail(stage, "unexpected table update");
        }
        if (CheckPixels(owner, *view, scene, stage)) return 1;
        return budget && (!extra.view || CheckPixels(owner, *extra.view, scene, stage, colors[1].word)) ? 1 : 0;
    };
    Dx11SpriteRaster raster, other;
    publish();
    if (!prior.tableSnapshotId || check(raster, full, full, "first palette")) return 1;
    publish();
    if (check(raster, 0, 0, "identical world tables")) return 1;
    ++colors[1].word; // Only a blue low bit changes. Every 565 word stays the same.
    publish();
    if (check(raster, tail, tail, "low-bit retint")) return 1;
    ++packed.back();
    publish(); // Skipped by the device.
    publish();
    if (check(raster, tail, tail, "missed palette replacement")) return 1;
    publish(256); // Growth preserves only the terrain.
    if (check(raster, tail + 1024, tail + 1024, "append HUD and grow")) return 1;
    publish(256);
    if (check(raster, 1024, 1024, "transient HUD tables")) return 1;
    publish();
    if (check(raster, 0, 0, "remove HUD and lose high surface", false)) return 1;
    publish();
    if (check(raster, 0, full, "restore 888 surface") ||
        check(other, full, full, "replacement palette device")) return 1;
    input.planes.terrain.snapshotTables++;
    if (Check_Raster_Input(input)) return Fail("table snapshot", "oversized table extent");
    input.planes.terrain = prior;
    input.planes.terrain.tableSnapshotId = 0;
    if (Check_Raster_Input(input)) return Fail("table snapshot", "missing table revision");
    publish(0, false);
    if (prior.tableSnapshotId || check(raster, tail, tail, "palette cache disabled")) return 1;
    prior = {};
    publish();
    if (check(raster, tail, tail, "new CPU publication history")) return 1;
    std::puts("PASS world palette snapshots: retint, skipped publication, HUD, growth, budget and device loss.");
    return 0;
}

int CheckIndexWidths(Device& owner)
{
    // One command per pixel, with overlaps that take the final bin's offset
    // beyond 65535 even before the first 32-bit command number is needed.
    Scene scene(256, 256, 0x4210);
    auto expected = scene;
    expected.command.mode = SceneRasterMode::Solid;
    constexpr std::array rectangle{SpriteRasterRow{}};
    auto input = scene.Native({1});
    input.rows = rectangle;
    std::vector<SpriteRasterCommand> commands;
    commands.reserve(65537);
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            const auto tint = unsigned(y * 256 + x);
            const int width = x == 0 || tint == 1 ? 17 : 1;
            commands.push_back({x, y, width, 1, 0, 0, 0, 0, tint, SceneRasterMode::Solid, 0});
            expected.color[y * scene.stride + x] = static_cast<unsigned short>(tint);
        }
    }
    commands.push_back(commands.back());
    commands.back().tint = 0x1234;
    Dx11SpriteRaster raster;
    static unsigned uploaded;
    Set_Index_Upload_Check([](unsigned bytes) noexcept { uploaded += bytes; });
    struct Reset { ~Reset() { Set_Index_Upload_Check(nullptr); } } reset;
    for (const auto count : {65536u, 65537u, 65536u, 65537u}) {
        uploaded = 0;
        input.commands = std::span(commands).first(count);
        expected.color[255 * scene.stride + 255] = count == 65536 ? 0xffff : 0x1234;
        auto* view = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
        if (!view || uploaded != (count + 257) * (count == 65536 ? 2u : 4u))
            return Fail("bin index width", "incorrect index transfer at 16-bit limit");
        if (CheckPixels(owner, *view, expected, "bin index width and draw order")) return 1;
    }
    return 0;
}

#include "dx11_resident_bins_check.inc"

int CheckTerrainHistory(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(520, 8, 0x2244);
    auto expected = scene;
    expected.command.mode = SceneRasterMode::Solid;
    auto input = scene.Native({1});
    std::array<SpriteRasterCommand, 5> commands{};
    for (int i = 0; i < 4; ++i)
        commands[i] = {i * 130, 0, 130, 8, 0, 0, 256, 100, 0, SceneRasterMode::TerrainDepth, 1};
    commands[4] = {255, 0, 2, 1, 8, 0, 256, 50, 0, SceneRasterMode::TerrainDepth, 1};
    std::array<SpriteRasterRow, 9> descriptors{};
    descriptors.fill({0, 130, 132, 0, 0, 0, 130});
    descriptors.back() = {0, 2, 132, 0, 0, 0, 2};
    std::array<unsigned, 66> image{};
    std::fill_n(image.begin(), 33, 0x01010101u);
    auto palette = tables;
    input.commands = std::span(commands).first(4);
    input.rows = descriptors;
    input.bytes = image;
    input.tables = palette;
    auto& prefix = input.planes.terrain;
    prefix = {1, 9, 66, unsigned(palette.size()), 4, 1};
    static unsigned mode, dirty, resident;
    Set_Terrain_History_Check([](unsigned m, unsigned d, unsigned b) noexcept {
        mode = m;
        dirty = d;
        resident = b;
    });
    struct Reset { ~Reset() { Set_Terrain_History_Check(nullptr); } } reset;
    const auto draw = [&](unsigned want, const char* stage) {
        mode = ~0u;
        auto* view = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
        if (!view || mode != want || dirty != (want == 3 ? 2u : 0u) || resident > (128u << 20)) {
            std::fprintf(stderr, "%s: history mode=%u dirty=%u bytes=%u\\n", stage, mode, dirty, resident);
            return 1;
        }
        return CheckPixels(owner, *view, expected, stage);
    };
    const auto change = [&](unsigned id, unsigned color) {
        prefix.id = prefix.commandId = id;
        palette[257] = color;
        std::fill(expected.color.begin(), expected.color.end(), static_cast<unsigned short>(color));
        std::fill(expected.depth.begin(), expected.depth.end(), 100);
    };
    change(1, Unlit);
    if (draw(0, "first A") || resident || draw(1, "store A") || draw(2, "stationary A")) return 1;
    const auto one = resident;
    change(2, Lit);
    if (draw(0, "palette B") || draw(1, "store B") || resident != 2 * one) return 1;
    change(3, Unlit);
    scene.alpha[0] = 17;
    scene.depth[1] = 20;
    input.planes.changes = {2};
    expected.color[0] = Lit;
    expected.color[1] = scene.color[1];
    expected.depth[1] = 20;
    if (draw(2, "return A with new visibility and depth")) return 1;
    // Identical history keys, different base color on adjacent pixels.
    // The closer native pixel must follow this edit, the opaque tile must not.
    scene.color[1] = expected.color[1] = 0xf81f;
    scene.color[2] = 0x07e0;
    input.planes.changes = {3};
    if (draw(2, "change covered and untouched base pixels")) return 1;
    input.commands = commands;
    prefix.commands = 5;
    expected.depth[255] = expected.depth[256] = 50;
    if (draw(3, "append across two blocks") || draw(2, "replay appended blocks")) return 1;
    scene.alpha[0] = 0;
    scene.depth[1] = 251;
    input.planes.changes = {4};
    input.commands = std::span(commands).first(4);
    prefix.commands = 4;
    change(4, Lit);
    if (draw(2, "return B")) return 1;
    image[33] = 1;
    change(5, Lit);
    for (unsigned i = 0; i < expected.depth.size(); i += 130) expected.depth[i] = 101;
    if (draw(0, "different TMP Z")) return 1;
    image[33] = 0;
    change(6, Lit);
    descriptors[0].depthOffset = 0;
    std::fill_n(expected.depth.begin(), scene.width, 101);
    if (draw(0, "different row")) return 1;
    descriptors[0].depthOffset = 132;
    change(7, Lit);
    commands[0].baseZ = 55;
    for (unsigned i = 0; i < expected.depth.size(); i += scene.width)
        std::fill_n(expected.depth.begin() + i, 130, 55);
    if (draw(0, "different command")) return 1;
    commands[0].baseZ = 100;
    for (unsigned id = 8; id < 16; ++id) {
        change(id, id);
        if (draw(0, "cold camera") || draw(1, "admit camera")) return 1;
    }
    if (resident != 8 * one) return Fail("terrain history", "unbounded camera retention");
    change(16, Lit);
    return draw(0, "evicted B");
}

int CheckTerrainCommands(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(9, 5, 0x2244);
    const SpriteRasterCommand tile{0, 0, 2, 1, 0, 0, 256, 10, 0, SceneRasterMode::Terrain, 0};
    std::array commands{tile, tile, scene.command};
    commands[1].x = 3;
    commands[2].firstRow = 1;
    const std::array spans{SpriteRasterRow{0, 1, SpriteRasterRow::FlatDepth, 0, 0, 1, 1}, rows.front()};
    auto input = scene.Native({1});
    input.rows = spans;
    input.planes.terrain = {7, 1, 1, unsigned(tables.size()), 1, 10};
    auto& prefix = input.planes.terrain;
    auto expected = scene;
    expected.command.mode = SceneRasterMode::Solid;
    expected.color[1] = Unlit;
    static unsigned uploaded;
    Set_Command_Upload_Check([](unsigned bytes) noexcept { uploaded += bytes; });
    struct Reset { ~Reset() { Set_Command_Upload_Check(nullptr); } } reset;
    const auto check = [&](Dx11SpriteRaster& target, unsigned count, unsigned changed, const char* stage) {
        uploaded = 0;
        input.commands = std::span(commands).first(count);
        auto* output = target.Render(*owner.device.Get(), *owner.context.Get(), input);
        if (!output || uploaded != changed * sizeof(SpriteRasterCommand))
            return Fail(stage, "unexpected command transfer");
        return CheckPixels(owner, *output, expected, stage);
    };
    if (check(raster, 1, 1, "first tile") || check(raster, 1, 0, "all terrain retained")) return 1;
    expected.color[4] = Unlit;
    if (check(raster, 2, 1, "grow past retained tile")) return 1;
    prefix.commands = 2;
    expected.command = scene.command;
    if (check(raster, 3, 2, "extend retained tiles and append sprite")) return 1;
    --commands[2].x;
    --expected.command.x;
    if (check(raster, 3, 1, "move transient foreground")) return 1;
    // Same rows and tables, different coordinates. Skip a generation.
    commands[0].x = 1;
    expected.color[1] = scene.color[1];
    expected.color[2] = Unlit;
    prefix.commandId += 2;
    if (check(raster, 3, 3, "move tile without changing row stream")) return 1;
    Dx11SpriteRaster replacement;
    if (check(replacement, 3, 3, "new device buffer needs all commands")) return 1;
    const auto rejected = [&] {
        RasterFailure reason{};
        uploaded = 0;
        return !raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), input, reason)
            && reason == RasterFailure::InvalidInput && !uploaded;
    };
    prefix.commands = 4;
    if (!rejected()) return Fail("command prefix", "out of range");
    prefix.commands = 3;
    if (!rejected()) return Fail("command prefix", "accepted transient sprite");
    prefix.commands = 2;
    prefix.commandId = 0;
    if (!rejected()) return Fail("command prefix", "missing identity");
    prefix.commands = 0;
    if (check(raster, 3, 3, "untracked command fallback")) return 1;
    prefix.commands = 2;
    prefix.commandId = 12;
    return check(raster, 3, 3, "untracked submission invalidates old identity");
}

// Only the poll result and one optional allocation are injected. The input
// streams, GPU commands, pixel comparison and resource lifetime are real.
int CheckUploadSlots(Device& owner)
{
    static std::array<HRESULT, 2> ready;
    static unsigned polls, rejected;
    ready = {S_OK, S_OK};
    Set_Upload_Ready_Check([](unsigned slot) noexcept { ++polls; return ready[slot]; });
    struct Reset {
        ~Reset() { Set_Upload_Ready_Check(nullptr); Set_Batch_Buffer_Check(nullptr); }
    } reset;
    Scene scene(9, 5, 0x2244);
    const SpriteRasterCommand tile{0, 0, 2, 1, 0, 0, 256, 10, 0, SceneRasterMode::Terrain, 0};
    std::array commands{tile, scene.command};
    commands[1].firstRow = 1;
    std::array spans{SpriteRasterRow{0, 1, SpriteRasterRow::FlatDepth, 0, 0, 1, 1}, rows.front()};
    auto art = bytes;
    auto colors = tables;
    auto input = scene.Native({1});
    input.commands = commands;
    input.rows = spans;
    input.bytes = art;
    input.tables = colors;
    input.planes.terrain = {7, 1, 1, unsigned(tables.size()), 1, 10, 1, 0, 2, 0};
    auto& prefix = input.planes.terrain;
    auto expected = scene;
    expected.color[1] = Unlit;
    const auto check = [&](Dx11SpriteRaster& target, unsigned slot, const char* action, unsigned changed,
                           unsigned changedRows, bool fresh, const char* stage) {
        polls = 0;
        RasterUploadTrace trace;
        auto* output = target.Render(*owner.device.Get(), *owner.context.Get(), input);
        if (!output || polls > 2 || trace.slot != slot || std::strcmp(action, trace.selection) ||
                trace.spareBytes > 8u * 1024 * 1024 || (slot && !trace.spareBytes) ||
                trace.commands.bytes != changed * sizeof(SpriteRasterCommand) ||
                trace.rows.bytes != changedRows * sizeof(SpriteRasterRow) ||
                trace.images.bytes != (fresh ? input.bytes.size_bytes() : 0) ||
                trace.tables.bytes != (fresh ? sizeof(tables) : 0)) {
            std::fprintf(stderr, "  slot=%u polls=%u action=%s cmd=%zu rows=%zu image=%zu table=%zu spare=%zu\n",
                trace.slot, polls, trace.selection, trace.commands.bytes, trace.rows.bytes, trace.images.bytes,
                trace.tables.bytes, trace.spareBytes);
            return Fail(stage, "unexpected buffer choice or upload");
        }
        return CheckPixels(owner, *output, expected, stage);
    };
    Dx11SpriteRaster raster;
    if (check(raster, 0, "reuse", 2, 2, true, "initialize primary") ||
        check(raster, 0, "reuse", 1, 0, false, "idle primary")) return 1;
    ready[0] = S_FALSE;
    if (check(raster, 1, "switch", 2, 2, true, "initialize spare")) return 1;
    ready = {S_OK, S_FALSE};
    ++commands[0].x;
    ++prefix.commandId;
    spans[1].baseZ = 10000;
    ++prefix.rowSnapshotId;
    expected.command.mode = SceneRasterMode::Solid;
    expected.color[1] = scene.color[1];
    expected.color[2] = Unlit;
    if (check(raster, 0, "switch", 2, 1, false, "changed foreground and camera")) return 1;
    ready[0] = S_FALSE;
    if (check(raster, 0, "both_pending", 1, 0, false, "both pending")) return 1;
    ready[1] = S_OK;
    if (check(raster, 1, "switch", 2, 1, false, "spare missed the camera change")) return 1;
    // Same sizes, different stream. Neither slot may skip the changed bytes.
    art[0] = 2;
    colors[258] = Lit;
    ++prefix.id;
    ++prefix.commandId;
    ++prefix.rowSnapshotId;
    expected.color[2] = Lit;
    if (check(raster, 1, "reuse", 2, 2, true, "replace art in spare")) return 1;
    ready = {S_OK, S_FALSE};
    if (check(raster, 0, "switch", 2, 2, true, "replace art in primary")) return 1;
    ready[0] = E_FAIL;
    if (check(raster, 0, "query_failed", 1, 0, false, "failed event query")) return 1;

    Dx11SpriteRaster limited;
    ready = {S_FALSE, S_OK};
    if (check(limited, 0, "reuse", 2, 2, true, "replacement device storage")) return 1;
    rejected = 0;
    Set_Batch_Buffer_Check([](UINT) noexcept { ++rejected; return E_OUTOFMEMORY; });
    if (check(limited, 0, "allocation", 1, 0, false, "rejected spare") ||
        check(limited, 0, "none", 1, 0, false, "no repeated allocation") || rejected != 1)
        return Fail("upload budget", "optional allocation retried or lost primary");
    Set_Batch_Buffer_Check(nullptr);

    Dx11SpriteRaster large;
    std::vector<unsigned> big(2u * 1024 * 1024);
    big.front() = art[0];
    input.bytes = big;
    prefix.words = static_cast<unsigned>(big.size());
    if (check(large, 0, "reuse", 2, 2, true, "large upload primary") ||
        check(large, 0, "budget", 1, 0, false, "large upload stays single")) return 1;
    std::puts("PASS raster upload slots: busy, versioned prefixes, missed frames, query, allocation and budget.");
    return 0;
}

int CheckSharedTerrainRows(Device& owner)
{
    Dx11SpriteRaster raster;
    Scene scene(7, 5, 0x1234);
    scene.command = {0, 0, 2, 1, 0, 0, 256, 10, 0, SceneRasterMode::Terrain, 0};
    std::array commands{scene.command, scene.command};
    commands[1].x = 3;
    commands[1].baseZ = 100;
    std::array<SpriteRasterRow, 65> spans{};
    spans[0] = {0, 1, SpriteRasterRow::FlatDepth, 0, 0, 1, 1};
    spans[1] = spans[64] = {4, 1, SpriteRasterRow::FlatDepth, 0, 0, 0, 1};
    auto input = scene.Native({});
    input.commands = commands;
    input.rows = spans;
    RasterFailure failure{};
    const auto render = [&] {
        return raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), input, failure);
    };
    const auto valid = commands[1];
    auto expected = scene;
    expected.color[1] = expected.color[4] = Unlit;
    auto* view = render();
    if (!view || CheckPixels(owner, *view, expected, "shared TMP rows")) return 1;
    const auto rejected = [&] {
        const bool result = !render() && failure == RasterFailure::InvalidInput;
        commands[1] = valid;
        return result;
    };
    commands[1].width = 1;
    if (!rejected()) return Fail("shared TMP rows", "accepted narrower span");
    commands[1].height = 2;
    if (!rejected()) return Fail("shared TMP rows", "accepted extra invalid row");
    commands[1].mode = SceneRasterMode::TerrainDepth;
    commands[1].depthWrite = 1;
    if (!rejected()) return Fail("shared TMP rows", "accepted missing depth");
    commands[1].firstRow = 64;
    if (!rejected()) return Fail("shared TMP rows", "accepted colliding offset");
    commands[1].paletteOffset = 513;
    if (!rejected()) return Fail("shared TMP rows", "skipped per-command palette check");
    spans[0].rleOffset = 4;
    if (!rejected()) return Fail("shared TMP rows", "reused prior submission after edit");
    spans[0].rleOffset = 0;
    view = render();
    return view ? CheckPixels(owner, *view, expected, "retry shared TMP rows") : 1;
}

int CheckRowValidation()
{
    using M = SceneRasterMode;
    Scene scene(32, 32, 0x4210);
    std::array<unsigned, 8> data{};
    std::array<SpriteRasterRow, 2> spans{};
    auto input = scene.Native({});
    input.bytes = data;
    input.rows = spans;
    auto& command = scene.command;
    for (const auto mode : {M::LitSprite, M::ShadowSprite, M::Blend50, M::IndexedSprite, M::GlyphAlpha,
                            M::GlyphMask, M::HudImage, M::ExtensionArgb, M::Spotlight, M::TerrainDepth}) {
        const bool direct = mode == M::HudImage || mode == M::ExtensionArgb;
        command = {1, 1, 8, 2, 0, 0, direct ? 0u : 256u, 0, 0, mode, mode == M::TerrainDepth};
        const unsigned n = mode == M::ExtensionArgb ? 32 : mode == M::HudImage ? 16 : mode == M::GlyphMask ? 1 : 8;
        spans.fill({32 - n, n, SpriteRasterRow::FlatDepth});
        if (mode == M::TerrainDepth) {
            spans[1].depthOffset = 24;
            spans[1].pixelCount = 8;
        }
        const auto good = command;
        const auto row = spans[1];
        const auto reject = [&] {
            const bool accepted = Check_Raster_Input(input);
            spans[1] = row;
            command = good;
            return !accepted;
        };
        if (!Check_Raster_Input(input)) return Fail("validation", "exact byte extent");
        command.firstRow = 1;
        if (!reject()) return Fail("validation", "short row span");
        command.depthWrite = 2;
        if (!reject()) return Fail("validation", "depth flag");
        spans[1].rleOffset = UINT_MAX;
        if (!reject()) return Fail("validation", "wrapped byte offset");
        if (mode == M::LitSprite || mode == M::ShadowSprite || mode == M::Blend50) {
            spans[1].rleSize = 0;
            if (!reject()) return Fail("validation", "empty RLE row");
            spans[1].depthOffset = 23;
            spans[1].firstColumn = 1;
            if (!Check_Raster_Input(input)) return Fail("validation", "exact depth extent");
            ++spans[1].firstColumn;
            if (!reject()) return Fail("validation", "short depth plane");
            spans[1].depthOffset = 0;
            spans[1].firstColumn = UINT_MAX;
            if (!reject()) return Fail("validation", "wrapped column");
        } else {
            command.voxelSlot = 0;
            if (!reject()) return Fail("validation", "unexpected projection");
        }
        if (!Check_Raster_Input(input)) return Fail("validation", "retry");
    }
    return 0;
}

int CheckFlatRows(Device& owner)
{
    using M = SceneRasterMode;
    Dx11SpriteRaster raster;
    Scene scene(19, 5, 0x1234);
    std::array<unsigned, 8> data{};
    data.fill(0x01010101);
    std::array<SpriteRasterRow, 2> descriptors{};
    auto input = scene.Native({1});
    input.bytes = data;
    input.rows = descriptors;
    const auto valid = [&](bool accept) {
        RasterFailure failure{};
        auto* view = raster.Render_Checked(*owner.device.Get(), *owner.context.Get(), input, failure);
        return accept ? view && failure == RasterFailure::None : !view && failure == RasterFailure::InvalidInput;
    };
    // Tight extent on the last row. Mutate the same backing storage between
    // submissions so stale validation and a missing tail check are visible.
    for (auto mode : {M::IndexedSprite, M::GlyphAlpha, M::GlyphMask, M::Spotlight, M::HudImage,
                      M::ExtensionArgb, M::ShadowSprite, M::Blend50}) {
        const bool argb = mode == M::ExtensionArgb;
        scene.command = {9, 3, argb ? 7 : 10, 2, 0, 0, argb ? 0u : 256u, 0, 0, mode, 0};
        if (mode == M::HudImage) {
            scene.command.shadeOffset = 5;
            scene.command.paletteOffset = 10;
        }
        const bool raw = mode == M::ShadowSprite || mode == M::Blend50;
        const bool glyph = mode == M::GlyphMask;
        const unsigned size = argb ? 28 : glyph ? 3 : 10;
        descriptors.fill({0, size, SpriteRasterRow::FlatDepth, 10, glyph ? 7 : 0, 0, raw ? size : 0});
        auto& row = descriptors.back();
        row.rleOffset = unsigned(input.bytes.size_bytes()) - size;
        const auto good = row;
        if (!valid(true)) return Fail("flat rows", "rejected exact end");
        const auto reject = [&] {
            const bool rejected = valid(false);
            row = good;
            return rejected;
        };
        ++row.rleOffset;
        if (!reject()) return Fail("flat rows", "past end");
        row.rleOffset = UINT_MAX;
        if (!reject()) return Fail("flat rows", "wrapped offset");
        --row.rleSize;
        if (!reject()) return Fail("flat rows", "short row");
        row.depthOffset = 0;
        if (!reject()) return Fail("flat rows", "unexpected depth");
        row.leadSkip = -1;
        if (!reject()) return Fail("flat rows", "negative skip");
        row.leadSkip = glyph ? 8 : 1;
        if (!reject()) return Fail("flat rows", "excess skip");
        if (raw) {
            --row.pixelCount;
            if (!reject()) return Fail("flat rows", "short index count");
            scene.command.depthWrite = 1;
            if (!valid(mode == M::ShadowSprite)) return Fail("flat rows", "raw depth write policy");
            --row.pixelCount;
            if (!reject()) return Fail("flat rows", "short depth-writing row");
            scene.command.depthWrite = 2;
            if (!reject()) return Fail("flat rows", "invalid depth flag");
            scene.command.depthWrite = 0;
        } else if (mode == M::IndexedSprite) {
            scene.command.depthWrite = 1;
            if (!valid(true)) return Fail("flat rows", "indexed depth write");
            scene.command.depthWrite = 2;
            if (!reject()) return Fail("flat rows", "invalid indexed depth flag");
            scene.command.depthWrite = 0;
        }
        input.bytes = input.bytes.first(1);
        if (!valid(false)) return Fail("flat rows", "short byte stream");
        input.bytes = data;
        if (!valid(true)) return Fail("flat rows", "retry");
        if (argb) {
            // Still within the byte extent but unsafe for an aligned Load.
            --row.rleOffset;
            if (!reject()) return Fail("extension tile", "unaligned source");
            row.firstColumn = 4;
            if (!reject()) return Fail("extension tile", "unexpected second plane");
            scene.command.depthWrite = 1;
            if (!reject()) return Fail("extension tile", "depth write");
            scene.command.depthWrite = 0;
            scene.command.paletteOffset = 1;
            if (!reject()) return Fail("extension tile", "palette alias");
            scene.command.paletteOffset = 0;
            if (!valid(true)) return Fail("extension tile", "valid retry");
        }
    }
    return 0;
}

// Manual runs only. Bracket Render on both timelines. Device timestamps
// include uploads and any queue gaps, but exclude host wakeup and readback.
int MeasureSubmit(Device& owner, Dx11SpriteRaster& raster, SpriteRasterInput input, unsigned samples,
    std::span<const SpriteRasterCommand> alternate = {}, bool switchTerrain = true)
{
    using Clock = std::chrono::steady_clock;
    D3D11_QUERY_DESC range{D3D11_QUERY_TIMESTAMP_DISJOINT}, stamp{D3D11_QUERY_TIMESTAMP};
    ComPtr<ID3D11Query> interval, begin, end;
    if (FAILED(owner.device->CreateQuery(&range, &interval)) || FAILED(owner.device->CreateQuery(&stamp, &begin)) ||
        FAILED(owner.device->CreateQuery(&stamp, &end))) return Fail("timing", "create timestamp queries");
    std::vector<double> cpu(samples), gpu(samples);
    const auto original = input.commands;
    unsigned recorded = 0;
    for (unsigned i = 0; recorded < samples && i < samples + 32; ++i) {
        if (!alternate.empty()) {
            // Warm both destinations, then alternate on every measured frame.
            const unsigned visit = i < 8 ? i / 4 : i;
            input.commands = (visit & 1) ? alternate : original;
            if (switchTerrain) {
                auto& stream = input.planes.terrain;
                stream.id = 100 + visit;
                if (stream.commands) stream.commandId = stream.id;
            }
        }
        owner.context->Begin(interval.Get());
        owner.context->End(begin.Get());
        const auto start = Clock::now();
        if (!raster.Render(*owner.device.Get(), *owner.context.Get(), input)) return Fail("timing", "render");
        const auto submitted = Clock::now();
        owner.context->End(end.Get());
        owner.context->End(interval.Get());
        const auto read = [&](ID3D11Query* query, auto& result) {
            HRESULT status;
            while ((status = owner.context->GetData(query, &result, sizeof(result), 0)) == S_FALSE) {
                if (Clock::now() - submitted > std::chrono::seconds(5)) return false;
                Sleep(0);
            }
            return status == S_OK;
        };
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT timing{};
        UINT64 first{}, last{};
        if (!read(interval.Get(), timing) || !read(begin.Get(), first) || !read(end.Get(), last))
            return Fail("timing", "timestamp read");
        if (i < 8 || timing.Disjoint || !timing.Frequency || last < first) continue;
        cpu[recorded] = std::chrono::duration<double, std::micro>(submitted - start).count();
        gpu[recorded++] = double(last - first) * 1e6 / timing.Frequency;
    }
    if (recorded != samples) return Fail("timing", "insufficient valid timestamps");
    std::sort(cpu.begin(), cpu.end());
    std::sort(gpu.begin(), gpu.end());
    std::printf("commands=%zu retained=%u samples=%u submit_us_p50=%.1f submit_us_p95=%.1f gpu_us_p50=%.1f gpu_us_p95=%.1f submit_us_p99=%.1f gpu_us_p99=%.1f\n",
        input.commands.size(), input.planes.terrain.commands, samples, cpu[samples / 2], cpu[samples * 95 / 100],
        gpu[samples / 2], gpu[samples * 95 / 100], cpu[samples * 99 / 100], gpu[samples * 99 / 100]);
    return 0;
}

int MeasureValidation(const SpriteRasterInput& input)
{
    using Clock = std::chrono::steady_clock;
    std::array<double, 401> us;
    for (unsigned i = 0; i < 16 + us.size(); ++i) {
        const auto start = Clock::now();
        if (!Check_Raster_Input(input)) return Fail("validation", "rejected benchmark input");
        if (i >= 16) us[i - 16] = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    }
    std::sort(us.begin(), us.end());
    std::printf("commands=%zu rows=%zu validation_p50=%.2f validation_p95=%.2f\n",
        input.commands.size(), input.rows.size(), us[us.size() / 2], us[us.size() * 95 / 100]);
    return 0;
}

// Offscreen throughput test. Wait only when recycling the oldest of three
// event slots. Keep driver submission, waiting and readback separate.
int MeasureQueue(Device& owner, Dx11SpriteRaster& raster, SpriteRasterInput input,
    const Scene& expected, unsigned samples, bool reuse, unsigned change,
    std::span<const SpriteRasterCommand> moving = {})
{
    using Clock = std::chrono::steady_clock;
    using Times = std::vector<double>;
    Times publish(samples), submit(samples), upload(samples), row(samples), wait(samples), interval(samples);
    std::vector<SpriteRasterRow> snapshot, source(input.rows.begin(), input.rows.end());
    const auto initial = input.planes.terrain;
    TerrainStreamPrefix prior{};
    std::array<ComPtr<ID3D11Query>, 3> events;
    const D3D11_QUERY_DESC desc{D3D11_QUERY_EVENT};
    for (auto& event : events) {
        if (FAILED(owner.device->CreateQuery(&desc, event.GetAddressOf()))) return Fail("queue", "event");
    }
    static thread_local Clock::time_point marks[4];
    Set_Upload_Phase_Check([](unsigned phase) noexcept { marks[phase] = Clock::now(); });
    static thread_local unsigned ready, late;
    Set_Bin_Preparation_Check([](bool used) noexcept { ++(used ? ready : late); });
    wchar_t setting[2]{};
    const bool observe = GetEnvironmentVariableW(L"YR_X64_BENCH_UPLOAD_TRACE", setting, 2) == 1 && setting[0] == L'1';
    unsigned pending{}, switches{}, both{}, spares{};
    std::size_t peak{}, transferred{};
    struct Reset { ~Reset() { Set_Upload_Phase_Check(nullptr); Set_Bin_Preparation_Check(nullptr); } } reset;
    const auto micros = [](auto elapsed) { return std::chrono::duration<double, std::micro>(elapsed).count(); };
    constexpr unsigned warmup = 12;
    const auto stationary = input.commands;
    if (!moving.empty() && !(samples & 1)) return Fail("queue", "final frame must match oracle");
    ID3D11ShaderResourceView* output = nullptr;
    auto previous = Clock::now();
    for (unsigned i = 0; i < warmup + samples; ++i) {
        if (i == warmup) ready = late = 0;
        input.commands = (i & 1) && !moving.empty() ? moving : stationary;
        auto* event = events[i % events.size()].Get();
        const auto before = Clock::now();
        if (i >= events.size()) {
            HRESULT result;
            while ((result = owner.context->GetData(event, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH)) == S_FALSE) {
                if (Clock::now() - before > std::chrono::seconds(5)) return Fail("queue", "timeout");
                Sleep(0);
            }
            if (result != S_OK) return Fail("queue", "event read");
        }
        const auto start = Clock::now();
        // Alternate one row at the end or at the first sprite. Keep the
        // sprite in front of the ground, so the same pixel oracle applies.
        if (change == 1) source.back().baseZ = i & 1;
        if (change == 2) source[initial.rows].baseZ = SpriteZ + int(i & 1);
        auto next = initial;
        if (reuse) PublishSpriteRows(snapshot, source, prior, next);
        else {
            snapshot.resize(prior.rows);
            snapshot.insert(snapshot.end(), source.begin() + prior.rows, source.end());
        }
        prior = next;
        input.planes.terrain = next;
        input.rows = snapshot;
        std::optional<RasterUploadTrace> sample;
        if (observe) sample.emplace();
        const auto published = Clock::now();
        output = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
        const auto end = Clock::now();
        if (!output) return Fail("queue", "render");
        owner.context->End(event);
        owner.context->Flush(); // No Present in this test. Submit without waiting.
        const auto sent = Clock::now();
        if (i >= warmup) {
            const auto j = i - warmup;
            wait[j] = micros(start - before);
            publish[j] = micros(published - start);
            submit[j] = micros(end - start);
            upload[j] = micros(marks[3] - marks[0]);
            row[j] = micros(marks[2] - marks[1]);
            interval[j] = micros(sent - previous);
            if (sample) {
                pending += !std::strcmp(sample->prior, "pending");
                switches += !std::strcmp(sample->selection, "switch");
                both += !std::strcmp(sample->selection, "both_pending");
                spares += sample->slot;
                peak = (std::max)(peak, sample->spareBytes);
                transferred += sample->commands.bytes + sample->rows.bytes + sample->images.bytes + sample->tables.bytes;
            }
        }
        previous = sent;
    }
    if (!output || CheckPixels(owner, *output, expected, "queued layers")) return 1;
    std::printf("commands=%zu samples=%u reuse=%u change=%u", input.commands.size(), samples,
        unsigned(reuse), unsigned(change));
    std::printf(" moving=%u ready=%u late=%u", unsigned(!moving.empty()), ready, late);
    if (observe) std::printf(" pending=%u switches=%u both_pending=%u spare_uses=%u peak_spare=%zu stream_bytes=%zu",
        pending, switches, both, spares, peak, transferred);
    const auto report = [&](const char* name, Times& times) {
        std::sort(times.begin(), times.end());
        std::printf(" %s_p50=%.2f %s_p95=%.2f", name, times[samples / 2], name, times[samples * 95 / 100]);
    };
    report("publish", publish);
    report("row", row);
    report("upload", upload);
    report("submit", submit);
    report("wait", wait);
    report("interval", interval);
    std::putchar('\n');
    return 0;
}

enum class LayerTest { Submit, Validate, Queue, Cameras, Motion, Prepare, Prepare1080, Terrain, SparseTerrain };

int CheckLayers(Device& owner, unsigned sprites, unsigned samples = 0, bool retainedFirst = false,
    LayerTest test = LayerTest::Submit)
{
    using M = SceneRasterMode;
    const bool terrainOnly = test == LayerTest::Terrain || test == LayerTest::SparseTerrain;
    const bool medium = test == LayerTest::Prepare1080;
    const bool hd = medium || terrainOnly;
    const int w = hd ? 1920 : samples ? 1600 : 113, h = hd ? 1080 : samples ? 900 : 61;
    Scene scene(w, h, 0x4210);
    std::fill(scene.depth.begin(), scene.depth.end(), 0xffff);
    auto expected = scene;
    expected.command.mode = M::Solid; // Compare the prepared planes verbatim.
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> descriptors;
    std::array<unsigned, 43> stream{};
    std::fill_n(stream.begin(), 15, 0x01010101u);
    // Bytes 60..119 are the terrain depth plane. Keep sprite data separate.
    std::fill_n(stream.begin() + 30, 12, 0x01000101u); // Indexed, every fourth pixel transparent.
    stream[42] = 0xffu;
    // One resident diamond, depth samples zero. Neighboring tiles share rows.
    for (int y = 0; y < 30; ++y) {
        const unsigned n = 4 * (std::min)(y + 1, 30 - y);
        descriptors.push_back({0, n, 60, 0, 0, (60 - n) / 2, n});
    }
    for (int y = 0; y <= h - 30; y += 15) {
        for (int x = (y % 2) * 30; x <= w - 60; x += (medium || test == LayerTest::SparseTerrain) ? 120 : 60) {
            commands.push_back({x, y, 60, 30, 0, 0, 256, 400, 0, M::TerrainDepth, 1});
        }
    }
    const unsigned tiles = unsigned(commands.size());
    std::mt19937 rng(382);
    for (unsigned i = 0; i < sprites; ++i) {
        const int x = rng() % (w - 47), y = rng() % (h - 31);
        const auto mode = i % 7 == 0 ? M::ShadowSprite : i % 7 == 1 ? M::LitSprite : M::IndexedSprite;
        const unsigned tint = mode == M::ShadowSprite ? 0x7befu : i & 0x7ffu;
        commands.push_back({x, y, 48, 32, unsigned(descriptors.size()), 0, 256, 0, tint, mode, mode == M::LitSprite});
        for (int row = 0; row < 32; ++row) {
            descriptors.push_back({mode == M::IndexedSprite ? 120u : 0u, 48, SpriteRasterRow::FlatDepth, 100 + row});
        }
    }
    // A fixed amount of text over both workloads, with independent row descriptors.
    for (unsigned i = 0; i < (terrainOnly ? 0u : medium ? 355u : samples ? 512u : 16u); ++i) {
        const int x = (i * 8) % (w - 7), y = (i * 8 / (w - 7)) * 16;
        commands.push_back({x, y, 8, 16, unsigned(descriptors.size()), 0, 0, 0, 0x07e0, M::GlyphMask, 0});
        descriptors.insert(descriptors.end(), 16, SpriteRasterRow{168, 1, SpriteRasterRow::FlatDepth});
    }
    // Replay in draw order without using bins. Equal Z wins on terrain,
    // loses on sprites, and shadows and indexed sprites leave Z untouched.
    for (const auto& c : commands) {
        for (int y = 0; y < c.height; ++y) {
            const auto& row = descriptors[c.firstRow + y];
            const bool tile = c.mode == M::TerrainDepth;
            const auto width = tile ? row.pixelCount : unsigned(c.width);
            for (unsigned dx = 0; dx < width; ++dx) {
                const unsigned x = c.x + row.firstColumn + dx;
                auto& z = expected.depth[(c.y + y) * w + x];
                auto& color = expected.color[(c.y + y) * scene.stride + x];
                if (c.mode == M::GlyphMask) {
                    color = static_cast<unsigned short>(c.tint);
                    continue;
                }
                if (c.mode == M::IndexedSprite && dx % 4 == 2) continue;
                if (tile ? c.baseZ > z : row.baseZ >= z) continue;
                if (c.depthWrite) z = static_cast<unsigned short>(tile ? c.baseZ : row.baseZ);
                color = static_cast<unsigned short>(c.mode == M::ShadowSprite ? (color >> 1) & c.tint : Unlit | c.tint);
            }
        }
    }
    auto input = scene.Native({1});
    input.planes.terrain = {1, 30, 30, unsigned(tables.size())};
    input.commands = commands;
    input.rows = descriptors;
    input.bytes = stream;
    Dx11SpriteRaster raster;
    if (terrainOnly) {
        for (bool retain : {true, false}) {
            if (!retain && test == LayerTest::SparseTerrain) break;
            auto& terrain = input.planes.terrain;
            terrain.commands = retain ? tiles : 0;
            terrain.commandId = retain ? 1 : 0;
            std::printf("terrain=%s ", test == LayerTest::SparseTerrain ? "sparse" : "dense");
            if (MeasureSubmit(owner, raster, input, samples)) return 1;
            auto* view = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
            if (!view || CheckPixels(owner, *view, expected, "terrain timing")) return 1;
        }
        return 0;
    }
    if (test == LayerTest::Cameras) {
        auto alternate = commands;
        for (unsigned i = 0; i < tiles; ++i) alternate[i].baseZ += 10;
        // Changing stream ids forces equivalent uploads on both paths.
        // A zero retained command count disables history, keeping the TMP pass.
        for (bool cache : {false, true, true, false}) {
            Dx11SpriteRaster target;
            input.planes.terrain.commands = cache ? tiles : 0;
            if (MeasureSubmit(owner, target, input, samples, alternate)) return 1;
        }
        return 0;
    }
    if (test != LayerTest::Submit) {
        input.planes.terrain.commands = tiles;
        input.planes.terrain.commandId = 1;
        if (test == LayerTest::Prepare || medium) {
            // Keep the terrain and text fixed. Alternate all foreground
            // sprites across bin boundaries, with and without row uploads.
            auto moving = commands;
            for (auto& c : std::span(moving).subspan(tiles, sprites))
                c.x += c.x + c.width + 16 <= w ? 16 : -16;
            return MeasureQueue(owner, raster, input, expected, samples, true, 0) ||
                MeasureQueue(owner, raster, input, expected, samples, true, 0, moving) ||
                MeasureQueue(owner, raster, input, expected, samples, true, 2, moving);
        }
        if (test == LayerTest::Motion) {
            for (const char* motion : {"within", "cross", "reorder"}) {
                auto alternate = commands;
                auto actors = std::span(alternate).subspan(tiles, sprites);
                if (std::strcmp(motion, "reorder") == 0) {
                    std::reverse(actors.begin(), actors.end());
                } else {
                    for (auto& c : actors) {
                        // A 48px sprite aligned to a bin has no room to move
                        // without touching a fourth bin. Leave those in place.
                        if (*motion == 'w') {
                            if (c.x % 16) c.x += c.x % 16 == 1 ? 1 : -1;
                        } else c.x += c.x + c.width + 16 <= w ? 16 : -16;
                    }
                }
                std::printf("motion=%s ", motion);
                if (MeasureSubmit(owner, raster, input, samples, alternate, false)) return 1;
            }
            return 0;
        }
        if (test == LayerTest::Queue) {
            for (unsigned change : {0u, 1u, 2u}) {
                if (MeasureQueue(owner, raster, input, expected, samples, retainedFirst, change) ||
                    MeasureQueue(owner, raster, input, expected, samples, !retainedFirst, change)) return 1;
            }
            return 0;
        }
        return MeasureValidation(input);
    }
    auto* view = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
    if (!view || CheckPixels(owner, *view, expected, "layered sprites")) return Fail("layers", "render or comparison");
    const auto trial = [&](bool retain) {
        auto& terrain = input.planes.terrain;
        terrain.commands = retain ? tiles : 0;
        terrain.commandId = retain ? 1 : 0;
        static unsigned transferred, indexBytes;
        Set_Index_Upload_Check([](unsigned n) noexcept { indexBytes += n; });
        Set_Command_Upload_Check([](unsigned n) noexcept { transferred += n; });
        struct Reset { ~Reset() { Set_Command_Upload_Check(nullptr); Set_Index_Upload_Check(nullptr); } } reset;
        for (unsigned i = 0; i < 2; ++i) {
            transferred = 0;
            indexBytes = 0;
            view = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
            const auto skip = i && retain ? tiles : 0;
            if (!view || transferred != (commands.size() - skip) * sizeof(SpriteRasterCommand))
                return Fail("layered sprites", "unexpected command upload size");
        }
        if (CheckPixels(owner, *view, expected, "resident layered sprites")) return 1;
        Set_Command_Upload_Check(nullptr);
        Set_Index_Upload_Check(nullptr);
        if (!samples) return 0;
        std::printf("index_upload_bytes=%u ", indexBytes);
        std::printf("tiles=%u command_upload_bytes=%u ", tiles, transferred);
        return MeasureSubmit(owner, raster, input, samples);
    };
    return trial(retainedFirst) || trial(!retainedFirst);
}

int CheckPlanes(Device& owner, D3D_DRIVER_TYPE driver)
{
    if (CheckRowValidation() || CheckBaseDispatch(owner) || CheckSharedTerrainRows(owner) || CheckFlatRows(owner) ||
        CheckTerrainHistory(owner) || CheckTerrainCommands(owner) || CheckIndexWidths(owner) ||
        CheckUploadDispatch() || CheckRowSnapshots(owner)) return 1;
    if (CheckUploadSlots(owner) || CheckTableSnapshots(owner) || CheckWideRle(owner) || CheckLayers(owner, 512)) return 1;
    Set_Native_Scene_Plane_Checks(CountUpload, AllowAllocation);
    if (CheckWave(owner) || CheckRipple(owner) || CheckChrono(owner)) return 1;
#ifdef YR_MODERN_BUILD
    if (CheckPublication(owner) || CheckWorldFrameTransitions() || CheckFrameOverlays(owner) ||
        CheckDepthRing(owner, driver) || CheckChronoGame(owner, driver) ||
        CheckRippleGame(owner) || CheckWaveGame(owner)) return 1;
    {
        PaletteBank888 bank(1024 * 1024);
        if (CheckChronoGame(owner, driver, true)) return 1;
        std::puts("PASS RGB888 native freeze, publication, same-frame reuse, device rebuild and CPU replay");
    }
#endif
    if (CheckDepthClear(owner) || CheckColorClear(owner) || CheckTerrainExtra(owner) || CheckAlphaSwitch(owner)) return 1;
    if (CheckScroll(owner) || CheckTerrainStream(owner)) return 1;
    Dx11SpriteRaster raster;
    Scene scene(19, 11, 0x4120);
    const auto full = scene.PlaneBytes();
    const auto native = [&](NativeSceneChanges changes, std::initializer_list<unsigned> expected, const char* stage) {
        return CheckRender(raster, owner, scene, scene.Native(changes), expected, stage);
    };
    if (native({1}, {full, full, full}, "first native upload") || CheckAllocations(3, "first native upload")) return 1;
    --scene.command.x;
    if (native({1}, {}, "same planes with a moved command") || CheckAllocations(0, "same revision")) return 1;
    ++scene.command.x;

    const ScenePlaneRect colorRect{15, 7, 18, 10};
    for (unsigned y = colorRect.top; y < colorRect.bottom; ++y) {
        for (unsigned x = colorRect.left; x < colorRect.right; ++x) {
            scene.color[y * scene.stride + x] = static_cast<unsigned short>(0xf001 + y * 19 + x);
        }
    }
    if (native({2, 1, colorRect}, {18}, "padded color crossing rows and raster bins")) return 1;
    constexpr unsigned sprite = 9 * 19 + 17;
    scene.depth[sprite - 19] = 99;
    scene.alpha[sprite] = 17;
    if (native({3, 2, {}, {17, 8, 18, 10}, {17, 9, 19, 11}}, {4, 8}, "independent depth and alpha boxes")
        || native({4, 3}, {}, "new revision with no plane edits")) return 1;

    uploadCount = 0;
    auto invalid = scene.Native({5, 4, {}, {17, 9, 20, 10}});
    if (raster.Render(*owner.device.Get(), *owner.context.Get(), invalid) || uploadCount) {
        return Fail("invalid region", "accepted or modified a plane");
    }
    scene.depth[sprite] = 90;
    if (native({5, 4, {}, {17, 9, 18, 10}}, {2}, "retry corrected depth region")) return 1;

    scene.color[0] = 0x0777;
    scene.depth[sprite] = 590;
    scene.alpha[sprite] = 0;
    scene.color[10 * scene.stride + 18] = 0x1111;
    const NativeSceneChanges skipped{7, 6, {18, 10, 19, 11}};
    if (native(skipped, {full, full, full}, "missed intermediate revision")) return 1;

    Scene packed(19, 11, 0x6250);
    std::vector<unsigned> packedColor(packed.depth.size());
    std::vector<unsigned> packedAlpha(packed.alpha.size());
    for (unsigned i = 0; i < packedColor.size(); ++i) packedColor[i] = packed.PackedBase(i);
    auto packedInput = packed.Input();
    packedInput.pixels = packedColor;
    packedInput.alpha = packedAlpha;
    if (CheckRender(raster, owner, packed, packedInput, {}, "switch to packed planes")
        || native(skipped, {full, full, full}, "switch back to native planes")) return 1;

    scene.color[0] = 0x1234;
    if (native({}, {full, full, full}, "untracked native input")) return 1;
    scene.color[0] = 0x5678;
    if (native({}, {full, full, full}, "untracked input in the same storage")
        || native({8, 7, {0, 0, 1, 1}}, {full, full, full}, "tracked input after an untracked upload")) return 1;

    Scene resized(11, 19, 0x3300); // Same pixel count, different row geometry.
    const auto resizedInput = resized.Native({9, 8});
    allocationLimit = 2;
    allocationCount = uploadCount = 0;
    if (raster.Render(*owner.device.Get(), *owner.context.Get(), resizedInput)
        || allocationCount != 3 || uploadCount) return Fail("failed resize", "expected failure allocating the third plane");
    allocationLimit = 3;
    if (CheckRender(raster, owner, resized, resizedInput, {full, full, full}, "retry partial allocation")
        || CheckAllocations(1, "retry partial allocation")) return 1;

    Device replacement;
    if (FAILED(replacement.Create(driver))) return Fail("rebuild", "create replacement device");
    if (CheckRender(raster, replacement, resized, resizedInput, {full, full, full}, "replacement device")
        || CheckAllocations(3, "replacement device")
        || CheckRender(raster, replacement, resized, resizedInput, {}, "reuse after device replacement")) return 1;
    if (CheckPauseFooter(owner, replacement) || CheckResidentBins(owner, replacement)) return 1;
    std::puts("Native scene residency passed pixel, upload, switch, and recovery checks.");
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
#ifdef YR_MODERN_BUILD
    // Use ECS attribution even when the launching shell selects the legacy baseline.
    SetEnvironmentVariableA("YR_X64_ECS_WORKERS", "0");
#endif
#ifdef YR_MODERN_BUILD
    if (argc == 2 && std::strcmp(argv[1], "--world-cpu") == 0) return CheckWorldFrameTransitions();
    YR::Simd::Initialize("Auto");
    if (argc == 2 && std::strcmp(argv[1], "bench-alpha") == 0) return BenchmarkAlpha();
#endif
    Device owner;
    if (argc == 2 && std::strcmp(argv[1], "--bench-validation") == 0)
        return CheckLayers(owner, 192, 1, false, LayerTest::Validate) || CheckLayers(owner, 4096, 1, false, LayerTest::Validate);
    bool publication = false, worldFrameOnly = false;
#ifdef YR_MODERN_BUILD
    worldFrameOnly = argc == 3 && std::strcmp(argv[2], "--world-frame") == 0;
    const bool sealed = argc == 3 && std::strcmp(argv[2], "--bench-publication-sealed") == 0;
    publication = sealed || (argc == 3 && std::strcmp(argv[2], "--bench-publication") == 0);
#endif
    const bool reuseFirst = argc == 3 && std::strcmp(argv[2], "--bench-queue-first") == 0;
    const bool cameras = argc == 3 && std::strcmp(argv[2], "--bench-cameras") == 0;
    const bool terrain = argc == 3 && std::strcmp(argv[2], "--bench-terrain") == 0;
    const bool motion = argc == 3 && std::strcmp(argv[2], "--bench-motion") == 0;
    const bool prepare = argc == 3 && std::strcmp(argv[2], "--bench-prepare") == 0;
    const bool medium = argc == 3 && std::strcmp(argv[2], "--bench-prepare-1080") == 0;
    const bool queue = reuseFirst || (argc == 3 && std::strcmp(argv[2], "--bench-queue") == 0);
    const bool retainedFirst = argc == 3 && std::strcmp(argv[2], "--bench-retained-first") == 0;
    const bool bench = retainedFirst || (argc == 3 && std::strcmp(argv[2], "--bench") == 0);
    const bool hardware = argc >= 2 && std::strcmp(argv[1], "hardware") == 0;
    const bool timing = bench || queue || cameras || terrain || motion || prepare || medium || publication;
    if ((!timing && !worldFrameOnly && argc != 2) || (!hardware && std::strcmp(argv[1], "warp") != 0)) {
        return Fail("dx11_scene_planes_check", "expected --bench-validation or warp/hardware [--world-frame | --bench | --bench-retained-first | --bench-queue | --bench-queue-first | --bench-cameras | --bench-terrain | --bench-motion | --bench-prepare[-1080] | --bench-publication[-sealed] (game-linked)]");
    }
    const auto driver = hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP;
    const auto status = owner.Create(driver, timing);
    if (FAILED(status)) {
        std::fprintf(stderr, "D3D11CreateDevice: 0x%08lX\n", static_cast<unsigned long>(status));
        return hardware ? 77 : 1;
    }
#ifdef YR_MODERN_BUILD
    if (worldFrameOnly) {
        Set_Native_Scene_Plane_Checks(CountUpload, AllowAllocation);
        if (CheckPublication(owner) || CheckWorldFrameTransitions() || CheckFrameOverlays(owner)) return 1;
        std::puts("PASS sealed frame, terrain versions, color/Z/alpha, fog loan, overlay and CPU replay.");
        return 0;
    }
    if (publication) return BenchmarkPublication(owner, sealed);
#endif
    if (cameras) return CheckLayers(owner, 192, hardware ? 201 : 41, false, LayerTest::Cameras);
    if (terrain) return CheckLayers(owner, 0, hardware ? 201 : 41, false, LayerTest::Terrain) ||
        CheckLayers(owner, 0, hardware ? 201 : 41, false, LayerTest::SparseTerrain);
    // Approximate the command and HUD counts of the archived 100-unit
    // combat runs. This is a synthetic workload, not a replay of their VXLs.
    if (medium) return CheckLayers(owner, 1792, hardware ? 201 : 41, false, LayerTest::Prepare1080);
    if (prepare) {
        const unsigned samples = hardware ? 201 : 41;
        return CheckLayers(owner, 192, samples, false, LayerTest::Prepare) ||
            CheckLayers(owner, 4096, samples, false, LayerTest::Prepare);
    }
    if (motion) {
        const unsigned samples = hardware ? 201 : 41;
        return CheckLayers(owner, 192, samples, false, LayerTest::Motion) ||
            CheckLayers(owner, 4096, samples, false, LayerTest::Motion);
    }
    if (queue) {
        const unsigned samples = hardware ? 201 : 41;
        return CheckLayers(owner, 192, samples, reuseFirst, LayerTest::Queue) ||
            CheckLayers(owner, 4096, samples, reuseFirst, LayerTest::Queue);
    }
    if (bench) {
        const unsigned samples = hardware ? 201 : 41;
        return CheckLayers(owner, 192, samples, retainedFirst) || CheckLayers(owner, 4096, samples, retainedFirst);
    }
    return CheckPlanes(owner, driver);
}
