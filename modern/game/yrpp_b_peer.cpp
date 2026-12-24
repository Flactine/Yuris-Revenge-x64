// SPDX-License-Identifier: GPL-3.0-or-later
// Build with only public headers. No engine imports.
#include <cstddef>
#include "extension.h"
#include "yrpp_b_api.h"
namespace {
constexpr uint64_t Key=YR_PEER_KEY;
const YR_BEventsV1* api;
uint64_t handles[6];
static_assert(sizeof(YR_BEventV1)==192 && offsetof(YR_BEventV1,data)==112);
static_assert(offsetof(YR_BMarkerV1,flags)==8 && offsetof(YR_BMarkerV1,offset)==20);
int32_t __cdecl Listen(void*,const YR_BEventV1* e,YR_BReplyV1* r) {
    if (!e || e->struct_size<sizeof(*e) || !r || r->struct_size<sizeof(*r)) return YR_B_PASS;
    if (api->unsubscribe(handles[0])) return YR_B_PASS;
    if (e->stage==YR_B_MARKER) {
        const auto& m=e->data.marker;
        if (m.flags!=YR_B_MARKER_SELECTED || m.offset!=-7 || m.strength!=8 || m.maximum!=10) return YR_B_PASS;
        r->value=e->current|int32_t(Key);
        return YR_B_SET;
    }
    if (e->stage==YR_B_SW_BLOCK) {
        r->value=e->instance==int32_t(Key);
        return YR_B_STOP;
    }
    if (e->stage==YR_B_PULSE_SLOT) {
        r->value=Key==1 ? YR_B_PULSE_DENY : 126;
        return YR_B_SET;
    }
    if (e->stage==YR_B_FLIGHT) {
        r->value=YR_B_VELOCITY;
        r->vx=Key==1 ? 1e30 : e->data.flight.vx+1;
        return YR_B_SET;
    }
    if (e->stage==YR_B_THREAT && e->original!=3) return YR_B_PASS;
    r->value=e->current*10+int32_t(Key);
    return YR_B_SET;
}
int32_t __cdecl Start(const YR_ExtensionHostV1*,void** state) { *state=&api; return 0; }
void __cdecl Stop(void*) {}
int32_t __cdecl Connect(void*,const YR_ServicesV1* s) {
    if (!s || s->struct_size<sizeof(*s) || s->abi_version!=1 || !s->find) return 1;
    api=static_cast<const YR_BEventsV1*>(s->find(s->context,YR_B_EVENTS_SERVICE,1,sizeof(*api)));
    if (!api || api->struct_size<sizeof(*api) || !api->subscribe || !api->unsubscribe) {
        api=nullptr;
        return 0;
    }
    handles[0]=api->subscribe(YR_B_THREAT,0,Key,Listen,nullptr);
    handles[1]=api->subscribe(YR_B_SIGHT,-int(Key),Key,Listen,nullptr);
    handles[2]=api->subscribe(YR_B_FLIGHT,0,Key,Listen,nullptr);
    handles[3]=api->subscribe(YR_B_SW_BLOCK,0,Key,Listen,nullptr);
    handles[4]=api->subscribe(YR_B_PULSE_SLOT,0,Key,Listen,nullptr);
    handles[5]=api->subscribe(YR_B_MARKER,0,Key,Listen,nullptr);
    if (!handles[3] || !handles[4] || !handles[5]) return 1;
    return !handles[0] || !handles[1] || !handles[2] || api->subscribe(YR_B_SIGHT,1,Key,Listen,nullptr)!=0;
}
void __cdecl Disconnect(void*) {
    if (api) for (auto& handle:handles) api->unsubscribe(handle);
    api=nullptr;
}
}
extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t v) {
    static const YR_ExtensionApiV1 table{sizeof(table),1,Start,Stop};
    return v==1 ? &table : nullptr;
}
extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t v) {
    static const YR_ServiceHooksV1 hooks{sizeof(hooks),1,nullptr,Connect,Disconnect};
    return v==1 ? &hooks : nullptr;
}
