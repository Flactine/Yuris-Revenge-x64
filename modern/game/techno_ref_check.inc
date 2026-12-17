// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/techno_ref.h"
#include "game/engine_scenario.h"

static void CheckTechnoRef(HouseClass& player)
{
    namespace Ref = GameExtensions::TechnoRefs;
    namespace Native = YR::Common;
    const auto* api = Ref::Reader();
    Verify(api && api->struct_size == sizeof(*api) && api->read, "native techno reader ABI");
    Native::Engine::Transition start(Native::Phase::Initializing);
    Verify(start.Begin(GAME_NORMAL), "start techno reference fixture");
    start.Commit();
    UnitTypeClass first("P4REF_A"), second("P4REF_B");
    YR_TechnoSnapshotV1 data{};
    YR_TechnoRefV1 last{};
    {
        UnitClass actor;
        actor.Class = &first;
        actor.House = &player;
        actor.IsActive = true;
        actor.Strength = 73;
        actor.IsInLimbo = false;
        const auto ref = Ref::Make(actor);
        const auto read = [&](int expected = YR_TECHNO_ANY_TYPE) {
            return api->read(&ref,expected,&data);
        };
        Verify(ref.registration && ref.kind == YR_TECHNO_UNIT && read() == YR_TECHNO_OK &&
            data.type_index == first.Fetch_Heap_ID() && data.strength == actor.Strength &&
            data.owner_id == player.Fetch_ID() && !data.flags, "techno snapshot uses native registration");
        auto wrong = ref;
        wrong.kind = YR_TECHNO_INFANTRY;
        Verify(api->read(&wrong,-1,&data) == YR_TECHNO_INVALID && !data.strength &&
            api->read(nullptr,-1,&data) == YR_TECHNO_INVALID &&
            api->read(&ref,-1,nullptr) == YR_TECHNO_INVALID, "bad techno request cannot expose stale data");
        actor.IsInLimbo = true;
        Verify(read() == YR_TECHNO_LIMBO && data.flags == YR_TECHNO_IN_LIMBO &&
            data.strength == 73, "temporary removal distinguished from death");
        actor.IsInLimbo = false;
        actor.House = nullptr;
        Verify(read() == YR_TECHNO_OK && data.owner_id == -1 && !data.flags,
            "re-entry reads current owner without retaining a pointer");
        actor.House = &player;
        actor.Class = &second;
        Verify(read(first.Fetch_Heap_ID()) == YR_TECHNO_TYPE_CHANGED && !data.strength &&
            read() == YR_TECHNO_OK && data.type_index == second.Fetch_Heap_ID(),
            "in-place type changes revalidate the current type");
        actor.Class = &first;
        actor.Strength = 12;
        Verify(read(first.Fetch_Heap_ID()) == YR_TECHNO_OK && data.strength == 12,
            "reverting the type preserves identity but refreshes properties");
        actor.DestructionSettled = true;
        Verify(read() == YR_TECHNO_INACTIVE && !data.strength, "settled death rejected before destruction");
        actor.DestructionSettled = false;
        Verify(TargetTracker.Remove_Index(ref.id) && TargetTracker.Add_Index(ref.id,&actor) &&
            read() == YR_TECHNO_EXPIRED, "same address and ID cannot revive a stale registration");
        last = Ref::Make(actor);
        Verify(last.registration != ref.registration && api->read(&last,-1,&data) == YR_TECHNO_OK,
            "replacement gets a fresh registration");
        actor.IsInLimbo = true;
        actor.Class = nullptr;
        actor.House = nullptr;
    }
    Verify(api->read(&last,-1,&data) == YR_TECHNO_EXPIRED && !data.strength,
        "destruction retires the techno handle");

    // Keep a registration across the phase changes to isolate the generation check.
    UnitClass survivor;
    const auto original = Ref::Make(survivor);
    { Native::Engine::Transition rejected(Native::Phase::Loading); }
    Verify(Ref::Make(survivor).generation == original.generation && original.registration,
        "rejected load keeps the current generation");
    Native::Engine::Transition loading(Native::Phase::Loading);
    Verify(loading.Begin(GAME_NORMAL) && !Ref::Make(survivor).registration &&
        api->read(&original,-1,&data) == YR_TECHNO_WRONG_PHASE, "restore blocks live object reads");
    loading.Commit();
    Verify(api->read(&original,-1,&data) == YR_TECHNO_EXPIRED, "restored generation retires old references");
    const auto restored = Ref::Make(survivor);
    Native::Engine::Transition next(Native::Phase::Initializing);
    Verify(next.Begin(GAME_NORMAL), "start replacement generation");
    next.Commit();
    Verify(restored.registration && api->read(&restored,-1,&data) == YR_TECHNO_EXPIRED,
        "new scenario retires restored references");
    Native::Engine::Retire();
}
