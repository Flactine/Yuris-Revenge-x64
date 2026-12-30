// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/hull_events.h"

namespace HullEventChecks {
using Events=YR::ECS::HullEvents;
using Severity=YR::ECS::HullDamage::Severity;
using Result=Events::Result;
struct Target {
    static constexpr char Yellow='y',YellowAny='Y',Red='r',RedAny='R';
    static constexpr char First='f',FirstAny='F',Attacked='a',AttackedBy='b';
    enum class Change { None, Repair, Transfer, Untag, Disarm, Remove, Kill, Delay, Recapture };
    int hp=49,maximum=100,owner=1,attacker=2,killer=3,credit=0,awarded=0,actor=0;
    bool active=true,tag=true,settled=false,provoke=true;
    int watches=0;
    char at=0;
    Change change=Change::None;
    std::string trace;
    bool Active() const {return active;}
    bool Tagged() const {return tag;}
    bool Sourced() const {return attacker!=0;}
    bool Settled() const {return settled;}
    int Health() const {return hp;}
    bool WasFull(int before) const {return maximum==before;}
    void Watch() {++watches;}
    bool Refresh() const {return active;}
    int* Actor() {return attacker ? (attacker==2 ? &original : &other) : nullptr;}
    int* Killer() {return killer ? &killer : nullptr;}
    int original=2,other=4;
    bool Provokes() {trace+='?';return provoke;}
    void Record(char event) {
        trace+=event;
        if (at!=event) return;
        switch (change) {
        case Change::Repair: hp=maximum;break;
        case Change::Transfer: owner=4;break;
        case Change::Untag: tag=false;break;
        case Change::Disarm: attacker=0;break;
        case Change::Remove: active=false;break;
        case Change::Kill: hp=0;break;
        case Change::Delay: hp=1;settled=true;break;
        case Change::Recapture: attacker=4;break;
        default: break;
        }
    }
    bool Credit(int) {credit=owner;Record('c');return active;}
    void Spring(char event,bool withSource) {
        if (!active || !tag || (withSource && !attacker)) trace+='!';
        if (withSource) trace+='+';
        Record(event);
    }
    void DamageEvent(Events::Ares event,int* house) {
        if (!active || !tag) trace+='!';
        if (event==Events::Ares::DamageBy) Record('4');
        if (event==Events::Ares::DamageAny) {actor=house ? *house : 0;Record('3');}
        if (event==Events::Ares::DestroyedBy) {awarded=*house;Record('5');}
    }
    void Death() {settled=true;Record('k');}
    void Detach() {Record('d');}
    void Redraw() {Record('m');}
    Result Run(int before=100,Severity severity=Severity::Half) {
        return Events::Resolve(*this,before,severity);
    }
};
}

static void CheckHullEvents()
{
    using namespace HullEventChecks;
    using Change=Target::Change;
    Target t;
    Check(t.Run()==Result::Survived && t.trace=="cyYfF+F43?+a+bm" && t.watches==1,
        "E8 yellow followed by first damage, Ares pair and sourced attack pair");
    t={};t.hp=10;
    Check(t.Run(70,Severity::Major)==Result::Survived && t.trace=="crR43?+a+bm",
        "E8 red hit on wounded target omits first damage");
    t={};t.attacker=0;
    Check(t.Run()==Result::Survived && t.trace=="cYF3m",
        "E8 source-free hit only raises unrestricted events");
    t={};t.tag=false;
    Check(t.Run()==Result::Survived && t.trace=="cm" && !t.watches,
        "E8 ordinary untagged survivor needs no trigger identity lookups");
    t={};t.provoke=false;
    Check(t.Run()==Result::Survived && t.trace=="cyYfF+F43?m",
        "E8 suppressed attack still raises health and damage events");
    t={};t.at='y';t.change=Change::Repair;
    Check(t.Run()==Result::Survived && t.trace=="cyY?+a+bm",
        "E8 full repair in yellow cancels first damage and effective damage pair");
    t={};t.at='y';t.change=Change::Transfer;
    Check(t.Run()==Result::Survived && t.credit==1 && t.owner==4 && t.trace=="cyYfF+F43?+a+bm",
        "E8 initial credit precedes transfer, remaining events follow the live object");
    t={};t.at='F';t.change=Change::Untag;
    Check(t.Run()==Result::Survived && t.trace=="cyYfFm",
        "E8 consumed tag stops subsequent signals without losing redraw");
    t={};t.at='f';t.change=Change::Disarm;
    Check(t.Run()==Result::Survived && t.trace=="cyYfF3m",
        "E8 removed attacker suppresses the sourced repeat and specific events");
    t={};t.at='a';t.change=Change::Disarm;
    Check(t.Run()==Result::Survived && t.trace=="cyYfF+F43?+am",
        "E8 losing attacker in attacked skips attacked-by");
    t={};t.at='y';t.change=Change::Remove;
    Check(t.Run()==Result::Removed && t.trace=="cy","E8 replacement during threshold ends notification");
    t={};t.at='4';t.change=Change::Kill;
    Check(t.Run()==Result::Removed && t.trace=="cyYfF+F4",
        "E8 nested kill from 84 prevents 83, duplicate settlement and redraw");
    t={};t.at='a';t.change=Change::Delay;
    Check(t.Run()==Result::Removed && t.trace=="cyYfF+F43?+a",
        "E8 nested delayed death at one HP aborts attacked-by");
    t={};t.at='c';t.change=Change::Delay;
    Check(t.Run()==Result::Removed && t.trace=="c" && !t.watches,
        "E8 nested delayed death in hit credit aborts before tags");
    t={};t.hp=0;
    Check(t.Run(100,Severity::Major)==Result::Destroyed && t.trace=="crRfF+F435kdm" &&
        t.actor==2 && t.awarded==3,"E8 85 uses explicit killer before settlement and detach");
    t={};t.hp=0;t.killer=0;t.at='4';t.change=Change::Recapture;
    Check(t.Run(40,Severity::Major)==Result::Destroyed && t.actor==2 && t.awarded==2 && t.attacker==4,
        "E8 Ares damage pair retains attacker house through capture");
    t={};t.hp=0;t.killer=0;t.at='4';t.change=Change::Disarm;
    Check(t.Run(40,Severity::Major)==Result::Destroyed && t.awarded==2 && t.trace=="crR435kdm",
        "E8 loss of attacker preserves the Ares house payload");
    t={};t.hp=0;t.attacker=0;t.killer=0;
    Check(t.Run(40,Severity::Major)==Result::Destroyed && t.trace=="cR3kdm",
        "E8 anonymous fatal hit has no destroyed-by event");
    t={};t.hp=0;t.at='3';t.change=Change::Repair;
    Check(t.Run(40,Severity::Major)==Result::Survived && t.trace=="crR43?+a+bm" && !t.settled,
        "E8 Ares repair rescues lethal hit before 85");
    t={};t.hp=0;t.at='5';t.change=Change::Repair;
    Check(t.Run(40,Severity::Major)==Result::Survived && t.trace=="crR435?+a+bm" && !t.settled,
        "E8 85 can still prevent death by restoring health");
    t={};t.hp=0;t.settled=true;t.tag=false;
    Check(t.Run(1,Severity::Light)==Result::Destroyed && t.trace=="cdm",
        "E8 final hit on delayed casualty detaches without settling twice");
    t={};t.hp=0;t.tag=false;t.at='k';t.change=Change::Remove;
    Check(t.Run(1,Severity::Light)==Result::Removed && t.trace=="ck",
        "E8 replacement during death credit is never detached");
    t={};t.hp=0;t.tag=false;t.at='d';t.change=Change::Remove;
    Check(t.Run(1,Severity::Light)==Result::Removed && t.trace=="ckd",
        "E8 detach can invalidate the final redraw and outer notifications");
}

static void CheckNativeHullEvents()
{
    HouseTypeClass blue("E8_BLUE"),red("E8_RED");
    HouseClass owner(&blue),enemy(&red);
    UnitTypeClass type("E8_VEH");
    type.MaxStrength=type.Cost=100;
    type.DontScore=false;
    WarheadTypeClass wh("E8_HIT");
    struct Vehicle final : UnitClass {
        int nested=0,detaches=0,transfers=0,requests=0;
        ResultType Take_Damage(int& damage,int distance,const WarheadTypeClass* warhead,TechnoClass* source,
                               bool forced,bool noCrew,HouseClass* killer) override {
            ++nested;
            return ObjectClass::Take_Damage(damage,distance,warhead,source,forced,noCrew,killer);
        }
        bool Captured(HouseClass* receiver,bool) override {
            ++requests;
            if (receiver==House) return false;
            ++transfers;
            Set_Owner(receiver);
            return true;
        }
        void Detach_All(bool) override {++detaches;}
        ~Vehicle() override {
            Tag=nullptr;
            Class=nullptr;
            House=nullptr;
            IsInLimbo=true;
            IsDown=false;
        }
    } shooter,victim;
    shooter.Class=victim.Class=&type;
    shooter.Set_Owner(&owner);
    victim.Set_Owner(&enemy);
    shooter.IsActive=victim.IsActive=true;
    shooter.Strength=victim.Strength=100;
    victim.IsInLimbo=false;
    victim.IsDown=true;

    CCINIClass ini;
    char row[96]{};
    sprintf_s(row,"%d,Hull,E8HIT",int(PERSISTENT));
    ini.Put_String("Tags","E8TAG",row);
    ini.Put_String("Triggers","E8HIT","E8_RED,<none>,Hull,0,1,1,1,0");
    sprintf_s(row,"1,84,0,%d",int(blue.House));
    ini.Put_String("Events","E8HIT",row);
    sprintf_s(row,"1,14,11,%d,0,0,0,0,A",int(blue.House));
    ini.Put_String("Actions","E8HIT",row);
    TagTypeClass definition("E8TAG");
    const bool loaded=definition.Read_INI(ini) && definition.FirstTrigger &&
        definition.FirstTrigger->Read_INI(ini) && definition.FirstTrigger->FirstEvent &&
        definition.FirstTrigger->FirstAction;
    Check(loaded,"E8 native damage map loads a repeating Ares house trigger");
    if (!loaded) return;
    definition.FirstTrigger->House=&red;
    TagClass tag(&definition);
    auto* trigger=tag.Trigger;
    trigger->IsEnabled=true;
    victim.Tag=&tag;
    int damage=10;
    auto result=victim.ObjectClass::Take_Damage(damage,0,&wh,&shooter,true,true,nullptr);
    Check(result==RESULT_LIGHT && victim.Strength==90 && victim.House==&owner &&
        victim.transfers==1 && !victim.detaches && !victim.DestructionSettled,
        "E8 native event 84 and action 14 transfer the target once during a hit");

    victim.Set_Owner(&enemy);
    auto* event=definition.FirstTrigger->FirstEvent;
    event->Event=TEventType(83);
    auto* action=definition.FirstTrigger->FirstAction;
    action->Action=TActionType(32);
    const int losses=enemy.UnitsLost,score=owner.PointTotal;
    damage=10;
    result=victim.ObjectClass::Take_Damage(damage,0,&wh,&shooter,true,true,nullptr);
    Check(result==RESULT_ALREADY_DESTROYED && victim.Strength==0 && victim.DestructionSettled &&
        victim.nested==1 && victim.detaches==1 && enemy.UnitsLost==losses+1 && owner.PointTotal==score,
        "E8 native event 83 and action 32 keep the nested death, detach and loss exactly once");
    victim.Tag=nullptr;
    // A true capture loss runs the vehicle prefix, but a lethal map action
    // inside it has its own death claim. Do not finish the original loss.
    event->Event=TEVENT_DESTROYED_ANY;
    trigger->Flag_Event_Untripped(0);
    Vehicle captured;
    captured.Class=&type;
    captured.Set_Owner(&enemy);
    captured.Strength=30;
    captured.IsActive=captured.IsDown=true;
    captured.IsInLimbo=false;
    captured.Tag=&tag;
    const int beforeCapture=enemy.UnitsLost;
    {
        YR::Common::Combat::Engine::CaptureLoss pending(captured);
        captured.RegisterDestruction(nullptr);
    }
    Check(captured.DestructionSettled && captured.Strength==0 && captured.nested==1 &&
        captured.detaches==1 && enemy.UnitsLost==beforeCapture+1,
        "E8 native capture prefix and action 32 do not count the killed subject twice");
    captured.Tag=nullptr;

    // A persistent destroyed-any trigger can capture its own subject before
    // the original transfer has changed House. Exercise the real capture path,
    // including both families of counters. Another unit of that type stays.
    {
        CellClass tile;
        const int length = Map.Array.Length();
        if (!length) Map.Array.Resize(1);
        auto* saved = length ? Map.Array[0] : nullptr;
        Map.Array[0] = &tile;
        tile.CellID = Cell(0, 0);
        LifetimeChecks::TransferUnit stay, move;
        const auto key = YR::Common::TypeKey::From(type);
        const int cost = enemy.TotalOwnedVehicleCost;
        const int oldLoss = enemy.UnitsLost;
        for (auto* unit : {&stay, &move}) {
            unit->Class = &type;
            unit->Set_Owner(&enemy);
            unit->Strength = 100;
            unit->IsActive = unit->IsDown = true;
            unit->LastAdjacencyCell = Cell(0, 0);
            enemy.Tracking_Add(unit);
            unit->IsInLimbo = false;
            enemy.Tracking_Active_Add(unit, false);
        }
        const auto singleCost = type.Cost_Of(&enemy);
        action->Action = TActionType(14);
        action->Data.Value = blue.House;
        trigger->Flag_Event_Untripped(0);
        move.Tag = &tag;
        using namespace YR::Common;
        Engine::Transition start(Phase::Initializing);
        start.Begin(GAME_NORMAL);
        start.Commit();
        LifetimeChecks::count = 0;
        LifetimeChecks::valid = true;
        const bool watching = ObserveObjects(1, LifetimeChecks::Record);
        // A wrapping request and the map action name the same destination.
        // Only the action that actually transferred the unit owns the notice.
        Engine::OwnerTransfer request(move, &owner, OwnerReason::Dependent);
        const bool outer = move.Captured(&owner, false);
        move.Tag = nullptr;
        const auto& notice = LifetimeChecks::events[0];
        Check(watching && LifetimeChecks::valid && LifetimeChecks::count == 1 &&
            notice.event == ObjectEvent::OwnerChanged && notice.ownership == OwnerReason::Capture &&
            notice.subject.id == move.Fetch_ID() && notice.previousOwnerId == enemy.Fetch_ID() &&
            notice.ownerId == owner.Fetch_ID(),
            "E10 nested map capture publishes exactly one committed ownership change");
        request.Commit();
        Check(StopObservingObjects(1, LifetimeChecks::Record) && LifetimeChecks::count == 1,
            "E10 superseded wrapper cannot publish a second notice for the same handoff");
        Engine::Retire();
        Check(!outer && move.House == &owner && enemy.UnitsLost == oldLoss + 1 &&
            YR::Common::Owned(enemy, key) == 1 && YR::Common::Owned(owner, key) == 1,
            "E10 nested map action 14 completes exactly one ownership handoff");
        Check(YR::Common::Active(enemy, key) == 1 && YR::Common::Active(owner, key) == 1 &&
            enemy.TotalOwnedVehicleCost == cost + singleCost,
            "E10 nested capture leaves the remaining active unit and its cost with the old house");
        for (auto* unit : {&stay, &move}) {
            unit->House->Tracking_Active_Remove(unit, false);
            unit->House->Tracking_Remove(unit);
            unit->IsInLimbo = true;
            unit->IsDown = false;
            unit->Class = nullptr;
            unit->House = nullptr;
        }
        Check(!YR::Common::Active(enemy, key) && !YR::Common::Active(owner, key) &&
            enemy.TotalOwnedVehicleCost == cost, "E10 normal exits after nested capture return counts to zero");
        Map.Array[0] = saved;
        if (!length) Map.Array.Resize(0);
    }

    // Action 14 captures the shooter attached to the same trigger. The
    // pre-death house keeps its points while the new owner receives no XP.
    action->Action=TActionType(14);
    action->Data.Value=red.House;
    trigger->Flag_Event_Untripped(0);
    Vehicle casualty;
    casualty.Class=&type;
    casualty.Set_Owner(&enemy);
    casualty.Strength=0;
    casualty.IsActive=true;
    casualty.Tag=shooter.Tag=&tag;
    shooter.IsInLimbo=false;
    shooter.IsDown=true;
    const int beforeScore=owner.PointTotal,otherScore=enemy.PointTotal;
    const auto experience=shooter.Veterancy.Experience;
    const int beforeLoss=enemy.UnitsLost;
    casualty.RegisterDestruction(&shooter);
    // Persistent native conditions can stay latched through subsequent
    // signals. Distinguish requests in that sequence from an actual capture.
    const int requests=shooter.requests;
    Check(casualty.DestructionSettled && shooter.transfers==1 && shooter.House==&enemy &&
        owner.PointTotal==beforeScore+100 && enemy.PointTotal==otherScore &&
        enemy.UnitsLost==beforeLoss+1 && shooter.Veterancy.Experience==experience,
        "E8 native vehicle destruction preserves house score when action 14 captures the shooter");
    casualty.RegisterDestruction(&shooter);
    casualty.Record_The_Kill(&owner);
    Check(requests>0 && shooter.requests==requests && shooter.transfers==1 &&
        owner.PointTotal==beforeScore+100 && enemy.UnitsLost==beforeLoss+1,
        "E8 duplicate native death cannot replay map capture, loss or points");
    casualty.Tag=nullptr;
    // Ares 84 is earlier than RegisterDestruction. Capturing the attacker
    // there must not give the shot to the new owner or erase its old house.
    event->Event=TEventType(84);
    trigger->Flag_Event_Untripped(0);
    Vehicle early;
    early.Class=&type;
    early.Set_Owner(&enemy);
    early.Strength=100;
    early.IsActive=early.IsDown=true;
    early.IsInLimbo=false;
    early.Tag=&tag;
    shooter.Set_Owner(&owner);
    const int previous=owner.PointTotal,opposing=enemy.PointTotal,transfers=shooter.transfers;
    damage=100;
    result=early.ObjectClass::Take_Damage(damage,0,&wh,&shooter,true,true,nullptr);
    Check(result==RESULT_DESTROYED && early.DestructionSettled && early.detaches==1 &&
        shooter.transfers==transfers+1 && shooter.House==&enemy,
        "E8 lethal event 84 changes shooter ownership before death registration");
    Check(owner.PointTotal==previous+100 && enemy.PointTotal==opposing && shooter.Veterancy.Experience==experience,
        "E8 hostile shot retains original house credit when the lethal damage tag captures the attacker");
    early.Tag=shooter.Tag=nullptr;
    tag.Unlink(trigger);
    delete trigger;
}
