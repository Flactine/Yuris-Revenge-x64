// SPDX-License-Identifier: GPL-3.0-or-later
// P6_DEFENSE was just broken by P6_FRACTURE. Mix digital readouts keep
// the empty shield for the full respawn interval, unlike hit eligibility.
{
    const int deadline=victim.ShieldDeadline();
    Shield::Sample display{},activeShield{};
    Verify(Shield::DrawSample(victim,display) && !display.points && display.maximum==100,
        "N005 broken respawning shield still exposes a 0/100 readout");
    Verify(!Shield::Read(victim,activeShield) && !victim.ShieldData.HP &&
        victim.ShieldDeadline()==deadline && deadline>Frame,
        "N005 empty shield readout never advances recovery or restores cover");
    int offset=0;
    Verify(Shield::BracketOffset(victim,offset) && offset==-4 && display.offset==-4,
        "N005 respawn reserves the configured bracket offset");
    Verify(Shield::PipCount(0,100,17)==0 && Shield::PipCount(1,100,8)==1 &&
        Shield::PipCount(50,100,17)==9 && Shield::PipCount(100,100,8)==8,
        "N005 positive shields round to nearest pip with minimum one");
    Shield::BarPlan diagonal{};
    diagonal.length=4;
    diagonal.filled=2;
    diagonal.building=true;
    diagonal.frame=5;
    diagonal.empty=6;
    int count=0;
    bool positions=true;
    Shield::PaintBar(diagonal,Point2D(50,40),[&](const ShapeSet*,int frame,const Point2D& at,bool board) {
        positions&=!board && at==Point2D(44-4*count,37+2*count) && frame==(count<2 ? 5 : 6);
        ++count;
    });
    Verify(positions && count==4,"N005 building shield paints diagonal fill and empty tail");
    Shield::BarPlan infantry{};
    infantry.length=8;
    infantry.filled=4;
    infantry.infantry=true;
    infantry.offset=-4;
    count=0;
    positions=true;
    Shield::PaintBar(infantry,Point2D(50,40),[&](const ShapeSet*,int,const Point2D& at,bool board) {
        positions&=!board && at==Point2D(45+2*count,7);
        ++count;
    });
    Verify(positions && count==4,"N005 infantry shield uses its own eight-pip bracket");
}
const auto verifyShieldPips=[&] {
    // The real Tick above the call site just respawned half the shield.
    // Only substitute the SHP metadata. Intercept the native draw callback
    // before rasterization, leaving the live carrier and all timers alone.
    struct Pips final : ShapeSet {
        Pips() { Flags=0; Width=Height=2; Count=21; }
    } art;
    const auto* oldPips=ObjectTypeClass::PipShapes;
    ObjectTypeClass::PipShapes=&art;
    bool painted=true;
    int count=0;
    Shield::DrawBar(victim,Point2D(100,100),0,true,
        [&](const ShapeSet* sprite,int frame,const Point2D& at,bool board) {
            painted&=sprite==&art && !board && frame==20 &&
                at==Point2D(85+2*count,66+model.PixelSelectionBracketDelta);
            ++count;
        });
    ObjectTypeClass::PipShapes=oldPips;
    Verify(painted && count==9 && victim.ShieldData.HP==50,
        "N005 native respawn paints nine yellow pips at the configured offset");
};
bool shieldLifeOK=true;
const auto lifeResult=[&](const char* what,bool ok) {
    std::printf("SHIELD_LIFE %s %s\n",what,ok ? "PASS" : "FAIL");
    std::fflush(stdout);
    shieldLifeOK&=ok;
};
const auto verifyIdle=[&] {
    // A second carrier uses the same live rules session. The real animation
    // constructor, attachment index, color fold and native release path run
    // here. No template state is shared with the broken carrier above.
    const auto expected=Scen->RandomNumber.Diagnostic_State_Hash();
    auto unitType=std::make_unique<UnitTypeClass>("P6_VISUAL");
    unitType->MaxStrength=100;
    AnimTypeClass green("P6_SH_GREEN"),worn("P6_SH_WORN"),red("P6_SH_RED");
    for (auto* type:{&green,&worn,&red}) {
        type->End=type->LoopEnd=16;
        type->Rate=1;
        type->Layer=LAYER_GROUND;
    }
    ConfigureRuleType(view,*unitType);
    // As with shieldVictim the native carrier is constructed before the
    // matrix snapshot. Its sound seed belongs to fixture setup.
    auto& probe=shieldVisualVictim;
    Verify(!probe.ShieldAnimation && Scen->RandomNumber.Diagnostic_State_Hash()==expected,
        "N005 visual rule binding consumes no random draws or prior attachments");
    probe.Class=unitType.get();
    probe.House=&owner;
    probe.IsActive=true;
    probe.IsInLimbo=false;
    probe.Strength=100;
    CellClass cell;
    cell.CellID=Cell(7,7);
    const int slot=cell.CellID.X+cell.CellID.Y*MAP_CELL_W;
    const int priorSize=Map.Array.Length();
    CellClass outlet;
    outlet.CellID=Cell(8,7);
    if (priorSize<=slot+1) {
        Verify(Map.Array.Resize(slot+2),"N005 allocate native animation cells");
        for (int i=priorSize;i<=slot+1;++i) Map.Array[i]=nullptr;
    }
    const auto oldRect=Map.PlayRect,oldLocal=Map.LocalRect;
    auto* oldCell=Map.Array[slot];
    auto* oldOutlet=Map.Array[slot+1];
    Map.Array[slot]=&cell;
    Map.Array[slot+1]=&outlet;
    Map.PlayRect=Map.LocalRect=Rect(0,0,12,12);
    probe.Position=Coord(cell.CellID);
    const auto activeBefore=GameActive;
    const auto threshold=Rule->ConditionYellow;
    const int first=Anims.Count();
    Rule->ConditionYellow=.5;
    GameActive=true;
    ++ScenarioInit;
    const auto idle=[&] {return YR::Visuals::Attached(probe.ShieldAnimation);};
    const auto tint=[&](unsigned relation,unsigned short wanted,int intensity) {
        unsigned short color=31;
        int delta=-10;
        Shield::OverlayTint(probe,relation,color,delta);
        return color==wanted && delta==intensity;
    };
    Shield::Tick(probe);
    auto* initial=idle();
    Verify(initial && initial->OwnerObject==&probe && initial->Owner==&owner &&
        initial->AnimationInvoker==&probe && initial->Type==&green && initial->RemainingIterations==255 &&
        Anims.Count()==first+1,"N005 idle loop owns one native attachment with invoker");
    Verify(tint(0,0xf81f,115) && tint(2,31,-10),"N005 shield owner tint composes with prior color and light");
    probe.Deactivated=true;
    Shield::Tick(probe);
    Shield::Sample offline{};
    Verify(idle()==initial && initial->Paused && initial->UnderTemporal && !initial->TimeToDie &&
        Shield::DrawSample(probe,offline) && offline.points==100 && !Shield::Read(probe,offline) &&
        tint(0,31,-10),"N005 offline retains paused temporal loop and readout without cover or tint");
    probe.Deactivated=false;
    Shield::Tick(probe);
    Verify(idle()==initial && !initial->Paused && !initial->UnderTemporal && Anims.Count()==first+1,
        "N005 power returns without replacing the loop");
    probe.Strength=50;
    Shield::Tick(probe);
    auto* damaged=idle();
    Verify(damaged && damaged!=initial && damaged->Type==&worn && initial->TimeToDie && initial->Invisible,
        "N005 crossing hull yellow retires the former idle variant");
    probe.Cloak=CLOAKED;
    Shield::Tick(probe);
    Verify(idle()==damaged && !damaged->TimeToDie,"N005 damaged variant honors DetachOnCloak=no");
    probe.Strength=100;
    Shield::Tick(probe);
    Verify(!idle() && !probe.ShieldAnimation && damaged->TimeToDie,
        "N005 cloak suppresses the replacement variant with default detach");
    probe.Cloak=UNCLOAKED;
    Shield::Tick(probe);
    auto* restored=idle();
    Verify(restored && restored->Type==&green,"N005 uncloaking restores the current variant");
    delete restored;
    Verify(!probe.ShieldAnimation && !idle(),"N005 direct animation destruction clears the owner handle");
    Shield::Tick(probe);
    auto* finalLoop=idle();
    Verify(finalLoop && finalLoop->Type==&green,"N005 next tick recreates an expired idle loop");
    probe.Layer=LAYER_UNDERGROUND;
    Shield::Tick(probe);
    Verify(!probe.ShieldAnimation && finalLoop->TimeToDie,"N005 underground hides and retires the loop");
    probe.Layer=LAYER_NONE;
    const int firstFrame=Frame;
    // OnlineCheck acts on the old animation before UpdateIdleAnim swaps
    // the damaged variant. The new animation is paused on the NEXT AI.
    ++Frame;
    Shield::Tick(probe);
    auto* healthy=idle();
    probe.Deactivated=true;
    ++Frame;
    Shield::Tick(probe);
    const bool paused=healthy && healthy->Paused && healthy->UnderTemporal;
    probe.Strength=50;
    ++Frame;
    Shield::Tick(probe);
    auto* replacement=idle();
    const bool swapped=paused && healthy->TimeToDie && replacement && replacement->Type==&worn &&
        !replacement->Paused && !replacement->UnderTemporal && !probe.ShieldData.Online;
    ++Frame;
    Shield::Tick(probe);
    const bool held=replacement && idle()==replacement && replacement->Paused && replacement->UnderTemporal;
    std::printf("SHIELD_LIFE offline pause/swap/hold=%d/%d/%d expected=1/1/1\n",
        int(paused),int(swapped),int(held));
    lifeResult("offline",swapped && held);
    probe.Deactivated=false;
    probe.Strength=100;
    ++Frame;
    Shield::Tick(probe);
    {
        // This is the ordinary tube movement state passed by Drive::While_Moving
        // to UnitClass::Tunnel_AI. The render layer stays above ground.
        TubeClass road(cell.CellID,FACING_E);
        road.Add_Direction(FACING_E);
        unitType->MaxSpeed=MPHType(8);
        auto* entry=idle();
        const auto position=probe.Get_Coord();
        const auto oldTube=probe.CurrentTube,oldDir=probe.CurrentTubeDir;
        const auto oldTarget=probe.LastTubeCoord;
        probe.CurrentTube=cell.Tube;
        probe.CurrentTubeDir=FACING_FIRST;
        probe.LastTubeCoord=outlet.Cell_Coord();
        ++Frame;
        probe.UnitClass::Tunnel_AI();
        const bool moving=probe.Get_Coord()!=position && probe.CurrentTube==cell.Tube &&
            probe.Layer!=LAYER_UNDERGROUND;
        const bool retired=entry && entry->TimeToDie && !probe.ShieldAnimation;
        std::printf("SHIELD_LIFE tube moving/retired=%d/%d expected=1/1\n",int(moving),int(retired));
        lifeResult("tube",moving && retired);
        probe.CurrentTube=oldTube;
        probe.CurrentTubeDir=oldDir;
        probe.LastTubeCoord=oldTarget;
        probe.Position=position;
    }
    // End each carrier fixture before starting an unrelated profile.
    const auto retire=[&] {
        Shield::Release(probe);
        probe.ShieldProfile=0;
        probe.ShieldData.Initialize();
    };
    retire();
    auto lifeA=std::make_unique<UnitTypeClass>("P6_LIFE_A");
    auto lifeB=std::make_unique<UnitTypeClass>("P6_LIFE_B");
    auto lifeC=std::make_unique<UnitTypeClass>("P6_LIFE_C");
    for (auto* type:{lifeA.get(),lifeB.get(),lifeC.get()}) {
        type->MaxStrength=100;
        ConfigureRuleType(view,*type);
    }
    probe.Class=lifeA.get();
    ++Frame;
    Shield::Tick(probe);
    auto* before=idle();
    const int oldHP=probe.ShieldData.HP;
    probe.Class=lifeB.get();
    Shield::Convert(probe,probe,*lifeA);
    const bool retained=before && before->Type==&green && before==idle() && !before->TimeToDie;
    ++Frame;
    Shield::Tick(probe);
    const bool unchanged=before && idle()==before && !before->TimeToDie;
    std::printf("SHIELD_LIFE convert hp/after/retained/next=%d/%d/%d/%d expected=40/80/1/1\n",
        oldHP,probe.ShieldData.HP,int(retained),int(unchanged));
    lifeResult("convert",oldHP==40 && probe.ShieldData.HP==80 && retained && unchanged);
    retire();
    probe.Class=lifeC.get();
    ++Frame;
    Shield::Tick(probe);
    auto* yellow=idle();
    const int selfHP=probe.ShieldData.HP;
    const int count=Anims.Count();
    Frame+=90;
    Shield::Tick(probe);
    // UpdateIdleAnim creates the red variant at -20, then BreakShield
    // retires it in the same tick. Looking only at final HP misses this.
    const bool transient=Anims.Count()==count+1 && Anims[count]->Type==&red &&
        Anims[count]->OwnerObject==&probe && Anims[count]->TimeToDie;
    std::printf("SHIELD_LIFE decay hp/after/transient=%d/%d/%d expected=40/0/1\n",
        selfHP,probe.ShieldData.HP,int(transient));
    lifeResult("decay",selfHP==40 && !probe.ShieldData.HP && !probe.ShieldAnimation &&
        yellow && yellow->Type==&worn && yellow->TimeToDie && transient);
    {
        // 314a8b2 ShieldClass::AI records hull health for IdleAnimDamaged
        // even when the preceding hit broke the shield and retired the loop.
        retire();
        probe.Class=unitType.get();
        ++Frame;
        Shield::Tick(probe);
        const bool ready=probe.Strength==100 && probe.ShieldData.HP==100 && idle() &&
            idle()->Type==&green && probe.ShieldData.LastTechnoHealthRatio==1.0;
        int hit=150;
        probe.TechnoClass::Take_Damage(hit,0,&normal,&actor,false,true,&owner);
        const bool broken=!probe.ShieldData.HP && probe.Strength==50 && !probe.ShieldAnimation &&
            probe.ShieldData.LastTechnoHealthRatio==1.0;
        ++Frame;
        Shield::Tick(probe);
        std::printf("SHIELD_LIFE broken-ratio ready/broken/hull/sp/ratio=%d/%d/%d/%d/%g expected=1/1/50/0/0.5\n",
            int(ready),int(broken),int(probe.Strength),probe.ShieldData.HP,probe.ShieldData.LastTechnoHealthRatio);
        lifeResult("broken-ratio",ready && broken && probe.Strength==50 && !probe.ShieldData.HP &&
            !probe.ShieldAnimation && probe.ShieldData.LastTechnoHealthRatio==0.5);
    }
    {
        const auto identity=probe.ShieldData.identity;
        lifeResult("broken-restore",identity && Shield::Restore(probe) && probe.ShieldData.identity==identity &&
            probe.ShieldData.LastTechnoHealthRatio==0.5 && probe.Strength==50 && !probe.ShieldData.HP);
    }
    Frame=firstFrame;
    Shield::Release(probe);
    while (Anims.Count()>first) {
        auto* anim=Anims[Anims.Count()-1];
        Verify(anim->OwnerObject==&probe && anim->TimeToDie,"N005 no orphaned live shield loops");
        delete anim;
    }
    Verify(Scen->RandomNumber.Diagnostic_State_Hash()==expected,
        "N005 fixed-rate idle creation, transitions and retirement consume no random draws");
    {
        // Sparse-map fixtures supply an unobstructed exit. Tunnel_AI owns
        // movement, shield retirement and the transition back to TUBE_NONE.
        struct RoadUnit final : UnitClass {
            bool Mark(MarkType) override { return true; }
            void Per_Cell_Process(PCPType) override {}
            ~RoadUnit() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
        };
        struct Walker final : InfantryClass {
            MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override { return MOVE_OK; }
            bool Mark(MarkType) override { return true; }
            void Set_Occupy_Bit(const Coord&) override {}
            void Per_Cell_Process(PCPType) override {}
            ~Walker() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
        };
        const int start=Frame;
        const auto rng=Scen->RandomNumber;
        InfantryTypeClass walkerType("P6_VISUAL");
        walkerType.MaxStrength=100;
        walkerType.MaxSpeed=MPHType(8);
        ConfigureRuleType(view,walkerType);
        RoadUnit car;
        Walker soldier;
        TubeClass road(cell.CellID,FACING_E);
        road.Add_Direction(FACING_E);
        const auto cross=[&](auto& carrier,auto& type,const char* label) {
            carrier.Class=&type;
            carrier.House=&owner;
            carrier.IsInLimbo=false;
            carrier.IsActive=true;
            carrier.Strength=100;
            carrier.Position=Coord(cell.CellID);
            auto* motion=new TunnelLocomotionClass;
            carrier.Locomotion=motion;
            Verify(SUCCEEDED(motion->Link_To_Object(&carrier)),"tube locomotion linked");
            ++Frame;
            Shield::Tick(carrier);
            auto* loop=YR::Visuals::Attached(carrier.ShieldAnimation);
            carrier.CurrentTube=cell.Tube;
            carrier.CurrentTubeDir=FACING_FIRST;
            carrier.LastTubeCoord=outlet.Cell_Coord();
            ++Frame;
            carrier.Tunnel_AI();
            const bool hidden=loop && loop->TimeToDie && !carrier.ShieldAnimation && carrier.CurrentTube==cell.Tube;
            // One eastward cell is exactly 256 leptons. Units move 12,
            // infantry move 8 leptons per simulation frame.
            for (int step=1;step<32 && carrier.CurrentTube>=0;++step) {
                ++Frame;
                carrier.Tunnel_AI();
            }
            const bool left=carrier.CurrentTube==-1 && carrier.Get_Coord().As_Cell()==outlet.CellID &&
                !carrier.ShieldAnimation;
            ++Frame;
            Shield::Tick(carrier);
            auto* back=YR::Visuals::Attached(carrier.ShieldAnimation);
            const bool resumed=back && back!=loop && back->OwnerObject==&carrier && back->Type==&green &&
                !back->TimeToDie && carrier.ShieldData.HP==100;
            std::printf("SHIELD_LIFE %s hidden/exit/resume=%d/%d/%d expected=1/1/1\n",
                label,int(hidden),int(left),int(resumed));
            lifeResult(label,hidden && left && resumed);
            Shield::Release(carrier);
            while (Anims.Count()>first) {
                auto* animation=Anims[Anims.Count()-1];
                Verify(animation->OwnerObject==&carrier && animation->TimeToDie,"tube loop retired");
                delete animation;
            }
        };
        cross(car,*unitType,"unit-tube-exit");
        cross(soldier,walkerType,"infantry-tube-exit");
        Scen->RandomNumber=rng;
        Frame=start;
    }
    probe.IsInLimbo=true;
    probe.Class=nullptr;
    probe.House=nullptr;
    probe.ShieldProfile=0;
    probe.ShieldData.Initialize();
    --ScenarioInit;
    GameActive=activeBefore;
    Rule->ConditionYellow=threshold;
    Map.Array[slot]=oldCell;
    Map.Array[slot+1]=oldOutlet;
    Map.PlayRect=oldRect;
    Map.LocalRect=oldLocal;
    if (priorSize<=slot+1) Map.Array.Resize(priorSize);
};
