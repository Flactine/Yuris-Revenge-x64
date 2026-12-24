// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace Routes=GameExtensions::TechRoutes;
    namespace Pipe=GameExtensions::Pipeline;
    std::vector<uint32_t> previous,compiled;
    Routes::Capture(previous);
    CCINIClass localPlan;
    CHECK(localPlan.Put_String("P5Data","1","P5CUSTOM"));
    CHECK(localPlan.Put_String("AITechRoutes","1","P5LEGACY"));
    GameExtensions::AIIni::Layers view(&localPlan);
    probe->pulse(52001,0,nullptr);
    Routes::Configure(view);
    CHECK(Routes::Key("P5CUSTOM")==1 && !Routes::Key("P5LEGACY"));
    Routes::Capture(compiled);
    const YR_PlanItemV1 group{1,2,3,4096,256,0,nullptr};
    CHECK(Pipe::Ask(Pipe::Get(),YR_PLAN_RALLY,&group,1,0,2,-1)==1);
    probe->pulse(52002,0,nullptr);
    Routes::Configure(view);
    CHECK(!Routes::Key("P5CUSTOM") && Routes::Key("P5LEGACY")>0);
    CHECK(Pipe::Ask(Pipe::Get(),YR_PLAN_RALLY,&group,1,0,2,-1)==-1);
    CHECK(Routes::Restore(compiled) && Routes::Key("P5CUSTOM")==1);
    CHECK(Routes::Restore(previous));
    probe->pulse(0,0,nullptr);
    std::puts("B2 pipeline custom registry, transaction fallback, restore and rally OK");
}
