// SPDX-License-Identifier: GPL-3.0-or-later
// Exhaustive fixture over the two legacy house masks and normalized facts.
void CheckCellTargets() {
    using namespace YRpp;
    namespace T = YRpp::Telescope;
    for (unsigned mask = 0; mask < 32; ++mask) {
        for (uint32_t flags = 0; flags < 64; ++flags) {
            const bool known = flags & YR_HOUSE_KNOWN;
            const bool same = flags & YR_HOUSE_SELF;
            const bool allied = flags & YR_HOUSE_ALLY;
            const bool passive = flags & YR_HOUSE_PASSIVE;
            const bool special = flags & YR_HOUSE_SPECIAL_ID;
            const bool neutral = passive || (flags & YR_HOUSE_NEUTRAL_ID);
            const unsigned ordinary = same ? 1 : allied ? 2 : 4;
            const unsigned detailed = same ? 1 : allied ? 2 : special ? 16 : neutral ? 8 : 4;
            const auto k = static_cast<T::AffectedHouse>(mask);
            Verify(MatchesHouse(static_cast<AffectedHouse>(mask), flags) ==
                (mask == 15 || (known && ((mask & ordinary) || (!same && passive && (mask & 8))))),
                "S4 Phobos passive independent of alliance, unknown never hostile");
            Verify(MatchesHouse(k, flags) == (mask == 7 || mask == 31 || (known && (mask & ordinary))),
                "S4 ordinary Telescope target house");
            Verify(T::EnumFunctions::CanTargetHouseDetailed(k, TelescopeFacts(flags)) ==
                (mask == 31 || (known && (mask & detailed))), "S4 Special before Neutral");
        }
    }
    Verify(TargetKind(YR_TECHNO_INFANTRY) == TargetTechnoKind::Infantry &&
        TargetKind(YR_TECHNO_UNIT) == TargetTechnoKind::Unit &&
        TargetKind(YR_TECHNO_BUILDING) == TargetTechnoKind::Building &&
        TargetKind(YR_TECHNO_AIRCRAFT) == TargetTechnoKind::Aircraft &&
        TargetKind(-1) == TargetTechnoKind::Other, "S4 explicit mapping of object categories");
    Simulation simulation;
    Simulation::CaptureEvent denied(simulation, 1);
    Verify(denied.DeferCapture({}, 0, 1, false) == YR_SIM_DENIED, "S7 missing simulation service");
    struct Binding {
        YR_SimulationV1 api{sizeof(YR_SimulationV1), nullptr,
            [](uint64_t, const YR_TechnoRefV1*, int32_t, int32_t, int32_t) { return int32_t(YR_SIM_QUEUED); }};
        uint32_t bytes = sizeof(api);
    } binding;
    YR_ServicesV1 services{sizeof(services), YR_SERVICES_ABI_V1, &binding, nullptr,
        [](void* raw, const char* name, uint32_t version, uint32_t size) -> const void* {
            auto& b = *static_cast<Binding*>(raw);
            return version == 1 && !std::strcmp(name,YR_SIMULATION_SERVICE) && size <= b.bytes ? &b.api : nullptr;
        }};
    const auto request = [&] {
        Simulation::CaptureEvent event(simulation, 1);
        return event.DeferCapture({},0,1,false);
    };
    simulation.Connect(&services);
    Verify(request() == YR_SIM_QUEUED, "S7 bound simulation service");
    --binding.bytes;
    simulation.Connect(&services);
    Verify(request() == YR_SIM_DENIED, "S7 truncated registration cancels previous binding");
    ++binding.bytes;
    --binding.api.struct_size;
    simulation.Connect(&services);
    Verify(request() == YR_SIM_DENIED, "S7 truncated table");
    ++binding.api.struct_size;
    binding.api.defer_capture = nullptr;
    simulation.Connect(&services);
    Verify(request() == YR_SIM_DENIED, "S7 null operation");
    struct Partial {
        YR_ScenarioVariablesV1 vars{sizeof(YR_ScenarioVariablesV1),
            [](uint64_t,int32_t,int32_t i,int32_t* out) { *out=i; return int32_t(1); },
            [](uint64_t,int32_t,int32_t,int32_t) { return int32_t(1); }};
        uint32_t size = offsetof(YR_ScenarioVariablesV1,write);
    } partial;
    services.context = &partial;
    services.find = [](void* raw,const char* name,uint32_t version,uint32_t bytes) -> const void* {
        auto& p = *static_cast<Partial*>(raw);
        return version == 1 && !std::strcmp(name,YR_SCENARIO_VARIABLES_SERVICE) && bytes <= p.size
            ? &p.vars : nullptr;
    };
    simulation.Connect(&services);
    int32_t value = 12;
    const Simulation::Commands cmd(simulation,1), missing(simulation,0);
    Verify(cmd.ReadVariable(0,19,value) == 1 && value == 19 && cmd.WriteVariable(0,19,2) == YR_SIM_DENIED &&
        cmd.RandomRange(1,2,value) == YR_SIM_DENIED && cmd.Transfer({},{},value) == YR_SIM_DENIED &&
        cmd.Attach({},nullptr,nullptr,0,value) == YR_SIM_DENIED &&
        cmd.Detach({},0,nullptr,0,value) == YR_SIM_DENIED &&
        missing.ReadVariable(0,73,value) == YR_SIM_DENIED && value == 19,
        "S7 independent read prefix without write, simulation, effects or a valid token");
    partial.size = sizeof(partial.vars);
    partial.vars.struct_size = offsetof(YR_ScenarioVariablesV1,write);
    simulation.Connect(&services);
    Verify(cmd.WriteVariable(0,19,2) == YR_SIM_DENIED, "S7 registered size cannot extend short variable table");
    simulation.Disconnect();
    Verify(cmd.ReadVariable(0,8,value) == YR_SIM_DENIED && value == 19, "S7 disconnected callback denied");

    unsigned visits = 0;
    Verify(Space::VisitSquare({0,0},3,[&](CellStruct cell,unsigned i) {
        ++visits;
        return cell.X == int(i/7)-3 && cell.Y == int(i%7)-3;
    }) && visits == 49, "S6 stable square index");
    const auto nearest = [](CellStruct from,CellStruct center) {
        return Space::NearestStagingCell(from,center,[](CellStruct at) {
            return at == CellStruct{-3,-1} ? 1 : at == CellStruct{-3,1} ? 2 : 0;
        });
    };
    Verify(nearest({-9,0},{0,0}) == 1 && !nearest({INT32_MAX,0},{0,0}) &&
        !nearest({0,0},{INT32_MIN,0}), "S6 tie resolves in native order, reject invalid coordinates");
    // Compare every possible single blocked exit with a full reference pass.
    for (int blocked = 0; blocked < 49; ++blocked) {
        for (int x = -5; x <= 5; ++x) for (int y = -5; y <= 5; ++y) {
            int expected = 0, distance = INT32_MAX;
            for (int i = 0; i < 49; ++i) {
                if (i == blocked || i == 24) continue;
                const int dx = x - (i/7-3), dy = y - (i%7-3);
                if (dx*dx+dy*dy < distance) { expected = i+1; distance = dx*dx+dy*dy; }
            }
            const auto picked = Space::NearestStagingCell({x,y},{0,0},[&](CellStruct at) {
                const int i = (at.X+3)*7+at.Y+3;
                return i == blocked ? 0 : i+1;
            });
            Verify(picked == expected, "S9 raid path selection matches previous 7x7 loop");
        }
    }
}
