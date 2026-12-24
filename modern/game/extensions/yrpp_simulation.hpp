// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_services.hpp"
#include "scenario_commands_api.h"

namespace YRpp {
// Services are borrowed between Connect and Disconnect. Only the synchronous
// event has a token. The host authorizes every call, including retries.
class Simulation final {
    decltype(YR_SimulationV1::random_range) random_ = nullptr;
    decltype(YR_SimulationV1::defer_capture) capture_ = nullptr;
    decltype(YR_EffectCommandsV1::attach) attach_ = nullptr;
    decltype(YR_EffectCommandsV1::detach) detach_ = nullptr;
    decltype(YR_EffectCommandsV1::transfer) transfer_ = nullptr;
    decltype(YR_ScenarioVariablesV1::read) read_ = nullptr;
    decltype(YR_ScenarioVariablesV1::write) write_ = nullptr;

    template<class Table, class Function>
    static Function Bind(const YR_ServicesV1& registry, const char* id, uint32_t offset,
                         Function Table::*field) noexcept {
        const uint32_t bytes = offset + uint32_t(sizeof(Function));
        const auto* table = FindV1<Table>(&registry,id,bytes);
        return table ? table->*field : nullptr;
    }
public:
    Simulation() = default;
    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;
    void Disconnect() noexcept {
        random_ = nullptr;
        capture_ = nullptr;
        attach_ = nullptr;
        detach_ = nullptr;
        transfer_ = nullptr;
        read_ = nullptr;
        write_ = nullptr;
    }
    void Connect(const YR_ServicesV1* registry) noexcept {
        Disconnect();
        if (!CanQuery(registry)) return;
        using Sim = YR_SimulationV1;
        using Fx = YR_EffectCommandsV1;
        using Vars = YR_ScenarioVariablesV1;
        random_ = Bind(*registry, YR_SIMULATION_SERVICE, offsetof(Sim, random_range), &Sim::random_range);
        capture_ = Bind(*registry, YR_SIMULATION_SERVICE, offsetof(Sim, defer_capture), &Sim::defer_capture);
        attach_ = Bind(*registry, YR_EFFECT_COMMANDS_SERVICE, offsetof(Fx, attach), &Fx::attach);
        detach_ = Bind(*registry, YR_EFFECT_COMMANDS_SERVICE, offsetof(Fx, detach), &Fx::detach);
        transfer_ = Bind(*registry, YR_EFFECT_COMMANDS_SERVICE, offsetof(Fx, transfer), &Fx::transfer);
        read_ = Bind(*registry, YR_SCENARIO_VARIABLES_SERVICE, offsetof(Vars, read), &Vars::read);
        write_ = Bind(*registry, YR_SCENARIO_VARIABLES_SERVICE, offsetof(Vars, write), &Vars::write);
    }
    // Call only within the observer. No automatic retries, sampling or writes.
    // The native command ABI leaves out parameters untouched on failure.
    class Commands final {
        const Simulation& service_;
        const uint64_t token_;
    public:
        Commands(const Simulation& service, uint64_t token) noexcept : service_(service), token_(token) {}
        Commands(Simulation&&, uint64_t) = delete;
        Commands(const Commands&) = delete;
        Commands& operator=(const Commands&) = delete;
        int32_t RandomRange(int32_t low, int32_t high, int32_t& out) const noexcept {
            return token_ && service_.random_ ? service_.random_(token_,low,high,&out) : YR_SIM_DENIED;
        }
        int32_t ReadVariable(int32_t scope, int32_t index, int32_t& out) const noexcept {
            return token_ && service_.read_ ? service_.read_(token_,scope,index,&out) : YR_SIM_DENIED;
        }
        int32_t WriteVariable(int32_t scope, int32_t index, int32_t value) const noexcept {
            return token_ && service_.write_ ? service_.write_(token_,scope,index,value) : YR_SIM_DENIED;
        }
        int32_t Attach(const YR_TechnoRefV1& target, const YR_TechnoRefV1* source,
                       const YR_EffectItemV1* items, uint32_t count, int32_t& applied) const noexcept {
            return token_ && service_.attach_ ?
                service_.attach_(token_,&target,source,items,count,&applied) : YR_SIM_DENIED;
        }
        int32_t Detach(const YR_TechnoRefV1& target, int32_t filter, const char* const* ids,
                       uint32_t count, int32_t& affected) const noexcept {
            return token_ && service_.detach_ ?
                service_.detach_(token_,&target,filter,ids,count,&affected) : YR_SIM_DENIED;
        }
        int32_t Transfer(const YR_TechnoRefV1& from, const YR_TechnoRefV1& to, int32_t& moved) const noexcept {
            return token_ && service_.transfer_ ? service_.transfer_(token_,&from,&to,&moved) : YR_SIM_DENIED;
        }
    };
    class CaptureEvent final {
        const Simulation& service_;
        uint64_t token_;
    public:
        CaptureEvent(const Simulation& service, uint64_t token) noexcept : service_(service), token_(token) {}
        CaptureEvent(Simulation&&, uint64_t) = delete;
        CaptureEvent(const CaptureEvent&) = delete;
        CaptureEvent& operator=(const CaptureEvent&) = delete;
        // Only YR_SIM_QUEUED consumes this request. The host revalidates on drain.
        int32_t DeferCapture(const YR_TechnoRefV1& ref, int32_t slot, int32_t id, bool announce) noexcept {
            if (!token_ || !service_.capture_) return YR_SIM_DENIED;
            const auto status = service_.capture_(token_, &ref, slot, id, announce ? 1 : 0);
            if (status == YR_SIM_QUEUED) token_ = 0;
            return status;
        }
    };
};
} // namespace YRpp
