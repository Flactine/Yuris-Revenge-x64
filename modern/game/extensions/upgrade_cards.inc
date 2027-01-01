// SPDX-License-Identifier: GPL-3.0-or-later
namespace GameExtensions::UpgradeCards {
namespace {
constexpr unsigned slot=YR::Display::BattleHud::UpgradeSlot;
Rect bounds(0,0,0,0);
int hostId=-1,pageHost=-1,page=0;
struct Input {
    YR::Common::TechnoRef host;
    Rect bounds{0,0,0,0};
    int page{},pages{},offset{};
    std::vector<int> products;
};
YR::Display::HudInputs<Input> inputs;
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
bool InputHit(int x,int y)
{
    const auto* frame=inputs.Shown();
    return frame && frame->bounds.Is_Point_Within(Point2D(x,y));
}
bool Mouse(int x,int y,bool cancel)
{
    const auto* frame=inputs.Shown();
    if (!frame || !frame->bounds.Is_Point_Within(Point2D(x,y))) return false;
    auto* host=Selected();
    if (!host || YR::Common::Resolve(frame->host).object!=host || host->House!=PlayerPtr ||
        host->Fetch_ID()!=pageHost || frame->page!=page) return true;
    const int column=(x-frame->bounds.X)/60;
    const bool paged=frame->pages>1;
    if (paged && (column==0 || column==int(frame->products.size())+1)) {
        page=(page+(column?1:frame->pages-1))%frame->pages;
        Hide();
    } else {
        const int index=column-int(paged);
        if (unsigned(index)>=frame->products.size()) return true;
        const int slot=frame->offset+index;
        const auto* option=UpgradeWork::Option(*host,slot);
        if (option && option->Fetch_Heap_ID()==frame->products[index])
            UpgradeWork::Choose(*host,slot,cancel);
    }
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
    const int capacity=HudWidth()/60;
    if (capacity<3) return;
    if (pageHost!=host->Fetch_ID()) { pageHost=host->Fetch_ID(); page=0; }
    int pageCount{},offset{};
    const int count=UpgradeWork::Page(row.count,capacity,page,pageCount,offset);
    if (!count) return;
    const bool paged=pageCount>1;
    const int width=60*(count+2*int(paged));
    const int left=std::clamp(at.X+row.x-width/2,0,HudWidth()-width);
    const int top=at.Y+row.y-24;
    if (count<=0 || top<TacticalRect.Y || top+48>HudHeight()) return;
    const auto source=YR::Display::battleCapture.Read();
    auto* const owner=PlayerPtr;
    auto& frame=inputs.Begin();
    frame.bounds=Rect(0,0,0,0);
    try {frame.products.resize(count);} catch (const std::bad_alloc&) {return;}
    frame.host=YR::Common::Reference(*host);
    frame.page=page;
    frame.pages=pageCount;
    frame.offset=offset;
    frame.bounds=bounds=Rect(left,top,width,48);
    const int x=left+(paged ? 60 : 0);
    if (paged) {
        for (int side:{-1,1}) {
            const int mid=side<0 ? left+30 : left+width-30;
            dst->Fill_Rect(Rect(mid-30,top,60,48),0x1082);
            for (int d=-9;d<=9;++d)
                dst->Fill_Rect(Rect(mid+side*(4-std::abs(d)),top+24+d,3,1),0xffff);
        }
    }
    hostId=host->Fetch_ID();
    // Only visible cells of the single selection require drawing. Revalidate
    // the host identity and rules on click instead of retaining any pointers.
    for (int i=0;i<count;++i) {
        auto* product=UpgradeWork::Option(*host,offset+i);
        frame.products[i]=product ? product->Fetch_Heap_ID() : -1;
        const Rect box(x+60*i,top,60,48);
        dst->Fill_Rect(box,0x1082);
        if (!product) continue;
        const auto& type=*product;
        const auto fallback=GameExtensions::Battle::Cameo::Resolve(type.Icon.Image(false),
            static_cast<const ShapeSet*>(type.CameoData),PlayerPtr,type.Fetch_RTTI(),type.Fetch_Heap_ID());
        // Resolving missing art may enter an extension. A replacement
        // capture owns its own vector and may have resized the same bank.
        if (YR::Display::battleCapture.Read()!=source || PlayerPtr!=owner) return;
        if (auto* image = fallback.picture) {
            dst->Blit_From(box,*image,image->Get_Rect(),false,true);
        } else {
            auto* art = fallback.shape;
            auto* palette = AresUI::Palette(type.Icon.palette,CameoDrawer);
            if (art && palette && art->Get_Count())
                Draw_Shape(*dst,*palette,art,fallback.frame,Point2D(0,0),box,SHAPE_WIN_REL);
            else {
                const Point2D at(1,14);
                Simple_Text_Print_Wide(type.UIName,dst,&box,&at,0xffff,TBLACK,
                    TextPrintType(TPF_8POINT|TPF_FULLSHADOW),1);
            }
        }
        if (!UpgradeWork::CardBuildable(*host,type))
            dst->Fill_Rect_Trans(box,RGBClass(0,0,0),65);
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
    PublishHud(left,top,bounds.Width,48,slot);
}
}
