// SPDX-License-Identifier: GPL-3.0-or-later
#include "selection_visuals.h"
#include "tactical.h"
#include "_surface.h"
#include "game/ares_csf.h"

namespace GameExtensions::SelectionVisuals {
int Relation(const HouseClass* owner,int viewer) {
    if (!owner || !owner->Class || owner->Class->IsMultiplayPassive) return 3;
    const auto* h=unsigned(viewer)<unsigned(Houses.Count()) ? Houses[viewer] : PlayerPtr;
    if (h==owner || (h && h==PlayerPtr && owner->Is_Player_Control())) return 0;
    return h && h->Is_Ally(owner) ? 1 : 2;
}

void Toggle(bool colors) {
    if (!config.active || !RulesActive()) return;
    if (colors) {
        config.unified=!config.unified;
        Map.Complete_Radar_Refresh();
    } else if (config.toggleable && !config.permanent) {
        config.enabled=!config.enabled;
        const auto* text=config.enabled ?
            AresCSF::CommandText("MSG:ShowCameoEnabled",L"Passenger icons enabled",L"\u4e58\u5458\u56fe\u6807\u5df2\u5f00\u542f") :
            AresCSF::CommandText("MSG:ShowCameoDisabled",L"Passenger icons disabled",L"\u4e58\u5458\u56fe\u6807\u5df2\u5173\u95ed");
        if (PlayerPtr) Session.Messages.Add_Message(nullptr,0,text,PlayerPtr->Scheme,TextPrintType(0x4046),0xe1,false);
    }
}

static const Style& MemberStyle(const TechnoTypeClass* type) {
    const auto it=config.styles.find(type);
    return it==config.styles.end() ? config.defaults : it->second;
}

void DrawMembers(const TechnoClass& unit,Tactical& tactical,int x,int y) {
    if (!config.active || !unit.TClass || !CompositeSurface ||
        (!Session.MultiplayerObserver && (!PlayerPtr || !unit.House || !unit.House->Is_Ally(PlayerPtr)))) return;
    const auto& style=MemberStyle(unit.TClass);
    if (!style.show || (style.show<0 && !config.permanent && (!config.toggleable || !config.enabled))) return;
    const auto* b=unit.Fetch_RTTI()==RTTI_BUILDING ? static_cast<const BuildingClass*>(&unit) : nullptr;
    const auto& cargo=b ? b->Passenger_Cargo() : unit.Cargo;
    if (!cargo.How_Many() && (!b || !b->Occupants.Count())) return;

    // Only the single visible selection is visited. Preserve first occurrence order.
    // No object, sprite or palette pointer is retained across frames.
    struct Icon {
        const TechnoTypeClass* type;
        int count{},x{},y{},w=60,h=48,frame{};
        Surface* picture{};
        const ShapeSet* shape{};
    };
    std::vector<Icon> icons;
    std::unordered_map<const TechnoTypeClass*,size_t> index;
    auto add=[&](const TechnoClass* member) {
        if (!member || !member->TClass) return;
        auto [it,inserted]=index.try_emplace(member->TClass,icons.size());
        if (inserted) icons.push_back({member->TClass});
        ++icons[it->second].count;
    };
    const ObjectClass* item=cargo.Attached_Object();
    for (int n=cargo.How_Many();item && n>0 && item->Is_Foot();--n,item=item->Next)
        add(static_cast<const FootClass*>(item));
    if (b) {
        std::reverse(icons.begin(),icons.end());
        for (size_t i=0;i<icons.size();++i) index[icons[i].type]=i;
        for (int i=0;i<b->Occupants.Count();++i) add(b->Occupants[i]);
    }
    if (icons.empty()) return;
    if (b) {
        const auto dim=unit.TClass->Lepton_Dimensions();
        const auto d=tactical.Coord_To_Pixel_Absolute(Coord(-dim.X/2,dim.Y/2,dim.Z));
        const int h=b->Class->Height(false),length=h*7+h/2;
        x+=d.X+3+length*4;
        y+=d.Y+4-length*2;
    } else {
        const bool infantry=unit.Fetch_RTTI()==RTTI_INFANTRY;
        x+=1+infantry;
        y-=28-infantry;
    }
    x+=style.bottom.x;
    y+=style.bottom.y+unit.TClass->PixelSelectionBracketDelta;
    int top=y;
    const int size=static_cast<int>(icons.size());
    for (int i=0;i<size;++i) {
        auto& icon=icons[i];
        const auto& custom=MemberStyle(icon.type);
        if (!custom.shape.empty()) icon.shape=static_cast<const ShapeSet*>(AresUI::Shape(custom.shape.c_str()));
        if (icon.shape && icon.shape->Get_Count()>0) {
            icon.w=icon.shape->Get_Width();
            icon.h=icon.shape->Get_Height();
            icon.frame=Frame%icon.shape->Get_Count();
        } else if (!custom.picture.empty() && (icon.picture=AresUI::Picture(custom.picture.c_str()))) {
            icon.w=icon.picture->Get_Width();
            icon.h=icon.picture->Get_Height();
        } else {
            const auto& t=*icon.type;
            const auto art=Battle::Cameo::Resolve(t.Icon.Image(false),static_cast<const ShapeSet*>(t.CameoData),
                PlayerPtr,t.Fetch_RTTI(),t.Fetch_Heap_ID(),true);
            icon.picture=art.picture;
            icon.shape=art.shape;
            icon.frame=art.frame;
        }
        if (icon.w<=0 || icon.h<=0) return;
        const int col=i%style.perRow;
        if (col) {
            const auto& prev=icons[i-1];
            icon.x=prev.x+prev.w+2-(style.primary ? icon.w : prev.w)*style.overlap.x/100-style.offset.x;
            icon.y=prev.y;
        } else {
            icon.x=x;
            icon.y=y-icon.h;
            if (i) {
                const auto& lower=icons[i-style.perRow];
                icon.y=lower.y-icon.h-2+(style.primary ? icon.h : lower.h)*style.overlap.y/100+style.offset.y;
            }
        }
        top=std::min(top,icon.y);
        if (col+1==style.perRow || i+1==size) {
            const int shift=(icon.x+icon.w-x)/2;
            for (int j=i-col;j<=i;++j) icons[j].x-=shift;
        }
    }
    auto& dst=*CompositeSurface;
    const int blend=style.translucency>=75 ? SHAPE_TRANSLUCENT75 : style.translucency>=50 ?
        SHAPE_TRANSLUCENT50 : style.translucency>=25 ? SHAPE_TRANSLUCENT25 : 0;
    for (int i=0;i<size;++i) {
        const auto& a=icons[style.primary ? size-i-1 : i];
        const int ay=b ? y-a.h-(a.y-top) : a.y;
        if (ay<0 || ay>=dst.Get_Height() || a.x>=dst.Get_Width() || a.x+a.w<=0) continue;
        const Rect box(a.x,ay,a.w,a.h);
        if (a.picture) dst.Blit_From(box,*a.picture,a.picture->Get_Rect(),false,true);
        else if (a.shape && a.shape->Get_Count()>a.frame) {
            auto* drawer=AresUI::Palette(a.type->Icon.palette,CameoDrawer);
            const auto& palette=MemberStyle(a.type).palette;
            if (!palette.empty()) drawer=AresUI::Palette(palette.c_str(),drawer);
            if (drawer) Draw_Shape(dst,*drawer,a.shape,a.frame,Point2D(0,0),box,
                ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_ALPHA|blend));
        }
        wchar_t count[16]{};
        swprintf_s(count,L"%d",a.count);
        SelectedDisplay::Text(dst,count,a.x+a.w-24,ay+2,40,0x00ff00);
    }
}
} // namespace GameExtensions::SelectionVisuals
