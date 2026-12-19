// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "factory_overlay.h"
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
#include <algorithm>

namespace GameExtensions::FactoryOverlay {
namespace {
YR_FactoryStyleV1 style{};
const ShapeSet* art{};
uint64_t revision{};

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
            if (second<0) second=plugin;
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
    if (!cfg || !Available()) return;
    Service()->configure(cfg,&style);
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
