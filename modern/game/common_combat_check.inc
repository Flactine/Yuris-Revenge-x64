// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_combat.h"
#include "game/ares_status.h"
#include "game/cell_spread.h"
#include "game/ares_bounty.h"

namespace CombatReadChecks {
using Borrow = decltype(*YR::Common::Resolve({}).object);
template<class T> concept CanAppend = requires(T &v) { v.Add({}); };
template<class T> concept CanReplace = requires(T &v) { v[0] = {}; };
template<class T> constexpr bool ReadOnly = !CanAppend<T> && !CanReplace<T>;
static_assert(ReadOnly<decltype((std::declval<Borrow>().CurrentTargets))>);
static_assert(ReadOnly<decltype((std::declval<Borrow>().AttackedTargets))>);
static_assert(ReadOnly<decltype((std::declval<Borrow>().CurrentTargetThreatValues))>);
static TechnoClass *host;
static void OnMap(const YR::Common::MapNotice &) noexcept { host->Effects.Tick(*host); }
}

static void CheckCommonCombat(HouseClass& owner)
{
    namespace C = YR::Common::Combat;
    using namespace YR::Common;
    Engine::Transition start(Phase::Initializing);
    start.Begin(GAME_NORMAL);
    start.Commit();
    HouseTypeClass country("API_D_COUNTRY");
    HouseClass enemy(&country);
    UnitTypeClass type("API_D_UNIT");
    type.MaxStrength = type.Cost = 100;
    type.IsManualReload = true;
    type.DontScore = false;
    WarheadTypeClass wh("API_D_WH");
    struct Actor final : UnitClass {
        int flashes = 0;
        void Clicked_As_Target(int) override { ++flashes; }
        void Detach_All(bool) override {}
        ~Actor() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
    } unit;
    unit.Class = &type;
    unit.Set_Owner(&enemy);
    unit.IsActive = true;
    unit.Strength = 25;
    const auto ref = Reference(unit);
    C::HealthChange change{};
    Check(C::SetHealth(ref, 50, change) == CommandResult::Executed && change.Delta() == 25 &&
        C::ReadHealth(unit).Ratio() == .5 && C::SetHealth(ref, 0, change) == CommandResult::ConditionFailed &&
        C::SetHealth(ref, INT_MAX, change) == CommandResult::ConditionFailed && unit.Strength == 50,
        "combat direct health reports effective delta and rejects lethal or excessive sets");
    {
        Detail::PresentationScope local;
        Check(C::SetHealth(ref, 12, change) == CommandResult::WrongPhase && unit.Strength == 50,
            "combat local display cannot change health");
    }
    int heal = INT_MIN;
    unit.ObjectClass::Take_Damage(heal, 0, nullptr, nullptr, true, true, nullptr);
    unit.ObjectClass::Take_Damage(heal, 0, nullptr, nullptr, true, true, nullptr);
    Check(unit.Strength == 100 && unit.flashes == 1, "combat extreme healing saturates and full healing is silent");
    unit.Set_Health_Ratio(.001);
    Check(unit.Strength == 1, "combat positive fraction preserves minimum health");
    unit.Set_Health_Ratio(1);
    unit.EMPLockRemaining = 3;
    unit.DriverKilled = true;
    unit.Cloak = CLOAKING;
    Check(C::ReadStatus(unit).HiddenOrCloaking() && C::DisabledBy(unit) == (C::Emp | C::Driver),
        "combat independent disable causes and cloak phase");
    unit.EMPLockRemaining = 0;
    unit.Reactivate();
    Check(C::DisabledBy(unit) == C::Driver, "combat clearing EMP still leaves driver lock");
    unit.DriverKilled = false;
    unit.Cloak = UNCLOAKED;
    unit.CurrentRanking = 2;
    unit.Veterancy.Experience = 1.25f;
    unit.Flashing.FlashCount = 0;
    AresStatus::Promotion(unit, true);
    Check(unit.CurrentRanking == 1 && C::ReadStatus(unit).experience == 1.25f &&
        !int(unit.Flashing.FlashCount), "combat silent promotion changes rank without flash");

    auto& effects = unit.Effects;
    wh.Effect.Duration = 0;
    Check(effects.Apply(unit, wh) == AresEffects::Applied::Rejected && !effects.Dispel(wh),
        "combat disabled effect and absent dispel do nothing");
    {
        Detail::PresentationScope local;
        wh.Effect.Duration = 2;
        Check(effects.Apply(unit, wh) == AresEffects::Applied::Rejected && !effects.Head,
            "combat presentation cannot attach an effect");
    }
    AreaDamage::Hits hits;
    TechnoRef expired;
    {
        Actor source;
        source.Class = &type;
        source.Set_Owner(&owner);
        source.IsActive = true;
        expired = Reference(source);
        hits.Add(&source, 1, -1);
        hits.Add(&unit, 2, -1);
        wh.Effect.Duration = 2;
        wh.Effect.Firepower = 2;
        unit.IsInLimbo = false;
        effects.Apply(unit, wh, &source);
        {
            Detail::PresentationScope local;
            effects.Tick(unit);
            Check(Resolve(ref).object == &unit && !DirectWritesAllowed() && effects.Query(wh).remaining == 2,
                "local presentation cannot tick an existing writable host");
        }
        CombatReadChecks::host = &unit;
        Detail::Observers<MapNotice> notices;
        notices.Add(0, CombatReadChecks::OnMap);
        notices.Publish({75, 0, 0, Scenario()});
        CombatReadChecks::host = nullptr;
        Check(effects.Query(wh).remaining == 2, "notification cannot advance an attached effect");
        {
            Detail::InputScope input;
            effects.Tick(unit);
        }
        Check(effects.Query(wh).remaining == 2, "input cannot advance an attached effect");
        effects.Tick(unit);
        Check(effects.Query(wh).remaining == 1 &&
            effects.Apply(unit, wh, &source) == AresEffects::Applied::Refreshed &&
            effects.Query(wh).source == &source, "combat noncumulative refresh keeps one source");
        IStream* fxStream = nullptr;
        AresEffects::List restored{nullptr, 1, 1, 1, 1, false};
        Swizzler.Discard();
        const bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &fxStream)) &&
            SUCCEEDED(effects.Save(fxStream)) && SUCCEEDED(fxStream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(restored.Load(fxStream)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&wh), &wh)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&source), &unit)) &&
            SUCCEEDED(Swizzler.Reset());
        Check(ok && restored.Query(wh).source == &unit && restored.Query(wh).remaining == 2,
            "combat saved effect restores relocated attacker and remaining frames");
        Swizzler.Discard();
        restored.Clear();
        if (fxStream) fxStream->Release();
        unit.Transporter = &source;
        effects.Tick(unit);
        unit.Transporter = nullptr;
        ObjectLinks::Dispatch(&source, true);
        Check(!effects.Query(wh).source && effects.Query(wh).remaining == 2,
            "combat transport pauses duration and loss of attacker keeps the effect");
    }
    Check(!hits[0].LiveTarget() && hits[1].LiveTarget() == &unit &&
        C::SetHealth(expired, 10, change) == CommandResult::InvalidReference,
        "combat deleted area target is skipped without losing the next target");
    wh.Effect.Cumulative = true;
    effects.Apply(unit, wh);
    Check(effects.Query(wh).stacks == 2 && effects.Firepower == 4 && effects.Dispel(wh) == 2 &&
        effects.Firepower == 1, "combat dispel removes matching stacks and recalculates once");
    effects.Apply(unit, wh);
    effects.Tick(unit);
    effects.Tick(unit);
    Check(!effects.Query(wh).stacks && effects.Firepower == 1, "combat expiration clears modifiers");
    unit.IsInLimbo = true;
    unit.Ammo = 3;
    C::Engine::CommitShot(unit, 2);
    C::Engine::CommitShot(unit, 2);
    Check(unit.Ammo == 1, "combat committed shot spends once and insufficient ammo cannot underflow");
    type.IsImmune = true;
    int damage = 12;
    const auto immune = unit.ObjectClass::Take_Damage(damage, 0, &wh, nullptr, false, true, nullptr);
    Check(immune == RESULT_NONE && unit.Strength == 100, "combat immune impact has no effective damage");
    type.IsImmune = false;
    const auto hit = unit.ObjectClass::Take_Damage(damage, 0, &wh, nullptr, true, true, nullptr);
    C::Impact impact{hit, {100, unit.Strength, C::Change::Damage}};
    Check(impact.DealtDamage() && impact.Survived() && impact.health.Delta() == -12,
        "combat source-free hit records actual health loss");
    {
        C::Engine::CaptureLoss capture(unit);
        unit.RegisterDestruction(nullptr);
    }
    Check(!unit.DestructionSettled, "combat capture loss leaves future death credit available");
    {
        Actor nested;
        nested.Class = &type;
        nested.Set_Owner(&enemy);
        nested.IsActive = true;
        nested.Strength = 1;
        C::Engine::CaptureLoss capture(nested);
        int lethal = 1;
        nested.ObjectClass::Take_Damage(lethal, 0, &wh, nullptr, true, true, nullptr);
        Check(nested.DestructionSettled, "combat lethal trigger during capture retains independent settlement");
    }
    const int lost = enemy.UnitsLost, points = owner.PointTotal;
    damage = INT_MAX;
    const auto fatal = unit.ObjectClass::Take_Damage(damage, 0, &wh, nullptr, true, true, &owner);
    const int awarded = owner.PointTotal;
    unit.Record_The_Kill(&owner);
    unit.RegisterDestruction(nullptr);
    Check(fatal == RESULT_DESTROYED && damage == 88 && unit.DestructionSettled &&
        enemy.UnitsLost == lost + 1 && awarded > points && owner.PointTotal == awarded,
        "combat lethal overkill and repeated settlement share one loss and one score");
    Actor casualty;
    casualty.Class = &type;
    casualty.Set_Owner(&enemy);
    casualty.IsActive = true;
    casualty.Strength = 1;
    damage = 1;
    casualty.ObjectClass::Take_Damage(damage, 0, &wh, nullptr, true, true, nullptr);
    casualty.Record_The_Kill(&owner);
    Check(casualty.DestructionSettled && owner.PointTotal == awarded && enemy.UnitsLost == lost + 2,
        "combat uncredited death cannot be retroactively claimed");
    {
        Actor hunter, victim;
        hunter.Class = victim.Class = &type;
        hunter.Set_Owner(&owner);
        victim.Set_Owner(&enemy);
        hunter.IsActive = victim.IsActive = true;
        hunter.Strength = victim.Strength = 100;
        type.Bounty = true;
        type.BountyDisplay = 0;
        type.BountyValues[0] = 17;
        const int credits = owner.Credits;
        victim.RegisterDestruction(&hunter);
        const int score = owner.PointTotal;
        const float xp = hunter.Veterancy.Experience;
        victim.RegisterDestruction(&hunter);
        victim.Record_The_Kill(&owner);
        Check(victim.BountyAwarded && owner.Credits == credits + 17 && score > awarded &&
            owner.PointTotal == score && hunter.Veterancy.Experience == xp,
            "combat duplicate attacker and house credit cannot repeat bounty, XP or score");
        Actor penalty;
        penalty.Class = &type;
        penalty.Set_Owner(&enemy);
        type.BountyValues[0] = -1;
        const auto spent = owner.CreditsSpent;
        owner.Credits = 16777219;
        AresBounty::Award(penalty, hunter);
        AresBounty::Award(penalty, hunter);
        Check(penalty.BountyAwarded && owner.Credits == 16777218 && owner.CreditsSpent == spent + 1,
            "negative bounty posts exactly one large-balance debit");
        owner.Credits = credits + 17;
        owner.CreditsSpent = spent;
        type.Bounty = false;
    }
    struct Tower final : BuildingTypeClass {
        Tower() : BuildingTypeClass("API_D_DELAY") {}
        int Cost_Of(HouseClass*) const override { return 100; }
    } tower;
    {
        const bool running = GameActive;
        GameActive = true;
        ++ScenarioInit;
        {
            LifetimeChecks::TransferObject<BuildingClass> sale(&tower, &enemy);
            sale.ObjectClass::Unlimbo(Coord(128, 128, 0), DIR_N);
            enemy.Buildings.Add(&sale);
            enemy.Tracking_Active_Add(&sale, false);
            Check(sale.Captured(&owner, false) && !sale.DestructionSettled,
                "combat real building capture leaves death unsettled");
            const int score = owner.PointTotal;
            sale.Status = 2;
            sale.IsReadyToCommence = true;
            sale.Do_MISSION_DECONSTRUCTION();
            Check(!sale.IsActive && sale.DestructionSettled && !sale.BountyAwarded && owner.PointTotal == score,
                "combat real sale closes loss without kill points or bounty");
            owner.Buildings.Delete(&sale);
        }
        --ScenarioInit;
        GameActive = running;
    }
    tower.EligibleForDelayKill = true;
    tower.MaxStrength = 20;
    wh.CausesDelayKill = true;
    wh.DelayKillFrames = 10;
    {
        struct Delayed final : BuildingClass {
            using BuildingClass::BuildingClass;
            void Detach_All(bool) override {}
        } delayed(&tower, &enemy);
        delayed.Strength = 20;
        delayed.IsActive = true;
        delayed.IsGoingToBlow = true; // existing timer from a non-damage cause
        delayed.CountDown = 50;
        const int initial = owner.PointTotal;
        damage = 20;
        auto strike = [&](int distance=0) {
            return delayed.TechnoClass::Take_Damage(damage, distance, &wh, nullptr, true, true, &owner);
        };
        Check(strike() == RESULT_ALREADY_DESTROYED && delayed.Strength == 1 && delayed.DestructionSettled &&
            delayed.CountDown.Value() == 10 && owner.PointTotal == initial + 100,
            "combat unrelated countdown does not suppress first delayed kill");
        Check(strike() == RESULT_ALREADY_DESTROYED && owner.PointTotal == initial + 100,
            "combat repeated delayed lethal damage cannot score twice");
        wh.SpreadFactor=0.5f;
        wh.DelayKillAtMax=0.5f;
        damage=20;
        Check(strike(CELL_LEPTON/4)==RESULT_ALREADY_DESTROYED && delayed.CountDown.Value()==7 &&
            owner.PointTotal==initial+100,"E8 closer deadline from fractional blast spread replaces the active timer");
        wh.DelayKillAtMax=2.f;
        damage=20;
        Check(strike(CELL_LEPTON/4)==RESULT_ALREADY_DESTROYED && delayed.CountDown.Value()==7 &&
            owner.PointTotal==initial+100,"E8 further delayed fatal hits cannot postpone the first deadline");
        delayed.IronCurtain(5, &owner, false);
        Check(strike() == RESULT_ALREADY_DESTROYED && owner.PointTotal == initial + 200,
            "combat new forced lethal hit after cancellation earns its own score");
    }
    // Same zero-world native image fixture as PhobosLightSaveChecks.
    auto* site = new (new unsigned char[sizeof(BuildingClass)]{}) BuildingClass(NoInitClass());
    site->Class = &tower;
    site->PluginOrder = GameExtensions::UpgradeWork::fresh;
    site->SiegeHit = site->SiegeReview = -1;
    site->IsGoingToBlow = true;
    site->Strength = 1;
    site->DestructionSettled = site->BountyAwarded = true;
    IStream* stream = nullptr;
    Swizzler.Discard();
    bool saved = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(site->Save(stream, FALSE));
    site->DestructionSettled = site->BountyAwarded = false;
    saved = saved && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(site->Load(stream)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&tower), &tower)) &&
        SUCCEEDED(Swizzler.Reset());
    Check(saved && site->DestructionSettled && site->BountyAwarded &&
        !C::Engine::BeginSettlement(*site, true), "combat delayed death stays credited after native reload");
    if (saved) {
        site->IronCurtain(10, &owner, false);
        Check(!site->IsGoingToBlow && !site->BountyAwarded && C::Engine::BeginSettlement(*site, true) &&
            !C::Engine::BeginSettlement(*site, false), "combat cancellation allows a new lethal episode exactly once");
    }
    if (stream) stream->Release();
    Swizzler.Discard();
    if (saved) TargetTracker.Remove_Index(site->Fetch_ID());
    delete [] reinterpret_cast<unsigned char*>(site);
    Engine::Retire();
}
