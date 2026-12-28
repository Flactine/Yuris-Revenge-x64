// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class AircraftClass;
class AbstractClass;
class TechnoClass;
struct IStream;
namespace GameExtensions::Units::Deck {
bool CanEnter(const AircraftClass&,const AbstractClass*);
bool Enter(AircraftClass&,const AbstractClass*);
bool Return(AircraftClass&);
bool Controlled(const AircraftClass&,bool* runwayLaunch=nullptr);
void Release(TechnoClass&,bool);
long Save(const TechnoClass&,IStream*);
long Load(const TechnoClass&,IStream*,bool unitImage);
void DiscardLoad(const TechnoClass&) noexcept;
unsigned Word(const TechnoClass&);
}
