// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b.h"
#include "battle_scene.h"
#include "battle_orders.h"
#include "battle_visuals.h"
namespace GameExtensions::Directional { struct Shot; }
class CCINIClass;
class AnimClass;
class AnimTypeClass;
class FactoryClass;
class WarheadTypeClass;
class WeaponTypeClass;
class TechnoTypeClass;
class TeamClass;
class FootClass;
class TeamTypeClass;
class AircraftTypeClass;
class AircraftClass;
class BuildingClass;
class BuildingTypeClass;
class BaseNodeClass;
class Cell;
class CellClass;
class TiberiumClass;
class ObjectClass;
class BulletClass;
class ConvertClass;
class ShapeSet;
namespace AresUI { ConvertClass* RemappedPalette(const char*,int,ConvertClass*); }
class SuperClass;
struct YR_PlacementV1;
class SuperWeaponTypeClass;
class ScenarioClass;
class AbstractClass;
class TechnoClass;
class Matrix3D;
class HouseClass;
namespace GameExtensions::Battle {
ConvertClass* SpritePalette(const YR_BReplyV1&,ConvertClass*) noexcept;
unsigned short Tint(const TechnoClass&,unsigned short) noexcept;
void RankAnimation(TechnoClass&,int previous,int rank,bool silent) noexcept;
void Colorize(const TechnoClass&,int kind,bool shrouded,int& brightness,unsigned short& tint) noexcept;
int MapSeat(const char*) noexcept;
bool Dispersion(const BulletClass&,float distance,int range,int& amount) noexcept;
bool RememberAim(BulletClass&,YR_BPointV1&) noexcept;
bool SecondaryEffects(BulletClass&,int kind,int parentType=-1);
bool FinishGrind(const YR_BEventV1& receipt) noexcept;
bool PointDestination(const BulletClass&,YR_BPointV1&) noexcept;
bool Pitch(const BulletClass&,YR_BPointV1,YR_BPointV1,double&,double&,double&,bool) noexcept;
bool Aim(const TechnoClass*,const AbstractClass*,int,const WeaponTypeClass*,bool) noexcept;
int32_t __cdecl Caption(const char*,int32_t,int32_t,int32_t,int32_t,int32_t*,int32_t*) noexcept;
bool SplitEffectsAllow(const TechnoClass*, AbstractClass*, const WeaponTypeClass&) noexcept;
double PayloadFactor(const TechnoClass&) noexcept;
bool Instant(BulletClass&) noexcept;
int Spread(const TechnoClass&,const BulletClass&,int,int,int,int) noexcept;
int32_t __cdecl StampOwner(YR_BHouseV1,const YR_BStampV1*,uint32_t) noexcept;
float Pivot(Matrix3D&,const TechnoClass&,int offset,float factor,int kind) noexcept;
void Motion(TechnoClass& unit,bool removed=false) noexcept;
void TrailStep(int kind,int id,int type,const char* name,const HouseClass* owner,
    YR_BPointV1 previous,YR_BPointV1 current,bool removed=false,bool invisible=false,bool rebase=false) noexcept;
bool LayerInput(TechnoClass& source,AbstractClass* recipient,const WeaponTypeClass* gun,
    HouseClass* infiltrator=nullptr) noexcept;
void EndingLayers(const TechnoClass&) noexcept;
void Kill(const TechnoClass*,const TechnoClass*,const HouseClass*,bool) noexcept;
bool InViewport(YR_BPointV1) noexcept;
int MapImpact(const WarheadTypeClass&,const TechnoClass*,const HouseClass*,YR_BPointV1,int);
int BlastMode(int,const WarheadTypeClass&,const TechnoClass*,const HouseClass*,
    const AbstractClass*,YR_BPointV1,int amount,int projectile=-1) noexcept;
int Protection(const TechnoClass&,const WarheadTypeClass*,const TechnoClass*,const HouseClass*,int,bool=false) noexcept;
int TemporalStep(const TechnoClass&,const TechnoClass&,const WeaponTypeClass&,int,int) noexcept;
int32_t PlaceWreck(const YR_PlacementV1&,YR_TechnoRefV1*) noexcept;
bool QuietRelease(const TechnoClass&) noexcept;
bool HitCredits(const WarheadTypeClass&,const TechnoClass*,const HouseClass*,YR_BPointV1,bool);
bool ReleaseHit(TechnoClass&,const TechnoClass*,const HouseClass*,const WarheadTypeClass&,int);
bool ExpelParasite(const FootClass&,const TechnoClass*,const HouseClass*,const WarheadTypeClass*,int) noexcept;
void TargetTiming(int,const TechnoClass&,const TechnoClass*,const HouseClass*,
    const WarheadTypeClass&,int,int,YR_BPointV1) noexcept;
struct HitDecision {
    bool deny=false,allied=false;
    double factor=1.;
    bool keepOne=false,keepZero=false;
    int Scale(int amount) const noexcept;
};
HitDecision HitPolicy(int,const TechnoClass&,const TechnoClass*,const HouseClass*,
    const WarheadTypeClass&,int amount,int distance,int projectile=-1,
    const Directional::Shot* shot=nullptr) noexcept;
bool ImpactAmmo(int,TechnoClass&,const TechnoClass*,const HouseClass*,const WarheadTypeClass&,
                int amount,int distance,YR_BPointV1 impact,YR_BPointV1 projectile={},
                int stage=YR_B_IMPACT_AMMO) noexcept;
int EstimateDamage(int,const WarheadTypeClass*,const TechnoClass&,int) noexcept;
void PreviewNotice(const TechnoClass*,const TechnoClass*,const HouseClass*,const WarheadTypeClass*,int) noexcept;
void CombatPreview(const TechnoClass*,const TechnoClass*,const HouseClass*,const WarheadTypeClass*,int,int) noexcept;
void CombatNotice(const TechnoClass*,const TechnoClass*,const HouseClass*,const WarheadTypeClass*,int) noexcept;
struct FiringSequence {
    int launch=-1,length=0,interval=0,weapon=-1,slot=-1,shot=0;
    bool multiple=false;
    bool Fire(TechnoClass&) const;
};
FiringSequence Sequence(const TechnoClass&,int slot,int nativeFrame,int current,int length,bool moving) noexcept;
bool VehicleSequence(TechnoClass&,int slot);
void RepeatTarget(TechnoClass&) noexcept;
void SequenceTarget(TechnoClass&) noexcept;
bool SequenceActive(const TechnoClass&,int slot) noexcept;
int SequenceRearm(TechnoClass&,const WeaponTypeClass&,int slot,int burst);
int WeaponTime(const TechnoClass&,const WeaponTypeClass&,int slot,int burst,int kind,int original) noexcept;
int ChargeFrame(const TechnoClass&,int original) noexcept;
int UnitRule(int kind,const TechnoClass& actor,const TechnoClass* target,int original,
    int low,int high,int a=0,int b=0,double x=0,double y=0) noexcept;
bool PreventScatter(const TechnoClass& victim,const WarheadTypeClass* warhead) noexcept;
int InfantrySeats(const TechnoClass&,int room) noexcept;
int FireOwner(const TechnoClass&,int weapon,const char* animation,bool infantry) noexcept;
bool SkipBurstCharge(const BuildingClass&,int slot) noexcept;
void BurstFired(const TechnoClass&,const WeaponTypeClass&,int slot,int burst) noexcept;
bool RecountBurst(TechnoClass&,const WeaponTypeClass*,int slot,double rof) noexcept;
YR_BPointV1 VisualEndpoint(int kind,const WeaponTypeClass*,YR_BPointV1 source,YR_BPointV1 dest) noexcept;
bool Ring(const TechnoClass&,bool original) noexcept;
bool LightStyle(const WarheadTypeClass*,YR_BPointV1,int damage,bool detail,bool fps,unsigned& flags) noexcept;
bool BombCenter(const ObjectClass&,bool local) noexcept;
bool Recoil(const TechnoClass&,const WeaponTypeClass&,int slot) noexcept;
double Rock(const WarheadTypeClass&,const TechnoClass*,YR_BPointV1,int damage,double fallback) noexcept;
bool AllowFlash(unsigned kind,const WarheadTypeClass*,YR_BPointV1,int damage,unsigned flags) noexcept;
bool ReadyVoice(TechnoClass*,const TechnoClass*) noexcept;
bool Voice(unsigned,TechnoClass*,const AbstractClass*,int amount=0,int warhead=-1) noexcept;
bool WorldHit(const BulletClass&,YR_BPointV1) noexcept;
int PlaceReinforcement(TechnoClass&,Cell);
int EntryAltitude(const TechnoClass&,int,int) noexcept;
// Stack-only ticket, never serialized. Prepare after native fire validation.
struct AirRun {
    YR_BEventV1 event{};
    int delay=-1;
    bool active=false,launched=false;
    int attempts=0,focusKind=-1,focusId=-1;
    YR_BHouseV1 opponent{};
    int Prepare(AircraftClass&,int slot,int kind) noexcept; // 0 native, 1 custom, 2 skip reveal
    bool Fire(AircraftClass&) noexcept;
    bool Finish(bool fired) noexcept;
};
int MuzzleStep(const TechnoClass&,int slot,int native) noexcept;
bool AirSpawn(const AircraftTypeClass&,const HouseClass&,YR_BPointV1,YR_BPointV1&,int&,int&) noexcept;
Cell AirEdgeCell(const AircraftTypeClass*,const HouseClass&,bool,int,const AbstractClass*,Cell) noexcept;
bool AirEdge(const AircraftTypeClass&,const HouseClass&,bool retreat,int x,int y,int& edge,Cell& reference) noexcept;
bool DisplaceStep(FootClass&,bool falling=false) noexcept;
void Descent(const FootClass&,bool entering) noexcept;
void FallingTargets(TechnoClass&,int mask,int range,bool onlyEnemy,bool controlled,
    const ObjectClass*& best,int& score) noexcept;
int LandingDamage(const TechnoClass&,int amount,const CellClass*,bool parachuted) noexcept;
int FallDamage(const TechnoClass&,int amount,bool water) noexcept;
YR_BReplyV1 ShieldBinding(const TechnoClass&,const char*) noexcept;
bool ShieldCover(const TechnoClass&,const WarheadTypeClass&) noexcept;
void ShieldCommitted(int kind,const TechnoClass&,const WarheadTypeClass*,int raw,int distance,
    int oldPoints,int oldDue,int hull) noexcept;
bool ShieldPlan(int kind,const TechnoClass&,const WarheadTypeClass*,int raw,int distance,
    int& points,int& due,int& hull) noexcept;
bool DeathGate(int kind,const TechnoClass&,const TechnoClass*,const WarheadTypeClass*,bool original) noexcept;
struct DeathLoadout {
    int weapon=-1,damage=0;
    YR_BHouseV1 owner{};
    YR_TechnoRefV1 invoker{};
};
bool DeathChoice(const TechnoClass&,const TechnoClass*,const WarheadTypeClass*,DeathLoadout&) noexcept;
bool FireReplacement(TechnoClass&,const DeathLoadout&) noexcept;
int ShotDamage(const TechnoClass&,const AbstractClass*,const WeaponTypeClass&,int slot,int amount) noexcept;
int PickSuper(const SuperClass&,int& x,int& y,void* context=nullptr,
              bool (*probe)(void*,int,int)=nullptr) noexcept;
struct JetBinding {
    YR_TechnoRefV1 actor{},subject{};
    YR_BHouseV1 source{},owner{};
    int warhead=-1;
    char name[64]{};
};
struct JetLink {
    JetBinding previous;
    explicit JetLink(const TechnoClass&,const FootClass&,const WarheadTypeClass&);
    ~JetLink();
    JetLink(const JetLink&)=delete;
    JetLink& operator=(const JetLink&)=delete;
};
bool JetProfile(const FootClass&,YR_BJetV1&) noexcept;
int InterceptArea(const BulletClass&,YR_BPointV1,bool (*)(BulletClass*,const YR_BReplyV1&)) noexcept;
YR_BReplyV1 InterceptContact(const BulletClass&,const BulletClass&,YR_BPointV1) noexcept;
int FieldLevel(const TechnoClass&,const WeaponTypeClass&,int native) noexcept;
bool FieldLight(YR_BPointV1,int& ambient,int& red,int& green,int& blue) noexcept;
bool FieldEmit(const BulletClass&,YR_BPointV1,int radius,int level) noexcept;
bool Volley(const YR_BEventV1&) noexcept;
void Ordnance(const YR_BEventV1&) noexcept;
bool Trigger(const YR_BEventV1&,const char* weapon,const char* warhead,YR_BHouseV1 victim={},
    unsigned flags=0,BlastDraws* blast=nullptr,int distance=0,int incoming=-1) noexcept;
bool TriggerHit(BlastDraws&,const TechnoClass&,const TechnoClass*,const HouseClass*,
    const WarheadTypeClass&,int damage,int distance,const Directional::Shot*) noexcept;
bool BeginCriticalBlast(BlastDraws&,YR_BPointV1,const TechnoClass*,const HouseClass*,
    const WarheadTypeClass&,int damage,const Directional::Shot*) noexcept;
// Resolve through the battle registry. These are host-only immediate operations.
const WarheadTypeClass* ReactionWarhead(const char*) noexcept;
WeaponTypeClass* ReactionWeapon(const char*) noexcept;
bool ReactionBurst(TechnoClass&,TechnoClass*,HouseClass*,int,const WarheadTypeClass&,WeaponTypeClass*,
                   const YR_BPointV1* expiryPosition=nullptr) noexcept;
inline bool ReactionBurst(TechnoClass& target,TechnoClass* firer,HouseClass& owner,int amount,
                          const WarheadTypeClass& wh,WeaponTypeClass* weapon) noexcept {
    return ReactionBurst(target,firer,&owner,amount,wh,weapon);
}
bool DirectCriticalHit(const TechnoClass&,const TechnoClass*,const HouseClass*,
    const WarheadTypeClass&,int damage,int distance) noexcept;
bool MayReceiveCritical(const WarheadTypeClass&) noexcept;
bool MayDetonateCritical(const WarheadTypeClass&) noexcept;
bool CriticalImpactArt(const Directional::Shot&,YR_BPointV1,const TechnoClass*,const HouseClass*,
    const WarheadTypeClass&,int damage,bool bright,int zAdjust,bool splash=false) noexcept;
void CombatTrigger(int kind,const TechnoClass*,const AbstractClass*,const WeaponTypeClass*,
    const WarheadTypeClass*,int damage,bool forced=false,const HouseClass* owner=nullptr) noexcept;
bool Provokes(int,const ObjectClass&,const AbstractClass*,const WarheadTypeClass*) noexcept;
bool AggressiveStance(const TechnoClass&) noexcept;
int BriefingMusic() noexcept;
int AutoStructure(const TechnoClass&,const TechnoClass&,const WeaponTypeClass*) noexcept;
int OrderRule(int,const TechnoClass&,int original,const AbstractClass* focus=nullptr,
    const WeaponTypeClass* weapon=nullptr,int context=0) noexcept;
bool FollowRoute(FootClass&) noexcept;
bool GuardHarvester(TechnoClass&) noexcept;
bool GuardPoint(const TechnoClass&,const AbstractClass&,YR_BPointV1&) noexcept;
bool BeginFrenzy(TechnoClass&) noexcept;
int Rescan(TechnoClass&,int reason) noexcept;
bool ReleaseDepleted(TechnoClass&,AbstractClass*,const WeaponTypeClass&) noexcept;
int RearmRange(const TechnoClass&,const WeaponTypeClass&,const AbstractClass*,int,bool minimum) noexcept;
int WallRule(const TechnoClass&,const CellClass*,const WeaponTypeClass*,int native) noexcept;
bool ReturnToGuard(const FootClass&,const AbstractClass*,int) noexcept;
bool FriendlyWeapon(const TechnoClass&,const TechnoClass&,bool,bool,
    const WeaponTypeClass* selected=nullptr) noexcept;
bool BelowAllowed(const TechnoClass&,const TechnoClass&,const WeaponTypeClass*) noexcept;
void BelowTargets(TechnoClass&,int method,int mask,int range,bool onlyEnemy,bool controlled,
    const ObjectClass*&,int&) noexcept;
int SearchRange(const TechnoClass&,int control,int native,int dynamic=-1) noexcept;
// -1 native, 0 blocked, 1 admitted, 2 must release oldest first.
int ControlBudget(const TechnoClass&,const TechnoClass*,int kind) noexcept;
class ControlNote {
    YR_BEventV1 e;
public:
    ControlNote(int kind,const TechnoClass* actor,const TechnoClass* subject,const HouseClass* original,
        const TechnoClass* previous=nullptr,int warhead=-1) noexcept;
    void Commit() const noexcept;
};
bool ControlTarget(int kind,const TechnoClass&,const AbstractClass*) noexcept;
bool ControlReset(const TechnoClass&,const TechnoTypeClass&,int limit,bool infinite) noexcept;
bool SearchZone(const TechnoClass&,const TechnoClass&,const WeaponTypeClass*,int zone,int candidate) noexcept;
double SearchBonus(const TechnoClass&,const TechnoClass&,const WeaponTypeClass*,int slot,int reverse,double base) noexcept;
int SearchScore(const TechnoClass&,const TechnoClass&,const WeaponTypeClass*,int slot,int reverse,int base,bool final) noexcept;
class ShapePart final {
    static inline thread_local int current{};
    int prior;
public:
    explicit ShapePart(int part) noexcept : prior(current) { current=part; }
    ~ShapePart() { current=prior; }
    ShapePart(const ShapePart&)=delete;
    ShapePart& operator=(const ShapePart&)=delete;
    static int Get() noexcept { return current; }
};
void ProjectileContext(YR_BEventV1&) noexcept;
int AirTargetFlags(const AbstractClass*) noexcept;
const ShapeSet* PodImage(const TechnoClass&,int frame) noexcept;
YR_BHouseV1 HouseKey(const HouseClass*) noexcept;
YR_TechnoRefV1 Ref(const AbstractClass*) noexcept;
int AnimCredit(const YR_BEventV1&,HouseClass*&) noexcept;
ConvertClass* AnimPalette(const YR_BReplyV1&) noexcept;
YR_BReplyV1 AnimDraw(const AnimClass&) noexcept;
bool OreRamp(const TiberiumClass*,int slope) noexcept;
bool CellPulse(AnimClass*) noexcept;
TechnoClass* FlightTarget(const YR_TechnoRefV1&) noexcept;
HouseClass* Attribution(HouseClass*,const TechnoClass*,const AbstractClass*,int,int,int) noexcept;
int PointWeapon(const TechnoClass&,const AbstractClass&) noexcept;
int RevealRadius(const TechnoClass&,int original) noexcept;
void Audience(YR_BEventV1&,const TechnoClass&) noexcept;
bool RecruitMatch(const TechnoTypeClass*,const TechnoTypeClass*,bool original) noexcept;
bool MayRecruit(const FootClass&) noexcept;
void InitialScan(TechnoClass&) noexcept;
void InitialMapScans() noexcept;
int Target(uint32_t stage,const TechnoClass* actor,const TechnoClass* target,
    int value,int low,int high,int weapon=-1) noexcept;
int Damage(uint32_t stage,const TechnoClass* actor,const TechnoClass* target,
    const HouseClass* owner,int value,int warhead,int distance,int armor=-1,
    const AbstractClass* source=nullptr) noexcept;
struct ImportScope final {
    const TechnoClass* previous;
    explicit ImportScope(const TechnoClass*) noexcept;
    ~ImportScope();
    ImportScope(const ImportScope&)=delete;
};
bool BuildingEntry(uint32_t stage,const TechnoClass*,bool value) noexcept;
int Plan(uint32_t stage,HouseClass*,const YR_BPlanV1&,int value,int low,int high,
    const TechnoClass* actor=nullptr,const TechnoClass* target=nullptr) noexcept;
int Action(uint32_t stage,const HouseClass*,int type,int number,int parameter,
    int waypoint,int x,int y,int value) noexcept;
void Life(uint32_t stage,int kind,int id,int type,YR_BPointV1 point,
    const AbstractClass* parent=nullptr,const HouseClass* owner=nullptr,int attachment=-1,const char* name=nullptr) noexcept;
int Team(uint32_t stage,int team,int number,int parameter,bool first,const TechnoClass*,int value,int teamType=-1) noexcept;
class UpgradeNode final {
    YR_BHouseV1 owner;
    int index=-1,type,x,y,attempts;
public:
    UpgradeNode(HouseClass*,const BaseNodeClass*,const BuildingTypeClass*,bool) noexcept;
    void Placed() noexcept;
};
class Offer final {
    YR_BEventV1 event;
    const TechnoTypeClass* selected=nullptr;
    bool pending=false;
public:
    bool changed=false;
    Offer(BuildingClass&,const TechnoTypeClass*&) noexcept;
    Offer(const Offer&)=delete;
    ~Offer();
    void Finish(FactoryClass*) noexcept;
};
bool CoverDisk(int,int,int) noexcept;
bool AllowSite(const HouseClass&,const BuildingTypeClass&,const Cell&) noexcept;
bool ProposeSite(HouseClass&,const BuildingTypeClass&,Cell&) noexcept;
struct Promotion {
    Promotion* previous;
    FactoryClass* factory;
    HouseClass* owner;
    const TechnoTypeClass* type;
    bool deferred=false;
    Promotion(FactoryClass*,HouseClass*,const TechnoTypeClass*) noexcept;
    ~Promotion();
    Promotion(const Promotion&)=delete;
};
bool LineCheck(FactoryClass&,HouseClass&,const TechnoTypeClass&,bool resume) noexcept;
void LineChange(FactoryClass&,int reason) noexcept;
struct QueueScope {
    HouseClass* house;
    unsigned operation;
    int category,index,naval,option;
    bool allowed;
    QueueScope(HouseClass*,unsigned,int,int,bool,bool) noexcept;
    void notify(int) const noexcept;
    template<class T> T finish(T result) const noexcept { notify(int(result)); return result; }
};
bool HouseDecision(unsigned,HouseClass*,bool) noexcept;
const AircraftTypeClass* DropPlane(const TeamTypeClass&,const HouseClass&,const AircraftTypeClass*) noexcept;
int Patrol(TeamClass*,int,bool,CellClass*&) noexcept;
int ScriptStep(TeamClass*,int,int,bool) noexcept;
YR_BReplyV1 Sprite(int kind,int id,int type,int frame,int x,int y,int brightness,
    const HouseClass* owner=nullptr,const AbstractClass* parent=nullptr,int flags=0) noexcept;
bool PartShadow(const TechnoClass*,int part,int layers,int frames,int& layer,int& frame,int* scale=nullptr) noexcept;
struct ShadowSelection {
    int local[32];
    int *layers=local,*frames=local+16;
    ShadowSelection()=default;
    ShadowSelection(const ShadowSelection&)=delete;
    ShadowSelection& operator=(const ShadowSelection&)=delete;
    ~ShadowSelection() { if (layers!=local) delete[] layers; }
    int Read(const TechnoClass*,int,int,int) noexcept;
};
int ShadowLayers(const TechnoClass*,int,int,int,int*,int*,int) noexcept;
YR_BPictureV1 Picture(unsigned,const TechnoClass*,int,int,double effect=1.) noexcept;
TechnoTypeClass* UnitArt(const TechnoClass&,bool water,int frame=-1) noexcept;
int DefaultVisual(const TechnoClass&) noexcept;
bool ExtraShadow(int kind,int type,const char* name) noexcept;
// -1 native fallback, 0 water handled, 1 ground effects handled
int DebrisImpact(int kind,int type,const char* name,HouseClass*,TechnoClass*,YR_BPointV1,
    bool water,bool meteor,int damage,const WarheadTypeClass*,const AnimTypeClass*);
int TurretFrame(const TechnoClass&,int type,int hull,int clock,int frames,int fallback) noexcept;
const ShapeSet* TurretImage(const TechnoClass&,const TechnoTypeClass&,int facing) noexcept;
struct BadgeView {
    const TechnoTypeClass& type;
    const HouseClass* owner;
    bool masked;
};
bool BadgePosition(const TechnoClass&,const BadgeView&,int& x,int& y,int originX,int originY) noexcept;
bool Badge(const TechnoClass&,const BadgeView&,const ShapeSet*&,int&,ConvertClass*&) noexcept;
int32_t __cdecl Audio(uint32_t,int32_t,YR_BPointV1,int32_t,uint64_t*) noexcept;
WeaponTypeClass* PulseWeapon(BuildingClass&,const SuperWeaponTypeClass&,const Cell&,int phase,int& slot) noexcept;
YR_BEventV1 PulseReceipt(BuildingClass&,const SuperWeaponTypeClass&,const Cell&,int slot,const WeaponTypeClass*) noexcept;
void PulseResult(YR_BEventV1&,int status) noexcept;
void EndPulse(BuildingClass&,int status=YR_B_PULSE_CANCELLED,int slot=-1,const WeaponTypeClass* weapon=nullptr) noexcept;
void WarheadImpact(const WarheadTypeClass&,HouseClass*,YR_BPointV1,int damage);
bool SuperDetonation(const SuperClass&,int x,int y,bool direct) noexcept;
// True only if the provider's plan actually granted a building or adjusted a super.
bool SuperPlan(const SuperClass&,int x,int y,bool direct,bool after,bool detonated=false) noexcept;
void Successors(const SuperClass&,int x,int y,bool direct) noexcept;
int Launch(const SuperClass&,int x,int y,bool automatic,unsigned stage,int value) noexcept;
int SubmitSuper(SuperClass&,int x,int y,unsigned flags,bool effectOnly) noexcept;
int32_t __cdecl ViewState(int32_t,int32_t,int32_t,YR_BViewStateV1*) noexcept;
int32_t __cdecl View(uint32_t,YR_BHouseV1*,int32_t,int32_t,int32_t) noexcept;
}
