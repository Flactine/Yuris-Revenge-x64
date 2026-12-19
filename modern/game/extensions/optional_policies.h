// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "service_lookup.h"
#include "rules_session.h"
#include "achievement.h"
#include "counter_policy.h"
#include "environment_policy.h"
#include "observation_policy.h"
#include "production_dispatch.h"
#include "super_action.h"
#include <cstring>

namespace GameExtensions::Policies {
// Like Lookup, but these optional tails embed a base table rather than
// repeating its members. Check the published extent and the in-table size.
// A tail type identifies exactly one service / ABI. Game thread only.
template<class T>
const T* Tail(const char* name)
{
    static uint64_t epoch=0;
    static const T* result=nullptr;
    auto& mod=GameModule();
    if (epoch!=mod.ServiceRevision()) {
        epoch=mod.ServiceRevision();
        result=static_cast<const T*>(mod.FindService(name,1,sizeof(T)));
        if (result) {
            uint32_t size{};
            std::memcpy(&size,result,sizeof(size));
            if (size<sizeof(T)) result=nullptr;
        }
    }
    return result;
}

// Failed calls never replace the caller's last valid value. The caller owns
// source lifetimes, paid orders and the final native commit.
inline bool BuildPermission(const YR_SidebarConfigV2& cfg,YR_EntryExistsV1 has,const char* id,
    bool mission,YR_BuildPermissionV1& out)
{
    const auto* a=RulesActive() ? Tail<YR_CounterPermissionV1>(YR_COUNTER_SERVICE) : nullptr;
    YR_BuildPermissionV1 v{};
    v.struct_size=sizeof(v);
    if (!a || !a->build_permission || a->build_permission(&cfg,has,id,mission,&v)!=1 ||
        v.struct_size<sizeof(v) || v.duration<0 || !v.target[0] || !std::memchr(v.target,0,sizeof(v.target)) ||
        (mission ? v.kind!=YR_PERMISSION_MISSION : v.kind!=YR_PERMISSION_ALLOW && v.kind!=YR_PERMISSION_BLOCK)) return false;
    out=v;
    return true;
}
inline bool DeliveryRule(const YR_SidebarConfigV2& cfg,YR_EntryExistsV1 has,const char* id,YR_DeliveryRuleV1& out)
{
    const auto* a=RulesActive() ? Tail<YR_CounterDeliveryV1>(YR_COUNTER_SERVICE) : nullptr;
    YR_DeliveryRuleV1 v{};
    v.struct_size=sizeof(v);
    if (!a || !a->delivery_rule || a->delivery_rule(&cfg,has,id,&v)!=1 ||
        v.struct_size<sizeof(v) || !v.target[0] || !std::memchr(v.target,0,sizeof(v.target)) ||
        v.kind<YR_DELIVER_POWER || v.kind>YR_DELIVER_LIMBO || v.limbo_id<0 ||
        v.amount<1 || v.amount>64 || unsigned(v.permanent)>1 || unsigned(v.activate)>1 ||
        (v.permanent && v.activate) || (v.kind!=YR_DELIVER_POWER && (v.permanent || v.activate))) return false;
    out=v;
    return true;
}
inline bool BindUpgrade(const YR_UpgradeBindingV1& live,const YR_UpgradeBindingV1* original,
    int slots,YR_UpgradeBindingV1& out)
{
    const auto* a=RulesActive() ? Tail<YR_DispatchUpgradeV1>(YR_DISPATCH_SERVICE) : nullptr;
    YR_UpgradeBindingV1 v{};
    v.struct_size=sizeof(v);
    if (!a || !a->bind_upgrade || a->bind_upgrade(&live,original,slots,&v)!=1 ||
        v.struct_size<sizeof(v) || v.host!=live.host || v.order!=live.order || v.house!=live.house ||
        v.slot!=live.slot || v.product!=live.product) return false;
    out=v;
    return true;
}
inline bool ObserveSpawn(const YR_SpawnObservationV1& event)
{
    const auto* a=Tail<YR_AchievementSpawnV1>(YR_ACHIEVEMENT_SERVICE);
    return a && a->observe_spawn && a->observe_spawn(&event)==1;
}
inline bool SurfaceLimits(const YR_SidebarConfigV2& cfg,YR_EntryExistsV1 has,const char* id,YR_SurfaceLimitsV1& out)
{
    const auto* a=RulesActive() ? Tail<YR_EnvironmentSurfaceV1>(YR_ENVIRONMENT_SERVICE) : nullptr;
    YR_SurfaceLimitsV1 v{};
    v.struct_size=sizeof(v);
    if (!a || !a->surface_limits || a->surface_limits(&cfg,has,id,&v)!=1 ||
        v.struct_size<sizeof(v) || v.mode<YR_SURFACE_LAND || v.mode>YR_SURFACE_FILL) return false;
    out=v;
    return true;
}
inline bool AirRoute(const YR_SidebarConfigV2& cfg,YR_EntryExistsV1 has,const char* id,YR_AirRouteV1& out)
{
    const auto* a=RulesActive() ? Tail<YR_SuperRouteV1>(YR_SUPER_ACTION_SERVICE) : nullptr;
    YR_AirRouteV1 v{};
    v.struct_size=sizeof(v);
    if (!a || !a->air_route || a->air_route(&cfg,has,id,&v)!=1 ||
        v.struct_size<sizeof(v) || (v.mode!=YR_AIR_HEADING && v.mode!=YR_AIR_LINE) ||
        unsigned(v.spacing)>512 || unsigned(v.drag)>1 || unsigned(v.cross)>1 ||
        v.cross_distance<1 || v.cross_distance>512) return false;
    out=v;
    return true;
}
inline int64_t MountReady(const YR_MountCycleV1& shot)
{
    // Called only after the offline mount path confirmed an actual shot.
    const auto* a=Tail<YR_ObservationCycleV1>(YR_OBSERVATION_POLICY_SERVICE);
    int64_t next{};
    if (a && a->mount_cycle && a->mount_cycle(&shot,&next)==1 && next>=shot.ready) return next;
    const auto end=int64_t(shot.frame)+shot.delay;
    return shot.check_rof && end>shot.ready ? end : shot.ready;
}
}
