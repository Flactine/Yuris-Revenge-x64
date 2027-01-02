// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "stance_api.h"
#include "yrpp_b_api.h"
#include "bounce_api.h"
namespace GameExtensions::Directional { struct Shot; }

namespace GameExtensions::Battle {
const YR_BEventsV1* Service() noexcept;
const YR_BOperationsV1* Operations() noexcept;
const YR_StanceV1* StanceService() noexcept;
const YR_BBounceV1* BounceService() noexcept;
// Once at the end of fresh scenario type registration. Loads restore the vector.
int PrepareDefaultProjectile() noexcept;
int32_t __cdecl SetLayer(uint64_t subscription,int32_t kind,int32_t value) noexcept;
int32_t __cdecl SetCriticalRule(uint64_t subscription,int32_t warhead,uint32_t modes) noexcept;
uint32_t CriticalModes(int32_t warhead) noexcept;
uint32_t ActiveCriticalModes() noexcept;
bool InTriggerCallback() noexcept;
int RuleLayer(int kind,int previous,int parsed,int type=-1) noexcept;
void Connecting(bool) noexcept;
void EnableSimulation(bool) noexcept;
void Disconnect() noexcept;
uint64_t SimulationManifest() noexcept;
bool SimulationOwners(bool (*accepted)(uint64_t)) noexcept;
bool ConnectedOwner(uint64_t key) noexcept;
bool InCallback() noexcept;
bool InSimulationCallback() noexcept;
bool InView() noexcept;
bool InVoice() noexcept;
uint64_t LocalProvider() noexcept;
void (*&AssetCleanup() noexcept)();
void (*&AudioCleanup() noexcept)();
void (*&MusicCleanup() noexcept)();
uint64_t __cdecl BindKey(uint32_t,uint32_t,int32_t,uint64_t,YR_BCallbackV1,void*) noexcept;
class BombLease final {
public:
    static int32_t Observe(const void* bomb) noexcept;
    static bool Matches(const void* bomb,int32_t key) noexcept;
    static void Release(const void* bomb) noexcept;
};
bool Enabled(uint32_t stage) noexcept;
YR_BEventV1 Event(uint32_t stage,int32_t value=0) noexcept;
// Bounds are native caller constraints (e.g. valid resource or frame).
int32_t Reduce(const YR_BEventV1&,int32_t low=INT32_MIN,int32_t high=INT32_MAX) noexcept;
YR_BReplyV1 ChooseCue(const YR_BEventV1&,uint64_t& provider) noexcept;
YR_BReplyV1 ChooseBudget(const YR_BEventV1&) noexcept;
struct BlastDraws {
    // Stable channel order throughout a synchronous impact. The handle
    // also distinguishes a new connection reusing the listener's index.
    struct Entry { uint64_t handle; double value[2],chance; };
    Entry slots[16];
    uint32_t used=0;
    uint32_t chances=0;
    bool chanceArt=false,critArt=false;
    bool critEnabled=false;
    bool otherEffects=false,hitOrders=false,traction=false;
    YR_BPointV1 center{};
    bool positioned=false;
    const Directional::Shot* shot{}; // borrowed for this synchronous explosion only
};
bool CapturedCriticalChance(const BlastDraws&,double&) noexcept;
YR_BReplyV1 ChooseTrigger(const YR_BEventV1&,double (*sample)(),BlastDraws*,int (*ranged)(int,int)=nullptr) noexcept;
bool ChooseMapChange(const YR_BEventV1&,double (*sample)(),YR_BMapChangeV1&) noexcept;
YR_BReplyV1 ChooseSuccessors(const YR_BEventV1&,double (*sample)()) noexcept;
YR_BReplyV1 DecideTrajectory(const YR_BEventV1&,double (*sample)(),int (*ranged)(int,int)=nullptr) noexcept;
YR_BReplyV1 Decide(const YR_BEventV1&) noexcept;
}
