// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/yard_ui.h"
#include "game/extensions/extension_ui.h"
#include "bsurface.h"
#include "building.h"
#include "taction.h"
#include "side.h"
#include "session.h"
#include "game/zoom_command.h"
#include "game/extensions/control_session.h"
#include "game/extensions/loose_asset_index.h"
#include "game/extensions/loose_assets.h"
#include "game/extensions/cone_geometry.h"
#include "game/extensions/terrain_layers.h"
#include "game/extensions/site_values.h"
#include "game/extensions/upgrade_work.h"
#include "game/extensions/shields.h"
#include "game/extensions/observer_sight.h"
#include "lightstorm.h"
#include "game/extensions/environment_runtime.h"
#include "game/extensions/archive_file.h"
#include "game/extensions/archive_asset_kind.h"
#include "game/extensions/formation_tint.h"
#include "game/extensions/formation_pose.h"
#include "game/extensions/sea_coverage.h"
#include "game/extensions/heading.h"
#include "game/extensions/heading_guide.h"
#include "game/extensions/flight_path.h"
#include "game/extensions/air_intercept.h"
#include "game/extensions/transport_geometry.h"
#include "game/extensions/garrison_runtime.h"
#include "game/extensions/sling_index.h"
#include "game/extensions/deployment_selection.h"
#include "game/extensions/unit_runtime.h"
#include "event.h"
#include "game/extensions/rules_session.h"

static void CheckHeadingGuide()
{
    namespace Art=GameExtensions::Heading::GuideArt;
    const auto& s=Art::DefaultStyle;
    auto broken=s;
    broken.pulse_ms=0;
    auto shortStyle=s;
    --shortStyle.struct_size;
    Verify(Art::Valid(s) && !Art::Valid(broken) && !Art::Valid(shortStyle),
        "heading rejects truncated or zero-duration styles");
    Verify(Art::Arrow(s,0,0)==0x869df8ebu && Art::Arrow(s,200,0)==0xe09df8ebu &&
        Art::Arrow(s,200,1)==s.arrow_argb && Art::Arrow(s,600,1)==0xe09df8ebu &&
        Art::Arrow(s,1000,2)==0xe09df8ebu && Art::Arrow(s,1400,3)==0xe09df8ebu,
        "heading pulses from the anchor every 400 ms and repeats every three arrows");
    const Coord origin(128,128,0);
    auto pattern=[&](int cells,double scale,int expected,int expectedTip) {
        int rails=0,wings=0;
        double tip=0;
        Art::Pattern(origin,Coord(128+cells*CELL_LEPTON,128,0),scale,s,200,
            [&](const Art::Polygon& p,uint32_t ink){
                if (ink==s.rail_argb) ++rails;
                else if (!wings++) tip=p.v[0].x;
            });
        // Projection uses integer world coordinates even for fractional pitches.
        return rails==(cells ? 2 : 0) && wings==2*expected && std::lround(tip)==expectedTip;
    };
    Verify(pattern(0,2,0,0) && pattern(1,2,1,352) && pattern(5,2,1,1248) &&
        pattern(15,2,3,1248) && pattern(15,1,6,688),
        "heading short drags fit the gap and scale two keeps the first chevron fixed");
    struct Grid {
        CellClass left,right;
        Grid() {
            left.CellID=Cell(0,0); right.CellID=Cell(1,0);
            left.Height=right.Height=0;
            left.IsUnderBridge=right.IsUnderBridge=false;
        }
        const CellClass* Find(int x,int y) const {
            return y || unsigned(x)>1 ? nullptr : x ? &right : &left;
        }
        bool Playable(const CellClass&) const { return true; }
        Point2D Project(const Coord& pos) const { return {pos.X/4,pos.Y/4}; }
    } grid;
    grid.right.Height=2;
    Verify(Art::Subdivide(grid,grid.left) && Art::HeightAt(grid,grid.left,256,128,true)==LEVEL_LEPTON_H &&
        Art::HeightAt(grid,grid.right,256,128,true)==LEVEL_LEPTON_H,
        "heading both sides of a cliff meet at the same interpolated height");
    grid.right.IsUnderBridge=true;
    Verify(!Art::Subdivide(grid,grid.left) && Art::HeightAt(grid,grid.left,256,128,true)==0 &&
        Art::HeightAt(grid,grid.right,256,128,true)==2*LEVEL_LEPTON_H+BRIDGE_LEPTON_HEIGHT,
        "heading bridge height stays independent of adjacent ground");
    grid.right.IsUnderBridge=false;
    grid.right.Height=1;
    grid.left.Ramp=decltype(grid.left.Ramp)(1);
    Verify(Art::HeightAt(grid,grid.left,256,128,true)==grid.left.Get_Height(Point2D(255,128)) &&
        Art::HeightAt(grid,grid.left,129,128,true)==grid.left.Get_Height(Point2D(129,128)),
        "heading samples native continuous ramps without wrapping the far edge");
    Art::Canvas canvas;
    canvas.Begin(88,59);
    Art::Pattern(origin,Coord(384,128,0),2,s,200,
        [&](const Art::Polygon& p,uint32_t ink){Art::Terrain(canvas,grid,p,ink);});
    canvas.Anchor({32,32});
    std::array<uint32_t,88*59> image{};
    bool clip=true,rail=false,wing=false;
    canvas.Paint([&](int x,int y,int w,int h,const uint32_t* pixels){
        if (x<0 || y<0 || x+w>88 || y+h>59) {clip=false;return;}
        for (int i=0;i<h;++i) for (int j=0;j<w;++j) {
            const auto ink=pixels[i*w+j];
            image[(y+i)*88+x+j]=ink;
            rail|=ink==s.rail_argb;
            wing|=ink==Art::Arrow(s,200,0);
        }
    });
    Verify(clip && rail && wing && image[27*88+32]==0xff60ffe7u && !image[32*88+32],
        "heading clipped raster contains both translucent layers and a hollow diamond");
    canvas.Begin(16,16);
    Verify(canvas.Empty(),"heading clears the previous footprint on resize");
}

static void CheckControlAndResources(HouseClass& player)
{
    using namespace GameExtensions;
#include "environment_check.inc"
    {
        UpgradeWork::Work order{1,4,0,101,0,3,90,1,2};
        Verify(order.Valid() && order.Due()==33,"independent upgrade first charge");
        order.elapsed=1; order.paid=33;
        Verify(order.Valid() && order.Due()==34,"saved upgrade keeps rounding remainder");
        order.elapsed=2; order.paid=67;
        Verify(order.Valid() && order.Due()==34,"upgrade exact final charge");
        order.paid=68;
        Verify(!order.Valid() && UpgradeWork::fresh.Valid(),"invalid payment rejected");
        order={1,4,0,INT_MAX,0,INT_MAX,0,0,0};
        Verify(order.Due()==1,"upgrade installments avoid integer overflow");
    }
    Verify(SiteValues::PlacementWait(0,700,0)==LLONG_MAX &&
        SiteValues::PlacementWait(600,609,10)==1 && SiteValues::PlacementWait(600,610,10)==0,
        "AI placement timeout can be disabled and expires on its deadline");
    {
        IStream* fog=nullptr;
        Verify(CreateStreamOnHGlobal(nullptr,TRUE,&fog)==S_OK,"observer stream available");
        if (fog) {
            const uint32_t count=MAP_CELL_TOTAL;
            std::vector<ObserverCards::Sight> tiles(count);
            tiles[50].coverage=3;
            tiles[51].coverage=1;
            const uint32_t fade[]={1,8,51};
            ULONG wrote{};
            auto rewind=[&] { fog->Seek(LARGE_INTEGER{},STREAM_SEEK_SET,nullptr); };
            fog->Write(&count,sizeof count,&wrote);
            fog->Write(tiles.data(),count*sizeof(tiles[0]),&wrote);
            rewind();
            Verify(FAILED(ObserverCards::Load(fog,31)),"truncated observer fade metadata rejected");
            fog->Seek(LARGE_INTEGER{},STREAM_SEEK_END,nullptr);
            fog->Write(fade,sizeof fade,&wrote);
            rewind();
            Verify(SUCCEEDED(ObserverCards::Load(fog,31)),"overlap and delayed grey staged for restoration");
            rewind();
            Verify(FAILED(ObserverCards::Load(fog,32)),"invalid observer slot clears staged state");
            rewind();
            Verify(SUCCEEDED(ObserverCards::Save(fog,-1)),"empty observer view saves");
            rewind();
            Verify(SUCCEEDED(ObserverCards::Load(fog,31)),"empty observer view clears slot");
            fog->Release();
        }
        ObserverCards::Sight sight{};
        Verify(sight.Shade(true)==2 && !sight.Change(true),"unknown tiles ignore unmatched sight removal");
        Verify(sight.Change(false) && !sight.Change(false) && !sight.Change(true) &&
            sight.Shade(true)==0,"overlapping sources retain visibility");
        Verify(sight.Change(true) && sight.Shade(true)==1 && sight.Shade(false)==0 &&
            !sight.Change(true),"revealed ground survives final sight removal");
        ObserverCards::SharedSight shared{};
        const uint32_t high=1u<<31;
        shared.Change(high,false);
        Verify(shared.Shade(high,true)==0 && shared.Shade(1,true)==2,
            "observer last house visibility never leaks to a different viewer");
        shared.Change(high,true);
        Verify(shared.Shade(high,true)==1 && shared.Shade(0,true)==2,
            "observer switching to no allies removes the old explored mask");
        shared.Change(2,false);
        shared.Change(4,false);
        shared.Change(2,true);
        Verify(shared.Shade(1,true)==2 && shared.Shade(2,true)==1 && shared.Shade(6,true)==0,
            "allied sight uses current relations without changing individual history");
    }
    {
        // Same ShieldClass used by TechnoClass and the live provider fixture.
        Shield::ShieldTypeClass policy{100,15,40,3,8};
        Shield::ShieldClass s;
        s.Initialize(30);
        const int saved=Frame;
        Frame=11;
        int shown=0;
        auto hit=[&](int raw,int adjusted,double versus,double absorb=1.,double pass=0.,double hullVersus=1.) {
            return s.ReceiveDamage(&policy,raw,adjusted,absorb,pass,1.,versus,hullVersus,INT_MIN,INT_MAX,shown);
        };
        Verify(hit(38,38,1.)==8 && !s.HP,"broken shield passes excess");
        Frame=18;
        s.RespawnShield(&policy);
        Verify(!s.HP && s.Deadline()==19,"shield stays broken before deadline");
        Frame=19;
        s.RespawnShield(&policy);
        s.SelfHealing(&policy);
        Verify(s.HP==40 && s.Deadline()==22,"shield respawn schedules self healing");
        Frame=22;
        s.SelfHealing(&policy);
        Verify(s.HP==55 && s.Deadline()==25,"shield healing increments once");
        policy.AbsorbOverDamage=true;
        Verify(hit(100,100,1.,.75,.25)==25 && !s.HP,"overflow discarded, bypass preserved");
        policy.AbsorbOverDamage=false;
        s.Initialize(30);
        Verify(hit(100,50,.5)==40 && s.HP==0,"overflow returns to hull armor units");
        s.Initialize(30);
        Verify(!hit(100,0,0.) && s.HP==30,"shield armor immunity suppresses direct damage");
        Verify(!hit(20,20,1.,1.,0.,0.) && s.HP==10,"hull immunity does not prevent shield damage");
        // 314a8b2 ShieldClass::ReceiveDamage, negative shield hit at full HP.
        // The sign of raw damage times the hull versus decides the remainder.
        s.Initialize(100);
        Verify(hit(20,-20,-1.,1.,0.,0.)==20 && s.HP==100 && !hit(20,-20,-1.) && s.HP==100,
            "full shield distinguishes immune and vulnerable hulls on an inverted hit");
        Frame=saved;
    }
    {
        namespace Lift=GameExtensions::Transport;
        int dyingPayload=7;
        Verify(!Lift::ClaimPayloadDeath(8,dyingPayload) && dyingPayload==7 &&
            Lift::ClaimPayloadDeath(7,dyingPayload) && dyingPayload==-1 &&
            !Lift::ClaimPayloadDeath(7,dyingPayload),
            "payload death claims only its own link once before native death effects");
        Verify(Lift::ValidLiftReferences(3,-1,-1) && Lift::ValidLiftReferences(3,7,-1) &&
            Lift::ValidLiftReferences(3,-1,7) && !Lift::ValidLiftReferences(3,7,8) &&
            !Lift::ValidLiftReferences(3,-2,-1) && !Lift::ValidLiftReferences(3,-1,-2) &&
            !Lift::ValidLiftReferences(3,3,-1) && !Lift::ValidLiftReferences(3,-1,3),
            "load accepts idle or one lift link but rejects self and malformed references");
        Verify(Lift::PayloadDamageBlocked(100,-1,1) &&
            Lift::PayloadDamageBlocked(100,1,0) &&
            !Lift::PayloadDamageBlocked(100,0,1) &&
            !Lift::PayloadDamageBlocked(100,-1,-1) &&
            !Lift::PayloadDamageBlocked(-100,1,1) &&
            !Lift::PayloadDamageBlocked(0,1,1),
            "payload immunity blocks positive hits only; repair and explicit no survive");
        Verify(Lift::PayloadFlag(-1,1) && !Lift::PayloadFlag(-1,-1) &&
            !Lift::PayloadFlag(0,1) && Lift::PayloadFlag(1,0),
            "payload explicit yes/no overrides carrier; absent defaults disabled");
        Verify(!Lift::CabinRules(true,true) && Lift::CabinRules(true,false) &&
            !Lift::CabinRules(false,false),
            "external payload excludes cabin modifiers without changing passengers");
        Verify(Lift::ExternalPayload(7,7,true,true,true) &&
            !Lift::ExternalPayload(7,-1,true,true,true) &&
            !Lift::ExternalPayload(8,7,true,true,true) &&
            !Lift::ExternalPayload(-1,-1,true,true,true) &&
            !Lift::ExternalPayload(7,7,false,true,true) &&
            !Lift::ExternalPayload(7,7,true,false,true) &&
            !Lift::ExternalPayload(7,7,true,true,false),
            "payload identity survives reference restore but not release, replacement or disabled rules");
        int forward=1,lateral=2,height=3;
        Verify(!Lift::ParseFLH("9,,5",forward,lateral,height) &&
            !Lift::ParseFLH("1,2,3,4",forward,lateral,height) &&
            !Lift::ParseFLH("999999999999,0,1",forward,lateral,height) &&
            forward==1 && lateral==2 && height==3 &&
            Lift::ParseFLH(" -80, 4, +25 ",forward,lateral,height) &&
            forward==-80 && lateral==4 && height==25,"sling FLH commits only complete triples");
        int x=-1,y=-1,probes=0;
        const auto blocked=[&](int a,int b){++probes;return false;};
        constexpr int lastCell=MapLimits::Pitch-1;
        Verify(!Lift::PickRelease(lastCell,lastCell,blocked,x,y) && probes==16 && x==-1 && y==-1 &&
            !Lift::PickRelease(-1,7,blocked,x,y) && probes==16,"blocked edge release stays inside the grid");
        Verify(Lift::PickRelease(8,8,[](int a,int b){return b==7 || a==9;},x,y) &&
            x==8 && y==7,"release prefers adjacent cardinal cells with stable ties");
        Verify(Lift::CanSucceed(63,false,false) && !Lift::CanSucceed(-1,false,false) &&
            !Lift::CanSucceed(Lift::InitialRider|2,false,false) && !Lift::CanSucceed(1,true,false) &&
            !Lift::CanSucceed(1,false,true),"squad succession excludes initial riders, missing and transported members");
        Verify(Lift::MayCommand(0,1,true,1) && !Lift::MayCommand(0,1,true,0) &&
            !Lift::MayCommand(0,1,false,1) && Lift::CellTarget(0,0,512)==-1 &&
            Lift::CellTarget(511,511,512)==-262144,"mixed garrison limits orders by occupant owner and preserves edge cells");
        Verify(Heading::Tint565(0,0xffff,true,true)==0x03e0 &&
            Heading::Tint565(0,0xffff,false,true)==0x7800 && Heading::Tint565(0xffff,0,true,false)==0x7bef,
            "formation preview shades occupied and available cells separately");
        {
            Lift::SlingIndex index;
            const int carrier=Lift::SlingBin(256,256),sling=Lift::SlingBin(32768,256);
            index.Set(7,sling); index.Set(8,sling); index.Set(7,sling);
            Verify(carrier!=sling && index.At(carrier).empty() && index.At(sling).size()==2,
                "far horizontal sling is indexed at the payload rather than the missed carrier, without duplicates");
            index.Set(7,carrier); index.Erase(8); index.Erase(8);
            Verify(index.At(sling).empty() && index.At(carrier).size()==1 && index.At(carrier)[0]==7,
                "moving a sling repairs swapped reverse slots and expiry is idempotent");
            index.Erase(7); index.Set(7,sling);
            Verify(index.At(carrier).empty() && index.At(sling).size()==1,
                "released carrier IDs can be reused without reviving the old sling bin");
            index.Clear(); index.Set(9,carrier);
            Verify(index.At(sling).empty() && index.At(carrier).size()==1 && index.At(carrier)[0]==9 &&
                Lift::SlingAxis(-32768)==0 && Lift::SlingAxis(INT_MAX)==31,
                "index clear and repopulation leave no stale payloads, including off-map offsets");
        }
        {
            constexpr auto minimum=offsetof(YR_UnitPolicyV1,dive);
            constexpr auto prior=offsetof(YR_UnitPolicyV1,plan);
            YR_UnitPolicyV1 source{},read{};
            source.struct_size=sizeof(source);
            source.deployment=[]() -> int32_t { return 45; };
            source.universal=[](const char*) -> int32_t { return 1; };
            source.plan=[](int32_t) -> int32_t { return YR_PLAN_MOVE; };
            Units::CopyLegacyPolicy(read,&source,sizeof(source)-1);
            Verify(read.struct_size==offsetof(YR_UnitPolicyV1,roster) && read.plan && !read.roster,
                "partial roster tail retains plan without dereferencing a truncated address");
            Units::CopyLegacyPolicy(read,&source,offsetof(YR_UnitPolicyV1,roster)-1);
            Verify(read.struct_size==prior && read.universal && !read.plan,
                "short registration retains universal without reading partial plan");
            source.struct_size=prior-1;
            Units::CopyLegacyPolicy(read,&source,sizeof(source));
            Verify(read.struct_size==minimum && read.deployment && !read.universal && !read.plan,
                "short advertised policy keeps only the original handoff prefix");
            Units::CopyLegacyPolicy(read,&source,minimum-1);
            Verify(!read.struct_size && !read.deployment,"undersized legacy policy clears its borrowed callbacks");
            Units::CopyLegacyPolicy(read,&source,minimum);
            Units::CopyLegacyPolicy(read,nullptr,0);
            Verify(!read.struct_size && !read.deployment,"missing legacy policy revokes the cached copy");
        }
        {
            EventClass move(0,TargetClass(),MISSION_MOVE,TargetClass(),TargetClass(Cell(3,5)),TargetClass());
            auto& prev=move.Data.MegaMission;
            prev.Whom.RTTI=RTTI_ABSTRACT;
            prev.Whom.ID=8;
            prev.IsPlanningEvent=1;
            auto next=prev;
            next.IsPlanningEvent=Units::PlanMove;
            const auto upgrade=[&] { return Units::UpgradeDeployMove(prev,next,MISSION_MOVE,RTTI_CELL); };
            prev.Follow=prev.Whom;
            Verify(!upgrade() && prev.IsPlanningEvent==1,"a live follow order cannot become a deployment");
            prev.Follow=prev.Destination;
            ++next.Whom.ID;
            Verify(!upgrade(),"same-cell plan cannot change a different recipient");
            --next.Whom.ID;
            ++next.Destination.ID;
            Verify(!upgrade(),"a later site needs its own node");
            --next.Destination.ID;
            prev.Target=prev.Destination;
            Verify(upgrade() && prev.IsPlanningEvent==Units::PlanMove && !prev.Follow.Is_Valid() &&
                !prev.Target.Is_Valid() && upgrade(),"same-cell ground click upgrades once without duplicate nodes");
            prev.IsPlanningEvent=2;
            Verify(!upgrade(),"a replayed waypoint is no longer editable");
        }
        namespace Pose=Heading::GhostPose;
        Verify(Pose::UseChargeArt(true,true,false) && !Pose::UseChargeArt(true,true,true) &&
            !Pose::UseChargeArt(true,false,false) && !Pose::UseChargeArt(false,true,false),
            "formation charge art requires native observations and original art, never target water or a substitute");
        Verify(Pose::UseUnloadArt(false,true,true) && !Pose::UseUnloadArt(true,true,true) &&
            !Pose::UseUnloadArt(false,false,true) && !Pose::UseUnloadArt(false,true,false),
            "formation deployed art needs an unloading class and cannot override charge art");
        Verify(Pose::UseNoSpawnArt(false,true,true,true) && !Pose::UseNoSpawnArt(true,true,true,true) &&
            !Pose::UseNoSpawnArt(false,false,true,true) && !Pose::UseNoSpawnArt(false,true,false,true) &&
            !Pose::UseNoSpawnArt(false,true,true,false),
            "formation empty-spawn art cannot override charge or substituted body and requires its own manager");
        Verify(Pose::StandingFrame(3,80,2,16,6)==86 &&
            Pose::StandingFrame(7,80,0,16,6)==58 && Pose::Frame(200,6,4)==224 &&
            Pose::Frame(INT_MAX,2,1)==-1 && Pose::Frame(0,-1,3)==-1,
            "formation uses ready or swim first frames and art standing strides without firing state");
        using YR::VehicleShape::BodyFacing;
        bool headings=true;
        for (int raw=0;raw<65536;++raw) {
            const auto heading=static_cast<std::int16_t>(raw);
            headings = headings && BodyFacing(heading,8)==(((raw+4096)/8192+1)%8) &&
                BodyFacing(heading,16)==(((raw+2048)/4096+2)%16) &&
                BodyFacing(heading,32)==(((raw+1024)/2048+4)%32);
        }
        Verify(headings && BodyFacing(-8192,64)==0 && BodyFacing(0,1)==0 &&
            BodyFacing(0,4)==0 && BodyFacing(0,12)==0 && BodyFacing(0,INT_MAX)==0 &&
            Pose::StandingFrame(BodyFacing(16384,32),0,1,480,14)==12 &&
            Pose::StandingFrame(BodyFacing(-16384,16),0,0,0,30)==420,
            "SHP vehicle banks preserve eight-way art and resolve every 16/32-way heading including wrap");
        Verify(Pose::TurretFrame(0,6,8)==52 && Pose::TurretFrame(31,6,8)==51 &&
            Pose::TurretFrame(0,6,32)==196 && Pose::TurretFrame(31,6,16)==99 &&
            Pose::TurretFrame(32,6,8)==-1 && Pose::TurretFrame(0,INT_MAX,8)==-1 &&
            !Pose::BarrelAhead(0) && Pose::BarrelAhead(1) && Pose::BarrelAhead(2) && !Pose::BarrelAhead(3),
             "formation turret frames wrap and barrel compositing follows native quadrants");
        Verify(Pose::BarrelPitch256(64)==64 && Pose::BarrelPitch256(128)==85 &&
            Pose::BarrelPitch256(0)==85 && Pose::BarrelPitch256(255)==1,
            "formation invisible barrel pitch follows native quarter turn compression");
        {
            Pose::CacheKey original{},changed{};
            int mesh=0,motion=0,table=0;
            changed.body={&mesh,&motion};
            Verify(!(original==changed),"formation alternate hull mesh and motion invalidate cache");
            original=changed; changed.body.motion=nullptr;
            Verify(!(original==changed),"formation HVA replacement invalidates unchanged VXL");
            original=changed; changed.barrel={&mesh,&motion};
            Verify(!(original==changed),"formation mixed barrel replacement invalidates cache");
            original=changed; changed.translation=&table;
            Verify(!(original==changed),"formation palette translation replacement invalidates cache");
            original=changed; changed.invisible=true;
            Verify(!(original==changed),"formation projectile change invalidates barrel pitch");
            original=changed; changed.flhX=80;
            Verify(!(original==changed),"formation weapon FLH change invalidates barrel pivot");
            original=changed; changed.flatDisguise=true;
            Verify(!(original==changed),"formation disguise reveal invalidates composite layers");
            original=changed; changed.swimming=true;
            Verify(!(original==changed),"formation water and bridge transitions invalidate infantry pose");
            original=changed; changed.auxiliary={&mesh,&motion};
            Verify(!(original==changed),"formation fixed barrel remains keyed in charger mode");
            original=changed; changed.articulated=true;
            Verify(!(original==changed),"formation fixed and articulated turret transitions invalidate pose");
            std::vector<uint32_t> layers(256*256);
            uint16_t pixels[3]{0,0xffff,0},coverage[3]{0,0xffff,0xffff};
            Pose::MergeShape(3,1,pixels,coverage,layers.data());
            const int first=128*256+127;
            Verify(layers[first]==Pose::CoveredPixel(0) && layers[first+1]==Pose::CoveredPixel(0xffff) &&
                !layers[first+2] && pixels[1]==0 && coverage[0]==0xffff,
                "formation consumes SHP once while preserving black white and transparency");
            layers[first]=Pose::CoveredPixel(7);
            layers[first+1]=Pose::CoveredPixel(7);
            pixels[1]=9; coverage[1]=9;
            Pose::MergeShape(3,1,pixels,coverage,layers.data());
            Verify(layers[first]==Pose::CoveredPixel(7) && layers[first+1]==Pose::CoveredPixel(9),
                "formation rear barrel covers hull but turret alone covers rear barrel");
            pixels[0]=11; coverage[0]=11;
            Pose::MergeShape(3,1,pixels,coverage,layers.data());
            Verify(layers[first]==Pose::CoveredPixel(11) && layers[first+1]==Pose::CoveredPixel(9) &&
                !layers[first+2],"formation consumed layers never restore hull over barrel or duplicate coverage");
        }
        {
            int lighting=0,depth=0;
            unsigned char normals[3]{1,7,19};
            const auto failedCapture=[&] {
                Pose::MaterialScope guard(lighting,depth,normals);
                normals[0]=99; normals[2]=0;
                Verify(lighting==1 && depth==1,"formation capture enables depth and lighting locally");
                return false;
            };
            Verify(!failedCapture() && !lighting && !depth && normals[0]==1 && normals[2]==19,
                "formation failed capture restores lighting depth and shared normal material");
            lighting=1;
            {
                Pose::MaterialScope outer(lighting,depth,normals);
                normals[1]=3;
                { Pose::MaterialScope inner(lighting,depth,normals); normals[1]=4; }
                Verify(normals[1]==3 && lighting && depth,"formation nested capture restores outer material");
            }
            Verify(lighting==1 && !depth && normals[1]==7,"formation preserves preexisting render flags");
        }
        namespace Flight=GameExtensions::FlightPath;
        {
            namespace Fight=GameExtensions::Intercept;
            Fight::Motion m{};
            YR_UnitFlightV1 settings{};
            settings.pass_frames=12;
            settings.pass_distance=2;
            const Fight::Point origin{1000,1000,400},here{1064,1000,400},target{1280,1000,400};
            m.Sample(origin);
            Verify(m.ApproachSpeed(here,target)==64 && !m.ApproachSpeed(here,origin) &&
                !m.ApproachSpeed(here,{1064,1300,400}),"interception only fires on a closing approach");
            const auto bounded=[](Fight::Point p){return p.X>=0 && p.X<=2100 && p.Y>=0 && p.Y<=1100;};
            m.StartPass(here,target,64,256,settings,bounded);
            Verify(m.Valid() && m.InPass() && m.Exit.X==2048 && bounded(m.TurnOut) && bounded(m.TurnIn),
                "interception uses speed times frames and chooses a valid turn at map edge");
            auto restored=m;
            restored.AdvancePass(restored.Exit);
            restored.AdvancePass(restored.TurnOut);
            restored.AdvancePass(restored.TurnIn);
            Verify(!restored.InPass() && restored.Valid(),"restored interception completes both turn legs");
            restored.LegFrames=Fight::Motion::LegTimeout;
            Verify(!restored.Valid(),"interception rejects an invalid persisted leg");
        }
        int exitX=-1,exitY=-1,exitCalls=0;
        Verify(GameExtensions::Garrison::ExitCell(0,0,3,2,[&](int x,int y) {
            ++exitCalls; return x==2 && y==2;
        },exitX,exitY) && exitX==2 && exitY==2 && exitCalls==4,
            "rectangular garrison keeps native exit order without probing outside map");
        exitX=exitY=-1;
        Verify(GameExtensions::Garrison::ExitCell(510,510,2,2,[](int x,int y) {
            return x==509 && y==511;
        },exitX,exitY) && exitX==509 && exitY==511,
            "edge garrison can evacuate through the left foundation side");
        exitX=exitY=-1;
        Verify(GameExtensions::Garrison::ExitCell(20,30,1,4,[](int x,int y){return x==19 && y==29;},exitX,exitY) &&
            exitX==19 && exitY==29,"garrison checks the northwest corner when other exits are blocked");
        exitX=exitY=-1;
        Verify(!GameExtensions::Garrison::ExitCell(20,30,1,4,[](int,int){return false;},exitX,exitY) &&
            exitX==-1 && exitY==-1,"blocked garrison does not manufacture an exit");
        Verify(Sea::PerWeaponNaval(true,0) && Sea::PerWeaponNaval(true,5) && Sea::PerWeaponNaval(true,7) &&
            !Sea::PerWeaponNaval(false,0) && !Sea::PerWeaponNaval(true,1) && !Sea::PerWeaponNaval(true,2) &&
            !Sea::PerWeaponNaval(true,3) && !Sea::PerWeaponNaval(true,4) && !Sea::PerWeaponNaval(true,6),
            "submerged extra weapons bypass only the primary-secondary policy modes");
        Verify(Flight::ArrowFrame(0,-1)==0 && Flight::ArrowFrame(1,0)==64 && Flight::ArrowFrame(0,1)==128 &&
            Flight::ArrowFrame(-1,0)==192 && Flight::ArrowFrame(-1,-1)==224,
            "dragged superweapon selects clockwise art from north");
        Verify(Flight::DockAttempt(true,false,false,1,3) && !Flight::DockAttempt(false,false,true,12,3) &&
            Flight::DockAttempt(false,true,true,12,3) && !Flight::DockAttempt(true,false,true,13,3) &&
            Flight::DockAttempt(true,false,true,27,3),"orbit return uses a staggered retry for unavailable airports");
        Verify(Flight::OrbitControl(false,false,false) && !Flight::OrbitControl(true,false,false) &&
            !Flight::OrbitControl(false,true,false) && !Flight::OrbitControl(false,false,true) &&
            !Flight::OrbitControl(true,true,true),
            "airport queue, selected dock and radio links each independently retain native approach control");
        int dx=100,dy=50;
        Verify(Flight::Vertex({100,100},dx,dy,[](int x,int y){return x<151 && y<=200;}) &&
            dx==50 && dy==25,"edge orbit clips along the chosen direction");
        std::vector<int> sonar(512*512);
        int touches=0;
        auto apply=[&](int x,int y,int64_t step){sonar[y*512+x]+=int(step); ++touches;};
        Sea::Coverage(0,0,3,apply,1);
        Sea::Coverage(1,0,3,apply,1);
        touches=0;
        Sea::Move(0,0,1,0,3,apply,1);
        Verify(touches==5 && sonar[0]==2 && sonar[4]==2 && sonar[3*512]==0,
            "sonar updates only changed edge cells with overlap");
        Sea::Coverage(1,0,3,apply,-1);
        Verify(sonar[0]==1 && sonar[4]==1,"removing one sensor preserves another");
        int tx=-1,ty=-1;
        Verify(Sea::FindSurface(0,0,tx,ty,[](int x,int y){return x+y>=2;},
            [](int x,int){return x==0;}) && tx==0 && ty==2,"surfacing avoids blocked rays and map edges");
        tx=ty=-1;
        Verify(!Sea::FindSurface(511,511,tx,ty,[](int,int){return false;},
            [](int,int){return false;}),"submarine never surfaces through a fully blocked corner");
        Flight::Point point{};
        bool correct=true;
        for (int x=-1;x<=1;++x) for (int y=-1;y<=1;++y) {
            if (!x && !y) continue;
            auto at=[&](int i) {return Flight::Point{30+x*i,30+y*i};};
            const auto expected=at(x && y ? 6 : 7);
            correct=correct && Flight::Next(at(0),at(12),at(5),at(2),2,point) &&
                point.x==expected.x && point.y==expected.y &&
                !Flight::Next(at(0),at(12),at(0),at(11),0,point);
        }
        Verify(correct && !Flight::Next({0,0},{0,0},{7,9},{0,0},0,point) &&
            Flight::Next({0,0},{30,40},{3,4},{0,0},5,point) && point.x==6 && point.y==8,
            "directed strafing projects in eight directions and stops short of exit");
        Verify(Flight::Next({10,10},{110,11},{60,50},{59,10},1,point) && point.x==61 && point.y==11 &&
            Flight::Next({110,11},{10,10},{60,50},{61,11},1,point) && point.x==59 && point.y==10 &&
            Flight::Next({10,10},{11,110},{50,60},{10,59},1,point) && point.x==11 && point.y==61,
            "directional shallow and steep routes project onto their original ray in both headings");
        Verify(Flight::Closest(500,500,false)==2 && Flight::Closest(500,500,true)==14 &&
            Flight::Radius(1280,100,1)==4101 && Flight::Radius(1280,100,16)==1280,
            "orbit starts near the aircraft and respects the available turn rate");
        const auto last=Flight::Formation({MAP_CELL_W-2,MAP_CELL_H-1},{MAP_CELL_W-1,MAP_CELL_H-1},255,256);
        Verify(last.x==MAP_CELL_W-1 && last.y==MAP_CELL_H-1 && Flight::Formation({12,4},{2,4},1,3).x==7 &&
            Flight::Formation({5,7},{8,7},4,6).y==8,"formation wraps short rows and stays on the grid");
        Verify(ObserverCards::Front(0x80000003u,3)==0x80000000u &&
            ObserverCards::Front(2,2)==0 && ObserverCards::Front(3,0)==3,
            "fog fronts advance independently for each house");
    }
    Verify(Heading::GuideScale("")==1. && Heading::GuideScale("nan")==1. &&
        Heading::GuideScale("2.5x")==1. && Heading::GuideScale("2.5")==2.5 &&
        Heading::GuideScale("0")==.25 && Heading::GuideScale("5")==4.,
        "guide scale rejects malformed input and clamps authored values");
    CheckHeadingGuide();
    {
        using Links=GameExtensions::Environment::WaterLinks;
        using GameExtensions::Environment::DeckTile;
        using GameExtensions::Environment::PaveDue;
        int retry=0;
        bool delay=PaveDue(retry);
        for (int i=1;i<30;++i) delay=delay && !PaveDue(retry);
        Verify(delay && PaveDue(retry) && retry==30,"paving checks immediately then once per thirty ticks");
        const auto flat=[](int tile){return tile==7;};
        Verify(DeckTile(7,8,0,flat)==7 && DeckTile(7,7,0,flat)==0 &&
            DeckTile(-1,8,0,flat)==0 && DeckTile(4,8,0,flat)==0,
            "deck art fallback across theater size changes and invalid terrain");
        Links links;
        Verify(!Links::Zone(0) && !Links::Zone(1) && !Links::Zone(65535) && Links::Zone(2)==2,
            "outside and blocked surface zones never link submerged paths");
        const int west=Links::Deck(12),east=Links::Deck(13);
        links.Join(2,west);
        links.Join(east,3);
        links.Join(east,0);
        Verify(!links.Cross(2,3) && links.Cross(2,west) && !links.Cross(east,0),
            "a gap in a platform cannot join water zones");
        links.Join(west,east);
        links.ready=true;
        Verify(links.Cross(2,3) && links.Cross(east,west) && !links.Cross(3,3) && !links.Cross(3,4),
            "connected deck permits cross-zone cell search without weakening normal zones");
        links.Invalidate();
        Verify(!links.ready,"zone numbering or terrain edits invalidate underwater connectivity");
        links.Reset();
        Verify(!links.Cross(2,3) && !links.Cross(2,west),"removal and failed load clear platform graph");
        using GroundStack=GameExtensions::Environment::Layers;
        using GameExtensions::Environment::PlatformPassage;
        Verify(PlatformPassage(true,true,true,true,false) &&
            !PlatformPassage(false,true,true,true,false) && !PlatformPassage(true,false,true,true,false) &&
            !PlatformPassage(true,true,false,true,false) && !PlatformPassage(true,true,true,false,false) &&
            !PlatformPassage(true,true,true,true,true),
            "platform water lane excludes ice, disabled depth, surfaced hulls, denied crossing and bridge decks");
        GroundStack layers;
        Verify(layers.Put({"A",10,20}) && layers.Put({"B",12,50}) &&
            !layers.Put({"C",1,30},false) && layers.Put({"A",8,60},false) &&
            layers.stack.size()==2 && layers.wake==50,
            "refresh moves one layer and cancels its previous deadline");
        layers.Expire(20);
        Verify(layers.Damage(2,false,false) && layers.stack.back().hp==6 &&
            layers.stack.front().hp==12 && layers.ValidState(),"only the exposed layer takes damage");
        auto saved=layers;
        saved.Expire(50);
        Verify(saved.stack.size()==1 && saved.stack.back().hp==6 && saved.wake==60,
            "a buried layer still expires independently");
        Verify(layers.Damage(0,true,false) && layers.stack.size()==1 && layers.stack.back().hp==12 &&
            layers.wake==50,"breaking the top reveals the original layer");
        layers.Put({"C",10,GroundStack::never});
        Verify(layers.Damage(0,false,true) && layers.stack.empty(),"restore removes the entire stack");
        layers.Retry(25);
        Verify(layers.ValidState() && layers.wake==55,"an occupied cell retries restoration");
        auto pending=layers;
        pending.Expire(55);
        pending.Retry(55);
        Verify(pending.ValidState() && pending.stack.empty() && pending.wake==85,
            "loaded pending recovery retries without resurrecting a destroyed layer");
        Verify(layers.Put({"D",1,GroundStack::never}) && layers.wake==GroundStack::never &&
            layers.ValidState(),"replacement cancels a pending restoration");
        saved.stack.push_back(saved.stack.front());
        Verify(!saved.ValidState(),"duplicate profiles rejected in a loaded cell");
        saved.stack.pop_back();
        ++saved.wake;
        Verify(!saved.ValidState(),"stale timer rejected in a loaded cell");
        GroundStack ice;
        Verify(ice.Put({"lake",100,GroundStack::never,1}) &&
            !ice.LoadIce(1.5,2.,4.,90,100) && ice.LoadIce(2.,2.,4.,90,100) &&
            ice.stack.back().cracked && ice.wake==190 && ice.ValidState(),
            "vehicle load starts one ice timer");
        auto restored=ice;
        Verify(!restored.LoadIce(3.,2.,4.,90,130) && restored.wake==190 &&
            restored.LoadIce(4.,2.,4.,90,140) && restored.wake==140,
            "light loads cannot extend cracked ice and heavy loads break it");
        restored.Expire(140);
        Verify(restored.stack.empty() && ice.Put({"lake",100,300,1}) &&
            !ice.stack.back().cracked && ice.wake==300 && ice.ValidState(),
            "refreezing clears cracks and previous expiry");
        ice.stack.back().ice=0;
        ice.stack.back().cracked=1;
        Verify(!ice.ValidState(),"reject cracked non-ice layer");
        GroundStack deck;
        Verify(deck.Put({"platform",100,GroundStack::never}) && !deck.LoadIce(100.,2.,4.,90,1) &&
            deck.wake==GroundStack::never && !deck.stack.back().cracked,
            "platform remains immune to ice weight thresholds");
        using namespace GameExtensions::SiteValues;
        Verify(ScaledPower(100,.5,1.,10.)==60 && ScaledPower(100,.5,0.,10.)==110 &&
            ScaledPower(100,.2,2.,10.)==10 && ScaledPower(3,.5,1.,0.)==1 &&
            ScaledPower(-100,.5,3.,140.)==190 && ScaledPower(-100,.5,3.,80.)==0 &&
            ScaledPower(-100,.5,1.,140.)==90,
            "damage factor applies once before flat enhancer amount");
        Verify(CapturePercent(10,30,25)==50 &&
            CapturePercent(10,30,40)==100, "capture progress and completion");
    }
    int rows=0;
    int covered=0,segments=0;
    Environment::GroundTiles(128,128,-60,0,121,[&](int x,int y,int start,int length) {
        Verify(start==covered-60 && length>0,"projected footprint has no gaps");
        for (int at=start;at<start+length;++at)
            Verify(x==int(std::floor(.5+at/60.)) && y==int(std::floor(.5-at/60.)),
                "spotlight edge split matches pixel projection");
        covered+=length;
        ++segments;
    });
    Verify(covered==121 && segments<8,"spotlight visits tile spans, not pixels");
    auto paint=[&](int,int y,int width,int) {
        Verify(y>=-2 && y<2 && width>0,"beam clips each scanline");
        ++rows;
    };
    Environment::Beam(0,0,100,0,20,10,-2,2,paint);
    Verify(rows==4,"horizontal beam reaches the screen clip");
    Environment::Beam(0,0,0,0,20,10,-2,2,paint);
    Verify(rows==4,"source within its ellipse does not emit inverted spans");
    if (Lookup<YR_LooseAssetsV1>(YR_LOOSE_ASSETS_SERVICE,1)) {
        const auto previousResolver=LooseAssets::resolve;
        LooseAssets::resolve=[](const char* name,void* buffer,int size) noexcept {
            if (!name || strcmp(name,"art/fixture.shp")) return 0;
            if (!buffer) return 4;
            if (size!=4) return 0;
            memcpy(buffer,"unit",4);
            return 4;
        };
        CCFileClass art("art/fixture.shp");
        Verify(art.Is_Available() && art.Size()==4 && art.Open(FileClass::READ),
            "art stream opens a read-only package asset");
        LooseAssets::resolve=nullptr;
        char bytes[5]{};
        Verify(art.Read(bytes,4)==4 && !strcmp(bytes,"unit") && art.Seek(-2,SEEK_END)==2 &&
            art.Read(bytes,2)==2 && bytes[0]=='i',"package copy keeps seek and read after provider disconnect");
        art.Close();
        Verify(!art.Is_Open() && !art.Is_Available(),"closing a package stream releases its owned copy");
        LooseAssets::resolve=[](const char* name,void* buffer,int size) noexcept {
            if (!name || (strcmp(name,"art/fixture.wav") && strcmp(name,"art/fixture.csf"))) return 0;
            if (!buffer) return -4;
            if (size!=4) return 0;
            memcpy(buffer,"data",4);
            return strcmp(name,"art/fixture.csf") ? 4 : 0;
        };
        CCFileClass audio("art/fixture.wav"),broken("art/fixture.csf");
        Verify(audio.Size()==4 && audio.Open(FileClass::READ) && audio.Read(bytes,4)==4 &&
            !memcmp(bytes,"data",4),"nonpreferred passive data falls back to a package stream");
        Verify(!broken.Open(FileClass::READ) && !broken.Is_Open(),
            "failed package read clears a partially filled resident buffer");
        audio.Close();
        using YR::ArchiveAssets::Classify;
        using YR::ArchiveAssets::Kind;
        Verify(Classify("strings.CSF")==Kind::Data && Classify("movie.BIK")==Kind::Data &&
            Classify("sound.OGG")==Kind::Data &&
            Classify("rules.ini")==Kind::Config && Classify("parts\\Art.INI")==Kind::Config &&
            Classify("RA2MD.INI")==Kind::NativeOnly && Classify("spawn.ini")==Kind::NativeOnly &&
            Classify("spawnmap.ini")==Kind::NativeOnly && Classify("keyboardmd.ini")==Kind::NativeOnly &&
            Classify("code.lua")==Kind::NativeOnly && Classify("game.exe")==Kind::NativeOnly,
            "ZIP supports mod configuration but excludes local settings and code");
        LooseAssets::resolve=previousResolver;
        CCINIClass files, unrelated;
        files.Put_String("GlobalControls","Files.IgnoreRoot","Test.shp, Pack.MIX, sub/image.shp");
        LooseAssets::Configure(files,true);
        const auto index=LooseAssets::current.load();
        Verify(index && index->names.size()==1,"resource filter excludes paths and containers");
        if (index) {
            const auto name=YR::Unicode::Utf8(index->directory+L"test.SHP");
            const auto nested=YR::Unicode::Utf8(index->directory+L"sub\\test.shp");
            LooseAssets::Configure(unrelated,false);
            Verify(LooseAssets::Blocked(name.c_str()) && !LooseAssets::Blocked(nested.c_str()),
                "only a loose file at the executable root is ignored");
            files.Put_String("GlobalControls","Files.IgnoreRoot","none");
            LooseAssets::Configure(files,false);
            Verify(!LooseAssets::Blocked(name.c_str()),"new global layer replaces the entire list");
        }
        LooseAssets::Publish();
    }
    if (!Lookup<YR_ControlPolicyV1>(YR_CONTROL_POLICY_SERVICE,1)) return;
    const auto oldType=Session.Type;
    const auto prior=Map.IsTargettingMode;
    Session.Type=GAME_NORMAL;
    Map.IsTargettingMode=SUPER_NONE;
    HouseClass other(player.Class);
    other.IsHuman=other.IsPlayerControl=false;
    other.IsAITriggersOn=other.IsBaseBuilding=true;
    RuleINI->Put_String("General","CampaignControl.Enabled","yes");
    RuleINI->Put_String("General","TestMode.Enabled","yes");
    ConfigureScenarioDisplay(nullptr);
    Verify(Control::Execute(YR_TAKE_ACTION,other.HeapID) && PlayerPtr==&other &&
        !other.IsAITriggersOn && !other.IsBaseBuilding && Control::Validate(),
        "campaign action transfers local orders and suspends the destination AI");
    const auto savedControl=other.LocalControl;
    other.LocalControl.Saved=false;
    Verify(!Control::Validate(),"campaign transfer requires the controlled AI snapshot");
    other.LocalControl=savedControl;
    other.LocalControl.Home=other.HeapID;
    Verify(!Control::Validate(),"restored takeover cannot return to itself");
    other.LocalControl=savedControl;
    other.IsAITriggersOn=true;
    Verify(!Control::Validate(),"restored takeover rejects an active AI on the controlled house");
    other.IsAITriggersOn=false;
    Verify(Control::Validate() && !Control::Execute(YR_TEST_TOGGLE),"test mode cannot overlap control transfer");
    Map.IsTargettingMode=SuperWeaponType(0);
    Verify(!Control::Execute(YR_RETURN_ACTION) && PlayerPtr==&other,"routing cannot change during aiming");
    Map.IsTargettingMode=SUPER_NONE;
    Verify(Control::Execute(YR_RETURN_ACTION) && PlayerPtr==&player && !other.IsHuman &&
        !other.IsPlayerControl && other.IsAITriggersOn && other.IsBaseBuilding && Control::Validate(),
        "return restores the original house and AI options");
    {
        HouseClass third(player.Class);
        third.IsHuman=third.IsPlayerControl=false;
        third.IsAITriggersOn=false;
        third.IsBaseBuilding=true;
        other.Credits=137;
        third.Credits=251;
        const int homeCredits=player.Credits;
        Verify(Control::Execute(YR_TAKE_ACTION,other.HeapID) &&
            Control::Execute(YR_TAKE_ACTION,other.HeapID) &&
            Control::Execute(YR_TAKE_ACTION,third.HeapID) && PlayerPtr==&third &&
            !other.LocalControl.Saved && !other.IsHuman && !other.IsPlayerControl &&
            other.IsAITriggersOn && other.IsBaseBuilding && !third.IsAITriggersOn &&
            !third.IsBaseBuilding && third.LocalControl.Home==int(player.HeapID) && Control::Validate(),
            "1.3 repeated takeover preserves snapshot then resumes only the previous AI");
        Verify(!Control::Execute(YR_TAKE_ACTION,-1) && PlayerPtr==&third && Control::Validate(),
            "1.3 invalid destination preserves current takeover and return address");
        Verify(Control::Execute(YR_RETURN_ACTION) && PlayerPtr==&player &&
            !third.IsHuman && !third.IsPlayerControl && !third.IsAITriggersOn && third.IsBaseBuilding &&
            other.Credits==137 && third.Credits==251 && player.Credits==homeCredits && Control::Validate(),
            "1.3 return restores nondefault AI flags without transferring house funds");
        Verify(Control::Execute(YR_TAKE_ACTION,other.HeapID),"1.3 prepare defeated destination");
        Session.Type=GAME_SKIRMISH;
        other.IsDefeated=true;
        Control::Defeated(other);
        Verify(PlayerPtr==&player && !player.LocalControl.Mode && !other.LocalControl.Saved &&
            !other.IsHuman && other.IsAITriggersOn && other.IsBaseBuilding && Control::Validate(),
            "1.3 defeated controlled house returns home and releases its AI snapshot");
        other.IsDefeated=false;
        Session.Type=GAME_NORMAL;
    }
    Verify(!Control::FocusTest(&other) && Control::Execute(YR_TEST_TOGGLE) && other.LocalControl.Saved &&
        Control::FocusTest(&other) && PlayerPtr==&other && Control::Validate() &&
        Control::FocusTest(&player) && PlayerPtr==&player && Control::Execute(YR_TEST_TOGGLE) &&
        !other.LocalControl.Saved && other.IsAITriggersOn,"test control pauses and resumes all eligible houses");
    Verify(Control::Execute(YR_TEST_TOGGLE) && Control::FocusTest(&other) && PlayerPtr==&other,
        "1.3 prepare test focus on another house");
    Session.Type=GAME_INTERNET;
    Verify(!Control::Execute(YR_TEST_HOME) && !Control::FocusTest(&player) && PlayerPtr==&other,
        "1.3 network mode refuses keys and pointer even with a saved test session");
    Session.Type=GAME_NORMAL;
    RuleINI->Put_String("General","TestMode.Enabled","no");
    Verify(Control::FocusTest(&player) && PlayerPtr==&player && Control::Validate(),
        "1.3 a disabled session can return to its original house");
    Verify(!Control::Execute(YR_TEST_NEXT) && !Control::FocusTest(&other) && PlayerPtr==&player &&
        Control::Execute(YR_TEST_TOGGLE) && !other.LocalControl.Saved && other.IsAITriggersOn,
        "1.3 a disabled session rejects new focus via keys and clicks, and can exit");
    RuleINI->Put_String("General","CampaignControl.Enabled","no");
    RuleINI->Put_String("General","TestMode.Enabled","no");
    PlayerPtr=&player;
    ClearScenarioDisplay();
    Map.IsTargettingMode=prior;
    Session.Type=oldType;
}

static void CheckFactorySelection()
{
    using namespace GameExtensions;
    BuildingTypeClass dock("TABDOCK"), overrideType("TABOVERRIDE");
    dock.ToBuild = RTTI_UNITTYPE;
    dock.Naval = true;
    overrideType.ToBuild = RTTI_NONE;
    CCINIClass map;
    map.Put_String("General","SetTabBySelectingFactory","yes");
    map.Put_String("TABOVERRIDE","SetTabBySelecting","5");
    ConfigureScenarioDisplay(&map);
    if (Yard::FactoryTabsAvailable()) {
        Verify(Yard::FactoryPage(dock,0,true) == 4 && Yard::FactoryPage(dock,0,false) == 3,
            "selected shipyard adapts to six or four categories");
        Verify(Yard::FactoryPage(overrideType,0,true) == 5 && Yard::FactoryPage(overrideType,0,false) == -1,
            "map can override a non-factory without selecting an invalid native tab");
    } else {
        Verify(Yard::FactoryPage(dock,0,true) == -1, "absent category provider leaves tabs alone");
    }
    ClearScenarioDisplay();
    Verify(Yard::FactoryPage(dock,0,true) == -1, "clear discards selection policy");
    map.Put_String("General","SetTabBySelectingFactory","no");
    ConfigureScenarioDisplay(&map);
    Verify(Yard::FactoryPage(overrideType,0,true) == -1, "disabled selection ignores map override");
    ClearScenarioDisplay();
}

static void CheckYardUI(HouseClass& player)
{
    using namespace GameExtensions;
    CheckFactorySelection();
    CheckControlAndResources(player);
    {
        BuildingTypeClass type("GARRISON_TARGET");
        BuildingClass target;
        target.Class=&type;
        type.Risk=0;
        Verify(!GameExtensions::Garrison::AutomaticTarget(target),"garrisons skip zero-threat buildings");
        type.Risk=5;
        Verify(GameExtensions::Garrison::AutomaticTarget(target),"garrisons still acquire armed buildings");
        target.Class=nullptr;
    }
    const auto start = AllCommands.Count();
    YR::Display::RegisterZoomCommands();
    const auto* cuts = Lookup<YR_CameraActionV1>(YR_CAMERA_ACTION_SERVICE,1);
    const bool fit = cuts && cuts->cut;
    Verify(AllCommands.Count() == start + (fit ? 4 : 3) &&
        !strcmp(AllCommands[start]->Get_Unique_Name(),"Tactical Zoom In") &&
        !strcmp(AllCommands[start+1]->Get_Unique_Name(),"Tactical Zoom Out") &&
        !strcmp(AllCommands[start+2]->Get_Unique_Name(),"Tactical Zoom Reset") &&
        (!fit || !strcmp(AllCommands[start+3]->Get_Unique_Name(),"Tactical Zoom Fit Map")),
        "tactical zoom command bindings follow available camera actions");
    // The local-only action must complete even if the peer DLL is absent.
    TActionClass action;
    action.Action = TActionType(YR_YARD_MAP_ACTION);
    action.TriggerRect.X = 1;
    action.Data.Value = 0;
    SideClass allied("GDI"), soviet("Nod"), third("ThirdSide");
    const auto original = Scen->PlayerSideIndex;
    Scen->PlayerSideIndex = 0;
    Verify(action(&player,nullptr,nullptr,Cell(0,0)), "yard action completes independently of the renderer");
    if (!Yard::Available()) {
        Verify(YardSkin(0) == 0, "Phobos alone uses home skin");
        Verify(!Yard::Effects() && !Yard::Layout().enabled, "Phobos alone keeps native sidebar effects");
        Scen->PlayerSideIndex = original;
        return;
    }
    CCINIClass map;
    map.Put_String("General","Sidebar.YardSkinPrimaryOnly","yes");
    map.Put_String("General","Sidebar.YardSkinDuration","2000");
    map.Put_String("AI","BuildConst","GACNST,NACNST");
    ConfigureScenarioDisplay(&map);
    Verify(Yard::Effects()!=nullptr, "companion HUD enables local sidebar settings");
    Verify(YardSkin(0) == 1 && Scen->PlayerSideIndex == 0, "opening map action selects visual side without changing player");
    action.TriggerRect.X = 2;
    Verify(action(&player,nullptr,nullptr,Cell(0,0)) && YardSkin(0) == 1, "next side waits for the first sweep");
    action.TriggerRect.X = 999;
    Verify(action(&player,nullptr,nullptr,Cell(0,0)) && YardSkin(0) == 1, "invalid request does not replace the queued side");
    Yard::BeginFrame(GetTickCount()+1000,1080);
    const auto edge = Yard::Boundary(0,1);
    Verify(Yard::Source(1) == 0 && Yard::Source(0) == -1 && edge >= 540 && edge <= 660 && Yard::Boundary(1,0) < 0, "one moving boundary shared by HUD components");
    Yard::BeginFrame(GetTickCount()+2100,1080);
    Verify(Yard::Boundary(0,1) < 0 && YardSkin(0) == 2 && Yard::Source(2) == 1, "queued transition starts from the previous target");
    Yard::BeginFrame(GetTickCount()+4200,1080);
    Verify(Yard::Boundary(1,2) < 0 && YardSkin(0) == 2, "completed transition remains on target skin");
    action.TriggerRect.X = -1;
    Verify(action(&player,nullptr,nullptr,Cell(0,0)) && YardSkin(1) == 0, "map action -1 restores player skin");
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    BuildingTypeClass type("NACNST");
    type.ToBuild = RTTI_BUILDINGTYPE;
    BuildingClass yard;
    yard.Class = &type;
    yard.IsActive = true;
    yard.IsInLimbo = false;
    Yard::Building(yard,true);
    Verify(YardSkin(-1) == 0, "unowned yard ignored");
    yard.House = &player;
    Yard::Building(yard,false);
    Verify(YardSkin(-1) == 0, "primary-only ignores ordinary selection");
    Yard::Building(yard,true);
    Verify(YardSkin(-1) == 1, "primary-only accepts local promotion");
    Yard::Lost(yard);
    Yard::BeginFrame(GetTickCount()+100,1080);
    Verify(YardSkin(-1)==0 && Yard::Boundary(0,1)<0,
        "lost yard returns to native side during the sweep");
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    Verify(YardSkin(-1)==0,"restored display discards lost yard and pending requests");
    Yard::Building(yard,true);
    Yard::BeginFrame(GetTickCount()+2200,1080);
    Verify(YardSkin(-1)==1,"3.7 reconfigured yard accepts a new completed promotion");
    {
        HouseClass next(player.Class);
        PlayerPtr=&next;
        Yard::BeginFrame(GetTickCount()+2300,1080);
        Verify(YardSkin(-1)==0,"3.7 changed viewer invalidates a completed foreign skin");
        PlayerPtr=&player;
    }
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    Yard::Building(yard,true);
    Yard::Lost(yard);
    ClearScenarioDisplay();
    ConfigureScenarioDisplay(&map);
    Yard::BeginFrame(GetTickCount()+2500,1080);
    Verify(YardSkin(-1)==0 && Yard::Boundary(0,1)<0,
        "3.7 scenario restart discards queued return and old transition");
    yard.IsInLimbo = true;
    yard.House = nullptr;
    yard.Class = nullptr;
    ClearScenarioDisplay();
    Verify(YardSkin(7) == 7, "scenario clear discards skin");
    Verify(!Yard::Effects() && !Yard::Layout().enabled, "scenario clear discards sidebar effects");
    Scen->PlayerSideIndex = original;
}

static void CheckYardRows()
{
    uint16_t a[8]{11,12,13,14,15,16,17,18}, b[8]{21,22,23,24,25,26,27,28}, output[12]{};
    BSurface old(2,4,2,a), next(2,4,2,b), result(2,6,2,output);
    GameExtensions::Yard::Blit(result,next,&old,3,0,1,2,4);
    Verify(output[0] == 0 && output[2] == 21 && output[5] == 24 && output[6] == 15 &&
        output[9] == 18 && output[10] == 0, "skin split uses source rows and stays within the panel");
    GameExtensions::Yard::Blit(result,next,&old,-1,0,1,2,4);
    Verify(output[6] == 25 && output[9] == 28, "completed skin draws all destination rows");
}
