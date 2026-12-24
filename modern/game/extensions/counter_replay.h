// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "counter_policy.h"
// Optional native replay capability for the common counter service. A v1
// provider must be a registered simulation module. The policy is the same
// borrowed table published under YR_COUNTER_SERVICE. Never persist its
// address or call it after disconnect. The host chooses the allowed events.
#define YR_COUNTER_REPLAY_SERVICE "yr.counter.replay"
#pragma pack(push,8)
typedef struct YR_CounterReplayV1 {
    uint32_t struct_size;
    uint32_t reserved;
    uint64_t provider, configuration;
    const YR_CounterPolicyV1* policy;
} YR_CounterReplayV1;
#pragma pack(pop)
