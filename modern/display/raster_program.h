// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>
#include <span>
#include <string_view>
#if defined(YR_CHECK_CACHE_DXBC) && !defined(YR_PRECOMPILED_RASTER)
#include <map>
#include <string>
#endif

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
#ifdef YR_CHECK_CACHE_DXBC
    // The standalone fixtures use fixed sources and flags per <Voxel, entry>.
    // Never retain a device, the shader object, or external extension programs.
    static thread_local std::map<std::string, Microsoft::WRL::ComPtr<ID3DBlob>, std::less<>> compiled;
    static thread_local size_t bytes = 0;
    if (const auto found = compiled.find(entry); found != compiled.end()) code = found->second;
#endif
    if (!code) {
        if (!(Voxel ? CompileVoxelProgram(entry, &code) : CompileSpriteProgram(entry, &code))) return false;
#ifdef YR_CHECK_CACHE_DXBC
        if (compiled.size() < 64 && code->GetBufferSize() <= 2 * 1024 * 1024 - bytes) {
            try {
                compiled.emplace(entry, code);
                bytes += code->GetBufferSize();
            } catch (const std::bad_alloc&) {
                // The just-compiled bytecode is still usable.
            }
        }
#endif
    }
    return SUCCEEDED(device.CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, shader));
#endif
}

} // namespace YR::Display
