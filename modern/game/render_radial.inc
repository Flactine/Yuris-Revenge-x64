// SPDX-License-Identifier: GPL-3.0-or-later
// Included by tactical.cpp. Resolve selection, range, visibility and all
// extension grants here. The rasterizer only consumes numeric ring data.
namespace YR::Display {
namespace {
struct RingSite {
    LinkQuery query;
    BuildingClass& site;
    const BuildingTypeClass* type = site.Class;
    const HouseClass* owner = site.House;
    Coord position = site.PositionCoord;
    bool active = site.IsActive, limbo = site.IsInLimbo, selected = site.IsSelected;
    explicit RingSite(BuildingClass& building) : site(building) {}

    bool Current() const
    {
        return query.Current() && site.Class == type && site.House == owner &&
            site.PositionCoord == position && site.IsActive == active &&
            site.IsInLimbo == limbo && site.IsSelected == selected;
    }
};

void Selected_Rings()
{
    const int count = CurrentObject.Count();
    if (!count) return;
    const LinkQuery query;
    for (int i = 0; i < count; ++i) {
        auto* object = CurrentObject[i];
        if (!object) continue;
        const auto current = [&] {
            return query.Current() && CurrentObject.Count() == count && CurrentObject[i] == object;
        };
        const auto* form = object->Class_Of();
        if (!current()) return;
        if (!form || !form->IsHasRadialIndicator) continue;
        if (object->Fetch_RTTI() != RTTI_BUILDING && object->Is_Techno()) {
            auto* unit = static_cast<TechnoClass*>(object);
            const auto* owner = unit->House;
            if (unit->Deactivated || !owner || !owner->Is_Player_Control()) continue;
            const auto* type = static_cast<const TechnoTypeClass*>(form);
            int radius = type->RadialIndicatorRadius;
            if (radius < 0) {
                if (type->GapGenerator) radius = type->GapRadiusInCells;
                else {
                    const auto* weapon = unit->GetTurretWeapon();
                    if (!current() || unit->House != owner || unit->Deactivated) return;
                    if (weapon && weapon->Weapon) radius = weapon->Weapon->Range / CELL_LEPTON_W;
                }
            }
            if (radius > 0) {
                const auto center = unit->Center_Coord();
                if (!current() || unit->TClass != type) return;
                if (!current() || unit->House != owner || unit->Deactivated) return;
                RadialRaster(center).Draw(owner->RemapColorRGB, float(radius));
            }
        } else {
            object->Draw_Radial_Indicator(1);
            if (!current()) return;
        }
    }
}

void Placement_Rings(BuildingClass& pending, ECS::RadialPulse& pulse)
{
    const RingSite source(pending);
    if (!PlayerPtr || !source.type || !source.owner) return;
    const Cell zone = Map.ZoneCell;
    const auto current = [&] {
        return Map.PendingObjectPtr == &pending && zone == Map.ZoneCell && source.Current();
    };
    const int kind = source.type->HeapID;
    const auto enhancers = BuildingIndex::EnhancerPreview(PlayerPtr, kind, zone);
    if (!current()) return;
    for (const auto& ring : enhancers) {
        Coord at = ring.origin;
        at.Z = Map.Get_Height_GL(at);
        RadialRaster(at).Draw(PlayerPtr->RemapColorRGB, float(ring.radius));
    }

    const int range = pending.GetRadialIndicatorRange();
    if (!current() || range <= 0) return;
    RGBClass color = source.owner->RemapColorRGB;
    color.Adjust(pulse.Next(), RGBClass(0,0,0));
    RadialRaster(Map[zone].Cell_Coord()).Draw(color, float(range));

    // Preserve the player's physical list order, including ties, inactive
    // slots and the original distance truncation. Re-read range permission
    // only for the winners. A callback may edit or replace the roster.
    auto& roster = PlayerPtr->Buildings;
    using Cursor = ECS::BuildableSlots::Cursor;
    const int limit = roster.Count();
    if (!limit) return;
    Cursor cursor{limit};
    ECS::NearestRings nearest;
    const auto valid = [&] {
        return current() && roster.Count() == limit && BuildingIndex::PlacementCurrent(*PlayerPtr, cursor);
    };
    const auto eligible = [&](const BuildingClass* b) {
        return b && b != &pending && b->IsActive && b->Class == source.type;
    };
    const auto scan = [&](bool submit) {
        for (;;) {
            const int slot = BuildingIndex::NextPlacementSlot(*PlayerPtr, kind, cursor);
            if (slot < 0) return true;
            auto* b = roster[slot];
            if (!eligible(b)) continue;
            const auto center = b->Center_Coord();
            if (!valid() || roster[slot] != b || !eligible(b)) return false;
            const int distance = zone.Distance_To(center.As_Cell());
            if (!submit) nearest.Consider(slot, distance, range);
            else if (distance == nearest.nearest) {
                b->Draw_Radial_Indicator(0);
                if (!valid()) return false;
            }
        }
    };
    if (!scan(false) || !nearest.count) return;
    if (nearest.Overflow()) {
        cursor.last = -1;
        cursor.next = 0;
        scan(true);
        return;
    }
    for (int i = 0; i < nearest.count; ++i) {
        auto* b = roster[nearest.slots[i]];
        if (!eligible(b)) continue;
        b->Draw_Radial_Indicator(0);
        if (!valid()) return;
    }
}

void Super_Rings(const SuperWeaponTypeClass& type, ECS::RadialPulse& pulse)
{
    const float range = type.Range;
    if (!(range > 0) || !PlayerPtr) return;
    const auto position = Map[Map.ZoneCell].Cell_Coord();
    const Coord at(position.X + (2 - CELL_LEPTON_W / 2), position.Y + (2 - CELL_LEPTON_H / 2), position.Z);
    RadialRaster raster(at);
    pulse.Next();
    const auto color = PlayerPtr->RemapColorRGB;
    const RGBClass black(0,0,0);
    const int mult = type.LineMultiplier;
    if (mult > 0) {
        auto fade = pulse;
        const float end = mult * range;
        if (!(end < float(INT_MAX))) return;
        for (int line = 0; line <= end; ++line) {
            auto tint = color;
            tint.Adjust(fade.Next(), black);
            raster.Draw(tint, float(line) / mult, false, true, false, false);
        }
    } else {
        auto tint = color;
        tint.Adjust(pulse.level, black);
        raster.Draw(tint, range);
    }
}
} // namespace

void Draw_Building_Radial(BuildingClass& building, bool sweep)
{
    const RingSite source(building);
    if (!source.type || !source.owner || !building.IsOn) return;
    const int range = building.GetRadialIndicatorRange();
    if (range <= 0 || !source.Current() || !building.IsOn) return;
    if (!GameExtensions::Battle::Ring(building, source.owner->Is_Player_Control()) ||
        !source.Current() || !building.IsOn) return;
    const auto at = building.Center_Coord();
    if (!source.Current() || !building.IsOn) return;
    RadialRaster raster(at);
    const auto color = source.owner->RemapColorRGB;
    if (source.type->ConcentricRadialIndicator) raster.Concentric(color, range, timeGetTime());
    else raster.Draw(color, float(range), sweep);
}

void RadialRaster::Concentric(const RGBClass& base, int range, unsigned clock) const
{
    const unsigned pulse = (clock >> 1) & 0x3ff;
    if (!(pulse & 0x200)) {
        auto color = base;
        if (!(pulse & 0x100)) color.Adjust(~pulse & 0xff, RGBClass(255,255,255));
        Draw(color, float(range), false, false);
    }
    const double radius = (double(range) + 0.5) / fastmath::sqrt(2.0) * 60.0;
    if (!(radius > 0 && radius <= INT_MAX / 2)) return;
    const auto size = (std::uint64_t(radius) * pulse) >> 10;
    if (size > 32) Draw(base, float(size), false, false, true);
}

void Draw_Radial_Views(RadialPulses& pulses)
{
    if (!LogicalSurface || !TacticalMap) return;
    Selected_Rings();
    if (!Options.ActionLines || !PlayerPtr) return;
    auto* pending = Map.PendingObjectPtr;
    if (pending && pending->Fetch_RTTI() == RTTI_BUILDING)
        Placement_Rings(*static_cast<BuildingClass*>(pending), pulses.placement);
    else if (unsigned(Map.IsTargettingMode) < unsigned(SuperWeaponTypes.Count())) {
        if (const auto* type = SuperWeaponTypes[Map.IsTargettingMode]) Super_Rings(*type, pulses.super);
    }
}
} // namespace YR::Display
