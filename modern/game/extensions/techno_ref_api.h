// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The host ships the same contract header from its extensions directory while
// extension SDKs keep their own snapshot. #pragma once cannot dedupe two
// paths, so the content guard keeps both includable in one translation unit.
#ifndef YR_TECHNO_READER_API
#define YR_TECHNO_READER_API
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

// Observer's current owner -> subject's current owner. Passive is independent
// of diplomacy and country ID. Slots and IDs are only valid for this callback.
enum {
    YR_HOUSE_SELF = 1, YR_HOUSE_ALLY = 2, YR_HOUSE_PASSIVE = 4,
    YR_HOUSE_NEUTRAL_ID = 8, YR_HOUSE_SPECIAL_ID = 16, YR_HOUSE_KNOWN = 32
};
typedef struct YR_HouseRelationV1 {
    int32_t observer_id, subject_id, subject_slot;
    uint32_t flags;
} YR_HouseRelationV1;

enum {
    YR_CELL_GROUND = 0, YR_CELL_DECK = 1, YR_CELL_LIMIT = 16,
    YR_CELL_WATER = 1, YR_CELL_HAS_BRIDGE = 2, YR_CELL_TOP_TECHNO = 4,
    YR_CELL_STRANGE = 1, YR_CELL_OVERFLOW = -6
};
typedef struct YR_CellOccupantV1 {
    YR_TechnoRefV1 ref;
    uint32_t flags, house_flags;
} YR_CellOccupantV1;
// A single native chain in encounter order. TOP_TECHNO describes the head
// of GetContent (deck when present), independently of the requested chain.
typedef struct YR_CellSnapshotV1 {
    int32_t height;
    uint32_t flags, count;
    YR_CellOccupantV1 objects[YR_CELL_LIMIT];
} YR_CellSnapshotV1;

enum { YR_AREA_RADIUS = 3, YR_AREA_CELLS = 49, YR_AREA_LIMIT = 64 };
typedef struct YR_AreaObjectV1 {
    YR_CellOccupantV1 object;
    uint64_t cells; // All positions occupied on this layer, including foundations.
} YR_AreaObjectV1;
// Bit i and height[i] correspond to (dx+r)*(2*r+1)+(dy+r). A missing map
// cell or absent deck has no valid bit. Objects are unique in first-hit order.
typedef struct YR_AreaSnapshotV1 {
    uint64_t valid, water, bridge, top_techno;
    uint32_t count;
    int32_t height[YR_AREA_CELLS];
    YR_AreaObjectV1 objects[YR_AREA_LIMIT];
} YR_AreaSnapshotV1;

enum {
    YR_STATUS_ON_MAP = 1, YR_STATUS_HAS_TARGET = 2, YR_STATUS_TECHNO_TARGET = 4,
    YR_STATUS_BASE_WEAPON = 8, YR_STATUS_BUILDING = 16, YR_STATUS_SELF_RELOAD = 32,
    YR_STATUS_ATTACKING = 64, YR_STATUS_NO_SLOT = -1
};
// Instantaneous facts for a known in-world actor. Native mission numbers
// are diagnostic values only. Target is empty for cell/non-techno targets.
// Weapon facts describe the normal type slot, before veterancy and modifiers.
typedef struct YR_ActorStatusV1 {
    YR_TechnoSnapshotV1 techno;
    YR_TechnoRefV1 target;
    int32_t max_strength, ammo, capacity, mission, queued_mission;
    int32_t weapon_id, range, minimum_range, ammo_cost; // scenario object ID, never a heap slot
    uint32_t flags;
} YR_ActorStatusV1;
typedef struct YR_OwnerEconomyV1 {
    int32_t id, slot, available, power, drain;
} YR_OwnerEconomyV1;

// S16. Values only, valid at the instant of a successful read. The center
// follows native GetCoords (including multi-cell buildings). The anchor is
// the object's actual map cell, not the cell containing the visual center.
enum {
    YR_POSE_AIRBORNE=1, YR_POSE_ON_BRIDGE=2, YR_POSE_MIND_CONTROLLED=4,
    YR_POSE_ON_MAP=8
};
typedef struct YR_ObjectPoseV1 {
    YR_TechnoSnapshotV1 techno;
    int32_t center_x,center_y,center_z,cell_x,cell_y,height,max_strength;
    uint32_t flags;
} YR_ObjectPoseV1;
enum {
    YR_OWNER_HUMAN=1, YR_OWNER_HUMAN_CONTROL=2, YR_OWNER_PASSIVE=4,
    YR_OWNER_NEUTRAL_ID=8, YR_OWNER_SPECIAL_ID=16, YR_OWNER_DEFEATED=32
};
// Country, side and house slot are scenario indices. Difficulty is in
// easy/normal/hard order or -1 when unavailable. No economy query implied.
typedef struct YR_OwnerInfoV1 {
    int32_t id,slot,country,side,difficulty;
    uint32_t flags;
} YR_OwnerInfoV1;
// Ground level, not deck height. The flags describe terrain only, never
// occupant lists or visibility. Absence of a requested deck is INVALID.
typedef struct YR_GroundInfoV1 {
    int32_t height;
    uint32_t flags;
} YR_GroundInfoV1;

// S19. All reads are offline, on the game thread. No heap pointers,
// cross-scenario slot reuse, or synthetic default values on failure.
typedef struct YR_SessionInfoV1 {
    uint64_t generation;
    int32_t frame, left, top, width, height;
    int32_t local_slot, local_id; // presentation only, both -1 if unavailable
} YR_SessionInfoV1;
enum {
    YR_TRAIT_TRAINABLE=1, YR_TRAIT_ORGANIC=2, YR_TRAIT_NAVAL=4,
    YR_TRAIT_CLOAKABLE=8, YR_TRAIT_PASSENGERS_BY_SIZE=16
};
typedef struct YR_ActorTypeV1 {
    int32_t kind, type_index, strength, cost, armor, sight, speed, ammo, passengers;
    uint32_t flags;
    char id[32]; // exact INI name, terminated. All numbers are base type values.
} YR_ActorTypeV1;
enum {
    YR_CONDITION_CLOAKED=1, YR_CONDITION_DEACTIVATED=2, YR_CONDITION_EMP=4,
    YR_CONDITION_INVULNERABLE=8, YR_CONDITION_WARP_OUT=16, YR_CONDITION_WARP_IN=32,
    YR_CONDITION_CRASHING=64, YR_CONDITION_SINKING=128, YR_CONDITION_IN_TRANSPORT=256,
    YR_CONDITION_IMMOBILIZED=512, YR_CONDITION_SELECTED=1024, YR_CONDITION_FALLING=2048,
    YR_CONDITION_UNCLOAKED=4096, YR_CONDITION_DISGUISED=8192
};
typedef struct YR_ActorConditionV1 {
    int32_t rank, passengers; // rookie=0, veteran=1, elite=2. Count, not occupied size.
    uint32_t flags; // selection is local presentation only
} YR_ActorConditionV1;
enum {
    YR_LINK_TRANSPORTER=1, YR_LINK_CONTROLLER=2, YR_LINK_SPAWN_OWNER=3,
    YR_LINK_FIRST_PASSENGER=4, YR_LINK_PARASITE=5, YR_LINK_PARASITE_VICTIM=6, YR_LINK_ATTACHMENT_PARENT=7
};
typedef struct YR_ActorLinkV1 {
    YR_TechnoRefV1 ref;
    uint32_t present; // only OK with present=0 confirms absence
} YR_ActorLinkV1;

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
    // Optional. Both references must resolve in world with known owners.
    int32_t (__cdecl *read_relation)(const YR_TechnoRefV1* observer,
        const YR_TechnoRefV1* subject, YR_HouseRelationV1*);
    // Optional. Instantaneous, caller-owned. Null observer skips diplomacy.
    // No viewer-dependent shroud filter. No partial data on any failure,
    // including more than YR_CELL_LIMIT linked nodes or an expired occupant.
    int32_t (__cdecl *read_cell)(const YR_TechnoRefV1* observer,
        int32_t x, int32_t y, int32_t layer, YR_CellSnapshotV1*);
    // Optional, offline only, same observer and visibility rules as read_cell.
    // Center must be playable. Clip the square to available cells of this layer.
    // No valid positions -> INVALID. Chain or unique limit -> CELL_OVERFLOW.
    // Any failure clears the entire output. Never retain references as pointers.
    int32_t (__cdecl *read_area)(const YR_TechnoRefV1* observer,
        int32_t x, int32_t y, int32_t radius, int32_t layer, YR_AreaSnapshotV1*);
    // Optional, offline only. Pass -1 to skip the base weapon lookup.
    int32_t (__cdecl *read_status)(const YR_TechnoRefV1*,int32_t expected_type,
        int32_t slot,YR_ActorStatusV1*);
    // Optional, offline only. Re-resolves the current owner each time.
    int32_t (__cdecl *read_economy)(const YR_TechnoRefV1*,YR_OwnerEconomyV1*);
    // Optional independent slots. Offline running phase only. Only OK
    // supplies a value. On all other outcomes the caller's output is zero.
    int32_t (__cdecl *read_pose)(const YR_TechnoRefV1*,int32_t expected_type,YR_ObjectPoseV1*);
    int32_t (__cdecl *read_owner)(const YR_TechnoRefV1*,YR_OwnerInfoV1*);
    int32_t (__cdecl *read_ground)(int32_t x,int32_t y,int32_t layer,YR_GroundInfoV1*);
    // Optional. OK only. Type, conditions and relationships can also be
    // inspected while the living source is in limbo. Re-read before use.
    int32_t (__cdecl *read_session)(YR_SessionInfoV1*);
    int32_t (__cdecl *read_actor_type)(const YR_TechnoRefV1*,int32_t expected_type,YR_ActorTypeV1*);
    int32_t (__cdecl *read_condition)(const YR_TechnoRefV1*,int32_t expected_type,YR_ActorConditionV1*);
    int32_t (__cdecl *read_link)(const YR_TechnoRefV1*,int32_t relation,YR_ActorLinkV1*);
    // Use the current session generation with an exact slot and object ID.
    int32_t (__cdecl *read_house)(uint64_t generation,int32_t slot,int32_t id,YR_OwnerInfoV1*);
} YR_TechnoReaderV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
#endif /* YR_TECHNO_READER_API */
