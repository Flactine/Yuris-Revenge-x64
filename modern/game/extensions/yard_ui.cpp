// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "yard_ui.h"
#include "service_lookup.h"
#include "game/common_house.h"
#include "scenario.h"
#include "session.h"
#include "side.h"
#include "builtype.h"
#include "dsurface.h"
#include <vector>
#include <algorithm>

namespace GameExtensions::Yard {
namespace {
const YR_YardSkinV1* Api()
{
    return Lookup<YR_YardSkinV1>(YR_YARD_SKIN_SERVICE, 1);
}
int pending = -2;
uint64_t configured{};
uint32_t tick{};
YR_YardFrameV1 frame{};
int boundary = -1;
bool Active()
{
    return configured && configured == GameModule().ServiceRevision() && !Session.MultiplayerObserver;
}
}
bool Available() { return Api() != nullptr; }

void Configure(const YR_SidebarConfigV2* config)
{
    configured = 0;
    boundary = -1;
    int opening = pending;
    pending = -2;
    auto* api = Api();
    if (!api || !api->configure) return;
    if (!config || Session.MultiplayerObserver || !Scen || !PlayerPtr) {
        api->configure(api->state,nullptr,-1,nullptr,0);
        return;
    }
    // Read side names once, while the map INI is still borrowed.
    std::vector<const char*> names;
    names.reserve(Sides.Count());
    for (int i = 0; i < Sides.Count(); ++i) names.push_back(Sides[i] ? Sides[i]->Name() : "");
    if (api->configure(api->state,config,Scen->PlayerSideIndex,names.data(),uint32_t(names.size()))) {
        configured = GameModule().ServiceRevision();
        if (opening >= -1) MapAction(opening);
    }
}

void MapAction(int side)
{
    if (side < -1 || side >= Sides.Count() || Session.MultiplayerObserver) return;
    auto* api = Api();
    if (!api || !api->request) return;
    if (!configured) pending = side;
    else if (Active()) api->request(api->state,GetTickCount(),YR_YARD_MAP,nullptr,side);
}

void Building(const BuildingClass& yard, bool primary)
{
    if (!Active() || !PlayerPtr || yard.House != PlayerPtr || !yard.Class || yard.IsInLimbo ||
        !yard.IsActive || yard.Class->ToBuild != RTTI_BUILDINGTYPE) return;
    auto* api = Api();
    if (api && api->request)
        api->request(api->state,GetTickCount(),primary ? YR_YARD_PRIMARY : YR_YARD_SELECT,yard.Class->Name(),-1);
}

void BeginFrame(unsigned now, int height)
{
    boundary = -1;
    if (!Active() || height <= 0) return;
    auto* api = Api();
    if (!api || !api->frame || !api->frame(api->state,now,&frame) ||
        frame.from == frame.to || frame.progress < 0 || frame.progress >= 1000) return;
    tick = now;
    // First destination row not yet revealed. The 62-pixel tail exits below the HUD.
    boundary = (std::max)(0,int((int64_t(height)+62)*frame.progress/1000)-3);
}

int Source(int target)
{
    return boundary >= 0 && frame.to == target ? frame.from : -1;
}

int Boundary(int previous, int target)
{
    return boundary >= 0 && previous == frame.from && target == frame.to ? boundary : -1;
}

void Blit(Surface& dst, Surface& next, Surface* previous, int edge,
    int x, int y, int width, int height, int sourceX, int sourceY, int sourceWidth)
{
    const int split = edge >= 0 && previous && next.Get_Width() == previous->Get_Width() &&
        next.Get_Height() == previous->Get_Height() ? std::clamp(edge-y,0,height) : height;
    const int w = sourceWidth ? sourceWidth : width;
    if (split) dst.Blit_From(Rect(x,y,width,split),next,Rect(sourceX,sourceY,w,split),true,true);
    if (split < height) dst.Blit_From(Rect(x,y+split,width,height-split),*previous,
        Rect(sourceX,sourceY+split,w,height-split),true,true);
}

void Decorate(Surface& dst, int x, int y, int width, int height)
{
    if (boundary < 0 || boundary < y || boundary > y+height+62 || !Active()) return;
    auto* api = Api();
    if (!api || !api->decorate || dst.Bytes_Per_Pixel() != 2 ||
        DSurface::Build_Hicolor_Pixel(0,255,0) != 0x07e0) return;
    const Rect r = Intersect(Rect(x,y,width,height),dst.Get_Rect());
    if (!r.Is_Valid()) return;
    if (auto* pixels = static_cast<uint16_t*>(dst.Lock(r.TopLeft))) {
        const int stride = dst.Stride();
        if (stride > 0 && !(stride&1) && stride/2 >= r.X + r.Width)
            api->decorate(api->state,tick,pixels,stride/2,r.Width,r.Height,boundary-1-r.Y);
        dst.Unlock();
    }
}
}
