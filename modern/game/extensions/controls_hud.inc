// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside GameExtensions after the HUD dirty-region helper.
bool CheckControlSkin(const YR_ControlSkinV1& skin)
{
    if (!skin.file || !*skin.file) return false;
    const auto* suffix=strrchr(skin.file,'.');
    const bool pal=skin.palette && *skin.palette;
    if (!suffix) return false;
    if (!_stricmp(suffix,".pcx")) return !pal && !skin.frame && AresUI::Picture(skin.file);
    if (_stricmp(suffix,".shp")) return false;
    if (pal) {
        const auto* ext=strrchr(skin.palette,'.');
        if (!ext || _stricmp(ext,".pal") || !AresUI::Palette(skin.palette,nullptr)) return false;
    }
    auto* shape=static_cast<const ShapeSet*>(AresUI::Shape(skin.file));
    return shape && shape->Get_Count()>0 && skin.frame<unsigned(shape->Get_Count());
}
bool UIShortcut(unsigned key)
{
    if (PlatformMenuKey(key)) return true;
    if (key==VK_ESCAPE && Collections::Escape()) return true;
    auto* s=GameModule().Widgets();
    return s && !s->Empty() && UIInteractive() && s->BattleShortcut(VisibleRect.Width,HudHeight(),key);
}
namespace {
bool WidgetInput(int x,int y,int button) {
    auto* s=GameModule().Widgets();
    return s && s->BattleInput(VisibleRect.Width,HudHeight(),x,y,button,
        x>=TacticalRect.X && x<TacticalRect.X+TacticalRect.Width &&
        y>=TacticalRect.Y && y<TacticalRect.Y+TacticalRect.Height);
}
void WidgetImage(Surface& dst,const Controls::Node& n,const Rect& clip) {
    if (n.file.empty()) return;
    const auto* name=n.file.c_str();
    if (!_stricmp(strrchr(name,'.'),".pcx")) {
        if (auto* image=AresUI::Picture(name)) {
            const auto p=Controls::Anchor(n.bounds,{n.bounds.x+n.dx,n.bounds.y+n.dy,
                image->Get_Width(),image->Get_Height()},n.align);
            const auto area=Intersect(clip,Rect(p.x,p.y,p.w,p.h));
            if (area.Is_Valid())
                dst.Blit_From(area,*image,Rect(area.X-p.x,area.Y-p.y,area.Width,area.Height),false,true);
        }
        return;
    }
    auto* shp=static_cast<const ShapeSet*>(AresUI::Shape(name));
    auto* pal=AresUI::Palette(n.palette.c_str(),CameoDrawer);
    if (!pal || !shp || n.frame>=shp->Get_Count()) return;
    const auto p=Controls::Anchor(n.bounds,{n.bounds.x+n.dx,n.bounds.y+n.dy,
        shp->Get_Width(),shp->Get_Height()},n.align);
    Draw_Shape(dst,*pal,shp,n.frame,Point2D(p.x-clip.X,p.y-clip.Y),clip,SHAPE_WIN_REL);
}
void WidgetTip(Surface& dst,const Controls::Node& n,DirtyBalance& dirty) {
    auto* font=BitFont::Instance;
    if (!font || !BitText::Instance || n.tip.empty()) return;
    auto* a=&n;
    while (a->delegate && a->parent) a=a->parent;
    const auto edge=a->clip;
    const int sw=dst.Get_Width(),sh=dst.Get_Height();
    if (sw<16 || sh<16) return;
    const int limit=n.tipWidth?std::clamp(n.tipWidth,16,sw):sw;
    int w=0,h=0;
    font->GetTextDimension(n.tip.c_str(),&w,&h,limit-8);
    w=(std::min)(limit,w+8); h=(std::min)(sh,h+4);
    if (w<=8 || h<=4) return;
    const int x=std::clamp(n.clip.x,0,sw-w);
    const bool above=(n.clip.y-edge.y<edge.y+edge.h-n.clip.y-n.clip.h && edge.y>=h)
                      || edge.y+edge.h+h>sh;
    const int y=std::clamp(above?edge.y-h:edge.y+edge.h,0,sh-h);
    Rect box(x,y,w,h);
    dst.Fill_Rect(box,Choices::Color(0x141814));
    auto bounds=font->Bounds;
    const auto mode=font->SetClipMode(true);
    const auto ink=font->Color;
    const int origin=font->field_20;
    LTRBStruct rect{x+1,y+1,x+w-2,y+h-2};
    font->SetBounds(&rect);
    font->SetColor(0xffff);
    BitText::Instance->DrawText(font,&dst,n.tip.c_str(),x+4,y+2,w-8,h-4,0,0,0);
    font->Set_Tab_Origin(origin);
    font->SetColor(ink);
    font->SetBounds(&bounds);
    font->SetClipMode(mode);
    dirty.include(box);
}
void DrawWidgets() {
    auto* s=GameModule().Widgets();
    if (!s) return;
    if (s->Empty()) { s->BeginBattleDraw(); return; }
    auto* dst=HudSurface();
    if (!dst) return;
    DirtyBalance dirty;
    const auto& list=s->DrawList(VisibleRect.Width,HudHeight());
    s->BeginBattleDraw();
    const auto* hovered=s->Hover();
    for (auto* n:list) {
        const auto& v=n->view;
        auto b=n->clip;
        const Rect box=Intersect(dst->Get_Rect(),Rect(b.x,b.y,b.w,b.h));
        if (!box.Is_Valid()) continue;
        if (YR::Tutorial::Wants(YR::Tutorial::Kind::Widget))
            YR::Tutorial::Widget(n->text,{box.X,box.Y,box.Width,box.Height});
        const bool hover=n==hovered && n->enabled && (n->Button() || n->kind==YR_UI_CHECKBOX);
        const unsigned rgb=!n->enabled?v.disabled_rgb:hover?v.hover_rgb:v.normal_rgb;
        if (v.opacity>=100) dst->Fill_Rect(box,Choices::Color(rgb&0xffffff));
        else if (v.opacity) dst->Fill_Rect_Trans(box,RGBClass((rgb>>16)&255,(rgb>>8)&255,rgb&255),v.opacity);
        WidgetImage(*dst,*n,box);
        if (v.border || (v.hover_border && hover)) dst->Draw_Rect(box,Choices::Color(v.border_rgb&0xffffff));
        const int x=n->bounds.x-box.X+3,y=n->bounds.y-box.Y+2;
        const bool mark=n->kind==YR_UI_CHECKBOX;
        const auto ink=Choices::Color(v.text_rgb&0xffffff);
        if (mark) {
            const Point2D p(x,y);
            Simple_Text_Print_Wide(n->checked?L"[x]":L"[ ]",dst,&box,&p,ink,TBLACK,TPF_8POINT,1);
        }
        if (!n->text.empty()) {
            const Point2D p(x+(mark?22:0),y);
            Simple_Text_Print_Wide(n->text.c_str(),dst,&box,&p,ink,TBLACK,TPF_8POINT,1);
        }
        dirty.include(box);
        s->BattleDrawn(*n,{box.X,box.Y,box.Width,box.Height});
    }
    if (hovered) WidgetTip(*dst,*hovered,dirty);
    dirty.publish(BattleLayer::ControlSlot);
}
}
