// SPDX-License-Identifier: GPL-3.0-or-later
// Included by ecs_world_check.cpp. Keep the independent reference path
// equivalent to the original controller-by-controller point projection.
int CheckAssaultRoutes()
{
    namespace R=YR::ECS::AssaultRoutes;
    using Batch=R::Batch;
    CHECK(Batch::Fits(64,256) && !Batch::Fits(65,256) && !Batch::Fits(64,257));
    CHECK(!Batch::Fits(1,32) && !Batch::Fits(12,0) && !Batch::Fits(-1,1));
    int cursor=14;
    CHECK(R::Next(cursor,5)==4 && cursor==0);
    CHECK(R::Next(cursor,5)==0 && cursor==1);
    cursor=-1;
    CHECK(R::Next(cursor,3)==0 && cursor==1);
    CHECK(R::Next(cursor,0)==-1 && cursor==1);
    const R::Segment path({0,0},{{30,0},11});
    CHECK(!path.Crosses({{15,0},11,10})); // do not avoid the objective itself
    CHECK(!path.Crosses({{10,5},3,5}) && path.Crosses({{10,4},3,5}));
    CHECK(!path.Crosses({{-5,0},3,5}) && path.Crosses({{-4,0},3,5}));
    CHECK(!path.Crosses({{35,0},3,5}) && path.Crosses({{34,0},3,5}));
    const R::Segment stationary({2,5},{{2,5},5});
    CHECK(stationary.Crosses({{2,5},1,1}) && !stationary.Crosses({{2,5},1,0}));
    R::Choice best;
    best.Consider(9,false,false,0);
    best.Consider(4,false,true,400);
    best.Consider(2,false,true,400);
    CHECK(best.index==4);
    best.Consider(1,true,true,1000);
    best.Consider(0,true,false,1000);
    CHECK(best.index==1);

    YR::ECS::WorkTotals work{};
    Batch batch;
    batch.origin={1280,4096};
    batch.sites=Batch::MaxGoals;
    const auto reference=[&](unsigned i) {
        const auto from=batch.origin;
        const auto to=batch.goals[i].point;
        const double dx=double(to.x)-from.x,dy=double(to.y)-from.y,len=dx*dx+dy*dy;
        for (unsigned k=0;k<batch.threats;++k) {
            const auto& f=batch.fields[k];
            if (f.id==batch.goals[i].id || f.range<=0) continue;
            const auto at=f.point;
            const double t=len>0 ? (std::clamp)(((at.x-from.x)*dx+(at.y-from.y)*dy)/len,0.,1.) : 0.;
            const double x=from.x+t*dx-at.x,y=from.y+t*dy-at.y;
            if (x*x+y*y<double(f.range)*f.range) return true;
        }
        return false;
    };
    for (unsigned i=0;i<batch.sites;++i) {
        batch.goals[i]={{int(i)*1471,1360+int(i*1813%5000)},int(i)+1};
        batch.blocked[i]=1;
    }
    batch.Evaluate(&work);
    CHECK(!work.batches && !batch.Blocked(0)); // no threats, ignore stale scratch
    for (unsigned k=0;k<Batch::MaxFields;++k)
        batch.fields[k]={{int(k*179%80000),1000+int(k*621%6200)},int(k)+1,5+int(k%53)};
    batch.threats=16;
    batch.Evaluate(&work);
    CHECK(!work.batches); // 1,024 pairs stay on the submitting thread
    for (unsigned i=0;i<batch.sites;++i) CHECK(batch.Blocked(i)==reference(i));

    batch.threats=Batch::MaxFields;
    batch.Evaluate(&work);
    CHECK(work.batches==1 && work.items==batch.sites);
    if (!YR::Workers::SimulationLimit()) CHECK(!work.submissions && !work.offloaded);
    unsigned blocked=0;
    for (unsigned i=0;i<batch.sites;++i) {
        CHECK(batch.Blocked(i)==reference(i));
        if (batch.Blocked(i)) ++blocked;
        batch.blocked[i]=!batch.blocked[i];
    }
    CHECK(blocked && blocked<batch.sites);
    // Different completion order cannot affect a sibling or a tied choice.
    batch.Compute(33,batch.sites);
    batch.Compute(7,33);
    batch.Compute(0,7);
    for (unsigned i=0;i<batch.sites;++i) CHECK(batch.Blocked(i)==reference(i));
    return 0;
}
