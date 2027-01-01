// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
// Included by planmgr.cpp after the original planning and input helpers.
namespace YR::Display {
namespace {
using ECS::LinkPixel;
using ECS::PlanStroke;
using ECS::PlanBox;

LinkPixel PlanPixel(const Coord& coord)
{
    const auto p = Planning_Coord_Pixel(coord);
    return {p.X, p.Y};
}

// Planning_Clip and TacticalRect need not be the same, e.g. a left sidebar.
// Neither may be resampled between the outline and fill of a captured pass.
struct PlanRaster {
    Surface& target;
    const Rect clip, tactical;
    int phase;
    const ShapeSet* shapes;
    ConvertClass* palette;

    void Mark(LinkPixel p, int size, int color, bool filled)
    {
        Rect r = Planning_Centered_Rect(Point2D(p.x, p.y), size);
        if (filled) {
            Shrink_Rect(r);
            target.Fill_Rect(clip, r, color);
        } else target.Draw_Rect(clip, r, color);
    }
    void Box(LinkPixel p, int color, bool filled) { Mark(p, 8, color, filled); }
    void Dot(LinkPixel p, int color, bool filled) { Mark(p, 6, color, filled); }

    void Line(LinkPixel source, LinkPixel dest, int spread, int color, bool dashed)
    {
        const bool horizontal = abs(dest.x - source.x) > abs(dest.y - source.y);
        const int x = horizontal ? 0 : spread, y = horizontal ? spread : 0;
        Point2D a(source.x + x, source.y + y), b(dest.x + x, dest.y + y);
        Rect bounds = tactical;
        if (!Clip_Line_To_Rect(a, b, bounds)) return;
        if (dashed) target.Draw_Dashed_Line(a, b, color, DAT_00836880, phase);
        else target.Draw_Line(a, b, color);
    }

    void Symbol(LinkPixel a, LinkPixel b, int color, int edge, int frame, bool filled)
    {
        const double dx = double(a.x) - b.x, dy = double(a.y) - b.y;
        if (dx*dx + dy*dy < 37*37) return;
        const int x = (a.x + b.x)/2, y = (a.y + b.y)/2;
        if (!filled) {
            target.Draw_Rect(clip, Rect(x-10, y-10, 21, 21), color);
            return;
        }
        target.Draw_Rect(clip, Rect(x-9, y-9, 19, 19), color);
        target.Fill_Rect(clip, Rect(x-8, y-8, 17, 17), edge);
        if (shapes && palette && unsigned(frame) < unsigned(shapes->Get_Count()))
            Draw_Shape(target, *palette, shapes, frame,
                Point2D(x - shapes->Get_Width()/2 - 1, y - shapes->Get_Height()/2), clip, ShapeFlags_Type(0x400));
    }
};

struct PlanSheet {
    // Only accepted paths and heads, in native order. Keep vector capacity
    // across camera frames. On exhaustion the native pass handles the whole
    // graph before we submit any of the partially collected commands.
    static constexpr unsigned Limit = ECS::LayerMask::Capacity;
    std::vector<PlanStroke> strokes;
    std::vector<PlanBox> boxes;
    std::unique_ptr<ECS::PlanMemberSlots> members;
    bool busy{}, full{};

    void Reset()
    {
        strokes.clear();
        boxes.clear();
        full = false;
    }
    template<class T> bool Append(std::vector<T>& rows, T row)
    {
        if (rows.size() == Limit) { full = true; return false; }
        if (rows.size() == rows.capacity()) {
            // Bound even the final geometric growth step.
            rows.reserve(rows.empty() ? 8 : (std::min)(rows.size() * 2, std::size_t(Limit)));
        }
        rows.push_back(row);
        return true;
    }
    bool Add(PlanStroke stroke) { return Append(strokes, stroke); }
    bool Head(LinkPixel at, int border, int ink)
    {
        return Append(boxes, PlanBox{at, border, ink, std::uint32_t(strokes.size())});
    }
    ECS::PlanningView View() const { return {strokes, boxes}; }
};
thread_local PlanSheet planSheet;

struct PlanSource {
    LinkQuery query;
    const unsigned revision = planViewRevision;
    const bool extra, outline, fill;
    const Rect clip;
    PlanSheet& sheet;

    // Stack-only identities for this exact source sample. The sheet keeps
    // the numeric result, never a graph identity, across the two paint calls.
    struct Head {
        PlanningNodeClass* node;
        unsigned box;
        int edge;
        bool indexed;
    };
    Head heads[64]{};
    bool opened{};
    Head& Slot(PlanningNodeClass& node) { return heads[unsigned(node.Id) % 64]; }

    PlanningMemberClass* Member(PlanningNodeClass& node, Head& head, TechnoClass& actor)
    {
        const int count = node.Get_Count();
        if (!count) return nullptr;
        auto* first = node.PlanningMembers[0];
        if (first && first->Owner == &actor) return first;
        if (head.node != &node || count < 8) return node.Get_Member(&actor);
        // A shared route with N units used to restart Find_Member N times.
        // Lazily read this group once, only when looking beyond its lead.
        if (!opened) {
            if (!sheet.members) sheet.members.reset(new (std::nothrow) ECS::PlanMemberSlots);
            if (sheet.members) sheet.members->Reset();
            opened = true;
        }
        if (!sheet.members) return node.Get_Member(&actor);
        if (!head.indexed) {
            for (int i = 1; i < count; ++i) {
                auto* m = node.PlanningMembers[i];
                if (m && m->Owner) sheet.members->Offer(head.box, m->Owner->ID, i);
            }
            head.indexed = true;
            ++planningTotals.memberBuilds;
        }
        const int i = sheet.members->Lookup(head.box, actor.ID);
        if (unsigned(i) < unsigned(count)) {
            auto* m = node.PlanningMembers[i];
            if (m && m->Owner == &actor) {
                ++planningTotals.memberHits;
                return m;
            }
        }
        return node.Get_Member(&actor);
    }

    bool Current() const
    {
        return revision == planViewRevision && query.Current();
    }
    bool Allowed(const HouseClass* house) const
    {
        return house && PlayerPtr && (extra || house->Is_Player_Control() || house->Is_Ally(PlayerPtr));
    }
    bool Node(PlanningNodeClass& node, int slot)
    {
        if (!node.Get_Count()) return true;
        auto* lead = node.PlanningMembers[0];
        if (!lead || !lead->Packet || !lead->Owner || !Allowed(lead->Owner->House)) return true;
        auto* const owner = lead->Owner;
        auto* const house = owner->House;
        if (!owner->PlanningToken) return true;
        const int frame = Get_Event_Frame(*lead->Packet);
        const auto goal = node.Lead_Coord();
        if (!Current() || owner->House != house || !owner->PlanningToken) return false;
        const auto at = PlanPixel(goal);
        const int border = node.Lead_Color();
        const int branches = node.Branch_Count();
        const int total = branches + node.Is_Loop_Alone();
        int edge = int(sheet.strokes.size());
        for (int i = 0; i != total; ++i) {
            const bool loop = i == branches;
            auto* branch = loop ? &node.LoopBranch : node.Get_Branch(i);
            if (!branch) { edge = -1; continue; }
            // Preserve branch color caching before Node_Color inspects it.
            const int color = fill ? (loop ? node.Loop_Color() : node.Branch_Color(i)) : 0;
            auto world = branch->Get_Coord();
            if (!Current()) return false;
            if (world == Coord(-1,-1,-1)) {
                // This edge uses a member-specific fallback. It must not be
                // shared: an incoming unit must fall back to its own origin.
                if (!loop) edge = -1;
                auto* mover = loop ? node.Active_Owner() : node.Owner_At_Branch(i);
                if (mover) world = mover->As_Coord();
                if (!Current()) return false;
            }
            if (!sheet.Add({PlanPixel(world), at, border, color, frame, PlanStroke::Edge, 4})) return false;
        }
        if (owner->House != house || !owner->PlanningToken) return false;
        if (!sheet.Head(at, border, fill ? node.Node_Color() : 0)) return false;
        Slot(node) = {&node, unsigned(sheet.boxes.size() - 1), edge, false};
        // Hover/click selection stays on the game thread. No node pointers
        // are retained by the renderer, even for off-screen incoming edges.
        if (outline) {
            const Point2D pixel(at.x, at.y);
            const bool listed = clip.Is_Overlapping(Planning_Centered_Rect(pixel, 8));
            if (listed) FUN_00638A20(&node);
            Record_Plan_Head(node, slot, pixel, clip, listed);
        }
        ++planningTotals.nodes;
        return true;
    }

    bool Path(TechnoClass& actor, const ECS::TacticalMarkers::Walk& walk)
    {
        auto* const house = actor.House;
        if (!Allowed(house)) return true;
        auto* const token = actor.PlanningToken;
        const bool selected = actor.IsSelected;
        const bool hasNodes = Has_Planned_Nodes(token);
        const bool popped = token && token->Get_Owner() == &actor && token->Owner_Is_Mission();
        if (!selected && !hasNodes && !popped) return true;
        const auto live = [&] {
            return walk.Live() && Current() && actor.House == house && actor.PlanningToken == token &&
                bool(actor.IsSelected) == selected;
        };
        const auto mission = actor.Get_Mission();
        if (!live()) return false;
        bool active = mission != MISSION_GUARD;
        if (mission == MISSION_GUARD_AREA)
            active = actor.Is_Foot() && (static_cast<FootClass&>(actor).NavCom || actor.TarCom);
        if (!popped && !active && !hasNodes) return true;

        const auto origin = actor.As_Coord();
        if (!live()) return false;
        const auto center = PlanPixel(origin);
        const int border = Planning_Techno_Color(&actor);
        const int color = fill ? Unit_Path_Tint(&actor, WAYPOINT_NORMAL) : 0;
        ++planningTotals.paths;
        if (popped) {
            const EventClass event = token->Popped;
            const auto world = Planning_Event_Coord(event);
            if (!live()) return false;
            const auto target = world == Coord(-1,-1,-1) ? center : PlanPixel(world);
            return sheet.Add({center, target, border, color, Get_Event_Frame(event), PlanStroke::Action, 3});
        }

        auto from = center;
        if (active) {
            auto* const nav = actor.Is_Foot() ? static_cast<FootClass&>(actor).NavCom : nullptr;
            auto* const target = actor.TarCom;
            const auto current = [&] {
                return live() && actor.TarCom == target &&
                    (!actor.Is_Foot() || static_cast<FootClass&>(actor).NavCom == nav);
            };
            const bool mega = actor.HaveMegaMission();
            if (!current()) return false;
            const bool attack = actor.HaveAttackMoveTarget();
            if (!current()) return false;
            const auto world = actor.GetAttackCoordinates();
            if (!current()) return false;
            const auto action = PlanPixel(world);
            if (actor.IsInLimbo)
                return sheet.Add({{}, action, border, color, -1, PlanStroke::Destination, 0});
            const int frame = mega && !attack ? FUN_0063D520(&actor)
                : mission == MISSION_GUARD_AREA ? FUN_00731CE0() : -1;
            if (mega && !attack && !current()) return false;
            if (!sheet.Add({center, action, border, color, frame, PlanStroke::Action, 3})) return false;
            if (attack) {
                const auto destination = actor.GetAttackMoveCoords();
                if (!current()) return false;
                static_assert(MISSION_ATTACK_MOVE == 0x1d);
                const int icon = FUN_0063D520(&actor);
                return current() && sheet.Add({action, PlanPixel(destination), border, color, icon,
                    PlanStroke::AttackMove, 3});
            }
            from = action;
        }
        if (!hasNodes) return true;
        auto* const node = token->Node_At(0);
        if (!node) return false;
        auto& head = Slot(*node);
        auto* const member = Member(*node, head, actor);
        if (!member || !member->Packet) return false;
        const int frame = Get_Event_Frame(*member->Packet);
        const int branch = member->Branch;
        const int ink = fill && token->Reached(0) ? Unit_Path_Tint(&actor, WAYPOINT_BRIGHT) : color;
        LinkPixel to;
        if (branch != -1) {
            if (unsigned(branch) >= unsigned(node->Branch_Count()) || !node->Get_Branch(branch)) return false;
            if (head.node == node && head.edge >= 0 &&
                unsigned(branch) < sheet.boxes[head.box].end - unsigned(head.edge)) {
                to = sheet.strokes[head.edge + branch].from;
                ++planningTotals.sharedEnds;
            } else {
                const auto world = node->Branch_Coord(branch);
                if (!live()) return false;
                to = world == Coord(-1,-1,-1) ? center : PlanPixel(world);
            }
        } else if (head.node == node) {
            to = sheet.boxes[head.box].center;
            ++planningTotals.sharedEnds;
        } else {
            const auto world = node->Lead_Coord();
            if (!live()) return false;
            to = PlanPixel(world);
        }
        return sheet.Add({from, to, border, ink, frame, branch != -1 ? PlanStroke::Branch : PlanStroke::Lead,
            std::uint8_t(active ? 3 : 4)});
    }

    bool Sample()
    {
        ++planningTotals.samples;
        if (outline) PlanningNodeClass::Unknown2.Reset_Active();
        const int nodes = PlanningNodeClass::Unknown1.Count();
        for (int i = 0; i != nodes; ++i) {
            auto* node = PlanningNodeClass::Unknown1[i];
            if (node && !Node(*node, i)) return false;
        }

        using Index = ECS::TacticalMarkers;
        const auto demand = CurrentMarkerDemand(CurrentBattleView());
        auto* index = ECS::SimulationConfigured() && !RenderContext::Changes()
            ? Index::Open(Technos.Count(), demand) : nullptr;
        if (index && !index->BeginRoutes()) index = nullptr;
        Index::Walk walk;
        walk.Begin(0);
        unsigned touched = 0, masked = 0;
        for (;;) {
            const int count = Technos.Count();
            const bool indexed = index && index->Matches(count, demand) && index->Routing();
            const int slot = walk.Take(count, [&](int first) {
                const int next = indexed ? index->NextRoute(first) : first;
                masked += next - first;
                return next;
            });
            if (slot < 0) break;
            ++touched;
            auto* actor = Technos[slot];
            if (!actor) continue;
            if (!actor->IsSelected && !actor->PlanningToken) {
                if (indexed) index->NoRoute(slot, actor->ID);
                continue;
            }
            if (!Path(*actor, walk)) return false;
        }
        planningTotals.visits += touched;
        planningTotals.masked += masked;
        return walk.Valid() && Current();
    }
};

struct SheetLease {
    PlanSheet& sheet;
    explicit SheetLease(PlanSheet& storage) : sheet(storage) { sheet.busy = true; }
    ~SheetLease() { sheet.Reset(); sheet.busy = false; }
};

bool MayQueryRoutes()
{
    return (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) &&
        !YR::Spawn::Replay::Active() && !YR::Spawn::Replay::Playing() &&
        GameExtensions::Battle::Enabled(YR_B_UI_OPTION);
}
} // namespace

PlanningPass Draw_Planning_Overlay(unsigned clock)
{
    if (planSheet.busy) return {}; // Never overwrite a suspended input/hover pass.
    SheetLease lease(planSheet);
    auto* hits = Preparing_Plan_Hits();
    if (hits) hits->Reset();
    const auto invalidate = [hits] {
        if (hits) hits->Discard();
        PlanningNodeClass::Unknown2.Reset_Active();
        ++planningTotals.invalidated;
        return PlanningPass{};
    };
    const auto collect = [&](bool extra, bool outline, bool fill, Rect clip) {
        planSheet.Reset();
        PlanSource source{.extra = extra, .outline = outline, .fill = fill, .clip = clip, .sheet = planSheet};
        try {
            if (source.Sample()) return true;
        } catch (const std::bad_alloc&) {
            planSheet.full = true;
        }
        if (!source.Current()) planSheet.full = false;
        return false;
    };
    const auto paint = [&](bool fill, Rect clip) {
        PlanRaster raster{*CompositeSurface, clip, TacticalRect, ECS::OrderLink::Dash(clock),
            MouseClass::MouseShapes, MouseDrawer};
        planSheet.View().Paint(raster, fill);
    };

    // Offline UI extensions can change visibility or the graph between
    // passes. Preserve both calls in their original places and resample
    // before coloring. Without a listener the two layers share one sample.
    const bool separate = MayQueryRoutes();
    const LinkQuery before;
    const bool extra = Extra_Planning_Paths();
    if (!before.Current() || !CompositeSurface || !PlayerPtr) return invalidate();
    const Rect clip = Planning_Clip();
    const bool ready = collect(extra, true, !separate, clip);
    if (!ready) {
        if (!planSheet.full) return invalidate();
        ++planningTotals.fallbacks;
        if (hits) hits->Reset();
        Planning_Redraw_Policy(extra);
    } else paint(false, clip);

    if (ready && !separate && !MayQueryRoutes()) {
        paint(true, clip);
        return {CurrentBattleView(), ::Frame, true, extra};
    }
    const LinkQuery between;
    const bool fillExtra = Extra_Planning_Paths();
    if (!between.Current() || !CompositeSurface || !PlayerPtr) return invalidate();
    const Rect fillClip = Planning_Clip();
    if (collect(fillExtra, false, true, fillClip)) paint(true, fillClip);
    else if (planSheet.full) {
        ++planningTotals.fallbacks;
        Planning_Draw_All_Policy(fillExtra);
    } else return invalidate();
    return {CurrentBattleView(), ::Frame, true, fillExtra};
}

void Draw_Planning_Focus(PlanningPass pass)
{
    // The tactical-marker callbacks ran between the two draws. Re-read
    // the live hover/selection identities, never a pointer from the sheet.
    if (!pass.accepted || pass.tick != ::Frame || pass.viewer != CurrentBattleView() ||
        !PlayerPtr || !CompositeSurface || (!DAT_00AC4CCC && !DAT_00AC4BF0)) return;
    const LinkQuery query;
    const unsigned revision = planViewRevision;
    const int color = DSurface::Build_Hicolor_Pixel(WhiteColor);
    const Rect clip = Planning_Clip();
    auto* const first = DAT_00AC4CCC;
    auto* const second = DAT_00AC4BF0;
    LinkPixel previous{};
    bool reused = false;
    for (int i = 0; i < 2; ++i) {
        auto* node = i ? second : first;
        if (!node || !node->Get_Count()) continue;
        auto* lead = node->PlanningMembers[0];
        if (!lead || !lead->Owner || !lead->Packet) continue;
        auto* owner = lead->Owner;
        auto* house = owner->House;
        if (!house || (!pass.extra && !house->Is_Player_Control() && !house->Is_Ally(PlayerPtr))) continue;
        if (!i || node != first || !reused) {
            const auto coord = node->Lead_Coord();
            if (!query.Current() || revision != planViewRevision || first != DAT_00AC4CCC ||
                second != DAT_00AC4BF0 || owner->House != house) return;
            previous = PlanPixel(coord);
            reused = true;
        }
        Rect rect = Planning_Centered_Rect(Point2D(previous.x, previous.y), i ? 24 : 16);
        for (int line = 0; line < 3; ++line) {
            CompositeSurface->Draw_Rect(clip, rect, color);
            Shrink_Rect(rect);
        }
    }
}
} // namespace YR::Display
