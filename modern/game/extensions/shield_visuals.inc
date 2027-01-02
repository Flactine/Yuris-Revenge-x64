// SPDX-License-Identifier: GPL-3.0-or-later
// Included by shields.inc in GameExtensions::Shield.
static const Profile* DisplayProfile(const TechnoClass& unit,int& hp,bool pips) {
    const auto* p=View(unit,hp);
    if (!p || p->rule.maximum<=0) return nullptr;
    if (hp<=0 && (!IsRespawnable(unit,*p) || (pips && p->full.rule.maximum && p->full.visual.hide))) return nullptr;
    return p;
}
static const YR_HealthBarStyleV1& BarStyle(const TechnoClass& unit,const Profile& p) {
    if (!p.bar.length && !carrierBars.empty()) {
        const auto it=carrierBars.find(Key(*unit.TClass));
        if (it!=carrierBars.end()) return it->second;
    }
    return p.bar;
}
bool DrawSample(const TechnoClass& unit,Sample& out) {
    int hp{};
    const auto* p=DisplayProfile(unit,hp,false);
    if (!p) return false;
    out={hp,p->rule.maximum,p->rule.offset,BarStyle(unit,*p)};
    return true;
}
bool BracketOffset(const TechnoClass& unit,int& offset) {
    int hp{};
    const auto* p=DisplayProfile(unit,hp,true);
    if (!p) return false;
    offset=p->rule.offset;
    return true;
}
static double ShieldYellow(const PH_ShieldVisualV1& v) {
    return v.yellow>=0 ? v.yellow : Rule->ConditionYellow;
}
static double ShieldRed(const PH_ShieldVisualV1& v) {
    return v.red>=0 ? v.red : Rule->ConditionRed;
}
static const ShapeSet* Board(const char* name) {
    if (!*name) return nullptr;
    auto* art=static_cast<const ShapeSet*>(AresUI::Shape(name));
    return art && art->Get_Count()>0 && art->Get_Width()>0 && art->Get_Height()>0 ? art : nullptr;
}
bool PlanBar(const TechnoClass& unit,int buildingLength,bool hideBoard,BarPlan& bar) {
    int hp{};
    const auto* p=DisplayProfile(unit,hp,true);
    if (!p || !unit.TClass || !Rule) return false;
    const auto kind=unit.Fetch_RTTI();
    bar.building=kind==RTTI_BUILDING;
    bar.infantry=kind==RTTI_INFANTRY;
    if (bar.building ? buildingLength<=0 : !bar.infantry && kind!=RTTI_UNIT && kind!=RTTI_AIRCRAFT) return false;
    bar.pips=static_cast<const ShapeSet*>(ObjectTypeClass::PipShapes);
    if (!bar.pips || bar.pips->Get_Count()<=0) return false;
    const auto& v=p->full.visual;
    const bool full=p->full.rule.maximum>0;
    bar.length=bar.building ? buildingLength : bar.infantry ? 8 : 17;
    bar.rows=1;
    bar.board=nullptr;
    if (!bar.building) {
        bar.offset=int64_t(unit.TClass->PixelSelectionBracketDelta)+p->rule.offset;
        const auto& style=BarStyle(unit,*p);
        if (!bar.infantry && style.length>=2 && style.length<=62 && unsigned(style.rows)<=5) {
            if (const auto* art=Board(style.board)) {
                bar.board=art;
                bar.length=style.length;
                bar.rows=style.rows;
            }
        }
        bar.boardFrame=0;
        if (!unit.IsSelected || hideBoard) bar.board=nullptr;
        else if (!bar.board) {
            if (full) bar.board=Board(v.background);
            if (!bar.board) bar.board=static_cast<const ShapeSet*>(ObjectTypeClass::SelectShapes);
            if (bar.board && bar.board->Get_Count()>0) {
                const int n=bar.board->Get_Count();
                bar.boardFrame=(n>2 ? 2 : 0)+int(bar.infantry);
                if (bar.boardFrame>=n) bar.boardFrame=n>1 ? 1 : 0;
            } else bar.board=nullptr;
        }
    }
    bar.filled=OfflineShield(unit,*p) ? 0 : PipCount(hp,p->rule.maximum,bar.length);
    const auto fallback=bar.building ? 5 : 16;
    const auto frames=bar.pips->Get_Count();
    bar.frame=fallback;
    bar.empty=full && unsigned(v.empty)<unsigned(frames) ? v.empty : 0;
    if (full) {
        const auto* colors=bar.building ? v.building : v.pips;
        if (hp>ShieldYellow(v)*p->rule.maximum && colors[0]!=-1) bar.frame=colors[0];
        else if (hp>ShieldRed(v)*p->rule.maximum && (colors[1]!=-1 || colors[0]!=-1))
            bar.frame=colors[1]!=-1 ? colors[1] : colors[0];
        else if (colors[2]!=-1 || colors[0]!=-1) bar.frame=colors[2]!=-1 ? colors[2] : colors[0];
    } else if (!bar.building && frames>19) bar.frame=19;
    if (unsigned(bar.frame)>=unsigned(frames)) bar.frame=fallback;
    return !bar.filled || bar.frame<frames;
}

void OverlayTint(const TechnoClass& unit,unsigned view,unsigned short& color,int& delta) noexcept {
    if (!unit.ShieldProfile || unit.ShieldData.HP<=0 || unit.DestructionSettled) return;
    const auto* p=Find(unit.ShieldProfile);
    if (!p || !p->full.rule.maximum || OfflineShield(unit,*p)) return;
    const auto& v=p->full.visual;
    if (view>=3 ? v.tint_houses!=15 : !(v.tint_houses&(1<<view))) return;
    if (v.tint[0]>=0 && v.tint[1]>=0 && v.tint[2]>=0) {
        const auto rgb=[](int c) { return (std::min)(c,255); };
        color|=static_cast<unsigned short>(((rgb(v.tint[0])>>3)<<11) |
            ((rgb(v.tint[1])>>2)<<5) | (rgb(v.tint[2])>>3));
    }
    if (v.tint_intensity && std::isfinite(v.tint_intensity))
        delta=int(std::clamp<int64_t>(int64_t(delta)+int(std::clamp(v.tint_intensity,-4.,4.)*1000.),-4000,4000));
}

void ForgetIdle(TechnoClass& unit) noexcept {
    if (!unit.ShieldAnimation) return;
    idleVisuals.erase(unit.ShieldAnimation);
    unit.ShieldAnimation=0;
}
void RestoreIdle(TechnoClass& unit) {
    const auto* anim=YR::Visuals::Attached(unit.ShieldAnimation);
    if (anim && anim->OwnerObject==&unit && !anim->TimeToDie) idleVisuals.insert(unit.ShieldAnimation);
    else ForgetIdle(unit);
}
static void RetireIdle(AnimClass& anim) {
    // AnimClass::AI owns deletion, including paused and ping-pong loops.
    anim.TimeToDie=true;
    anim.Invisible=true;
    anim.RemainingIterations=1;
}
static void EndIdle(TechnoClass& unit) {
    if (!unit.ShieldAnimation) return;
    auto* anim=YR::Visuals::Attached(unit.ShieldAnimation);
    if (anim && anim->OwnerObject==&unit) RetireIdle(*anim);
    ForgetIdle(unit);
}
static void ClearVisuals() {
    // Only at session teardown. Each owned animation has a separate
    // native lifetime, so clearing the ID set alone would strand its loop.
    for (const int id:idleVisuals) {
        auto* anim=YR::Visuals::Attached(id);
        if (!anim || !anim->OwnerObject->Is_Techno()) continue;
        auto& owner=*static_cast<TechnoClass*>(anim->OwnerObject);
        if (owner.ShieldAnimation!=id) continue;
        owner.ShieldAnimation=0;
        RetireIdle(*anim);
    }
    idleVisuals.clear();
}
static bool HiddenAnimations(const TechnoClass& unit) {
    return unit.Layer==LAYER_UNDERGROUND ||
        (unit.Is_Foot() && static_cast<const FootClass&>(unit).CurrentTube>=0);
}
static int IdleVariant(const TechnoClass& unit,const Profile& p,double ratio) {
    const auto& v=p.full.visual;
    if (!p.full.rule.maximum || !Rule) return 0;
    const auto variant=[&](int start) {
        if (*v.idle[start+2] && ratio<=ShieldRed(v)) return start+2;
        if (*v.idle[start+1] && ratio<=ShieldYellow(v)) return start+1;
        return start;
    };
    if (unit.TClass && unit.TClass->MaxStrength>0 &&
            unit.Strength<=Rule->ConditionYellow*unit.TClass->MaxStrength) {
        const int damaged=variant(3);
        if (*v.idle[damaged]) return damaged;
    }
    return variant(0);
}
static const char* IdleName(const TechnoClass& unit,const Profile& p,double ratio) {
    return p.full.rule.maximum ? p.full.visual.idle[IdleVariant(unit,p,ratio)] : p.idle.animation;
}
// GeneralUtils::HasHealthRatioThresholdChanged. Shield HP changes have
// their own UpdateIdleAnim call, including the step before BreakShield.
static bool ThresholdChanged(double oldRatio,double newRatio) {
    if (oldRatio==newRatio) return false;
    if (oldRatio>Rule->ConditionYellow && newRatio<=Rule->ConditionYellow) return true;
    if (oldRatio<=Rule->ConditionYellow && oldRatio>Rule->ConditionRed &&
        (newRatio<=Rule->ConditionRed || newRatio>Rule->ConditionYellow)) return true;
    return oldRatio<=Rule->ConditionRed && newRatio>Rule->ConditionRed;
}
static bool SpawnVisual(TechnoClass& unit,int id,const Coord& at,bool idle) {
    if (unsigned(id)>=unsigned(AnimTypes.Count())) return true;
    auto* type=AnimTypes[id];
    if (!type || (type->End<0 && !type->Get_Image_Data())) return true;
    const YR::Common::Combat::Engine::Identity owner(&unit);
    const auto alive=[&] {
        return owner.Matches(&unit) && unit.IsActive && (!unit.IsInLimbo || Battle::PassengerHit(unit)) &&
            !unit.DestructionSettled && unit.Strength>0;
    };
    const int key=unit.ShieldProfile;
    // Use the native delayed-start constructor. Start can detonate a
    // resource and reenter shield handling, so publish ownership first.
    auto* anim=new AnimClass(type,at,1);
    if (!anim) return true;
    if (anim->IsInLimbo || !alive() ||
        (idle && (unit.ShieldProfile!=key || unit.ShieldAnimation))) {
        anim->Release();
        return alive();
    }
    if (idle) {
        anim->RemainingIterations=UCHAR_MAX;
        anim->Owner=unit.House;
        Battle::BindInvoker(*anim,&unit,unit.House);
    } else Battle::BindOwnedAnimation(*anim,&unit,unit.House);
    anim->Attach_To(&unit);
    if (idle) {
        unit.ShieldAnimation=anim->Fetch_ID();
        idleVisuals.insert(unit.ShieldAnimation);
    }
    anim->LoopDelay=0;
    anim->Start();
    return alive();
}
static bool Idle(TechnoClass& unit,const Profile* p,bool update=false) {
    if (!p || (!update && unit.ShieldData.HP<=0) || !unit.IsActive || unit.IsInLimbo || unit.IsInTransport || unit.IsSinking ||
        unit.DestructionSettled || unit.Strength<=0 || HiddenAnimations(unit)) {
        EndIdle(unit);
        return true;
    }
    const bool full=p->full.rule.maximum>0;
    const auto& v=p->full.visual;
    const bool offline=OfflineShield(unit,*p),temporal=unit.TemporalTargetingMe!=nullptr;
    const int powerAction=offline ? (full ? v.offline_action : 1) : 0;
    const int timeAction=temporal ? (full ? v.temporal_action : p->idle.temporal_action) : 0;
    if (powerAction==1 || timeAction==1) { EndIdle(unit); return true; }
    auto* anim=unit.ShieldAnimation ? YR::Visuals::Attached(unit.ShieldAnimation) : nullptr;
    if (anim && (anim->OwnerObject!=&unit || anim->TimeToDie)) { EndIdle(unit); anim=nullptr; }
    if (anim) {
        anim->Paused=powerAction>=3 || timeAction>=3;
        anim->UnderTemporal=powerAction==2 || powerAction==4 || timeAction==2 || timeAction==4;
        if (anim->Owner!=unit.House || anim->AnimationInvoker!=&unit) {
            anim->Owner=unit.House;
            Battle::BindInvoker(*anim,&unit,unit.House);
        }
        if (!update && unit.Cloak!=CLOAKED && unit.Cloak!=CLOAKING) return true;
    } else if (offline || temporal) return true;
    const int slot=IdleVariant(unit,*p,double(unit.ShieldData.HP)/p->rule.maximum);
    const auto* name=full ? v.idle[slot] : p->idle.animation;
    if (!*name) { EndIdle(unit); return true; }
    auto& id=p->idleTypes[slot];
    if (id==-2) {
        id=_stricmp(name,"none") ? Battle::TileAnimation(-1,name) : -1;
        if (id>=0) p->detachOnCloak[slot]=ArtINI.Get_Bool(name,"DetachOnCloak",true);
    }
    if (unsigned(id)>=unsigned(AnimTypes.Count()) || !AnimTypes[id] ||
        ((unit.Cloak==CLOAKED || unit.Cloak==CLOAKING) && p->detachOnCloak[slot])) {
        EndIdle(unit);
        return true;
    }
    if (anim && (!update || anim->Type==AnimTypes[id])) return true;
    if (anim) EndIdle(unit);
    return SpawnVisual(unit,id,unit.PositionCoord,true);
}

static bool ShieldEffect(TechnoClass& unit,const Profile& p,const Policy* policy,
                         int stage,int damage,const WarheadTypeClass* wh) {
    if (!Scen || !p.full.rule.maximum || !unit.IsActive || (unit.IsInLimbo && !Battle::PassengerHit(unit))) return true;
    const auto& fx=p.full.visual.fx;
    const auto* impact=policy && policy->complete ? &policy->full.fx : nullptr;
    if (!stage && damage>0 && fx.flash && (!impact || impact->flash)) {
        unsigned mask=1;
        if (!fx.flash_black) {
            if (!fx.flash_red) mask=2;
            if (!fx.flash_green) mask|=4;
            if (!fx.flash_blue) mask|=8;
        }
        // Combat_Lighting scales by << 6 before clamping its radius.
        const int size=int((std::min)(int64_t(INT_MAX>>6),fx.flash_size>=0 ?
            int64_t(fx.flash_size) : int64_t(damage)*2));
        Combat_Lighting(unit.PositionCoord,size,wh,true,mask);
    }
    if ((stage!=2 && HiddenAnimations(unit)) || (!stage && impact && impact->skip_hit)) return true;
    const auto names=[stage](const PH_ShieldFXV1& source) {
        return stage==1 ? source.break_anim : stage==2 ? source.respawn_anim : source.hit_anim;
    };
    auto art=impact ? names(*impact) : PH_ShieldNamesV1{};
    if (!art.count) art=names(fx);
    if (!art.names || !art.count || art.count>256) return true;
    // CopyFx already validated the full list at bind time. As in Mix
    // CreateRandomAnim, draw once then resolve only the chosen entry.
    const int pick=art.count==1 ? 0 : Scen->RandomNumber(0,int(art.count)-1);
    const int id=Battle::TileAnimation(-1,art.names[pick]);
    return id<0 || SpawnVisual(unit,id,stage ? unit.PositionCoord : unit.As_Coord(),false);
}
