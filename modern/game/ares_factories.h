// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "typelist.h"

class AbstractClass;
class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class CRCEngine;
class HouseClass;
class TechnoClass;
class TechnoTypeClass;

namespace AresFactories {
TechnoTypeClass *LookupType(char const *name);
// Building masks use building IDs. Mixed academy masks interleave the four type registries.
struct Mask {
    TypeList<unsigned> Words;
    Mask() = default;
    explicit Mask(NoInitClass const &x) : Words(x) {}
    void Read(CCINIClass const &ini, char const *section, char const *key, bool mixed, bool cloneSource = false);
    void Detach(int id);
    bool Contains(int id) const;
    void DetachType(AbstractClass const &type);
    bool ContainsType(AbstractClass const &type) const;
    bool Any() const { return Words.Count() != 0; }
    void CRC(CRCEngine &crc) const;
};

struct Product {
    Mask BuiltAt, ClonedAt;
    TechnoTypeClass const *ClonedAs;
    double PlantMultiplier;
    bool Cloneable;
    Product() : ClonedAs(nullptr), PlantMultiplier(1.0), Cloneable(true) {}
    explicit Product(NoInitClass const &x) : BuiltAt(x), ClonedAt(x) {}
    void Read(CCINIClass const &ini, TechnoTypeClass const &type);
    void Detach(AbstractClass const *target);
    HRESULT Load(IStream *stream);
    HRESULT Save(IStream *stream) const;
    void CRC(CRCEngine &crc) const;
};

struct Facility {
    Mask Types, Ignore;
    float Infantry, Aircraft, Vehicle, Building;
    bool ExplicitOnly, VehicleCloning, CustomSource;
    float BuildupTime, SellTime;
    int AIBaseNormal, AIInnerBase;
    int FrameDelay(int count, bool selling, float globalMinutes) const;
    bool ExtendsBase(bool fallback) const { return AIBaseNormal < 0 ? fallback : AIBaseNormal != 0; }
    bool PrefersCenter(bool cloak) const { return AIInnerBase < 0 ? cloak : AIInnerBase != 0; }
    Facility() : Infantry(0), Aircraft(0), Vehicle(0), Building(0),
        ExplicitOnly(false), VehicleCloning(false), CustomSource(false),
        BuildupTime(-1), SellTime(-1), AIBaseNormal(-1), AIInnerBase(-1) {}
    explicit Facility(NoInitClass const &) {}
    bool IsAcademy() const { return Infantry > 0 || Aircraft > 0 || Vehicle > 0 || Building > 0; }
    float Bonus(TechnoTypeClass const &type,bool countryFilter=false) const;
    void Read(CCINIClass const &ini, char const *section);
    void Detach(AbstractClass const *target);
    HRESULT Load(IStream *stream);
    HRESULT Save(IStream *stream) const;
    void CRC(CRCEngine &crc) const;
};

bool Allows(BuildingTypeClass const &factory, TechnoTypeClass const &type);
bool IsCloner(BuildingTypeClass const &type);
bool CanClone(BuildingTypeClass const &building, TechnoTypeClass const &type);
void Promote(TechnoClass &object, TechnoTypeClass const &type);
void Clone(HouseClass &owner, TechnoTypeClass const &type);
float CostFactor(TechnoTypeClass const &type, float plantFactor);
}
