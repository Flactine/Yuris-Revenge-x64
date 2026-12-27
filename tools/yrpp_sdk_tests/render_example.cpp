// SPDX-License-Identifier: GPL-3.0-or-later
#include <yrpp_services.hpp>
#include <render_api.h>
#include <bit>
using BYTE = unsigned char;
#include "render_example.inc"

namespace {
#ifndef YR_RENDER_EXAMPLE_KEY
#define YR_RENDER_EXAMPLE_KEY 0x52454e4445523031ull
#endif
int32_t __cdecl Prepare(void*, const YR_RenderFrameV1* frame, YR_RenderParametersV1* out)
{
    if (!frame || frame->struct_size < sizeof(*frame) || !out) return 0;
    out->words[0] = std::bit_cast<uint32_t>(frame->tick % 60 < 30 ? 0.75f : 0.5f);
    return 1;
}

int32_t __cdecl Connect(void*, const YR_ServicesV1* registry)
{
    const auto* device = YRpp::FindV1<YR_RenderDeviceV1>(registry, YR_RENDER_DEVICE_SERVICE);
    const auto* pass = YRpp::FindV1<YR_RenderPassV1>(registry, YR_RENDER_PASS_SERVICE);
    if (!device || !device->read || !pass || !pass->install || !pass->remove || !pass->status) return 0;
    // The window may not exist yet. Device validation is deferred to the
    // first real world frame. Missing capabilities disable this effect only.
    YR_RenderPassDescV1 desc{sizeof(desc), sizeof(WorldExample), WorldExample,
        YR_RENDER_EXAMPLE_KEY, Prepare, nullptr, YR_RENDER_TILE_GEOMETRY | YR_RENDER_BUILDING_HEIGHT | YR_RENDER_LOCAL_LIGHT |
            YR_RENDER_SURFACES | YR_RENDER_SHADOWED_LIGHT, 0};
    auto handle = pass->install(&desc);
    if (!handle) {
        // The sample shader can also run without the new layer planes.
        desc.inputs &= ~(YR_RENDER_SURFACES | YR_RENDER_SHADOWED_LIGHT);
        handle = pass->install(&desc);
    }
    if (!handle) return 0;
#ifdef YR_RENDER_TEST_FAIL_CONNECT
    return 1; // Regression fixture: roll back after a successful install.
#else
    return 0;
#endif
}

void __cdecl Disconnect(void*) {} // Host revokes the pass before disconnect.
int32_t __cdecl Start(const YR_ExtensionHostV1*, void** state) { *state = nullptr; return 0; }
void __cdecl Stop(void*) {}
}

extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t abi)
{
    static constexpr YR_ExtensionApiV1 api{sizeof(api), 1, Start, Stop, nullptr};
    return abi == 1 ? &api : nullptr;
}

extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t abi)
{
    static constexpr YR_ServiceHooksV1 hooks{sizeof(hooks), 1, nullptr, Connect, Disconnect};
    return abi == 1 ? &hooks : nullptr;
}
