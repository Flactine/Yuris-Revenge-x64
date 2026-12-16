// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "game/common_scenario.h"
#include "house.h"
#include "techtype.h"
#include "factory.h"
#include <climits>

namespace YR::Common {
// Heap indices are local to a category. Keep the counter family explicit
// at the call site. Peek never reserves a missing entry.
struct TypeKey {
    RTTIType category;
    int id;
    int UnscoredIndex() const {
        if (id < 0 || id >= INT_MAX / 4) return -1;
        switch (category) {
        case RTTI_INFANTRYTYPE: return 4 * id;
        case RTTI_UNITTYPE: return 4 * id + 1;
        case RTTI_AIRCRAFTTYPE: return 4 * id + 2;
        case RTTI_BUILDINGTYPE: return 4 * id + 3;
        default: return -1;
        }
    }
    static TypeKey From(const TechnoTypeClass& type) {
        if (!Detail::OnThread()) return {RTTI_NONE, -1};
        return {type.Fetch_RTTI(), type.Fetch_Heap_ID()};
    }
};

// Tracking_Add excludes DontScore and IsInsignificant. Limbo retains
// ownership. Conversion moves the count to the new type, not its deploy pair.
inline int Owned(const HouseClass& owner, TypeKey type) {
    if (!Detail::OnThread()) return 0;
    switch (type.category) {
    case RTTI_INFANTRYTYPE: return owner.IQuantity.Peek(type.id);
    case RTTI_UNITTYPE: return owner.UQuantity.Peek(type.id);
    case RTTI_AIRCRAFTTYPE: return owner.AQuantity.Peek(type.id);
    case RTTI_BUILDINGTYPE: return owner.BQuantity.Peek(type.id);
    default: return 0;
    }
}

// Tracking_Active_Add excludes DontScore and technicians. A temporary
// departure releases this count without changing the owned count.
inline int Active(const HouseClass& owner, TypeKey type) {
    if (!Detail::OnThread()) return 0;
    switch (type.category) {
    case RTTI_INFANTRYTYPE: return owner.AIQuantity.Peek(type.id);
    case RTTI_UNITTYPE: return owner.AUQuantity.Peek(type.id);
    case RTTI_AIRCRAFTTYPE: return owner.AAQuantity.Peek(type.id);
    case RTTI_BUILDINGTYPE: return owner.ABQuantity.Peek(type.id);
    default: return 0;
    }
}

// Cumulative deliveries, independent of the current factory product.
inline int Produced(const HouseClass& owner, TypeKey type) {
    if (!Detail::OnThread()) return 0;
    switch (type.category) {
    case RTTI_INFANTRYTYPE: return owner.PIQuantity.Peek(type.id);
    case RTTI_UNITTYPE: return owner.PUQuantity.Peek(type.id);
    case RTTI_AIRCRAFTTYPE: return owner.PAQuantity.Peek(type.id);
    case RTTI_BUILDINGTYPE: return owner.PBQuantity.Peek(type.id);
    default: return 0;
    }
}

// Current product only, including completed items waiting for placement.
// A factory may have queued orders or a partially initialized product.
inline bool CurrentProduct(const FactoryClass& factory, const TechnoTypeClass& type) {
    if (!Detail::OnThread()) return 0;
    const auto* product = factory.Get_Object();
    return product && product->TClass == &type;
}

inline int TriggerCount(const HouseClass& owner, const TechnoTypeClass& type) {
    if (!Detail::OnThread()) return 0;
    if (type.DontScore || type.IsInsignificant) {
        int key = TypeKey::From(type).UnscoredIndex();
        return key >= 0 && key < owner.UnscoredTypes.Count() ? owner.UnscoredTypes[key] : 0;
    }
    return Owned(owner, TypeKey::From(type));
}
} // namespace YR::Common
