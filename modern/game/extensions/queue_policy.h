// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#define YR_QUEUE_POLICY_SERVICE "yr.production.queue"
#pragma pack(push, 8)
typedef struct YR_QueuePolicyV1 {
    uint32_t struct_size;
    // One query at scenario configuration. A missing provider keeps single orders.
    int32_t (__cdecl *queue_buildings)(const YR_SidebarConfigV2*);
} YR_QueuePolicyV1;
#pragma pack(pop)
