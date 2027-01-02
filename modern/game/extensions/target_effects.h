// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"

class Coord;
namespace GameExtensions::Battle {
// Detonate and ReceiveDamage both call DetonateOnOneUnit in Mix. A warhead
// chooses one of them; physical hull hits never enumerate effects again.
bool OnReceipt(const WarheadTypeClass&);
bool AttachmentDue(const WarheadTypeClass&,bool blast);
bool ReceiveEffects(TechnoClass&,TechnoClass*&,HouseClass*,const WarheadTypeClass&,int,int,const Directional::Shot*);
struct TargetEffects {
    bool release,shield,attach,trigger,receipt=false;
    int ammo=0;
    YR_BPointV1 bullet{};
    bool Any() const { return release || shield || attach || trigger || ammo; }
    bool Apply(BlastDraws&,TechnoClass&,TechnoClass*&,HouseClass*,const WarheadTypeClass&,
        int amount,int distance,const Directional::Shot*,bool& changed) const;
    static bool Detonate(const Coord&,TechnoClass*&,HouseClass*,const WarheadTypeClass&,int,
        const Directional::Shot*,TechnoClass* target,const Coord* bullet,bool& changed);
};
}
