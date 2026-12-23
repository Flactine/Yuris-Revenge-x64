// SPDX-License-Identifier: GPL-3.0-or-later
// Included by display.cpp. Only touch the local orders emitted by one click,
// before packet construction. Replays and remote peers consume the final cells.
namespace
{
void Assign_Group_Cells(int first, Cell goal)
{
	constexpr int capacity = 256, span = 30, search = 6;
	const int count = OutList.Count - first;
	if (count < 2 || count > capacity || !PlayerPtr || !Map.In_Local_Radar(goal)) return;
#ifdef YR_PATH_BENCHMARK
	if (PathBench::Traffic::originalSlots) return;
#endif
	// Reveal_The_Map marks the map as explored but may leave old fog
	// flags on individual tiles. Never read terrain through active fog.
	const bool fog = Scen && Scen->Special.IsFogOfWar && !PlayerPtr->IsVisionary;
	const auto visible = [fog](const CellClass& tile) {
		return tile.IsMapped && (!fog || !tile.IsFogged);
	};
	auto& center = Map[goal];
	if (!visible(center) || center.IsUnderBridge || center.Ramp ||
		center.Passability != PASSABLE_LAND || center.Cell_Occupier())
		return;

	struct Member {
		const TechnoTypeClass* type;
		int zone;
		Cell slot;
	};
	Member group[capacity];
	bool vehicle = false, moving = false;
	int zones[MZONE_COUNT];
	unsigned cached = 0;
	static_assert(MZONE_COUNT <= 32);
	int x0 = MAP_CELL_W, x1 = 0, y0 = MAP_CELL_H, y1 = 0;
	const TargetClass clicked(goal);
	for (int i = first; i < OutList.Count; ++i) {
		auto& event = OutList[i];
		if (event.Type != EventClass::MEGAMISSION || event.ID != PlayerPtr->HeapID) return;
		auto& data = event.Data.MegaMission;
		if (data.Mission != MISSION_MOVE || data.IsPlanningEvent || data.Target.Is_Valid() ||
			data.Follow.Is_Valid() || data.Destination.RTTI != RTTI_CELL || data.Destination.ID != clicked.ID)
			return;
		auto* actor = data.Whom.As_Techno();
		if (!actor || !actor->IsActive || actor->IsInLimbo || actor->House != PlayerPtr ||
			actor->IsOnBridge || actor->IsInTransport ||
			(actor->RTTI != RTTI_UNIT && actor->RTTI != RTTI_INFANTRY)) return;
		auto* u = static_cast<FootClass*>(actor);
		if (u->CurrentTube >= 0 || u->In_Air()) return;
		const auto* type = u->TClass;
		if (type->Teleporter || type->IsSubterranean || type->JumpJet) return;
		if (actor->RTTI == RTTI_UNIT) {
			auto* unit = static_cast<UnitClass*>(actor);
			if (unit->Deployed || unit->IsFollowing || unit->FollowingMe ||
				(type->Speed != SPEED_TRACK && type->Speed != SPEED_WHEEL) ||
				unit->Class->Harvester || unit->Class->Weeder || type->IsTrain) return;
			vehicle = true;
		} else if (type->Speed != SPEED_FOOT || static_cast<InfantryClass*>(actor)->IsDeployed()) return;
		Cell from = u->Get_Cell();
		// A moving driver finishes its current track before turning.
		if (actor->RTTI == RTTI_UNIT && u->Locomotion && u->Locomotion->Is_Moving_Now()) {
			const Coord head = u->Locomotion->Head_To_Coord();
			const Cell step = head.As_Cell() - from;
			if (abs(step.X) <= 1 && abs(step.Y) <= 1) {
				from = head.As_Cell();
				moving = true;
			}
		}
		if (!Map.In_Local_Radar(from)) return;
		// Both endpoints are local, non-bridge cells. The goal zone
		// stays constant for every member with this movement type.
		int zone = -1;
		const auto mode = type->MZone;
		if (mode != MZONE_NONE) {
			if (unsigned(mode) >= MZONE_COUNT) return;
			if (!(cached & (1u << mode))) {
				zones[mode] = Map.Get_Cell_Zone(&goal, mode);
				cached |= 1u << mode;
			}
			zone = zones[mode];
			if (zone != Map.Get_Cell_Zone(&from, mode)) return;
		}
		x0 = (std::min)(x0, int(from.X));
		x1 = (std::max)(x1, int(from.X));
		y0 = (std::min)(y0, int(from.Y));
		y1 = (std::max)(y1, int(from.Y));
		group[i - first] = {type, zone, from};
	}
	if (!vehicle || x1 - x0 > span || y1 - y0 > span) return;
	// For an even span, both central cells are valid anchors. Do not
	// introduce a one-cell lane change when turning through the upper one.
	const auto middle = [moving](int a, int b, int click) {
		const int low = (a + b) / 2;
		return low + (moving && ((a + b) & 1) && click == low + 1);
	};
	const Cell anchor(middle(x0, x1, goal.X), middle(y0, y1, goal.Y));
	const Cell delta = goal - anchor;
	// Leave local repositioning and clicks inside the current group alone.
	if (abs(delta.X) <= (x1 - x0 + 1) / 2 + 1 && abs(delta.Y) <= (y1 - y0 + 1) / 2 + 1) return;
	const auto legal = [&](const Member& member, Cell candidate) {
		if (!Map.In_Local_Radar(candidate)) return false;
		const auto& tile = Map[candidate];
		const auto* type = member.type;
		if (!visible(tile) || tile.IsUnderBridge || tile.Ramp ||
			tile.Height != center.Height || tile.Overlay != OVERLAY_NONE || tile.Passability != PASSABLE_LAND ||
			tile.Cell_Occupier() || !tile.Is_Clear_To_Move(type->Speed, false, false) ||
			(type->MZone != MZONE_NONE && Map.Get_Cell_Zone(&candidate, type->MZone) != member.zone))
			return false;
		return true;
	};

	// One bit per occupied depth within a file. Iterate from front to
	// back so a blocked destination shifts only that vehicle and its tail.
	const bool horizontal = abs(delta.X) >= abs(delta.Y);
	const int sign = (horizontal ? delta.X : delta.Y) > 0 ? 1 : -1;
	const Cell step(horizontal ? sign : 0, horizontal ? 0 : sign);
	static_assert(span < 32 && capacity <= 256);
	unsigned char indices[span + 1][span + 1];
	unsigned occupied[span + 1] = {};
	for (int i = 0; i < count; ++i) {
		const Cell c = group[i].slot;
		const int lane = horizontal ? c.Y - y0 : c.X - x0;
		const int depth = horizontal ? (sign > 0 ? x1 - c.X : c.X - x0) : (sign > 0 ? y1 - c.Y : c.Y - y0);
		if (occupied[lane] & (1u << depth)) return;
		occupied[lane] |= 1u << depth;
		indices[lane][depth] = static_cast<unsigned char>(i);
	}
	const int lastLane = horizontal ? y1 - y0 : x1 - x0;
	// Work away from the click, so a bank on one flank can never
	// displace the centre or push a file across the opposite flank.
	const int pivot = horizontal ? anchor.Y - y0 : anchor.X - x0;
	const int travel = abs(horizontal ? delta.X : delta.Y);
	const int depth = (horizontal ? x1 - x0 : y1 - y0) + 1;
	const int limit = (std::min)({2 * search, travel / 4, depth});
	const auto visibleWater = [visible](Cell c, SpeedType speed) {
		if (!Map.In_Local_Radar(c)) return false;
		const auto& tile = Map[c];
		return visible(tile) && !tile.IsUnderBridge &&
			tile.Land_Type() == LAND_WATER && Ground[LAND_WATER].Cost[speed] <= 0;
	};
	for (int side : {1, -1}) {
		int support = 0, setback = 0;
		unsigned ranks = 0;
		for (int lane = side > 0 ? pivot : pivot - 1; lane >= 0 && lane <= lastLane; lane += side) {
			// Keep up to three matching files abreast. A gap or a
			// different rank pattern ends the shared setback.
			if (occupied[lane] != ranks) support = 0;
			int shift = support ? setback : 0;
			if (support) --support;
			for (unsigned bits = occupied[lane]; bits; bits &= bits - 1) {
				auto& m = group[indices[lane][std::countr_zero(bits)]];
				const Cell target = m.slot + delta;
				const bool head = bits == occupied[lane];
				bool bank = head && !shift && lane != pivot && limit > search;
#ifdef YR_PATH_BENCHMARK
				bank = bank && !PathBench::Traffic::shortSlots;
#endif
				for (;;) {
					m.slot = target - Cell(step.X * shift, step.Y * shift);
					if (legal(m, m.slot)) break;
					// Only a known, continuous strip of impassable water can
					// extend the original search. Do not infer hidden blockers.
					if (bank) bank = visibleWater(m.slot, m.type->Speed);
					if (++shift > search && (!bank || shift > limit)) return;
				}
				if (bank && shift > search) {
					setback = shift;
					ranks = occupied[lane];
					support = 2;
				}
			}
		}
	}
	// Separate files never share a cell and each file's shift only
	// increases. Commit once all destinations have passed validation.
	for (int i = 0; i < count; ++i)
		OutList[first + i].Data.MegaMission.Destination = TargetClass(group[i].slot);
}
} // namespace
