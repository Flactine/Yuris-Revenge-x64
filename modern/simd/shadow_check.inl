// SPDX-License-Identifier: GPL-3.0-or-later
void CheckSchedule()
{
    using namespace YR::Display;
    SunLight sun;
    sun.shadows=sun.automatic=true;
    sun.SetSpeed(24);
    sun.SetTime(1435);
    sun.Begin(0);
    ShadowSchedule plan;
    for (int i=0;i<=25;++i) {
        sun.Update(i);
        plan.Begin(sun);
        CHECK(plan.clock==(i<13 ? 1435 : i<25 ? 0 : 5));
        CHECK(plan.next==(i<13 ? 0 : i<25 ? 5 : 10));
        CHECK(plan.facade==(i>1 && i!=13 && i!=25));
        CHECK(plan.pose==plan.facade);
        plan.pose=false;
        plan.Begin(sun);
        CHECK(!plan.pose);
    }
    sun.Update(27); plan.Begin(sun);
    CHECK(!plan.facade && !plan.pose);
    sun.Update(-1); plan.Begin(sun);
    CHECK(!plan.facade && !plan.pose);
    sun.automatic=false;
    sun.Update(0); plan.Begin(sun);
    CHECK(!plan.facade && !plan.pose);
    sun.automatic=true;
    sun.shadows=false;
    sun.Update(1); plan.Begin(sun);
    CHECK(!plan.facade && !plan.pose);
}

void CheckShadows(unsigned char* end, unsigned char* coverageEnd)
{
    using namespace YR::Display;
    const auto fn=raster.shadow;
    CHECK(fn);
    for (int w : {1,2,3,8,9,10,16,17,18,25,31,32,33,34,65,113,160,257,511,512,513,2048}) {
        for (int h : {1,2,7,17}) {
            const int n=w*h;
            auto* input=end-n;
            auto* coverage=coverageEnd-n;
            for (int i=0;i<n;++i) {
                input[i]=static_cast<unsigned char>(i*23+(i%19)*73);
                coverage[i]=(i%11==0) ? 0 : static_cast<unsigned char>(1+(i*17)%255);
            }
            BuildingProjection p;
            p.width=w; p.height=h;
            p.mask.assign(input,end);
            raster.shadow=nullptr;
            p.Feather();
            raster.shadow=fn;
            fn(input,w,h,nullptr);
            CHECK(std::equal(input,end,p.mask.begin()));
            if (w>512) continue;
            BuildingDepth field{-17,-5,w,h,coverage};
            FacadeLight reference, actual;
            FacadeNormals normals;
            normals.Prepare(field);
            for (int clock : {0,415,720,1435}) {
                raster.shadow=nullptr;
                reference.Bake(field,clock);
                raster.shadow=fn;
                actual.Bake(field,clock,0.45f,&normals);
                CHECK(actual.gain==reference.gain && actual.minutes==clock);
            }
            // Exercise both padding conventions against inaccessible end pages.
            for (int i=0;i<n;++i) if (!coverage[i]) input[i]=128;
            auto original=std::vector<unsigned char>(input,end);
            fn(input,w,h,coverage);
            for (int i=0;i<n;++i) {
                int sum=0;
                for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
                    const int u=i%w+x,v=i/w+y;
                    const int value=u<0 || u>=w || v<0 || v>=h ? 128 : original[v*w+u];
                    sum+=value*(x ? 1 : 2)*(y ? 1 : 2);
                }
                CHECK(input[i]==(coverage[i] ? (sum+8)/16 : 128));
            }
            normals.Prepare({});
            actual.Bake({},720,0.5f,&normals);
            CHECK(normals.index.empty() && actual.gain.empty());
        }
    }
}
