// SPDX-License-Identifier: GPL-3.0-or-later
// Game-linked Technos order, wake sources and native callbacks.
void Check_Tactical_Markers(Tactical& camera, HouseClass& owner, UnitTypeClass& type,
    UnitClass& vehicle, InfantryClass& infantry)
{
    namespace B = GameExtensions::Battle;
    using namespace YR::ECS;
    RunningScope running;
    struct Restore {
        HouseClass& player;
        bool human = player.IsHuman;
        bool action = TechnoClass::ActionLines;
        decltype(Session.Type) mode = Session.Type;
        ~Restore()
        {
            player.IsHuman = human;
            TechnoClass::ActionLines = action;
            Session.Type = mode;
            PlayerPtr = &player;
            if (tacticalMarkers) tacticalMarkers->Reset();
        }
    } restore{owner};
    owner.IsHuman = true;
    Session.Type = GAME_NORMAL;
    TechnoClass::ActionLines = true;
    HouseClass enemy(owner.Class);
    enemy.IsHuman = enemy.IsPlayerControl = false;
    Require(PlayerPtr == &owner && owner.Is_Player_Control() && !enemy.Is_Player_Control() &&
        !owner.Is_Ally(&enemy) && !B::Enabled(YR_B_ORDER_POLICY), "marker fixture player and policy");
    struct Actions {
        int count{}, order[8]{};
        void Push(int id) {
            Require(count < 8, "no repeated action line");
            order[count++] = id;
        }
    } calls;
    struct Line final : WalkUnit {
        Actions* calls{};
        CaptureManagerClass* withdraw{};
        Coord Fire_Coord(int, Point3D) const override
        {
            if (withdraw) withdraw->ControlNodes.Delete_Index(0);
            return Coord(1500,1800,-25);
        }
        void (*edit)(void*){};
        void* data{};
        void Bind(HouseClass& house, UnitTypeClass& type, Actions& out)
        {
            calls = &out;
            Class = &type;
            House = &house;
            Strength = 100;
            IsActive = true;
            IsInLimbo = false;
        }
        void Draw_Action_Line(bool, int) const override
        {
            calls->Push(ID);
            if (edit) edit(data);
        }
        ~Line() override {
            IsInLimbo = true;
            Class = nullptr;
            House = nullptr;
        }
    };
    std::optional<Line> early, fresh;
    early.emplace().Bind(owner, type, calls);
    auto units = std::make_unique<Line[]>(70);
    for (int i = 0; i < 70; ++i) units[i].Bind(owner, type, calls);
    auto& a = units[3];
    auto& b = units[65];
    auto& totals = tacticalMarkerTotals;
    const bool indexed = SimulationConfigured();
    const auto draw = [&](bool planning = false) {
        calls.count = 0;
        const auto before = totals;
        Draw_Tactical_Markers(camera, planning, false, nullptr);
        Require(totals.passes == before.passes + int(indexed), "requested marker traversal mode");
        return int(totals.visited - before.visited);
    };
    const int size = Technos.Count();
    Require(size >= 73 && draw() == (indexed ? size : 0) && !calls.count, "cold marker classification");
    Require(draw() == 0 && !calls.count, "no inactive marker revisits");
    b.IsSelected = true;
    a.IsSelected = true;
    Require(draw() == (indexed ? 2 : 0) && calls.count == 2 && calls.order[0] == a.ID &&
        calls.order[1] == b.ID, "offscreen selection follows native order across mask words");
    Require(draw(true) == (indexed ? 2 : 0) && !calls.count, "planning suppresses action lines");
    Require(draw() == (indexed ? 2 : 0) && calls.count == 2, "leaving planning restores selected lines");
    a.IsSelected = b.IsSelected = false;
    draw();
    Require(!calls.count && draw() == 0, "deselection returns to idle");
    vehicle.AutoDeployCell = 123;
    infantry.AutoDeployCell = 234;
    Require(draw() == (indexed ? 2 : 0), "vehicle and infantry deployment wakes");
    vehicle.AutoDeployCell = infantry.AutoDeployCell = 0;
    draw();
    Require(draw() == 0, "cleared deployment returns to idle");
    {
        CaptureManagerClass manager;
        manager.Owner = &a;
        AirstrikeClass strike;
        strike.Owner = &units[10];
        a.CaptureManager = &manager;
        b.MindControlledBy = &a;
        units[10].Airstrike = &strike;
        Require(draw() == (indexed ? 3 : 0) && !calls.count, "controller, recipient and airstrike wake");
        units[10].Airstrike = nullptr;
        b.MindControlledBy = nullptr;
        a.CaptureManager = nullptr;
        draw();
        Require(draw() == 0, "released link roles become idle");
    }
    // The last callback happens after projection. Cancelling there must
    // not paint the previously accepted target on the replacement frame.
    {
        const int x = std::exchange(camera.TacPixelX, -72);
        const int y = std::exchange(camera.TacPixelY, 155);
        const Coord start(1500,1800,-25), end(1800,1500,70);
        const auto changed = [] {
            Pixels image;
            Read(*LogicalSurface,image);
            return std::any_of(image.begin(),image.end(),[](unsigned p) { return (p & 65535) != Background; });
        };
        AirstrikeClass strike;
        strike.Owner = &a;
        strike.Target = &b;
        a.Airstrike = &strike;
        struct Color {
            AirstrikeClass* strike;
            int hits{};
            static int32_t __cdecl OnColor(void* ctx, const YR_BEventV1* e, YR_BReplyV1* out)
            {
                auto& self = *static_cast<Color*>(ctx);
                Require(e->stage == YR_B_AIR_DRAW && e->kind == 5, "airstrike tint callback");
                if (++self.hits == 2) self.strike->Target = nullptr;
                out->value = 0x11dd88;
                return YR_B_SET;
            }
        } color{&strike};
        B::Connecting(true);
        const auto tint = B::Service()->subscribe(YR_B_AIR_DRAW, 0, 21, Color::OnColor, &color);
        B::Connecting(false);
        B::EnableSimulation(true);
        Require(tint && B::Enabled(YR_B_AIR_DRAW), "tint listener active");
        LogicalSurface->Fill(Background);
        a.FUN_00705860(start,end);
        Require(color.hits == 1 && changed(), "accepted designator painted with tint");
        LogicalSurface->Fill(Background);
        a.FUN_00705860(start,end);
        Require(color.hits == 2 && !strike.Target && !changed(), "withdrawn designator left no cross or trail");
        B::EnableSimulation(false);
        B::Service()->unsubscribe(tint);
        a.Airstrike = nullptr;
        strike.Owner = nullptr;

        CaptureManagerClass manager;
        manager.Owner = &a;
        a.CaptureManager = &manager;
        a.IsSelected = true;
        b.MindControlledBy = &a;
        const auto before = b.PositionCoord;
        b.ObjectClass::Set_Coord(end);
        const auto previous = std::exchange(owner.RemapColorRGB, RGBClass(55, 111, 255));
        ControlNode node{};
        node.Unit = &b;
        Require(manager.ControlNodes.Add(&node), "add control link");
        manager.DrawLinks();
        Require(changed(), "accepted control link reached the surface");
        LogicalSurface->Fill(Background);
        a.withdraw = &manager;
        manager.DrawLinks();
        Require(!manager.ControlNodes.Count() && !changed(), "link removed during fire coordinate must not paint");
        a.withdraw = nullptr;
        b.ObjectClass::Set_Coord(before);
        b.MindControlledBy = nullptr;
        a.IsSelected = false;
        a.CaptureManager = nullptr;
        owner.RemapColorRGB = previous;
        camera.TacPixelX = x;
        camera.TacPixelY = y;
        std::puts("PASS airstrike color cancellation and control link withdrawal inside coordinate callback.");
    }
    draw();
    Require(draw() == 0, "cancelled link roles are idle");
    // Use the real ledger reader. Ordinary meters do not imply a link.
    // A map restoration reclassifies existing incoming rows even when
    // their owner has not entered this camera yet.
    const auto restoreLedger = [&](const char* key) {
        struct Row { char key[64]; YR_CounterValueV1 value; } row{};
        static_assert(sizeof(row) == 80);
        strcpy_s(row.key, key);
        row.value = {1.0, 0, b.ID};
        const unsigned one = 1;
        ComPtr<IStream> input;
        Require(SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, input.GetAddressOf())) &&
            SUCCEEDED(input->Write(&one, sizeof(one), nullptr)) &&
            SUCCEEDED(input->Write(&row, sizeof(row), nullptr)) &&
            SUCCEEDED(input->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(GameExtensions::Counters::Load(input.Get(), a.CounterData)), "restore marker ledger");
        RetireWorldViews();
        draw();
    };
    restoreLedger("Score");
    Require(draw() == 0, "unrelated counters stay idle");
    char incoming[64]{};
    sprintf_s(incoming, "$In:%d:0", b.ID);
    restoreLedger(incoming);
    Require(draw() == (indexed ? 1 : 0), "restored incoming contributor remains eligible");
    GameExtensions::Counters::Clear(a.CounterData);
    draw();
    Require(draw() == 0, "last contributor release retires the role");

    std::puts("PASS ordinary ledgers stay idle while restored incoming links retain the marker role.");
    struct Policy {
        int hits{}, ids[4]{};
        HouseClass* changeViewer{};
        static int32_t __cdecl Check(void* context, const YR_BEventV1* event, YR_BReplyV1* reply)
        {
            auto& self = *static_cast<Policy*>(context);
            Require(event->stage == YR_B_ORDER_POLICY && event->kind == YR_B_POLICY_PSYCHIC &&
                self.hits < 4, "one psychic query per non-allied actor");
            self.ids[self.hits++] = event->actor.id;
            if (self.changeViewer) PlayerPtr = self.changeViewer;
            reply->value = int(self.changeViewer != nullptr);
            return YR_B_SET;
        }
    } policy;
    b.House = &enemy;
    draw();
    Require(!draw(), "no detector or policy at rest");
    B::Connecting(true);
    const auto ticket = B::Service()->subscribe(YR_B_ORDER_POLICY, 0, 21, Policy::Check, &policy);
    B::Connecting(false);
    B::EnableSimulation(true);
    Require(ticket && B::Enabled(YR_B_ORDER_POLICY) && !owner.PsychicDetectionBuildings.Count(),
        "active order listener without a detector");
    Require(YR::Common::OnSimulationThread() && YR::Common::Reference(b).registration,
        "native order policy has a registered simulation actor");
    draw();
    Require(policy.hits == 1 && policy.ids[0] == b.ID, "new policy reaches a previously idle enemy");
    a.House = &enemy;
    Require(draw() == (indexed ? 2 : 0) && policy.hits == 3 && policy.ids[1] == a.ID &&
        policy.ids[2] == b.ID, "captured actor enters policy in native order");
    policy.changeViewer = &enemy;
    draw();
    Require(PlayerPtr == &enemy && policy.hits == 4 && policy.ids[3] == a.ID,
        "changed viewer ends the old policy pass before the next actor");
    PlayerPtr = &owner;
    B::EnableSimulation(false);
    B::Service()->unsubscribe(ticket);
    a.House = b.House = &owner;
    draw();
    Require(!draw() && policy.hits == 4, "unsubscribed listener leaves no forced visits");

    struct Mutation {
        std::optional<Line>& old;
        std::optional<Line>& born;
        HouseClass& owner;
        UnitTypeClass& type;
        Actions& calls;
    } edit{early, fresh, owner, type, calls};
    a.IsSelected = b.IsSelected = true;
    a.data = &edit;
    a.edit = [](void* data) {
        auto& change = *static_cast<Mutation*>(data);
        change.old.reset();
        change.born.emplace().Bind(change.owner, change.type, change.calls);
        change.born->IsSelected = true;
    };
    draw();
    Require(calls.count == 2 && calls.order[0] == a.ID && calls.order[1] == b.ID &&
        Technos.Count() == size, "earlier removal and same-count birth during a line");
    a.edit = nullptr;
    draw();
    Require(calls.count == 3 && calls.order[2] == fresh->ID, "deferred actor joins the next marker pass");
    a.edit = [](void*) { RetireWorldViews(); };
    draw();
    Require(calls.count == 1 && calls.order[0] == a.ID, "retired marker view stops before its successor");
    a.edit = nullptr;
    draw();
    Require(calls.count == 3, "new view rechecks a same-size roster");
    std::puts("PASS tactical marker wake, planning, offscreen order, extension policy, capture, mutation and retirement.");
}
