// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "factory_overlay.h"
#include "yrpp_b2_followup_access.h"
#include "service_lookup.h"
#include "line_job.h"
#include "production_lines.h"
#include "core_delivery.h"
#include "upgrade_work.h"
#include "game/ares_ui.h"
#include "building.h"
#include "builtype.h"
#include "house.h"
#include "houstype.h"
#include "globals.h"
#include "session.h"
#include "factory.h"
#include "shapeset.h"
#include "super.h"
#include "temporal.h"
#include <cstring>
#include <algorithm>

namespace GameExtensions::FactoryOverlay {
namespace {
YR_FactoryStyleV1 style{};
const ShapeSet* art{};
uint64_t revision{}, extraRevision{};
struct Meter { YR_FactoryStyleV1 style; const ShapeSet* art; };
Meter meters[YR_PROGRESS_BUILDING_TEMPORAL+1]{};

const YR_FactoryBarsV1* Service() {
    return Lookup<YR_FactoryBarsV1>(YR_FACTORY_BARS_SERVICE,1);
}
int Read(FactoryClass* f) {
    // Core orders are grouped by their original producer through deployment.
    if (f && (Core::Fabricating(*f) || Core::Delivery(*f))) return -1;
    return f && f->Get_Object() ? std::clamp(f->Completion(),0,int(FactoryClass::STEP_COUNT)) : -1;
}
bool Progress(const BuildingClass& b,bool independent,int& first,int& second) {
    if (independent) {
        const auto* api=Lookup<YR_ProducerProgressV1>(YR_PRODUCER_PROGRESS_SERVICE,1);
        if (!api || !api->read) return false;
        YR_ProgressInputV1 in{1,{Lines::ProgressLane(b,0),Lines::ProgressLane(b,1)},{-1,-1,-1}};
        for (int slot:in.order) {
            if (unsigned(slot)>=3) continue;
            auto* f=LineJob::Slot(b,slot);
            if (f && f->Get_House()==b.House) in.slots[slot]=Read(f);
        }
        return api->read(&in,&first,&second)!=0;
    }
    if (b.Class->ToBuild==RTTI_NONE) return false;
    auto& h=*b.House;
    if (!h.Is_Human_Player()) {
        first=Read(b.Factory);
        int plugin=-1;
        if (b.Class->ToBuild==RTTI_BUILDINGTYPE) UpgradeWork::DefenseProduct(h,&plugin);
        if (b.Class->ToBuild==RTTI_BUILDINGTYPE && (h.Primary_ForDefenses || plugin>=0) &&
            (b.Factory || (h.ConYards.Count() && h.ConYards[0]==&b))) {
            second=Read(h.Primary_ForDefenses);
            if (second<0 || (plugin>=0 && B2::Choose(YR_B2_DEFENSE_BAR,h.HeapID,b.Fetch_ID(),second,plugin,0)))
                second=plugin;
            if (b.Factory==h.Primary_ForDefenses)
                first=h.BuildingFactory!=b.Factory ? Read(h.BuildingFactory) : -1;
        }
    } else {
        if (!b.IsLeader) return false;
        first=Read(h.Fetch_Factory(b.Class->ToBuild,b.Class->Naval,0));
        if (b.Class->ToBuild==RTTI_BUILDINGTYPE) second=Read(h.Primary_ForDefenses);
    }
    return true;
}
}

bool Available() {
    const auto* api=Service();
    return api && api->configure;
}
void Configure(const YR_SidebarConfigV2* cfg) {
    style={};
    revision=0;
    art=nullptr;
    extraRevision=0;
    // At scenario bind or withdrawal only. Seven independent optional styles,
    // copied once so rendering never calls a provider or parses a name.
    for (auto& m:meters) m={};
    const auto* api=cfg ? Service() : nullptr;
    if (!api || !api->configure) return;
    if (api->struct_size>=sizeof(YR_ProgressBarsV1)) {
        const auto* raw=GameModule().FindService(YR_FACTORY_BARS_SERVICE,1,sizeof(YR_ProgressBarsV1));
        const auto* ext=raw==api ? static_cast<const YR_ProgressBarsV1*>(raw) : nullptr;
        if (ext && ext->style) for (int kind=YR_PROGRESS_SUPER;kind<=YR_PROGRESS_BUILDING_TEMPORAL;++kind) {
            YR_FactoryStyleV1 v{};
            try { ext->style(cfg,kind,&v); } catch (...) { continue; }
            if (v.enabled!=1 || unsigned(v.visibility)>7 || v.frame<0 ||
                v.x < -32768 || v.x>32767 || v.y < -32768 || v.y>32767 ||
                !std::memchr(v.shape,0,sizeof(v.shape))) continue;
            const auto* shape=!*v.shape || !_stricmp(v.shape,"pips.shp") ?
                static_cast<const ShapeSet*>(ObjectTypeClass::PipShapes) :
                static_cast<const ShapeSet*>(AresUI::Shape(v.shape));
            if (!shape && *v.shape && _stricmp(v.shape,"pips.shp")) continue;
            meters[kind]={v,shape};
            extraRevision=GameModule().ServiceRevision();
        }
    }
    try { api->configure(cfg,&style); } catch (...) { style={}; return; }
    style.shape[sizeof(style.shape)-1]=0;
    if (!style.enabled) return;
    if (!*style.shape || !_stricmp(style.shape,"pips.shp"))
        art=static_cast<const ShapeSet*>(ObjectTypeClass::PipShapes);
    else {
        art=static_cast<const ShapeSet*>(AresUI::Shape(style.shape));
        if (!art) art=static_cast<const ShapeSet*>(ObjectTypeClass::PipShapes);
    }
    revision=GameModule().ServiceRevision();
}

bool HasExtras() { return extraRevision && extraRevision==GameModule().ServiceRevision(); }
int Extra(const TechnoClass& u,ExtraBars& out) {
    if (!extraRevision || extraRevision!=GameModule().ServiceRevision() || !u.TClass || !u.House ||
        !u.IsActive || u.IsInLimbo || u.Strength<=0 || u.DestructionSettled) return 0;
    const auto* b=u.Fetch_RTTI()==RTTI_BUILDING ? static_cast<const BuildingClass*>(&u) : nullptr;
    if (!b && !u.Is_Foot()) return 0;
    int count=0;
    auto add=[&](int kind,int64_t value,int64_t total) {
        const auto& m=meters[kind];
        const auto& v=m.style;
        if (!v.enabled || total<=0 || value<0) return;
        if (!Session.MultiplayerObserver && (!PlayerPtr ||
            !(v.visibility & (u.House==PlayerPtr ? 1 : u.House->Is_Ally(PlayerPtr) ? 2 : 4)))) return;
        const int length=b ? (std::clamp)(b->Class->Height(false),1,32)*15/2 :
            u.Fetch_RTTI()==RTTI_INFANTRY ? 8 : 17;
        auto& row=out.rows[count++];
        row={m.art,v.frame,v.x,v.y,length,1};
        row.filled[0]=int(((std::min)(total,value)*length+total-1)/total);
    };
    if (b && meters[YR_PROGRESS_SUPER].style.enabled) {
        const auto slot=b->Class->SuperWeapon;
        if (unsigned(slot)<unsigned(b->House->SuperWeapon.Count())) {
            auto* power=b->House->SuperWeapon[slot];
            if (power && power->Class && power->IsPresent && !power->IsReady) {
                const int total=power->GetRechargeTime();
                add(YR_PROGRESS_SUPER,int64_t(total)-power->Control.Value(),total);
            }
        }
    }
    const auto& timer=u.IronCurtainTimer;
    if (timer.Is_Active()) {
        const int left=timer.Value();
        if (left>0) add(b ? (u.ForceShielded ? YR_PROGRESS_BUILDING_FORCE : YR_PROGRESS_BUILDING_IRON) :
            (u.ForceShielded ? YR_PROGRESS_UNIT_FORCE : YR_PROGRESS_UNIT_IRON),
            left,int64_t(left)+timer.BasicTimerClass<FrameTimerClass>::Value());
    }
    if (const auto* t=u.TemporalTargetingMe; t && t->Target==&u && t->WarpRemaining>0)
        add(b ? YR_PROGRESS_BUILDING_TEMPORAL : YR_PROGRESS_UNIT_TEMPORAL,
            t->WarpRemaining,int64_t(u.TClass->MaxStrength)*10);
    return count;
}

bool Plan(const BuildingClass& b,Bars& out) {
    out={};
    if (!revision || revision!=GameModule().ServiceRevision() || !b.Class || !b.House ||
        !b.House->Class || b.House->Class->IsMultiplayPassive || b.IsInLimbo || !b.IsActive || b.Strength<=0)
        return false;
    if (!Session.MultiplayerObserver) {
        if (!PlayerPtr) return false;
        const int relation=b.House==PlayerPtr ? 1 : b.House->Is_Ally(PlayerPtr) ? 2 : 4;
        if (!(style.visibility & relation)) return false;
    }
    int first=-1,second=-1;
    const bool independent=Lines::Independent(b);
    if (!Progress(b,independent,first,second) && independent) return false;
    Core::ProducerProgress(b,independent,first,second);
    if (first<0 && second<0) return false;
    const int length=b.Class->Height(false)*15/2;
    if (length<=0) return false;
    out.shape=art;
    out.frame=style.frame;
    out.x=style.x;
    out.y=style.y;
    out.length=length;
    for (int value:{first,second}) {
        if (value<0) continue;
        out.filled[out.count++]=int(double((std::min)(value,int(FactoryClass::STEP_COUNT))) /
            double(FactoryClass::STEP_COUNT) * length);
    }
    return true;
}
}
