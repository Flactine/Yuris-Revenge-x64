// SPDX-License-Identifier: GPL-3.0-or-later
// Included by tracker.cpp in x64 builds only.
#include "airstrike.h"
#include "alphashp.h"
#include "anim.h"
#include "blight.h"
#include "builtype.h"
#include "game/transport_restore.h"
#include "game/extensions/selected_display.h"
#include "game/extensions/water_art.h"
#include "bullet.h"
#include "game/extensions/observation_runtime.h"
#include "bullettype.h"
#include "particle.h"
#include "capmgr.h"
#include "cell.h"
#include "spawnmgr.h"
#include "temporal.h"
#include "factory.h"
#include "house.h"
#include "swizzle.h"
#include "team.h"
#include "wave.h"
#include <map>
#include <memory_resource>
#include <unordered_map>
#include <vector>

namespace ObjectLinks {
namespace {
using Order = unsigned long long;
using Key = std::pair<std::uintptr_t, Order>;
// One callback per (target, receiver), even if several lists and ordinary
// fields refer to the same target. Map iterators survive other insert/erase.
struct Edge {
    AbstractClass* object;
    unsigned slot{};
    // Non-house lists use a reference count. A house only has building
    // rosters: low bits identify them and the upper bits flag duplicates.
    // Both variants share the same word and keep a single incoming edge.
    static constexpr unsigned DuplicateShift = 15;
    unsigned listRefs : 30 = 0;
    unsigned scalar : 1 = 0;
    unsigned cargo : 1 = 0;
};
using Incoming = std::pmr::map<Key, Edge>;

struct Receiver {
    AbstractClass* object;
    Order order;
    // List edges occupy the prefix. The suffix contains one iterator per
    // distinct scalar target, including those also present in the prefix.
    std::pmr::vector<Incoming::iterator> targets;
    Receiver* next{};
    Receiver** back{};
    unsigned lists{};
    unsigned short cargoRefs{};
    bool loading{};
    bool rebuildLists{};
    bool factoryOwned{};

    Receiver(AbstractClass* p, Order n, std::pmr::memory_resource* pool)
        : object(p), order(n), targets(pool) {}
    void Unqueue() {
        if (!back) return;
        *back = next;
        if (next) next->back = back;
        back = nullptr;
    }
    void Queue(Receiver*& head) {
        if (back) return;
        next = head;
        if (head) head->back = &next;
        head = this;
        back = &head;
    }
};

struct Registry {
    std::pmr::unsynchronized_pool_resource pool;
    std::pmr::unordered_map<const AbstractClass*, Receiver> receivers{&pool};
    Incoming incoming{&pool};
    Receiver* dirty{};
    Receiver* loading{};
    Order last{};

    Incoming::iterator Connect(Receiver& r, const void* value) {
        const Key key{reinterpret_cast<std::uintptr_t>(value), r.order};
        return incoming.try_emplace(key, Edge{r.object}).first;
    }
    void Append(Receiver& r, const void* value, unsigned roster) {
        auto it = Connect(r, value);
        auto& edge = it->second;
        const unsigned before = edge.listRefs;
        if (roster) edge.listRefs |= roster | ((before & roster) << Edge::DuplicateShift);
        else ++edge.listRefs;
        if (before) return;
        const auto slot = r.lists++;
        edge.slot = slot;
        r.targets.push_back(it);
        std::swap(r.targets[slot], r.targets.back());
    }
    void Drop(Receiver& r, const void* value, unsigned roster, unsigned count) {
        auto it = incoming.find({reinterpret_cast<std::uintptr_t>(value), r.order});
        if (it == incoming.end()) return;
        auto& edge = it->second;
        if (roster) {
            const unsigned duplicate = roster << Edge::DuplicateShift;
            if (count == 1 && (edge.listRefs & duplicate)) {
                // Only an individual edit in an already duplicated roster
                // needs a recount. RemoveAll supplies the complete run.
                r.rebuildLists = true;
                r.Queue(dirty);
                return;
            }
            edge.listRefs &= ~(roster | duplicate);
        } else {
            edge.listRefs -= count;
        }
        if (edge.listRefs) return;
        // Swap only index entries. Gameplay lists retain their exact order.
        auto& moved = r.targets[edge.slot];
        moved = r.targets[--r.lists];
        moved->second.slot = edge.slot;
        r.targets[r.lists] = r.targets.back();
        r.targets.pop_back();
        if (!edge.scalar) incoming.erase(it);
    }
    void Passenger(Incoming::iterator edge, bool boarding) {
        auto target = reinterpret_cast<const AbstractClass*>(edge->first.first);
        auto it = receivers.find(target);
        if (it == receivers.end()) return;
        auto& count = it->second.cargoRefs;
        if (boarding) ++count;
        else if (count) --count;
    }
    // Ordinary pointer writes leave list subscriptions intact. Only bulk
    // rewrites, restore and destruction retire the list prefix as well.
    void Disconnect(Receiver& r, bool lists = true) {
        while (r.targets.size() > r.lists) {
            auto it = r.targets.back();
            r.targets.pop_back();
            auto& edge = it->second;
            if (edge.cargo) Passenger(it, false);
            edge.cargo = edge.scalar = false;
            if (!edge.listRefs) incoming.erase(it);
        }
        if (lists) {
            for (auto it : r.targets) incoming.erase(it);
            r.targets.clear();
            r.lists = 0;
        }
    }
    void Flush();
};

Registry& State() {
    static Registry state;
    return state;
}

void FinishRestore(bool resolved) {
    auto& registry = State();
    // Consume the existing pending list once, after all pointer fixups.
    // Unqueue before destruction, which also unregisters the receiver.
    while (auto* r = registry.loading) {
        r->Unqueue();
        if (!resolved && r->factoryOwned) {
            // AbstractClass::Release does not destroy game objects. Roll
            // back only allocations made by the load factory, never a
            // caller's stack object or an existing in-place destination.
            auto *object = r->object;
            // A saved layer or cell registration was never made in this
            // world. Destruction must not remove a live map occupant.
            if (auto *placed = dynamic_cast<ObjectClass *>(object))
                placed->IsSubmittedToLayer = false;
            if (auto *foot = dynamic_cast<FootClass *>(object)) {
                foot->LastFlightMapCoords = CELL_NONE;
                foot->CurrentJumpjetMapCoords = CELL_NONE;
            }
            delete object;
            continue;
        }
        r->factoryOwned = false;
        r->loading = !resolved;
        r->rebuildLists = resolved;
        if (resolved) {
            if (const auto* t=dynamic_cast<const TechnoClass*>(r->object)) {
                GameExtensions::SelectedDisplay::UniqueRestoring(*t,r->order);
                if (const auto* b=dynamic_cast<const BuildingClass*>(t);b && b->IsActive && !b->IsInLimbo &&
                    GameExtensions::WaterArt::active) GameExtensions::WaterArt::Change(*b,b->Get_Cell(),false);
            }
            r->Queue(registry.dirty);
        }
    }
}
}

class Collector {
    Registry& registry;
    Receiver& r;
public:
    Collector(Registry& registry, Receiver& receiver) : registry(registry), r(receiver) {}
    void Link(const void* p, bool cargo = false) {
        if (!p) return;
        auto it = registry.Connect(r, p);
        auto& edge = it->second;
        if (!edge.scalar) {
            r.targets.push_back(it);
            edge.scalar = true;
        }
        if (cargo && !edge.cargo) {
            edge.cargo = true;
            registry.Passenger(it, true);
        }
    }
    template<class List> void Entries(const List& list) {
        if (!r.rebuildLists) return;
        for (int i = 0; i < list.Count(); ++i) {
            if (auto* entry = list[i]) registry.Append(r, entry, List::Roster);
        }
    }
};

void Link(Collector& links, const void* target) { links.Link(target); }

static AbstractClass* QueueChanged(const AbstractClass* receiver) {
    auto& registry = State();
    const auto it = registry.receivers.find(receiver);
    if (it == registry.receivers.end() || it->second.loading) return nullptr;
    it->second.Queue(registry.dirty);
    return it->second.object;
}

AbstractClass* EmbeddedChanged(const void* member, std::size_t offset) {
    // A standalone collection has no registered owner. Only use the address as a key.
    return QueueChanged(reinterpret_cast<const AbstractClass*>(reinterpret_cast<std::uintptr_t>(member) - offset));
}

bool IsPassenger(const AbstractClass* object) {
    auto& registry = State();
    if (registry.dirty) registry.Flush();
    const auto it = registry.receivers.find(object);
    return it != registry.receivers.end() && it->second.cargoRefs;
}

void EditList(const AbstractClass* receiver, const void* previous, const void* value,
    unsigned roster, unsigned removed) {
    auto& registry = State();
    const auto it = registry.receivers.find(receiver);
    if (it == registry.receivers.end()) return;
    auto& r = it->second;
    if (r.loading || r.rebuildLists) return;
    if (previous) registry.Drop(r, previous, roster, removed);
    if (value && !r.rebuildLists) registry.Append(r, value, roster);
}

unsigned BuildingRosters(const AbstractClass* receiver, const void* site) {
    auto& registry = State();
    const auto it = registry.receivers.find(receiver);
    // Direct calls outside Dispatch can precede a pending bulk refresh.
    if (it == registry.receivers.end() || it->second.rebuildLists) return ~0u;
    const auto edge = registry.incoming.find({reinterpret_cast<std::uintptr_t>(site), it->second.order});
    return edge == registry.incoming.end() ? 0 : edge->second.listRefs;
}

void ListsChanged(const AbstractClass* receiver) {
    auto& registry = State();
    const auto it = registry.receivers.find(receiver);
    if (it == registry.receivers.end() || it->second.loading) return;
    it->second.rebuildLists = true;
    it->second.Queue(registry.dirty);
}

void Registry::Flush() {
    // Coalesce successive assignments. Only receivers changed since the last
    // invalidation need visiting. Collection reads fields, never fires events.
    while (auto* r = dirty) {
        r->Unqueue();
        Disconnect(*r, r->rebuildLists);
        Collector collect(*this, *r);
        r->object->Collect_Object_Links(collect);
        r->rebuildLists = false;
    }
}

void Register(AbstractClass* receiver) {
    auto& registry = State();
    registry.receivers.try_emplace(receiver, receiver, ++registry.last, &registry.pool);
}

void Unregister(AbstractClass* receiver) {
    auto& registry = State();
    const auto it = registry.receivers.find(receiver);
    if (it == registry.receivers.end()) return;
    it->second.Unqueue();
    registry.Disconnect(it->second);
    registry.receivers.erase(it);
}

void Changed(const AbstractClass* receiver) {
    QueueChanged(receiver);
}

bool ValidateTransport() noexcept {
    // Only staged owners after swizzling. A cargo list has no independent
    // length or ownership index on disk. Validate each actual member once,
    // sharing the transient owner table with garrisons. A nested carrier
    // joins the same tree as its parent. Compress paths to bound deep loads.
    try {
        std::unordered_map<const TechnoClass*,const TechnoClass*> seats;
        auto add=[&](const TechnoClass* owner,const TechnoClass* passenger) {
            if (passenger==owner) return false;
            if (passenger->Cargo.Is_Something_Attached()) {
                for (;;) {
                    const auto it=seats.find(owner);
                    if (it==seats.end()) break;
                    const auto parent=seats.find(it->second);
                    if (parent!=seats.end()) it->second=parent->second;
                    owner=it->second;
                }
                if (owner==passenger) return false;
            }
            return seats.emplace(passenger,owner).second;
        };
        for (auto* r=State().loading;r;r=r->next) {
            if (!r->object->Is_Techno()) continue;
            const auto& host=*static_cast<TechnoClass*>(r->object);
            const auto kind=host.Fetch_RTTI();
            const auto* bunker=static_cast<const TechnoClass*>(host.BunkerLinkedItem);
            if (bunker) {
                if ((kind!=RTTI_UNIT && kind!=RTTI_BUILDING) ||
                    bunker->Fetch_RTTI()!=(kind==RTTI_UNIT ? RTTI_BUILDING : RTTI_UNIT) ||
                    bunker->BunkerLinkedItem!=&host) return false;
                const auto& site=static_cast<const BuildingClass&>(kind==RTTI_BUILDING ? host : *bunker);
                if (!site.Class || !site.Class->Bunker || site.TankBunkerState!=6) return false;
            }
            const int lift=kind==RTTI_UNIT ? static_cast<const UnitClass&>(host).LiftedUnit : -1;
            bool found=lift<0;
            const ObjectClass* member=host.Cargo.Attached_Object();
            const int count=host.Cargo.How_Many();
            if (count<0) return false;
            for (int i=0;i<count;++i) {
                if (!member || !member->Is_Foot()) return false;
                const auto* rider=static_cast<const FootClass*>(member);
                // Native aircraft slings need not populate Transporter.
                if ((rider->Transporter && rider->Transporter!=&host) ||
                    rider->BunkerLinkedItem || !add(&host,rider)) return false;
                if (lift>=0 && rider->Fetch_ID()==lift) {
                    auto* link=TargetTracker.Find_Index(lift);
                    if (!link || link->Data!=rider || found || rider->Fetch_RTTI()!=RTTI_UNIT ||
                        rider->Transporter!=&host || !rider->IsInTransport || !rider->IsInLimbo) return false;
                    found=true;
                }
                member=rider->Next;
            }
            if (member || !found) return false;
            if (kind==RTTI_BUILDING) {
                const auto& site=static_cast<const BuildingClass&>(host);
                const int n=site.Occupants.Count();
                if (!n) continue;
                if (!site.Class || n>site.Class->MaxNumberOccupants ||
                    unsigned(site.Class->MaxNumberOccupants)>BuildingTypeClass::MaxGarrisonSlots ||
                    unsigned(site.FiringOccupantIndex)>=unsigned(n)) return false;
                for (int i=0;i<n;++i) {
                    auto* member=site.Occupants[i];
                    if (!member || member->Fetch_RTTI()!=RTTI_INFANTRY || !member->IsInLimbo ||
                        member->Transporter || !add(&site,member)) return false;
                }
            }
        }
        return true;
    } catch (const std::bad_alloc&) { return false; }
}

bool Unresolved(const AbstractClass* receiver) {
    const auto& receivers = State().receivers;
    const auto it = receivers.find(receiver);
    return it != receivers.end() && it->second.loading;
}

// Type-specific OLE factories register in file order. Reassign a fresh,
// unique rank while the receiver is disconnected and before fixups publish it.
bool OrderRestoring(AbstractClass* receiver) {
    auto& registry = State();
    const auto it = registry.receivers.find(receiver);
    if (it == registry.receivers.end() || !it->second.loading || !it->second.targets.empty()) return false;
    it->second.order = ++registry.last;
    return true;
}

void Restoring(AbstractClass* receiver, bool factoryOwned) {
    auto& registry = State();
    const auto it = registry.receivers.find(receiver);
    if (it == registry.receivers.end()) return;
    auto& r = it->second;
    if (r.loading && r.back) return;
    r.Unqueue();
    registry.Disconnect(r);
    r.loading = true;
    r.factoryOwned = factoryOwned;
    r.Queue(registry.loading);
    Swizzler.FinishObjectLinks = FinishRestore;
}

bool HasIncomingShot(const BulletClass& target)
{
    auto& registry=State();
    registry.Flush();
    const auto key=reinterpret_cast<std::uintptr_t>(static_cast<const AbstractClass*>(&target));
    // Inspect just this round's subscribers. Unrelated links (e.g. a
    // projectile used as an animation owner) do not reserve the target.
    for (auto it=registry.incoming.lower_bound({key,0});
         it!=registry.incoming.end() && it->first.first==key;++it) {
        auto* o=it->second.object;
        if (!o || o->Fetch_RTTI()!=RTTI_BULLET) continue;
        auto* shot=static_cast<BulletClass*>(o);
        if (shot->IsActive && !shot->IsInLimbo && shot->TarCom==&target) return true;
    }
    return false;
}

void RedirectIncoming(TechnoClass& victim,BulletClass& flare)
{
    auto& registry=State();
    const auto key=reinterpret_cast<std::uintptr_t>(static_cast<AbstractClass*>(&victim));
    const Order cutoff=registry.last;
    Order cursor=0;
    // Only subscriptions to this victim. Assignment invalidates the current
    // edge; restart at the next registration, never walk the bullet array.
    for (;;) {
        registry.Flush();
        const auto it=registry.incoming.upper_bound({key,cursor});
        if (it==registry.incoming.end() || it->first.first!=key || it->first.second>cutoff) break;
        cursor=it->first.second;
        auto* obj=it->second.object;
        if (obj->Fetch_RTTI()!=RTTI_BULLET) continue;
        auto* b=static_cast<BulletClass*>(obj);
        auto* source=b->Firing_Unit();
        if (b!=&flare && b->TarCom==&victim && source && source->House &&
            victim.House && !source->House->Is_Ally(victim.House)) b->Assign_Target(&flare);
    }
}

// A destroyed wall loses its attackers. The cell itself remains a valid
// destination, so do not dispatch a general detach to every subscriber.
static void WallRemoved(const CellClass& cell) {
    auto& registry=State();
    const auto* target=static_cast<const AbstractClass*>(&cell);
    const auto key=reinterpret_cast<std::uintptr_t>(target);
    Order cursor=registry.last;
    while (cursor && cell.Overlay==OVERLAY_NONE) {
        registry.Flush();
        auto it=registry.incoming.upper_bound({key,cursor});
        if (it==registry.incoming.begin() || (--it)->first.first!=key) break;
        const Order order=it->first.second;
        cursor=order-1;
        auto* receiver=it->second.object;
        if (receiver->RTTI==RTTI_TEAM) {
            auto* team=static_cast<TeamClass*>(receiver);
            if (team->MissionTarget==target) team->MissionTarget=nullptr;
            if (team->Target==target) team->Target=nullptr;
            continue;
        }
        if (!receiver->Is_Techno()) continue;
        auto* actor=static_cast<TechnoClass*>(receiver);
        // Restoring an interrupted order can invalidate the receiver or rebuild the wall.
        const auto current=[&] {
            auto found=registry.receivers.find(receiver);
            return found!=registry.receivers.end() && found->second.order==order && cell.Overlay==OVERLAY_NONE;
        };
        if (actor->SuspendedTarCom==target) actor->SuspendedTarCom=nullptr;
        if (auto* manager=actor->SpawnManager) {
            if (manager->NewTarget==target) {
                manager->NewTarget=nullptr;
                YR_LINKS_CHANGED(actor);
            }
            if (manager->Target==target) {
                manager->UnlinkPointer(manager->Target);
                if (!current()) continue;
            }
        }
        if (actor->TarCom!=target) continue;
        actor->Restore_Mission();
        if (!current()) continue;
        if (actor->RTTI==RTTI_AIRCRAFT && actor->CurrentMission==MISSION_PATROL) {
            actor->Status=0;
            static_cast<AircraftClass*>(actor)->IsLockedStraight=false;
        }
        if (actor->TarCom==target) actor->Assign_Target(nullptr);
    }
}

unsigned Dispatch(const AbstractClass* target, bool all) {
    auto& registry = State();
    const auto cutoff = registry.last;
    const auto strike = target->Is_Techno()
        ? reinterpret_cast<std::uintptr_t>(static_cast<const TechnoClass*>(target)->Airstrike) : 0;
    // Particles already carry a swizzled parent pointer. Rebuilding every
    // sibling edge for each death would make a particle burst quadratic.
    const auto* parent = target->RTTI == RTTI_PARTICLE
        ? static_cast<const ParticleClass*>(target)->System : nullptr;
    Order cursor = 0;
    unsigned calls = 0;
    // Merge only matching subscriptions in registration order. Callbacks
    // may retire another receiver, mutate links, or nest another dispatch.
    for (;;) {
        registry.Flush();
        if (!parent && registry.incoming.empty()) break;
        AbstractClass* next = nullptr;
        Order order = cutoff;
        auto consider = [&](std::uintptr_t key) {
            auto it = registry.incoming.upper_bound({key, cursor});
            if (it != registry.incoming.end() && it->first.first == key && it->first.second <= order) {
                next = it->second.object;
                order = it->first.second;
            }
        };
        consider(reinterpret_cast<std::uintptr_t>(target));
        if (strike) consider(strike);
        if (parent) {
            const auto it = registry.receivers.find(parent);
            if (it != registry.receivers.end() && !it->second.loading &&
                it->second.order > cursor && it->second.order <= order) {
                next = it->second.object;
                order = it->second.order;
            }
        }
        if (!next) break;
        cursor = order;
        // House rosters survive temporary hiding. ToCapture, an ordinary
        // reference, still receives temporary invalidation.
        if (!all && next->RTTI == RTTI_HOUSE && static_cast<HouseClass*>(next)->ToCapture != target)
            continue;
        ++calls;
        next->Detach(target, all);
    }
    return calls;
}
} // namespace ObjectLinks

using ObjectLinks::Collector;

void ObjectClass::Collect_Object_Links(Collector& links) const
{
    links.Link(Next);
}

void AnimClass::Collect_Object_Links(Collector& links) const
{
    ObjectClass::Collect_Object_Links(links);
    links.Link(OwnerObject);
    links.Link(AttachedBullet);
    links.Link(AnimationInvoker);
    links.Link(ParentBuilding);
}

void AlphaShapeClass::Collect_Object_Links(Collector& links) const
{
    links.Link(Owner);
}

void BuildingLightClass::Collect_Object_Links(Collector& links) const
{
    ObjectClass::Collect_Object_Links(links);
    links.Link(Target);
    links.Link(Owner);
}

void WaveClass::Collect_Object_Links(Collector& links) const
{
    ObjectClass::Collect_Object_Links(links);
    links.Link(Target);
    links.Link(Source);
}

void BulletClass::Collect_Object_Links(Collector& links) const
{
    ObjectClass::Collect_Object_Links(links);
    links.Link(Payback);
    links.Link(TarCom);
}

void FactoryClass::Collect_Object_Links(Collector& links) const
{
    links.Link(Object);
}

void FootClass::Collect_Object_Links(Collector& links) const
{
    TechnoClass::Collect_Object_Links(links);
    links.Link(NavCom);
    links.Link(SuspendedNavCom);
    links.Link(HeldSpeedDestination);
    links.Link(HeldSpeedTarget);
    links.Link(AITaskTarget);
    links.Link(AISupportTarget);links.Link(AISupportDestination);links.Link(AIDeployNext);
    links.Link(MegaDestination);
    links.Link(MegaTarget);
    links.Link(Member);
    links.Link(ParasiteEatingMe);
    links.Entries(RouteQueue);
    links.Entries(NavQueue);
    if (ParasiteEatingMe) links.Link(this);
}

void AircraftClass::Collect_Object_Links(Collector& links) const
{
    FootClass::Collect_Object_Links(links);
    links.Link(DockNowHeadingTo);
}

void UnitClass::Collect_Object_Links(Collector& links) const
{
    FootClass::Collect_Object_Links(links);
    links.Link(FollowingMe);
}

void HouseClass::Collect_Object_Links(Collector& links) const
{
    links.Link(AIPredictedThreat);
    links.Link(AIAttacker);
    links.Link(AIVictim);
    links.Link(ToCapture);
    links.Entries(ConYards);
    links.Entries(Buildings);
    links.Entries(UnitRepairStations);
    links.Entries(Grinders);
    links.Entries(Absorbers);
    links.Entries(Bunkers);
    links.Entries(Occupiables);
    links.Entries(CloningVats);
    links.Entries(SecretLabs);
    links.Entries(PsychicDetectionBuildings);
    links.Entries(FactoryPlants);
}

void TeamClass::Collect_Object_Links(Collector& links) const
{
    links.Link(Member);
    links.Link(ClosestMember);
    links.Link(Target);
    links.Link(Zone);
    links.Link(MissionTarget);
    links.Link(RaidObjective);
    links.Link(AISupportTarget);links.Link(AISupportMission);links.Link(AISupportThreat);
    links.Link(UnusedPtr1);
}

void TechnoClass::Collect_Object_Links(Collector& links) const
{
    RadioClass::Collect_Object_Links(links);
    links.Link(Transporter);
    links.Link(DrainTarget);
    links.Link(DrainingMe);
    links.Link(ArchivedTarget);
    links.Link(DirectRockerLinkedUnit);
    links.Link(LocomotorTarget);
    links.Link(LocomotorSource);
    links.Link(TarCom);
    links.Link(SuspendedTarCom);
    links.Link(MindControlledBy);
    links.Link(SpawnOwner);
    links.Link(BunkerLinkedItem);
    links.Link(BeingManipulatedBy);
    links.Link(QueueUpToEnter);
    links.Link(Wave);
    links.Link(MobileLight);
    links.Entries(CurrentTargets);
    links.Entries(AttackedTargets);
    for (auto* p : link_ParticleSystems) links.Link(p);
    if (Cargo.Is_Something_Attached()) {
        auto* passenger = Cargo.Attached_Object();
        for (int count = Cargo.How_Many(); passenger && count > 0; --count) {
            links.Link(passenger, true);
            auto* next = passenger->Next;
            passenger = next && next->Is_Foot() ? static_cast<FootClass*>(next) : nullptr;
        }
    }
    if (CaptureManager) {
        const auto& nodes = CaptureManager->ControlNodes;
        for (int i = 0; i < nodes.Count(); ++i)
            if (auto* node = nodes[i]) links.Link(node->Unit);
    }
    if (SpawnManager) {
        links.Link(SpawnManager->Owner);
        links.Link(SpawnManager->Target);
        links.Link(SpawnManager->NewTarget);
        const auto& nodes = SpawnManager->SpawnedNodes;
        for (int i = 0; i < nodes.Count(); ++i)
            if (auto* node = nodes[i]) links.Link(node->Unit);
    }
    if (TemporalImUsing) {
        links.Link(TemporalImUsing->Owner);
        links.Link(TemporalImUsing->Target);
    }
    if (Airstrike) {
        links.Link(Airstrike);
        if (Airstrike->Owner == this && Airstrike->Target) links.Link(Airstrike->Target);
    }
    if (Effects.Head) Effects.CollectSources(links);
}

void BuildingClass::Collect_Object_Links(Collector& links) const
{
    TechnoClass::Collect_Object_Links(links);
    links.Link(SecondaryRally);
    links.Link(WhomToRepay);
    links.Link(AnimToTrack);
    links.Link(PrismSupportTarget);
    links.Link(BuildingLight);
    links.Entries(Overpowerers);
    links.Entries(Occupants);
    links.Link(Prism.Root);
}

void ParticleSystemClass::Collect_Object_Links(Collector& links) const
{
    ObjectClass::Collect_Object_Links(links);
    links.Link(Source);
    links.Link(Target);
}

void RadioClass::Collect_Object_Links(Collector& links) const
{
    MissionClass::Collect_Object_Links(links);
    for (int i = 0; i < RadioLinkCount(); ++i) links.Link(RadioLinks[i]);
}
