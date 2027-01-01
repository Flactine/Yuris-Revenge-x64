// SPDX-License-Identifier: GPL-3.0-or-later
// Included after PointerProvider in unit_hud_check.cpp.
void Check_Pointer_Sense(Tactical& camera, HouseClass& owner, UnitTypeClass& type)
{
    RunningScope running;
    Require(TacticalMap == &camera && !camera.SelectableCount,
        "pointer sense fixture starts with an empty primary hit list");

    struct Restore {
        HouseClass* player = PlayerPtr;
        decltype(Session.Type) session = Session.Type;
        bool observer = Session.MultiplayerObserver;
        UnitTypeClass& type;
        bool invisible;
        Tactical& camera;
        ~Restore()
        {
            camera.SelectableCount = 0;
            type.IsInvisible = invisible;
            PlayerPtr = player;
            Session.Type = session;
            Session.MultiplayerObserver = observer;
        }
    } restore{PlayerPtr, Session.Type, bool(Session.MultiplayerObserver), type,
        bool(type.IsInvisible), camera};
    PlayerPtr = &owner;
    Session.Type = GAME_NORMAL; // No alliance-based cloak sharing.
    Session.MultiplayerObserver = false;
    type.IsInvisible = false;
    HouseClass enemy(owner.Class);

    // The sensing query must reach a real, initialized cell, including when
    // the coordinate callback invalidates the object or world before returning.
    CellClass sensed;
    sensed.CellID = Cell(6, 6);
    const int cellIndex = sensed.CellID.X + sensed.CellID.Y * MAP_CELL_W;
    Require(cellIndex >= 0 && cellIndex < Map.Array.Length(), "pointer sense cell storage");
    struct CellSlot {
        CellClass*& slot;
        CellClass* previous;
        ~CellSlot() { slot = previous; }
    } cellSlot{Map.Array[cellIndex], Map.Array[cellIndex]};
    Map.Array[cellIndex] = &sensed;
    sensed.IsMapped = sensed.IsVisible = true;
    sensed.IsFogged = false;
    sensed.Sensed_By(owner.HeapID);

    struct Probe final : WalkUnit {
        enum Change { Keep, Detach, Transfer, Reveal, Retire } change = Keep;
        Tactical* camera{};
        HouseClass* recipient{};
        mutable int centers{};
        mutable bool armed{};
        Coord Center_Coord() const override
        {
            ++centers;
            const Coord position = PositionCoord;
            if (armed) {
                armed = false;
                auto* self = const_cast<Probe*>(this);
                switch (change) {
                case Detach:
                    camera->Detach(self, true);
                    self->IsInLimbo = true;
                    break;
                case Transfer: self->House = recipient; break;
                case Reveal: recipient->IsVisionary = !recipient->IsVisionary; break;
                case Retire: YR::ECS::RetireWorldViews(); break;
                default: break;
                }
            }
            return position;
        }
        ~Probe() override { Class = nullptr; House = nullptr; }
    } probe;
    probe.Class = &type;
    probe.camera = &camera;
    probe.recipient = &owner;
    probe.PositionCoord = Coord(1664, 1664, 0);
    probe.IsActive = true;
    probe.IsDown = true;
    probe.IsOwnedByPlayer = false;
    probe.Strength = 100;
    probe.Cloak = CLOAKED;

    struct Filter {
        int calls{};
        static int32_t __cdecl Pick(void* context, const YR_BEventV1* e, YR_BReplyV1* reply)
        {
            Require(e->stage == YR_B_POINTER, "pointer sense filter stage");
            ++static_cast<Filter*>(context)->calls;
            reply->value = 1;
            return YR_B_SET;
        }
    } filter;
    namespace B = GameExtensions::Battle;
    Require(!B::Enabled(YR_B_POINTER), "pointer sense fixture owns its pointer subscription");
    for (bool enabled : {false, true}) {
        decltype(B::Service()->subscribe(YR_B_POINTER, 0, 19, Filter::Pick, &filter)) ticket{};
        if (enabled) {
            B::Connecting(true);
            ticket = B::Service()->subscribe(YR_B_POINTER, 0, 19, Filter::Pick, &filter);
            B::Connecting(false);
            Require(ticket != 0, "pointer sense subscription");
        }
        for (auto change : {Probe::Keep, Probe::Detach, Probe::Transfer, Probe::Reveal, Probe::Retire}) {
            probe.House = &enemy;
            probe.IsInLimbo = false;
            probe.change = change;
            probe.centers = 0;
            probe.armed = true;
            filter.calls = 0;
            camera.SelectableCount = 0;
            Require(camera.Add_To_Selectables(&probe, {32, 28}), "register sensed pointer candidate");
            const bool previous = owner.IsVisionary;
            auto* hit = camera.Get_Selectable_Object({32, 28});
            if (change == Probe::Reveal) {
                Require(owner.IsVisionary != previous && !hit, "same viewer gained full sight inside the sensor query");
                owner.IsVisionary = previous;
            }
            Require(probe.centers == 1 && !probe.armed, "pointer pick queried the sensed virtual center once");
            Require(hit == (change == Probe::Keep ? &probe : nullptr),
                "a sensed center that detaches, transfers or retires cannot return the old candidate");
            Require(filter.calls == (enabled && change == Probe::Keep ? 1 : 0),
                "pointer extension receives only a candidate with a current sensing query");
            camera.SelectableCount = 0;
        }
        if (enabled) B::Service()->unsubscribe(ticket);
    }
    sensed.Unsensed_By(owner.HeapID);
    std::puts("PASS sensed pointer center detach, ownership transfer, full sight and world retirement, with and without a pointer filter.");
}

// The same world may switch viewers without a new simulation tick. Pixel
// positions remain absolute through normal scroll; the audience must not.
void Check_Selectable_View(Tactical& camera, HouseClass& owner, UnitTypeClass& type)
{
    RunningScope running;
    HouseClass other(owner.Class);
    WalkUnit unit;
    unit.Class = &type;
    unit.House = &other;
    unit.IsActive = true;
    unit.IsInLimbo = false;
    unit.IsOwnedByPlayer = false;
    unit.Cloak = UNCLOAKED;
    unit.ObjectClass::Set_Coord(Coord(1664, 1664, 0));
    const int oldX = camera.TacPixelX;
    const auto oldStart = camera.RubberBandStart, oldEnd = camera.RubberBandEnd;
    const bool oldFog = Scen->Special.IsFogOfWar;
    Scen->Special.IsFogOfWar = false;
    const auto fill = [&] {
        camera.SelectableCount = 0;
        camera.RubberBandStart = {10, 10};
        camera.RubberBandEnd = {45, 45};
        Require(camera.Add_To_Selectables(&unit, {32, 28}), "register a world-space hit");
    };
    static int visits;
    const auto box = [&] {
        visits = 0;
        camera.Select_These(Rect(10, 10, 36, 36), [](ObjectClass*) { ++visits; });
        return visits;
    };
    const auto closed = [&] {
        return !camera.Selectable_Count() && !camera.Selectable_Object(0) &&
            !camera.Rubber_Band_Contains_Selectable() && !box() && !camera.Get_Selectable_Object({32, 28});
    };
    fill();
    camera.TacPixelX += 5;
    Require(camera.Selectable_Count() == 1 && camera.Get_Selectable_Object({27, 28}) == &unit &&
        camera.Rubber_Band_Contains_Selectable() && box() == 1, "world-space hits follow an ordinary pan");
    camera.TacPixelX = oldX;
    PlayerPtr = &other;
    Require(closed(), "stale hit list rejected after a same-world player change");
    PlayerPtr = &owner;
    fill();
    const auto observer = Session.MultiplayerObserver;
    Session.MultiplayerObserver = !observer;
    Require(closed(), "a changed observer must not inherit another player's hits");
    Session.MultiplayerObserver = observer;
    fill();
    Scen->Special.IsFogOfWar = true;
    Require(closed(), "a changed fog policy retires the previous hit list");

    CellClass exposed, hidden;
    exposed.CellID = Cell(6, 6);
    hidden.CellID = Cell(4, 4);
    auto& a = Map.Array[6 + 6 * MAP_CELL_W];
    auto& b = Map.Array[4 + 4 * MAP_CELL_W];
    auto* const oldA = std::exchange(a, &exposed);
    auto* const oldB = std::exchange(b, &hidden);
    exposed.IsMapped = exposed.IsVisible = true;
    exposed.IsFogged = false;
    exposed.FogFrame = -1;
    hidden.IsMapped = hidden.IsFogged = true;
    hidden.FogFrame = 0;
    fill();
    Require(camera.Get_Selectable_Object({32, 28}) == &unit && box() == 1,
        "valid current view can still select an exposed unit");
    unit.ObjectClass::Set_Coord(Coord(1152, 1152, 0));
    Require(!camera.Selectable_Object(0) && !camera.Rubber_Band_Contains_Selectable() &&
        !box() && !camera.Get_Selectable_Object({32, 28}), "a visible old pixel cannot select a newly fogged unit");
    a = oldA;
    b = oldB;
    camera.RubberBandStart = oldStart;
    camera.RubberBandEnd = oldEnd;
    camera.SelectableCount = 0;
    Scen->Special.IsFogOfWar = oldFog;
    unit.Class = nullptr;
    unit.House = nullptr;
    std::puts("PASS absolute hit during pan, same-world viewer and fog changes, pointer, box and hotkey membership.");
}
