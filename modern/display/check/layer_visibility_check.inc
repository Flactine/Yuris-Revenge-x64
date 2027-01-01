// SPDX-License-Identifier: GPL-3.0-or-later
// Included after Check_Walk_Edits in unit_hud_check.cpp.
void Check_Layer_Visibility(Tactical& camera, HouseClass& owner, UnitTypeClass& type)
{
    RunningScope running;
    enum class Mode { Remove, NestedRemove, Migrate };
    struct Probe final : WalkUnit {
        Probe* subject{};
        Tactical* camera{};
        Mode mode = Mode::Remove;
        mutable bool entered{}, fired{};
        bool withdrawInside{};

        void Draw_Pre_Render(const Point2D&, const Rect&) const override
        {
            ++pre;
            // The outer capture has already painted this unit. The inner
            // capture remembers true before its callback withdraws the slot.
            if (withdrawInside && pre == 2) {
                Map.Remove(const_cast<Probe*>(this));
                Require(IsActive && !IsInLimbo && Layer == LAYER_NONE && !IsVisible,
                    "permanent inner removal withdraws visibility without entering limbo");
            }
            if (!subject || fired || entered) return;
            entered = true;
            if (mode == Mode::NestedRemove) {
                subject->withdrawInside = true;
                camera->Draw_Objects(true);
                Require(subject->pre == 2 && subject->bodies == 1,
                    "nested native walk actually reaches and removes the painted source");
            } else if (mode == Mode::Migrate) {
                subject->target = LAYER_AIR;
                Map.Submit(subject);
            } else Map.Remove(subject);
            fired = true;
            Require(subject->IsActive && !subject->IsInLimbo,
                "display layer edits preserve active non-limbo simulation state");
            Require(mode == Mode::Migrate ? subject->Layer == LAYER_AIR && subject->IsVisible :
                subject->Layer == LAYER_NONE && !subject->IsVisible,
                "nested restoration cannot revive a removed slot; synchronous migration keeps visibility");
        }
        bool Render(Rect&, bool, bool) const override { ++bodies; return true; }
        void Draw_Post_Render(const Point2D&, const Rect&) const override { ++post; }
    };

    for (const auto mode : {Mode::Remove, Mode::NestedRemove, Mode::Migrate}) {
        Probe source, trigger;
        trigger.key = 1;
        trigger.subject = &source;
        trigger.camera = &camera;
        trigger.mode = mode;
        for (auto* actor : {&source, &trigger}) {
            actor->Class = &type;
            actor->House = &owner;
            actor->IsActive = true;
            actor->IsInLimbo = false;
            actor->IsDown = true;
            actor->Strength = 100;
            actor->PositionCoord = Coord(1664, 1664, 0);
            Map.Submit(actor);
        }
        localLights.Begin(unsigned(Frame));
        camera.Draw_Objects(true);
        Require(trigger.fired && source.pre == (mode == Mode::NestedRemove ? 2 : 1) && source.bodies == 1,
            "editing an already painted source never repeats its body in another layer");
        Require(source.post == (mode == Mode::Migrate ? 1 : 0),
            "only a source retained by synchronous migration receives its foreground");
        Require(source.IsActive && !source.IsInLimbo &&
            (mode == Mode::Migrate ? source.Layer == LAYER_AIR && source.IsVisible :
                source.Layer == LAYER_NONE && !source.IsVisible),
            "outer completion preserves the final display membership and visibility");

        // A removed unit is absent from both original native layer walks,
        // so a later capture cannot be relied upon to repair a stale true.
        trigger.subject = nullptr;
        source.pre = source.bodies = source.post = 0;
        trigger.pre = trigger.bodies = trigger.post = 0;
        localLights.Begin(unsigned(Frame));
        camera.Draw_Objects(true);
        Require(source.pre == (mode == Mode::Migrate) && source.bodies == source.pre && source.post == source.pre &&
            source.IsVisible == (mode == Mode::Migrate),
            "next capture leaves a removed source invisible and draws a migrated source once");
        Require(trigger.pre == 1 && trigger.bodies == 1 && trigger.post == 1,
            "the remaining ground-layer neighbour still completes one native draw");
        for (auto* actor : {&source, &trigger}) {
            Map.Remove(actor);
            actor->Class = nullptr;
            actor->House = nullptr;
        }
    }
    std::puts("PASS permanent layer withdrawal, nested visibility restoration and painted ground-to-air migration.");
}

// A display-layer edit is not required to teleport. The tile which
// authorized the previous position cannot authorize the new position.
void Check_Moving_Visibility(Tactical& camera, HouseClass& owner, UnitTypeClass& type)
{
    RunningScope running;
    struct Probe final : WalkUnit {
        enum Phase { Idle, Destination, Center, Underlay, Body, LateDestination, LateCenter } when = Idle;
        Coord hidden{};
        mutable bool fired{};
        void MoveAt(Phase phase) const
        {
            if (phase != when || fired) return;
            fired = true;
            // This fixture has a display layer and two sight cells but no
            // native locomotor or occupation lists. Keep the real spatial write.
            const_cast<Probe*>(this)->ObjectClass::Set_Coord(hidden);
        }
        Coord Destination_Coord(TechnoClass*) const override
        {
            MoveAt(bodies ? LateDestination : Destination);
            return PositionCoord;
        }
        Coord Center_Coord() const override
        {
            MoveAt(bodies ? LateCenter : Center);
            return PositionCoord;
        }
        void Draw_Pre_Render(const Point2D&, const Rect&) const override { ++pre; MoveAt(Underlay); }
        bool Render(Rect&, bool, bool) const override { ++bodies; MoveAt(Body); return true; }
    };
    const Coord start(1664, 1664, 0), hidden(1152, 1152, 0);
    CellClass visible, fog;
    visible.CellID = start.As_Cell();
    fog.CellID = hidden.As_Cell();
    auto& a = Map.Array[6 + 6 * MAP_CELL_W];
    auto& b = Map.Array[4 + 4 * MAP_CELL_W];
    auto* const oldA = std::exchange(a, &visible);
    auto* const oldB = std::exchange(b, &fog);
    const bool oldFog = Scen->Special.IsFogOfWar;
    Scen->Special.IsFogOfWar = true;
    visible.IsMapped = visible.IsVisible = true;
    visible.IsFogged = false;
    visible.FogFrame = -1;
    fog.IsMapped = fog.IsFogged = true;
    fog.FogFrame = 0;
    Point2D px;
    Require(!Map.Is_Fogged(start) && Map.Is_Fogged(hidden) && camera.Coord_To_Pixel(hidden, px),
        "a hidden and an exposed position share the camera");
    for (auto phase : {Probe::Destination, Probe::Center, Probe::Underlay, Probe::Body,
        Probe::LateDestination, Probe::LateCenter}) {
        Probe moving;
        WalkUnit next;
        next.key = 1;
        for (auto* unit : {static_cast<WalkUnit*>(&moving), &next}) {
            unit->Class = &type;
            unit->House = &owner;
            unit->IsActive = unit->IsDown = true;
            unit->IsInLimbo = false;
            unit->Strength = 100;
            unit->ObjectClass::Set_Coord(start);
            Map.Submit(unit);
        }
        moving.hidden = hidden;
        moving.when = phase;
        localLights.Begin(unsigned(Frame));
        camera.Draw_Objects(true);
        Require(moving.fired && moving.Layer == LAYER_GROUND && moving.PositionCoord == hidden,
            "same-layer relocation happened inside the intended callback");
        Require(!moving.IsVisible && !moving.post && moving.pre == int(phase >= Probe::Underlay) &&
            moving.bodies == int(phase >= Probe::Body), "no live visibility, body or marker after entering fog");
        Require(next.pre == 1 && next.bodies == 1 && next.post == 1,
            "the next visible unit draws once after a same-layer move");
        moving.when = Probe::Idle;
        moving.ObjectClass::Set_Coord(start);
        moving.pre = moving.bodies = moving.post = 0;
        next.pre = next.bodies = next.post = 0;
        localLights.Begin(unsigned(Frame));
        camera.Draw_Objects(true);
        Require(moving.IsVisible && moving.pre == 1 && moving.bodies == 1 && moving.post == 1 &&
            next.pre == 1 && next.bodies == 1 && next.post == 1, "normal visibility resumes on re-entry");
        for (auto* unit : {static_cast<WalkUnit*>(&moving), &next}) {
            Map.Remove(unit);
            unit->Class = nullptr;
            unit->House = nullptr;
        }
    }
    a = oldA;
    b = oldB;
    Scen->Special.IsFogOfWar = oldFog;
    std::puts("PASS live fog after six same-layer moves and visibility on re-entry.");
}
