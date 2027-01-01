// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Optional counter policy service tail. Game-thread, offline. Return values
// borrow provider strings until the next rule reset or disconnect. The caller
// owns the out parameter and never sends object addresses.
// DYNAMIC enumerates only controller slots with a named capacity source.
enum { YR_SLOT_SEAT=1,YR_SLOT_SOURCE=2,YR_SLOT_TARGET=3,YR_SLOT_DYNAMIC=4 };
enum { YR_SLOT_ALLOW=1,YR_SLOT_ALLIES=2,YR_SLOT_NESTED=4,YR_SLOT_CONTENTS=8,
       YR_SLOT_OVERLOAD=16,YR_SLOT_ANY=32,YR_SLOT_FAST_ENTER=64,YR_SLOT_FAST_EXIT=128,
       YR_SLOT_OLDEST=256,YR_SLOT_NEWEST=512, YR_SLOT_NATIVE_OVERLOAD=1024,
       YR_SLOT_VISIBILITY=2048, YR_SLOT_AUDIENCE_SHIFT=12, YR_SLOT_TRANSFER=32768 };
typedef struct YR_CounterSlotV1 {
    uint32_t struct_size,index,flags;
    const char* name;
    const char* capacity;
    const char* channel;
    double maximum,limit,cost,strength,tolerance;
} YR_CounterSlotV1;
typedef struct YR_CounterSlotsV1 {
    uint32_t struct_size;
    uint32_t (__cdecl *count)(const char* type,uint32_t mode);
    int32_t (__cdecl *describe)(const char* type,uint32_t mode,uint32_t position,
        const char* other,uint32_t kind,double size,YR_CounterSlotV1* out);
    int32_t (__cdecl *allows)(const char* weapon,const char* slot);
} YR_CounterSlotsV1;
// Optional seat choice. The engine supplies the live nested manifest
// and authoritative free capacity only for an eligible local slot.
typedef struct YR_SeatPolicyV1 {
    YR_CounterSlotsV1 base;
    int32_t (__cdecl *select)(const char*,const char*,uint32_t,double,int32_t same,int32_t allied,
        int32_t nested,int32_t fallback,void*,int32_t (__cdecl *fits)(void*,uint32_t,const YR_CounterSlotV1*));
} YR_SeatPolicyV1;
// Optional offline suffix returned by slots(). select can be null.
// Read only after base.base.struct_size covers the entire suffix.
// One raw sum for a single house and channel, before ANY/ALL. Explicit
// targets supply their positive threshold, implicit targets use 1.
// Pure decision: 1 reached, 0 not reached, otherwise native fallback.
// Do not alter displayed thresholds, pressure, overload or other channels.
typedef struct YR_ThresholdPolicyV1 {
    YR_SeatPolicyV1 base;
    int32_t (__cdecl *reached)(double total,double need,int32_t explicit_target);
} YR_ThresholdPolicyV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
