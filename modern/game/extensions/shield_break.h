// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TechnoClass;
class WarheadTypeClass;

namespace GameExtensions::Shield {
bool ProbesBreak(const WarheadTypeClass&);
bool DetonationBreak(TechnoClass&,TechnoClass*&,const WarheadTypeClass&,int,int);
bool FinishBreak(TechnoClass&,TechnoClass*&,const WarheadTypeClass*,const char* planned=nullptr);
int BreakArt(const TechnoClass&,const WarheadTypeClass*);
void BrokenWeapon(const TechnoClass&,const WarheadTypeClass*,char (&weapon)[128]);
}
namespace GameExtensions::Battle {
bool EmitShieldWeapon(TechnoClass&,const char*) noexcept;
}
