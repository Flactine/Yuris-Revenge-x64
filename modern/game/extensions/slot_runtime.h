// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TechnoClass;
class TechnoTypeClass;
class ObjectClass;
class FootClass;
class AbstractClass;
class CaptureManagerClass;
class HouseClass;
namespace GameExtensions::Counters::Slots {
void Roster(TechnoClass&);
void Converted(TechnoClass&,const TechnoTypeClass& previous);
void ReconcileConvertedTarget(TechnoClass&);
bool Controller(const TechnoClass&);
bool ControllerType(const TechnoTypeClass&);
bool EnsureController(TechnoClass&,const TechnoTypeClass& type);
bool Carrier(const TechnoClass&);
bool CanBoard(const TechnoClass&,const ObjectClass*);
bool Board(FootClass&,AbstractClass*);
bool ReleaseOne(TechnoClass&);
bool FastTransfer(TechnoClass& carrier,TechnoClass& rider,bool exiting);
bool CanLink(TechnoClass&,TechnoClass&,const char* weapon=nullptr);
bool Link(TechnoClass&,TechnoClass&,const char* weapon=nullptr);
void Removed(TechnoClass&,bool withdrawal=false,const HouseClass* next=nullptr);
enum class Release { Native, Restore, Passed };
Release Released(TechnoClass&,TechnoClass&,int index);
void ReleasePending(TechnoClass&,TechnoClass&);
bool RestoreOwner(TechnoClass&,HouseClass*);
// Used synchronously after Accept_Control validates the two managers and node.
struct ControlMove {
    CaptureManagerClass& sender;
    CaptureManagerClass& receiver;
    int index;
    bool MoveNode() const;
    bool MoveWithLinks() const;
};
bool HasConnections(const TechnoClass&);
double NativeOverload(TechnoClass&);
int DynamicValue(TechnoClass&,const char*,bool excess,double&);
bool HasContributors(const TechnoClass&);
// With classify=true, report even dormant incoming links. The marker
// index uses the same lower_bound as the actual draw.
bool DrawContributors(TechnoClass&, bool classify = false);
int TransferConnections(TechnoClass& from,TechnoClass& to,int count);
bool ReceivePending(TechnoClass& to,TechnoClass& target);
int TakeBatch(CaptureManagerClass& sender,CaptureManagerClass& receiver,int count);
void StartDiscovery(TechnoClass& receiver);
void RememberReceiver(TechnoClass& from,TechnoClass& to,int taken);
}
