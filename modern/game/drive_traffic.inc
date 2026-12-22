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

bool Opposite_Order(Cell c, FootClass* self, Cell step, bool deck = false)
{
	if (!Map.In_Local_Radar(c, true)) return false;
	auto* o = Map[c].Cell_Occupier(deck && Map[c].IsUnderBridge);
	if (!o || o->RTTI != RTTI_UNIT || o == self) return false;
	auto* other = static_cast<UnitClass*>(o);
	if (other->House != self->House || !other->IsActive || other->IsInLimbo ||
		other->CurrentMission != MISSION_MOVE || !other->NavCom || other->NavCom->Fetch_RTTI() != RTTI_CELL)
		return false;
	Cell travel = other->NavCom->Destination_Coord().As_Cell() - c;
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
	const bool eastWest = abs(delta.X) > abs(delta.Y);
	const int remaining = abs(eastWest ? delta.X : delta.Y);
	if (remaining < (Queue_Adjustments() ? 3 : 8) || abs(eastWest ? delta.Y : delta.X) > 2) return planned;
	const auto forward = eastWest ? (delta.X > 0 ? FACING_E : FACING_W) : (delta.Y > 0 ? FACING_S : FACING_N);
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
		const auto yield = [&]() {
			if (!self->IsToPathAroundBlockage) {
				self->IsToPathAroundBlockage = true;
				// A crossing takes longer than the local obstacle retry.
				// Bound a single wait even if the opponent becomes stuck.
				constexpr int maxCrossingWait = 480;
				self->BlockagePathDelay = maxCrossingWait;
			}
			return FACING_NONE;
		};
		if (canWait && narrow(entry) && !narrow(at)) {
			// Traffic already inside goes first. For simultaneous arrivals
			// at an empty passage the positive map direction wins the tie.
			Cell c = entry;
			for (int n = 0; n < 24; ++n, c = c + step) {
				if (!narrow(c)) {
					if ((step.X + step.Y) < 0 &&
						(Opposite_Order(c, self, step) || Opposite_Order(c + step, self, step)))
						return yield();
					break;
				}
				if (Opposite_Order(c, self, step)) return yield();
			}
		}
		if (canWait && narrow(at) && !narrow(row) && Opposite_Order(row, self, step)) {
			const auto first = row + right;
			if (Open_Road(first, h, speed) && Open_Road(first + step, h, speed) &&
				Open_Road(first + step + step, h, speed)) {
				if (Map[first].Cell_Occupier()) return yield();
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
	for (int n = 0; n < 8; ++n, probe = probe + step) {
		if (!Map.In_Local_Radar(probe, true)) return false;
		auto* o = Map[probe].Cell_Occupier();
		if (!o || o->RTTI != RTTI_UNIT) return false;
		auto* front = static_cast<UnitClass*>(o);
		if (front->House != self->House || front->Path[0] != facing || !Ordinary_Drive_Order(front))
			return false;
		const Cell entry = probe + step;
		if (!YR::BankPath::banks.Dry(entry.X - right.X, entry.Y - right.Y) &&
			!YR::BankPath::banks.Dry(entry.X + right.X, entry.Y + right.Y) &&
			Map.In_Local_Radar(entry - right, true) && Map.In_Local_Radar(entry + right, true) &&
			Map[entry - right].Land_Type() == LAND_WATER && Map[entry + right].Land_Type() == LAND_WATER &&
			!Map[entry].IsUnderBridge) {
			// The head already checked the whole passage. Do not repeat
			// the cross-section search for every follower.
			if (!front->IsToPathAroundBlockage || front->BlockagePathDelay <= 0) return false;
			self->PathDelay = 4;
			return true;
		}
	}
	return false;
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
		front->IsOnBridge != self->IsOnBridge || front->Class->IsTrain || front->PrimaryFacing.Is_Rotating() ||
		front->PrimaryFacing.Current().As_Dir8() != facing)
		return false;
	if (Queue_Adjustments() && Rule->BlockagePathDelay - left < 60 && !self->IsOnBridge &&
		!next->IsUnderBridge && front->TClass == self->TClass && front->Path[0] == facing &&
		front->Path[1] == facing && Ordinary_Drive_Order(front))
		return true;
	if (Rule->BlockagePathDelay - left >= 10 || !front->Locomotion->Is_Moving_Now()) return false;
	const Coord head = front->Locomotion->Head_To_Coord();
	return head.As_Cell() == Adjacent_Cell(next->CellID, facing);
}
} // namespace
