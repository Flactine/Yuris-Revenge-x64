// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_services.hpp"
#include "techno_ref_api.h"
#include "yrpp_coord.hpp"
#include "yrpp_events.hpp"

// Local C++ values only. No native layout, object pointer or registry escapes.
// Resolve the handle again when a later callback needs current data.
namespace YRpp {
inline constexpr int32_t Unavailable = -5;

struct CellView {
    CellStruct MapCoords;
    int32_t Level;
    bool HasBridge;
};

struct TechnoView {
    YR_TechnoSnapshotV1 value{};
    int32_t TypeIndex() const noexcept { return value.type_index; }
    int32_t OwnerID() const noexcept { return value.owner_id; }
    int32_t Health() const noexcept { return value.strength; }
    bool InLimbo() const noexcept { return (value.flags & YR_TECHNO_IN_LIMBO) != 0; }
};

// A caller-owned snapshot, never a pointer or a durable save identifier.
// Only an explicit refresh can confirm eligibility in a later callback.
struct ObjectView {
    YR_TechnoRefV1 ref{};
    TechnoView techno{};
    int32_t status = YR_TECHNO_INVALID;
    bool InWorld() const noexcept { return status == YR_TECHNO_OK; }
    bool Known() const noexcept { return InWorld() || status == YR_TECHNO_LIMBO; }
    bool IsAlive() const noexcept { return Known(); } // ResolveRef accepts only living registrations
    int32_t WhatAmI() const noexcept { return Known()?ref.kind:-1; }
    int32_t UniqueID() const noexcept { return Known()?ref.id:-1; }
    bool HasOwner() const noexcept { return Known() && techno.OwnerID() >= 0; }
};

struct StatusView {
    YR_ActorStatusV1 value{};
    TechnoView Techno() const noexcept { return {value.techno}; }
    AmmoView Ammo() const noexcept { return {value.ammo,value.capacity}; }
    bool HasBaseWeapon() const noexcept { return (value.flags & YR_STATUS_BASE_WEAPON)!=0; }
    bool HasTarget() const noexcept { return (value.flags & YR_STATUS_HAS_TARGET)!=0; }
    bool HasTechnoTarget() const noexcept { return (value.flags & YR_STATUS_TECHNO_TARGET)!=0; }
    bool Attacking() const noexcept { return (value.flags & YR_STATUS_ATTACKING)!=0; }
    bool OnMap() const noexcept { return (value.flags & YR_STATUS_ON_MAP)!=0; }
    bool IsBuilding() const noexcept { return (value.flags & YR_STATUS_BUILDING)!=0; }
};

struct TypeView {
    uint32_t flags{};
    bool HasLabel() const noexcept { return (flags & YR_TYPE_LABEL_VALID) != 0; }
    bool HasFixedWingInfo() const noexcept { return (flags & YR_TYPE_FIXED_WING_VALID) != 0; }
    bool IsFixedWing() const noexcept { return HasFixedWingInfo() && (flags & YR_TYPE_FIXED_WING) != 0; }
};

struct HouseView {
    YR_HouseRelationV1 value{};
    bool Known() const noexcept { return (value.flags & YR_HOUSE_KNOWN) != 0; }
    bool SameOwner() const noexcept { return (value.flags & YR_HOUSE_SELF) != 0; }
    bool IsAlliedWith() const noexcept { return (value.flags & (YR_HOUSE_SELF | YR_HOUSE_ALLY)) != 0; }
    bool IsPassive() const noexcept { return (value.flags & YR_HOUSE_PASSIVE) != 0; }
    bool IsNeutral() const noexcept { return IsPassive(); } // original SDK meaning
    bool IsNeutralCountry() const noexcept { return (value.flags & YR_HOUSE_NEUTRAL_ID)!=0; }
    bool IsSpecialCountry() const noexcept { return (value.flags & YR_HOUSE_SPECIAL_ID)!=0; }
};

// Same motion facts for individual queries and borrowed placement batches.
struct MotionView {
    uint32_t flags;
    bool HasDestination() const noexcept { return (flags & YR_FOOT_HAS_DESTINATION) != 0; }
    bool IsMovingNow() const noexcept { return (flags & YR_FOOT_MOVING) != 0; }
};

struct FootView {
    YR_FootSnapshotV1 value{};
    TechnoView Techno() const noexcept { return {value.techno}; }
    CoordStruct GetCoords() const noexcept { return {value.x, value.y, value.z}; }
    CellView GetCell() const noexcept {
        return {{value.cell_x, value.cell_y}, value.cell_height, (value.flags & YR_FOOT_HAS_BRIDGE) != 0};
    }
    bool IsOnBridge() const noexcept { return (value.flags & YR_FOOT_ON_BRIDGE) != 0; }
    bool HasDestination() const noexcept { return MotionView{value.flags}.HasDestination(); }
    bool IsMovingNow() const noexcept { return MotionView{value.flags}.IsMovingNow(); }
};

struct PoseView {
    YR_ObjectPoseV1 value{};
    TechnoView Techno() const noexcept { return {value.techno}; }
    CoordStruct GetCoords() const noexcept { return {value.center_x,value.center_y,value.center_z}; }
    CellStruct AnchorCell() const noexcept { return {value.cell_x,value.cell_y}; }
    int32_t GetHeight() const noexcept { return value.height; }
    bool IsInAir() const noexcept { return (value.flags & YR_POSE_AIRBORNE)!=0; }
    bool IsOnBridge() const noexcept { return (value.flags & YR_POSE_ON_BRIDGE)!=0; }
    bool IsMindControlled() const noexcept { return (value.flags & YR_POSE_MIND_CONTROLLED)!=0; }
    bool OnMap() const noexcept { return (value.flags & YR_POSE_ON_MAP)!=0; }
    bool GetHealthPercentage(double& out) const noexcept {
        if (value.max_strength<=0) return false;
        out=double(value.techno.strength)/value.max_strength;
        return true;
    }
};

struct OwnerView {
    YR_OwnerInfoV1 value{};
    bool IsHumanPlayer() const noexcept { return (value.flags & YR_OWNER_HUMAN)!=0; }
    bool IsControlledByHuman() const noexcept { return (value.flags & YR_OWNER_HUMAN_CONTROL)!=0; }
    bool IsDefeated() const noexcept { return (value.flags & YR_OWNER_DEFEATED)!=0; }
    bool IsPassive() const noexcept { return (value.flags & YR_OWNER_PASSIVE)!=0; }
    bool IsNeutralCountry() const noexcept { return (value.flags & YR_OWNER_NEUTRAL_ID)!=0; }
    bool IsSpecialCountry() const noexcept { return (value.flags & YR_OWNER_SPECIAL_ID)!=0; }
};
struct GroundView {
    YR_GroundInfoV1 value{};
    bool HasBridge() const noexcept { return (value.flags & YR_CELL_HAS_BRIDGE)!=0; }
    bool IsWater() const noexcept { return (value.flags & YR_CELL_WATER)!=0; }
};

struct SessionView {
    YR_SessionInfoV1 value{};
    int32_t CurrentFrame() const noexcept { return value.frame; }
    bool HasLocalPlayer() const noexcept { return value.generation && value.local_slot>=0 && value.local_id>0; }
};
struct ActorTypeView {
    YR_ActorTypeV1 value{};
    const char* ID() const noexcept { return value.id; }
    int32_t ArrayIndex() const noexcept { return value.type_index; }
    bool Trainable() const noexcept { return (value.flags&YR_TRAIT_TRAINABLE)!=0; }
    bool Organic() const noexcept { return (value.flags&YR_TRAIT_ORGANIC)!=0; }
    bool Naval() const noexcept { return (value.flags&YR_TRAIT_NAVAL)!=0; }
    bool Cloakable() const noexcept { return (value.flags&YR_TRAIT_CLOAKABLE)!=0; }
    bool PassengersBySize() const noexcept { return (value.flags&YR_TRAIT_PASSENGERS_BY_SIZE)!=0; }
};
struct ConditionView {
    YR_ActorConditionV1 value{};
    bool IsElite() const noexcept { return value.rank==2; }
    bool IsVeteran() const noexcept { return value.rank==1; }
    bool IsCloaked() const noexcept { return (value.flags&YR_CONDITION_CLOAKED)!=0; }
    bool IsUnderEMP() const noexcept { return (value.flags&YR_CONDITION_EMP)!=0; }
    bool IsIronCurtained() const noexcept { return (value.flags&YR_CONDITION_INVULNERABLE)!=0; }
    bool IsInTransport() const noexcept { return (value.flags&YR_CONDITION_IN_TRANSPORT)!=0; }
};
struct LinkView {
    YR_ActorLinkV1 value{};
    bool Present() const noexcept { return value.present!=0; }
};

class Reader final {
    decltype(YR_TechnoReaderV1::read) basic_ = nullptr;
    decltype(YR_TechnoReaderV1::read_effect_summary) effects_ = nullptr;
    decltype(YR_TechnoReaderV1::read_type_info) type_ = nullptr;
    decltype(YR_TechnoReaderV1::read_foot) foot_ = nullptr;
    decltype(YR_TechnoReaderV1::read_relation) relation_ = nullptr;
    decltype(YR_TechnoReaderV1::read_cell) cell_ = nullptr;
    decltype(YR_TechnoReaderV1::read_area) area_ = nullptr;
    decltype(YR_TechnoReaderV1::read_status) status_ = nullptr;
    decltype(YR_TechnoReaderV1::read_economy) economy_ = nullptr;
    decltype(YR_TechnoReaderV1::read_pose) pose_ = nullptr;
    decltype(YR_TechnoReaderV1::read_owner) owner_ = nullptr;
    decltype(YR_TechnoReaderV1::read_ground) ground_ = nullptr;
    decltype(YR_TechnoReaderV1::read_session) session_{};
    decltype(YR_TechnoReaderV1::read_actor_type) actorType_{};
    decltype(YR_TechnoReaderV1::read_condition) condition_{};
    decltype(YR_TechnoReaderV1::read_link) link_{};
    decltype(YR_TechnoReaderV1::read_house) house_{};

    template<class View,class Callback,class... Args>
    static int32_t Snapshot(View& out,Callback call,Args... args) noexcept {
        const int32_t status=call?call(args...,&out.value):Unavailable;
        if (status!=YR_TECHNO_OK) out={};
        return status;
    }

public:
    Reader() = default;
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    // Bind only during connect. Check both the registered prefix and the
    // reported table length before dereferencing each optional callback.
    void Connect(const YR_ServicesV1* registry) noexcept {
        Disconnect();
        if (!CanQuery(registry)) return;
        const auto find = [registry](uint32_t bytes) {
            return FindV1<YR_TechnoReaderV1>(registry,YR_TECHNO_READER_SERVICE,bytes);
        };
        constexpr uint32_t base = offsetof(YR_TechnoReaderV1, read) + sizeof(basic_);
        const auto* table = find(base);
        if (!table || !table->read) return;
        basic_ = table->read;
        const auto present = [&](uint32_t bytes) {
            return table->struct_size >= bytes && find(bytes) == table;
        };
        if (present(offsetof(YR_TechnoReaderV1, read_effect_summary) + sizeof(effects_)))
            effects_ = table->read_effect_summary;
        if (present(offsetof(YR_TechnoReaderV1, read_type_info) + sizeof(type_))) type_ = table->read_type_info;
        if (present(offsetof(YR_TechnoReaderV1, read_foot) + sizeof(foot_))) foot_ = table->read_foot;
        if (present(offsetof(YR_TechnoReaderV1, read_relation) + sizeof(relation_))) relation_ = table->read_relation;
        if (present(offsetof(YR_TechnoReaderV1, read_cell) + sizeof(cell_))) cell_ = table->read_cell;
        if (present(offsetof(YR_TechnoReaderV1, read_area) + sizeof(area_))) area_ = table->read_area;
        if (present(offsetof(YR_TechnoReaderV1, read_status) + sizeof(status_))) status_ = table->read_status;
        if (present(offsetof(YR_TechnoReaderV1, read_economy) + sizeof(economy_))) economy_ = table->read_economy;
        if (present(offsetof(YR_TechnoReaderV1, read_pose) + sizeof(pose_))) pose_ = table->read_pose;
        if (present(offsetof(YR_TechnoReaderV1, read_owner) + sizeof(owner_))) owner_ = table->read_owner;
        if (present(offsetof(YR_TechnoReaderV1, read_ground) + sizeof(ground_))) ground_ = table->read_ground;
        if (present(offsetof(YR_TechnoReaderV1,read_session)+sizeof(session_))) session_=table->read_session;
        if (present(offsetof(YR_TechnoReaderV1,read_actor_type)+sizeof(actorType_))) actorType_=table->read_actor_type;
        if (present(offsetof(YR_TechnoReaderV1,read_condition)+sizeof(condition_))) condition_=table->read_condition;
        if (present(offsetof(YR_TechnoReaderV1,read_link)+sizeof(link_))) link_=table->read_link;
        if (present(offsetof(YR_TechnoReaderV1,read_house)+sizeof(house_))) house_=table->read_house;
    }
    void Disconnect() noexcept {
        basic_ = nullptr;
        effects_ = nullptr;
        type_ = nullptr;
        foot_ = nullptr;
        relation_ = nullptr;
        cell_ = nullptr;
        area_ = nullptr;
        status_ = nullptr;
        economy_ = nullptr;
        pose_ = nullptr;
        owner_ = nullptr;
        ground_ = nullptr;
        session_=nullptr;
        actorType_=nullptr;
        condition_=nullptr;
        link_=nullptr;
        house_=nullptr;
    }

    int32_t Read(const YR_TechnoRefV1* ref, int32_t expected, YR_TechnoSnapshotV1* out) const noexcept {
        if (!out) return YR_TECHNO_INVALID;
        *out = {};
        if (!ref) return YR_TECHNO_INVALID;
        if (!basic_) return Unavailable;
        const int32_t status = basic_(ref, expected, out);
        if (status != YR_TECHNO_OK && status != YR_TECHNO_LIMBO) *out = {};
        return status;
    }
    int32_t Read(const YR_TechnoRefV1& ref, TechnoView& out, int32_t expected = YR_TECHNO_ANY_TYPE) const noexcept {
        return Read(&ref, expected, &out.value);
    }
    ObjectView ReadObject(YR_TechnoRefV1 ref, int32_t expected = YR_TECHNO_ANY_TYPE) const noexcept {
        ObjectView out;
        out.status = Read(ref, out.techno, expected);
        if (out.Known()) out.ref = ref;
        return out;
    }
    ObjectView Refresh(const ObjectView& previous) const noexcept {
        return previous.Known() ? ReadObject(previous.ref, previous.techno.TypeIndex()) : ObjectView{};
    }
    int32_t ReadFoot(const YR_TechnoRefV1& ref, FootView& out, int32_t expected = YR_TECHNO_ANY_TYPE) const noexcept {
        out = {};
        if (!foot_) return Unavailable;
        const int32_t status = foot_(&ref, expected, &out.value);
        if (status != YR_TECHNO_OK) out = {};
        return status;
    }
    int32_t ReadType(int32_t kind, int32_t index, char* label, uint32_t capacity, TypeView& out) const noexcept {
        out = {};
        if (!label || !capacity) return YR_TECHNO_INVALID;
        label[0] = 0;
        if (!type_) return Unavailable;
        const auto status = type_(kind, index, label, capacity, &out.flags);
        if (status != YR_TECHNO_OK) { out = {}; label[0] = 0; }
        return status;
    }
    int32_t ReadRelation(const YR_TechnoRefV1& observer, const YR_TechnoRefV1& subject, HouseView& out) const noexcept {
        out = {};
        if (!relation_) return Unavailable;
        const auto status = relation_(&observer, &subject, &out.value);
        if (status != YR_TECHNO_OK) out = {};
        return status;
    }
    int32_t ReadCell(CellStruct at, int32_t layer, const YR_TechnoRefV1* observer, YR_CellSnapshotV1& out) const noexcept {
        if (!cell_) { out = {}; return Unavailable; }
        const auto status = cell_(observer, at.X, at.Y, layer, &out);
        if (status != YR_TECHNO_OK) out = {};
        else if (out.count > YR_CELL_LIMIT) { out = {}; return YR_CELL_OVERFLOW; }
        return status;
    }
    int32_t ReadArea(CellStruct at, int32_t radius, int32_t layer, const YR_TechnoRefV1* observer,
                     YR_AreaSnapshotV1& out) const noexcept {
        if (!area_) { out = {}; return Unavailable; }
        if (uint32_t(radius) > YR_AREA_RADIUS) { out = {}; return YR_TECHNO_INVALID; }
        const auto status = area_(observer, at.X, at.Y, radius, layer, &out);
        if (status != YR_TECHNO_OK) out = {};
        else if (out.count > YR_AREA_LIMIT) { out = {}; return YR_CELL_OVERFLOW; }
        return status;
    }
    int32_t ReadStatus(const YR_TechnoRefV1& ref,StatusView& out,int32_t slot=YR_STATUS_NO_SLOT,
                       int32_t expected=YR_TECHNO_ANY_TYPE) const noexcept {
        if (!status_) { out={}; return Unavailable; }
        const auto code=status_(&ref,expected,slot,&out.value);
        if (code!=YR_TECHNO_OK) out={};
        return code;
    }
    int32_t ReadEconomy(const YR_TechnoRefV1& ref,YR_OwnerEconomyV1& out) const noexcept {
        if (!economy_) { out={}; return Unavailable; }
        const auto code=economy_(&ref,&out);
        if (code!=YR_TECHNO_OK) out={};
        return code;
    }
    int32_t ReadPose(const YR_TechnoRefV1& ref,PoseView& out,int32_t expected=YR_TECHNO_ANY_TYPE) const noexcept {
        const auto code=pose_ ? pose_(&ref,expected,&out.value) : Unavailable;
        if (code!=YR_TECHNO_OK) out={};
        return code;
    }
    int32_t ReadOwner(const YR_TechnoRefV1& ref,OwnerView& out) const noexcept {
        const auto code=owner_ ? owner_(&ref,&out.value) : Unavailable;
        if (code!=YR_TECHNO_OK) out={};
        return code;
    }
    int32_t ReadGround(CellStruct at,int32_t layer,GroundView& out) const noexcept {
        const auto code=ground_ ? ground_(at.X,at.Y,layer,&out.value) : Unavailable;
        if (code!=YR_TECHNO_OK) out={};
        return code;
    }
    int32_t ReadSession(SessionView& out) const noexcept { return Snapshot(out,session_); }
    int32_t GetTechnoType(const YR_TechnoRefV1& ref,ActorTypeView& out,int32_t expected=YR_TECHNO_ANY_TYPE) const noexcept {
        const auto status=Snapshot(out,actorType_,&ref,expected);
        out.value.id[sizeof(out.value.id)-1]=0;
        return status;
    }
    int32_t ReadCondition(const YR_TechnoRefV1& ref,ConditionView& out,int32_t expected=YR_TECHNO_ANY_TYPE) const noexcept {
        return Snapshot(out,condition_,&ref,expected);
    }
    int32_t ReadLink(const YR_TechnoRefV1& ref,int32_t relation,LinkView& out) const noexcept {
        return Snapshot(out,link_,&ref,relation);
    }
    int32_t ReadHouse(uint64_t generation,int32_t slot,int32_t id,OwnerView& out) const noexcept {
        return Snapshot(out,house_,generation,slot,id);
    }
    int32_t CurrentPlayer(const SessionView& session,OwnerView& out) const noexcept {
        if (!session.HasLocalPlayer()) { out={}; return YR_TECHNO_INVALID; }
        return ReadHouse(session.value.generation,session.value.local_slot,session.value.local_id,out);
    }
    // Count distinct active effect types. Missing service/data never means zero.
    int32_t ReadEffects(const YR_TechnoRefV1& ref, int32_t& count) const noexcept {
        count = 0;
        if (!effects_) return Unavailable;
        const auto status = effects_(&ref, &count);
        if (status != YR_TECHNO_OK) count = 0;
        return status;
    }
};

// Read-only placement sample. Only inspect a handle supplied by the caller.
// Never turn missing spatial data into a stationary blocker on cell (0,0).
inline int32_t InspectFoot(const Reader& reader, const YR_TechnoRefV1* ref,
                           int32_t expected, YR_FootSnapshotV1* out) noexcept {
    if (!out) return YR_TECHNO_INVALID;
    *out = {};
    if (!ref) return YR_TECHNO_INVALID;
    FootView foot;
    const auto status = reader.ReadFoot(*ref, foot, expected);
    if (status == YR_TECHNO_OK) *out = foot.value;
    return status;
}
} // namespace YRpp
