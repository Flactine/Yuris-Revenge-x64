// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
struct IStream;
class TechnoClass;
class FootClass;
namespace GameExtensions::Units::Parts {
bool Linked(const TechnoClass&);
TechnoClass* Parent(const TechnoClass&);
bool Occupies(const TechnoClass&);
bool Targetable(const TechnoClass&);
bool Transparent(const TechnoClass&);
bool SkipPointer(const TechnoClass&);
bool Filter();
bool Low(const TechnoClass&);
int Sort(const TechnoClass&,int);
int Layer(const FootClass&,int);
void Hide(TechnoClass&);
void Release(TechnoClass&,bool destroyed);
void Forget(const TechnoClass&);
long Save(const TechnoClass&,IStream*);
long Load(const TechnoClass&,IStream*,bool unitImage);
unsigned Word(const TechnoClass&);
}
