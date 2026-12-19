// SPDX-License-Identifier: GPL-3.0-or-later
namespace GameExtensions::UpgradeCards {
namespace {
constexpr unsigned slot=YR::Display::BattleHud::UpgradeSlot;
Rect bounds(0,0,0,0);
int hostId=-1,offset=0;
BuildingClass* Selected() {
    if (!UpgradeWork::enabled || Map.PendingObject || CurrentObject.Count()!=1) return nullptr;
    auto* object=CurrentObject[0];
    return object && object->Fetch_RTTI()==RTTI_BUILDING ? static_cast<BuildingClass*>(object) : nullptr;
}
}
void Hide()
{
    if (hostId<0) return;
    if (!SeparateHud() && TacticalMap) TacticalMap->Register_Dirty_Area(bounds-TacticalRect.TopLeft,false);
    YR::Display::battleHud.mask&=~(1u<<slot);
    hostId=-1;
}
bool Hit(int x,int y)
{
    return hostId>=0 && bounds.Is_Point_Within(Point2D(x,y));
}
bool Mouse(int x,int y,bool cancel)
{
    if (!Hit(x,y)) return false;
    auto* host=Selected();
    if (host && host->Fetch_ID()==hostId)
        UpgradeWork::Choose(*host,offset+(x-bounds.X)/60,cancel);
    return true;
}
void Draw()
{
    auto* host=Selected();
    if (!host || !TacticalMap || PlayerPtr->IsDefeated) return;
    const auto row=UpgradeWork::Options(*host);
    auto* dst=HudSurface();
    Point2D at;
    if (!row.count || !dst || !TacticalMap->Coord_To_Pixel(host->Center_Coord(),at)) return;
    if (YR::Display::Battlefield_Active()) {
        const auto view=YR::Display::Battlefield_View();
        if (view.width<=0 || view.height<=0) return;
        at.X=YR::Display::Battlefield_Screen_Left()+int(int64_t(at.X-view.x)*HudWidth()/view.width);
        at.Y=int(int64_t(at.Y-view.y)*YR::Display::Battlefield_Screen_Height()/view.height);
    } else at.X+=TacticalRect.X;
    at.Y+=TacticalRect.Y;
    const int left=at.X+row.x-30*row.count;
    const int top=at.Y+row.y-24;
    offset=left<0 ? (59-left)/60 : 0;
    const int x=left+60*offset;
    const int count=(std::min)(row.count-offset,(HudWidth()-x)/60);
    if (count<=0 || top<TacticalRect.Y || top+48>HudHeight()) return;
    bounds=Rect(x,top,60*count,48);
    hostId=host->Fetch_ID();
    // Only visible cells of the single selection require drawing. Revalidate
    // the host identity and rules on click instead of retaining any pointers.
    for (int i=0;i<count;++i) {
        auto* product=UpgradeWork::Option(*host,offset+i);
        const Rect box(x+60*i,top,60,48);
        dst->Fill_Rect(box,0x1082);
        if (!product) continue;
        const auto& type=*product;
        if (auto* image = type.Icon.Image(false)) {
            dst->Blit_From(box,*image,image->Get_Rect(),false,true);
        } else {
            auto* art = static_cast<const ShapeSet*>(type.CameoData);
            auto* palette = AresUI::Palette(type.Icon.palette,CameoDrawer);
            if (art && palette && art->Get_Count())
                Draw_Shape(*dst,*palette,art,0,Point2D(0,0),box,SHAPE_WIN_REL);
            else {
                const Point2D at(1,14);
                Simple_Text_Print_Wide(type.UIName,dst,&box,&at,0xffff,TBLACK,
                    TextPrintType(TPF_8POINT|TPF_FULLSHADOW),1);
            }
        }
        const auto& order=host->PluginOrder;
        if (order.type==type.Fetch_Heap_ID() && order.frames>0) {
            dst->Draw_Rect(box,0xffe0);
            auto* clock=SWBar::Effect(true);
            if (SidebarDrawer && clock && clock->Get_Count()>0) {
                const int stage=(std::min)(1+int(54LL*order.elapsed/order.frames),int(clock->Get_Count())-1);
                Draw_Shape(*dst,*SidebarDrawer,clock,stage,Point2D(0,0),box,
                    ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_TRANSLUCENT50));
            } else {
                int width=int(58LL*order.elapsed/order.frames);
                if (width) dst->Fill_Rect(Rect(box.X+1,top+43,width,4),0x07e0);
            }
        }
    }
    PublishHud(x,top,bounds.Width,48,slot);
}
}
