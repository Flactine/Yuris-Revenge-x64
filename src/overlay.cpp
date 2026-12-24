// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "rect.h"
#include "overlay.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/yrpp_b2_map.inc"

#endif
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "anim.h"
#include "bsurface.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "b64pipe.h"
#include "game/map_pack.h"
#include <stdexcept>
#endif
#include "building.h"
#include "ccini.h"
#include "cell.h"
#include "dbgprint.h"
#include "draw.h"
#include "globals.h"
#include "house.h"
#include "ini.h"
#include "inline.h"
#include "lcwpipe.h"
#include "lcwstraw.h"
#include "lightcon.h"
#include "overtype.h"
#include "rules.h"
#include "scenario.h"
#include "scheme.h"
#include "session.h"
#include "surface.h"
#include "swizzle.h"
#include "tactical.h"
#include "tiberium.h"
#include "tracker.h"
#include "tube.h"
#include "vector.h"
#include "vein.h"
#include "xpipe.h"
#include "xstraw.h"
#include "overlay.hh"

// SYNTHETIC: GAMEMD 0x005FC170 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x005FC1A0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x005FC1C0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x005FC1E0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x005FC200 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x005FC220 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x005FC240 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x005FC280 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x005FC2B0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x005FC2E0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x005FC310 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x005FC320 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x005FC340 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x005FC360 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x005FC380
OverlayClass::OverlayClass(OverlayTypeClass const * ttype, Cell const & pos, HousesType house) :
	Class((OverlayTypeClass *)ttype)
{
	Create_ID();

	Overlays.Add(this);

	if (pos != CELL_NONE) {
		ToOwn = house;
		Coord coord(pos);
		CellClass & cellref = Map[coord.As_Cell()];
		if (cellref.Cell_Terrain(false) == NULL) {
			BASECLASS::Unlimbo(coord, DIR_N);
		}
		ToOwn = HOUSE_NONE;
	}
}

// FUNCTION: GAMEMD 0x005FC4D0
// FUNCTION: GAMEMD 0x005FDF70
OverlayClass::~OverlayClass(void)
{
	Detach_This_From_All(this, true);
	Overlays.Delete(this);

	if (GameActive) {
		OverlayClass::Limbo();
	}
	Class = NULL;
}

// FUNCTION: GAMEMD 0x005FC570
bool OverlayClass::Mark(MarkType mark)
{
	int i;

	if (BASECLASS::Mark(mark)) {
		if (mark == MARK_DOWN || mark == MARK_DOWN_FORCED) {
			Cell cell = Get_Cell();
			CellClass * cellptr = &Map[cell];

			OverlayType type = Class->HeapID;

			if (cellptr->Ramp > 4 && type != OVERLAY_VEINHOLE_DUMMY) {
				return(false);
			}

			if (type == OVERLAY_BRIDGE1 || type == OVERLAY_BRIDGE2) {
				if (type == OVERLAY_BRIDGE1) {
					cellptr->Set_Under_Bridge(FACING_N);
				} else {
					cellptr->Set_Under_Bridge(FACING_W);
				}
			}

			if (type == OVERLAY_BRIDGEHEAD21 || type == OVERLAY_BRIDGEHEAD22) {
				if (type == OVERLAY_BRIDGEHEAD21) {
					cellptr->Set_Under_Rail_Bridge(FACING_N);
				} else {
					cellptr->Set_Under_Rail_Bridge(FACING_W);
				}
			}

			if (type == OVERLAY_VEINHOLE) {
				if (VeinholeMonsterClass::Can_Monster_Go_Here(cellptr->CellID)) {
					for (int face = 0; face < FACING_COUNT; face++) {
						CellClass *adj = &cellptr->Adjacent_Cell(FacingType(face));
						adj->Overlay = OVERLAY_VEINHOLE_DUMMY;
						adj->OverlayData = 0;
					}
					cellptr->Overlay = OVERLAY_VEINHOLE;
					cellptr->OverlayData = 0;
					new VeinholeMonsterClass(cellptr->CellID);
				}
			} else if (type == OVERLAY_VEINS && ScenarioInit == 0) {
				cellptr->Place_Veins();
			} else if (Class->Land == LAND_RAILROAD) {
				cellptr->Overlay = Class->HeapID;
				cellptr->OverlayData = 0;
			} else if (Class->IsWall) {
				if (cellptr->Is_Clear_To_Build()) {
					cellptr->Overlay = Class->HeapID;
					cellptr->OverlayData = 0;
					cellptr->Wall_Update(true);
					if (!ScenarioInit) {
						Map.Update_Cell_Zone_Constructively(cellptr->CellID);
						Map.Update_Cell_Subzones(cellptr->CellID);
					}

					if (ToOwn != HOUSE_NONE) {
						cellptr->Owner = Map.PendingHouse;
					}

					for (int face = 0; face < FACING_COUNT; face++) {
						cellptr->Adjacent_Cell(FacingType(face)).AdjacentObjectCount++;
					}
				} else {
					Delete_Me();
					return(false);
				}
			} else if (Class->HeapID >= OVERLAY_LOWBRIDGE_FAKE_END1 && Class->HeapID <= OVERLAY_LOWBRIDGE_FAKE_END4) {
				int index = Class->HeapID - OVERLAY_LOWBRIDGE_FAKE_END1;

				static Cell _type_to_offset[4] = {Cell(0, -1), Cell(0, -1), Cell(-1, 0), Cell(-1, 0)};
				static FacingType _type_to_direction[4] = {FACING_S, FACING_S, FACING_E, FACING_E};
				static OverlayType _type_to_overlay[4] = {
					OVERLAY_LOWBRIDGE_19, OVERLAY_LOWBRIDGE_21, OVERLAY_LOWBRIDGE_23, OVERLAY_LOWBRIDGE_25
				};
				static FacingType _type_to_join_direction[4] = {FACING_W, FACING_E, FACING_S, FACING_N};
				static Cell _offset_fixup[2][3] = {
					Cell(-1, 0), Cell(0, 0), Cell(1, 0),
					Cell(0, -1), Cell(0, 0), Cell(0, 1)
				};
				static OverlayType _overlay_fixup[2] = {OVERLAY_LOWBRIDGE_10, OVERLAY_LOWBRIDGE_01};
				static OverlayType _direction_to_end[4] = {
					OVERLAY_LOWBRIDGE_23, OVERLAY_LOWBRIDGE_19, OVERLAY_LOWBRIDGE_25, OVERLAY_LOWBRIDGE_21
				};

				Cell start_cell = cell + _type_to_offset[index];
				Cell work_cell = start_cell;
				FacingType direction = _type_to_direction[index];
				bool clear = true;

				for (i = 0; i < 3; i++) {
					if (Map[work_cell].Overlay != OVERLAY_NONE) {
						clear = false;
					}
					work_cell = Adjacent_Cell(work_cell, direction);
				}

				work_cell = start_cell;
				if (clear) {
					for (i = 0; i < 3; i++) {
						CellClass *cptr = &Map[work_cell];
						cptr->Overlay = _type_to_overlay[index];
						cptr->OverlayData = i;
						cptr->Recalc_Attributes();
						work_cell = Adjacent_Cell(work_cell, direction);
					}
					FacingType join_direction = _type_to_join_direction[index];
					work_cell = Adjacent_Cell(cell, join_direction);
					bool found_end = false;
					OverlayType end_overlay = _direction_to_end[join_direction / 2];

					while (Map.In_Radar(work_cell) && !found_end) {
						CellClass &check_cell_class = Map[work_cell];
						if (check_cell_class.Overlay == end_overlay && check_cell_class.OverlayData == 1) {
							found_end = true;
						} else {
							work_cell = AdjacentCell[(int)join_direction & 7] + work_cell;
						}
					}
					if (found_end) {
						FacingType fixup_direction = Facing_Add(FACING_180, join_direction);
						work_cell = Adjacent_Cell(work_cell, fixup_direction);
						int length = MAX(abs(work_cell.X - start_cell.X), abs(work_cell.Y - start_cell.Y));
						for (i = length; i > 0; --i) {
							for (int j = 0; j < 3; j++) {
								CellClass *cptr = &Map[work_cell + _offset_fixup[(fixup_direction % 4) / 2][j]];
								cptr->Overlay = OverlayType(_overlay_fixup[(fixup_direction % 4) / 2] + (Scen->RandomNumber() & 0x03));
								cptr->OverlayData = j;
								cptr->Recalc_Attributes();
							}
							work_cell = Adjacent_Cell(work_cell, fixup_direction);
						}
					}
				}
			} else if (Class->HeapID >= OVERLAY_LOWBRIDGE2_FAKE_END1 && Class->HeapID <= OVERLAY_LOWBRIDGE2_FAKE_END4) {
				int index = Class->HeapID - OVERLAY_LOWBRIDGE2_FAKE_END1;

				static Cell _type_to_offset[4] = {Cell(0, -1), Cell(0, -1), Cell(-1, 0), Cell(-1, 0)};
				static FacingType _type_to_direction[4] = {FACING_S, FACING_S, FACING_E, FACING_E};
				static OverlayType _type_to_overlay[4] = {
					OVERLAY_LOWBRIDGE2_19, OVERLAY_LOWBRIDGE2_21, OVERLAY_LOWBRIDGE2_23, OVERLAY_LOWBRIDGE2_25
				};
				static FacingType _type_to_join_direction[4] = {FACING_W, FACING_E, FACING_S, FACING_N};
				static Cell _offset_fixup[2][3] = {
					Cell(-1, 0), Cell(0, 0), Cell(1, 0),
					Cell(0, -1), Cell(0, 0), Cell(0, 1)
				};
				static OverlayType _overlay_fixup[2] = {OVERLAY_LOWBRIDGE2_10, OVERLAY_LOWBRIDGE2_01};
				static OverlayType _direction_to_end[4] = {
					OVERLAY_LOWBRIDGE2_23, OVERLAY_LOWBRIDGE2_19, OVERLAY_LOWBRIDGE2_25, OVERLAY_LOWBRIDGE2_21
				};

				Cell start_cell = _type_to_offset[index] + cell;
				Cell work_cell(start_cell);
				FacingType direction = _type_to_direction[index];
				bool clear = true;

				for (int lane = 0; lane < 3; lane++) {
					if (Map[work_cell].Overlay != OVERLAY_NONE) {
						clear = false;
					}
					work_cell = Adjacent_Cell(work_cell, direction);
				}

				work_cell = start_cell;
				if (clear) {
					for (i = 0; i < 3; i++) {
						CellClass *cptr = &Map[work_cell];
						cptr->Overlay = _type_to_overlay[index];
						cptr->OverlayData = i;
						cptr->Recalc_Attributes();
						work_cell = Adjacent_Cell(work_cell, direction);
					}
					FacingType join_direction = _type_to_join_direction[index];
					work_cell = AdjacentCell[(int)join_direction & 7] + cell;
					bool found_end = false;
					OverlayType end_overlay = _direction_to_end[join_direction / 2];

					while (Map.In_Radar(work_cell) && !found_end) {
						CellClass &check_cell_class = Map[work_cell];
						if (check_cell_class.Overlay == end_overlay && check_cell_class.OverlayData == 1) {
							found_end = true;
						} else {
							work_cell = Adjacent_Cell(work_cell, join_direction);
						}
					}
					if (found_end) {
						FacingType fixup_direction = Facing_Add(FACING_180, join_direction);
						work_cell = Adjacent_Cell(work_cell, fixup_direction);
						int length = max(abs(work_cell.X - start_cell.X), abs(work_cell.Y - start_cell.Y));
						for (i = length; i > 0; --i) {
							for (int j = 0; j < 3; j++) {
								CellClass *cptr = &Map[_offset_fixup[(fixup_direction % 4) / 2][j] + work_cell];
								cptr->Overlay = OverlayType(_overlay_fixup[(fixup_direction % 4) / 2] + (Scen->RandomNumber() & 0x03));
								cptr->OverlayData = j;
								cptr->Recalc_Attributes();
							}
							work_cell = Adjacent_Cell(work_cell, fixup_direction);
						}
					}
				}
			} else {
				bool clear;
				if (!ScenarioInit) {
					if (Class == Rule->WaterCrateImg) {
						clear = cellptr->Is_Clear_To_Move(SPEED_FLOAT, false, false);
					} else if (Class == Rule->CrateImg || Class == Rule->WoodCrateImg) {
						clear = cellptr->Is_Clear_To_Move(SPEED_TRACK, false, false);
					} else {
						if (Class->HeapID == OVERLAY_BRIDGE1 || Class->HeapID == OVERLAY_BRIDGE2 ||
								Class->HeapID == OVERLAY_BRIDGEHEAD21 || Class->HeapID == OVERLAY_BRIDGEHEAD22) {
							clear = true;
						} else {
							if (Class->HeapID == OVERLAY_TIBERIUM01) {
								clear = cellptr->Is_Clear_To_Move(SPEED_TRACK, true, true);
								if (cellptr->Ramp > 4) clear = false;
							} else {
								clear = cellptr->Is_Clear_To_Move(SPEED_TRACK, true, true);
							}
						}
					}
				} else {
					clear = true;
				}

				if ((ScenarioInit || cellptr->Overlay == OVERLAY_NONE || !OverlayTypes[cellptr->Overlay]->IsOverrides) && clear) {
					cellptr->Overlay = Class->HeapID;
					if (type != OVERLAY_BRIDGE1 && type != OVERLAY_BRIDGE2 && type != OVERLAY_BRIDGEHEAD21 && type != OVERLAY_BRIDGEHEAD22) {
						cellptr->OverlayData = 0;
					}

					if (Class->Land == LAND_TIBERIUM) {
						cellptr->OverlayData = 1;
						cellptr->Tiberium_Adjust();
					}
					if (Class->IsCrate) {
						cellptr->OverlayData = 255;
					}
				}

				if (Class->CellAnim != NULL) {
					Coord coord = Get_Coord();
					coord.Z = Map.Get_Height_GL(Get_Coord());
					AnimClass * aptr = new AnimClass(Class->CellAnim, coord + Coord(3 * CELL_LEPTON_W / 2, 3 * CELL_LEPTON_H / 2, 0));

					TiberiumType tibtype = cellptr->Tiberium_Type_Here();
					if (tibtype != TIBERIUM_NONE) {
						TiberiumClass *tiberium = Tiberiums[tibtype];
						if (tiberium != NULL) {
							aptr->LightConvert = (LightConvertClass *)ColorSchemes[tiberium->Color]->Converter;
							aptr->TintColor = (short)cellptr->Brightness;
						}
					}
				}
			}

			cellptr->Recalc_Attributes();

			IsDown = false;
			IsInLimbo = true;

			Delete_Me();
			return(true);
		}
	}
	return(false);
}

// SYNTHETIC: GAMEMD 0x005FD230 SYMBOL
// _$E145
// SYNTHETIC: GAMEMD 0x005FD240 SYMBOL
// _$E144
// SYNTHETIC: GAMEMD 0x005FD250 SYMBOL
// _$E143
// SYNTHETIC: GAMEMD 0x005FD260 SYMBOL
// _$E142

// FUNCTION: GAMEMD 0x005FD270
bool OverlayClass::Unlimbo(Coord const & coord, Dir256 facing)
{
	CellClass & cellref = Map[coord.As_Cell()];
	if (cellref.Cell_Terrain(false) != NULL) {
		return(false);
	}
	return(BASECLASS::Unlimbo(coord, facing));
}

// FUNCTION: GAMEMD 0x005FD2E0
void OverlayClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (NewINIFormat>=5) {
		namespace Pack=GameExtensions::OverlayPack;
		constexpr int cells=MAP_CELL_W*MAP_CELL_H;
		if (!ini.Is_Present("OverlayPack")) return;
		auto ids=std::make_unique_for_overwrite<uint16_t[]>(cells);
		auto scratch=std::make_unique_for_overwrite<uint8_t[]>(Pack::Limit(2*cells)+1);
		if (!Pack::Read(ini,"OverlayPack",ids.get(),2*cells,scratch.get())) return;
		std::unique_ptr<uint8_t[]> data;
		if (ini.Is_Present("OverlayDataPack")) {
			data=std::make_unique_for_overwrite<uint8_t[]>(cells);
			if (!Pack::Read(ini,"OverlayDataPack",data.get(),cells,scratch.get())) return;
		}
		// Validate before creating anything. A later bad ID cannot be
		// rolled back after Unlimbo, trigger registration or bridge changes.
		const int count=OverlayTypes.Count();
		for (int i=0;i<cells;++i) {
			const int id=ids[i];
			if (!Pack::Valid(id,count) || (id!=Pack::empty && !OverlayTypes[id])) return;
		}
		// Dense map input has no sparse index. Fuse type and data at the
		// same cell; apply bridge data after native construction.
		for (int y=0;y<MAP_CELL_H;++y) for (int x=0;x<MAP_CELL_W;++x) {
			const int i=y*MAP_CELL_W+x;
			const int id=ids[i];
			if (!data && id==Pack::empty) continue;
			const Cell at(x,y);
			if (!Map.In_Radar(at) || !Map.Is_Valid(at)) continue;
			auto& tile=Map[at];
			if (id!=Pack::empty) {
				auto* type=OverlayTypes[id];
				if ((Session.Type==GAME_NORMAL || !type->IsCrate) && (type->Get_Image_Data() || type->CellAnim)) {
					const auto prior=tile.OverlayData;
					new OverlayClass(type,at);
					if (id==OVERLAY_BRIDGE1 || id==OVERLAY_BRIDGE2 ||
						id==OVERLAY_BRIDGEHEAD21 || id==OVERLAY_BRIDGEHEAD22) tile.OverlayData=prior;
				}
			}
			if (data) tile.OverlayData=data[i];
		}
		Process_Deferred_Deletion();
		return;
	}
#endif
	if (NewINIFormat > 1) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		class PackedPlane final : public Pipe {
		public:
			MapPack::Buffer packed;
			int Put(const void* data, int size) override { return packed.Append(data, size); }
		};
		// Consume each INI section once. The decompressed plane size, never
		// the display resolution or Map.Array pitch, determines row offsets.
		for (bool data : {false, true}) {
			const char* name = data ? "OverlayDataPack" : "OverlayPack";
			auto* section = ini.Find_Section(name);
			if (!section) continue;
			PackedPlane output;
			Base64Pipe decoder(Base64Pipe::DECODE);
			decoder.Put_To(output);
			for (auto* row = section->EntryList.First(); row && row->Is_Valid(); row = row->Next()) {
				decoder.Put(row->Value, int(strlen(row->Value)));
				if (output.packed.Failed) break;
			}
			decoder.End();
			if (output.packed.Bytes.empty() && !output.packed.Failed) continue;
			std::vector<std::uint8_t> raw;
			const int pitch = MapPack::DecodeOverlay(output.packed.Bytes, raw);
			if (!pitch || output.packed.Failed) throw std::runtime_error(std::string("Invalid ") + name);
			const int end = (std::min)(pitch, Map.PlayRect.Width + Map.PlayRect.Height);
			for (int y = 1; y < end; ++y) {
				for (int x = 1; x < end; ++x) {
					const auto value = raw[y * pitch + x];
					if (!data && (value == 255 || value >= OverlayTypes.Count())) continue;
					const Cell cell(x, y);
					if (!Map.In_Radar(cell)) continue;
					auto& tile = Map[cell];
					if (data) {
						tile.OverlayData = value;
						continue;
					}
					auto* type = OverlayTypes[value];
					if (!type || (!type->Get_Image_Data() && !type->CellAnim) ||
						(Session.Type != GAME_NORMAL && type->IsCrate)) continue;
					const auto old = tile.OverlayData;
					new OverlayClass(type, cell);
					if (value == OVERLAY_BRIDGE1 || value == OVERLAY_BRIDGE2 ||
						value == OVERLAY_BRIDGEHEAD21 || value == OVERLAY_BRIDGEHEAD22) tile.OverlayData = old;
				}
			}
		}
#else
		BSurface temp_surface(640, 400, 2);
		temp_surface.Fill(0);

		int len = ini.Get_UUBlock("OverlayPack", temp_surface.Lock(), temp_surface.Get_Width() * temp_surface.Get_Height() * temp_surface.Bytes_Per_Pixel());

		if (len > 0) {
			BufferStraw bpipe(temp_surface.Lock(), len);
			LCWStraw uncomp(LCWStraw::DECOMPRESS);
			uncomp.Get_From(&bpipe);

			for (int y = 0; y < MAP_CELL_H; y++) {
				for (int x = 0; x < MAP_CELL_W; x++) {
					Cell cell(x, y);

					OverlayType classid = OVERLAY_NONE;

					uncomp.Get(&(char&)classid, sizeof(char));
					if (classid != OVERLAY_NONE) {
						classid = OverlayType(classid & 0x00FF);
					}

					if (classid != OVERLAY_NONE && (OverlayTypes[classid]->Get_Image_Data() != NULL || OverlayTypes[classid]->CellAnim)) {

						if (Session.Type == GAME_NORMAL || !OverlayTypes[classid]->IsCrate) {

							if (Map.In_Radar(cell)) {
								unsigned char old_overlay_data = (&Map[cell])->OverlayData;
								new OverlayClass(OverlayTypes[classid], cell);

								if ((int)classid == OVERLAY_BRIDGE1 || (int)classid == OVERLAY_BRIDGE2 ||
									(int)classid == OVERLAY_BRIDGEHEAD21 || (int)classid == OVERLAY_BRIDGEHEAD22) {
									(&Map[cell])->OverlayData = old_overlay_data;
								}
							}
						}
					}
				}
			}
			temp_surface.Unlock();
		}
		temp_surface.Unlock();

		len = ini.Get_UUBlock("OverlayDataPack", temp_surface.Lock(), temp_surface.Get_Width() * temp_surface.Get_Height());

		if (len > 0) {
			BufferStraw databpipe(temp_surface.Lock(), len);
			LCWStraw datauncomp(LCWStraw::DECOMPRESS);
			datauncomp.Get_From(&databpipe);

			for (int y = 0; y < MAP_CELL_H; y++) {
				for (int x = 0; x < MAP_CELL_W; x++) {
					Cell cell(x, y);
					unsigned char overlay_data = 0;
					datauncomp.Get(&(char &)overlay_data, sizeof(char));

					if (Map.In_Radar(cell)) {
						CellClass *cellptr = &Map[cell];
						cellptr->OverlayData = overlay_data;
					}
				}
			}
			temp_surface.Unlock();
		}
		temp_surface.Unlock();
#endif
	}
	Process_Deferred_Deletion();
}

// FUNCTION: GAMEMD 0x005FD6A0
void OverlayClass::Write_INI(CCINIClass & ini)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (NewINIFormat>=5) {
		namespace Pack=GameExtensions::OverlayPack;
		constexpr int cells=MAP_CELL_W*MAP_CELL_H;
		auto ids=std::make_unique_for_overwrite<uint16_t[]>(cells);
		auto data=std::make_unique_for_overwrite<uint8_t[]>(cells);
		// The two dense planes must be emitted for every map cell.
		for (int y=0;y<MAP_CELL_H;++y) for (int x=0;x<MAP_CELL_W;++x) {
			const int i=y*MAP_CELL_W+x;
			const Cell at(x,y);
			auto* tile=Map.Is_Valid(at) ? &Map[at] : nullptr;
			const int id=tile ? int(tile->Overlay) : int(OVERLAY_NONE);
			if (id!=OVERLAY_NONE && (id==Pack::empty || !Pack::Valid(id,OverlayTypes.Count()) ||
				!OverlayTypes[id])) return;
			ids[i]=uint16_t(id);
			data[i]=tile ? tile->OverlayData : 0;
		}
		auto scratch=std::make_unique_for_overwrite<uint8_t[]>(Pack::Limit(2*cells)+Pack::Limit(cells));
		const int first=Pack::Pack(reinterpret_cast<const uint8_t*>(ids.get()),2*cells,
			scratch.get(),Pack::Limit(2*cells));
		const int second=Pack::Pack(data.get(),cells,scratch.get()+first,Pack::Limit(cells));
		if (!first || !second) return;
		ini.Clear(INI_NAME);
		ini.Put_UUBlock("OverlayPack",scratch.get(),first);
		ini.Put_UUBlock("OverlayDataPack",scratch.get()+first,second);
		return;
	}
#endif
	ini.Clear(INI_NAME);
	ini.Clear("OverlayPack");

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int pitch = MapPack::OverlaySide(Map.PlayRect.Width, Map.PlayRect.Height);
	for (bool data : {false, true}) {
		std::vector<std::uint8_t> raw(pitch * pitch, data ? 0 : 255);
		for (int y = 1; y < pitch; ++y) {
			for (int x = 1; x < pitch; ++x) {
				if (const auto* tile = Map.Array[y * MAP_CELL_W + x])
					raw[y * pitch + x] = data ? tile->OverlayData : std::uint8_t(tile->Overlay);
			}
		}
		MapPack::Buffer packed;
		if (!MapPack::EncodeOverlay(raw, packed) ||
			!ini.Put_UUBlock(data ? "OverlayDataPack" : "OverlayPack", packed.Bytes.data(), int(packed.Bytes.size())))
			throw std::runtime_error("Failed to write map overlays");
	}
#else
	BufferPipe bpipe(AlternateSurface->Lock(), AlternateSurface->Get_Width() * AlternateSurface->Get_Height());
	LCWPipe comppipe(LCWPipe::COMPRESS);

	comppipe.Put_To(&bpipe);

	int total = 0;
	int y;
	for (y = 0; y < MAP_CELL_H; y++) {
		for (int x = 0; x < MAP_CELL_W; x++) {
			total += comppipe.Put(&(char&)(Map[Cell(x, y)].Overlay), sizeof(char));
		}
	}
	if (total) {
		ini.Put_UUBlock("OverlayPack", AlternateSurface->Lock(), total);
		AlternateSurface->Unlock();
	}
	AlternateSurface->Unlock();

	ini.Clear("OverlayDataPack");

	BufferPipe databpipe(AlternateSurface->Lock(), AlternateSurface->Get_Width() * AlternateSurface->Get_Height());
	LCWPipe datacomppipe(LCWPipe::COMPRESS);

	datacomppipe.Put_To(&databpipe);

	total = 0;
	for (y = 0; y < MAP_CELL_H; y++) {
		for (int x = 0; x < MAP_CELL_W; x++) {
			total += datacomppipe.Put(&(char&)(Map[Cell(x, y)].OverlayData), sizeof(char));
		}
	}
	if (total) {
		ini.Put_UUBlock("OverlayDataPack", AlternateSurface->Lock(), total);
		AlternateSurface->Unlock();
	}
	AlternateSurface->Unlock();
#endif
}

// FUNCTION: GAMEMD 0x005FD8F0
HRESULT STDMETHODCALLTYPE OverlayClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) OverlayClass(NoInitClass());

		Swizzle_Pointer(&Class);
	}
	return(result);
}

// FUNCTION: GAMEMD 0x005FD950
HRESULT STDMETHODCALLTYPE OverlayClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	return(result);
}

// FUNCTION: GAMEMD 0x005FD970
void OverlayClass::Editor_Draw_It(Point2D const & point, Rect const & cliprect) const
{
	ShapeSet const * shapefile = (ShapeSet const *)Class->Get_Image_Data();
	int yadjust = TacticalMap->Z_Lepton_To_Pixel(Map.Get_Height_GL(Get_Coord()));

	Point2D drawpoint = point + Overlay_Draw_Offset(OverlayType(OverlayTypes.ID(Class)));
	drawpoint.Y += TacticalRect.Y;

	if (Class->IsTiberium) {
		TiberiumClass const * tib = Tiberiums[Which_Tiberium_Type(OverlayType(OverlayTypes.ID(Class)))];
		ColorScheme const * scheme = ColorSchemes[tib->Color];
		int variety = 0;
		shapefile = (ShapeSet const *)OverlayTypes[tib->Overlay->HeapID + variety]->Get_Image_Data();
		if (!shapefile && Class->CellAnim) {
			shapefile = (ShapeSet const *)Class->CellAnim->Get_Image_Data();
		}
		Draw_Shape(*LogicalSurface, *(ConvertClass *)scheme->Converter, shapefile, 0, drawpoint, cliprect, (ShapeFlags_Type)(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA), NULL, -2-yadjust, ZGRAD_GROUND);
	} else if (Class->IsVeins) {
		if (Class->HeapID == OVERLAY_VEINHOLE) {
			drawpoint.Y -= 38;
		}
		Draw_Shape(*LogicalSurface, *ColorSchemes[PlayerPtr->Scheme]->Converter, shapefile, 0, drawpoint, cliprect, (ShapeFlags_Type)(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA), NULL, -2-yadjust, ZGRAD_GROUND, Map[Get_Coord()].TileBrightness);
	} else {
		CellClass *cellptr = NULL;
		if (Map.In_Radar(Get_Coord().As_Cell())) {
			cellptr = &Map[Get_Coord()];
		} else if (Map.In_Radar(TacticalMap->Pixel_To_Cell(drawpoint))) {
			cellptr = &Map[TacticalMap->Pixel_To_Cell(drawpoint)];
		} else {
			cellptr = &Map[Cell(1, Map.PlayRect.Width)];
		}
		Draw_Shape(*LogicalSurface, *(ConvertClass *)(cellptr->Drawer), shapefile, 0, drawpoint, cliprect, (ShapeFlags_Type)(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA), NULL, -2-yadjust, ZGRAD_GROUND, cellptr->TileBrightness);
	}
}

// FUNCTION: GAMEMD 0x005FDCC0
Point2D Overlay_Draw_Offset(OverlayType overlay)
{
	OverlayTypeClass const & otype = *OverlayTypes[overlay];
	Point2D offset(0, 0);

	if (otype.IsTiberium || otype.IsWall || otype.HeapID == OVERLAY_VEINS || otype.IsCrate) {
		offset.Y -= 12;
	}
	if (otype.Land == LAND_RAILROAD) {
		offset.Y -= 1;
	}
	if (overlay == OVERLAY_VEINS) {
		offset.Y -= 1;
	}

	return(offset);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Flat-only ore banks may supply numbered slope images separately.
// Require both variants because native placement chooses one at random.
static bool Has_Ore_Pair(const TiberiumClass& ore,int slope)
{
    if (!ore.Overlay || ore.Variety<=0 || slope<1 || slope>4) return false;
    const int64_t first=int64_t(ore.Overlay->HeapID)+ore.Variety+2*(slope-1);
    if (first<0 || first+1>=OverlayTypes.Count()) return false;
    const auto* a=OverlayTypes[int(first)];
    const auto* b=OverlayTypes[int(first)+1];
    return a && b && a->IsTiberium && b->IsTiberium && a->HeapID==first && b->HeapID==first+1;
}
bool GameExtensions::Battle::OreRamp(const TiberiumClass* ore,int slope) noexcept
{
    return ore && Enabled(YR_B_ORE_RAMP) && Has_Ore_Pair(*ore,slope) &&
        Scene(YR_B_ORE_RAMP,0,-1,ore->HeapID,{},{slope},0,0,1)!=0;
}
#endif

// FUNCTION: GAMEMD 0x005FDD20
TiberiumType Which_Tiberium_Type(OverlayType overlay)
{
	if (overlay != OVERLAY_NONE) {
		OverlayTypeClass const * otype = OverlayTypes[overlay];
		if (otype->IsTiberium) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			TiberiumType extra=TIBERIUM_NONE;
#endif
			for (int index = 0; index < Tiberiums.Count(); index++) {
				TiberiumClass const * tiberium = Tiberiums[index];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!tiberium || !tiberium->Overlay) continue;
#endif

				if (overlay >= tiberium->Overlay->HeapID && overlay < tiberium->Overlay->HeapID + tiberium->Variety) {
					return(TiberiumType(tiberium->HeapID));
				}

				if (overlay >= tiberium->Overlay->HeapID + tiberium->Variety && overlay < tiberium->Overlay->HeapID + tiberium->Variety+tiberium->RampVariety) {
					return(tiberium->HeapID);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Preserve priority of any other declared ore bank. Resolving a
				// saved overlay does not depend on callback or module availability.
				const int part=int(overlay)-int(tiberium->Overlay->HeapID)-tiberium->Variety;
				if (unsigned(part)<8 && Has_Ore_Pair(*tiberium,1+part/2)) extra=tiberium->HeapID;
#endif
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (extra!=TIBERIUM_NONE) return extra;
#endif

			DebugString("Overlay %s not really tiberium\n", otype->GivenName);
			return(TIBERIUM_RIPARIUS);
		}
	}
	return(TIBERIUM_NONE);
}

// FUNCTION: GAMEMD 0x005FDDE0
ObjectTypeClass const * OverlayClass::Class_Of(void) const
{
	return(Class);
}

// FUNCTION: GAMEMD 0x005FDDF0
void OverlayClass::Post_Read_Vein_Fixups(void)
{
	int index;
	Map.Reset_Iterator();
	CellClass *cellptr = Map.Iterate();

	DynamicVectorClass<CellClass *> solid_vein_cells;
	solid_vein_cells.Set_Growth_Step(1000);

	while (cellptr) {
		if (cellptr->Overlay == OVERLAY_VEINS) {
			if (cellptr->OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) {
				solid_vein_cells.Add(cellptr);
			}
			cellptr->Overlay = OVERLAY_NONE;
			cellptr->OverlayData = 0;
		}
		cellptr = Map.Iterate();
	}

	for (index = solid_vein_cells.Count() - 1; index >= 0; index--) {
		CellClass *tmp = solid_vein_cells[index];
		if (tmp->Can_Place_Veins()) {
			tmp->Place_Veins();
		}
	}
}

// FUNCTION: GAMEMD 0x005FDF00
// OverlayClass::Fetch_Object_Size
// FUNCTION: GAMEMD 0x005FDF10
// OverlayClass::GetClassID

// FUNCTION: GAMEMD 0x005FDF50
// OverlayClass::Fetch_RTTI
// TEMPLATE: GAMEMD 0x005FDF60
// ?Draw_It@OverlayClass@@UBEXABVPoint2D@@ABV?$TRect@H@@@Z

// FUNCTION: GAMEMD 0x005FE020
// XSurface::XSurface

char const * const OverlayClass::INI_NAME = "OVERLAY";

HousesType OverlayClass::ToOwn = HOUSE_NONE;
