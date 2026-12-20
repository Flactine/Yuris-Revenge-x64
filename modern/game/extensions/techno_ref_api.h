// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define YR_TECHNO_READER_SERVICE "yr.techno.reader"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Local only. Neither handles nor their registration numbers are save/CRC,
// network, replay or ordering keys. A committed restore retires all handles.
enum {
    YR_TECHNO_INFANTRY = 0, YR_TECHNO_UNIT = 1,
    YR_TECHNO_AIRCRAFT = 2, YR_TECHNO_BUILDING = 3
};
typedef struct YR_TechnoRefV1 {
    uint64_t generation, registration;
    int32_t id, kind;
} YR_TechnoRefV1;

enum {
    YR_TECHNO_OK = 1, YR_TECHNO_LIMBO = 2,
    YR_TECHNO_INVALID = 0, YR_TECHNO_WRONG_PHASE = -1,
    YR_TECHNO_EXPIRED = -2, YR_TECHNO_INACTIVE = -3, YR_TECHNO_TYPE_CHANGED = -4
};
enum { YR_TECHNO_IN_LIMBO = 1, YR_TECHNO_ANY_TYPE = -1 };
typedef struct YR_TechnoSnapshotV1 {
    int32_t type_index; // Heap index within ref.kind.
    int32_t owner_id;   // Object ID, not a player slot. -1 if unowned.
    int32_t strength;
    uint32_t flags;
} YR_TechnoSnapshotV1;
enum {
    YR_FOOT_ON_BRIDGE = 1, YR_FOOT_HAS_BRIDGE = 2,
    YR_FOOT_HAS_DESTINATION = 4, YR_FOOT_MOVING = 8
};
// Caller-owned instantaneous values. Position is in leptons, cell_height
// is the native ground level (not Z or deck height). An available deck
// and the actor actually using it are independent facts.
typedef struct YR_FootSnapshotV1 {
    YR_TechnoSnapshotV1 techno;
    int32_t x, y, z;
    int32_t cell_x, cell_y, cell_height;
    uint32_t flags;
} YR_FootSnapshotV1;
enum { YR_TYPE_LABEL_VALID = 1, YR_TYPE_FIXED_WING_VALID = 2, YR_TYPE_FIXED_WING = 4 };

typedef struct YR_TechnoReaderV1 {
    uint32_t struct_size;
    // Game thread only. Always compare the result with YR_TECHNO_OK for a
    // world action. LIMBO returns a snapshot too. All other outcomes clear it.
    // In-place conversion preserves identity. expected_type checks the current
    // type only (A -> B -> A matches A). Never cache prior properties or owner.
    int32_t (__cdecl *read)(const YR_TechnoRefV1*, int32_t expected_type, YR_TechnoSnapshotV1*);
    // Optional tail. One count per active Phobos effect type, regardless of
    // stacks. Unavailable data is an error, not a confirmed zero.
    int32_t (__cdecl *read_effect_summary)(const YR_TechnoRefV1*, int32_t* count);
    // Pass a current category-local heap index. The caller owns the buffer.
    // Returned label is truncated to capacity-1. Check valid bits separately.
    int32_t (__cdecl *read_type_info)(int32_t kind, int32_t type_index,
        char* label, uint32_t capacity, uint32_t* flags);
    // Optional. Infantry, vehicle or aircraft on the playable map only.
    // Same identity and expected_type checks as read. Only OK fills out.
    // LIMBO, invalid cell/building and all other failures clear the output.
    int32_t (__cdecl *read_foot)(const YR_TechnoRefV1*, int32_t expected_type, YR_FootSnapshotV1*);
} YR_TechnoReaderV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
