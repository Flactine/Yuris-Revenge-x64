// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../screenshot_readback.h"
#include <array>
#include <cstdio>
#include <cstring>

namespace YR::Display {
// Run on the fixture's WARP/hardware immediate context; no window or game.
inline bool CheckScreenshotReadback(ID3D11Device& device, ID3D11DeviceContext& context)
{
#define SHOT_CHECK(x)                                                                                                \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "screenshot readback line %d: %s\n", __LINE__, #x);                                 \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)
    using Microsoft::WRL::ComPtr;
    const unsigned source[2][4] = {{0xff102808u, 0xff112909u, 0xff000000u, 0xdeadbeefu},
                                   {0xff123456u, 0xffabcdefu, 0xff010203u, 0xcafebabeu}};
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = 3;
    desc.Height = 2;
    desc.MipLevels = desc.ArraySize = 1;
    desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA initial{source, sizeof(source[0]), 0};
    ComPtr<ID3D11Texture2D> texture;
    SHOT_CHECK(SUCCEEDED(device.CreateTexture2D(&desc, &initial, texture.GetAddressOf())));
    unsigned calls = 0;
    std::array<unsigned, 6> owned{};
    const ScreenshotConsumer copy = [&](const ScreenshotFrame& frame) {
        ++calls;
        if (frame.width != 3 || frame.height != 2 || frame.pitch < 12) return false;
        const auto* pixels = static_cast<const unsigned char*>(frame.pixels);
        std::memcpy(owned.data(), pixels, 12);
        std::memcpy(owned.data() + 3, pixels + frame.pitch, 12);
        return true;
    };
    SHOT_CHECK(ReadScreenshotTexture(device, context, *texture.Get(), copy) && calls == 1);
    SHOT_CHECK(owned[0] == 0xff102808u && owned[1] == 0xff112909u && owned[0] != owned[1] &&
               owned[2] == 0xff000000u && owned[3] == 0xff123456u && owned[5] == 0xff010203u);
    SHOT_CHECK(!ReadScreenshotTexture(device, context, *texture.Get(), ScreenshotConsumer{}) && calls == 1);
    SHOT_CHECK(!ReadScreenshotTexture(device, context, *texture.Get(), [](const ScreenshotFrame&) { return false; }));
    // A rejected consumer must still unmap and release its borrowed staging data.
    SHOT_CHECK(ReadScreenshotTexture(device, context, *texture.Get(), copy) && calls == 2);
    desc.Format = DXGI_FORMAT_R16_UNORM;
    ComPtr<ID3D11Texture2D> incompatible;
    SHOT_CHECK(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, incompatible.GetAddressOf())));
    SHOT_CHECK(!ReadScreenshotTexture(device, context, *incompatible.Get(), copy) && calls == 2);
    ComPtr<ID3D11DeviceContext> deferred;
    if (SUCCEEDED(device.CreateDeferredContext(0, deferred.GetAddressOf())))
        SHOT_CHECK(!ReadScreenshotTexture(device, *deferred.Get(), *texture.Get(), copy) && calls == 2);
    texture.Reset(); // The consumer's owned image outlives every GPU/source object.
    SHOT_CHECK(owned[1] == 0xff112909u && owned[5] == 0xff010203u);
    std::puts("Screenshot BGRA8 production readback, ownership, rejection and retry passed");
#undef SHOT_CHECK
    return true;
}
} // namespace YR::Display
