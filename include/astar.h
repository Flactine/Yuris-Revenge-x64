// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "_astar.h"
#include "coord.h"
#include "nodes.h"
#include "priority.h"
#include "vector.h"

#include "facing.hh"
#include "move.hh"
#include "mzone.hh"
#include "zone.hh"

class CellClass;
class FootClass;
class TechnoClass;
template<class T> class DynamicVectorClass;
template<class T> class TRect;
typedef TRect<int> Rect;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include <memory>
namespace YR::Tests { struct AStarCapacity; }
namespace ApproachWalk { struct Request; }

// The two callers own the returned commands, including the extra END written by
// Optimize_Moves. The search limit stays at 2000 even with the larger backing array.
struct AStarPathResult {
    static constexpr int MaxLength = 2000;
    PathStruct Path{};
    FacingType Moves[2048];
    static_assert(sizeof(Moves) / sizeof(FacingType) > MaxLength);
};
#endif

class AStarClass
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        friend struct YR::Tests::AStarCapacity;
        // The queue reserves slot zero. Pools hold stable node addresses for a search.
        static constexpr int RegularCapacity = 131072;
        // Each active query owns its heap, marks, costs, route and retry bans.
        // No pointer to a cell, house or unit is retained in a hierarchy.
        struct Hierarchy {
            static constexpr int HierCapacity = 10000;
            static constexpr int HierPathCapacity = MapLimits::Pitch;

            std::unique_ptr<AStarHierarchicalNode[]> HierNodePool{new AStarHierarchicalNode[HierCapacity]};
            PriorityQueueClass<AStarHierarchicalNode> Queue{HierCapacity + 1};
            int UniqueID = 0;
            int Capacity[SUBZONE_COUNT]{};
            std::unique_ptr<int[]> HierOnPath[SUBZONE_COUNT];
            std::unique_ptr<int[]> HierOpened[SUBZONE_COUNT];
            std::unique_ptr<float[]> HierCosts[SUBZONE_COUNT];
            DynamicVectorClass<SubzonePair> HierBannedEdges[SUBZONE_COUNT];
            SubzoneIndex HierSubzonePath[SUBZONE_COUNT][HierPathCapacity];
            int HierSubzonePathCount[SUBZONE_COUNT]{};
            int HierNodeIndex = 0;
            Cell HierLastNodeCell{0, 0};
            bool IsHSEnabled = true;
            bool Active = false;

            Hierarchy() = default;
            Hierarchy(const Hierarchy&) = delete;
            Hierarchy& operator=(const Hierarchy&) = delete;
            void Reset();
            void Advance();
            void ClearBans();
            int Walk_Distance(Cell const & from, Cell const & to, FootClass const * foot, bool from_bridge, bool to_bridge,
                MZoneType mzone, Cell const & hs_from, Cell const & hs_to);
            bool Find_Path_Hierarchical(Cell const & from, Cell const & to, MZoneType mzone, FootClass const * foot);
            template<class Graph>
            bool Search_Subzones(CellSubzoneStruct const& start, CellSubzoneStruct const& end,
                int const* pass_table, Graph& graph);
            void Ban_Blocked_Subzone_Edges(FootClass const * foot);
            bool Subzone_Edge_Banned(unsigned int subzone1, unsigned int subzone2, int subzone_level);
            void Ban_Subzone_Edge(unsigned int subzone1, unsigned int subzone2, int subzone_level);
            void Ban_Neighborhood_Subzone_Edges(unsigned int subzone, int subzone_level);
        };
        Hierarchy Route;
        Hierarchy Walk;
        int Stride = 0;
        int FacingOffsets[FACING_COUNT]{};
        void SizeRegularGrid(int stride);
#endif
	public:
		enum ObstacleAvoidanceType {
			AVOIDANCE_NONE,
			AVOIDANCE_SOFT,
			AVOIDANCE_HARD,
		};

		AStarClass(void);
		~AStarClass(void);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		PathStruct * Find_Path(Cell const & from, Cell const & to, FootClass * foot, AStarPathResult & result, int max_loops, MZoneType mzone, ObstacleAvoidanceType avoidance);
#else
		PathStruct * Find_Path(Cell const & from, Cell const & to, FootClass * foot, FacingType * moves, int max_loops, MZoneType mzone, ObstacleAvoidanceType avoidance);
#endif

		void Clear(void);
		void Reset(void);
		void Update_Map_Dimensions(Rect const & dimensions);

		int Test_Cell_Walk(Cell const & from, Cell const & to, FootClass const * foot, bool from_bridge, bool to_bridge, MZoneType mzone);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int Test_Cell_Walk(Cell const & from, Cell const & to, FootClass const * foot, bool from_bridge, bool to_bridge, MZoneType mzone,
			ApproachWalk::Request const * request);
#endif

	private:
		struct RegularNode {
			CellClass ** CellSlot;

			int CellHeight;

			RegularNode * Parent;
		};

		struct RegularOpenNode {

			RegularNode * Node;

			float MovementCost;

			float Score;

			int PathLength;

// Native Create_Node initializes every field before queue insertion.
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			RegularOpenNode(void)
			{
				PathLength = 0;
				Score = 0;
				MovementCost = 0;
			}
#endif

			bool operator==(const RegularOpenNode & other) const { double score = Score; return(score == (double)other.Score); }
			bool operator!=(const RegularOpenNode & other) const { double score = Score; return(score != (double)other.Score); }
			bool operator<(const RegularOpenNode & other) const { double score = Score; return(score < (double)other.Score); }
			bool operator>(const RegularOpenNode & other) const { double score = Score; return(score > (double)other.Score); }
			bool operator<=(const RegularOpenNode & other) const { double score = Score; return(score <= (double)other.Score); }
			bool operator>=(const RegularOpenNode & other) const { double score = Score; return(score >= (double)other.Score); }
		};

		struct RegularNodePool {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            RegularNode Nodes[RegularCapacity];
#else
            RegularNode Nodes[131072];
#endif

			int ActiveCount;
			RegularNodePool(void) : ActiveCount(0) {}
		};

		struct RegularOpenNodePool {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            RegularOpenNode Nodes[RegularCapacity];
#else
            RegularOpenNode Nodes[65536];
#endif

			int ActiveCount;
			RegularOpenNodePool(void) : ActiveCount(0) {}
		};

	private:

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		PathStruct * Find_Path_Regular(Cell const & from, Cell const & to, FootClass * foot, AStarPathResult & result, int max_loops, bool with_hs);
#else
		PathStruct * Find_Path_Regular(Cell const & from, Cell const & to, FootClass * foot, FacingType * moves, int max_loops, bool with_hs);
#endif
		RegularOpenNode * Create_Node(RegularOpenNode * parent, CellClass ** cell, Cell const & to, float movement_cost);
		bool Is_Visited(int, bool base_level, int index);
		double Get_Movement_Cost(CellClass ** from, CellClass ** to, bool bridge, MoveType move, FootClass * foot);
		void Apply_Path_Collision_Avoidance(FootClass * foot);
		FootClass * Find_Moving_Blocker(Cell const & cell, int cell_height);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		PathStruct * Build_Final_Path(RegularOpenNode * nodes, AStarPathResult & result, unsigned int (&heights)[AStarPathResult::MaxLength]);
#else
		PathStruct * Build_Final_Path(RegularOpenNode * nodes, FacingType * moves);
#endif
		void Cut_Corners(PathStruct * path, FootClass * foot);
		int Try_Diagonal_Shortcut(FootClass * foot, FacingType * moves, unsigned int * heights, int initial_first_leg_length, int initial_second_leg_length, Cell & cell);
		void Optimize_Moves(PathStruct * path, FootClass * foot);
		void Splice_Path(FacingType * moves, int start_index, int end_index, int & splice_index, Cell & cell);
		bool Plot_Straight_Line(FacingType * moves, int move_count, Cell const & from, Cell const & to, FootClass * foot, int cell_height, bool fearless);

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		bool Find_Path_Hierarchical(Cell const & from, Cell const & to, MZoneType mzone, FootClass const * foot);
		void Ban_Blocked_Subzone_Edges(FootClass const * foot);
		bool Subzone_Edge_Banned(unsigned short subzone1, unsigned short subzone2, int subzone_level);
		void Ban_Subzone_Edge(unsigned int subzone1, unsigned int subzone2, int subzone_level);
		void Ban_Neighborhood_Subzone_Edges(unsigned int subzone, int subzone_level);
#endif

	private:

		bool field_0;

		bool IsAvoidBridges;

		bool field_2;

		bool IsAvoidPathCollision;

		float MovementCostMultiplier;

		bool UseLocomotorEnterCheck;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        std::unique_ptr<RegularNodePool> RegularNodes{new RegularNodePool};
        std::unique_ptr<RegularOpenNodePool> RegularOpenNodes{new RegularOpenNodePool};
        std::unique_ptr<PriorityQueueClass<RegularOpenNode>> RegularQueue{
            new PriorityQueueClass<RegularOpenNode>(RegularCapacity + 1)};
        std::unique_ptr<int[]> RegularVisited;
        std::unique_ptr<int[]> RegularBridgeVisited;
        std::unique_ptr<float[]> RegularBridgeMovementCosts;
        std::unique_ptr<float[]> RegularMovementCosts;
#else
		RegularNodePool * RegularNodes;
		RegularOpenNodePool * RegularOpenNodes;

		PriorityQueueClass<RegularOpenNode> * RegularQueue;

		int * RegularVisited;

		int * RegularBridgeVisited;

		float * RegularBridgeMovementCosts;

		float * RegularMovementCosts;
#endif

		int UniqueID;

		int ObjectSpeed;

		int CurrentCellHeight;

		int DestCellHeight;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ObstacleAvoidanceType Avoidance;
#else
		bool IsHSEnabled;

		ObstacleAvoidanceType Avoidance;

		int * HierOnPath[SUBZONE_COUNT];

		int * HierOpened[SUBZONE_COUNT];

		float * HierCosts[SUBZONE_COUNT];

		AStarHierarchicalNode * HierNodePool;

		PriorityQueueClass<AStarHierarchicalNode> * HierQueue;

		int HierNodeIndex;

		Cell HierLastNodeCell;

		DynamicVectorClass<unsigned int> HierBannedEdges[SUBZONE_COUNT];

		unsigned short HierSubzonePath[SUBZONE_COUNT][500];

		int HierSubzonePathCount[SUBZONE_COUNT];
#endif
};

Cell Follow_Path(Cell const & cell, int count, FacingType const * path);

int Map_Cell_Index(Cell const & cell);
int Map_Cell_Count(void);

extern int AStarFacingToOffset[FACING_COUNT];
