// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "battle_view.h"
#include "common_object.h"
#include "ecs/foreground_view.h"
#include "ecs/parallel.h"
#include "ecs/visible_draw.h"
#include "ecs/render_motion.h"
#include "view_cull.h"
#include "building.h"
#include "scenario.h"
#include "tactical.h"
#include "_tactica.h"
#include <optional>

extern Rect TacticalDimensions;

namespace YR::Display {

// Borrowed only across one synchronous tile draw. Visibility of an
// overhanging building is decided by its clipped art, not its center.
struct SiteDrawIdentity {
    const BuildingTypeClass* type;
    Coord origin;
    MissionType mission;
    BStateType mode;
    bool placed, down, limbo, fog;

    explicit SiteDrawIdentity(const BuildingClass& site) noexcept
        : type(site.Class), origin(site.PositionCoord), mission(site.CurrentMission), mode(site.BState),
          placed(site.ActuallyPlacedOnMap), down(site.IsDown), limbo(site.IsInLimbo), fog(site.IsFogged) {}

    bool Current(const BuildingClass& site, ECS::BattleView view) const noexcept
    {
        return type && site.Class == type && origin == site.PositionCoord && mission == site.CurrentMission &&
            mode == site.BState && placed == site.ActuallyPlacedOnMap && down == site.IsDown &&
            limbo == site.IsInLimbo && fog == site.IsFogged && !ECS::HiddenBuilding(fog, true, view);
    }
};

// This lease is local to a native draw on the simulation thread. Its
// borrowed subject is used only to check a callback return. The queue
// sees only the ActorDraw value, and never retains the scope itself.
class RenderActorScope final {
    static inline thread_local const RenderActorScope* active{};
    const RenderActorScope* previous = active;
    const ECS::ActorDraw* priorPass = ECS::activeActorDraw;
    const TechnoClass* subject;
    const SiteDrawIdentity* ground;
    const bool* occurrence; // synchronous world slot, never part of a submitted command
    ECS::ActorFrame frame{};
    ECS::ActorDraw draw{};
    ECS::ActorIdentity identity{};
    std::uint64_t sequence{};
    int live{}, id{};
    unsigned layer{};
    bool visible{}, rejected{};

    static int Owner(const TechnoClass& actor) noexcept
    { return actor.House ? int(actor.House->HeapID) : -1; }

public:
    // A camera entered from an actor callback must not borrow the caller's
    // subject or pass, even if its own subject has no visible ordinal.
    class Pause final {
        const RenderActorScope* previous = active;
        ECS::ActorPassScope reset{nullptr, ECS::ActorPass::None};
    public:
        Pause() noexcept { active = nullptr; }
        ~Pause() { active = previous; }
        Pause(const Pause&) = delete;
    };
    RenderActorScope(const TechnoClass& actor, ECS::ActorPass pass, ECS::VisibleDrawRecord* record,
        const SiteDrawIdentity* site = nullptr, const bool* liveSlot = nullptr) noexcept
        : subject(&actor), ground(site), occurrence(liveSlot)
    {
        active = nullptr;
        ECS::activeActorDraw = nullptr;
        const bool resume = record && record->actor.registration;
        // Projection storage is optional. A registered actor still has a
        // callback lifetime when the view is nested or its slots are full.
        // The foreground ordinal was captured from this same native
        // layer. With no slot or registration change it already certifies
        // the object. Avoid a second registry lookup per visible unit.
        const bool reuse = resume && record->layerRevision == displayLayerRevision &&
            record->Identity(TargetTracker, actor.ID, int(actor.RTTI)) &&
            Common::Detail::phase == Common::Phase::Running;
        const auto ref = reuse ? Common::TechnoRef{Common::Detail::current.generation,
            actor.ID, actor.RTTI, record->actor.registration} : Common::Reference(actor);
        if (!ref.registration || !ref.generation || !TacticalMap) {
            rejected = resume;
            return;
        }
        const auto view = CurrentBattleView();
        const int tick = ::Frame;
        const int owner = Owner(actor);
        const int x = TacticalMap->TacPixelX, y = TacticalMap->TacPixelY;
        const int w = TacticalDimensions.Width, h = TacticalDimensions.Height;
        layer = displayLayerRevision;
        if (record) {
            if (record->id != ref.id || record->kind != int(ref.kind) ||
                record->viewer != view || !record->Camera(x, y, w, h, layer) ||
                (resume && !record->actor.Matches(ref.generation, ref.registration, tick, owner))) {
                rejected = resume;
                return;
            }
        }
        visible = record || pass == ECS::ActorPass::Underlay || pass == ECS::ActorPass::Status;
        id = ref.id;
        identity = {ref.generation, ref.registration, tick, owner};
        if (record && !resume) record->actor = identity;
        sequence = TargetTracker.RegistrationSequence();
        live = TargetTracker.Count();
        frame = {view, ref.generation, tick, x, y, w, h};
        draw = {&frame, pass};
        if (auto* motion = ECS::RenderMotion::active; motion && liveSlot && record && !site &&
            actor.House == PlayerPtr && (ref.kind == RTTI_UNIT || ref.kind == RTTI_INFANTRY ||
            ref.kind == RTTI_AIRCRAFT))
            draw.motion = motion->Offer(*record, pass);
        active = this;
        // A retained tile belongs to the terrain stream, not to this
        // tick's transient actor suffix. Do not inherit an outer marker.
        if (!ground) ECS::activeActorDraw = &draw;
    }
    ~RenderActorScope() { active = previous; ECS::activeActorDraw = priorPass; }
    RenderActorScope(const RenderActorScope&) = delete;
    bool Accepted() const noexcept { return !rejected; }
    void Remember(ECS::UnprojectedMarkers& markers, int layerIndex, int slot) const noexcept
    { markers.Remember(layerIndex, slot, identity.registration, identity.owner); }
    bool Matches(const ECS::UnprojectedMarkers::Stamp& original) const noexcept
    { return identity.registration == original.registration && identity.owner == original.owner; }
    bool Matches(const ECS::ReorderedMarkers& original) const noexcept
    { return original.Contains(identity.registration, identity.owner); }
    static bool Bound(const TechnoClass* actor) noexcept { return active && active->subject == actor; }

    // Temporary native fields (indexed surface and unloading art) need
    // restoring even on a camera/owner change, never on a replacement.
    static bool SameRegistration(const TechnoClass* actor) noexcept
    {
        const auto* lease = active;
        return !lease || lease->subject != actor ||
            (Common::Detail::phase == Common::Phase::Running &&
             Common::Detail::current.generation == lease->frame.generation &&
             lease->identity.Registered(TargetTracker, lease->id, actor, lease->sequence, lease->live));
    }

    static bool Current(const ObjectClass* object) noexcept
    {
        const auto* lease = active;
        if (!lease || lease->subject != object) return true;
        const auto* actor = lease->subject;
        const auto& source = lease->frame;
        // Retirements, layer changes and same-address reuse are checked
        // before the first access to the borrowed subject.
        // An unrelated insert/swap does not revoke the current row.
        // Outside the live walk we can only trust an unchanged revision.
        if (::Frame != source.tick ||
            (lease->occurrence ? !*lease->occurrence : lease->layer != displayLayerRevision) ||
            !SameRegistration(actor) ||
            !TacticalMap || CurrentBattleView() != source.view ||
            TacticalMap->TacPixelX != source.cameraX || TacticalMap->TacPixelY != source.cameraY ||
            TacticalDimensions.Width != source.width || TacticalDimensions.Height != source.height)
            return false;
        if (actor->ID != lease->id || Owner(*actor) != lease->identity.owner) return false;
        if (lease->ground) return actor->RTTI == RTTI_BUILDING &&
            lease->ground->Current(*static_cast<const BuildingClass*>(actor), source.view);
        if (!lease->visible) return true;
        if (!actor->IsVisible || actor->IsInLimbo) return false;
        if (actor->RTTI != RTTI_BUILDING) return true;
        // The site may have been hidden by a hook. A recorded silhouette
        // in fog is independent of the live door, turret and status data.
        const auto& site = *static_cast<const BuildingClass*>(actor);
        return site.Class && site.House &&
            !ECS::HiddenBuilding(site.IsFogged, Scen && Scen->Special.IsFogOfWar, source.view);
    }
};

inline bool ActorCurrent(const ObjectClass* actor) noexcept { return RenderActorScope::Current(actor); }

// A registered Foot normally borrows the visible ordinal. A direct or
// nested draw may bind only its own registration, never the carrier's.
// Keep the same pass across a temporary cast and all early returns.
class RenderBodyScope final {
    const ECS::ActorPass pass = ECS::BodyPass();
    std::optional<RenderActorScope> direct;
    ECS::ActorPassScope stage;

    const ECS::ActorFrame* Begin(const TechnoClass& actor)
    {
        if (!RenderActorScope::Bound(&actor) && ECS::SimulationConfigured())
            direct.emplace(actor, pass, nullptr);
        return ECS::activeActorDraw ? ECS::activeActorDraw->source : nullptr;
    }

public:
    explicit RenderBodyScope(const TechnoClass& actor) : stage(Begin(actor), pass) {}
    void BeginShadow() noexcept { stage.Set(ECS::ActorPass::Shadow); }
    void Resume() noexcept { stage.Set(pass); }
    RenderBodyScope(const RenderBodyScope&) = delete;
};
} // namespace YR::Display
