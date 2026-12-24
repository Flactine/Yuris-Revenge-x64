// SPDX-License-Identifier: GPL-3.0-or-later
{
    Trooper captive;
    captive.Class=&squad;
    captive.House=&player;
    captive.DriverKilled=true;
    const bool passive=country.IsMultiplayPassive;
    country.IsMultiplayPassive=false;
    auto transfer=[&](int choice,int flags,bool alive=true) {
        select(choice,flags);
        return GameExtensions::B3::TransferCaptive(launcher,captive,&source,primary,
                                                   [=] { return alive; });
    };
    CHECK(transfer(188,3) && captive.House==&player && captive.DriverKilled);
    CHECK(!transfer(188,1,false) && captive.House==&player);
    CHECK(transfer(188,0) && captive.House==&source && captive.DriverKilled);
    captive.House=&player;
    captive.retire=true;
    CHECK(transfer(188,1) && captive.DriverKilled);
    captive.retire=false;
    captive.House=&player;
    CHECK(transfer(188,1) && !captive.DriverKilled);
    captive.House=&player;
    CHECK(transfer(188,2) && captive.House==&source && !captive.DriverKilled);
    country.IsMultiplayPassive=true;
    captive.DriverKilled=true;
    captive.House=&player;
    CHECK(transfer(188,1) && captive.House==&source && captive.DriverKilled);
    country.IsMultiplayPassive=passive;
    const bool ignore=primary.AbductorIgnoreDriver;
    primary.AbductorIgnoreDriver=true;
    captive.House=&player;
    CHECK(transfer(188,4) && captive.House==&player);
    CHECK(transfer(0,0) && captive.House==&player);
    primary.AbductorIgnoreDriver=ignore;

    const bool oldValue=wh.PreventScatter, oldExplicit=wh.PreventScatterExplicit;
    wh.PreventScatterExplicit=false;
    wh.PreventScatter=false;
    select(414,1);
    CHECK(B::PreventScatter(launcher,&wh));
    CHECK(!B::PreventScatter(launcher,nullptr));
    wh.PreventScatterExplicit=true;
    CHECK(!B::PreventScatter(launcher,&wh));
    wh.PreventScatter=true;
    select(414,0);
    CHECK(B::PreventScatter(launcher,&wh));
    wh.PreventScatterExplicit=false;
    CHECK(!B::PreventScatter(launcher,&wh));
    select(414,2);
    CHECK(B::PreventScatter(launcher,&wh));
    select(0);
    CHECK(B::PreventScatter(launcher,&wh));
    wh.PreventScatter=oldValue;
    wh.PreventScatterExplicit=oldExplicit;
    std::puts("B3 F188 capture and D414 scatter defaults OK");
    static unsigned draws;
    const auto sample = []() -> double { return double(++draws) / 16.; };
    for (auto stage : {YR_B_INITIAL, YR_B_PATH}) {
        YR_BEventV1 flight{sizeof(flight)};
        flight.stage=stage;
        flight.kind=YR_B_PROJECTILE;
        flight.instance=44045;
        for (int request : {1,8,0,9,-1,-2,-3,-4,-5,-6}) {
            draws=0;
            select(44045,request);
            const auto reply=B::DecideTrajectory(flight,sample);
            if (request==1 || request==8) {
                CHECK(draws==unsigned(request) && reply.value==YR_B_MANAGED);
                CHECK(reply.vx==1./16. && reply.vy==request/16.);
            } else {
                CHECK(!reply.value && draws==unsigned(request<=-3));
            }
        }
        draws=0;
        select(44045,1);
        CHECK(!B::DecideTrajectory(flight,nullptr).value && draws==0);
    }
    select(0);
    std::puts("B3 INITIAL/PATH bounded samples OK");
}
