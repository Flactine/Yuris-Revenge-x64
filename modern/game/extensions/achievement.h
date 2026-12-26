// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include "ini_keys.h"
#define YR_ACHIEVEMENT_SERVICE "yr.achievement.record"
#pragma pack(push,8)
typedef struct YR_ImmediateRecordV1 {
    uint32_t match[4], sequence;
    int32_t parameter, frames, cash;
} YR_ImmediateRecordV1;
typedef struct YR_AchievementV1 {
    uint32_t struct_size;
    // Read only registered local profile operations. Null clears all data.
    int32_t (__cdecl *configure)(const YR_SidebarConfigV2*,YR_ListEntriesV1);
    // No profile I/O. Zero if the immediate operation is not available.
    int32_t (__cdecl *accept)(const char* id);
    // Local profile only. Results must never affect simulated outcomes.
    // One unique sequence per accepted operation. Inputs borrowed for the call.
    int32_t (__cdecl *record)(const char* id,const YR_ImmediateRecordV1*);
} YR_AchievementV1;
typedef struct YR_AchievementStatsV1 {
    YR_AchievementV1 base;
    // Optional tail. Signed point total and confirmed native losses at trigger time.
    int32_t (__cdecl *record_stats)(const char*,const YR_ImmediateRecordV1*,int32_t,int32_t,int32_t);
} YR_AchievementStatsV1;
enum { YR_RECORD_IMMEDIATE=1,YR_RECORD_WIN,YR_RECORD_LOSS,YR_RECORD_END };
typedef struct YR_AchievementTimingV1 {
    YR_AchievementStatsV1 base;
    // Returns zero for unsupported IDs. The host keeps delayed requests
    // through save/load. The caller owns the event for this call only.
    int32_t (__cdecl *timing)(const char*);
    int32_t (__cdecl *finish)(const char*,const YR_ImmediateRecordV1*,int32_t,int32_t,int32_t,int32_t won);
} YR_AchievementTimingV1;
// Host supplies one animation identity per match and releases it on destruction.
// Type names are borrowed for the call. Only a counted landing returns one.
enum { YR_SPAWN_SOURCE=1, YR_SPAWN_LANDED=2, YR_SPAWN_RELEASE=3 };
typedef struct YR_SpawnObservationV1 {
    uint32_t struct_size, phase;
    uint64_t animation;
    int32_t local_house, owner, source_owner;
    const char *type, *source_type;
} YR_SpawnObservationV1;
typedef struct YR_AchievementSpawnV1 {
    YR_AchievementTimingV1 base;
    int32_t (__cdecl *observe_spawn)(const YR_SpawnObservationV1*);
} YR_AchievementSpawnV1;
typedef struct YR_SpawnMetricV1 {
    char id[32]; // NUL-terminated registered local operation, empty disables
    int32_t parameter;
} YR_SpawnMetricV1;
// Optional ABI 1 tail. Called once after configure succeeds. Return 1 to
// select the operation for counted landings, 0 for legacy handling.
// Output is zeroed, borrowed only during the call. No simulation effects.
typedef struct YR_AchievementMetricV1 {
    YR_AchievementSpawnV1 base;
    int32_t (__cdecl *spawn_metric)(YR_SpawnMetricV1* out,uint32_t capacity);
} YR_AchievementMetricV1;
// Optional local observations. No game object or DLL pointer crosses the ABI.
// A product or defeated object has a stable positive ID within this match.
// A buff sample is a per-object count, never a global sum. Strings and event
// data are borrowed only for the duration of the call on the game thread.
enum { YR_CHALLENGE_TANK=1, YR_CHALLENGE_WING=2, YR_CHALLENGE_HERO=4, YR_CHALLENGE_BUFFS=8 };
typedef struct YR_ChallengeEventV1 {
    uint32_t struct_size, kind, match[4];
    int32_t identity, value;
    const char *type, *description;
} YR_ChallengeEventV1;
typedef struct YR_AchievementBattleV1 {
    YR_AchievementMetricV1 base;
    uint32_t (__cdecl *challenge_mask)(void);
    // 1 accepted (including a replayed receipt), 0 ineligible, -1 write failed.
    int32_t (__cdecl *challenge)(const YR_ChallengeEventV1*);
} YR_AchievementBattleV1;
enum { YR_SESSION_MULTIPLAYER=0, YR_SESSION_CAMPAIGN=1, YR_SESSION_SKIRMISH=2 };
// Optional ABI 1 tail. The host reports the session kind before each
// configure on the success path, because the module cannot observe the
// session itself and applies the kind during profile setup. Loading a
// campaign save keeps the campaign kind for the whole match.
typedef struct YR_AchievementSessionV1 {
    YR_AchievementBattleV1 base;
    // 1 accepted, 0 for an unknown kind. One call per rules load.
    int32_t (__cdecl *session)(uint32_t type);
} YR_AchievementSessionV1;
// Optional ABI 1 tail. Only value data crosses the boundary. Snapshot strings
// and flags are borrowed until return. Flags/tag and frozen result are owned
// and persisted by the host; no extension object address is saved.
enum { YR_ACH_COUNT_ALLIES=1, YR_ACH_COUNT_NEUTRAL=2, YR_ACH_EVENT_RULES=4 };
typedef struct YR_AchievementFlagV1 { const char* id; int64_t value; } YR_AchievementFlagV1;
typedef struct YR_AchievementSnapshotV1 {
    uint32_t struct_size,match[4],sequence,session,result,phase;
    int64_t frames,unit_kills,building_kills,unit_losses,building_losses,kill_value,cash,net_cash,points,score;
    int32_t parameter,has_score;
    const char* outcome_tag;
    uint32_t flag_count;
    const YR_AchievementFlagV1* flags;
} YR_AchievementSnapshotV1;
// result: 0 running,1 win,2 loss,3 abort,4 restart. phase: 0 End,1 Score,2 Event.
typedef struct YR_AchievementOutcomeV1 {
    YR_AchievementSessionV1 base;
    uint32_t (__cdecl *options)(void);
    int32_t (__cdecl *outcome)(const YR_AchievementSnapshotV1*);
    int32_t (__cdecl *record_context)(const char*,const YR_AchievementSnapshotV1*);
} YR_AchievementOutcomeV1;
#ifdef __cplusplus
namespace YRpp::Client {
inline YR_SpawnMetricV1 SpawnMetric(const YR_AchievementMetricV1* api,YR_SpawnMetricV1 fallback) {
    YR_SpawnMetricV1 value{};
    if (api && api->base.base.base.base.struct_size>=sizeof(*api) && api->spawn_metric &&
        api->spawn_metric(&value,sizeof(value))==1 && !value.id[31]) return value;
    return fallback;
}
}
#endif
#pragma pack(pop)
