// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "raster_program.h"
#ifndef YR_PRECOMPILED_RASTER
#include "dx11_movie_color.h"
#include <algorithm>
#include <array>
#endif

namespace YR::Display::Programs {
#ifndef YR_PRECOMPILED_RASTER
inline constexpr char FrameSource[] =
#include "dx11_frame_program.inc"
;
inline constexpr char TooltipSource[] =
#include "dx11_tooltip_program.inc"
;
inline constexpr char CursorSource[] =
#include "dx11_cursor_program.inc"
;
inline constexpr char PageSource[] =
#include "dx11_page_program.inc"
;
inline constexpr char PanelSource[] =
#include "dx11_panel_program.inc"
;
inline constexpr char MenuSource[] =
#include "dx11_menu_program.inc"
;
inline constexpr char PaintSource[] =
#include "dx11_paint_program.inc"
;
inline constexpr char MoviePart[] =
#include "dx11_movie_program.inc"
;
inline constexpr auto MovieText = [] {
    std::array<char, sizeof(MovieColorShader) + sizeof(MoviePart) - 1> text{};
    std::copy_n(MovieColorShader, sizeof(MovieColorShader) - 1, text.begin());
    std::copy_n(MoviePart, sizeof(MoviePart), text.begin() + sizeof(MovieColorShader) - 1);
    return text;
}();
inline constexpr std::string_view MovieSource{MovieText.data(), MovieText.size()-1};
inline constexpr char RadarSource[] =
#include "dx11_radar_program.inc"
;
inline constexpr char VisibleWorldSource[] =
#include "dx11_visible_world.inc"
;
inline constexpr char ShroudSource[] =
#include "dx11_shroud_program.inc"
;
#endif

struct Program {
    const char* key;
#ifndef YR_PRECOMPILED_RASTER
    std::string_view source;
    const char* entry;
    const char* profile;
    const char* define;
    UINT flags;

    HRESULT Compile(ID3DBlob** output) const
    {
        const D3D_SHADER_MACRO macros[]{{define, "1"}, {nullptr, nullptr}};
        Microsoft::WRL::ComPtr<ID3DBlob> error;
        const HRESULT hr = D3DCompile(source.data(), source.size(), key, define ? macros : nullptr,
            nullptr, entry, profile, flags, 0, output, &error);
        if (FAILED(hr) && error) std::fputs(static_cast<const char*>(error->GetBufferPointer()), stderr);
        return hr;
    }
#endif
};

#ifdef YR_PRECOMPILED_RASTER
#define YR_PROGRAM(name, ...) inline constexpr Program name{#name};
#else
#define YR_PROGRAM(name, ...) inline constexpr Program name{#name, __VA_ARGS__};
#endif
#include "display_programs.inc"
#undef YR_PROGRAM

// In production this is a borrowed view of the EXE. Standalone checks
// retain their compilation blob for exactly as long as the view lives.
class Code {
#ifndef YR_PRECOMPILED_RASTER
    Microsoft::WRL::ComPtr<ID3DBlob> blob;
#endif
    std::span<const unsigned char> bytes;
public:
    HRESULT Load(const Program& program)
    {
#ifdef YR_PRECOMPILED_RASTER
        bytes = RasterBytecode(program.key);
        return bytes.empty() ? E_FAIL : S_OK;
#else
        bytes = {};
        const auto hr = program.Compile(blob.ReleaseAndGetAddressOf());
        if (FAILED(hr)) return hr;
        bytes = {static_cast<const unsigned char*>(blob->GetBufferPointer()), blob->GetBufferSize()};
        return S_OK;
#endif
    }
    explicit operator bool() const noexcept { return !bytes.empty(); }
    const void* data() const noexcept { return bytes.data(); }
    size_t size() const noexcept { return bytes.size(); }
};
} // namespace YR::Display::Programs
