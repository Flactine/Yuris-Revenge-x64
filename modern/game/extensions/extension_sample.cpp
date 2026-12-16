// SPDX-License-Identifier: GPL-3.0-or-later
#include "extension.h"

#include <stdio.h>

static int32_t __cdecl Start(const YR_ExtensionHostV1* host, void** state)
{
    if (!host || !state || host->struct_size < sizeof(*host) ||
        host->abi_version != YR_EXTENSION_ABI_V1 || !host->log) {
        return 1;
    }
#ifdef YR_EXTENSION_TEST_REJECT_START
    return 1;
#else
    *state = const_cast<YR_ExtensionHostV1*>(host);
    host->log(host->log_context, "sample extension started");
    return 0;
#endif
}

static void __cdecl Stop(void* state)
{
    const auto* host = static_cast<const YR_ExtensionHostV1*>(state);
    host->log(host->log_context, "sample extension stopped");
}

static void __cdecl After_Logic(void* state, uint32_t frame)
{
    const auto* host = static_cast<const YR_ExtensionHostV1*>(state);
    char message[64];
    snprintf(message, sizeof(message), "sample extension observed frame %lu", (unsigned long)frame);
    host->log(host->log_context, message);
}

extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t abi_version)
{
    static const YR_ExtensionApiV1 api = {
#ifdef YR_EXTENSION_TEST_SHORT_TABLE
        sizeof(uint32_t),
#else
        sizeof(YR_ExtensionApiV1),
#endif
        YR_EXTENSION_ABI_V1, Start, Stop, After_Logic
    };
#if defined(YR_EXTENSION_TEST_SHORT_V2)
    // Returning a valid V1 fallback must not rescue a malformed V2 response.
    static const YR_ExtensionApiV1 short_v2 = {
        sizeof(YR_ExtensionApiV1), YR_EXTENSION_ABI_V2, Start, Stop, After_Logic
    };
    if (abi_version == YR_EXTENSION_ABI_V2) return &short_v2;
#endif
    return abi_version == YR_EXTENSION_ABI_V1 ? &api : nullptr;
}
