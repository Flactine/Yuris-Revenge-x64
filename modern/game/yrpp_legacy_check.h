#pragma once

#include <span>
#include <vector>

// Test-only adaptation of Phobos-Mix contributors' GPLv3 code:
// src/Ext/BuildingType/Body.cpp, BuildingTypeExt::CleanUpBuildingSpace,
// Step 1 (c88edc51c47d80d225f95ae538d5a8ad68013a44, lines 245-287).
// Original license: Phobos-Mix/LICENSE.md (GNU GPL version 3).
// Changes: foundation/cell linked lists are supplied as ordered rows; minimal
// value shims replace engine objects. Output pointers become IDs. Cell tracking
// and infantry counts, used only by later steps, are omitted. No sorting,
// deduplication, ownership check, destination search or orders are added.
// This is a Step 1 replay oracle, not a full x86 placement implementation:
// caller-side foundation/eligibility checks and Steps 2-4 are outside its scope.
// The linear pass is necessary to replay every supplied occupancy occurrence;
// test calls only, no runtime scan or persistent cache.
namespace YRppLegacyCheck {
struct Row {
    int id;
    bool infantry;
    bool vehicle;
    bool child;
    bool buildable;
    bool except;
    int speed;
    bool moving;
};

namespace Detail {
enum class AbstractType { Other, Infantry, Unit };
struct TypeExt { bool CanBeBuiltOn; };
struct Loco {
    bool moving;
    bool Is_Moving() const { return moving; }
};
struct FootClass {
    const Row& row;
    TypeExt type;
    Loco loco;
    const Loco* Locomotor;
    explicit FootClass(const Row& r)
        : row(r), type{r.buildable}, loco{r.moving}, Locomotor(&loco) {}
    AbstractType WhatAmI() const {
        return row.infantry ? AbstractType::Infantry
            : row.vehicle ? AbstractType::Unit : AbstractType::Other;
    }
    const TypeExt* GetTechnoType() const { return &type; }
    int GetCurrentSpeed() const { return row.speed; }
};
struct TechnoExt {
    static bool DoesntOccupyCellAsChild(const FootClass* p) { return p->row.child; }
};
struct TechnoTypeExt {
    static const TypeExt* Fetch(const TypeExt* p) { return p; }
};
}

// Rows must already follow foundation order and each cell's object-chain order.
// infantry/vehicle model mutually exclusive WhatAmI results. child is the
// RESULT of DoesntOccupyCellAsChild, not simply an attachment flag. except
// models pointer identity with pExceptTechno. Preserve repeated occurrences.
inline std::vector<int> Select(std::span<const Row> rows)
{
    using namespace Detail;
    std::vector<int> result;
    for (const auto& row : rows) {
        FootClass object(row);
        const auto pObject = &object;
        const auto absType = pObject->WhatAmI();
        if (absType == AbstractType::Infantry || absType == AbstractType::Unit) {
            const auto pFoot = static_cast<const FootClass*>(pObject);
            if (TechnoExt::DoesntOccupyCellAsChild(pFoot))
                continue;
            const FootClass* pExceptTechno = row.except ? pFoot : nullptr;
            if (!TechnoTypeExt::Fetch(pFoot->GetTechnoType())->CanBeBuiltOn && pFoot != pExceptTechno) { // No need to check house
                if (pFoot->GetCurrentSpeed() <= 0 || !pFoot->Locomotor->Is_Moving()) {
                    result.push_back(row.id);
                }
            }
        }
    }
    return result;
}
}
