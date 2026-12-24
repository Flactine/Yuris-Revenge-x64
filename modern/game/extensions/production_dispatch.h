// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#include "ini_keys.h"
#include "yrpp_b2_pipeline.h"
enum YR_LineStatus { YR_LINE_IDLE, YR_LINE_WAITING, YR_LINE_DISABLED,
    YR_LINE_PAUSED, YR_LINE_FUNDS, YR_LINE_WORKING, YR_LINE_READY };
#define YR_DISPATCH_SERVICE "yr.production.dispatch"
#pragma pack(push, 8)
// The host owns all entities. Only definition names and the current house
// index enter this API. It neither charges an order nor creates an object.
enum { YR_LINE_CATEGORY_INVALID=8 }; // Invalid override: no lane, no fallback.
typedef int32_t (__cdecl *YR_AcceptOrderV1)(void*,int32_t slot,const char* product);
enum { YR_LINE_SHOW=1, YR_LINE_BONUS=2, YR_LINE_RETURN=4, YR_LINE_REFUND=8,
       YR_LINE_IGNORE_PREREQ=16, YR_LINE_IGNORE_HOUSES=32, YR_LINE_IGNORE_NAVAL=64 };
typedef struct YR_LineV1 {
    int32_t manager; // registered priority, DEFAULT last. -1 for an unknown manager
    uint32_t flags;
    double speed;
} YR_LineV1;
typedef struct YR_DispatchV1 {
    uint32_t struct_size;
    void* state;
    int32_t (__cdecl *keep_empty)(const char*);
    void (__cdecl *configure)(void*,const YR_SidebarConfigV2*,YR_ListEntriesV1,int32_t building_queue);
    // producer: 0 = product only, 1 = building, 2 = mobile producer.
    void (__cdecl *add_type)(void*,const YR_SidebarConfigV2*,const char*,int32_t producer,YR_EntryExistsV1);
    // Explicit product lists only. -1 defers to native directory, 0 excluded, 1 listed.
    int32_t (__cdecl *line)(void*,const char* site,const char* product,YR_LineV1*);
    // Caller checks live qualifications. Jobs remain here until accepted.
    int32_t (__cdecl *submit)(void*,int32_t house,int32_t manager,const char* product,int32_t limit,
        int32_t building,int32_t slots,int32_t native_available,YR_AcceptOrderV1,void*);
    int32_t (__cdecl *cancel)(void*,int32_t house,int32_t manager,const char* product,int32_t all);
    // Accept is synchronous, may reject an unavailable slot. Shared factory
    // occupies the last slot only if registered and available. Do not reenter.
    int32_t (__cdecl *dispatch)(void*,int32_t house,int32_t manager,int32_t order,int32_t slots,
        int32_t native_available,YR_AcceptOrderV1,void*);
    // Optional V1 tail. Rebuild the producer index once during configuration.
    // Product IDs are uppercase. All strings borrowed until scenario teardown.
    void (__cdecl *products)(void*,const char* site,YR_EntryVisitV1 visit,void* data);
    int32_t (__cdecl *managers)(void*);
    const char* (__cdecl *manager_name)(void*,int32_t manager);
    int32_t (__cdecl *native)(void*,int32_t manager);
    // Only waiting orders. Null product requests the length of the whole queue.
    int32_t (__cdecl *count)(void*,int32_t house,int32_t manager,const char* product);
    const char* (__cdecl *item)(void*,int32_t house,int32_t manager,int32_t order);
    uint32_t (__cdecl *cursor)(void*,int32_t house,int32_t manager);
    // Restore one queue atomically. Empty queues may have nonzero cursors.
    int32_t (__cdecl *restore)(void*,int32_t house,int32_t manager,uint32_t cursor,
        const char* const* products,int32_t length);
    // Requeue an existing reservation without applying the new-order limit.
    int32_t (__cdecl *recover)(void*,int32_t house,int32_t manager,const char* product);
    // Categories apply to independent buildings. Zero uses the native lane.
    // Bit 0 = UnitType, bit 1 = InfantryType, bit 2 = AircraftType.
    uint32_t (__cdecl *categories)(void*,const char* site);
    int32_t (__cdecl *selected_only)(void*,const char* product);
    // 1 = explicit catalog (including empty), -1 = implicit, 0 = not independent.
    int32_t (__cdecl *catalog)(void*,const char* site,YR_LineV1* out);
    // Canonical lane (0..2) at a zero-based position in Categories, or -1.
    int32_t (__cdecl *lane_at)(void*,const char* site,int32_t position);
    // Resolve a mobile producer's borrowed building after all add_type calls.
    // Uppercase ID, or null if missing, invalid or shadowed by Production.Types.
    const char* (__cdecl *source)(void*,const char* site);
    // Borrowed UTF-16 text, index 0 is the group total. Consume before next call.
    const wchar_t* (__cdecl *group_row)(int32_t index,int32_t orders,const wchar_t* current,
        int32_t status,int32_t percent);
    // Airport mode: 0 disabled, 1 independent, 2 native (suppresses independent).
    int32_t (__cdecl *airport)(void*,const char* site);
    int32_t (__cdecl *from_airport)(void*,const char* product);
    int32_t (__cdecl *airport_allows)(void*,const char* site,const char* product);
} YR_DispatchV1;
// A binding belongs to the order, not to the policy. IDs include generation.
// At delivery compare the original binding with the host's live reservation.
// Eligibility, payment, cancellation and installation stay with the host.
typedef struct YR_UpgradeBindingV1 {
    uint32_t struct_size;
    int32_t house, product, slot;
    uint64_t host, order;
} YR_UpgradeBindingV1;
typedef struct YR_DispatchUpgradeV1 {
    YR_DispatchV1 base;
    int32_t (__cdecl *bind_upgrade)(const YR_UpgradeBindingV1* live,
        const YR_UpgradeBindingV1* previous,int32_t slot_count,YR_UpgradeBindingV1* result);
} YR_DispatchUpgradeV1;
// Offline only. Borrow the same 2..16 YR_PLAN_QUEUE items as Pipeline
// for this call. Return 1 and an array index for the first attempt, or
// defer to Pipeline and then FIFO. No reservation, mutation or reentry.
typedef struct YR_DispatchQueueV1 {
    YR_DispatchUpgradeV1 base;
    int32_t (__cdecl *priority)(const YR_PlanItemV1*,uint32_t count,int32_t* out);
} YR_DispatchQueueV1;
#pragma pack(pop)
