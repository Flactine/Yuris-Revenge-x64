// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckRadiationTurn()
{
    const auto frame = Frame;
    const auto count = RadSites.Count();
    const auto baseline=RadSiteClass::Sync_Word();
    const auto lights = LightSources.Count();
    const auto recalc = LightSourceClass::Recalc;
    const auto multiple = Rule->RadDurationMultiple;
    const auto levelDelay = Rule->RadLevelDelay, lightDelay = Rule->RadLightDelay;
    const auto lightFactor = Rule->RadLightFactor;
    const auto length = Map.Array.Length();
    constexpr int side = 4;
    std::array<CellClass*,side*side> old{};
    if (length < side*MAP_CELL_H) Map.Array.Resize(side*MAP_CELL_H);
    for (int y=0;y<side;++y) for (int x=0;x<side;++x) {
        auto& slot=Map.Array[x+y*MAP_CELL_H];
        if (x+y*MAP_CELL_H<length) old[x+y*side]=slot;
        slot=nullptr;
    }
    CellClass a,b;
    a.CellID=Cell(1,1);
    b.CellID=Cell(2,1);
    Map.Array[1+MAP_CELL_H]=&a;
    Map.Array[2+MAP_CELL_H]=&b;
    LightSourceClass::Recalc=false;
    auto same=[](double x,double y) { return std::abs(x-y)<1.e-9; };
    auto crc=[](const RadSiteClass& field) {
        CRCEngine value;
        field.Compute_CRC(value);
        return value();
    };
    {
        // Hold the frame steady, jump it, and replace a queued owner during
        // delivery. No visit to any non-due site or to the old address.
        RadSiteClass x,y,z;
        YR::ECS::RadiationSchedule schedule;
        for (auto* site: {&x,&y,&z}) schedule.Register(site);
        schedule.Set(&x,30,10,5);
        schedule.Set(&y,2,10,9);
        schedule.Set(&z,25,10,4);
        Check(schedule.Run(10,[](auto&,int){})==0 && schedule.Remaining(&y,-1)==1,
            "E11 field birth before pass counts one turn without advancing CDTimers");
        int order=0;
        int calls=schedule.Run(18,[&](auto& site,int left) {
            order=10*order+(&site==&x ? 1 : &site==&y ? 2 : 3);
            if (&site==&z) {
                Check(left==23 && !schedule.Run(18,[](auto&,int){}),"E11 radiation pass rejects recursion");
                schedule.Remove(&x);
                schedule.Register(&x);
                schedule.Set(&x,7,18,0);
            }
            schedule.Remove(&site);
        });
        Check(calls==2 && order==32 && schedule.Remaining(&x,-1)==7 &&
            schedule.Run(19,[&](auto& site,int left) { order=left; schedule.Remove(&site); })==1 && order==6,
            "E11 lifetime and overdue frame edges merge in reverse order and discard replaced work");
    }

    {
        RadSiteClass a1,b1;
        YR::ECS::RadiationSchedule one,two;
        one.Register(&a1); one.Register(&b1);
        one.Set(&a1,7,10,-1,17);
        one.Set(&b1,6,10,-1,42);
        const auto original=one.Sample();
        one.Run(10,[](auto&,int){});
        two.Register(&b1); two.Register(&a1);
        two.Set(&b1,5,10,-1,42);
        two.Set(&a1,6,10,-1,17);
        Check(original!=one.Sample() && one.Sample()==two.Sample(),
            "E12 radiation summary uses remaining lifetime, independent of registration order or prior passes");
        two.Set(&a1,5,10,-1,17);
        two.Set(&b1,6,10,-1,42);
        Check(one.Sample()!=two.Sample(),"E12 exchanging lifetimes between different fields affects sync");
        two.Remove(&a1);
        two.Suspend(&b1);
        two.Suspend(&b1);
        Check(!two.Sample(),"E12 repeated cancellation leaves no residual sync contribution");
    }
    Frame=100;
    Rule->RadDurationMultiple=1;
    Rule->RadLevelDelay=2;
    Rule->RadLightDelay=3;
    Rule->RadLightFactor=10;
    BulletClass shot;
    shot.ApplyRadiationToCell(a.CellID,1,8);
    shot.ApplyRadiationToCell(b.CellID,1,6);
    auto* primary=a.Get_Rad_Site();
    auto* secondary=b.Get_Rad_Site();
    const auto nearA=secondary->GetRadLevelAt(a.CellID);
    const auto nearB=primary->GetRadLevelAt(b.CellID);
    Check(nearA>0.0 && nearB>0.0 && same(a.RadLevel,8.+nearA) && same(b.RadLevel,6.+nearB),
        "E11 native bullet creates two overlapping footprints");
    shot.ApplyRadiationToCell(a.CellID,0,2);
    Check(primary==a.Get_Rad_Site() && primary->GetSpread()==1 && primary->GetRadLevel()==10 &&
        same(a.RadLevel,10.+nearA) && same(b.RadLevel,6.+primary->GetRadLevelAt(b.CellID)),
        "E11 same-frame refresh preserves original spread and the neighbour's full contribution");
    const auto birth=crc(*primary);
    Frame=101;
    const auto beforeIdle=SampleEffectSync();
    Check(!RadSiteClass::Update_All() && primary->RadTimeLeft==9 && primary->GetRadLevel()==9 &&
        primary->RemainingSteps==5 && same(a.RadLevel,10.+nearA) && birth!=crc(*primary),
        "E11 on-demand strength and CRC move on an idle pass while the tile dose holds");
    Check(SampleEffectSync()!=beforeIdle,"E12 live engine CRC sees a dose lifetime step without an active decay");
    Frame=102;
    Check(RadSiteClass::Update_All()==2 && primary->RemainingSteps==4 &&
        same(a.RadLevel,8.+nearA*2./3.) && primary->LightSource->Intensity==100,
        "E11 native level edge does not also attenuate the light");
    Frame=103;
    Check(RadSiteClass::Update_All()==2 && primary->RadTimeLeft==7 &&
        primary->RemainingSteps==4 && primary->LightSource->Intensity==67,
        "E11 independent light edge uses the same remaining turn as the query");
    delete secondary;
    Check(same(a.RadLevel,8.) && !b.Get_Rad_Site(),"E11 removing a neighbouring site debits just its remaining steps");
    const auto stored=crc(*primary);
    const auto storedWord=RadSiteClass::Sync_Word();
    const auto doseA=a.RadLevel, doseB=b.RadLevel;
    const auto lightID=reinterpret_cast<SwizzleID>(primary->LightSource);
    StreamFixture fieldImage,lightImage;
    Check(SUCCEEDED(primary->Save(&fieldImage,FALSE)) && SUCCEEDED(primary->LightSource->Save(&lightImage,FALSE)),
        "E11 field saves materialized remaining turns and both native clocks");
    delete primary;
    Check(!a.Get_Rad_Site() && same(a.RadLevel,0.) && same(b.RadLevel,0.) &&
        LightSources.Count()==lights && !RadSiteClass::Update_All(),"E11 deleting a field cancels both deadlines and its light");
    for (int mode: {0,1,2}) {
        SwizzleLoadScope scope;
        auto* restored=new RadSiteClass();
        auto* lamp=new LightSourceClass();
        // Independent tile images already carry this dose before fixups.
        a.RadLevel=doseA;
        b.RadLevel=doseB;
        a.Set_Rad_Site(mode==1 ? nullptr : restored);
        Check(SUCCEEDED(fieldImage.Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(restored->Load(&fieldImage)) &&
            !restored->LightSource && !RadSiteClass::Update_All(),
            "E11 field restore stays outside both queues while light references are pending");
        if (mode==0) {
            Check(SUCCEEDED(Swizzler.Announce(lightID,lamp,RTTI_UNIT)),
                "E11 stage matching token with the wrong type");
        } else {
            Check(SUCCEEDED(lightImage.Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(lamp->Load(&lightImage)),
                "E11 restore independent radiation light");
        }
        const auto result=Swizzler.ResolveChecked(ObjectLinks::ValidateLoadedOwners);
        if (mode!=2) {
            Check(RadSiteClass::Sync_Word()==baseline,"E12 rejected dose cannot join the live synchronization sample");
            Check(FAILED(result) && !restored->LightSource && !RadSiteClass::Update_All(),
                "E11 wrong light or mismatched center rejects the batch without publishing work");
            a.Set_Rad_Site(nullptr);
            delete restored;
            delete lamp;
            continue;
        }
        Check(SUCCEEDED(result) && restored->LightSource==lamp && restored->BaseCell==a.CellID &&
            restored->RadLevelTimer.Value()==1 && restored->RadLightTimer.Value()==3 &&
            restored->RadTimeLeft==7 && restored->RemainingSteps==4 && crc(*restored)==stored &&
            same(a.RadLevel,doseA) && same(b.RadLevel,doseB),"E11 field restore resumes both phases without adding the dose twice");
        Check(RadSiteClass::Sync_Word()==storedWord,"E12 dose sync survives pointer relocation and a new clock origin");
        Frame=104;
        Check(RadSiteClass::Update_All()==1 && restored->RadTimeLeft==6 &&
            restored->RemainingSteps==3 && same(a.RadLevel,6.),"E11 first post-load edge only pays one original step");
        const auto beforeLight=RadSiteClass::Sync_Word();
        delete lamp;
        Check(beforeLight==RadSiteClass::Sync_Word(),"E12 independent retirement of a local light leaves dose sync unchanged");
        Check(!restored->LightSource && restored->RadTimeLeft==6,"E11 independent light retirement leaves radiation active");
        Frame=105;
        Check(!RadSiteClass::Update_All() && restored->RadTimeLeft==5,"E11 light removal keeps the lifetime clock");
        restored->Add(3);
        Check(restored->LightSource && restored->GetRadLevel()==8 && same(a.RadLevel,8.),
            "E11 partially decayed field refresh uses live strength and cancels old clocks");
        restored->SetRadLevel(3);
        restored->Activate();
        Check(restored->GetRadLevel()==3 && same(a.RadLevel,3.),
            "E11 replacing a live field removes the old strength before recomputing its footprint");
        delete restored;
    }
    Rule->RadLevelDelay=12;
    Rule->RadLightDelay=18;
    shot.ApplyRadiationToCell(a.CellID,1,1);
    Check(a.RadLevel>0. && RadSiteClass::Update_All()==1 && !a.Get_Rad_Site() && same(a.RadLevel,0.) &&
        same(b.RadLevel,0.),"E11 shorter-than-delay radiation retires its whole footprint on the first turn");
    Rule->RadLevelDelay=Rule->RadLightDelay=0;
    shot.ApplyRadiationToCell(a.CellID,0,2);
    ++Frame;
    Check(RadSiteClass::Update_All()==1 && same(a.RadLevel,1.),"E11 coincident minimum delays deliver a single turn");
    ++Frame;
    Check(RadSiteClass::Update_All()==1 && !a.Get_Rad_Site() && same(a.RadLevel,0.),"E11 expiry and last tick never double debit");
    Rule->RadDurationMultiple=0;
    shot.ApplyRadiationToCell(b.CellID,1,2);
    b.Get_Rad_Site()->Add(3);
    Check(RadSiteClass::Update_All()==1 && !b.Get_Rad_Site() && same(b.RadLevel,0.),
        "E11 zero-duration refresh cannot divide by zero or leave permanent damage");
    Rule->RadDurationMultiple=INT_MAX;
    Rule->RadLevelDelay=Rule->RadLightDelay=INT_MAX;
    shot.ApplyRadiationToCell(a.CellID,0,INT_MAX);
    Check(a.Get_Rad_Site()->GetRadLevel()==INT_MAX && !RadSiteClass::Update_All() &&
        a.Get_Rad_Site()->GetRadLevel()==INT_MAX-1,"E11 duration and strength multiplication cannot wrap");
    delete a.Get_Rad_Site();
    Check(!RadSiteClass::Update_All() && RadSites.Count()==count && LightSources.Count()==lights,
        "E11 radiation, typed owners and deadlines balance after expiry, restore and rejection");

    Check(RadSiteClass::Sync_Word()==baseline,"E12 all native radiation lifetimes retire their sync contribution");
    for (int y=0;y<side;++y) for (int x=0;x<side;++x)
        Map.Array[x+y*MAP_CELL_H]=old[x+y*side];
    Map.Array.Resize(length);
    LightSourceClass::Recalc=recalc;
    Rule->RadDurationMultiple=multiple;
    Rule->RadLevelDelay=levelDelay;
    Rule->RadLightDelay=lightDelay;
    Rule->RadLightFactor=lightFactor;
    Frame=frame;
}
