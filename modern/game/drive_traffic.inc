// SPDX-License-Identifier: GPL-3.0-or-later
// Included by drive.cpp in native x64 builds only.
namespace
{
inline bool Traffic_Enabled()
{
#ifdef YR_PATH_BENCHMARK
	return !PathBench::Traffic::original;
#else
	return true;
#endif
}

bool Ordinary_Drive_Order(FootClass* self)
{
	if (self->RTTI != RTTI_UNIT || self->CurrentMission != MISSION_MOVE || self->TClass->IsTrain ||
		(self->TClass->Speed != SPEED_TRACK && self->TClass->Speed != SPEED_WHEEL))
		return false;
	auto* unit = static_cast<UnitClass*>(self);
	return !unit->Class->Harvester && !unit->Class->Weeder && !unit->IsFollowing && !unit->FollowingMe &&
		   !self->TarCom && self->NavCom && self->NavCom->Fetch_RTTI() == RTTI_CELL &&
		   !self->MegaMissionIsAttackMove();
}

bool Parking_Retry(FootClass* self)
{
#ifdef YR_PATH_BENCHMARK
	if (PathBench::Traffic::noRelief || PathBench::Traffic::noConvoy) return false;
#endif
	return Traffic_Enabled() && !self->Team && !self->IsOnBridge && !self->FormationSlot &&
		!self->RouteQueue.Count() && Ordinary_Drive_Order(self) && !self->HasAnyLink() &&
		!static_cast<UnitClass*>(self)->AutoDeployCell;
}

// A hard retry is still allowed even in a fully packed queue. Space out
// subsequent searches only if no adjacent cell is free right now.
bool Boxed_In(FootClass* self)
{
	const Cell at = self->Get_Cell();
	const auto& here = Map[at];
	if (here.IsUnderBridge || here.Ramp) return false;
	for (int i = 0; i < FACING_COUNT; ++i) {
		const Cell c = Adjacent_Cell(at, FacingType(i));
		if (unsigned(c.X) >= MAP_CELL_W || unsigned(c.Y) >= MAP_CELL_H ||
			!Map.In_Local_Radar(c, true)) return false;
		auto& tile = Map[c];
		if (tile.IsUnderBridge || tile.Ramp || tile.Height != here.Height) return false;
		auto* o = tile.Cell_Occupier();
		if (!o || o == self || o->RTTI != RTTI_UNIT || !o->IsActive || o->IsInLimbo) return false;
		auto* other = static_cast<UnitClass*>(o);
		if (other->House != self->House || other->IsOnBridge) return false;
	}
	return true;
}

bool Opposite_Order(Cell c, FootClass* self, Cell step, bool deck = false, bool axial = false)
{
	if (!Map.In_Local_Radar(c, true)) return false;
	auto* o = Map[c].Cell_Occupier(deck && Map[c].IsUnderBridge);
	if (!o || o->RTTI != RTTI_UNIT || o == self) return false;
	auto* other = static_cast<UnitClass*>(o);
	if (other->House != self->House || !other->IsActive || other->IsInLimbo ||
		other->CurrentMission != MISSION_MOVE || !other->NavCom || other->NavCom->Fetch_RTTI() != RTTI_CELL)
		return false;
	Cell travel = other->NavCom->Destination_Coord().As_Cell() - c;
	if (axial && (!Ordinary_Drive_Order(other) || abs(travel.X * step.Y - travel.Y * step.X) > 2)) return false;
	return travel.X * step.X + travel.Y * step.Y < 0;
}

// Probe at most five three-cell slices, only on a potential lane change.
// A unit on the water under the bridge cannot request a lane on the deck.
bool Oncoming_Column(FootClass* self, Cell edge, Cell step, Cell right)
{
	for (int distance : {1, 4, 8, 12, 16}) {
		Cell probe = edge + Cell(step.X * (distance - 1), step.Y * (distance - 1));
		for (int i = 0; i < 3; ++i, probe = probe - right) {
			if (Opposite_Order(probe, self, step, true)) return true;
		}
	}
	return false;
}

inline bool Queue_Adjustments()
{
#ifdef YR_PATH_BENCHMARK
	return !PathBench::Traffic::prior;
#else
	return true;
#endif
}

inline bool Formation_Traffic()
{
#ifdef YR_PATH_BENCHMARK
	return !PathBench::Traffic::originalSlots;
#else
	return true;
#endif
}

inline bool Extended_Traffic()
{
#ifdef YR_PATH_BENCHMARK
	return !PathBench::Traffic::previous;
#else
	return true;
#endif
}

bool Open_Road(Cell c, int height, SpeedType speed)
{
	if (!Map.In_Local_Radar(c, true)) return false;
	const auto& t = Map[c];
	return !t.Ramp && t.Height == height && !t.IsUnderBridge && t.Passability == PASSABLE_LAND &&
		   t.Overlay == OVERLAY_NONE && Ground[t.Land_Type()].Cost[speed] > 0;
}

void Short_Prefix(FootClass* self, FacingType first, FacingType second, FacingType third)
{
	self->Path[0] = first;
	self->Path[1] = second;
	self->Path[2] = third;
	self->Path[3] = FACING_NONE;
}

bool Parallel_File(FootClass* self, Cell at, Cell step, Cell delta)
{
	const Cell right(-step.Y, step.X);
	const auto file = [&](Cell c) {
		if (!Map.In_Local_Radar(c, true)) return false;
		auto* o = Map[c].Cell_Occupier();
		if (!o || o->RTTI != RTTI_UNIT) return false;
		auto* peer = static_cast<UnitClass*>(o);
		if (peer->House != self->House || !peer->IsActive || peer->IsInLimbo || peer->IsOnBridge ||
			!Ordinary_Drive_Order(peer))
			return false;
		const Cell diff = peer->NavCom->Destination_Coord().As_Cell() - (c + delta);
		return diff.X * right.X + diff.Y * right.Y == 0 && abs(diff.X * step.X + diff.Y * step.Y) <= abs(step.X) + abs(step.Y);
	};
	return file(at - right) || file(at + right);
}

// A* can weave into adjacent files around transient occupancy. Keep the
// heading only on a uniform, open lane. Never override a hard retry.
FacingType Straight_Prefix(FootClass* self, Cell at, Cell delta, FacingType planned, FacingType forward)
{
	if ((planned == forward && self->Path[1] == forward && self->Path[2] == forward) ||
		!Ordinary_Drive_Order(self))
		return planned;
	const Cell step = Adjacent_Cell(at, forward) - at;
	const int height = Map[at].Height;
	const auto speed = self->TClass->Speed;
	const auto land = Map[at].Land_Type();
	constexpr int horizon = 12;
	static_assert(CONQUER_PATH_MAX > horizon);
	const bool diagonal = step.X && step.Y;
	const int length = (std::min)(horizon, abs(step.X ? delta.X : delta.Y));
	// A lone column must remain free to overtake.
	if (!diagonal && !Parallel_File(self, at, step, delta)) return planned;
	bool parallel = false;
	Cell c = at;
	for (int i = 0; i < length; ++i) {
		const Cell dest = c + step;
		if (!Open_Road(dest, height, speed) || Map[dest].Land_Type() != land ||
			(diagonal && (!Open_Road(Cell(c.X, dest.Y), height, speed) || !Open_Road(Cell(dest.X, c.Y), height, speed))))
			return planned;
		if (auto* obj = Map[dest].Cell_Occupier()) {
			if (obj->RTTI != RTTI_UNIT) return planned;
			auto* lead = static_cast<UnitClass*>(obj);
			if (lead->House != self->House || !lead->IsActive || lead->IsInLimbo || lead->IsOnBridge ||
				!lead->NavCom || lead->NavCom->Fetch_RTTI() != RTTI_CELL) return planned;
			const Cell diff = lead->NavCom->Destination_Coord().As_Cell() - dest - delta;
			if (abs(diff.X) > 3 || abs(diff.Y) > 3 || diff.X * step.Y != diff.Y * step.X) return planned;
			parallel = true;
		}
		c = dest;
	}
	// A free diagonal needs evidence of formation traffic alongside
	// or immediately behind, even when we are the lead vehicle.
	if (!parallel) {
		if (!diagonal && planned != forward) return planned;
		if (diagonal && !Parallel_File(self, at, step, delta)) {
			const Cell rear = at - step;
			if (!Map.In_Local_Radar(rear, true)) return planned;
			auto* o = Map[rear].Cell_Occupier();
			if (!o || o->RTTI != RTTI_UNIT) return planned;
			auto* follower = static_cast<UnitClass*>(o);
			if (!follower->IsActive || follower->IsInLimbo || follower->House != self->House ||
				!Ordinary_Drive_Order(follower) || follower->NavCom->Destination_Coord().As_Cell() != Cell(rear + delta))
				return planned;
			// The lead vehicle can be the first to turn for a bank beyond
			// this prefix. A rear neighbour is not a reason to defer it.
			const int look = (std::min)(2 * horizon, abs(delta.X));
			for (int i = length + 1; i <= look; ++i) {
				if (!YR::BankPath::banks.Dry(at.X + i * step.X, at.Y + i * step.Y)) return planned;
			}
		}
	}
	const Cell goal = at + delta;
	if (!YR::BankPath::banks.OpenDestination(goal.X, goal.Y)) return planned;
	// Discard the old suffix, whose start no longer matches the prefix.
	for (int i = 0; i < length; ++i) self->Path[i] = forward;
	self->Path[length] = FACING_NONE;
	return forward;
}

// Defer the diagonal merge only while another file is heading for the
// same destination. Leave room for every required diagonal step.
bool Convoy_Prefix(FootClass* self, Cell at, Cell goal, FacingType forward)
{
#ifdef YR_PATH_BENCHMARK
	if (PathBench::Traffic::noConvoy) return false;
#endif
	if (self->Team || self->IsOnBridge || self->IsToPathAroundBlockage ||
		!Ordinary_Drive_Order(self) || self->NavCom->Destination_Coord().As_Cell() != goal)
		return false;
	const Cell step = Adjacent_Cell(at, forward) - at;
	const Cell side(-step.Y, step.X);
	const auto peer = [&](ObjectClass* o) {
		if (!o || o->RTTI != RTTI_UNIT || o == self) return false;
		auto* u = static_cast<UnitClass*>(o);
		return u->House == self->House && u->IsActive && !u->IsInLimbo && !u->Team &&
			!u->IsOnBridge && Ordinary_Drive_Order(u) && u->NavCom->Destination_Coord().As_Cell() == goal;
	};
	const auto alongside = [&](Cell c) {
		return unsigned(c.X) < MAP_CELL_W && unsigned(c.Y) < MAP_CELL_H &&
			Map.In_Local_Radar(c, true) && peer(Map[c].Cell_Occupier());
	};
	if (!alongside(at + side) && !alongside(at - side)) return false;
	// Rejoin the exact A* suffix. Only reorder a uniform forward run.
	// Cancel opposite diagonals rather than adding more turns or distance.
	constexpr int horizon = 18;
	static_assert(CONQUER_PATH_MAX > horizon);
	int drift = 0;
	for (int i = 0; i < horizon; ++i) {
		const auto dir = self->Path[i];
		if (unsigned(dir) >= FACING_COUNT) return false;
		const int d = (dir - forward + 1 + 8) & 7;
		if (d > 2) return false;
		drift += d - 1;
	}
	const int straight = horizon - abs(drift);
	if (straight < 3) return false;
	const auto bend = FacingType((forward + (drift > 0 ? 1 : 7)) & 7);
	const auto height = Map[at].Height;
	const auto speed = self->TClass->Speed;
	const auto land = Map[at].Land_Type();
	const auto open = [&](Cell c) {
		if (unsigned(c.X) >= MAP_CELL_W || unsigned(c.Y) >= MAP_CELL_H ||
			!Open_Road(c, height, speed) || Map[c].Land_Type() != land) return false;
		auto* o = Map[c].Cell_Occupier();
		return !o || peer(o);
	};
	Cell c = at;
	for (int i = 0; i < horizon; ++i) {
		const Cell dest = Adjacent_Cell(c, i < straight ? forward : bend);
		if (!open(dest) || (i >= straight && (!open(Cell(c.X, dest.Y)) || !open(Cell(dest.X, c.Y)))))
			return false;
		c = dest;
	}
	for (int i = 0; i < horizon; ++i) self->Path[i] = i < straight ? forward : bend;
#ifdef YR_PATH_BENCHMARK
	if (PathBench::Traffic::profile) ++PathBench::Traffic::merges;
#endif
	return true;
}

// Recognize a one- or three-wide causeway or an intact elevated bridge. Keep the
// destination and run all normal turn, occupancy and reservation checks.
FacingType Crossing_Lane(FootClass* self, FacingType planned, Cell goal)
{
	if (planned < FACING_N || planned >= FACING_COUNT || self->RTTI != RTTI_UNIT ||
		self->CurrentMission != MISSION_MOVE ||
		(self->TClass->Speed != SPEED_TRACK && self->TClass->Speed != SPEED_WHEEL))
		return planned;
	const Cell at = self->Get_Cell();
	const Cell delta = goal - at;
	if (Formation_Traffic() && abs(delta.X) == abs(delta.Y) && abs(delta.X) >= 3 &&
		!self->IsOnBridge && (!self->IsToPathAroundBlockage || self->BlockagePathDelay > 0))
		return Straight_Prefix(self, at, delta, planned,
			delta.X > 0 ? (delta.Y > 0 ? FACING_SE : FACING_NE) : (delta.Y > 0 ? FACING_SW : FACING_NW));
	const bool eastWest = abs(delta.X) > abs(delta.Y);
	const int remaining = abs(eastWest ? delta.X : delta.Y);
	const auto forward = eastWest ? (delta.X > 0 ? FACING_E : FACING_W) : (delta.Y > 0 ? FACING_S : FACING_N);
	const int lateral = abs(eastWest ? delta.Y : delta.X);
	if (remaining - lateral >= 16 && ((planned - forward + 1 + 8) & 7) <= 2 &&
		(planned != forward || self->Path[1] != forward || self->Path[2] != forward) &&
		Convoy_Prefix(self, at, goal, forward)) return forward;
	if (remaining < (Queue_Adjustments() ? 3 : 8) || lateral > 2) return planned;
	if (Formation_Traffic() && remaining >= 3 && (eastWest ? delta.Y : delta.X) == 0 &&
		!self->IsOnBridge && !self->IsToPathAroundBlockage)
		planned = Straight_Prefix(self, at, delta, planned, forward);
	if (((planned - forward + 1 + 8) & 7) > 2) return planned;
	const Cell step = Adjacent_Cell(at, forward) - at;
	const Cell right(-step.Y, step.X);
	const Cell row = at + step;
	const auto water = [](Cell c) {
		return !YR::BankPath::banks.Dry(c.X, c.Y) && Map.In_Local_Radar(c, true) &&
			   Map[c].Land_Type() == LAND_WATER && !Map[c].IsUnderBridge;
	};
	if (unsigned(row.X) >= MAP_CELL_W || unsigned(row.Y) >= MAP_CELL_H) return planned;
	// After one straight step the route may cut out and immediately
	// return to the same file. Keep its endpoint and suffix intact.
	const auto bend = self->Path[1];
	if (Queue_Adjustments() && planned == forward && bend != forward && unsigned(bend) < FACING_COUNT &&
		((bend - forward + 1 + 8) & 7) <= 2 && self->Path[2] == FacingType((2 * forward - bend + 8) & 7) &&
		!self->IsToPathAroundBlockage && !self->IsOnBridge &&
		self->PrimaryFacing.Current().As_Dir8() == forward && Ordinary_Drive_Order(self) &&
		Open_Road(row, Map[at].Height, self->TClass->Speed) &&
		Open_Road(row + step, Map[at].Height, self->TClass->Speed)) {
		const auto inFile = [&](ObjectClass* o) {
			if (!o || o->RTTI != RTTI_UNIT || o == self) return false;
			auto* lead = static_cast<UnitClass*>(o);
			return lead->House == self->House && lead->TClass == self->TClass && lead->IsActive &&
				   !lead->IsInLimbo && !lead->IsOnBridge && lead->Path[0] == forward &&
				   lead->Path[1] == forward && Ordinary_Drive_Order(lead) && lead->Locomotion->Is_Moving();
		};
		if (inFile(Map[row].Cell_Occupier())) {
			auto* next = Map[row + step].Cell_Occupier();
			if (!next || inFile(next)) self->Path[1] = self->Path[2] = forward;
		}
	}
	// The dry index only rejects a completely dry, non-bridge approach.
	if (YR::BankPath::banks.Dry(row.X - right.X, row.Y - right.Y) &&
		YR::BankPath::banks.Dry(row.X - 2 * right.X, row.Y - 2 * right.Y) &&
		YR::BankPath::banks.Dry(row.X + right.X, row.Y + right.Y) && !Map[row].IsUnderBridge &&
		YR::BankPath::banks.Dry(at.X + right.X, at.Y + right.Y))
		return planned;
	if (!Map.In_Local_Radar(row, true)) return planned;
	const bool deck = Map[row].IsUnderBridge;
	if (Queue_Adjustments() && !deck && !self->IsOnBridge && Ordinary_Drive_Order(self) &&
		Ground[LAND_WATER].Cost[self->TClass->Speed] <= 0) {
		const auto speed = self->TClass->Speed;
		const auto h = Map[at].Height;
		const auto narrow = [&](Cell c) {
			return water(c - right) && water(c + right) && Open_Road(c, h, speed);
		};
		const Cell entry = Adjacent_Cell(at, planned);
		// Destination changes and advancing to the next cell reset the
		// existing blockage state. A stalled peer must not renew our wait.
		const bool canWait =
			Rule->BlockagePathDelay > 0 && (!self->IsToPathAroundBlockage || self->BlockagePathDelay > 0);
		constexpr int shortWait = 480;
		const auto yield = [&](int maxCrossingWait) {
			if (!self->IsToPathAroundBlockage) {
				self->IsToPathAroundBlockage = true;
				// A crossing takes longer than the local obstacle retry.
				// Bound a single wait even if the opponent becomes stuck.
				self->BlockagePathDelay = maxCrossingWait;
			}
			return FACING_NONE;
		};
		const bool inside = canWait && narrow(at);
		if (Formation_Traffic() && canWait && planned != forward && (eastWest ? delta.Y : delta.X) == 0 &&
			water(row) && Open_Road(entry, h, speed)) {
			// At the shoulder of a three-cell entrance the straight file
			// has priority over traffic merging diagonally from the bank.
			const Cell inward = entry - row;
			const Cell edge = entry + inward + inward;
			if (Open_Road(entry + inward, h, speed) && Open_Road(edge, h, speed) && water(edge + inward) &&
				water(row + step) && water(edge + inward + step)) {
				const Cell parallel = at + inward;
				const Cell reverse(-step.X, -step.Y);
				if (Opposite_Order(parallel, self, reverse) || Opposite_Order(parallel - step, self, reverse))
					return yield(160);
			}
		}
		if (canWait && !inside && narrow(entry)) {
			// Traffic already inside goes first. For simultaneous arrivals
			// at an empty passage the positive map direction wins the tie.
			// Recheck a long passage every fourth frame during the long
			// portion of the wait. Never defer a changed order.
			const int left = self->BlockagePathDelay;
			if (Extended_Traffic() && self->IsToPathAroundBlockage && left > shortWait &&
				left > Rule->BlockagePathDelay && (left & 3))
				return FACING_NONE;
			Cell c = entry;
			for (int n = 0; n < (Extended_Traffic() ? 64 : 24); ++n, c = c + step) {
				const int wait = n < 24 ? shortWait : 2 * shortWait;
				if (n && !narrow(c)) {
					if ((step.X + step.Y) < 0 &&
						(Opposite_Order(c, self, step) || Opposite_Order(c + step, self, step))) {
						// A close follower belongs to the convoy already inside.
						// Only break a tie after ruling out opposing traffic in the lane.
						const Cell reverse(-step.X, -step.Y);
						if (!Extended_Traffic() || (!Opposite_Order(entry, self, reverse) &&
													(n < 2 || !Opposite_Order(entry + step, self, reverse))))
							return yield(wait);
					}
					break;
				}
				if (Opposite_Order(c, self, step)) return yield(wait);
			}
		}
		// At a single-cell crossroads, let the horizontal queue clear
		// first. Only wait on a vehicle in the junction or one cell away.
		if (Extended_Traffic() && inside && !eastWest && planned == forward && !narrow(row) &&
			narrow(row + step) && Open_Road(row, h, speed) && Open_Road(row - right, h, speed) &&
			Open_Road(row + right, h, speed)) {
			const Cell reverse(-right.X, -right.Y);
			if (Opposite_Order(row, self, right, false, true) ||
				Opposite_Order(row, self, reverse, false, true) ||
				Opposite_Order(row + right, self, right, false, true) ||
				Opposite_Order(row - right, self, reverse, false, true))
				return yield(120);
		}
		if (inside && !narrow(row) && Opposite_Order(row, self, step)) {
			const auto first = row + right;
			if (Open_Road(first, h, speed) && Open_Road(first + step, h, speed) &&
				Open_Road(first + step + step, h, speed)) {
				if (Map[first].Cell_Occupier()) return yield(shortWait);
				const auto turn = FacingType((forward + 1) % FACING_COUNT);
				Short_Prefix(self, turn, forward, forward);
				return turn;
			}
		}
	}

	if (remaining < 8) return planned;
	int shift;
	if (deck) {
		const auto& tile = Map[row];
		if (!tile.IsBridgeTraversable || tile.IsBridgeEastWest != eastWest ||
			(!self->IsOnBridge && Map[at].Height != tile.Height + BRIDGE_CELL_HEIGHT) ||
			(!tile.IsBridgeDeck && !tile.BridgeDeckCell))
			return planned;
		const auto center = tile.Get_Bridge_Deck_CellClass()->CellID;
		const Cell offset = center - row;
		shift = 1 + offset.X * right.X + offset.Y * right.Y;
		if (unsigned(shift) > 2) return planned;
	} else if (water(row - right))
		shift = 2;
	else if (water(row - right - right))
		shift = 1;
	else if (water(row + right))
		shift = 0;
	else
		return planned;
	const Cell edge = shift == 2 ? row + right + right : shift == 1 ? row + right : row;
	if ((!deck && (!water(edge + right) || !water(edge - right - right - right) ||
				   !water(edge + right + step) || !water(edge - right - right - right + step))) ||
		!Ordinary_Drive_Order(self) || (self->IsToPathAroundBlockage && self->BlockagePathDelay == 0))
		return planned;
	const auto lane = [&](Cell c) {
		if (!Map.In_Local_Radar(c, true)) return false;
		const auto& t = Map[c];
		if (deck)
			return t.IsUnderBridge && t.IsBridgeTraversable && t.IsBridgeEastWest == eastWest &&
				   t.Height == Map[row].Height;
		return Ground[LAND_WATER].Cost[self->TClass->Speed] <= 0 && !t.Ramp && t.Height == Map[at].Height &&
			   !t.IsUnderBridge && t.Passability == PASSABLE_LAND && t.Overlay == OVERLAY_NONE &&
			   Ground[t.Land_Type()].Cost[self->TClass->Speed] > 0;
	};
	if (!lane(edge - right - right) || !lane(edge - right) || !lane(edge) || !lane(edge + step) ||
		!lane(edge + step + step))
		return planned;
	const auto turn = FacingType((forward + 1) % FACING_COUNT);
	const auto first = shift ? turn : forward;
	const auto second = shift == 2 ? turn : forward;
	if (planned != first || self->Path[1] != second) {
		auto* blocker = Map[Adjacent_Cell(at, first)].Cell_Occupier(deck);
		if (blocker && (blocker->RTTI != RTTI_UNIT || static_cast<UnitClass*>(blocker)->House != self->House ||
						!static_cast<UnitClass*>(blocker)->NavCom))
			return planned;
		if (!Oncoming_Column(self, edge, step, right)) return planned;
		// Do not splice a shifted start onto a stale suffix. The driver
		// requests a fresh route as this short local prefix runs out.
		Short_Prefix(self, first, second, forward);
	}
	return first;
}

// Do not let a follower route around the head of its own queue into
// an occupied one-cell passage. Only invoked on a hard retry.
bool Queued_At_Mouth(FootClass* self, Cell probe, FacingType facing)
{
	if (facing < 0 || facing >= FACING_COUNT || (facing & 1) || self->IsOnBridge ||
		Ground[LAND_WATER].Cost[self->TClass->Speed] > 0)
		return false;
	const Cell step = Adjacent_Cell(probe, facing) - probe;
	const Cell right(-step.Y, step.X);
	const auto channel = [&](Cell c) {
		return !YR::BankPath::banks.Dry(c.X - right.X, c.Y - right.Y) &&
			   !YR::BankPath::banks.Dry(c.X + right.X, c.Y + right.Y) && Map.In_Local_Radar(c - right, true) &&
			   Map.In_Local_Radar(c + right, true) && Map[c - right].Land_Type() == LAND_WATER &&
			   Map[c + right].Land_Type() == LAND_WATER && !Map[c].IsUnderBridge;
	};
	for (int n = 0; n < 8; ++n, probe = probe + step) {
		if (!Map.In_Local_Radar(probe, true)) return false;
		auto* o = Map[probe].Cell_Occupier();
		if (!o || o->RTTI != RTTI_UNIT) return false;
		auto* front = static_cast<UnitClass*>(o);
		if (front->House != self->House || !front->IsActive || front->IsInLimbo || front->Path[0] != facing ||
			!Ordinary_Drive_Order(front))
			return false;
		const Cell entry = probe + step;
		if (Extended_Traffic() && channel(probe)) {
			if (channel(entry)) continue;
			if (!channel(entry + step)) return false;
		} else if (!channel(entry))
			continue;
		// The head already checked the whole passage. Do not repeat
		// the cross-section search for every follower.
		if (!front->IsToPathAroundBlockage || front->BlockagePathDelay <= 0) return false;
		self->PathDelay = 4;
		return true;
	}
	return false;
}

// Faster vehicles may pass on open ground. Probe at most three cross
// sections when a different vehicle type blocks a straight move.
bool Mixed_Queue(FootClass* self, UnitClass* front, FacingType facing)
{
	if (!Extended_Traffic() || unsigned(facing) >= FACING_COUNT || (facing & 1) ||
		Ground[LAND_WATER].Cost[self->TClass->Speed] > 0)
		return false;
	const Cell at = self->Get_Cell();
	const Cell step = Adjacent_Cell(at, facing) - at;
	const Cell right(-step.Y, step.X);
	const auto& banks = YR::BankPath::banks;
	const Cell delta = self->NavCom->Destination_Coord().As_Cell() - at;
	if (Formation_Traffic() && front->NavCom->Destination_Coord().As_Cell() == at + delta + step &&
		!self->IsOnBridge && delta.X * right.X + delta.Y * right.Y == 0) {
		// Do not overtake through a neighbouring file with parallel slots.
		if (Parallel_File(self, at, step, delta)) return true;
	}
	const int remaining = delta.X * step.X + delta.Y * step.Y;
	for (int distance : {0, 8, 16}) {
		if (distance > remaining) break;
		const Cell c = at + Cell(step.X * distance, step.Y * distance);
		if (banks.Dry(c.X - right.X, c.Y - right.Y) || banks.Dry(c.X + right.X, c.Y + right.Y)) continue;
		if (Map.In_Local_Radar(c - right, true) && Map.In_Local_Radar(c + right, true) &&
			Map[c - right].Land_Type() == LAND_WATER && Map[c + right].Land_Type() == LAND_WATER &&
			Open_Road(c, Map[at].Height, self->TClass->Speed))
			return true;
	}
	return false;
}

// When a common destination funnels several files together, the next
// vehicle can legitimately turn across our heading. Only wait downhill
// toward the same cell, within the original blockage deadline.
bool Shared_Goal_Queue(FootClass* self, UnitClass* front, CellClass* next, int elapsed)
{
#ifdef YR_PATH_BENCHMARK
	if (PathBench::Traffic::noConvoy) return false;
#endif
	if (elapsed >= 60 || self->IsOnBridge || next->IsUnderBridge || self->Team || front->Team ||
		!Ordinary_Drive_Order(front)) return false;
	const Cell goal = self->NavCom->Destination_Coord().As_Cell();
	if (front->NavCom->Destination_Coord().As_Cell() != goal) return false;
	const Cell at = self->Get_Cell();
	const Cell delta = goal - at;
	const Cell step = next->CellID - at;
	if ((abs(delta.X) <= 4 && abs(delta.Y) <= 4) ||
		delta.X * step.X + delta.Y * step.Y <= 1) return false;
#ifdef YR_PATH_BENCHMARK
	if (PathBench::Traffic::profile) ++PathBench::Traffic::deferred;
#endif
	return true;
}

bool Follow_Departing_Unit(FootClass* self, CellClass* next, FacingType facing)
{
	// Use the existing blockage clock. Never extend it on a repeated check.
	const int left = self->BlockagePathDelay;
	if (left == 0 && Rule->BlockagePathDelay > 0 && Queue_Adjustments() && Ordinary_Drive_Order(self) &&
		Queued_At_Mouth(self, next->CellID, facing))
		return true;
	if (left <= 0 || left > Rule->BlockagePathDelay ||
		(!Queue_Adjustments() && Rule->BlockagePathDelay - left >= 10) || !Ordinary_Drive_Order(self))
		return false;

	// Inspect just the first occupant of the correct layer. A reserved bit
	// alone cannot establish who is moving or in which direction.
	auto* object = next->Cell_Occupier(self->IsOnBridge);
	if (!object || object->RTTI != RTTI_UNIT || object == self) return false;
	auto* front = static_cast<UnitClass*>(object);
	if (front->House != self->House || !front->IsActive || front->IsInLimbo ||
		front->IsOnBridge != self->IsOnBridge || front->Class->IsTrain)
		return false;
	if (Shared_Goal_Queue(self, front, next, Rule->BlockagePathDelay - left)) return true;
	if (Formation_Traffic() && !self->IsOnBridge && !next->IsUnderBridge &&
		Rule->BlockagePathDelay - left < 60 && front->Path[0] == facing &&
		(front->PrimaryFacing.Is_Rotating() || front->PrimaryFacing.Current().As_Dir8() != facing) &&
		Ordinary_Drive_Order(front)) {
		const Cell at = self->Get_Cell();
		const Cell delta = self->NavCom->Destination_Coord().As_Cell() - at;
		const Cell step = next->CellID - at;
		const Cell goal = at + delta;
		if (front->NavCom->Destination_Coord().As_Cell() == Cell(next->CellID + delta) &&
			delta.X * step.Y == delta.Y * step.X && ((step.X && step.Y) || Parallel_File(self, at, step, delta)) &&
			YR::BankPath::banks.OpenDestination(goal.X, goal.Y))
			return true;
	}
	if (front->PrimaryFacing.Is_Rotating() ||
		front->PrimaryFacing.Current().As_Dir8() != facing)
		return false;
	if (Queue_Adjustments() && Rule->BlockagePathDelay - left < 60 && !self->IsOnBridge &&
		!next->IsUnderBridge && front->Path[0] == facing && front->Path[1] == facing &&
		Ordinary_Drive_Order(front) && (front->TClass == self->TClass || Mixed_Queue(self, front, facing)))
		return true;
	if (Rule->BlockagePathDelay - left >= 10 || !front->Locomotion->Is_Moving_Now()) return false;
	const Coord head = front->Locomotion->Head_To_Coord();
	return head.As_Cell() == Adjacent_Cell(next->CellID, facing);
}
} // namespace
