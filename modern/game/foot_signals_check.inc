// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/cell_signals.h"
#include "unit.h"
#include "unittype.h"
#include "tagtype.h"
#include "tag.h"
#include "tevent.h"
#include "trigtype.h"
#include "trigger.h"
#include "map.h"
#include "cell.h"
#include "globals.h"
#include <array>
#include <memory>
#include <utility>

static void CheckFootSignals(HouseClass& seed)
{
    // This suite runs before a complete battlefield exists. Install only its
    // five-by-five native cell rectangle, keeping the shared world intact.
    struct MapFixture {
        const int length=Map.Array.Length();
        const Rect map=Map.MapRect,play=Map.PlayRect,local=Map.LocalRect;
        const bool active=GameActive,scenario=ScenarioActive,debug=Debug_Map;
        DynamicVectorClass<Cell> tagged;
        DynamicVectorClass<TagClass*> tags;
        YR::ECS::CellSignals::Index signals;
        std::array<CellClass,25> cells;
        std::array<CellClass*,25> previous{};
        MapFixture() {
            tagged=TaggedCellFixture::Roster();
            tags=MapTags;
            TaggedCellFixture::Roster().Clear();
            MapTags.Clear();
            signals=std::move(YR::ECS::CellSignals::State());
            YR::ECS::CellSignals::Clear();
            if (length<MAP_CELL_TOTAL) Map.Array.Resize(MAP_CELL_TOTAL);
            for (int n=length;n<MAP_CELL_TOTAL;++n) Map.Array[n]=nullptr;
            for (int y=4;y<=8;++y) for (int x=4;x<=8;++x) {
                const int n=(y-4)*5+x-4,index=x+y*MAP_CELL_W;
                previous[n]=Map.Array[index];
                cells[n].CellID=Cell(x,y);
                Map.Array[index]=&cells[n];
            }
            Map.MapRect=Rect(4,4,5,5);
            Map.PlayRect=Rect(0,0,8,8);
            Map.LocalRect=Rect(0,0,8,8);
            GameActive=true;
            ScenarioActive=false;
            Debug_Map=false;
        }
        ~MapFixture() {
            for (auto& cell:cells) if (cell.Tag) cell.Attach_Tag(nullptr);
            for (int y=4;y<=8;++y) for (int x=4;x<=8;++x)
                Map.Array[x+y*MAP_CELL_W]=previous[(y-4)*5+x-4];
            if (length<MAP_CELL_TOTAL) Map.Array.Resize(length);
            Map.MapRect=map; Map.PlayRect=play; Map.LocalRect=local;
            TaggedCellFixture::Roster()=tagged;
            MapTags=tags;
            YR::ECS::CellSignals::State()=std::move(signals);

            GameActive=active; ScenarioActive=scenario; Debug_Map=debug;
        }
    } world;
    struct Signal {
        TagTypeClass definition;
        std::unique_ptr<TagClass> tag;
        explicit Signal(const char* name):definition(name) {}
        bool Load(HouseClass& owner,TEventType event,int amount) {
            CCINIClass ini;
            char row[256];
            sprintf_s(row,"%d,Foot,%s",int(PERSISTENT),definition.Name());
            ini.Put_String("Tags",definition.Name(),row);
            sprintf_s(row,"%s,<none>,Foot,0,1,1,1,0",owner.Class->Name());
            ini.Put_String("Triggers",definition.Name(),row);
            sprintf_s(row,"1,%d,0,%d",int(event),int(HOUSE_NONE));
            ini.Put_String("Events",definition.Name(),row);
            sprintf_s(row,"1,146,11,%d,0,0,0,0,%d",int(owner.Class->House),amount);
            ini.Put_String("Actions",definition.Name(),row);
            if (!definition.Read_INI(ini) || !definition.FirstTrigger ||
                !definition.FirstTrigger->Read_INI(ini) || !definition.FirstTrigger->FirstEvent ||
                !definition.FirstTrigger->FirstAction) return false;
            definition.FirstTrigger->House=owner.Class;
            tag=std::make_unique<TagClass>(&definition);
            if (!tag->Trigger) return false;
            tag->Trigger->Enable();
            return true;
        }
        ~Signal() {
            // Tag destruction normally defers runtime trigger deletion. This
            // isolated fixture owns it and leaves no deferred queue entries.
            if (tag && tag->Trigger) {
                auto* trigger=tag->Trigger;
                tag->Unlink(trigger);
                delete trigger;
            }
        }
    } horizontal("E12FOOTH"),vertical("E12FOOTV"),zone("E12FOOTZ");
    const bool loaded=horizontal.Load(seed,TEVENT_CROSS_HORIZONTAL,2) &&
        vertical.Load(seed,TEVENT_CROSS_VERTICAL,5) && zone.Load(seed,TEVENT_ENTERS_ZONE,11);
    Check(loaded,"E12 foot crossing and zone events load real native tags and power actions");
    if (!loaded) return;

    struct Actor final : UnitClass {
        Actor(UnitTypeClass& type,HouseClass& owner) {
            Class=&type;
            Set_Owner(&owner);
            IsActive=true; IsInLimbo=false; Strength=100;
            IsOnBridge=false; IsSelected=false;
            IsInPlayfield=IsDiscoveredByPlayer=true;
            LastAdjacencyCell=Cell(0,0);
            CurrentPath=PATH_NONE;
            CurrentMission=MISSION_GUARD;
            ObjectClass::Set_Coord(Coord(Cell(6,6)));
        }
        ~Actor() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
    };
    UnitTypeClass type("E12FOOTACTOR");
    type.MaxStrength=100;
    type.MZone=MZONE_NONE;
    type.SensorsSight=0;
    Actor actor(type,seed);
    auto& entered=Map[Cell(6,6)];
    auto& across=Map[Cell(5,6)];
    auto& upright=Map[Cell(6,5)];
    across.Attach_Tag(horizontal.tag.get());
    upright.Attach_Tag(vertical.tag.get());
    zone.tag->Set_Position(Cell(7,7));
    MapTags.Add(zone.tag.get());
    entered.IsHorizontalLine=entered.IsVerticalLine=true;
    // The old horizontal scan left cellptr at (8,6), losing the entrant's
    // vertical flag. Keep that last cell unmarked to expose the regression.
    Map[Cell(8,6)].IsVerticalLine=false;
    const int power=seed.AuxiliaryPower;
    const bool recalc=seed.RecalcPower;
    actor.FootClass::Per_Cell_Process(PCP_END);
    Check(seed.AuxiliaryPower==power+18,
        "E12 one native foot entry raises horizontal, entrant-column and zone actions");
    across.Attach_Tag(nullptr);
    const int afterFirst=seed.AuxiliaryPower;
    actor.FootClass::Per_Cell_Process(PCP_END);
    Check(seed.AuxiliaryPower==afterFirst+16,
        "E12 detached horizontal tag leaves the later vertical and zone notifications intact");
    across.Attach_Tag(horizontal.tag.get());
    const int afterDetach=seed.AuxiliaryPower;
    actor.FootClass::Per_Cell_Process(PCP_END);
    Check(seed.AuxiliaryPower==afterDetach+18,
        "E12 reattached cell tag returns once without duplicating coordinate registration");
    across.Attach_Tag(nullptr);
    upright.Attach_Tag(nullptr);
    MapTags.Delete(zone.tag.get());
    seed.AuxiliaryPower=power;
    seed.RecalcPower=recalc;
}
