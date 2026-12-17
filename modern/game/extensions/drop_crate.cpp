// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "drop_crate.h"
#include "drop_crate_api.h"
#include "map_rules.h"
#include "mission_actions.h"
#include "service_lookup.h"
#include "globals.h"
#include "_map.h"
#include "_rules.h"
#include "_tactica.h"
#include "map.h"
#include "cell.h"
#include "rules.h"
#include "overtype.h"
#include "techno.h"
#include "taction.h"
#include "trigger.h"
#include "tag.h"

namespace GameExtensions::DropCrate {
namespace {
static_assert(CRATE_COUNT == 19);
const PhobosDropCrateV1* Api()
{
    const auto* api = Lookup<PhobosDropCrateV1>(PH_DROP_CRATE_SERVICE,1);
    return api && api->semantics == 1 && api->parse && api->override_value && api->place ? api : nullptr;
}

struct Placement { Cell origin; CrateClass* slot; };

int32_t __cdecl TryDrop(void* context,int32_t dx,int32_t dy,int32_t powerup)
{
    auto& state = *static_cast<Placement*>(context);
    if (unsigned(powerup) >= CRATE_COUNT || dx < -9 || dx > 9 || dy < -9 || dy > 9) return -1;
    const Cell position(state.origin.X + dx, state.origin.Y + dy);
    if (position == CELL_NONE || !Map.Is_Valid(position) || !Map.In_Local_Radar(position)) return 0;
    auto& cell = Map[position];
    if (cell.Overlay != OVERLAY_NONE || cell.Ramp > 4 || cell.Cell_Terrain(false)) return 0;
    const bool water = cell.Land_Type() == LAND_WATER;
    const auto* image = water ? Rule->WaterCrateImg : Rule->WoodCrateImg;
    if (!image || !image->IsCrate || !cell.Is_Clear_To_Move(water ? SPEED_FLOAT : SPEED_TRACK,false,false))
        return 0;
    // Create_Crate registers the lifetime and redraw. Check the actual overlay
    // before writing its payload. Never run Nearby_Location per candidate.
    if (!state.slot->Create_Crate(position)) return 0;
    if (cell.Overlay != image->HeapID) {
        // Native Put_Crate can report success when Overlay::Mark was refused.
        state.slot->Remove_It();
        return 0;
    }
    cell.OverlayData = static_cast<unsigned char>(powerup);
    return 1;
}
}

bool Available() { return Api() && MissionActions::Available(); }

int Parse(const char* name)
{
    const auto* api = Api();
    const int value = api ? api->parse(name) : -1;
    return unsigned(value) < CRATE_COUNT ? value : -1;
}

void Execute(const TActionClass& action, TriggerClass* trigger)
{
    if (!trigger || !trigger->Class || !MapRules::Active() || !Available()) return;
    int32_t value{};
    if (Api()->override_value(action.Data.Value,action.TriggerRect.X,&value) != 1 ||
        value < -2 || value >= CRATE_COUNT) return;
    // One low-frequency map action can affect distinct tags sharing a trigger
    // definition. The engine keeps no tag-to-Techno membership index.
    for (int i = 0; i < Technos.Count(); ++i) {
        auto* object = Technos[i];
        if (!object || !object->Tag) continue;
        int remaining = Triggers.Count();
        for (auto* link = object->Tag->Trigger; link && remaining-- > 0; link = link->LinkedTo) {
            if (link->Class != trigger->Class) continue;
            object->DropCrateOverride = static_cast<signed char>(value);
            break;
        }
    }
}

int Selected(const TechnoClass& object)
{
    if (object.DropCrateOverride == -2) return Default(object.Techno_Type_Class());
    if (object.DropCrateOverride < 0 || !MapRules::Active() || !Available()) return -1;
    return object.DropCrateOverride;
}

void OnDeath(const TechnoClass& object)
{
    if (!GameActive || !TacticalMap || !Rule || object.IsInLimbo || object.Transporter) return;
    const int value = Selected(object);
    if (value < 0) return;
    const Cell origin = object.PositionCoord.As_Cell();
    if (!Map.Is_Valid(origin)) return;
    Placement state{origin,Map.Free_Crate_Slot()};
    if (state.slot) Api()->place(&state,value,TryDrop);
}
}
