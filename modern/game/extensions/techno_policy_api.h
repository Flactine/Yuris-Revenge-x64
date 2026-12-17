// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include "techno_ref_api.h"

#define PH_TECHNO_POLICY_SERVICE "Phobos.TechnoPolicy"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
enum {
    PH_NO_MANUAL_MOVE = 1u, PH_NO_MANUAL_EJECT = 2u, PH_NO_AUTO_FIRE_AI = 4u,
    PH_DEPLOY_SKIP_PASSENGER_UNLOAD = 8u, PH_DEPLOY_NO_PASSENGER = 16u,
    PH_HAS_DROP_CRATE = 32u // Summary only. Type values use Phobos.DropCrate.
};
typedef struct PhobosTechnoPolicyV1 {
    uint32_t struct_size;
    uint32_t semantics; // Bump when interpreting an existing configuration differently.
    // Called once per registered type. The borrowed reader exposes RULES and MAP only.
    uint32_t (__cdecl *configure_type)(const YR_SidebarConfigV2*, int32_t kind, const char* section);
} PhobosTechnoPolicyV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
