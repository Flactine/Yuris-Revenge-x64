// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside GameExtensions::Choices, sharing the grid's purchase path.
namespace Tree {
using namespace protocol_tree;
struct Screen {
    Layout graph;
    uint64_t revision{};
    Box frame{},body{},view{},close{},buttons[4]{};
    int dx{},dy{},startX{},startY{},originX{},originY{},pressed=-1;
    bool active{},held{},dragged{},dirty=true;
    Card down{};
    std::vector<int> ids,lines;
    std::vector<Card> cards;
    std::map<std::string,std::unique_ptr<BSurface>,std::less<>> png;
} t;

void Cancel() { t.held=false;t.pressed=-1; }
void Close() { Cancel();s.open=false;t.active=false;s.armed=-1; }
void Pan(int x,int y) {
    const auto view=t.graph.viewport(x,y,t.body.w,t.body.h,false);
    if (view.x==t.view.x && view.y==t.view.y) return;
    t.view=view;t.dirty=true;s.armed=-1;
}
void Shift(int x,int y) { Pan(t.view.x+x,t.view.y+y); }
void Resize(Box f,bool fresh) {
    if (!fresh && f.x==t.frame.x && f.y==t.frame.y && f.w==t.frame.w && f.h==t.frame.h) return;
    Cancel();t.frame=f;
    t.body={f.x+6,f.y+32,f.w-12,f.h-72};
    t.close={f.x+f.w-52,f.y+5,46,22};
    for (int i=0;i<4;++i)
        t.buttons[i]={f.x+6+i*26+(i>=2?f.w-114:0),f.y+f.h-27,24,21};
    t.view=t.graph.viewport(t.view.x,t.view.y,t.body.w,t.body.h,fresh);
    t.dirty=true;
}
Box CellBox(int i) {
    auto& v=t.graph.nodes[i];
    return {t.dx+v.x-width/2,t.dy+v.y-height/2,width,height};
}
int At(int x,int y) {
    if (t.dirty || !Inside(t.body,x,y)) return -1;
    return t.graph.hit(x-t.dx,y-t.dy);
}
void Press(int x,int y) {
    Cancel();
    if (Inside(t.close,x,y) || !Inside(t.frame,x,y)) {Close();return;}
    if (Inside(t.buttons[0],x,y)) Shift(-pitch,0);
    else if (Inside(t.buttons[1],x,y)) Shift(pitch,0);
    else if (Inside(t.buttons[2],x,y)) Shift(0,-stride);
    else if (Inside(t.buttons[3],x,y)) Shift(0,stride);
    else if (Inside(t.body,x,y)) {
        t.held=true;t.dragged=false;t.startX=x;t.startY=y;
        t.originX=t.view.x;t.originY=t.view.y;
        t.pressed=At(x,y);
        if (t.pressed>=0) t.down=t.cards[t.pressed];
        if (s.armed!=t.pressed) s.armed=-1;
    }
}
void Move(int x,int y) {
    if (!t.held) return;
    if (!t.dragged && std::abs(x-t.startX)<=4 && std::abs(y-t.startY)<=4) return;
    t.dragged=true;s.armed=-1;
    Pan(t.originX+t.startX-x,t.originY+t.startY-y);
}
void Release(int x,int y) {
    if (!t.held) return;
    Move(x,y);
    const int id=t.pressed;
    Cancel();
    if (!t.active || !s.open || t.dragged || id<0 || id!=At(x,y)) return;
    const auto& c=t.cards[id];
    if (t.down.enabled && c.level==t.down.level && !strcmp(c.id,t.down.id)) Choose(id,c);
}

bool Clip(Box& b,Box area) {
    int r=(std::min)(b.x+b.w,area.x+area.w),bottom=(std::min)(b.y+b.h,area.y+area.h);
    b.x=(std::max)(b.x,area.x);b.y=(std::max)(b.y,area.y);
    b.w=r-b.x;b.h=bottom-b.y;
    return b.w>0 && b.h>0;
}
void Paint(Surface& dst,Box b,int color) {
    if (Clip(b,t.body)) Fill(dst,b,color);
}
void Text(Surface& dst,Box b,int y,const wchar_t* text,int rgb) {
    Box clip{b.x+1,b.y+y,b.w-2,17};
    if (!Clip(clip,t.body)) return;
    const Rect area(clip.x,clip.y,clip.w,clip.h);
    const Point2D pt(b.x+b.w/2-clip.x,b.y+y-clip.y);
    Simple_Text_Print_Wide(text,&dst,&area,&pt,Color(rgb),TBLACK,
        TextPrintType(TPF_8POINT|TPF_FULLSHADOW|TPF_CENTER),1);
}
// Decode once per catalog/icon, including negative lookups. Use the game's
// native binary transparency convention. Never stretch the bitmap.
std::unique_ptr<BSurface> Png(const char* name) {
    CCFileClass file(name);
    if (!file.Is_Available() || !file.Open(FileClass::READ)) return {};
    int size=file.Size();
    if (size<8 || size>256*1024) return {};
    std::vector<unsigned char> bytes(size);
    if (file.Read(bytes.data(),size)!=size) return {};
    try {
        auto image=YR::Glb::DecodeImage(bytes.data(),size,true,64*64);
        if (image.width>64 || image.height>64) return {};
        auto out=std::make_unique<BSurface>(int(image.width),int(image.height),2);
        auto p=image.rgba.data();
        for (unsigned y=0;y<image.height;++y) {
            auto* row=static_cast<unsigned short*>(out->Lock(Point2D(0,int(y))));
            if (!row) return {};
            for (unsigned x=0;x<image.width;++x,p+=4)
                row[x]=p[3]<128?0:static_cast<unsigned short>((std::max)(1,int(DSurface::Build_Hicolor_Pixel(p[0],p[1],p[2]))));
            out->Unlock();
        }
        return out;
    } catch (const std::exception&) {return {};}
}
bool Icon(Surface& dst,Box b,const char* name) {
    if (!name || !*name || strnlen(name,64)>=64 || std::strpbrk(name,"/\\:*?\"<>|")) return false;
    const auto* ext=std::strrchr(name,'.');
    if (!ext) return false;
    const ShapeSet* shp=nullptr;
    Surface* bitmap=nullptr;
    const bool png=!_stricmp(ext,".png");
    if (!_stricmp(ext,".shp") && CameoDrawer) {
        shp=static_cast<const ShapeSet*>(AresUI::Shape(name));
        if (!shp || shp->Get_Count()<=0) return false;
    } else if (!_stricmp(ext,".pcx")) bitmap=AresUI::Picture(name);
    else if (png) {
        auto it=t.png.find(name);
        if (it==t.png.end()) it=t.png.emplace(name,Png(name)).first;
        bitmap=it->second.get();
    }
    if (!shp && !bitmap) return false;
    int w=shp?shp->Get_Width():bitmap->Get_Width(),h=shp?shp->Get_Height():bitmap->Get_Height();
    if (w<1 || h<1 || w>64 || h>64) return false;
    int x=b.x+(b.w-w)/2,y=b.y+4+(64-h)/2;
    Box part{x,y,w,h};
    if (Clip(part,t.body)) {
        Rect r(part.x,part.y,part.w,part.h);
        if (shp) Draw_Shape(dst,*CameoDrawer,shp,0,Point2D(x-part.x,y-part.y),r,SHAPE_WIN_REL);
        // Png() reserves zero for transparency, including on partial blits.
        // PCX assets retain their existing opaque black palette entries.
        else dst.Blit_From(r,*bitmap,Rect(part.x-x,part.y-y,part.w,part.h),png,true);
    }
    return true;
}

void DrawItem(Surface& dst,int id,const YR_ChoiceV1& row,YR_ProtocolProgressV1 state,
    bool used,bool hover,wchar_t (&detail)[256]) {
    auto& card=t.cards[id];card={};
    if (!row.id || !*row.id || strnlen(row.id,64)>=64) return;
    strcpy_s(card.id,row.id);card.level=row.level;
    card.enabled=row.enabled!=0;card.confirm=row.confirm!=0;
    if (!card.enabled && s.armed==id) s.armed=-1;
    const auto& v=t.graph.nodes[id];
    const auto b=CellBox(id);
    if (YR::Tutorial::Wants(YR::Tutorial::Kind::ProtocolOption) && YR::Tutorial::observed.wanted->id==id+1)
        YR::Tutorial::Mark(YR::Tutorial::Kind::ProtocolOption,
            YR::Tutorial::Clip({b.x,b.y,b.w,b.h},{t.body.x,t.body.y,t.body.w,t.body.h}));
    bool excluded=v.group && !row.level && state.taken>=v.limit;
    bool armed=s.armed==id && card.enabled;
    int accent=excluded?0xbd7370:row.level?0xffcb71:card.enabled?0x58dfd0:0x69869b;
    Paint(dst,b,hover?0xfff4ca:accent);
    Paint(dst,{b.x+2,b.y+2,b.w-4,b.h-4},armed?0x674820:row.level?0x49381e:card.enabled?0x143b45:0x172736);
    wchar_t info[96]{},fallback[64]{};
    swprintf_s(fallback,L"%hs",card.id);
    const auto* title=Local(row.title,fallback);
    if (!Icon(dst,b,row.icon)) {
        swprintf_s(info,L"%02d",id+1);
        Text(dst,b,26,info,accent);
    }
    Text(dst,b,68,armed?L"\u518d\u6b21\u70b9\u51fb\u786e\u8ba4":title,card.enabled || row.level?0xfff3ca:0xb9c6d0);
    if (used) wcscpy_s(info,L"\u5df2\u4f7f\u7528");
    else if (excluded) wcscpy_s(info,L"\u540c\u7ec4\u5df2\u9009\u6ee1");
    else if (state.locked==YR_PROTOCOL_PENDING) wcscpy_s(info,L"\u7b49\u5f85\u4ea4\u4ed8");
    else if (state.locked==YR_PROTOCOL_NO_FACTORY) wcscpy_s(info,L"\u7f3a\u5c11\u751f\u4ea7\u5efa\u7b51");
    else if (state.locked) wcscpy_s(info,L"\u672a\u89e3\u9501");
    else if (row.level>=row.levels) swprintf_s(info,L"\u5df2\u9009 %d/%d",row.level,row.levels);
    else if (row.cash) swprintf_s(info,L"%d\u70b9 $%d",row.points,row.cash);
    else swprintf_s(info,L"%d/%d   %d\u70b9",row.level,row.levels,row.points);
    Text(dst,b,85,info,accent);
    if (v.children) Paint(dst,{b.x+width/2-2,b.y+height-1,6,4},accent);
    if (v.count) {
        Paint(dst,{b.x+width/2-3,b.y-4,8,2},accent);
        Paint(dst,{b.x+width/2-1,b.y-2,4,2},accent);
    }
    if (v.count>1) {
        if (v.minimum==v.count) swprintf_s(info,L"\u5168\u90e8 %d",v.count);
        else if (v.minimum==1) wcscpy_s(info,L"\u4efb\u4e00");
        else swprintf_s(info,L"\u81f3\u5c11 %d/%d",v.minimum,v.count);
        Box gate{b.x+width/2-36,b.y-25,72,17};
        Paint(dst,gate,0x102130);Text(dst,gate,0,info,0xa9cad8);
    }
    if (v.group && v.members>1 && v.limit<v.members) {
        if (state.taken) swprintf_s(info,L"\u7ec4%d  \u5df2\u9009%d/%d",v.group,state.taken,v.limit);
        else swprintf_s(info,L"\u7ec4%d  %d\u9009%d",v.group,v.members,v.limit);
        Box tag{b.x+6,b.y+b.h+2,b.w-12,17};
        Paint(dst,tag,0x2a2530);Text(dst,tag,0,info,excluded?0xdd9289:0xf3c384);
    }
    if (hover) {
        const auto* tip=Local(row.description,L"");
        swprintf_s(detail,L"%.24ls  %d/%d  %d\u70b9 $%d  %.80ls",title,row.level,row.levels,row.points,row.cash,tip);
    }
}
bool Draw(Surface& dst,const YR_ProtocolTreeV1& catalog) {
    const auto& view=catalog.base.base.base.base;
    bool fresh=t.revision!=catalog.revision || int(t.graph.nodes.size())!=view.count;
    if (fresh) {
        t={};s.armed=-1;
        if (!t.graph.build(catalog,view.count)) {t={};return false;}
        t.cards.resize(view.count);
        t.revision=catalog.revision;
    }
    int w=(std::min)(int(TacticalRect.Width)-12,1540),h=(std::min)(int(TacticalRect.Height)-12,1100);
    Resize({TacticalRect.X+(TacticalRect.Width-w)/2,TacticalRect.Y+(TacticalRect.Height-h)/2,w,h},fresh);
    if (t.dirty) {
        t.graph.visible(t.view,t.ids,t.lines);
        t.dx=t.body.x-t.view.x+(std::max)(0,(t.body.w-t.graph.w)/2);
        t.dy=t.body.y-t.view.y;
        t.dirty=false;
    }
    auto f=t.frame;
    Fill(dst,f,0x193044);
    Fill(dst,t.body,0x0c1824);
    Background(dst,t.body,catalog.base.main_background,catalog.base.palette,false);
    Background(dst,t.body,catalog.base.bottom_background,catalog.base.palette,true);
    wchar_t text[128]{},detail[256]{};
    if (view.cooldown) {
        int seconds=protocol_grid::Seconds(view.cooldown,Tips::TimerRate());
        swprintf_s(text,L"%.28ls   %d\u70b9   %d:%02d",Local(view.title,L"\u534f\u8bae"),view.points,seconds/60,seconds%60);
    } else swprintf_s(text,L"%.28ls   %d\u70b9",Local(view.title,L"\u534f\u8bae"),view.points);
    Label(dst,{f.x,f.y,f.w-54,26},7,text,0xffd77a);
    Label(dst,t.close,2,L"\u5173\u95ed",0xe5f1f8);
    auto mouse=MouseCursor?MouseCursor->Get_Mouse_Point():Point2D(-1,-1);
    int hover=t.dragged && t.held?-1:At(mouse.X,mouse.Y);
    // A highlighted span may cover only the middle of a shared line.
    for (int i:t.lines) {
        auto r=t.graph.wires[i].line;
        r.x+=t.dx;r.y+=t.dy;
        Paint(dst,r,0x517689);
    }
    if (hover>=0) for (int i:t.lines) {
        const auto& wire=t.graph.wires[i];
        auto r=wire.line;
        const int direction=t.graph.highlight(wire,hover,r);
        if (!direction) continue;
        r.x+=t.dx;r.y+=t.dy;
        Paint(dst,r,direction<0?0xffcf76:0x58dfd0);
        if (direction<0 && wire.level>1 && wire.from>=0 &&
            wire.line.y==t.graph.nodes[wire.from].y+height/2) {
            swprintf_s(text,L"%d\u7ea7",wire.level);
            Text(dst,{r.x+2,r.y,46,16},20,text,0xffcf76);
        }
    }
    // Each borrowed row is consumed before the next batch. Input stores
    // only copied identifiers and scalar state, never extension pointers.
    for (size_t start=0;start<t.ids.size();start+=48) {
        YR_ProtocolTreeV1 request{};
        YR_ChoiceV1 rows[48]{};
        YR_ProtocolProgressV1 progress[48]{};
        auto& batch=request.base.base.base.base;
        batch.struct_size=sizeof(request);batch.rows=rows;
        const int capacity=(std::min)(48,int(t.ids.size()-start));
        batch.capacity=capacity;
        request.indices=t.ids.data()+start;request.progress=progress;request.revision=t.revision;
        if (!Read(batch) || request.revision!=t.revision || batch.count!=int(t.cards.size()) ||
            batch.capacity!=capacity || batch.rows!=rows) return false;
        for (int j=0;j<capacity;++j) {
            int id=t.ids[start+j];
            DrawItem(dst,id,rows[j],progress[j],(request.base.base.used&(uint64_t(1)<<j))!=0,hover==id,detail);
        }
    }
    static const wchar_t* arrows[]={L"<",L">",L"\u2227",L"\u2228"};
    bool enabled[]={t.view.x>0,t.view.x+t.body.w<t.graph.w,t.view.y>0,t.view.y+t.body.h<t.graph.h};
    for (int i=0;i<4;++i) {
        Fill(dst,t.buttons[i],0x102132);
        Label(dst,t.buttons[i],2,arrows[i],enabled[i]?0xffd77a:0x657786);
    }
    if (t.graph.h>t.body.h) Fill(dst,{f.x+f.w-5,t.body.y+t.view.y*t.body.h/t.graph.h,3,
        (std::max)(2,t.body.h*t.body.h/t.graph.h)},0x57c8c8);
    if (t.graph.w>t.body.w) Fill(dst,{t.body.x+t.view.x*t.body.w/t.graph.w,t.body.y+t.body.h+2,
        (std::max)(2,t.body.w*t.body.w/t.graph.w),3},0x57c8c8);
    Label(dst,{f.x+58,f.y+f.h-26,f.w-116,22},1,*detail?detail:L"\u6eda\u8f6e\u4e0a\u4e0b\u7ffb\u9605  \u6309\u4f4f\u5de6\u952e\u62d6\u52a8",0xc6dee8);
    PublishHud(f.x,f.y,f.w,f.h,slot);
    t.active=true;
    return true;
}
}
