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
// Derived global production clocks. Local producer lanes have their own tick.
void ClockChanged(FactoryClass &factory);
void AwaitChange(FactoryClass &factory);
void RulesChanged();
int Advance();
void Retime(HouseClass const &owner);
void CancelOwner(HouseClass &owner);
FactoryClass* Independent(const HouseClass&) noexcept;
bool BindIndependent(FactoryClass&) noexcept;
void CancelIndependent(const HouseClass&);
void StopIndependent();
bool ValidateIndependent(bool (*registered)(std::uint64_t)) noexcept;
bool DefenseBusy(HouseClass const& owner);
void Remove(FactoryClass &factory);
void ProductChanged(FactoryClass &factory);
void Converted(TechnoClass &product);
FactoryClass *Producing(HouseClass const &owner, ObjectTypeClass const *type);
FactoryClass *Gatherer(HouseClass const &owner);
FactoryClass *ProductFactory(TechnoClass const &product);
bool InProduction(TechnoClass const &product);
// Read-only, synchronous observer UI. Do not mutate the order index from visit.
int DeploymentStage(HouseClass const &, TechnoTypeClass const &);
void VisitProgress(HouseClass const &owner, void (*visit)(TechnoTypeClass const &, int));
void AdjustQueue(FactoryClass &factory, TechnoTypeClass const &type, int delta);
int Waiting(FactoryClass const &factory, TechnoTypeClass const *type);
int QueuedCores(FactoryClass &factory);
int Hidden(HouseClass const &owner, int id);
std::int64_t Pads(HouseClass const &owner, FactoryClass const *factory);
void InvalidatePads();
void ConfigurePreorderDocks(bool enabled);
void Forget(HouseClass const &owner);
void Clear();
void Rebuild();
}
