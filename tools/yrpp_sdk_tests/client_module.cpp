// SPDX-License-Identifier: GPL-3.0-or-later
// Two independent test modules, each compiled with the public SDK alone.
#include <yrpp_catalog.hpp>

namespace S=YRpp::Services;
#ifdef TEST_HUD
using Own=YR_ClientHudV1;
using Other=YR_ClientFactoryV1;
static Own Make() {
    Own t{};
    t.base.struct_size=sizeof(t);
    t.client=[](const YR_SidebarConfigV2*,YR_ClientPlanV1* out,uint32_t bytes) {
        if (!out || bytes<sizeof(*out)) return 0;
        out->present=YR_CLIENT_TIPS;
        out->radius=11;
        return 1;
    };
    return t;
}
#else
using Own=YR_ClientFactoryV1;
using Other=YR_ClientHudV1;
static Own Make() {
    Own t{};
    t.base.base.base.struct_size=sizeof(t);
    t.factory=[](const YR_SidebarConfigV2*,const char*,int32_t* value) {
        if (!value) return 0;
        *value=1;
        return 1;
    };
    return t;
}
#endif

static const Other* peer;
static bool started;
static int32_t __cdecl Start(const YR_ExtensionHostV1* host,void** out) {
    if (started || !host || host->struct_size<sizeof(*host) || host->abi_version!=1 || !out) return 1;
    started=true;
    *out=&started;
    return 0;
}
static void __cdecl Stop(void*) { peer=nullptr; started=false; }
extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t abi) {
    static const YR_ExtensionApiV1 api{sizeof(api),1,Start,Stop,nullptr};
    return abi==1 ? &api : nullptr;
}
static int32_t __cdecl Publish(void*,const YR_ServicesV1* registry) {
    static const auto own=Make();
    return started && S::Publish(registry,own) ? 0 : 1;
}
static int32_t __cdecl Connect(void*,const YR_ServicesV1* registry) {
    peer=nullptr;
    if (!started || !YRpp::CanQuery(registry)) return 1;
    peer=S::Find<Other>(registry);
    return 0;
}
static void __cdecl Disconnect(void*) { peer=nullptr; }
extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t version) {
    static const YR_ServiceHooksV1 hooks{sizeof(hooks),1,Publish,Connect,Disconnect};
    return version==1 ? &hooks : nullptr;
}
extern "C" __declspec(dllexport) int __cdecl CheckPeer() {
    if (!peer) return 0;
    YR_SidebarConfigV2 cfg{};
#ifdef TEST_HUD
    int32_t value=0;
    return peer->factory && peer->factory(&cfg,nullptr,&value)==1 ? value : 0;
#else
    YR_ClientPlanV1 out{};
    return peer->client && peer->client(&cfg,&out,sizeof(out))==1 && out.radius==11;
#endif
}
