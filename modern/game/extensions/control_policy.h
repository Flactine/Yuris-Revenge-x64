// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define YR_CONTROL_POLICY_SERVICE "yr.control.policy"
enum { YR_CONTROL_OFF, YR_CONTROL_TEST, YR_CONTROL_TAKE };
enum { YR_TEST_TOGGLE, YR_TEST_NEXT, YR_TEST_HOME, YR_TAKE_NEXT, YR_TAKE_HOME,
    YR_TAKE_ACTION=18010, YR_RETURN_ACTION=18011 };
enum { YR_TEST_ENABLED=1, YR_TAKE_ENABLED=2, YR_CONTROL_CAMPAIGN=4, YR_CONTROL_OFFLINE=8 };
#pragma pack(push,8)
typedef struct YR_ControlPolicyV1 {
    uint32_t struct_size;
    // Pure decision. -1 refuses. Other results are the target control mode.
    int32_t (__cdecl *decide)(int32_t action,int32_t current,uint32_t flags);
} YR_ControlPolicyV1;
#pragma pack(pop)
