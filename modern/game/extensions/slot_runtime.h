// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TechnoClass;
class ObjectClass;
class FootClass;
class AbstractClass;
namespace GameExtensions::Counters::Slots {
void Roster(TechnoClass&);
bool Controller(const TechnoClass&);
bool Carrier(const TechnoClass&);
bool CanBoard(const TechnoClass&,const ObjectClass*);
bool Board(FootClass&,AbstractClass*);
bool ReleaseOne(TechnoClass&);
bool FastTransfer(TechnoClass& carrier,TechnoClass& rider,bool exiting);
bool CanLink(TechnoClass&,TechnoClass&,const char* weapon=nullptr);
bool Link(TechnoClass&,TechnoClass&,const char* weapon=nullptr);
void Removed(TechnoClass&);
void Released(TechnoClass&,TechnoClass&);
bool Transfer(TechnoClass& from,TechnoClass& to,TechnoClass& target,bool commit);
bool HasConnections(const TechnoClass&);
double NativeOverload(TechnoClass&);
int DynamicValue(TechnoClass&,const char*,bool excess,double&);
// With classify=true, report even dormant incoming links. The marker
// index uses the same lower_bound as the actual draw.
bool DrawContributors(TechnoClass&, bool classify = false);
int TransferPending(TechnoClass& from,TechnoClass& to,int count);
bool ReceivePending(TechnoClass& to,TechnoClass& target);
}
