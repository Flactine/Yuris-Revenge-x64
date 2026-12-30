// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/path_edges.h"
#include "game/ecs/astar_edge.h"
#include "game/frame_cost.h"
#include "game/approach_walk.h"
#include "game/subzone_routes.h"
#if !defined(YR_ECS_PATH_BASELINE) && !defined(YR_CPU15_GRAPH) && !defined(YR_ECS_PATH_TRACE)
#define YR_DIRECT_CORRIDOR
#include "game/corridor.h"
#include "game/local_flow.h"
#endif
#if !defined(YR_ECS_PATH_BASELINE) && !defined(YR_CPU15_GRAPH)
#define YR_ECS_PATH_FILTER
#endif
#include <algorithm>
#include <climits>
#endif
#include "astar.h"
#include "_astar.h"
#include "cell.h"
#include "dbgprint.h"
#include "foot.h"
#include "globals.h"
#include "incdec.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "mouse.h"
#include "swap.h"
#include "tube.h"
#include "unit.h"
#include "unittype.h"
#include "geometry.h"
#include "vector.h"
#include "_map.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/environment_runtime.h"
#endif
#include "tube.hh"
#ifdef YR_PATH_BENCHMARK
#include "game/path_trace.h"
#include "game/traffic_probe.h"
#endif
#ifdef YR_ECS_PATH_TRACE
#include "game/ecs/path_probe.h"
#endif

// cpu15_check.cpp instantiates only the hierarchical kernel with its two
// private graph views. Link the normal game object for the live reference.
#if !defined(YR_CPU15_GRAPH)
#define	END			FACING_NONE
#define	EMPTY		(FacingType)-2
#define	TUNNEL		FACING_COUNT
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/bank_movement.inc"
#if defined(YR_ECS_PATH_FILTER) && defined(YR_PATH_BENCHMARK)
#define YR_PATH_FLAT_TRIAL
#include "game/flat_rows.h"
#endif
#endif

#define	EMPTY		(FacingType)-2

#include <math.h>

// SYNTHETIC: GAMEMD 0x00429570 SYMBOL
// _$E2


#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
static unsigned int CellHeights[2000];
#endif
unsigned int MapCellStride;
inline Cell Next_Cell(Cell const & cell, FacingType facing)
{
	if (facing == TUNNEL) {
		TubeType tube = (TubeType)Map[cell].Tube;
		if (tube != TUBE_NONE) {
			return(Cell(Tubes[tube]->Exit));
		}
		return(Cell(0,0));
	}
	return(cell + (AdjacentCell[facing]));
}

// SYNTHETIC: GAMEMD 0x00429590 SYMBOL
// _$E79
// SYNTHETIC: GAMEMD 0x004295C0 SYMBOL
// _$E82
// SYNTHETIC: GAMEMD 0x004295E0 SYMBOL
// _$E85
// SYNTHETIC: GAMEMD 0x00429600 SYMBOL
// _$E88
// SYNTHETIC: GAMEMD 0x00429620 SYMBOL
// _$E91
// SYNTHETIC: GAMEMD 0x00429640 SYMBOL
// _$E94
// SYNTHETIC: GAMEMD 0x00429660 SYMBOL
// _$E97
// SYNTHETIC: GAMEMD 0x004296A0 SYMBOL
// _$E100
// SYNTHETIC: GAMEMD 0x004296D0 SYMBOL
// _$E103
// SYNTHETIC: GAMEMD 0x00429700 SYMBOL
// _$E106
// SYNTHETIC: GAMEMD 0x00429730 SYMBOL
// _$E109
// SYNTHETIC: GAMEMD 0x00429740 SYMBOL
// _$E112
// SYNTHETIC: GAMEMD 0x00429760 SYMBOL
// _$E115

// FUNCTION: GAMEMD 0x00429780
Cell Follow_Path(Cell const & cell, int count, FacingType const * path)
{
	Cell result = cell;
	for (int i = 0; ; i++) {
		if (i >= count) {
			return(result);
		}
		result = Next_Cell(result, path[i]);
	}
}

static Cell Follow_Path2(Cell const & cell, int count, FacingType const * path)
{
	return(Follow_Path(cell, count, path));
}

// FUNCTION: GAMEMD 0x00429830
double AStarClass::Get_Movement_Cost(CellClass **from, CellClass **to, bool bridge, MoveType move, FootClass * foot)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::AStarEdge edge{move};
#else
	static float _costs[MOVE_COUNT] = {
		1.0,
		1000.0,
		1.0,
		1.0,
		60.0,
		20.0,
		8.0,
		10000.0
	};
#endif

	CellClass ** from_cells = from;
	CellClass ** to_cells = to;
	CellClass * from_cell = from_cells[0];
	CellClass * to_cell = to_cells[0];

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	float cost = _costs[move];
#endif

	FootClass *next_occupier;
	FootClass * occupier;
	CellClass * cellptr = to_cell;

	bool on_bridge = bridge;

	if (move == MOVE_MOVING_BLOCK) {
		ObjectClass * object = cellptr->Cell_Occupier(on_bridge);
		occupier = (FootClass *)object;
		int depth = 0;
		bool clear = false;
		if (Avoidance == AVOIDANCE_NONE) {
			for (; depth < 10; depth++) {
				if (occupier == NULL) {
					clear = true;
					break;
				}

				if (!occupier->Is_Foot()) {
					clear = false;
					break;
				}

				FacingType facing;

				if (occupier->Speed == 0.0) {
					facing = occupier->Path[0];
					if (facing == FACING_NONE) {
						clear = true;
						break;
					}
				} else {
					facing = occupier->PrimaryFacing.Current().As_Dir8();
				}

#ifdef YR_ECS_PATH_FILTER
				// All foot objects use ObjectClass::Get_Cell. Read their current
				// position on every hop. Keep the original invalid-cell side effect.
				const Cell next = ::Adjacent_Cell(occupier->Get_Coord().As_Cell(), facing);
				const int slot = next.X + MAP_CELL_W * next.Y;
				cellptr = unsigned(slot) < MAP_CELL_TOTAL ? Map.Array[slot] : nullptr;
				if (!cellptr) cellptr = &Map[next];
#else
				cellptr = &Map[::Adjacent_Cell(occupier->Get_Cell(), facing)];
#endif
				on_bridge = cellptr->IsUnderBridge && (occupier->IsOnBridge || occupier->Get_Cell_Ptr()->Height - cellptr->Height > 2);
				next_occupier = (FootClass *)cellptr->Cell_Occupier(on_bridge);
				occupier = (FootClass *)next_occupier;
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		edge.traffic = YR::ECS::AStarEdge::Moving(clear, Avoidance != AVOIDANCE_NONE, Avoidance == AVOIDANCE_HARD);
#else
		if (!clear || Avoidance != AVOIDANCE_NONE) {
			cost = 4.0f;
		}
		if (Avoidance == AVOIDANCE_HARD) {
			cost = 1000.0f;
		}
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	edge.predicted = to_cell->IsPredictedPath;
#else
	if (to_cell->IsPredictedPath) {
		cost = cost * 4.0f;
	}
#endif

	if (bridge && IsAvoidBridges) {

		static const int _bridge_cell_offset1[FACING_COUNT] =  { -2,    -2,     0,     1, 1,   1,   0,  -2 };
		static const int _bridge_cell_offset2[FACING_COUNT] =  {  0, -2 * MAP_CELL_W, -2 * MAP_CELL_W, -2 * MAP_CELL_W, 0, MAP_CELL_W, MAP_CELL_W, MAP_CELL_W };

		static const FacingType _bridge_facings[3][3] = {
			{ FACING_NW, FACING_N, FACING_NE },
			{ FACING_W, FACING_NONE, FACING_E },
			{ FACING_SW, FACING_S, FACING_SE }
		};

		float multiplier = 1.0f;

		Cell step(to_cell->CellID - from_cell->CellID);

		unsigned int dir = _bridge_facings[step.Y + 1][step.X + 1];

		CellClass *cell1;
		CellClass *cell2;
		int cell2_offset;

		if (to_cell->IsBridgeEastWest) {
			cell2_offset = _bridge_cell_offset2[(dir - FACING_S) % FACING_COUNT];
			cell1 = to[_bridge_cell_offset2[dir]];
			cell2 = to[cell2_offset];
		} else {
			cell2_offset = _bridge_cell_offset1[(dir - FACING_S) % FACING_COUNT];
			cell1 = to[_bridge_cell_offset1[dir]];
			cell2 = to[cell2_offset];
		}

		if (!cell1->IsUnderBridge) {
			multiplier = 10.0f;
		} else if (cell2->IsUnderBridge) {
			multiplier = 2.0f;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		edge.bridge = multiplier;
	}
	return edge.Cost();
#else
		float result = cost * multiplier;
		return(result);

	}
	return(cost);
#endif
}

// FUNCTION: GAMEMD 0x00429A90
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
PathStruct * AStarClass::Find_Path_Regular(Cell const & from, Cell const & to, FootClass *foot, AStarPathResult & result, int max_loops, bool with_hs)
#else
PathStruct * AStarClass::Find_Path_Regular(Cell const & from, Cell const & to, FootClass *foot, FacingType *moves, int max_loops, bool with_hs)
#endif
{
	FacingType face;

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	static float _facing_costs[FACING_COUNT] = {
		0.001f,
		0.005f,
		0.002f,
		0.006f,
		0.003f,
		0.007f,
		0.004f,
		0.008f,
	};
#endif

	int tries = 0;

	CellClass ** to_pptr = &Map.Array[MAP_CELL_W * to.Y + to.X];
	CellClass ** from_pptr = &Map.Array[MAP_CELL_W * from.Y + from.X];

	CellClass * to_ptr = *to_pptr;
	CellClass * from_ptr = *from_pptr;

	if (!from_ptr || !to_ptr) {
		return(NULL);
	}

	DestCellHeight = (foot->RTTI == RTTI_AIRCRAFT || !to_ptr->IsUnderBridge) ? to_ptr->Height : to_ptr->Height + BRIDGE_CELL_HEIGHT;

	CurrentCellHeight = (foot->RTTI == RTTI_AIRCRAFT || !foot->IsOnBridge) ? from_ptr->Height : from_ptr->Height + BRIDGE_CELL_HEIGHT;

	if (foot->TClass->IsTrain) {
		if (from_ptr->IsUnderBridge) {
			if (abs(foot->PositionCoord.Z / LEVEL_LEPTON_H - CurrentCellHeight) > 2) {
				CurrentCellHeight += BRIDGE_CELL_HEIGHT;
			}
		}
	}

	ObjectSpeed = foot->TClass->Speed;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int MapCellStride = Stride;
	const auto& AStarFacingToOffset = FacingOffsets;
	auto& HierNodeIndex = Route.HierNodeIndex;
	auto& HierLastNodeCell = Route.HierLastNodeCell;
	const auto& HierSubzonePathCount = Route.HierSubzonePathCount;
	const auto& HierSubzonePath = Route.HierSubzonePath;
	const int * fine_final_ids = Route.HierOnPath[SUBZONE_FINE].get();
#ifdef YR_ECS_PATH_FILTER
	// SizeRegularGrid and MapClass allocate the same row-major square.
	// Private or resized searches may still have a different stride.
	const int grid_count = Stride * Stride;
	const bool same_grid = Stride == Map.PlayRect.Width + Map.PlayRect.Height + 1 &&
		grid_count == Map.CellZoneCount;
#endif
#else
	int * fine_final_ids = HierOnPath[0];
#endif
	HierNodeIndex = 0;
	HierLastNodeCell = from;
#ifdef YR_DIRECT_CORRIDOR
#include "game/corridor.inc"
#endif
	RegularOpenNode * working_node = Create_Node(0, from_pptr, to, 0.0);

	if (from == to && CurrentCellHeight == DestCellHeight) {
		return(NULL);
	}

	if (Avoidance != AVOIDANCE_NONE) {
#ifdef YR_ECS_PATH_TRACE
		++YR::ECS::PathProbe::trace.avoidance;
#endif
		Apply_Path_Collision_Avoidance(foot);
	}
	int start_index = from_ptr->CellID.X + MapCellStride * from_ptr->CellID.Y;
	if (CurrentCellHeight > from_ptr->Height) {
		RegularBridgeVisited[start_index] = UniqueID;
		RegularBridgeMovementCosts[start_index] = 0;
	} else {
		RegularVisited[start_index] = UniqueID;
		RegularMovementCosts[start_index] = 0;
	}

	static const int _offsets[FACING_COUNT] = {
		-MAP_CELL_W,
		-MAP_CELL_W + 1,
		1,
		MAP_CELL_W + 1,
		MAP_CELL_W,
		MAP_CELL_W - 1,
		-1,
		-MAP_CELL_W - 1
	};

	bool is_train = false;
	if (foot->TClass->IsTrain) {
		is_train = true;
		for (face = FACING_FIRST; face <= FACING_COUNT; face++) {
			int facing_diff = foot->PrimaryFacing.Current().As_Dir8() - face;
			int abs_diff = abs(facing_diff);
			if (abs_diff > FACING_E && abs_diff < FACING_W && face != FACING_COUNT) {
				CellClass * & neighbor = from_pptr[_offsets[face]];
				int neighbor_index = neighbor->CellID.X + MapCellStride * neighbor->CellID.Y;
				if (CurrentCellHeight > neighbor->Height + 1) {
					RegularBridgeVisited[neighbor_index] = UniqueID;
					RegularBridgeMovementCosts[neighbor_index] = 0;
				} else {
					RegularVisited[neighbor_index] = UniqueID;
					RegularMovementCosts[neighbor_index] = 0;
				}
			}
		}
	}

	bool is_passive = foot->RTTI == RTTI_UNIT && ((UnitClass *)foot)->Class->Passive;
#ifdef YR_PATH_FLAT_TRIAL
	// Offline trial only: the measured burst improvement does not yet
	// justify enabling this shortcut in regular games.
	static thread_local YR::Navigation::FlatRows flatRows;
	const auto* vehicle = foot->RTTI == RTTI_UNIT ? static_cast<UnitClass*>(foot)->Class : nullptr;
	const bool plain = vehicle && with_hs && !is_train && !foot->IsOnBridge &&
		(vehicle->Speed == SPEED_TRACK || vehicle->Speed == SPEED_WHEEL) &&
		vehicle->MovementRestrictedTo == LAND_NONE && !vehicle->Underwater &&
		vehicle->Locomotor == CLSID_DriveLocomotion &&
		PathBench::Traffic::active && !PathBench::Traffic::oldEdges;
	if (plain) {
		const auto& rect = Map.LocalRect;
		flatRows.SetBounds(Map.PlayRect.Width,rect.X,rect.Y,rect.Width,rect.Height);
	}
#endif
#ifdef YR_PATH_BENCHMARK
	const auto query = PathBench::Traffic::edges ? ++PathBench::Traffic::searchID : 0;
#endif

	if (max_loops < 0) {
		max_loops = (USHRT_MAX - 8);
	}

	while (working_node && tries < max_loops) {
		CellClass ** working_from = working_node->Node->CellSlot;
		if (working_from == to_pptr && working_node->Node->CellHeight == DestCellHeight) {
			break;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		FrameCost::Add(FrameCost::PathNodes);
#ifdef YR_PATH_BENCHMARK
		++PathBench::Traffic::expanded;
#endif
#endif
		Cell & from_id = working_from[0]->CellID;
#ifdef YR_ECS_PATH_TRACE
		auto& probe = YR::ECS::PathProbe::trace;
		++probe.nodes;
		probe.Add(from_id);
		probe.Add(CurrentCellHeight);
#endif
		RegularOpenNode * temp_node = NULL;
		int from_index = from_id.X + MapCellStride * from_id.Y;

		for (face = FACING_FIRST; face <= FACING_COUNT; face++) {

			CellClass ** neighbor_slot;
			if (face == TUNNEL) {
				int tube = (*working_from)->Tube;
				if (tube != -1) {
					Cell exit_cell = Tubes[tube]->Exit;
					neighbor_slot = &Map.Array[MAP_CELL_W * exit_cell.Y + exit_cell.X];
				} else {
					static CellClass * NoneCell = NULL;
					neighbor_slot = &NoneCell;
				}
			} else {
				neighbor_slot = &working_from[_offsets[face]];
			}

			CellClass * neighbor_cell = *neighbor_slot;
			CellClass ** working_to = neighbor_slot;

			if (neighbor_cell == NULL) {
				continue;
			}

			Cell & neighbor_id = neighbor_cell->CellID;
			int node_index;
			if (face != TUNNEL) {
				node_index = from_index + AStarFacingToOffset[face];
			} else {
				node_index = neighbor_id.X + MapCellStride * neighbor_id.Y;
			}

			bool base_level = !neighbor_cell->IsUnderBridge || abs(CurrentCellHeight - neighbor_cell->Height) <= 1;

#ifdef YR_ECS_PATH_FILTER
			// A stamped neighbor which fails the native cost test needs no
			// hierarchical lookup. Keep the second visit case: even a visited
			// destination can terminate this search if it is now blocked.
			if (unsigned(node_index) >= unsigned(grid_count)) continue;
			const bool visited = Is_Visited(0, base_level, node_index);
			if (visited && working_node->MovementCost + 1.009 >
					(base_level ? RegularMovementCosts[node_index] : RegularBridgeMovementCosts[node_index])) continue;
			SubzoneIndex subzone_id = 0;
			if (with_hs) {
				const int zone_index = same_grid ? node_index : Map.Get_Cell_Zone_Index(neighbor_id);
				subzone_id = Map.CellSubzones[zone_index].SubzoneID[SUBZONE_FINE];
				if (base_level && !neighbor_cell->AdjacentObjectCount &&
					(unsigned(subzone_id) >= unsigned(Route.Capacity[SUBZONE_FINE]) ||
					 fine_final_ids[subzone_id] != Route.UniqueID)) continue;
			}
#else
			CellSubzoneStruct * subzone = &Map.CellSubzones[Map.Get_Cell_Zone_Index(neighbor_id)];
			short subzone_id = subzone->SubzoneID[SUBZONE_FINE];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (with_hs && fine_final_ids[subzone_id] != Route.UniqueID && base_level && !neighbor_cell->AdjacentObjectCount) {
#else
			if (fine_final_ids[subzone_id] != UniqueID && base_level && !neighbor_cell->AdjacentObjectCount && with_hs) {
#endif
				continue;
			}

			if (base_level && Is_Visited(0, true, node_index) && (working_node->MovementCost + 1.009) > RegularMovementCosts[node_index]) {
				continue;
			}

			if (!base_level && Is_Visited(0, false, node_index) && (working_node->MovementCost + 1.009) > RegularBridgeMovementCosts[node_index]) {
				continue;
			}
#endif
			MoveType move;
#ifdef YR_PATH_FLAT_TRIAL
			// Same-height, empty ordinary tiles only. All object, reservation,
			// overlay and special terrain cases retain UnitClass::Can_Enter_Cell.
			const bool shared = plain && face != TUNNEL && !neighbor_cell->Cell_Occupier() &&
				!(neighbor_cell->Flag.Composite & 0x3F) && neighbor_cell->Overlay == OVERLAY_NONE &&
				neighbor_cell->Height == CurrentCellHeight && !neighbor_cell->Ramp &&
				!neighbor_cell->IsUnderBridge && !(*working_from)->IsUnderBridge &&
				neighbor_cell->Tube == TUBE_NONE && (*working_from)->Tube == TUBE_NONE &&
				neighbor_cell->Passability == PASSABLE_LAND &&
				flatRows.Inside(neighbor_id.X,neighbor_id.Y,CurrentCellHeight) &&
				Ground[neighbor_cell->Land_Type()].Cost[vehicle->Speed] != 0;
			if (shared) {
				// Never reuse a locomotor response, including piggyback overrides.
				move = UseLocomotorEnterCheck && foot->Locomotion
					? foot->Locomotion->Can_Enter_Cell(reinterpret_cast<CellStruct&>(neighbor_id)) : MOVE_OK;
			} else
#endif
			{
				move = foot->Can_Enter_Cell(neighbor_cell, face, CurrentCellHeight, *working_from, UseLocomotorEnterCheck);
			}
#ifdef YR_PATH_BENCHMARK
			if (query) {
				std::fprintf(PathBench::Traffic::edges,"%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
					Frame,query,neighbor_id.X,neighbor_id.Y,int(face),CurrentCellHeight,int(!base_level),
					int(ObjectSpeed),int(foot->TClass->MZone),int(move),
					int(!neighbor_cell->Cell_Occupier(!base_level) && !(neighbor_cell->Flag.Composite & 0x3F)));
			}
#endif
#ifdef YR_ECS_PATH_TRACE
			++probe.checks;
			if (move == MOVE_MOVING_BLOCK || move >= MOVE_NO) ++probe.blocks;
			probe.Add(face);
			probe.Add(neighbor_id);
			probe.Add(move);
#endif
			if (is_train && move < MOVE_NO) {
				move = MOVE_OK;
			}

#ifdef YR_ECS_PATH_FILTER
			// Only new nodes consume a cost. In particular a discarded moving
			// blocker must not trigger the ten-cell occupancy prediction.
			if (move < MOVE_NO) {
				if (visited) continue;
#endif
			float movement_cost;
#ifdef YR_ECS_PATH_FILTER
			if (move == MOVE_OK && base_level && face != TUNNEL) {
				// The base MOVE_OK cost is exactly one. Occupancy prediction
				// and bridge multipliers cannot apply to this edge.
				movement_cost = YR::ECS::AStarEdge::Score(neighbor_cell->IsPredictedPath ? 4.0 : 1.0, MovementCostMultiplier, face);
			} else
#endif
			if (face != TUNNEL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const double cost = Get_Movement_Cost(working_from, working_to, base_level == 0, move, foot);
				movement_cost = YR::ECS::AStarEdge::Score(cost, MovementCostMultiplier, face);
#else
				movement_cost = Get_Movement_Cost(working_from, working_to, base_level == 0, move, foot) * MovementCostMultiplier + _facing_costs[face];
#endif
			} else {
				Cell & from_cell = working_from[0]->CellID;
				int dx = from_cell.X - neighbor_id.X;
				int dy = from_cell.Y - neighbor_id.Y;
				movement_cost = max(abs(dx), abs(dy));
			}

#ifndef YR_ECS_PATH_FILTER
			if (move < MOVE_NO) {
				if (Is_Visited(0, base_level, node_index)) {
					continue;
				}
#endif

				RegularOpenNode * new_node = Create_Node(working_node, working_to, to, movement_cost);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                if (!new_node) {
                    working_node = NULL;
                    goto breakout;
                }
#endif
				if (temp_node == NULL) {
					temp_node = new_node;
				} else {
					if (new_node->Score < temp_node->Score) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                        if (!RegularQueue->Insert(*temp_node)) {
                            working_node = NULL;
                            goto breakout;
                        }
#else
                        RegularQueue->Insert(*temp_node);
#endif
						temp_node = new_node;
					} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                        if (!RegularQueue->Insert(*new_node)) {
                            working_node = NULL;
                            goto breakout;
                        }
#else
                        RegularQueue->Insert(*new_node);
#endif
					}
				}

				if (base_level) {
					RegularVisited[node_index] = UniqueID;
					RegularMovementCosts[node_index] = new_node->MovementCost;
				} else {
					RegularBridgeVisited[node_index] = UniqueID;
					RegularBridgeMovementCosts[node_index] = new_node->MovementCost;
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                if (with_hs && HierNodeIndex + 1 < HierSubzonePathCount[SUBZONE_FINE] &&
                    subzone_id == HierSubzonePath[SUBZONE_FINE][HierNodeIndex + 1]) {
#else
                if (subzone_id == HierSubzonePath[SUBZONE_FINE][HierNodeIndex + 1]) {
#endif
					HierNodeIndex++;
					HierLastNodeCell = neighbor_id;
				}
			} else if (working_to == to_pptr && !is_passive) {
				if (abs(CurrentCellHeight - DestCellHeight) <= 1) {
					goto breakout;
				}
			}
		}

		if (temp_node) {
			working_node = RegularQueue->Replace_Root(*temp_node);
		} else {
			working_node = RegularQueue->Extract_Min();
		}

		if (working_node) {
			CurrentCellHeight = working_node->Node->CellHeight;
		}
		tries++;
	}

breakout:

    if (tries == 10000 || working_node == NULL || tries == max_loops || working_node->PathLength < 2
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        || working_node->PathLength > AStarPathResult::MaxLength
#endif
        ) {
		if (Avoidance != AVOIDANCE_NONE) {
			Apply_Path_Collision_Avoidance(foot);
		}
		return(NULL);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Heights are only used by the two smoothing passes. Keep them out of
	// Basic_Path's recursive follower frames, and leave unused slots untouched.
	unsigned int heights[AStarPathResult::MaxLength];
	PathStruct * final_path = Build_Final_Path(working_node, result, heights);
#else
	PathStruct * final_path = Build_Final_Path(working_node, moves);
#endif
#ifdef YR_PATH_BENCHMARK
	PathBench::Route("raw", foot->Fetch_ID(), from, to, final_path);
	PathBench::Traffic::Raw(*final_path);
#endif
#ifdef YR_DIRECT_CORRIDOR
	if (candidate && !matched && working_node->Node->CellSlot == to_pptr && final_path->Cost == span &&
		key.generation == YR::Navigation::routes.generation)
		corridors.Learn(key, from.X, from.Y, final_path->Length-1, facing, final_path->Command);
#endif
	Cut_Corners(final_path, foot);
	Optimize_Moves(final_path, foot);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	final_path->Height = nullptr;
#endif

	if (Avoidance != AVOIDANCE_NONE) {
		Apply_Path_Collision_Avoidance(foot);
	}
	return(final_path);
}

// FUNCTION: GAMEMD 0x0042A460
AStarClass::RegularOpenNode * AStarClass::Create_Node(RegularOpenNode * parent, CellClass ** cell, Cell const & to, float movement_cost)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    // Check both counters before either changes, and before forming an out-of-range pointer.
    if (RegularOpenNodes->ActiveCount >= RegularCapacity || RegularNodes->ActiveCount >= RegularCapacity)
        return NULL;
#endif
	RegularOpenNode * open_node = &RegularOpenNodes->Nodes[RegularOpenNodes->ActiveCount++];
	RegularNode * node_data = &RegularNodes->Nodes[RegularNodes->ActiveCount++];
	node_data->CellSlot = cell;

	if (parent != NULL) {
		node_data->Parent = parent->Node;
		CellClass * current_cell = *node_data->CellSlot;
		CellClass * parent_cell = *parent->Node->CellSlot;
		node_data->CellHeight = current_cell->Height;
		RegularNode * parent_node_data = parent->Node;
		if (current_cell->IsUnderBridge) {
			if (parent_cell->IsUnderBridge && (parent_node_data->CellHeight == parent_cell->Height + BRIDGE_CELL_HEIGHT)) {
				node_data->CellHeight += BRIDGE_CELL_HEIGHT;
			} else if (!parent_cell->IsUnderBridge && abs((current_cell->Height - parent->Node->CellHeight) + BRIDGE_CELL_HEIGHT - 1) <= 1) {
				node_data->CellHeight += BRIDGE_CELL_HEIGHT;
			}
		}
	} else {
		node_data->Parent = NULL;
		node_data->CellHeight = CurrentCellHeight;
	}

	open_node->Node = node_data;
	if (parent != NULL) {
		open_node->MovementCost = movement_cost + parent->MovementCost;
		open_node->PathLength = parent->PathLength + 1;
	} else {
		open_node->MovementCost = 0.0;
		open_node->PathLength = 1;
	}

	Cell & cell_id = (*cell)->CellID;
	int dx = abs(cell_id.X - to.X);
	int dy = abs(cell_id.Y - to.Y);

	open_node->Score = open_node->MovementCost + fastmath::sqrt(dx * dx + dy * dy);
	return(open_node);
}

// FUNCTION: GAMEMD 0x0042A5B0
void AStarClass::Clear(void)
{
	RegularNodes->ActiveCount = 0;
	RegularOpenNodes->ActiveCount = 0;
	RegularQueue->Clear();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Route.Advance();
	if (UniqueID == INT_MAX) {
		std::fill_n(RegularVisited.get(), Stride * Stride, 0);
		std::fill_n(RegularBridgeVisited.get(), Stride * Stride, 0);
		UniqueID = 0;
	}
	++UniqueID;
#else
	int i;
	HierQueue->Clear();

	UniqueID++;

	if (UniqueID == 0) {
		for (i = MapCellStride * MapCellStride - 1; i >= 0; i--) {
			RegularVisited[i] = NULL;
			RegularBridgeVisited[i] = NULL;
		}

		for (i = 0; i < ARRAY_SIZE(HierOnPath); i++) {
			int * final_ids = HierOnPath[i];
			int * working_ids = HierOpened[i];
			float * costs = HierCosts[i];
			int count = Map.SubzoneTrackingEntryCount[i];
			for (int j = count - 1; j >= 0; j--) {
				final_ids[j] = 0;
				working_ids[j] = 0;
				costs[j] = 0;
			}
		}

		UniqueID++;
	}
#endif
}

// FUNCTION: GAMEMD 0x0042A690
bool AStarClass::Is_Visited(int, bool base_level, int index)
{
	if (base_level) {
		if (RegularVisited[index] != UniqueID) {
			return(false);
		}
		return(true);
	}
	if (RegularBridgeVisited[index] != UniqueID) {
		return(false);
	}
	return(true);
}

// FUNCTION: GAMEMD 0x0042A6D0
AStarClass::AStarClass(void) :
	field_0(false),
	IsAvoidBridges(false),
	field_2(false),
	IsAvoidPathCollision(true),
	MovementCostMultiplier(1),
	UseLocomotorEnterCheck(true),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	UniqueID(0),
	ObjectSpeed(-1),
	Avoidance(AVOIDANCE_NONE)
{
}

AStarClass::~AStarClass() = default;
#else
	RegularVisited(NULL),
	RegularBridgeVisited(NULL),
	RegularBridgeMovementCosts(NULL),
	RegularMovementCosts(NULL),
	UniqueID(-1),
	ObjectSpeed(-1),
	IsHSEnabled(true),
	Avoidance(AVOIDANCE_NONE),
	HierNodeIndex(-1),
	HierLastNodeCell(0,0)
{
    RegularQueue = new PriorityQueueClass<RegularOpenNode>(65536);
    HierQueue = new PriorityQueueClass<AStarHierarchicalNode>(10000);
	RegularOpenNodes = new RegularOpenNodePool;
	RegularNodes = new RegularNodePool;

	RegularNodes->ActiveCount = 0;
	RegularOpenNodes->ActiveCount = 0;
	RegularQueue->Clear();
	HierQueue->Clear();

	for (int i = 0; i < 3; i++) {
		HierOnPath[i] = NULL;
		HierOpened[i] = NULL;
		HierCosts[i] = NULL;
		HierBannedEdges[i].Clear();
		memset(HierSubzonePath[i], 0, sizeof(HierSubzonePath[i]));
		HierSubzonePathCount[i] = 0;
	}
    HierNodePool = new AStarHierarchicalNode[10000];
}

// FUNCTION: GAMEMD 0x0042A900
AStarClass::~AStarClass(void)
{
	delete RegularQueue;
	RegularQueue = NULL;

	delete HierQueue;
	HierQueue = NULL;

	if (RegularOpenNodes != NULL) {
		delete RegularOpenNodes;
	}
	RegularOpenNodes = NULL;

	if (RegularNodes != NULL) {
		delete RegularNodes;
	}
	RegularNodes = NULL;

	if (RegularVisited != NULL) {
		delete RegularVisited;
		RegularVisited = NULL;
	}

	if (RegularBridgeVisited != NULL) {
		delete RegularBridgeVisited;
		RegularBridgeVisited = NULL;
	}

	if (RegularMovementCosts != NULL) {
		delete RegularMovementCosts;
		RegularMovementCosts = NULL;
	}

	if (RegularBridgeMovementCosts != NULL) {
		delete RegularBridgeMovementCosts;
		RegularBridgeMovementCosts = NULL;
	}

	for (int i = 0; i < 3; i++) {
		if (HierOnPath[i]) {
			delete HierOnPath[i];
			HierOnPath[i] = NULL;
		}

		if (HierOpened[i]) {
			delete HierOpened[i];
			HierOpened[i] = NULL;
		}

		if (HierCosts[i]) {
			delete HierCosts[i];
			HierCosts[i] = NULL;
		}
	}

	delete [] HierNodePool;
}
#endif

// FUNCTION: GAMEMD 0x0042AA40
FacingType Facing_Between(Cell const & cell1, Cell const & cell2)
{
	static FacingType _table[3][3] = {
		{ FACING_SE, FACING_S, FACING_SW },
		{ FACING_E, FACING_NONE, FACING_W },
		{ FACING_NE, FACING_N, FACING_NW }
	};

	if (abs(cell2.Y - cell1.Y) <= 1 && abs(cell2.X - cell1.X) <= 1) {
		return(_table[cell2.Y - cell1.Y + 1][cell2.X - cell1.X + 1]);
	}
	return(FACING_COUNT);
}

// FUNCTION: GAMEMD 0x0042AA90
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
PathStruct * AStarClass::Build_Final_Path(RegularOpenNode *final_node, AStarPathResult & result, unsigned int (&heights)[AStarPathResult::MaxLength])
#else
PathStruct * AStarClass::Build_Final_Path(RegularOpenNode *final_node, FacingType *moves)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!final_node || final_node->PathLength <= 0 || final_node->PathLength > AStarPathResult::MaxLength)
		return nullptr;
	PathStruct & path = result.Path;
	FacingType * moves = result.Moves;
	heights[final_node->PathLength - 1] = 0;
	path.Height = heights;
	path.LastFixup = Cell(0, 0); // Cell() leaves its coordinates uninitialized on the stack.
#else
	static PathStruct path;
	path.Height = CellHeights;
#endif

	path.Cost			= int(final_node->Score);
	path.Length 		= final_node->PathLength;
	path.Overlap		= 0;
	path.LastOverlap.X	= 0;
	path.LastOverlap.Y	= 0;
	path.Command 		= moves;

	RegularNode * current = final_node->Node;
	RegularNode * parent = current->Parent;

	for (int i = (final_node->PathLength - 2); i >= 0; i--) {
		if (parent != NULL) {
			path.Height[i] = parent->CellHeight;
			moves[i] = Facing_Between((*current->CellSlot)->CellID, (*parent->CellSlot)->CellID);
		}
		current = current->Parent;
		parent = parent->Parent;
	}

	moves[final_node->PathLength - 1] = FACING_NONE;

	path.Start = (*current->CellSlot)->CellID;

	if (path.Cost == 0) {
		path.Cost = 1;
	}
	return(&path);
}

// SYNTHETIC: GAMEMD 0x0042ABF0 SYMBOL
// _$E118

// FUNCTION: GAMEMD 0x0042AC00
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void AStarClass::Update_Map_Dimensions(Rect const & dimensions)
{
	SizeRegularGrid(dimensions.Height + dimensions.Width + 1);
	// Only the main search publishes dimensions for the map generator.
	if (this == &Search) {
		MapCellStride = Stride;
		std::copy_n(FacingOffsets, FACING_COUNT, AStarFacingToOffset);
	}
}

void AStarClass::SizeRegularGrid(int stride)
{
	if (Stride == stride) return;
	const int count = stride * stride;
	auto visited = std::make_unique<int[]>(count);
	auto bridges = std::make_unique<int[]>(count);
	// Movement costs are only read after a stamp match.
	std::unique_ptr<float[]> costs(new float[count]);
	std::unique_ptr<float[]> bridgeCosts(new float[count]);
	RegularVisited.swap(visited);
	RegularBridgeVisited.swap(bridges);
	RegularMovementCosts.swap(costs);
	RegularBridgeMovementCosts.swap(bridgeCosts);
	Stride = stride;
	UniqueID = 0;
	FacingOffsets[FACING_N]	= -Stride;
	FacingOffsets[FACING_NE]	= 1 - Stride;
	FacingOffsets[FACING_E]	= +1;
	FacingOffsets[FACING_SE]	= Stride + 1;
	FacingOffsets[FACING_S]	= +Stride;
	FacingOffsets[FACING_SW]	= Stride - 1;
	FacingOffsets[FACING_W]	= -1;
	FacingOffsets[FACING_NW]	= -1 - Stride;
}
#else
void AStarClass::Update_Map_Dimensions(Rect const & dimensions)
{
	if (RegularVisited != NULL) {
		delete RegularVisited;
		RegularVisited = NULL;
	}
	if (RegularBridgeVisited != NULL) {
		delete RegularBridgeVisited;
		RegularBridgeVisited = NULL;
	}
	if (RegularMovementCosts != NULL) {
		delete RegularMovementCosts;
		RegularMovementCosts = NULL;
	}
	if (RegularBridgeMovementCosts != NULL) {
		delete RegularBridgeMovementCosts;
		RegularBridgeMovementCosts = NULL;
	}

	MapCellStride = dimensions.Height + dimensions.Width + 1;
	int count = MapCellStride * MapCellStride;
	RegularBridgeVisited = new int[count];
	RegularVisited = new int[count];
	RegularMovementCosts = new float[count];
	RegularBridgeMovementCosts = new float[count];

	AStarFacingToOffset[FACING_N]	= -MapCellStride;
	AStarFacingToOffset[FACING_NE]	= 1 - MapCellStride;
	AStarFacingToOffset[FACING_E]	= +1;
	AStarFacingToOffset[FACING_SE]	= MapCellStride + 1;
	AStarFacingToOffset[FACING_S]	= +MapCellStride;
	AStarFacingToOffset[FACING_SW]	= MapCellStride - 1;
	AStarFacingToOffset[FACING_W]	= -1;
	AStarFacingToOffset[FACING_NW]	= -1 - MapCellStride;
}
#endif

// FUNCTION: GAMEMD 0x0042ACF0
void AStarClass::Apply_Path_Collision_Avoidance(FootClass * foot)
{
	if (IsAvoidPathCollision) {
		Cell current_cell = foot->Get_Cell();
		CellClass * current_cell_ptr = &Map[current_cell];
		CellClass * next_cell_ptr = &Map[::Adjacent_Cell(current_cell, foot->PrimaryFacing.Current().As_Dir8())];

		FootClass * blocker;
		bool on_bridge;
		if (next_cell_ptr->IsUnderBridge && (abs(current_cell_ptr->Height - next_cell_ptr->Height) > 3 || foot->IsOnBridge)) {
			blocker = (FootClass *)next_cell_ptr->Cell_Bridge_Occupier();
			on_bridge = true;
		} else {
			blocker = (FootClass *)next_cell_ptr->Cell_Occupier();
			on_bridge = false;
		}
		if (blocker == NULL) {
			blocker = Find_Moving_Blocker(next_cell_ptr->CellID, next_cell_ptr->Height + (on_bridge ? BRIDGE_CELL_HEIGHT : 0));
		}

		bool marked_path = false;
		const TechnoTypeClass * foot_type = foot->TClass;

		while (blocker != NULL) {
			if (blocker->RTTI == RTTI_UNIT || blocker->RTTI == RTTI_INFANTRY) {

				int index = 0;
				Cell blocker_cell = blocker->LastPathingCell;
				const TechnoTypeClass * blocker_type = blocker->TClass;

				if (Avoidance == AVOIDANCE_HARD || (foot_type != blocker_type && foot_type->MaxSpeed > blocker_type->MaxSpeed && Map.In_Local_Radar(blocker_cell, true))) {
					if (blocker->RTTI == RTTI_UNIT) {
						if (blocker->Path[0] == FACING_NONE || blocker->Path[1] == FACING_NONE) {
							blocker = (FootClass *)blocker->Next;
							continue;
						}
					} else {
						if (blocker->Path[0] == FACING_NONE || blocker->Path[1] == FACING_NONE || blocker->Path[2] == FACING_NONE) {
							blocker = (FootClass *)blocker->Next;
							continue;
						}
					}
				} else {
					blocker = (FootClass *)blocker->Next;
					continue;
				}

				marked_path = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				while (index < ARRAY_SIZE(blocker->Path) && blocker->Path[index] != FACING_NONE) {
#else
				while (blocker->Path[index] != FACING_NONE && index < ARRAY_SIZE(blocker->Path)) {
#endif
					FacingType facing = blocker->Path[index];
					blocker_cell = Next_Cell(blocker_cell, facing);
#ifdef YR_ECS_PATH_FILTER
					auto& predicted = Map[blocker_cell];
					predicted.IsPredictedPath = !predicted.IsPredictedPath;
#else
					Map[blocker_cell].IsPredictedPath = !Map[blocker_cell].IsPredictedPath;
#endif
					index++;
				}
			}
			blocker = (FootClass *)blocker->Next;
		}

		if (!marked_path && Avoidance == AVOIDANCE_SOFT) {
			Avoidance = AVOIDANCE_NONE;
			return;
		}

		for (int x = -2; x < 3; x++) {
			for (int y = -2; y < 3; y++) {
				Cell cell = Cell(next_cell_ptr->Fetch_CellID() + Cell(x, y));
				CellClass * cellptr = &Map[cell];
				if (cellptr->Flag.Composite && cellptr->Fetch_CellID() != current_cell) {
					cellptr->IsPredictedPath = !cellptr->IsPredictedPath;
				}
			}
		}

		next_cell_ptr->IsPredictedPath = !next_cell_ptr->IsPredictedPath;
	}
}

// FUNCTION: GAMEMD 0x0042B080
FootClass * AStarClass::Find_Moving_Blocker(Cell const & cell, int cell_height)
{
	Coord coord = Coord(cell, 0);
	coord.Z = cell_height * LEVEL_LEPTON_H;
	for (int y = -2; y < 3; y++) {
		for (int x = -2; x < 3; x++) {
			CellClass & neighbor = Map[Cell(x,y) + cell];
			FootClass * occupier = (FootClass *)neighbor.Cell_Occupier(neighbor.IsUnderBridge && abs(neighbor.Height - cell_height) > 2);
			while (occupier != NULL) {
				if (occupier->Is_Foot()) {
					if (occupier->Locomotion->Is_Moving_Here(coord)) {
						return(occupier);
					}
				}
				occupier = (FootClass *)occupier->Next;
			}
		}
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x0042B1C0
int Map_Cell_Index(Cell const & cell)
{
	return(((cell.X - cell.Y + Map.PlayRect.Width - 1) >> 1) + Map.PlayRect.Width * (cell.X - Map.PlayRect.Width + cell.Y - 1));
}

// FUNCTION: GAMEMD 0x0042B1F0
int Map_Cell_Count(void)
{
	return((2 * Map.PlayRect.Width) * (Map.PlayRect.Height + 4));
}

// FUNCTION: GAMEMD 0x0042B210
void AStarClass::Cut_Corners(PathStruct * path, FootClass * foot)
{
	int max_len = path->Length;

	max_len--;

	FacingType leg2_dir = FACING_NONE;

	unsigned int * heights = path->Height;
	FacingType * moves = path->Command;
	Cell source = path->Start;

	int leg1_start = 0;
	int leg2_start = 0;

	bool found_corner = false;

	int leg1_len = 0;
	int leg2_len = 0;

	Cell start_cell = source;
	Cell cursor_cell = source;

	FacingType leg1_dir = FACING_NONE;

	while (leg1_start + leg1_len < max_len && leg2_start + leg2_len < max_len) {

		if (!found_corner) {
			FacingType move_dir = moves[leg1_start + leg1_len];
			FacingType turn = Facing_Sub(move_dir, leg1_dir);

			if (move_dir == leg1_dir) {
				leg1_len++;

			} else if ((turn == FACING_90 || turn == FACING_270) && leg1_dir != FACING_NONE && leg1_dir != TUNNEL && move_dir != TUNNEL) {
				found_corner = true;
				leg2_dir = move_dir;
				leg2_len = 1;
				leg2_start = leg1_start + leg1_len;

			} else {
				leg1_start += leg1_len;
				leg1_len = 1;

				leg1_dir = (move_dir & 1) ? move_dir : FACING_NONE;
				start_cell = cursor_cell;
			}

			cursor_cell = Next_Cell(cursor_cell, move_dir);

		} else if (moves[leg2_len + leg2_start] == leg2_dir) {
			leg2_len++;

		} else {
			leg1_start += Try_Diagonal_Shortcut(foot, &moves[leg1_start], &heights[leg1_start], leg1_len, leg2_len, start_cell);
			leg1_len = 1;
			found_corner = false;

			cursor_cell = start_cell + AdjacentCell[(int)moves[leg1_start] & 0x07];
			leg1_dir = moves[leg1_start];
		}
	}

	if (found_corner) {
		Try_Diagonal_Shortcut(foot, &moves[leg1_start], &heights[leg1_start], leg1_len, leg2_len, start_cell);
	}
}

// FUNCTION: GAMEMD 0x0042B420
int AStarClass::Try_Diagonal_Shortcut(FootClass * foot, FacingType * moves, unsigned int * heights, int first_leg_length, int initial_second_leg_length, Cell & cell)
{
	int second_leg_length = initial_second_leg_length;
	FacingType second_leg_direction = moves[first_leg_length];
	FacingType first_leg_direction = moves[0];
	FacingType diagonal_direction = FacingType((first_leg_direction + second_leg_direction) >> 1);

	if (diagonal_direction + FACING_45 != second_leg_direction
	&& diagonal_direction + FACING_45 != first_leg_direction) {
		diagonal_direction = FACING_N;
	}

	if (first_leg_direction != TUNNEL && second_leg_direction != TUNNEL) {
		Cell diagonal_start_cell = cell;

		int max_diagonal_length = second_leg_length;
		second_leg_length = first_leg_length < max_diagonal_length ? first_leg_length : max_diagonal_length;
		if (second_leg_length < first_leg_length) {
			diagonal_start_cell = Follow_Path(diagonal_start_cell, first_leg_length - second_leg_length, moves);
		}

		double threat_avoidance = foot->Threat_Avoidance_Value();
		HouseClass * house = foot->House;

		while (second_leg_length > 0) {
			int moves_remaining = second_leg_length * 2;
			bool is_blocked = false;
			Cell scan_cell = Adjacent_Cell(diagonal_start_cell, diagonal_direction);
			int scan_height = heights[first_leg_length + second_leg_length - moves_remaining];
			CellClass * scan_cell_ptr = &Map[scan_cell];

			while (!is_blocked && moves_remaining > 0) {
				is_blocked = foot->Can_Enter_Cell(scan_cell_ptr, diagonal_direction, scan_height) != MOVE_OK
				|| scan_cell_ptr->IsPredictedPath
				|| Map.GetThreatPosed(diagonal_start_cell, house) * threat_avoidance >= 1.0;

				moves_remaining--;

				scan_cell = Adjacent_Cell(scan_cell, diagonal_direction);
				scan_cell_ptr = &Map[scan_cell];

				scan_height = (scan_height - scan_cell_ptr->Height == BRIDGE_CELL_HEIGHT && scan_cell_ptr->IsUnderBridge)
				? scan_cell_ptr->Height + BRIDGE_CELL_HEIGHT
				: scan_cell_ptr->Height;
			}

			if (!is_blocked) {
				FacingType * diagonal_moves = &moves[first_leg_length - second_leg_length];
				for (int move_index = 0; move_index < 2 * second_leg_length; move_index++) {
					diagonal_moves[move_index] = diagonal_direction;
				}

				cell = Follow_Path(cell, first_leg_length - second_leg_length, moves);
				return(first_leg_length - second_leg_length);
			}

			diagonal_start_cell = Adjacent_Cell(diagonal_start_cell, first_leg_direction);
			second_leg_length--;
		}

		cell = Follow_Path2(cell, first_leg_length, moves);
		return(first_leg_length);
	}

	int total_length = first_leg_length + second_leg_length;
	cell = Follow_Path2(cell, total_length, moves);
	return(total_length);
}

// FUNCTION: GAMEMD 0x0042B7F0
void AStarClass::Optimize_Moves(PathStruct * path, FootClass * foot)
{
	int splice_index;
	Cell splice_cell;
	FacingType * moves = path->Command;
	int max_len = path->Length;
	max_len--;
	int scan_index = 0;
	int prev_turn_index = 0;
	Cell cursor_cell = path->Start;
	unsigned int * heights = path->Height;
	int index;
	int last_turn_index = 0;
	int max_axis;
	int max_axis_extent = 0;
	Cell path_offset(0, 0);
	Cell last_turn_cell(0, 0);
	int max_dev_x = 0;
	int max_dev_y = 0;
	Cell candidate_offset(0, 0);
	while (scan_index < max_len && scan_index < 20) {
		FacingType move = moves[scan_index];
		FacingType step = moves[scan_index];

		if (step == TUNNEL) {
			cursor_cell = Adjacent_Cell(cursor_cell, FACING_N);
			path_offset = Cell(0, 0);
			scan_index++;
			prev_turn_index = scan_index;
			max_axis_extent = 0;
			max_dev_x = 0;
			max_dev_y = 0;
			candidate_offset = Cell(0, 0);
			last_turn_index = scan_index;
			last_turn_cell = Cell(0, 0);
			continue;
		}

		if (move == EMPTY) {
			scan_index++;
			continue;
		}

		Cell new_offset = Cell(path_offset + AdjacentCell[(int)move & 7]);
		Cell new_candidate_offset = Adjacent_Cell(candidate_offset, move);
		if (abs(new_candidate_offset.X) >= max_dev_x && abs(new_candidate_offset.Y) >= max_dev_y) {

			candidate_offset = new_candidate_offset;

			max_dev_x = abs(new_candidate_offset.X);
			max_dev_y = abs(new_candidate_offset.Y);

			max_axis = max(abs(new_offset.X), abs(new_offset.Y));

			cursor_cell = Adjacent_Cell(cursor_cell, step);
			if (max_axis_extent < max_axis) {
				max_axis_extent = max_axis;
			} else {
				splice_cell = cursor_cell;
				Splice_Path(moves, scan_index, prev_turn_index, splice_index, splice_cell);

				Plot_Straight_Line(&moves[splice_index], scan_index - splice_index + 1, splice_cell,
				Cell(cursor_cell - splice_cell), foot, heights[splice_index], false);
			}

			path_offset = new_offset;
			++scan_index;
		} else {
			if (last_turn_cell == Cell(0, 0)) {
				max_dev_x = 0;
				max_dev_y = 0;
				last_turn_cell = cursor_cell;
				last_turn_index = scan_index;
				candidate_offset = Cell(0, 0);
			} else {
				prev_turn_index = last_turn_index;
				path_offset = last_turn_cell - cursor_cell;
				max_dev_x = 0;
				max_dev_y = 0;
				candidate_offset = Cell(0, 0);
				max_axis_extent = max(abs(path_offset.X), abs(path_offset.Y));
				last_turn_cell = cursor_cell;
				last_turn_index = scan_index;
			}
		}
	}
	if (last_turn_cell != Cell(0, 0)) {
		Cell diff = cursor_cell - last_turn_cell;
		max_axis = max(abs(diff.X), abs(diff.Y));
		if ((scan_index - last_turn_index - 1) > max_axis) {
			scan_index--;
			splice_cell = cursor_cell;
			Splice_Path(moves, scan_index, last_turn_index, splice_index, splice_cell);

			Plot_Straight_Line(&moves[splice_index], scan_index - splice_index + 1, splice_cell,
				Cell(cursor_cell - splice_cell), foot, heights[splice_index], true);
		}
	}
	index = 0;
	int new_len = 0;
	FacingType dir = moves[index];
	while (dir != END && index < max_len) {
		if (dir != EMPTY) {
			moves[new_len++] = moves[index];
		}
		dir = moves[++index];
	}
	int fill = new_len;
	while (fill < path->Length + 1) {
		moves[fill++] = END;
	}

	path->Length = new_len + 1;
}

// FUNCTION: GAMEMD 0x0042BCA0
void AStarClass::Splice_Path(FacingType * moves, int start_index, int end_index, int & splice_index, Cell & cell)
{
	int max_radius = 0;

	Cell displacement;
	displacement.X = 0;
	displacement.Y = 0;

	int cur_index = start_index;
	Cell base = cell;
	bool found = false;

	while (cur_index >= end_index) {
		if (moves[cur_index] == EMPTY) {
			cur_index--;
		} else {
			FacingType back = Facing_Sub(moves[cur_index], 4);
			displacement = ::Adjacent_Cell(displacement, back);
			base = ::Adjacent_Cell(base, back);
			int abs_y = abs(displacement.Y);
			int abs_x = abs(displacement.X);
			int radius = MAX(abs_x, abs_y);
			if (radius > max_radius) {
				if (found) {
					splice_index = cur_index + 1;
					cell = ::Adjacent_Cell(base, Facing_Sub(back, 4));
					return;
				}
				max_radius = radius;
			} else {
				found = true;
			}
			cur_index--;
		}
	}

	splice_index = end_index;
	cell = base;
	return;
}

// FUNCTION: GAMEMD 0x0042BE20
bool AStarClass::Plot_Straight_Line(FacingType * moves, int move_count, Cell const & from, Cell const & to, FootClass * foot, int cell_height, bool fearless)
{
	int first_dist;
	int second_dist;
	int tries = 0;

	const int x = to.X;
	const int y = to.Y;

	FacingType first_dir;
	if (to.X < 0) {
		first_dir = to.Y < 0 ? FACING_NW : FACING_SW;
	} else {
		first_dir = to.Y < 0 ? FACING_NE : FACING_SE;
	}

	const int sub_xy = (int)to.X - (int)to.Y;
	const int sum_xy = (int)to.X + (int)to.Y;

	FacingType second_dir;
	if (sub_xy > 0) {
		second_dir = sum_xy > 0 ? FACING_E : FACING_N;
	} else {
		second_dir = sum_xy > 0 ? FACING_S : FACING_W;
	}

	int y_dist = abs(y);
	int x_dist = abs(x);

	first_dist = MIN(x_dist, y_dist);
	second_dist = MAX(x_dist, y_dist) - first_dist;

	double avoidance = foot->Threat_Avoidance_Value();
	int threats = 0;
	HouseClass * house = foot->House;
	bool avoid_threats = avoidance > 0.00001;

	bool blocked = false;

	while (tries < 2) {

		threats = 0;

		if (first_dist != 0) {
			int height = cell_height;

			blocked = false;
			Cell current = from;
			int count1 = first_dist;
			int count2 = second_dist;

			while (count1 > 0 && !blocked) {

				current = current + AdjacentCell[(int)first_dir & 7];
				CellClass * cellptr = &Map[current];

				if (avoid_threats && Map.GetThreatPosed(current, house) * avoidance >= 0.01) {
					threats++;
				}

				blocked = foot->Can_Enter_Cell(cellptr, first_dir, height) != MOVE_OK || cellptr->IsPredictedPath || threats > 3 || (!fearless && threats > 0);
				count1--;

				int step_height = cellptr->Height;

				if (height - step_height == BRIDGE_CELL_HEIGHT) {
					height = step_height + BRIDGE_CELL_HEIGHT;
					if (cellptr->IsUnderBridge) {
						continue;
					}
				}

				height = step_height;
			}

			while (count2 > 0 && !blocked) {

				current = Adjacent_Cell(current, second_dir);
				CellClass * cellptr = &Map[current];

				if (avoid_threats && Map.GetThreatPosed(current, house) * avoidance >= 0.01) {
					threats++;
				}

				blocked = foot->Can_Enter_Cell(cellptr, second_dir, height) != MOVE_OK || cellptr->IsPredictedPath || threats > 3 || (!fearless && threats > 0);
				count2--;

				int step_height = cellptr->Height;

				if (height - step_height == BRIDGE_CELL_HEIGHT) {
					height = step_height + BRIDGE_CELL_HEIGHT;
					if (cellptr->IsUnderBridge) {
						continue;
					}
				}

				height = step_height;
			}
		}

		if (first_dist == 0 || blocked) {
			swap(second_dir, first_dir);
			swap(second_dist, first_dist);
		} else {
			int i;
			for (i = 0; i < first_dist; i++) {
				moves[i] = first_dir;
			}
			for (i = 0; i < second_dist; i++) {
				moves[first_dist + i] = second_dir;
			}
			for (i = 0; i < move_count - first_dist - second_dist; i++) {
				moves[first_dist + second_dist + i] = EMPTY;
			}
			return(true);
		}
		tries++;
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0042C1C0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Reset follows a map replacement or a subzone update. Grow only when
// necessary. New searches use distinct stamps even if the graph shrinks or
// reuses IDs, so no node data has to be copied or scanned on ordinary edits.
void AStarClass::Hierarchy::Reset()
{
	for (int i = 0; i < SUBZONE_COUNT; ++i) {
		const int count = Map.SubzoneTrackingEntryCount[i];
		if (count <= Capacity[i]) continue;
		const int size = (std::max)(count, Capacity[i] + Capacity[i] / 4);
		auto path = std::make_unique<int[]>(size);
		auto opened = std::make_unique<int[]>(size);
		std::unique_ptr<float[]> costs(new float[size]);
		HierOnPath[i].swap(path);
		HierOpened[i].swap(opened);
		HierCosts[i].swap(costs);
		Capacity[i] = size;
	}
	Advance();
	ClearBans();
}

void AStarClass::Hierarchy::Advance()
{
	Queue.Clear();
	if (UniqueID == INT_MAX) {
		// Clear the retained tail too. A smaller map may grow again.
		for (int i = 0; i < SUBZONE_COUNT; ++i) {
			std::fill_n(HierOnPath[i].get(), Capacity[i], 0);
			std::fill_n(HierOpened[i].get(), Capacity[i], 0);
		}
		UniqueID = 0;
	}
	++UniqueID;
	for (auto& count : HierSubzonePathCount) count = 0;
	HierNodeIndex = 0;
	HierLastNodeCell = Cell(0, 0);
}

void AStarClass::Hierarchy::ClearBans()
{
	IsHSEnabled = true;
	for (auto& edges : HierBannedEdges) edges.Reset_Active();
}

void AStarClass::Reset()
{
	// No regular frontier may retain live entries into the previous grid.
	RegularNodes->ActiveCount = 0;
	RegularOpenNodes->ActiveCount = 0;
	RegularQueue->Clear();
	Route.Reset();
	Walk.Reset();
}

namespace {
struct ActiveSearch {
	bool& flag;
	explicit ActiveSearch(bool& active) : flag(active) { flag = true; }
	~ActiveSearch() { flag = false; }
};
}
#else
void AStarClass::Reset(void)
{
	int j;

	for (int i = 0; i < ARRAY_SIZE(HierOnPath); i++) {
		if (HierOnPath[i] != NULL) {
			delete[] HierOnPath[i];
		}
		int * final_ids = new int[Map.SubzoneTrackingEntryCount[i]];
		HierOnPath[i] = final_ids;
		for (j = Map.SubzoneTrackingEntryCount[i] - 1; j >= 0; j--) {
			final_ids[j] = 0;
		}

		if (HierOpened[i] != NULL) {
			delete[] HierOpened[i];
		}
		int * working_ids = new int[Map.SubzoneTrackingEntryCount[i]];
		HierOpened[i] = working_ids;
		for (j = Map.SubzoneTrackingEntryCount[i] - 1; j >= 0; j--) {
			working_ids[j] = 0;
		}

		if (HierCosts[i] != NULL) {
			delete[] HierCosts[i];
		}
		float * costs = new float[Map.SubzoneTrackingEntryCount[i]];
		HierCosts[i] = costs;
		for (j = Map.SubzoneTrackingEntryCount[i] - 1; j >= 0; j--) {
			costs[j] = 0;
		}
	}
}
#endif

#endif // !YR_CPU15_GRAPH

#if defined(YR_CPU15_GRAPH)
template<class Graph>
bool AStarClass::Hierarchy::Search_Subzones(CellSubzoneStruct const& start_cell_subzones,
	CellSubzoneStruct const& end_cell_subzones, int const* pass_table, Graph& graph)
{
	auto *HierQueue = &Queue;
#else
// FUNCTION: GAMEMD 0x0042C290
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool AStarClass::Hierarchy::Find_Path_Hierarchical(Cell const & from, Cell const & to, MZoneType mzone, FootClass const * foot)
#else
bool AStarClass::Find_Path_Hierarchical(Cell const & from, Cell const & to, MZoneType mzone, FootClass const * foot)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto *HierQueue = &Queue;
#endif
	int *pass_table = (int *)MZonePassability[mzone];

	double threat_avoidance = foot != NULL ? foot->Threat_Avoidance_Value() : 0.0;

	HouseClass * house = foot != NULL ? foot->House : NULL;

	// The endpoint cells stay fixed throughout all three levels of this query.
	const CellSubzoneStruct & start_cell_subzones = Map.CellSubzones[Map.Get_Cell_Zone_Index(from)];
	const CellSubzoneStruct & end_cell_subzones = Map.CellSubzones[Map.Get_Cell_Zone_Index(to)];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Only the live workspaces can share topology. Never reuse a route that
	// depends on house threat, retry bans or another graph (e.g. CPU15).
	static_assert(SUBZONE_COUNT==YR::Navigation::Routes::Levels);
	auto& cache = YR::Navigation::routes;
	const bool reusable = (this==&Search.Route || this==&Search.Walk) && threat_avoidance==0.0 &&
		start_cell_subzones.SubzoneID[0]!=end_cell_subzones.SubzoneID[0] &&
		!HierBannedEdges[0].Count() && !HierBannedEdges[1].Count() && !HierBannedEdges[2].Count()
#ifdef YR_PATH_BENCHMARK
		&& !YR::Navigation::bypassRoutes
#endif
		;
	YR::Navigation::Routes::Key key;
	if (reusable) {
		key=cache.MakeKey(mzone,start_cell_subzones.SubzoneID,end_cell_subzones.SubzoneID);
#ifdef YR_PATH_BENCHMARK
		++YR::Navigation::routeCalls;
#endif
		if (cache.Read(key,*this)) {
#ifdef YR_PATH_BENCHMARK
			++YR::Navigation::routeHits;
			if (YR::Navigation::verifyHits) {
				// A private hierarchy never reads or writes the live cache.
				static Hierarchy shadow;
				shadow.Reset();
				bool same=shadow.Find_Path_Hierarchical(from,to,mzone,foot);
				for (int l=0;l<SUBZONE_COUNT && same;++l) {
					const int count=HierSubzonePathCount[l];
					same=count==shadow.HierSubzonePathCount[l] &&
						std::equal(HierSubzonePath[l],HierSubzonePath[l]+count,shadow.HierSubzonePath[l]);
				}
				++YR::Navigation::checkedHits;
				if (!same) ++YR::Navigation::routeErrors;
			}
#endif
			return true;
		}
	}
#endif
#endif

	for (int subzone_level = SUBZONE_COARSE; subzone_level >= SUBZONE_FINE; subzone_level--) {
		HierQueue->Clear();

		// Region_Threat always returns zero for the fine level.
#if !defined(YR_CPU15_GRAPH)
		const bool avoid_threats = subzone_level != SUBZONE_FINE && threat_avoidance > 0.00001;
#endif
		int start_subzone = start_cell_subzones.SubzoneID[subzone_level];
		int end_subzone = end_cell_subzones.SubzoneID[subzone_level];

		bool is_coarse = subzone_level == SUBZONE_COARSE;
		int * coarser_final_ids;
		if (!is_coarse) {
			coarser_final_ids = &HierOnPath[subzone_level + 1][0];
		} else {
			coarser_final_ids = NULL;
		}

		int * final_ids = &HierOnPath[subzone_level][0];
		int * working_ids = &HierOpened[subzone_level][0];
		float * costs = &HierCosts[subzone_level][0];
		final_ids[start_subzone] = UniqueID;
		final_ids[end_subzone] = UniqueID;

		if (start_subzone == end_subzone) {
			if (subzone_level == SUBZONE_FINE) {
				AStarHierarchicalNode * node = &HierNodePool[0];
				node->Depth = 0;
				node->SubzoneID = start_subzone;
			}
			HierSubzonePath[subzone_level][0] = start_subzone;
			HierSubzonePathCount[subzone_level] = 1;
		} else {
			int node_count = 0;
			AStarHierarchicalNode * start_node = &HierNodePool[0];
			start_node->ParentIndex = -1;
			start_node->SubzoneID = start_subzone;
			start_node->Score = 0.0;
			start_node->Depth = 0;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            if (!HierQueue->Insert(*start_node)) return false;
#else
            HierQueue->Insert(*start_node);
#endif
			node_count++;
			working_ids[start_subzone] = UniqueID;
			costs[start_subzone] = 0.0;

			AStarHierarchicalNode * best_node = HierQueue->Extract_Min();
			bool no_banned_edges = HierBannedEdges[subzone_level].Count() == 0;

			while (best_node != NULL) {
				int from_subzone = best_node->SubzoneID;
				if (from_subzone == end_subzone) {
					break;
				}
#if defined(YR_CPU15_GRAPH)
				auto const& connection = graph.Expand(subzone_level, from_subzone);
				const int conn_count = connection.Count();
				// An incomplete snapshot cannot establish unreachability.
				if (conn_count < 0) return false;
#else
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				FrameCost::Add(FrameCost::HierNodes);
#endif

				auto & connection = Map.SubzoneTracking[subzone_level][from_subzone].Connections;
				const int conn_count = connection.Count();
#endif
				for (int conn_idx = 0; conn_idx < conn_count; conn_idx++) {
					int threat = 0;
					int to_subzone = connection[conn_idx].SubzoneID;
					bool is_cross_block = connection[conn_idx].IsCrossBlock;
#if defined(YR_CPU15_GRAPH)
					auto const& target = graph.Target(subzone_level, connection[conn_idx]);
					PassabilityType passability = target.Passability;
					int to_coarser_subzone = target.ParentSubzoneID;
#else
					PassabilityType passability = Map.SubzoneTracking[subzone_level][to_subzone].Passability;
					int to_coarser_subzone = Map.SubzoneTracking[subzone_level][to_subzone].ParentSubzoneID;
#endif

					// Reject unusable edges before looking up regional threat. Keep the
					// crush exception and original insertion order for equal scores.
					if (pass_table[passability] != TRAVERSAL_PASSABLE ||
						(!is_coarse && passability != PASSABLE_CRUSH && coarser_final_ids[to_coarser_subzone] != UniqueID)) {
						continue;
					}

#if !defined(YR_CPU15_GRAPH)
					if (avoid_threats) {
						threat = Map.Region_Threat(house, subzone_level, from_subzone, to_subzone) * threat_avoidance;
					}
#endif

					double extra_score = is_cross_block ? 0.001 : 0.0;

					static const float _passability_scores[PASSABLE_COUNT] = {1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 1.0, 1.0};
					float score = _passability_scores[passability] + best_node->Score + (double)threat + extra_score;

					if (working_ids[to_subzone] != UniqueID || costs[to_subzone] > score) {
						if (no_banned_edges || !Subzone_Edge_Banned(from_subzone, to_subzone, subzone_level)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                            if (node_count >= HierCapacity) return false;
#endif
                            AStarHierarchicalNode * new_node = &HierNodePool[node_count];
							new_node->ParentIndex = best_node - &HierNodePool[0];
							new_node->SubzoneID = to_subzone;
							new_node->Score = score;
							new_node->Depth = best_node->Depth + 1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                            if (!HierQueue->Insert(*new_node)) return false;
#else
                            HierQueue->Insert(*new_node);
#endif
							working_ids[to_subzone] = UniqueID;
							costs[to_subzone] = score;
							node_count++;
						}
					}
				}
				best_node = HierQueue->Extract_Min();
			}

			if (best_node == NULL) {
				return(false);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            // Reject an unrepresentable path before publishing any final IDs or indexing it.
            if (best_node->Depth < 0 || best_node->Depth >= HierPathCapacity) return false;
#endif
            AStarHierarchicalNode * tail_node = best_node;
			// The start was already marked. Publish each remaining ID while
			// writing the path, without following the same parent chain twice.
			int path_count = tail_node->Depth + 1;
			HierSubzonePathCount[subzone_level] = path_count;
			path_count--;
			while (path_count > 0) {
				final_ids[tail_node->SubzoneID] = UniqueID;
				HierSubzonePath[subzone_level][path_count] = tail_node->SubzoneID;
				tail_node = &HierNodePool[tail_node->ParentIndex];
				path_count--;
			}

			HierSubzonePath[subzone_level][0] = tail_node->SubzoneID;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && !defined(YR_CPU15_GRAPH)
	if (reusable) cache.Save(key,*this);
#endif
	return(true);
}

#if !defined(YR_CPU15_GRAPH)
// FUNCTION: GAMEMD 0x0042C900
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
PathStruct * AStarClass::Find_Path(Cell const & from, Cell const & to, FootClass * foot, AStarPathResult & result, int max_loops, MZoneType mzone, ObstacleAvoidanceType avoidance)
#else
PathStruct * AStarClass::Find_Path(Cell const & from, Cell const & to, FootClass * foot, FacingType * moves, int max_loops, MZoneType mzone, ObstacleAvoidanceType avoidance)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A reentrant movement request needs its own regular pools as well.
	// The returned commands and PathStruct already belong to the caller.
	if (Route.Active) {
		auto nested = std::make_unique<AStarClass>();
		nested->SizeRegularGrid(Stride);
		nested->Route.Reset();
		return nested->Find_Path(from, to, foot, result, max_loops, mzone, avoidance);
	}
	ActiveSearch scope(Route.Active);
	FrameCost::SearchTimer search_cost(FrameCost::PathSearch);
#ifdef YR_ECS_PATH_TRACE
	YR::ECS::PathProbe::trace.Begin(foot->Fetch_ID(), from, to, max_loops, mzone, avoidance);
#endif
	Clear();
	Route.ClearBans();
#else
	IsHSEnabled = true;
	Clear();
	for (int i = 0; i < ARRAY_SIZE(HierBannedEdges); i++) {
		HierBannedEdges[i].Clear();
	}
#endif

	Avoidance = avoidance;

	CellClass * from_ptr = &Map[from];
	CellClass * to_ptr = &Map[to];

	int from_zone = Map.Get_Cell_Zone(&from, mzone != MZONE_NONE ? mzone : foot->TClass->MZone, foot->IsOnBridge);
	int to_zone = Map.Get_Cell_Zone(&to,  mzone != MZONE_NONE ? mzone : foot->TClass->MZone, Map[to].IsUnderBridge);

	Cell hs_from = Map.Get_Bridge_Zone_Connection_Cell(from_ptr, foot->IsOnBridge);
	Cell hs_to = Map.Get_Bridge_Zone_Connection_Cell(to_ptr, to_ptr->IsUnderBridge);

	MZoneType move_zone = mzone != MZONE_NONE ? mzone : foot->TClass->MZone;

	if (foot->RTTI == RTTI_INFANTRY) {
		if (((InfantryClass *)foot)->Class->JumpJet) {
			move_zone = MZONE_INFANTRY;
			CLSID clsid;
			IPersistPtr persist(foot->Locomotion);
			persist->GetClassID(&clsid);
		}
	}

	bool with_hs;
	if (foot->TClass->IsTrain) {
		with_hs = false;
	} else if (!foot->IsInPlayfield || foot->Is_Allowed_To_Leave_Map()) {
		with_hs = false;
	} else if (!Map.In_Local_Radar(hs_from) || !Map.In_Local_Radar(hs_to)) {
		with_hs = false;
	} else {
		with_hs = true;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The surface hierarchy cannot represent an underwater deck. Keep
	// the normal A* cell checks, including reservations and dive depth.
	if (with_hs && GameExtensions::Environment::PlatformRoute(*foot,from,to,move_zone)) with_hs=false;
#endif
	if (from_zone != to_zone) {
		if (with_hs) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			FrameCost::Add(FrameCost::PathFailures);
#ifdef YR_ECS_PATH_TRACE
			YR::ECS::PathProbe::trace.Finish(nullptr);
#endif
#endif
			return(NULL);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A coarse region may connect around a river and hide a shorter crossing.
	if (with_hs && max_loops==-1 && avoidance==AVOIDANCE_NONE && mzone==MZONE_NONE &&
		foot->RTTI==RTTI_UNIT && (move_zone==MZONE_AMPHIBIOUS || move_zone==MZONE_AMPHIBIOUS_CRUSHER ||
		move_zone==MZONE_AMPHIBIOUS_DESTROYER)
#ifdef YR_PATH_BENCHMARK
		&& !PathBench::unrestricted && !PathBench::baseline
#endif
		&& YR::BankPath::Crossing(*foot,from,to,UseLocomotorEnterCheck,result)) {
#ifdef YR_PATH_BENCHMARK
		PathBench::Route("bank",foot->Fetch_ID(),from,to,&result.Path);
#endif
#ifdef YR_ECS_PATH_TRACE
		YR::ECS::PathProbe::trace.Finish(&result.Path);
#endif
		return &result.Path;
	}
	auto find_hierarchy = [&] { return Route.Find_Path_Hierarchical(hs_from, hs_to, move_zone, foot); };
#else
	auto find_hierarchy = [&] { return Find_Path_Hierarchical(hs_from, hs_to, move_zone, foot); };
#endif
	if (with_hs) {
		if (!find_hierarchy()) {
			DebugString("Hierarchical findpath failure: (%d,%d) to (%d, %d)\n", hs_from.X, hs_from.Y, hs_to.X, hs_to.Y);
			with_hs = false;
		}
	}

	PathStruct * path = NULL;

	int i = 0;
#ifdef YR_PATH_BENCHMARK
	if (PathBench::output) {
		std::fprintf(PathBench::output,"request,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", Frame,
			foot->Fetch_ID(),from.X,from.Y,to.X,to.Y,with_hs,
			with_hs ? Route.HierSubzonePathCount[SUBZONE_COARSE] : 0,
			with_hs ? Route.HierSubzonePathCount[SUBZONE_FINE] : 0,int(move_zone));
		if (PathBench::unrestricted) with_hs = false;
	}
#endif
	int tries = (max_loops == -1) ? 5 : 1;

	while (true) {

		if (!with_hs && hs_from != hs_to) {
			DebugString("Warning.  A* without HS: (%d,%d) to (%d, %d)\n", hs_from.X, hs_from.Y, hs_to.X, hs_to.Y);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (i) FrameCost::Add(FrameCost::PathRetries);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		path = Find_Path_Regular(from, to, foot, result, max_loops, with_hs);
#else
		path = Find_Path_Regular(from, to, foot, moves, max_loops, with_hs);
#endif
		if (path != NULL) {
			break;
		}

		if (!with_hs) {
			break;
		}

		int dy = abs(from.Y - to.Y);
		int dx = abs(from.X - to.X);
		if (dx <= dy) {
			dx = dy;
		}

		if (dx > 1) {
			DebugString("Regular findpath failure: (%d,%d) to (%d, %d)\n", hs_from.X, hs_from.Y, hs_to.X, hs_to.Y);
		}

		i++;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Route.Ban_Blocked_Subzone_Edges(foot);
		Clear(); // Retain this movement request's bans across retries.
		with_hs = Route.IsHSEnabled;
#else
		Ban_Blocked_Subzone_Edges(foot);
		Clear();

		with_hs = IsHSEnabled ? true : false;
#endif

		if (i >= tries) {
			break;
		}

		if (with_hs) {
			if (!find_hierarchy()) {
				break;
			}
		}

	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!path) FrameCost::Add(FrameCost::PathFailures);
#ifdef YR_ECS_PATH_TRACE
	YR::ECS::PathProbe::trace.Finish(path);
#endif
#endif
	return(path);
}

// FUNCTION: GAMEMD 0x0042CCD0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void AStarClass::Hierarchy::Ban_Blocked_Subzone_Edges(FootClass const * foot)
#else
void AStarClass::Ban_Blocked_Subzone_Edges(FootClass const * foot)
#endif
{
	CellSubzoneStruct & subzone = Map.CellSubzones[Map.Get_Cell_Zone_Index(HierLastNodeCell)];

	for (int subzone_level = 0; subzone_level < SUBZONE_COUNT; subzone_level++) {
		SubzoneIndex from_subzone = subzone.SubzoneID[subzone_level];
		DynamicVectorClass<SubzoneIndex> to_subzones;
		to_subzones.Clear();

		if (Map.Build_Reachable_Subzones(&Map[HierLastNodeCell], subzone_level, to_subzones, foot)) {
			CellSubzoneStruct & last_subzone = Map.CellSubzones[Map.Get_Cell_Zone_Index(HierLastNodeCell)];
			unsigned int subzone_id = (SubzoneIndex)last_subzone.SubzoneID[subzone_level];
			Ban_Neighborhood_Subzone_Edges(subzone_id, subzone_level);
			continue;
		}

		for (int j = to_subzones.Count() - 1; j >= 0; j--) {
			Ban_Subzone_Edge(from_subzone, to_subzones[j], subzone_level);
		}
	}
}

// FUNCTION: GAMEMD 0x0042CEB0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool AStarClass::Hierarchy::Subzone_Edge_Banned(unsigned int subzone1, unsigned int subzone2, int subzone_level)
#else
bool AStarClass::Subzone_Edge_Banned(unsigned short subzone1, unsigned short subzone2, int subzone_level)
#endif
{
	if (subzone2 < subzone1) {
		swap(subzone1, subzone2);
	}
	SubzonePair edge = Pack_Subzones(subzone1, subzone2);

	DynamicVectorClass<SubzonePair> & edges = HierBannedEdges[subzone_level];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return PathEdges::Contains(edges, edge);
#else
	for (int i = edges.Count() - 1; i >= 0; i--) {
		if (edges[i] == edge) {
			return(true);
		}
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x0042CF10
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void AStarClass::Hierarchy::Ban_Subzone_Edge(unsigned int subzone1, unsigned int subzone2, int subzone_level)
#else
void AStarClass::Ban_Subzone_Edge(unsigned int subzone1, unsigned int subzone2, int subzone_level)
#endif
{
	if (subzone1 != subzone2) {
		if (subzone2 < subzone1) {
			swap(subzone2, subzone1);
		}
		SubzonePair edge = Pack_Subzones(subzone1, subzone2);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		PathEdges::Ban(HierBannedEdges[subzone_level], edge);
#else
		HierBannedEdges[subzone_level].Add(edge);
#endif
	}
}

// FUNCTION: GAMEMD 0x0042CF80
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void AStarClass::Hierarchy::Ban_Neighborhood_Subzone_Edges(unsigned int subzone, int subzone_level)
#else
void AStarClass::Ban_Neighborhood_Subzone_Edges(unsigned int subzone, int subzone_level)
#endif
{
	int i;
	int j;

	int path_count = HierSubzonePathCount[subzone_level];
	if (path_count <= 1) {
		IsHSEnabled = false;
		return;
	}

	int path_index = -1;
	for (i = 0; i < path_count; i++) {
		if (HierSubzonePath[subzone_level][i] == subzone) {
			path_index = i;
			break;
		}
	}

	if (path_index == -1) {
		IsHSEnabled = false;
	} else {
		SubzoneIndex path_node;
		SubzoneIndex path_neighbor;
		if (path_index == path_count - 1) {
			path_node = HierSubzonePath[subzone_level][path_index];
			path_neighbor = HierSubzonePath[subzone_level][path_index - 1];
		} else {
			path_node = HierSubzonePath[subzone_level][path_index + 1];
			path_neighbor = HierSubzonePath[subzone_level][path_index];
		}

		Ban_Subzone_Edge(path_node, path_neighbor, subzone_level);

		DynamicVectorClass<SubzoneConnectionStruct> & node_conn = Map.SubzoneTracking[subzone_level][path_node].Connections;
		DynamicVectorClass<SubzoneConnectionStruct> & neighbor_conn = Map.SubzoneTracking[subzone_level][path_neighbor].Connections;

		for (j = node_conn.Count() - 1; j >= 0; j--) {
			SubzoneIndex common_subzone = node_conn[j].SubzoneID;
			if (common_subzone != path_neighbor) {
				for (i = neighbor_conn.Count() - 1; i >= 0; i--) {
					if (neighbor_conn[i].SubzoneID == common_subzone) {
						Ban_Subzone_Edge(path_neighbor, common_subzone, subzone_level);
					}
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0042D170
int AStarClass::Test_Cell_Walk(Cell const & from, Cell const & to, FootClass const * foot, bool from_bridge, bool to_bridge, MZoneType mzone)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Test_Cell_Walk(from, to, foot, from_bridge, to_bridge, mzone, nullptr);
}

int AStarClass::Test_Cell_Walk(Cell const & from, Cell const & to, FootClass const * foot, bool from_bridge, bool to_bridge, MZoneType mzone,
	ApproachWalk::Request const * request)
{
	FrameCost::SearchTimer walk_cost(FrameCost::CellWalk);
	std::unique_ptr<Hierarchy> nested;
	if (Walk.Active) {
		nested = std::make_unique<Hierarchy>();
		nested->Reset();
	} else {
		Walk.Advance();
		Walk.ClearBans();
	}
	auto& workspace = nested ? *nested : Walk;
	ActiveSearch scope(workspace.Active);
#else
	IsHSEnabled = true;
	Clear();
	for (int i = 0; i < ARRAY_SIZE(HierBannedEdges); i++) {
		HierBannedEdges[i].Clear();
	}
#endif

	CellClass * from_ptr = &Map[from];
	CellClass * to_ptr = &Map[to];

	Cell hs_from = Map.Get_Bridge_Zone_Connection_Cell(from_ptr, from_bridge);
	Cell hs_to = Map.Get_Bridge_Zone_Connection_Cell(to_ptr, to_bridge);

	if (mzone == MZONE_NONE) {
		if (foot) {
			mzone = foot->TClass->MZone;
		} else {
			mzone = MZONE_NORMAL;
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (foot && GameExtensions::Environment::PlatformRoute(*foot,from,to,mzone))
		return MAX(abs(from.X-to.X),abs(from.Y-to.Y));
	// Always advance the search ID, clear queues and bans, and resolve the
	// bridge endpoints above. Only the distance escapes this query. A later
	// regular path may consume subzone scratch only after its own successful HS.
	const auto search = [&] {
		return workspace.Walk_Distance(from, to, foot, from_bridge, to_bridge, mzone, hs_from, hs_to);
	};
	int distance;
	if (request && foot) {
		const ApproachWalk::Query query{from.X, from.Y, to.X, to.Y, hs_from.X, hs_from.Y, hs_to.X, hs_to.Y,
			mzone, from_bridge, to_bridge, request->leg};
		distance = request->cache.Distance(query, foot->House, foot->Threat_Avoidance_Value(), search);
	} else {
		distance = search();
	}
	if (distance == INT_MAX) FrameCost::Add(FrameCost::WalkFailures);
	return distance;
}

int AStarClass::Hierarchy::Walk_Distance(Cell const & from, Cell const & to, FootClass const * foot, bool from_bridge, bool to_bridge,
	MZoneType mzone, Cell const & hs_from, Cell const & hs_to)
{
#endif
	if (Find_Path_Hierarchical(hs_from, hs_to, mzone, foot)) {
		int radius = MAX(abs(from.X - to.X), abs(from.Y - to.Y));
		int node_count = HierSubzonePathCount[SUBZONE_FINE];
		int distance = 2 * node_count - 2;

		bool add_bridge_dist = true;
		if (to_bridge && from_bridge) {
			int to_conn = Map.Zone_Connection_Index(to, 3, 0);
			int from_conn = Map.Zone_Connection_Index(from, 3, 0);
			if (to_conn == from_conn && to_conn != -1) {
				add_bridge_dist = false;
			}
		}

		if (add_bridge_dist) {
			if (to_bridge) {
				Cell bridge_end = CELL_NONE;
				if (node_count >= 4) {
					bridge_end = Map.Find_Bridge_End_Cell_For_Subzone(to, SUBZONE_FINE, HierSubzonePath[SUBZONE_FINE][node_count - 2]);
				}
				if (node_count < 4 || bridge_end == CELL_NONE) {
					bridge_end = Map.Find_Bridge_End_Cell_For_Subzone(to, SUBZONE_FINE, HierSubzonePath[SUBZONE_FINE][node_count - 1]);
				}
				if (bridge_end == CELL_NONE) {
					bridge_end = hs_to;
				}
				if (bridge_end != CELL_NONE) {
					distance += MAX(abs(to.X - bridge_end.X), abs(to.Y - bridge_end.Y));
				}
			}

			if (from_bridge) {
				Cell bridge_end = CELL_NONE;
				if (node_count >= 4) {
					bridge_end = Map.Find_Bridge_End_Cell_For_Subzone(from, 0, HierSubzonePath[SUBZONE_FINE][1]);
				}
				if (node_count < 4 || bridge_end == CELL_NONE) {
					bridge_end = Map.Find_Bridge_End_Cell_For_Subzone(from, 0, HierSubzonePath[SUBZONE_FINE][0]);
				}
				if (bridge_end == CELL_NONE) {
					bridge_end = hs_from;
				}
				if (bridge_end != CELL_NONE) {
					distance += MAX(abs(from.X - bridge_end.X), abs(from.Y - bridge_end.Y));
				}
			}

			if (distance > radius) {
				return(distance);
			}
		}

		return(radius);
	}
	return(INT_MAX);
}

// FUNCTION: GAMEMD 0x0042D470
// ??0Cell@@QAE@HH@Z

// FUNCTION: GAMEMD 0x0042D490
// ?Next_Cell@@YI?AVCell@@ABV1@W4FacingType@@@Z

// FUNCTION: GAMEMD 0x0042D510
// ??H?$TPoint2D@F@@QBE?BV0@ABV0@@Z

// FUNCTION: GAMEMD 0x0042D540
// ?Clear@?$DynamicVectorClass@I@@UAEXXZ

// FUNCTION: GAMEMD 0x0042D570
// ?ID@?$DynamicVectorClass@I@@UAEHPBI@Z

// FUNCTION: GAMEMD 0x0042D590
// ?GetItem@?$VectorClass@I@@UBEIH@Z

// FUNCTION: GAMEMD 0x0042D5A0
// ?Clear@?$DynamicVectorClass@G@@UAEXXZ

// FUNCTION: GAMEMD 0x0042D5D0
// ?ID@?$DynamicVectorClass@G@@UAEHPBG@Z

// FUNCTION: GAMEMD 0x0042D5F0
// ?GetItem@?$VectorClass@G@@UBEGH@Z

// FUNCTION: GAMEMD 0x0042D600
// ??8?$VectorClass@I@@UBE_NABV0@@Z

// FUNCTION: GAMEMD 0x0042D640
// ?Resize@?$VectorClass@I@@UAE_NHPBI@Z

// FUNCTION: GAMEMD 0x0042D6F0
// ?Clear@?$VectorClass@I@@UAEXXZ

// FUNCTION: GAMEMD 0x0042D720
// ?ID@?$VectorClass@I@@UAEHABI@Z

// FUNCTION: GAMEMD 0x0042D760
// ?ID@?$VectorClass@I@@UAEHPBI@Z

// FUNCTION: GAMEMD 0x0042D780
// ?Resize@?$DynamicVectorClass@I@@UAE_NHPBI@Z

// FUNCTION: GAMEMD 0x0042D830
// ?Add@?$DynamicVectorClass@I@@QAE_NABI@Z

// FUNCTION: GAMEMD 0x0042D880
// ?ID@?$DynamicVectorClass@I@@UAEHABI@Z

// FUNCTION: GAMEMD 0x0042D8B0
// ??8?$VectorClass@G@@UBE_NABV0@@Z

// FUNCTION: GAMEMD 0x0042D8F0
// ?Resize@?$VectorClass@G@@UAE_NHPBG@Z

// FUNCTION: GAMEMD 0x0042D9A0
// ?Clear@?$VectorClass@G@@UAEXXZ

// FUNCTION: GAMEMD 0x0042D9D0
// ?ID@?$VectorClass@G@@UAEHABG@Z

// FUNCTION: GAMEMD 0x0042DA10
// ?ID@?$VectorClass@G@@UAEHPBG@Z

// FUNCTION: GAMEMD 0x0042DA30
// ?Resize@?$DynamicVectorClass@G@@UAE_NHPBG@Z

// FUNCTION: GAMEMD 0x0042DAE0
// ?ID@?$DynamicVectorClass@G@@UAEHABG@Z

// SYNTHETIC: GAMEMD 0x0042DB10
// ??_G?$VectorClass@I@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x0042DB60
// ??_G?$DynamicVectorClass@I@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x0042DBB0
// ??_G?$VectorClass@G@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x0042DC00
// ??_G?$DynamicVectorClass@G@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0042DC50
// ??0?$VectorClass@I@@QAE@HPBI@Z

// TEMPLATE: GAMEMD 0x0042DCA0
// ?Heapify@?$PriorityQueueClass@UAStarHierarchicalNode@@@@QAEXH@Z

// TEMPLATE: GAMEMD 0x0042DD60
// ??0?$VectorClass@G@@QAE@HPBG@Z

int AStarFacingToOffset[FACING_COUNT];
#endif // !YR_CPU15_GRAPH
