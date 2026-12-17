// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_DROP_CRATE_SERVICE "Phobos.DropCrate"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Pure deterministic drop-crate placement policy. No game state, allocation,
// exceptions or mutable state.
// parse: 19 Powerup names (Money..Pod), exact ASCII case-insensitive match
// after trimming ASCII whitespace; returns 0..18, or -1 for null/invalid or
// numeric input.
// override_value: action 600 behavior -1 inherit writes -2, 0 disable writes
// -1, 1 fixed writes index 0..18; returns 1 on success, 0 for invalid
// behavior/index or null out (out unchanged).
// place: rejects null callback or powerup outside 0..18; visits center (0,0)
// once, then rings 1..9 in Mix order top, bottom, left, right without
// duplicates, at most 361 cells. Callback 1 stops with success (returns 1), 0
// continues, negative aborts with failure (returns 0).
typedef int32_t (__cdecl *PH_TryDrop)(void* context, int32_t dx, int32_t dy,
                                      int32_t powerup);

typedef struct PhobosDropCrateV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *parse)(const char* name);
    int32_t (__cdecl *override_value)(int32_t behavior, int32_t index,
                                      int32_t* out);
    int32_t (__cdecl *place)(void* context, int32_t powerup,
                             PH_TryDrop try_drop);
} PhobosDropCrateV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
