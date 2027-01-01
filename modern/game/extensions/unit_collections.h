// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_COLLECTION_SERVICE "Kaleidoscope.UnitCollections"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
enum { YR_COLLECTION_MAX = 8 };
// Local display only. No object pointers cross this interface. All inputs
// are borrowed for the call. The caller owns one timer per open panel.
typedef struct YR_CollectionTimerV1 {
    uint32_t entered, left, open, leaving;
} YR_CollectionTimerV1;
typedef struct YR_CollectionViewV1 {
    int32_t x, y, w, h, columns, stride, price;
} YR_CollectionViewV1;
typedef struct YR_CollectionsV1 {
    uint32_t struct_size;
    // Replaces all bindings. Null configuration clears the scenario.
    int32_t (__cdecl *configure)(const YR_SidebarConfigV2*);
    // Zero = ordinary icon. Otherwise group * YR_COLLECTION_MAX + ordinal,
    // where group is positive and ordinal 0 is the primary icon.
    uint32_t (__cdecl *member)(const char* type);
    // count excludes the primary. Return nonzero to display the flyout.
    int32_t (__cdecl *layout)(YR_CollectionTimerV1*, uint32_t now, int32_t inside,
        int32_t x, int32_t y, int32_t w, int32_t h, int32_t screen_w, int32_t screen_h,
        int32_t right, int32_t count, YR_CollectionViewV1*);
} YR_CollectionsV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
