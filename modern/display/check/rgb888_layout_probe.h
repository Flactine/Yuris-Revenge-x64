// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../pixel_color.h"
#include <array>
#include <span>

struct ID3D11Device;
struct ID3D11DeviceContext;

inline constexpr std::array<YR::Display::RGB8, 5> ProbeColors{
    {{0, 0, 0}, {16, 40, 8}, {17, 41, 9}, {230, 20, 70}, {49, 66, 95}}};

// Destructive to D3D state. Only use on the fixture's own offscreen context.
bool CheckRgb888Layouts(ID3D11Device* device, ID3D11DeviceContext* ctx, std::span<const YR::Display::BGRA8> ground,
                        std::span<const YR::Display::BGRA8> sprite, bool pairOnly = false);
