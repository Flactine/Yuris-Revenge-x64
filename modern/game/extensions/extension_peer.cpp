// SPDX-License-Identifier: GPL-3.0-or-later
// Two independent, cooperating DLLs and a third with a failing connect.
#include "extension.h"

namespace {
#if defined(YR_PEER_primary)
constexpr auto Name = "sample.primary";
constexpr auto Other = "sample.secondary";
constexpr int Identity = 1;
#define PEER "A"
#else
constexpr auto Name = "sample.secondary";
constexpr auto Other = "sample.primary";
constexpr int Identity = 2;
#define PEER "B"
#endif

struct Counter {
    int32_t (__cdecl *identity)();
};
const YR_ExtensionHostV1* Host;
const Counter* Peer;

void Log(const char* text) { Host->log(Host->log_context, text); }

int32_t __cdecl Start(const YR_ExtensionHostV1* host, void** state)
{
    if (Host || !host || !host->log) return 1;
    Host = host;
    *state = &Peer;
    Log(PEER "+");
    return 0;
}

int32_t __cdecl Who() { return Identity; }

int32_t __cdecl Publish(void*, const YR_ServicesV1* s)
{
    static const Counter table{Who};
    if (s->abi_version != 1 || s->struct_size < sizeof(*s)) return 1;
    if (s->find(s->context, Other, 1, sizeof(table))) return 1;
    Log(PEER " publish");
    return s->publish(s->context, Name, 1, &table, sizeof(table));
}

int32_t __cdecl Connect(void*, const YR_ServicesV1* s)
{
    if (s->find(s->context, Name, 2, sizeof(Counter))) return 1;
    if (s->find(s->context, Name, 1, sizeof(Counter) + 1)) return 1;
    Peer = static_cast<const Counter*>(s->find(s->context, Other, 1, sizeof(Counter)));
    Log(Peer ? PEER " bound" : PEER " alone");
#if defined(YR_PEER_fail)
    return 1;
#else
    return 0;
#endif
}

void __cdecl Frame(void* state, uint32_t)
{
    if (state != &Peer) Log("bad state");
    Log(!Peer ? PEER " solo" : Peer->identity() == 3 - Identity ? PEER " called" : "bad identity");
}

void __cdecl Disconnect(void*)
{
    Peer = nullptr;
    Log(PEER " disconnect");
}

void __cdecl Stop(void*)
{
    Log(Peer ? "leaked binding" : PEER "-");
    Host = nullptr;
}
} // namespace

extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t version)
{
#if defined(YR_PEER_primary)
    static const YR_ExtensionApiV2 api{{sizeof(api), 2, Start, Stop, Frame}};
    return version == 2 ? &api.base : nullptr;
#else
    static const YR_ExtensionApiV1 api{sizeof(api), 1, Start, Stop, Frame};
    return version == 1 ? &api : nullptr;
#endif
}

extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t version)
{
    static const YR_ServiceHooksV1 hooks{sizeof(hooks), YR_SERVICES_ABI_V1, Publish, Connect, Disconnect};
    return version == YR_SERVICES_ABI_V1 ? &hooks : nullptr;
}
