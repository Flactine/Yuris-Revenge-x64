// SPDX-License-Identifier: GPL-3.0-or-later
#include "vxl_benchmark.h"
#include "dx11_shroud_mask.h"

#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <bit>
#include <mutex>
#include <new>
#include <vector>

namespace YR::Display {
#ifdef YR_DX11_SHROUD_CHECK
thread_local std::size_t shroudUploadBytes = 0;
unsigned shroudCompiles = 0;
#endif
namespace {

using Microsoft::WRL::ComPtr;

constexpr unsigned TileSize = 16;
constexpr unsigned JobsPerRow = 1024;
constexpr unsigned End = 0xffffffffu;
constexpr unsigned MaxCommands = 1u << 20;
constexpr unsigned MaxLinks = 1u << 22;
constexpr unsigned MaxSourceBytes = 1u << 24;
// Tactical::Cell_Shadow returns 0 through 46 after sentinel translation.
constexpr unsigned FramesPerAsset = 47;

enum class Operation : unsigned { Replace, Darken, Fill, Copy, Light, TileLight };

struct Command {
    unsigned x, y, width, height;
    unsigned source, stride, value;
    Operation operation;
};

struct Job {
    unsigned x, y, first, last;
};

struct Link {
    unsigned command, next;
};

static_assert(sizeof(Command) == 32 && sizeof(Job) == 16 && sizeof(Link) == 8);
static_assert(TileSize == 16 && JobsPerRow == 1024 && End == 0xffffffffu);
static_assert(static_cast<unsigned>(Operation::Replace) == 0 &&
    static_cast<unsigned>(Operation::Darken) == 1 && static_cast<unsigned>(Operation::Fill) == 2 &&
    static_cast<unsigned>(Operation::Copy) == 3 && static_cast<unsigned>(Operation::Light) == 4 &&
    static_cast<unsigned>(Operation::TileLight) == 5);

constexpr char MaskShader[] = R"(
struct Command { uint4 rect; uint4 source; };
cbuffer DispatchSize : register(b0) { uint jobCount; uint3 padding; };
StructuredBuffer<uint4> jobs : register(t0);
StructuredBuffer<uint2> links : register(t1);
StructuredBuffer<Command> commands : register(t2);
Buffer<uint> pixels : register(t3);
RWTexture2D<uint> mask : register(u0);

[numthreads(16, 16, 1)]
void Main(uint3 group : SV_GroupID, uint3 thread : SV_GroupThreadID) {
    uint id = group.x + 1024 * group.y;
    if (id >= jobCount) return;

    uint4 job = jobs[id];
    uint2 position = job.xy + thread.xy;
    uint alpha = 0;
    bool changed = false;
    for (uint link = job.z; link != 0xffffffffu; link = links[link].y) {
        Command cmd = commands[links[link].x];
        uint2 local = position - cmd.rect.xy;
        if (any(local >= cmd.rect.zw)) continue;
        if (cmd.source.w == 2u) {
            alpha = cmd.source.z;
        } else {
            uint pixel = pixels[cmd.source.x + local.x + local.y * cmd.source.y];
            if (cmd.source.w == 0u || cmd.source.w == 3u) {
                if (cmd.source.w == 0u && pixel == 0xfeu) continue;
                alpha = pixel;
            } else if (cmd.source.w == 1u) {
                if (pixel > 127u) continue;
                if (!changed) alpha = mask[position];
                alpha = (uint)max((int)(alpha + pixel) - 127, 0);
            } else {
                if (cmd.source.w == 5u) {
                    uint x = cmd.source.z % 60u + local.x;
                    uint y = cmd.source.z / 60u + local.y;
                    uint radius = 2u * min(y, 30u - y);
                    if (x < 30u - radius || x >= 30u + radius) continue;
                }
                if (!changed) alpha = mask[position];
                alpha = min(255u, pixel * alpha / 127u);
            }
        }
        changed = true;
    }
    if (changed) mask[position] = alpha;
}
)";

// Recreating a mask after a lost surface must not recompile the shader
// on the presentation path. Only the bytecode is device independent.
HRESULT MaskBytecode(ComPtr<ID3DBlob>& code)
{
    static std::mutex mutex;
    static ComPtr<ID3DBlob> cached;
    std::lock_guard guard(mutex);
    if (!cached) {
#ifdef YR_DX11_SHROUD_CHECK
        ++shroudCompiles;
#endif
        const auto hr = D3DCompile(MaskShader, sizeof(MaskShader) - 1, "shroud mask", nullptr, nullptr,
            "Main", "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, code.GetAddressOf(), nullptr);
        if (FAILED(hr)) return hr;
        cached = code;
    } else {
        code = cached;
    }
    return S_OK;
}

struct InputBuffer {
    ComPtr<ID3D11Buffer> data;
    ComPtr<ID3D11ShaderResourceView> view;
    unsigned capacity = 0;

    template<class T>
    HRESULT Upload(ID3D11Device& device, ID3D11DeviceContext& context, const std::vector<T>& values)
    {
        const auto count = static_cast<unsigned>(values.size());
        if (!count) return S_OK;
        if (capacity < count) {
            constexpr bool bytes = sizeof(T) == 1;
            const auto newCapacity = (std::max)(16u, std::bit_ceil(count));
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = newCapacity * sizeof(T);
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            desc.MiscFlags = bytes ? 0 : D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            desc.StructureByteStride = bytes ? 0 : sizeof(T);
            D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
            srv.Format = bytes ? DXGI_FORMAT_R8_UINT : DXGI_FORMAT_UNKNOWN;
            srv.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
            srv.Buffer.NumElements = newCapacity;
            ComPtr<ID3D11Buffer> nextData;
            HRESULT hr = device.CreateBuffer(&desc, nullptr, nextData.GetAddressOf());
            if (FAILED(hr)) return hr;
            ComPtr<ID3D11ShaderResourceView> nextView;
            hr = device.CreateShaderResourceView(nextData.Get(), &srv, nextView.GetAddressOf());
            if (FAILED(hr)) return hr;
            data = std::move(nextData);
            view = std::move(nextView);
            capacity = newCapacity;
        }
        const D3D11_BOX box{0, 0, 0, static_cast<unsigned>(count * sizeof(T)), 1, 1};
        context.UpdateSubresource(data.Get(), 0, &box, values.data(), 0, 0);
        return S_OK;
    }
};

struct SourceFrame {
    unsigned start = End;
    unsigned size = 0;
    int stride = 0;
};

} // namespace

struct Dx11ShroudMask::State {
    State(ID3D11Device& device, ID3D11DeviceContext& context, unsigned width, unsigned height,
        unsigned offset) : device(&device), context(&context), width(width), height(height), offset(offset),
        tilesWide((width + TileSize - 1) / TileSize),
        tileJobs(tilesWide * ((height + TileSize - 1) / TileSize), End)
    {}

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11ComputeShader> shader;
    ComPtr<ID3D11Buffer> constants;
    struct Plane {
        ComPtr<ID3D11Texture2D> texture;
        ComPtr<ID3D11ShaderResourceView> srv;
        ComPtr<ID3D11UnorderedAccessView> uav;
    } active, spare;
    bool clearSpare = true;
    InputBuffer gpuJobs, gpuLinks, gpuCommands, gpuPixels;
    const unsigned width, height;
    unsigned offset;
    const unsigned tilesWide;
    std::vector<unsigned> tileJobs;
    std::vector<Job> jobs;
    std::vector<Link> links;
    std::vector<Command> commands;
    std::vector<unsigned char> pixels;
    std::array<SourceFrame, 2 * FramesPerAsset + 1> sources{};
    std::vector<SourceFrame> lights;
    HRESULT status = S_OK;
    bool pendingFill = false;
    unsigned short fillValue = 127;

    HRESULT CreatePlane(Plane& plane)
    {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = width;
        desc.Height = height;
        desc.MipLevels = desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R32_UINT;
        desc.SampleDesc.Count = 1;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
        Plane next;
        HRESULT hr = device->CreateTexture2D(&desc, nullptr, next.texture.GetAddressOf());
        if (FAILED(hr)) return hr;
        hr = device->CreateShaderResourceView(next.texture.Get(), nullptr, next.srv.GetAddressOf());
        if (FAILED(hr)) return hr;
        hr = device->CreateUnorderedAccessView(next.texture.Get(), nullptr, next.uav.GetAddressOf());
        if (SUCCEEDED(hr)) plane = std::move(next);
        return hr;
    }

    HRESULT Initialize(unsigned short value)
    {
        ComPtr<ID3DBlob> code;
        HRESULT hr = MaskBytecode(code);
        if (FAILED(hr)) return hr;
        hr = device->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr,
            shader.GetAddressOf());
        if (FAILED(hr)) return hr;
        hr = CreatePlane(active);
        if (FAILED(hr)) return hr;

        D3D11_BUFFER_DESC cb{};
        cb.ByteWidth = 16;
        cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        hr = device->CreateBuffer(&cb, nullptr, constants.GetAddressOf());
        if (FAILED(hr)) return hr;
        fillValue = value;
        Clear();
        return S_OK;
    }

    void Clear()
    {
        const unsigned values[4]{fillValue, fillValue, fillValue, fillValue};
        context->ClearUnorderedAccessViewUint(active.uav.Get(), values);
    }

    void Reset_Batch()
    {
        // Only jobs touched since the last submission have entries to clear.
        for (const auto& job : jobs) tileJobs[job.y / TileSize * tilesWide + job.x / TileSize] = End;
        jobs.clear();
        links.clear();
        commands.clear();
        pixels.clear();
        sources.fill({});
        lights.clear();
    }

    bool Contains(const Rect& area) const noexcept
    {
        return area.Is_Valid() && area.X >= 0 && area.Y >= 0 &&
            area.X <= static_cast<int>(width) - area.Width && area.Y <= static_cast<int>(height) - area.Height;
    }

    void Append(unsigned x, unsigned y, unsigned w, unsigned h,
        Operation op, unsigned src, unsigned stride, unsigned value)
    {
        if (!w || !h || FAILED(status)) return;
        const auto left = x / TileSize, right = (x + w - 1) / TileSize;
        const auto top = y / TileSize, bottom = (y + h - 1) / TileSize;
        if (commands.size() >= MaxCommands || (right - left + 1) * (bottom - top + 1) > MaxLinks - links.size()) {
            status = E_OUTOFMEMORY;
            return;
        }

        const auto command = static_cast<unsigned>(commands.size());
        commands.push_back({x, y, w, h, src, stride, value, op});
        // Index the rectangle at submission. A thread visits only the commands
        // falling in its dirty tile, in original draw order.
        for (unsigned ty = top; ty <= bottom; ++ty) {
            for (unsigned tx = left; tx <= right; ++tx) {
                auto& index = tileJobs[ty * tilesWide + tx];
                const auto link = static_cast<unsigned>(links.size());
                links.push_back({command, End});
                if (index == End) {
                    index = static_cast<unsigned>(jobs.size());
                    jobs.push_back({tx * TileSize, ty * TileSize, link, link});
                } else {
                    auto& job = jobs[index];
                    links[job.last].next = link;
                    job.last = link;
                }
            }
        }
    }

    void Append_Column(unsigned x, unsigned y, unsigned w, unsigned h,
        Operation op, unsigned src, unsigned stride, unsigned value)
    {
        y %= height;
        const auto first = (std::min)(h, height - y);
        Append(x, y, w, first, op, src, stride, value);
        Append(x, 0, w, h - first, op, src + first * stride, stride,
            op == Operation::TileLight ? value + 60 * first : value);
    }

    void Append_Logical(const Rect& area, Operation op, unsigned src = 0,
        unsigned stride = 0, unsigned value = 127)
    {
        // A flat ring offset can wrap both within the scanline and at the last row.
        // Split into at most four nonoverlapping physical rectangles.
        const auto start = offset + static_cast<unsigned>(area.Y) * width + area.X;
        const auto x = start % width, y = start / width;
        const auto first = (std::min)(static_cast<unsigned>(area.Width), width - x);
        Append_Column(x, y, first, area.Height, op, src, stride, value);
        Append_Column(0, y + 1, area.Width - first, area.Height, op, src + first, stride,
            op == Operation::TileLight ? value + first : value);
    }

    void Clear_Span(unsigned start, unsigned count, unsigned short value)
    {
        const auto x = start % width, y = start / width;
        const auto first = x ? (std::min)(count, width - x) : 0;
        const auto rows = (count - first) / width;
        const auto rest = count - first - rows * width;
        const auto next = y + (first != 0);
        Append(x, y, first, 1, Operation::Fill, 0, 0, value);
        Append(0, next, width, rows, Operation::Fill, 0, 0, value);
        Append(0, next + rows, rest, 1, Operation::Fill, 0, 0, value);
    }

    HRESULT Apply()
    {
        if (FAILED(status) || (jobs.empty() && !pendingFill)) return status;
        const auto count = static_cast<unsigned>(jobs.size());
        if (count) {
            status = gpuJobs.Upload(*device.Get(), *context.Get(), jobs);
            if (SUCCEEDED(status)) status = gpuLinks.Upload(*device.Get(), *context.Get(), links);
            if (SUCCEEDED(status)) status = gpuCommands.Upload(*device.Get(), *context.Get(), commands);
            if (SUCCEEDED(status)) status = gpuPixels.Upload(*device.Get(), *context.Get(), pixels);
            if (FAILED(status)) return status;
#ifdef YR_DX11_SHROUD_CHECK
            shroudUploadBytes += pixels.size();
#endif
        }
        if (pendingFill) Clear();
        if (count) {
            const unsigned size[4]{count, 0, 0, 0};
            context->UpdateSubresource(constants.Get(), 0, nullptr, size, 0, 0);
            auto* cb = constants.Get();
            auto* output = active.uav.Get();
            ID3D11ShaderResourceView* inputs[]{gpuJobs.view.Get(), gpuLinks.view.Get(), gpuCommands.view.Get(),
                pixels.empty() ? nullptr : gpuPixels.view.Get()};
            context->CSSetShader(shader.Get(), nullptr, 0);
            context->CSSetConstantBuffers(0, 1, &cb);
            context->CSSetShaderResources(0, 4, inputs);
            context->CSSetUnorderedAccessViews(0, 1, &output, nullptr);
            YR_VXL_ADD(shroud_dispatch,1);
            context->Dispatch((std::min)(count, JobsPerRow), (count + JobsPerRow - 1) / JobsPerRow, 1);
            cb = nullptr;
            output = nullptr;
            ID3D11ShaderResourceView* empty[4]{};
            context->CSSetShader(nullptr, nullptr, 0);
            context->CSSetConstantBuffers(0, 1, &cb);
            context->CSSetShaderResources(0, 4, empty);
            context->CSSetUnorderedAccessViews(0, 1, &output, nullptr);
        }
        pendingFill = false;
        Reset_Batch();
        return S_OK;
    }
};

Dx11ShroudMask::Dx11ShroudMask() = default;
Dx11ShroudMask::~Dx11ShroudMask() = default;

HRESULT Dx11ShroudMask::Initialize(ID3D11Device& device, ID3D11DeviceContext& context, int width,
    int height, unsigned short value, unsigned ringOffset)
{
    state.reset();
    if (width <= 0 || height <= 0 || width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || ringOffset >= static_cast<unsigned>(width * height) ||
        context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE) return E_INVALIDARG;
    ComPtr<ID3D11Device> owner;
    context.GetDevice(owner.GetAddressOf());
    if (owner.Get() != &device || device.GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return E_INVALIDARG;
    try {
        auto candidate = std::make_unique<State>(device, context, width, height, ringOffset);
        const auto hr = candidate->Initialize(value);
        if (SUCCEEDED(hr)) state = std::move(candidate);
        return hr;
    } catch (const std::bad_alloc&) {
        return E_OUTOFMEMORY;
    }
}

void Dx11ShroudMask::Fill(unsigned short value) noexcept
{
    if (!state || FAILED(state->status)) return;
    state->Reset_Batch();
    state->pendingFill = true;
    state->clearSpare = true;
    state->fillValue = value;
}

HRESULT Dx11ShroudMask::Move(const Rect& source, Point2D dest) noexcept
{
    if (!View() || state->offset || !state->Contains(source) ||
        !state->Contains({dest, source.Width, source.Height})) return E_INVALIDARG;
    auto& mask = *state;
    // Alternate two planes so an overlapping scroll takes one GPU copy.
    // Only a new mapping or reset can invalidate the area outside the viewport.
    if (!mask.spare.texture) {
        const auto hr = mask.CreatePlane(mask.spare);
        if (FAILED(hr)) return hr;
    }
    std::swap(mask.active, mask.spare);
    if (mask.clearSpare) {
        mask.Clear();
        mask.clearSpare = false;
    }
    const D3D11_BOX box{static_cast<UINT>(source.X), static_cast<UINT>(source.Y), 0,
        static_cast<UINT>(source.X + source.Width), static_cast<UINT>(source.Y + source.Height), 1};
    mask.context->CopySubresourceRegion(mask.active.texture.Get(), 0, dest.X, dest.Y, 0, mask.spare.texture.Get(), 0, &box);
    return S_OK;
}

void Dx11ShroudMask::Pan(int x, int y, unsigned short value) noexcept
{
    if (!state || FAILED(state->status) || (!x && !y)) return;
    auto& mask = *state;
    const auto width = static_cast<int>(mask.width), height = static_cast<int>(mask.height);
    if (x < -width || x > width || y < -height || y > height) {
        Fill(value);
        return;
    }

    const int size = width * height;
    if (x == width || x == -width || y == height || y == -height) {
        mask.offset = (static_cast<int>(mask.offset) + x + y * width + 2 * size) % size;
        Fill(value);
        return;
    }
    try {
        if (x) {
            const int column = mask.offset % mask.width;
            mask.offset = (static_cast<int>(mask.offset) + x + size) % size;
            const int start = x > 0 ? column : (column + x + width) % width;
            const int count = x > 0 ? x : -x;
            const int first = (std::min)(count, width - start);
            mask.Append(start, 0, first, mask.height, Operation::Fill, 0, 0, value);
            mask.Append(0, 0, count - first, mask.height, Operation::Fill, 0, 0, value);
        }
        if (y) {
            const int oldOffset = mask.offset;
            mask.offset = (oldOffset + y * width + size) % size;
            const int start = y > 0 ? oldOffset : mask.offset;
            const int count = (y > 0 ? y : -y) * width;
            const int first = (std::min)(count, size - start);
            mask.Clear_Span(start, first, value);
            mask.Clear_Span(0, count - first, value);
        }
    } catch (const std::bad_alloc&) {
        mask.status = E_OUTOFMEMORY;
    }
}

void Dx11ShroudMask::Clear_Rect(const Rect& area) noexcept
{
    if (!state || FAILED(state->status) || !area.Is_Valid()) return;
    if (!state->Contains(area)) {
        state->status = E_INVALIDARG;
        return;
    }
    try {
        state->Append_Logical(area, Operation::Fill);
    } catch (const std::bad_alloc&) {
        state->status = E_OUTOFMEMORY;
    }
}

void Dx11ShroudMask::Stamp(const Raster::ShroudStamp& stamp) noexcept
{
    if (!state || FAILED(state->status)) return;
    auto& mask = *state;
    const bool diamond = stamp.op == Raster::ShroudOp::TileLight;
    const bool light = diamond || stamp.op == Raster::ShroudOp::Light;
    if (!mask.Contains(stamp.area) || stamp.frame < 0 ||
        static_cast<unsigned>(stamp.frame) >= (light ? MaxCommands : FramesPerAsset) ||
        (diamond && (stamp.tile.X < 0 || stamp.tile.Y < 0 || stamp.tile.X > 60 - stamp.area.Width ||
            stamp.tile.Y > 30 - stamp.area.Height)) ||
        stamp.stride <= 0 || stamp.source.X < 0 || stamp.source.Y < 0 ||
        stamp.source.X > stamp.stride - stamp.area.Width ||
        (static_cast<std::size_t>(stamp.source.Y) + stamp.area.Height) * stamp.stride > stamp.pixels.size()) {
        mask.status = E_INVALIDARG;
        return;
    }

    // Copy each used asset/frame slot once per batch. Later batches see any SHP
    // reload, and no borrowed asset pointer survives the call.
    const bool copy = stamp.op == Raster::ShroudOp::Copy;
    try {
        if (light && stamp.frame >= mask.lights.size()) mask.lights.resize(stamp.frame + 1);
        auto& source = light ? mask.lights[stamp.frame] : mask.sources[copy ? 2 * FramesPerAsset :
            stamp.frame + (stamp.asset == Raster::ShroudAsset::Fog ? FramesPerAsset : 0)];
        if (source.start == End) {
            if (stamp.pixels.size() > MaxSourceBytes - mask.pixels.size()) {
                mask.status = E_OUTOFMEMORY;
                return;
            }
            source = {static_cast<unsigned>(mask.pixels.size()), static_cast<unsigned>(stamp.pixels.size()), stamp.stride};
            mask.pixels.insert(mask.pixels.end(), stamp.pixels.begin(), stamp.pixels.end());
        } else if (stamp.pixels.size() != source.size || stamp.stride != source.stride) {
            mask.status = E_INVALIDARG;
            return;
        }
        const auto op = diamond ? Operation::TileLight : light ? Operation::Light : copy ? Operation::Copy :
            stamp.op == Raster::ShroudOp::Replace ? Operation::Replace : Operation::Darken;
        mask.Append_Logical(stamp.area, op, source.start + stamp.source.X + stamp.source.Y * stamp.stride,
            stamp.stride, diamond ? stamp.tile.Y * 60 + stamp.tile.X : 0);
    } catch (const std::bad_alloc&) {
        mask.status = E_OUTOFMEMORY;
    }
}

HRESULT Dx11ShroudMask::Apply()
{
    return state ? state->Apply() : E_UNEXPECTED;
}

ID3D11ShaderResourceView* Dx11ShroudMask::View() const noexcept
{
    return state && SUCCEEDED(state->status) && state->jobs.empty() && !state->pendingFill ? state->active.srv.Get() : nullptr;
}

unsigned Dx11ShroudMask::Ring_Offset() const noexcept
{
    return state ? state->offset : 0;
}

} // namespace YR::Display
