// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#if defined(YR_MODERN_BUILD)
#include "extensions/yrpp_a_refs_api.h"
#else
#include <yrpp_a_refs_api.h>
#endif
struct YR_TestInput {
    YR_TechnoRefV1 actor,rider;
    YR_WorldTypeV1 type;
    YR_WorldHouseV1 owner;
    YR_WorldCellV1 cell;
    uint32_t command;
    YR_ObjectRefV1 scene,extra[4];
    int32_t typeSlots[YR_TYPE_SUPER+1];
    YR_TechnoRefV1 family[4];
};
enum { TestGuard=1,TestConvert,TestBoard,TestUnload,TestSpawn,TestMove,TestRelease,TestReserve,TestFree,TestBooking,TestRescue,TestPlan,TestCancelPlan,TestDock,TestUndock,TestPlace,TestShortPlace,TestTrack,TestBadTrack,TestResetTrack,TestDrop,TestEnter,TestAbort,TestChecked };
enum { TestMobile=TestChecked+1,TestBoardOwned,TestUnloadOwned,TestStop,TestSweep,TestBuildQuery,TestBuildBegin,TestBuildPause,TestBuildResume,TestBuildCancel,TestBuildPlace,TestGarrison,TestEvacuate,TestLift,TestCancelLift,TestReloadPassenger,TestConsume,TestConsumeCredit,TestSettle,TestScatter,TestExpiry };
struct YR_TestResult {
    int32_t calls,events,clears,restores,missions,accepted,value,errors,inputs,post,configs,departures,arrivals,lastDistance;
    int32_t unloads,completed,expiryCalls,cargoTicks,cargoType,cargoSeats;
    int64_t cash;
    float removed[4];
    YR_TechnoRefV1 ref;
    YR_ObjectRefV1 scene,extra[4];
};
struct YR_TestProbe {
    uint32_t struct_size;
    void (__cdecl *set)(const YR_TestInput*);
    int32_t (__cdecl *read)(YR_TestResult*);
};
