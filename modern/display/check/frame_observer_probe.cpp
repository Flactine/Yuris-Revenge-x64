// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/extension.h"
#include "frame_observer_probe.h"

namespace {
FrameObserverProbe::Read readFrame{};
void* context{};

void __cdecl Bind(FrameObserverProbe::Read reader, void* user)
{
    readFrame = reader;
    context = user;
}

int32_t __cdecl Start(const YR_ExtensionHostV1* host, void** state)
{
    if (!host || !state || host->abi_version != YR_EXTENSION_ABI_V1) return 1;
    *state = &readFrame;
    return 0;
}

void __cdecl Stop(void*) { Bind(nullptr, nullptr); }

void __cdecl AfterLogic(void* state, uint32_t frame)
{
    if (state == &readFrame && readFrame) readFrame(context, frame);
}

int32_t __cdecl Publish(void*, const YR_ServicesV1* services)
{
    static const FrameObserverProbe probe{Bind};
    return services->publish(services->context, FrameObserverProbe::Name, 1, &probe, sizeof(probe));
}
} // namespace

extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t version)
{
    static const YR_ExtensionApiV1 api{sizeof(api), YR_EXTENSION_ABI_V1, Start, Stop, AfterLogic};
    return version == YR_EXTENSION_ABI_V1 ? &api : nullptr;
}

extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t version)
{
    static const YR_ServiceHooksV1 hooks{sizeof(hooks), YR_SERVICES_ABI_V1, Publish, nullptr, nullptr};
    return version == YR_SERVICES_ABI_V1 ? &hooks : nullptr;
}
