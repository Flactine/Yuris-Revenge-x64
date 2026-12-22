// SPDX-License-Identifier: GPL-3.0-or-later
// Included beside the rasterizer's InputBuffer and UploadBuffer helpers.

struct RadarResources {
    ComPtr<ID3D11ComputeShader> shader;
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11UnorderedAccessView> output;
    ComPtr<ID3D11ShaderResourceView> ground;
    InputBuffer footprints, points;
    std::uint64_t terrainRevision{}, dotRevision{};

    struct Patch {
        unsigned left, top, width, height, pitch, stride;
        float dx, dy, invArea;
        unsigned padding[3]{};
    };

    bool Initialize(ID3D11Device& device)
    {
        Programs::Code code;
        if (FAILED(code.Load(Programs::RadarCS)) ||
            FAILED(device.CreateComputeShader(code.data(), code.size(), nullptr,
                shader.ReleaseAndGetAddressOf()))) return false;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(Patch);
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(device.CreateBuffer(&desc, nullptr, constants.ReleaseAndGetAddressOf()))) return false;
        desc.ByteWidth = 140 * 108 * sizeof(unsigned);
        desc.StructureByteStride = sizeof(unsigned);
        desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        ComPtr<ID3D11Buffer> buffer;
        return SUCCEEDED(device.CreateBuffer(&desc, nullptr, &buffer)) &&
            SUCCEEDED(device.CreateUnorderedAccessView(buffer.Get(), nullptr, output.ReleaseAndGetAddressOf())) &&
            SUCCEEDED(device.CreateShaderResourceView(buffer.Get(), nullptr, ground.ReleaseAndGetAddressOf()));
    }

    static Patch Upload(ID3D11DeviceContext& context, InputBuffer& buffer,
        const RadarLayer& layer, std::uint64_t prior)
    {
        // One contiguous update bounds driver calls even for tall patches.
        // A new device, missed publication or changed map always takes the full input.
        const bool full = !prior || layer.previous != prior;
        const unsigned left = full ? 0 : layer.left, top = full ? 0 : layer.top;
        const unsigned right = full ? layer.width : layer.right, bottom = full ? layer.height : layer.bottom;
        const auto first = (top * layer.width + left) * layer.stride;
        const auto last = ((bottom - 1) * layer.width + right) * layer.stride;
        UploadBuffer(context, *buffer.buffer.Get(), first * 4u, layer.words.data() + first, (last - first) * 4u);
        return {left, top, right - left, bottom - top, layer.width, layer.stride,
            layer.stepX, layer.stepY, layer.inverseArea};
    }

    bool Prepare(ID3D11Device& device, ID3D11DeviceContext& context, const RadarMap& map)
    {
        if (!ground && !Initialize(device)) return false;
        const auto& data = *map.terrain;
        const auto& dots = *map.dots;
        if (data.revision != terrainRevision) {
            if (!footprints.Ensure(device, static_cast<unsigned>(data.words.size()), 4, true)) return false;
            const auto patch = Upload(context, footprints, data, terrainRevision);
            context.UpdateSubresource(constants.Get(), 0, nullptr, &patch, 0, 0);
            context.CSSetShader(shader.Get(), nullptr, 0);
            context.CSSetConstantBuffers(0, 1, constants.GetAddressOf());
            context.CSSetShaderResources(0, 1, footprints.srv.GetAddressOf());
            context.CSSetUnorderedAccessViews(0, 1, output.GetAddressOf(), nullptr);
            context.Dispatch((patch.width + 7) / 8, (patch.height + 7) / 8, 1);
            ID3D11UnorderedAccessView* emptyOutput = nullptr;
            ID3D11ShaderResourceView* emptyInput = nullptr;
            ID3D11Buffer* emptyBuffer = nullptr;
            context.CSSetUnorderedAccessViews(0, 1, &emptyOutput, nullptr);
            context.CSSetShaderResources(0, 1, &emptyInput);
            context.CSSetConstantBuffers(0, 1, &emptyBuffer);
            context.CSSetShader(nullptr, nullptr, 0);
            terrainRevision = data.revision;
        }
        if (dots.revision != dotRevision) {
            if (!points.Ensure(device, static_cast<unsigned>(dots.words.size()), 4)) return false;
            Upload(context, points, dots, dotRevision);
            dotRevision = dots.revision;
        }
        return true;
    }
};
