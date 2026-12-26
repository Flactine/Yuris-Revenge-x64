// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class HouseClass;
class TechnoTypeClass;
class FactoryClass;
class BuildingClass;

namespace YR::Common::Production {
enum class Reason { Allowed, MissingPrerequisite, NoFactory, Restricted, AtLimit, QueueLimit, BuildingBusy };
Reason Prerequisites(HouseClass const &, TechnoTypeClass const &);
Reason Build(HouseClass const &, TechnoTypeClass const &, bool includeInProgress);
Reason Limit(HouseClass &, TechnoTypeClass const &);
enum class FactoryUse { Visibility, Sidebar };
struct Producer { BuildingClass const *Site; Reason Status; };
Producer FindProducer(HouseClass &, TechnoTypeClass const &, FactoryUse);
bool CameoPreview(HouseClass&,TechnoTypeClass const&);
Reason Visible(HouseClass &, TechnoTypeClass const &);
Reason Sidebar(HouseClass &, TechnoTypeClass const &, bool buildingBusy);

enum class Phase { Empty, Queued, Running, Suspended, Ready };
// Start arms a timer. Even Started means that the first debit is still
// pending until AI advances the stage. WaitingForFunds is also running.
enum class StartResult { Rejected, Started, WaitingForFunds, Held };
enum class Delivery { Pending, Mobile, Building, Upgrade, Special };
struct Cancellation { int Removed; int Refund; };
// Queue offsets are synchronous positions, invalidated by every queue mutation.
// Active orders are identified by the factory's current object.
}
