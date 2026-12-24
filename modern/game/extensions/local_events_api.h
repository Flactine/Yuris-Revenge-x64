// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno_ref_api.h"
#define YR_LOCAL_EVENTS_SERVICE "yr.events.local"

// Offline, synchronous, read-only notifications on the game thread.
// No gameplay commands, RNG, re-entry, or retention of borrowed pointers.
// Subscribe once per DLL during connect. The host unsubscribes before
// disconnect, including failed connects. No replay of past object events.
#pragma pack(push, 8)
enum { YR_NOTICE_SESSION=1, YR_NOTICE_OBJECT=2, YR_NOTICE_MAP=4 };
enum {
    YR_NOTICE_READY=1, YR_NOTICE_CLEARING, YR_NOTICE_RESTORED,
    YR_NOTICE_REJECTED, YR_NOTICE_RESTORE_FAILED, YR_NOTICE_UNAVAILABLE,
    YR_NOTICE_CREATED=10, YR_NOTICE_REMOVED, YR_NOTICE_ENTERED, YR_NOTICE_LEFT,
    YR_NOTICE_OWNER_CHANGED, YR_NOTICE_MAP_EVENT=20
};
enum {
    YR_REASON_NONE=0, YR_REASON_PLACED, YR_REASON_BOARDED, YR_REASON_UNLOADED,
    YR_REASON_WITHDRAWN, YR_REASON_REMOVED, YR_REASON_ABANDONED, YR_REASON_SOLD,
    YR_REASON_CAPTURED, YR_REASON_CONTROL, YR_REASON_RELEASE, YR_REASON_PERMANENT,
    YR_REASON_DEPENDENT
};
typedef struct YR_LocalNoticeV1 {
    uint32_t struct_size, channel, event, reason;
    uint64_t generation;
    int32_t frame;
    int32_t type_index, owner_id, previous_owner_id;
    YR_TechnoRefV1 subject; // removed = retired identity for cache invalidation only
    int32_t x, y, z; // native position, not center
    int32_t map_event, actor_id, super_index;
} YR_LocalNoticeV1;
typedef void (__cdecl *YR_LocalCallbackV1)(void*,const YR_LocalNoticeV1*);
typedef struct YR_LocalEventsV1 {
    uint32_t struct_size;
    void* context;
    // Return 1 on success. Session notices accompany every subscription.
    // UNAVAILABLE.reason identifies unavailable channels for this session.
    int32_t (__cdecl *subscribe)(void*,uint32_t channels,YR_LocalCallbackV1,void* user);
} YR_LocalEventsV1;
#pragma pack(pop)
