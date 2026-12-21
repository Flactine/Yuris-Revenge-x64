// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>
#include <span>
#include <string_view>

namespace YR::Display {

#ifdef YR_PRECOMPILED_RASTER
std::span<const unsigned char> RasterBytecode(std::string_view entry);
#else
// The build tool and standalone checks compile exactly the same sources.
inline bool CompileRasterProgram(std::string_view source, const char* entry, ID3DBlob** code)
{
    Microsoft::WRL::ComPtr<ID3DBlob> errors;
    const auto flags = D3DCOMPILE_ENABLE_STRICTNESS |
        (std::string_view(entry) == "Chrono" ? D3DCOMPILE_IEEE_STRICTNESS : 0);
    const auto hr = D3DCompile(source.data(), source.size(), entry, nullptr, nullptr,
        entry, "cs_5_0", flags, 0, code, &errors);
    if (FAILED(hr) && errors) std::fputs(static_cast<const char*>(errors->GetBufferPointer()), stderr);
    return SUCCEEDED(hr);
}

bool CompileSpriteProgram(const char* entry, ID3DBlob** code);
bool CompileVoxelProgram(const char* entry, ID3DBlob** code);
#endif

template<bool Voxel>
inline bool CreateRasterProgram(ID3D11Device& device, const char* entry, ID3D11ComputeShader** shader)
{
#ifdef YR_PRECOMPILED_RASTER
    const auto code = RasterBytecode(entry);
    return !code.empty() && SUCCEEDED(device.CreateComputeShader(code.data(), code.size(), nullptr, shader));
#else
    Microsoft::WRL::ComPtr<ID3DBlob> code;
    return (Voxel ? CompileVoxelProgram(entry, &code) : CompileSpriteProgram(entry, &code))
        && SUCCEEDED(device.CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, shader));
#endif
}

} // namespace YR::Display
