// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno_ref_api.h"
#include "game/common_lifetime.h"
#include <cstddef>
struct YR_SidebarConfigV2;

namespace GameExtensions::TechnoRefs {
static_assert(sizeof(YR_TechnoRefV1) == 24 && sizeof(YR_TechnoSnapshotV1) == 16);
static_assert(offsetof(YR_TechnoReaderV1,read_effect_summary) == 16 &&
    offsetof(YR_TechnoReaderV1,read_foot) == 32 && sizeof(YR_TechnoReaderV1) == 40);
static_assert(sizeof(YR_FootSnapshotV1) == 44);
int32_t __cdecl ReadFoot(const YR_TechnoRefV1*,int32_t,YR_FootSnapshotV1*) noexcept;
void ClearTypes() noexcept;
void BindType(const YR_SidebarConfigV2&,const TechnoTypeClass&);
int32_t __cdecl EffectSummary(const YR_TechnoRefV1*,int32_t*) noexcept;
int32_t __cdecl TypeInfo(int32_t,int32_t,char*,uint32_t,uint32_t*) noexcept;

inline YR_TechnoRefV1 Make(const YR::Common::TechnoRef& ref) noexcept
{
    int kind;
    switch (ref.kind) {
        case RTTI_INFANTRY: kind = YR_TECHNO_INFANTRY; break;
        case RTTI_UNIT: kind = YR_TECHNO_UNIT; break;
        case RTTI_AIRCRAFT: kind = YR_TECHNO_AIRCRAFT; break;
        case RTTI_BUILDING: kind = YR_TECHNO_BUILDING; break;
        default: return {};
    }
    return {ref.generation,ref.registration,ref.id,kind};
}

inline YR_TechnoRefV1 Make(const TechnoClass& object) noexcept
{
    return Make(YR::Common::Reference(object));
}

// One native tracker lookup. Never expose a pointer, hold an engine borrow
// past the call, or maintain a second object registry.
inline int32_t ResolveRef(const YR_TechnoRefV1* ref, int32_t expected,
    const TechnoClass*& result,YR_TechnoSnapshotV1* out=nullptr) noexcept
{
    result = nullptr;
    if (!ref || expected < YR_TECHNO_ANY_TYPE) return YR_TECHNO_INVALID;
    RTTIType kind;
    switch (ref->kind) {
        case YR_TECHNO_INFANTRY: kind = RTTI_INFANTRY; break;
        case YR_TECHNO_UNIT: kind = RTTI_UNIT; break;
        case YR_TECHNO_AIRCRAFT: kind = RTTI_AIRCRAFT; break;
        case YR_TECHNO_BUILDING: kind = RTTI_BUILDING; break;
        default: return YR_TECHNO_INVALID;
    }
    using YR::Common::LookupStatus;
    const auto match = YR::Common::Resolve({ref->generation,ref->id,kind,ref->registration});
    switch (match.status) {
        case LookupStatus::Found: break;
        case LookupStatus::WrongPhase: return YR_TECHNO_WRONG_PHASE;
        case LookupStatus::Expired: case LookupStatus::NotRegistered: return YR_TECHNO_EXPIRED;
        default: return YR_TECHNO_INVALID;
    }
    const auto& object = *match.object;
    if (!object.IsActive || object.Strength <= 0 || object.DestructionSettled)
        return YR_TECHNO_INACTIVE;
    const auto* type = object.Techno_Type_Class();
    if (!type) return YR_TECHNO_INVALID;
    const auto key = YR::Common::TypeKey::From(*type);
    const int index = key.UnscoredIndex();
    if (index < 0 || index % 4 != ref->kind) return YR_TECHNO_INVALID;
    if (expected != YR_TECHNO_ANY_TYPE && expected != key.id) return YR_TECHNO_TYPE_CHANGED;
    result = &object;
    if (out) *out = {key.id,object.House ? object.House->Fetch_ID() : -1,object.Strength,
        object.IsInLimbo ? uint32_t(YR_TECHNO_IN_LIMBO) : 0u};
    return object.IsInLimbo ? YR_TECHNO_LIMBO : YR_TECHNO_OK;
}

inline int32_t __cdecl Read(const YR_TechnoRefV1* ref, int32_t expected,
    YR_TechnoSnapshotV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out = {};
    const TechnoClass* object{};
    return ResolveRef(ref,expected,object,out);
}

inline const YR_TechnoReaderV1* Reader() noexcept
{
    static constexpr YR_TechnoReaderV1 reader{sizeof(YR_TechnoReaderV1), Read, EffectSummary, TypeInfo, ReadFoot};
    return &reader;
}
} // namespace GameExtensions::TechnoRefs
