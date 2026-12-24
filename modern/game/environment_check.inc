// SPDX-License-Identifier: GPL-3.0-or-later
// Included by CheckControlAndResources, before the control-session tests.
{
    using namespace GameExtensions::Environment;
    UpgradeWork::Work paidHub{1,2,107,107,3,3,-1,0,0};
    Verify(paidHub.Valid() && !paidHub.Due(),"5.5 fully paid hub can wait for a placement cursor after load");
    ++paidHub.elapsed;
    Verify(!paidHub.Valid(),"5.5 overrun hub construction fails save validation");
    const auto waiting=Phase(10,11,16,0,0),active=Phase(11,11,16,0,0);
    Verify(!waiting.active && !waiting.finished && waiting.wake==11 &&
        active.active && !active.finished && active.wake==16 && Phase(16,11,16,0,0).finished,
        "14.2 lighting delay inclusive start and exclusive expiry");
    Verify(Phase(7,11,INT64_MAX,1,2).finished && Phase(11,11,INT64_MAX,2,2).active &&
        Phase(12,11,INT64_MAX,2,0).finished && Phase(INT_MAX,0,INT64_MAX,0,0).active,
        "14.2 storm and dominator tracking, early native termination and permanent light");
    const BeamDepth flat(0,0,100,0,-12,-2),up(8,100,8,0,-2,-12),point(7,7,7,7,-8,-2);
    Verify(flat(-5,3)==-12 && flat(50,0)==-7 && flat(120,0)==-2 &&
        up(8,80)==-4 && point(8,8)==-8,"14.3 beam depth horizontal upward clipped and degenerate");
    const auto* coneApi=Lookup<YR_EnvironmentV1>(YR_ENVIRONMENT_SERVICE,1);
    if (coneApi && coneApi->trace) {
        int32_t hit[3]{-1,-1,-1};
        const auto bridge=+[](int32_t,int32_t,int32_t* floor,int32_t* deck)->int32_t {
            *floor=0; *deck=200; return 1;
        };
        Verify(coneApi->trace(1000,1000,400,400,0,400,bridge,hit) && hit[2]==200,
            "14.3 descending light lands on bridge deck rather than floor");
        Verify(coneApi->trace(1000,1000,100,400,0,400,bridge,hit) && hit[2]==0,
            "14.3 light below bridge passes under deck to floor");
        const auto cliff=+[](int32_t x,int32_t,int32_t* floor,int32_t* deck)->int32_t {
            *floor=x>=1190 && x<=1250 ? 300 : 0; *deck=*floor; return 1;
        };
        Verify(coneApi->trace(1000,1000,400,400,0,400,cliff,hit) &&
            hit[0]>=1190 && hit[0]<=1250 && hit[2]==300,
            "14.3 intervening cliff intercepts ray before lower endpoint");
        const auto hidden=+[](int32_t x,int32_t,int32_t* floor,int32_t* deck)->int32_t {
            *floor=*deck=0; return x<1190 || x>1250;
        };
        hit[0]=hit[1]=hit[2]=-1;
        Verify(!coneApi->trace(1000,1000,400,400,0,400,hidden,hit) &&
            hit[0]==-1 && hit[1]==-1 && hit[2]==-1,
            "14.3 unseen intervening terrain rejects trace without publishing hit");
        Verify(!coneApi->trace(1000,1000,400,0,0,400,bridge,hit),
            "14.3 zero direction is not a valid terrain ray");
        const auto hiddenSource=+[](int32_t x,int32_t,int32_t* floor,int32_t* deck)->int32_t {
            *floor=*deck=0; return x!=1000;
        };
        Verify(!coneApi->trace(1000,1000,400,400,0,400,hiddenSource,hit) &&
            hit[0]==-1 && hit[1]==-1 && hit[2]==-1,
            "14.3 unavailable emitter terrain rejects trace without publishing hit");
        const auto highGround=+[](int32_t x,int32_t,int32_t* floor,int32_t* deck)->int32_t {
            *floor=x>=1190 && x<=1290 ? 230 : 100; *deck=*floor; return x<1390;
        };
        Verify(coneApi->trace(1000,1000,400,400,0,400,highGround,hit) &&
            hit[0]>1200 && hit[0]<1250 && hit[2]==230,
            "14.3 unavailable aim uses emitter floor and retains the correct cliff intersection");
    }
    const auto* lightApi=Policies::Tail<YR_EnvironmentLightingV1>(YR_ENVIRONMENT_SERVICE);
    if (lightApi && lightApi->begin_light && lightApi->end_light) {
        const int oldFrame=Frame;
        const auto oldMode=Session.Type;
        Session.Type=GAME_NORMAL;
        Frame=500;
        CCINIClass colors;
        colors.Put_String("AudioVisual","GlobalLighting.Enabled","yes");
        colors.Put_String("GlobalLightingTypes","0","ClockRed");
        colors.Put_String("GlobalLightingTypes","1","ClockBlue");
        colors.Put_String("ClockRed","GlobalLight.RGB","255,0,0");
        colors.Put_String("ClockRed","Delay","2");
        colors.Put_String("ClockRed","Duration","3");
        colors.Put_String("ClockBlue","GlobalLight.RGB","0,0,255");
        colors.Put_String("ClockBlue","Duration","-1");
        ConfigureScenarioDisplay(&colors);
        auto tint=[](int red,int green,int blue) {
            int r=-1,g=-1,b=-1; bool on=false;
            Environment::OverrideTint(r,g,b,on);
            return on==(red>=0) && r==red && g==green && b==blue;
        };
        const auto red=lightApi->begin_light("ClockRed");
        Environment::Tick();
        Verify(red && !lightApi->begin_light("NotRegistered") && tint(-1,-1,-1),
            "14.2 registered delayed profile has no premature tint");
        Frame=502;
        Environment::Tick();
        Verify(tint(1000,0,0),"14.2 delayed red starts on deadline");
        const auto blue=lightApi->begin_light("ClockBlue");
        Environment::Tick();
        Verify(blue && blue!=red && tint(500,0,500),"14.2 live red and blue mix");
        int baseRed=700,baseGreen=800,baseBlue=900;
        bool temporary=false;
        Environment::OverrideTint(baseRed,baseGreen,baseBlue,temporary);
        Verify(!temporary && baseRed==700 && baseGreen==800 && baseBlue==900,
            "14.2 active overlay preserves explicit permanent palette edits");
        Verify(tint(500,0,500),"14.2 permanent palette edit does not cancel the active overlay");
        IStream* saved=nullptr;
        Verify(CreateStreamOnHGlobal(nullptr,TRUE,&saved)==S_OK && Environment::Save(saved)==S_OK,
            "14.2 save light instances");
        Verify(lightApi->end_light(blue) && !lightApi->end_light(blue),"14.2 stop handle once");
        LARGE_INTEGER zero{};
        Verify(saved->Seek(zero,STREAM_SEEK_SET,nullptr)==S_OK && Environment::Load(saved)==S_OK,
            "14.2 reload active instances");
        Environment::Tick();
        Verify(tint(500,0,500),"14.2 restored mixed tint");
        Frame=505;
        Environment::Tick();
        Verify(!lightApi->end_light(red) && tint(0,0,1000) && lightApi->end_light(blue),
            "14.2 restored expiry and cancellation by original handle");
        Environment::Tick();
        Verify(tint(-1,-1,-1) && !Environment::scheduled,"14.2 last light relinquishes tint and timer");
        // Exercise the real impact binding and stream across overlapping native
        // effects. Cell zero is outside the fixture map, so no terrain is edited.
        const auto oldActive=LightningStorm::Active;
        const auto oldDelay=LightningStorm::Deferment,oldDuration=LightningStorm::Duration,oldStatus=PsyDom::Status;
        colors.Put_String("G1Storm","GlobalLight.Type","ClockRed");
        colors.Put_String("G1Storm","GlobalLight.Duration","-2");
        colors.Put_String("G1Dom","GlobalLight.Type","ClockBlue");
        colors.Put_String("G1Dom","GlobalLight.Duration","-2");
        ConfigView lightConfig(&colors,"");
        Environment::Bind(lightConfig,ConfigEntryExists,"G1Storm");
        Environment::Bind(lightConfig,ConfigEntryExists,"G1Dom");
        LightningStorm::Active=false;
        LightningStorm::Deferment=1;
        LightningStorm::Duration=4;
        PsyDom::Status=1;
        Environment::Impact(Coord(0,0,0),"G1Storm",SUPER_LIGHTNING_STORM,0,0);
        Environment::Impact(Coord(0,0,0),"G1Dom",SUPER_PSYCHIC_DOMINATOR,0,0);
        Environment::Tick();
        Verify(tint(0,0,1000),"14.2 dominator alone during native storm delay");
        LightningStorm::Active=true;
        LightningStorm::Deferment=0;
        Frame=506;
        Environment::Tick();
        Verify(tint(500,0,500),"14.2 native storm and dominator overlap");
        Verify(saved->Seek(zero,STREAM_SEEK_SET,nullptr)==S_OK && Environment::Save(saved)==S_OK &&
            saved->Seek(zero,STREAM_SEEK_SET,nullptr)==S_OK && Environment::Load(saved)==S_OK,
            "14.2 native follow flags survive stream round trip");
        // Post_Load_Game rebinds providers after the scenario stream is restored.
        ResetDisplay();
        ConfigureScenarioDisplay(&colors);
        Frame=507;
        Environment::Tick();
        Verify(tint(500,0,500),"14.2 restored native overlap");
        PsyDom::Status=5;
        Environment::Tick();
        Verify(tint(1000,0,0),"14.2 restored dominator drops before storm deadline");
        Frame=510;
        Environment::Tick();
        Verify(tint(-1,-1,-1) && !Environment::scheduled,"14.2 restored storm expiry releases palette override");
        LightningStorm::Active=oldActive;
        LightningStorm::Deferment=oldDelay;
        LightningStorm::Duration=oldDuration;
        PsyDom::Status=oldStatus;
        Frame=505;
        ULARGE_INTEGER shortImage{};
        shortImage.QuadPart=3;
        Verify(saved->SetSize(shortImage)==S_OK && saved->Seek(zero,STREAM_SEEK_SET,nullptr)==S_OK &&
            FAILED(Environment::Load(saved)) && !Environment::scheduled && !lightApi->end_light(blue),
            "14.2 truncated light stream rejects before publishing stale handles");
        saved->Release();
        ClearScenarioDisplay();
        Verify(!lightApi->begin_light("ClockBlue"),"14.2 cleared profile cannot reactivate");
        ConfigureScenarioDisplay(&colors);
        IStream* recovery=nullptr;
        Verify(CreateStreamOnHGlobal(nullptr,TRUE,&recovery)==S_OK,"14.1 create pending recovery fixture");
        if (recovery) {
            auto put=[&](const auto& value) {
                ULONG bytes{};
                return recovery->Write(&value,sizeof value,&bytes)==S_OK && bytes==sizeof value;
            };
            const int32_t ground[]={0,0,0,0,0,0,0,0};
            Verify(put(uint32_t(1)) && put(uint32_t(0)) && put(uint64_t(1)) && put(ground) &&
                put(uint8_t(1)) && put(int64_t(535)) && put(uint32_t(0)) && put(uint32_t(0)),
                "14.1 pending collapse uses the existing terrain stream layout");
            Verify(recovery->Seek(zero,STREAM_SEEK_SET,nullptr)==S_OK &&
                Environment::Load(recovery)==S_OK && Environment::scheduled,
                "14.1 load occupied collapse with no surviving layers");
            IStream* roundtrip=nullptr;
            Verify(CreateStreamOnHGlobal(nullptr,TRUE,&roundtrip)==S_OK,"14.1 create recovery roundtrip");
            if (roundtrip) {
                Verify(Environment::Save(roundtrip)==S_OK && roundtrip->Seek(zero,STREAM_SEEK_SET,nullptr)==S_OK &&
                    Environment::Load(roundtrip)==S_OK && Environment::scheduled,
                    "14.1 occupied collapse remains scheduled after save and reload");
                roundtrip->Release();
            }
            ULARGE_INTEGER truncated{};
            truncated.QuadPart=sizeof(uint32_t)*2+sizeof(uint64_t)+sizeof(ground)+sizeof(uint8_t);
            Verify(recovery->SetSize(truncated)==S_OK && recovery->Seek(zero,STREAM_SEEK_SET,nullptr)==S_OK &&
                FAILED(Environment::Load(recovery)) && !Environment::scheduled,
                "14.1 failed pending recovery load clears published terrain and deadlines");
            recovery->Release();
        }
        ClearScenarioDisplay();
        Session.Type=oldMode;
        Frame=oldFrame;
    }
}
