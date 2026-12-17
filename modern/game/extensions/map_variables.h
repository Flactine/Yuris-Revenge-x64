// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_MAP_VARIABLES_SERVICE "Phobos.MapVariables"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Borrowed only for one call. get and random_range return 1 on success.
// Variable scope is 0 for local, 1 for global. The host owns all state.
typedef struct PH_VariableOps {
    void* context;
    int32_t (__cdecl *get)(void*, int32_t global, int32_t index, int32_t* out);
    void (__cdecl *put)(void*, int32_t global, int32_t index, int32_t value);
    int32_t (__cdecl *random_range)(void*, int32_t low, int32_t high, int32_t* out);
    void (__cdecl *print)(void*, int32_t value);
} PH_VariableOps;

typedef struct PhobosMapVariablesV1 {
    uint32_t struct_size, semantics;
    // action and script report recognition, even for a no-op. event returns the truth value.
    int32_t (__cdecl *action)(const PH_VariableOps*, int32_t id, int32_t value, int32_t p3, int32_t p4, int32_t p5, int32_t p6);
    int32_t (__cdecl *event)(const PH_VariableOps*, int32_t id, int32_t value, const char* text);
    int32_t (__cdecl *script)(const PH_VariableOps*, int32_t id, int32_t arg);
} PhobosMapVariablesV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
