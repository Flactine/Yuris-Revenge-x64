// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>

#define PH_MISSION_SERVICE "Phobos.Mission"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Pure deterministic policy for actions 513 (mission timer) and 500 (save description).
// No filesystem, game state or allocation.
// configure: updates timer state; invalid mode/reverse retains the old field, base is always set.
// format: returns 1 on success; 0 for invalid state, null out or insufficient capacity (out unchanged).
// label: returns 1 on success, 0 for null arguments, empty suffix or zero capacity (out unchanged).
// The label result is truncated to capacity - 1, terminated, and never ends in a high surrogate.
typedef struct PH_MissionTimer {
    int32_t mode, base, reverse;
} PH_MissionTimer;

typedef struct PhobosMissionV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *configure)(PH_MissionTimer* state, int32_t mode, int32_t base,
                                 int32_t reverse);
    int32_t (__cdecl *format)(const PH_MissionTimer* state, int32_t seconds,
                              int32_t variable, wchar_t* out, uint32_t capacity);
    int32_t (__cdecl *label)(const wchar_t* title, const wchar_t* suffix,
                             wchar_t* out, uint32_t capacity);
} PhobosMissionV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
