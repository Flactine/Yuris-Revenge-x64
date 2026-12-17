// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

class FactoryClass;
class HouseClass;
class ObjectTypeClass;
class TechnoClass;
class TechnoTypeClass;

// Derived simulation state. Never serialized or used as network identity.
namespace ProductionIndex {
void Register(FactoryClass &factory);
void Remove(FactoryClass &factory);
void ProductChanged(FactoryClass &factory);
void Converted(TechnoClass &product);
FactoryClass *Producing(HouseClass const &owner, ObjectTypeClass const *type);
FactoryClass *Gatherer(HouseClass const &owner);
FactoryClass *ProductFactory(TechnoClass const &product);
bool InProduction(TechnoClass const &product);
void AdjustQueue(FactoryClass &factory, TechnoTypeClass const &type, int delta);
int Waiting(FactoryClass const &factory, TechnoTypeClass const *type);
int Hidden(HouseClass const &owner, int id);
std::int64_t Pads(HouseClass const &owner, FactoryClass const *factory);
void InvalidatePads();
void Forget(HouseClass const &owner);
void Clear();
void Rebuild();
}
