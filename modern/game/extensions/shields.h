// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shield_policy.h"
#include "health_bar.h"
#include <algorithm>
#include <climits>
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;
struct YR_BShieldV1;
namespace GameExtensions::Shield {
struct Sample { int points,maximum,offset; YR_HealthBarStyleV1 style; };
extern bool enabled;
bool BlocksCritical(const TechnoClass&) noexcept;
// Register an armor source before the per-type binding pass.
void RequireArmor(const char* name);
void Tick(TechnoClass&);
void Release(TechnoClass&);
void Convert(const TechnoClass&,TechnoClass&,const TechnoTypeClass&);
inline int ConvertPoints(int hp,int oldMaximum,int newMaximum) {
    if (hp<=0 || oldMaximum<=0 || newMaximum<=0) return 0;
    return int((int64_t((std::min)(oldMaximum,hp))*newMaximum+oldMaximum/2)/oldMaximum);
}
// True only on the transition from positive shield points to zero.
bool Damage(TechnoClass&,int&,int,int,const WarheadTypeClass*);
bool Read(const TechnoClass&,Sample&);
bool Inspect(const TechnoClass&,const WarheadTypeClass*,YR_BShieldV1&);
// Preview only. Match active, non-pierced shields without invoking Update.
bool TargetArmor(const TechnoClass&,const WarheadTypeClass&,int& armor);
inline int Deadline(int now,int interval) {
    return int((std::min)(int64_t(INT_MAX),int64_t(now)+(std::max)(1,interval)));
}
inline int Absorb(const YR_ShieldRuleV1& r,int& hp,int hit) {
    if (hp<=0 || hit<=0) return hit;
    const int wanted=int((int64_t(hit)*r.absorb+500)/1000);
    const int taken=(std::min)(hp,wanted);
    hp-=taken;
    const auto hull=(int64_t(hit)*r.pass+500)/1000+(r.discard ? 0 : wanted-taken);
    return int((std::min)(int64_t(INT_MAX),hull));
}
// Only overflow crosses armor domains. Absorb and pass are independent
// percentages, so retain the old integer path for identical armor.
inline int AbsorbArmor(const YR_ShieldRuleV1& r,int& hp,int hull,int shield) {
    if (shield==hull) return Absorb(r,hp,hull);
    if (hp<=0 || hull<0) return hull;
    const int wanted=int((int64_t((std::max)(0,shield))*r.absorb+500)/1000);
    const int taken=(std::min)(hp,wanted);
    hp-=taken;
    int64_t remaining=(int64_t(hull)*r.pass+500)/1000;
    if (wanted>taken && !r.discard && shield>0)
        remaining+=(int64_t(hull)*(wanted-taken)+shield/2)/shield;
    return int((std::min)(int64_t(INT_MAX),remaining));
}
inline void Schedule(const YR_ShieldRuleV1& r,int now,int hp,int& due) {
    const bool restoring=hp==0;
    due=hp>=r.maximum || !(restoring ? r.respawn : r.heal) ? 0 :
        Deadline(now,restoring ? r.delay : r.interval);
}
inline void Recover(const YR_ShieldRuleV1& r,int now,int& hp,int& due) {
    if (due<=0 || now<due) return;
    hp=int((std::min)(int64_t(r.maximum),int64_t(hp)+(hp ? r.heal : r.respawn)));
    Schedule(r,now,hp,due);
}
}
