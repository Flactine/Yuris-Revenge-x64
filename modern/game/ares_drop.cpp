// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_drop.h"
#include "_rules.h"
#include "rules.h"
#include "airctype.h"
#include "animtype.h"
#include "cargo.h"
#include "ccini.h"
#include "foot.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infatype.h"
#include "side.h"
#include "swizzle.h"
#include "unittype.h"

namespace AresDrop {
void ReadUnits(CCINIClass const &ini, char const *section, char const *key, Units &units)
{
    char line[INIClass::MAX_LINE_LENGTH];
    units.Clear();
    if (!ini.Get_String(section, key, "", line, sizeof(line))) return;
    char *ctx = nullptr;
    for (auto *name = strtok_s(line, ", \t", &ctx); name; name = strtok_s(nullptr, ", \t", &ctx)) {
        // A missing type still occupies its count slot. Never create dummy infantry.
        const int inf = InfantryTypeClass::From_Name(name);
        if (inf >= 0 && inf < InfantryTypes.Count()) units.Add(InfantryTypes[inf]);
        else {
            const int id = UnitTypeClass::From_Name(name);
            units.Add(id >= 0 && id < UnitTypes.Count() ? UnitTypes[id] : nullptr);
        }
    }
}

AnimTypeClass const *ReadChute(CCINIClass const &ini, char const *section, AnimTypeClass const *fallback)
{
    char name[128];
    if (!ini.Get_String(section, "Parachute.Anim", "", name, sizeof(name))) return fallback;
    const int id = AnimTypeClass::From_Name(name);
    return id >= 0 && id < AnimTypes.Count() ? AnimTypes[id] : nullptr;
}

void Defaults::Read(CCINIClass const &ini, char const *section)
{
    char name[128];
    if (ini.Get_String(section, "ParaDrop.Aircraft", "", name, sizeof(name))) {
        const int id = AircraftTypeClass::From_Name(name);
        Aircraft = id >= 0 && id < AircraftTypes.Count() ? AircraftTypes[id] : nullptr;
    }
    Animation = ReadChute(ini, section, Animation);
    if (ini.Is_Present(section, "ParaDrop.Types") && ini.Is_Present(section, "ParaDrop.Num")) {
        Units types;
        ReadUnits(ini, section, "ParaDrop.Types", types);
        auto counts = ini.Get_IntList(section, "ParaDrop.Num", TypeList<int>());
        if (types.Count() == counts.Count()) {
            Types = types;
            Counts = counts;
        }
    }
}

void Defaults::Detach(AbstractClass const *target)
{
    if (target == Aircraft) Aircraft = nullptr;
    if (target == Animation) Animation = nullptr;
    if (target->Fetch_RTTI() == RTTI_INFANTRYTYPE || target->Fetch_RTTI() == RTTI_UNITTYPE)
        for (int i = 0; i < Types.Count(); ++i) if (Types[i] == target) Types[i] = nullptr;
}

void Defaults::CRC(CRCEngine &crc) const
{
    crc(Aircraft ? int(Aircraft->HeapID) : -1);
    crc(Animation ? int(Animation->HeapID) : -1);
    crc(Types.Count());
    for (int i = 0; i < Types.Count(); ++i) {
        crc(Types[i] ? int(Types[i]->Fetch_RTTI()) : -1);
        crc(Types[i] ? Types[i]->Fetch_Heap_ID() : -1);
        crc(Counts[i]);
    }
}

void Defaults::Clear()
{
    Types.Clear();
    Counts.Clear();
}

HRESULT Defaults::Save(IStream *stream) const
{
    auto hr = Types.Save(stream);
    return FAILED(hr) ? hr : Counts.Save(stream);
}

HRESULT Defaults::Load(IStream *stream)
{
    auto hr = Types.Load(stream);
    if (FAILED(hr) || FAILED(hr = Counts.Load(stream))) return hr;
    if (Types.Count() != Counts.Count()) return E_FAIL;
    Swizzle_Pointer(&Aircraft);
    Swizzle_Pointer(&Animation);
    for (int i = 0; i < Types.Count(); ++i) Swizzle_Pointer(&Types[i]);
    return S_OK;
}

AircraftTypeClass const *Plane(HouseClass const &owner)
{
    if (owner.Class && owner.Class->Drop.Aircraft) return owner.Class->Drop.Aircraft;
    auto *side = owner.Side_Defaults();
    return side && side->Drop.Aircraft ? side->Drop.Aircraft : Rule->DefaultDropPlane;
}

AnimTypeClass const *Chute(HouseClass const *owner, TechnoTypeClass const *type)
{
    if (type && type->ParachuteAnim) return type->ParachuteAnim;
    if (owner && owner->Class && owner->Class->Drop.Animation) return owner->Class->Drop.Animation;
    auto *side = owner ? owner->Side_Defaults() : nullptr;
    return side && side->Drop.Animation ? side->Drop.Animation : Rule->Parachute;
}

Manifest Resolve(HouseClass const &owner, bool american)
{
    if (american) return {nullptr, &Rule->AmerParaDropInf, &Rule->AmerParaDropNum};
    auto *side = owner.Side_Defaults();
    const auto *drop = owner.Class ? &owner.Class->Drop : nullptr;
    if ((!drop || !drop->Types.Count()) && side) drop = &side->Drop;
    if (drop && drop->Types.Count()) return {&drop->Types, nullptr, &drop->Counts};
    switch (owner.Class ? int(owner.Class->Side) : 0) {
        case 1: return {nullptr, &Rule->SovParaDropInf, &Rule->SovParaDropNum};
        case 2: return {nullptr, &Rule->YuriParaDropInf, &Rule->YuriParaDropNum};
        default: return {nullptr, &Rule->AllyParaDropInf, &Rule->AllyParaDropNum};
    }
}

int Manifest::Size() const
{
    if (!Counts || Counts->Count() != (Mixed ? Mixed->Count() : Infantry ? Infantry->Count() : 0) ||
        First < 0 || First > Counts->Count()) return 0;
    int available = Counts->Count() - First;
    return Length < 0 ? available : Length <= available ? Length : 0;
}

TechnoTypeClass const *Manifest::At(int i) const
{
    if (i < 0 || i >= Size()) return nullptr;
    return Mixed ? (*Mixed)[First + i] : (*Infantry)[First + i];
}

bool Manifest::LoadCargo(HouseClass &owner, CargoClass &cargo) const
{
    // Attach the complete chain once. Repeated Attach would recount every earlier passenger.
    FootClass *head = nullptr;
    for (int i = Size() - 1; i >= 0; --i) {
        auto *type = At(i);
        if (!type) continue;
        for (int n = (*Counts)[First + i]; n > 0; --n) {
            auto *unit = static_cast<FootClass *>(type->Create_One_Of(&owner));
            if (!unit) break;
            unit->Limbo();
            unit->Next = head;
            head = unit;
        }
    }
    if (!head) return false;
    cargo.Attach(head);
    return true;
}
}
