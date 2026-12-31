// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui_tutorial_paint.h"
#include <commctrl.h>
#include <memory>

namespace YR::Tutorial {
std::wstring Wide(View v) {
    if(v.empty()||v.size()>131072)return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,v.data(),int(v.size()),nullptr,0);
    if(!n)return {};
    std::wstring w(n,L' ');
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,v.data(),int(v.size()),w.data(),n))return {};
    return w;
}
bool Load(const wchar_t* path,Config& config,unsigned& line) {
    line=0;
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                         OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    std::unique_ptr<void,decltype(&CloseHandle)> owned(h,CloseHandle);
    LARGE_INTEGER size{};
    if(!GetFileSizeEx(h,&size)||size.QuadPart<1||size.QuadPart>131072)return false;
    std::string data(size_t(size.QuadPart),'\0');
    DWORD n=0;
    return ReadFile(h,data.data(),DWORD(data.size()),&n,nullptr)&&n==data.size()&&
        !Wide(data).empty()&&Parse(data,config,line);
}

Control Locate(HWND mainWindow,HWND dialog,const Target& t,PopupFor popup) {
    if(!mainWindow||!dialog||!IsWindow(dialog))return {};
    if(dialog!=mainWindow&&(!IsChild(mainWindow,dialog)||!(GetWindowLongPtrW(dialog,GWL_STYLE)&WS_VISIBLE)))return {};
    const auto child=t.control?GetDlgItem(dialog,t.control):dialog;
    if(!child||!(GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE))return {};
    RECT area{};
    if(!GetClientRect(child,&area))return {};
    wchar_t cls[96]{};
    if(!GetClassNameW(child,cls,96))return {};
    auto get=[&](UINT message){return int(SendMessageW(child,message,0,0));};
    Control out{};
    out.enabled=IsWindowEnabled(dialog)&&IsWindowEnabled(child);
    if(t.row>=0){
        const bool list=!_wcsicmp(cls,L"ListBox"), combo=!_wcsicmp(cls,L"ComboBox");
        if(!list&&!combo)return {};
        out.value=get(combo?CB_GETCURSEL:LB_GETCURSEL);out.sampled=true;
        HWND items=combo&&popup?popup(child):nullptr;
        if(items){
            if(!IsChild(dialog,items)||!GetClientRect(items,&area))return {};
            const int first=int(SendMessageA(items,CB_GETTOPINDEX,0,0));
            const int height=get(CB_GETITEMHEIGHT);
            // Mirror the engine's own paint and hit-test logic. Partial
            // bottom rows never receive labels, even in a resized popup.
            if(first<0||height<=0||t.row<first||t.row>=get(CB_GETCOUNT)||
               t.row-first>=area.bottom/height)return out;
            area.top=(t.row-first)*height;
            area.bottom=area.top+height;
        }else{
            items=child;
            if(combo){
                COMBOBOXINFO ci{sizeof(ci)};
                if(!GetComboBoxInfo(child,&ci)||!ci.hwndList||!IsWindowVisible(ci.hwndList))return out;
                items=ci.hwndList;
                if(!GetClientRect(items,&area))return {};
            }
            RECT row{};
            if(SendMessageW(items,LB_GETITEMRECT,t.row,reinterpret_cast<LPARAM>(&row))==LB_ERR||
                !IntersectRect(&area,&area,&row))return {};
        }
        MapWindowPoints(items,mainWindow,reinterpret_cast<POINT*>(&area),2);
    }else{
        const bool track=!_wcsicmp(cls,TRACKBAR_CLASSW);
        if(t.thumb){
            if(!track)return {};
            RECT thumb{};
            SendMessageW(child,TBM_GETTHUMBRECT,0,reinterpret_cast<LPARAM>(&thumb));
            if(!IntersectRect(&area,&area,&thumb))return {};
        }
        MapWindowPoints(child,mainWindow,reinterpret_cast<POINT*>(&area),2);
        out.sampled=true;
        if(track)out.value=get(TBM_GETPOS);
        else if(!_wcsicmp(cls,L"ListBox"))out.value=get(LB_GETCURSEL);
        else if(!_wcsicmp(cls,L"ComboBox"))out.value=get(CB_GETCURSEL);
        else if(!_wcsicmp(cls,L"Button"))out.value=get(BM_GETCHECK);
        else out.sampled=false;
    }
    if(IsRectEmpty(&area))return {};
    out.rect={int(area.left),int(area.top),int(area.right-area.left),int(area.bottom-area.top)};
    return out;
}

namespace {
struct Paint {
    HDC dc=CreateCompatibleDC(nullptr);
    HFONT body{},title{},auxFont{};
    HBITMAP bitmap{};
    unsigned long* bits{};
    ~Paint(){
        if(dc)DeleteDC(dc);
        if(body)DeleteObject(body);
        if(title)DeleteObject(title);
        if(auxFont)DeleteObject(auxFont);
        if(bitmap)DeleteObject(bitmap);
    }
    static HFONT Font(int size,int weight){
        return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    }
    static RECT rect(Box r){return {r.x,r.y,r.right(),r.bottom()};}
    void fill(Box b,COLORREF c){
        auto r=rect(b);
        SetDCBrushColor(dc,c);
        FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    void text(const std::wstring& w,Box area,HFONT font,COLORREF color,UINT align=DT_LEFT){
        auto r=rect(area);SelectObject(dc,font);SetTextColor(dc,color);
        DrawTextW(dc,w.c_str(),int(w.size()),&r,align|DT_NOPREFIX|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    }
    void line(int x,int y,int x2,int y2){
        MoveToEx(dc,x,y,nullptr);LineTo(dc,x2,y2);
    }
    void border(Box b,Shape shape,int stroke,COLORREF color) {
        auto pen=CreatePen(PS_SOLID,stroke,color);
        if(!pen)return;
        auto prev=SelectObject(dc,pen);
        if(shape==Shape::Ellipse)Ellipse(dc,b.x,b.y,b.right(),b.bottom());
        else if(shape==Shape::Frame)RoundRect(dc,b.x,b.y,b.right(),b.bottom(),12,12);
        else {
            const int arm=(std::min)({22,b.w/3,b.h/3});
            for(int i:{-1,1})for(int j:{-1,1}){
                const int x=i==1?b.x:b.right()-1,y=j==1?b.y:b.bottom()-1;
                line(x+i*arm,y,x,y);LineTo(dc,x,y+j*arm);
            }
        }
        SelectObject(dc,prev);DeleteObject(pen);
    }
    std::vector<std::wstring> wrap(std::wstring_view value,int width){
        std::vector<std::wstring> lines;
        SelectObject(dc,body);
        while(!value.empty()){
            const auto nl=value.find(L'\n');
            auto row=value.substr(0,nl);
            if(row.empty())lines.emplace_back();
            while(!row.empty()){
                int n=0;SIZE sz{};
                if(!GetTextExtentExPointW(dc,row.data(),int(row.size()),width,&n,nullptr,&sz))return {};
                if(n<=0)n=1;
                if(size_t(n)<row.size()){
                    if(IS_HIGH_SURROGATE(row[n-1])&&IS_LOW_SURROGATE(row[n]))n=n==1?2:n-1;
                    if(size_t(n)<row.size()&&row[n]>32&&row[n]<127&&row[n-1]<127){
                        const auto word=row.substr(0,n).find_last_of(L" \t");
                        if(word!=row.npos&&word>0)n=int(word);
                    }
                }
                lines.emplace_back(row.substr(0,n));row.remove_prefix(n);
                while(!row.empty()&&row.front()==L' ')row.remove_prefix(1);
            }
            if(nl==value.npos)break;
            value.remove_prefix(nl+1);
        }
        return lines;
    }
};
constexpr COLORREF navy=RGB(7,25,37),edge=RGB(53,105,125),gold=RGB(255,219,126),
    cyan=RGB(105,223,242),white=RGB(241,250,255),light=RGB(194,223,232);
}

bool Canvas::translate(Box screen,Box highlight) noexcept {
    if(!card||!ring||!highlight||ring.w!=highlight.w||ring.h!=highlight.h)return false;
    // Reuse the complete cropped image while tracking a moving health bar.
    // Keep the card on its original side until it would leave the screen.
    const int dx=highlight.x-ring.x,dy=highlight.y-ring.y;
    auto moved=[&](Box b){return b?Box{b.x+dx,b.y+dy,b.w,b.h}:Box{};};
    const auto position=moved(card);
    auto safe=[&](Box b,int margin){
        return b.x>=margin&&b.y>=margin&&b.right()<=screen.w-margin&&b.bottom()<=screen.h-margin;
    };
    if(!safe(position,10)||!safe(highlight,3)||!safe(ring,3)||Clip(card,ring))return false;
    card=position;next=moved(next);skip=moved(skip);ring=highlight;
    OffsetRect(&layers[Display::BattleHud::TutorialSlot].bounds,dx,dy);
    return true;
}

bool Canvas::paint(Box screen,Box highlight,const Caption& c,Shape shape,bool button,int page,bool passive) {
    if(screen.w<320||screen.h<220||screen.w>16384||screen.h>16384)return false;
    Paint p;
    const int font=std::clamp(screen.h/60,15,23),pad=font,lh=font+7,btn=passive?0:font+17;
    p.body=p.Font(font,FW_NORMAL);p.title=p.Font(font+3,FW_BOLD);p.auxFont=p.Font(font-1,FW_MEDIUM);
    if(!p.dc||!p.body||!p.title||!p.auxFont)return false;
    const int width=(std::min)(screen.w-24,font*21);
    const auto lines=p.wrap(c.body,width-pad*2);
    if(lines.empty())return false;
    const int head=pad+lh+(c.title.empty()?0:lh+6)+6;
    const int rows=std::clamp((screen.h-head-btn-pad-38)/lh,1,5);
    pages=(int(lines.size())+rows-1)/rows;
    page=std::clamp(page,0,pages-1);
    const int count=(std::min)(rows,int(lines.size())-page*rows);
    const int height=head+count*lh+btn+pad+10;
    if(height+12>screen.h)return false;
    ring=highlight;
    card=ring?Place(screen,ring,width,height,24):Box{};
    if(!card && ring)card=Place(screen,ring,width,height,6);
    if(!card){
        card={(screen.w-width)/2,screen.h-height-12,width,height};
        if(ring&&ring.y+ring.h/2>screen.h/2)card.y=12;
        // The full-screen and full-panel anchors are legitimate instructions.
        // Never turn their entire interior into a modal input area.
    }
    int x=card.x,y=card.y,r=card.right(),b=card.bottom();
    if(ring){
        x=(std::min)(x,ring.x-3);y=(std::min)(y,ring.y-3);
        r=(std::max)(r,ring.right()+3);b=(std::max)(b,ring.bottom()+3);
    }
    Box crop=Clip({x,y,r-x,b-y},screen);
    if(int64_t(crop.w)*crop.h>8*1024*1024){
        // Never allocate a giant transparent texture for a screen-sized anchor.
        ring={};crop=card;
    }
    BITMAPINFO bi{};
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=crop.w;bi.bmiHeader.biHeight=-crop.h;bi.bmiHeader.biPlanes=1;
    bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    void* memory=nullptr;
    p.bitmap=CreateDIBSection(p.dc,&bi,DIB_RGB_COLORS,&memory,nullptr,0);
    if(!p.bitmap||!memory)return false;
    p.bits=static_cast<unsigned long*>(memory);
    SelectObject(p.dc,p.bitmap);
    SetViewportOrgEx(p.dc,-crop.x,-crop.y,nullptr);
    SetBkMode(p.dc,TRANSPARENT);
    SelectObject(p.dc,GetStockObject(NULL_BRUSH));
    p.fill(crop,RGB(255,0,255));
    if(ring){
        p.border(ring,shape,5,navy);p.border(ring,shape,2,gold);
        if(!Clip(card,ring)){
            SelectObject(p.dc,GetStockObject(DC_PEN));SetDCPenColor(p.dc,gold);
            const int cx=ring.x+ring.w/2,cy=ring.y+ring.h/2;
            if(ring.right()<=card.x||card.right()<=ring.x){
                const bool left=ring.right()<=card.x;
                p.line(left?ring.right()-1:ring.x,cy,left?card.x:card.right(),std::clamp(cy,card.y+12,card.bottom()-12));
            }else{
                const bool top=ring.bottom()<=card.y;
                p.line(cx,top?ring.bottom()-1:ring.y,std::clamp(cx,card.x+12,card.right()-12),top?card.y:card.bottom());
            }
        }
    }
    p.fill(card,edge);p.fill({card.x+1,card.y+1,width-2,height-2},navy);
    p.fill({card.x,card.y,3,height},gold);
    const int tx=card.x+pad,ty=card.y+pad-3,tw=width-pad*2;
    p.text(c.speaker,{tx,ty,tw,lh},p.auxFont,cyan);
    if(!c.title.empty())p.text(c.title,{tx,ty+lh+3,tw,lh+3},p.title,white);
    for(int i=0;i<count;i++)
        p.text(lines[page*rows+i],{tx,card.y+head+i*lh,tw,lh},p.body,light);
    skip=next={};
    if(!passive){
        const int by=card.bottom()-pad-btn+3, bw=tw/2-6;
        skip={tx,by,bw,btn};
        p.text(c.skip,skip,p.auxFont,light);
        const Box action{tx+tw-bw,by,bw,btn};
        const bool more=page+1<pages;
        next=button||more?action:Box{};
        if(next)p.fill(action,gold);
        p.text(more?c.more:c.action,action,p.auxFont,next?navy:gold,DT_CENTER);
    }
    GdiFlush();
    pixels.resize(size_t(crop.w)*crop.h);
    for(size_t i=0;i<pixels.size();++i){
        const auto rgb=p.bits[i];
        pixels[i]=static_cast<unsigned short>(((rgb>>8)&0xf800)|((rgb>>5)&0x7e0)|((rgb>>3)&31));
    }
    auto& layer=layers[Display::BattleHud::TutorialSlot];
    layer={pixels.data(),UINT(crop.w*2),Paint::rect(crop),++revision};
    return true;
}
} // namespace YR::Tutorial
