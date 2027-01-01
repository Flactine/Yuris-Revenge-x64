// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extensions/controls_api.h"
#include "hud_input.h"
#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace GameExtensions::Controls {
static_assert(sizeof(YR_ControlsV1)==128 && sizeof(YR_ControlViewV1)==68 &&
    sizeof(YR_ControlDescV1)==32 && sizeof(YR_ControlLayoutV1)==40 &&
    sizeof(YR_ControlTextV1)==40 && sizeof(YR_ControlSkinV1)==40 && sizeof(wchar_t)==2);

class Scene;
struct Client {
    Scene* scene{};
    YR_ControlsV1 api{};
};
struct Box {
    int x{},y{},w{},h{};
    bool Contains(int px,int py) const { return px>=x && py>=y && px<x+w && py<y+h; }
};
inline Box Anchor(Box area,Box b,unsigned anchor) {
    if (!anchor) return b;
    const int dx=area.w-b.w, dy=area.h-b.h;
    if (anchor==YR_UI_CENTER || anchor==YR_UI_TOP || anchor==YR_UI_BOTTOM) b.x+=dx/2;
    if (anchor==YR_UI_RIGHT || anchor==YR_UI_TOP_RIGHT || anchor==YR_UI_BOTTOM_RIGHT) b.x+=dx;
    if (anchor<=YR_UI_RIGHT) b.y+=dy/2;
    if (anchor>=YR_UI_BOTTOM) b.y+=dy;
    return b;
}

struct Binding { unsigned vk{}; YR_ControlEventV1 call{}; void* user{}; };
struct Node {
    Client* owner{};
    YR_Control id{};
    uint32_t kind{},modal{};
    bool open{},checked{},delegate{},enabled{};
    Node* parent{};
    std::vector<Node*> children;
    YR_ControlViewV1 view{};
    std::wstring text,tip;
    int tipWidth{};
    std::string file,palette;
    int frame{},dx{},dy{};
    unsigned align{};
    Binding actions[4]{};
    YR_ControlLayoutV1 grid{sizeof(grid),YR_UI_FREE,1,1,1,1};
    std::vector<int32_t> widths;
    int page{};
    size_t paintIndex{};
    Box bounds{},clip{};
    bool Button() const { return kind==YR_UI_BUTTON || kind==YR_UI_ICON_BUTTON; }
    int PerPage() const { return int(grid.columns*grid.rows); }
    int Pages() const { return (int(children.size())+PerPage()-1)/PerPage(); }
    void Clamp() { page=(std::max)(0,(std::min)(page,Pages()-1)); }
};

class Scene {
public:
    using SkinCheck=bool (*)(const YR_ControlSkinV1&);
private:
    static constexpr unsigned Limit=1024, Depth=24;
    // No reuse across reset, failed connect, or unload/reload.
    inline static uint64_t serial{};
    std::thread::id thread=std::this_thread::get_id();
    std::map<YR_Control,Node> nodes;
    std::vector<decltype(nodes)::node_type> retired;
    std::vector<Node*> roots, visible;
    SkinCheck check;
    bool active=true, dispatching{}, dirty=true;
    int width{},height{},mx=-1,my=-1;
    bool overTactical{};
    Node* hovered{};
    // Input may be queried from several UI layers at the same coordinates.
    // Reuse the topmost hit and the event target until geometry changes.
    Node* target{};
    bool blocked{},hitDirty=true;
    Client native{};
    struct Painted {
        YR_Control id{};
        Box clip{};
        unsigned modal{};
        bool target{},root{};
    };
    struct Paint {
        std::vector<Painted> nodes;
        uint64_t revision{};
        int width{},height{};
        YR_Control hit{},hover{};
        int x{},y{};
        bool known{},tactical{},blocked{};
    };
    YR::Display::HudInputs<Paint> painted;
    Paint* painting{};
    uint64_t layoutRevision{};
    void Invalidate() { dirty=true; ++layoutRevision; }

    static Client* Get(void* context) {
        auto* c=static_cast<Client*>(context);
        return c && c->scene && c->scene->thread==std::this_thread::get_id() && c->scene->active ? c : nullptr;
    }
    static Node* Find(void* context,YR_Control id) {
        auto* c=Get(context);
        if (!c || !id) return nullptr;
        auto& index=c->scene->nodes;
        auto it=index.find(id);
        return it!=index.end() && it->second.owner==c ? &it->second : nullptr;
    }
    template<class T> static bool Valid(const T* v) { return v && v->struct_size>=sizeof(T); }
    static bool Size(int n) { return n>0 && n<=16384; }
    static bool Offset(int n) { return n>=-32768 && n<=32767; }
    static bool String(const wchar_t* value) { return !value || wcsnlen(value,1025)<=1024; }
    static bool File(const char* s) {
        if (!s || !*s) return true;
        size_t dots=0;
        for (unsigned i=0;s[i];++i) {
            const char b=s[i];
            if (i>=63) return false;
            if (b=='.') { if (!i || ++dots>1) return false; }
            else if (!(b>='a' && b<='z') && !(b>='A' && b<='Z') &&
                     !(b>='0' && b<='9') && b!='_' && b!='-') return false;
        }
        return dots==1;
    }
    static YR_Control __cdecl Create(void* ctx,const YR_ControlDescV1* d) {
        auto* c=Get(ctx);
        if (!c || !Valid(d) || d->kind<YR_UI_PANEL || d->kind>YR_UI_PAGES || !Size(d->width) ||
            !Size(d->height) || !Offset(d->x) || !Offset(d->y) || !String(d->text) || serial==UINT64_MAX) return 0;
        auto& scene=*c->scene;
        if (scene.nodes.size()+scene.retired.size()>=Limit) return 0;
        Node n;
        n.owner=c; n.id=++serial; n.kind=d->kind;
        n.view={sizeof(n.view),0,d->x,d->y,d->width,d->height,0,1,1,0,1,0xffffff,
                0x303030,0x4a4a4a,0x222222,0xffffff,d->kind==YR_UI_LABEL ? 0u : 100u};
        if (d->text) n.text=d->text;
        if (d->kind==YR_UI_PAGES) {
            n.grid.mode=YR_UI_GRID; n.grid.width=d->width; n.grid.height=d->height;
        }
        scene.nodes.emplace(serial,std::move(n));
        return serial;
    }
    static int32_t __cdecl Open(void* ctx,YR_Control id,uint32_t modal) {
        auto* n=Find(ctx,id);
        if (!n || n->parent || n->open || modal>YR_UI_SCREEN) return 0;
        auto& s=*n->owner->scene;
        s.roots.push_back(n);
        n->open=true; n->modal=modal; s.Invalidate();
        return 1;
    }
    static void Remove(std::vector<Node*>& list,Node* n) {
        list.erase(std::find(list.begin(),list.end(),n));
    }
    void Unlink(Node& n) {
        if (n.parent) {
            Remove(n.parent->children,&n);
            n.parent->Clamp();
            n.parent=nullptr;
        } else if (n.open) Remove(roots,&n);
        Invalidate();
    }
    void Release(Node& n) {
        for (auto* child:n.children) Release(*child);
        auto entry=nodes.extract(n.id);
        if (dispatching) retired.push_back(std::move(entry));
    }
    static int32_t __cdecl Close(void* ctx,YR_Control id) {
        auto* c=Get(ctx);
        if (!c) return 0;
        auto& s=*c->scene;
        if (id) {
            auto* n=Find(ctx,id);
            if (!n) return 0;
            s.Unlink(*n);
            s.Release(*n);
        } else {
            // Explicit close-all only. Include detached controls too. Remove
            // the caller's roots once, without rescanning siblings per node.
            s.roots.erase(std::remove_if(s.roots.begin(),s.roots.end(),
                [c](Node* r){ return r->owner==c; }),s.roots.end());
            for (auto it=s.nodes.begin();it!=s.nodes.end();) {
                if (it->second.owner!=c) { ++it; continue; }
                auto entry=s.nodes.extract(it++);
                if (s.dispatching) s.retired.push_back(std::move(entry));
            }
            s.Invalidate();
        }
        return 1;
    }
    static bool Fits(const Node& n,unsigned remaining) {
        if (!remaining) return false;
        for (auto* child:n.children) if (!Fits(*child,remaining-1)) return false;
        return true;
    }
    static int32_t __cdecl Parent(void* ctx,YR_Control id,YR_Control parent) {
        auto* n=Find(ctx,id);
        auto* p=Find(ctx,parent);
        if (!n || n->open || (parent && !p)) return 0;
        if (n->parent==p) return 1;
        unsigned depth=0;
        for (auto* a=p;a;a=a->parent) {
            if (a==n) return 0;
            ++depth;
        }
        if (p && !Fits(*n,Depth-depth)) return 0;
        if (p) p->children.push_back(n);
        n->owner->scene->Unlink(*n);
        n->parent=p;
        return 1;
    }
    static int32_t __cdecl View(void* ctx,YR_Control id,const YR_ControlViewV1* d) {
        auto* n=Find(ctx,id);
        if (!n || !Valid(d) || (d->mask&~127u)) return 0;
        auto v=n->view;
        if (d->mask&YR_UI_POS) { v.x=d->x; v.y=d->y; }
        if (d->mask&YR_UI_SIZE) { v.width=d->width; v.height=d->height; }
        if (d->mask&YR_UI_ANCHOR) v.anchor=d->anchor;
        if (d->mask&YR_UI_VISIBLE) v.visible=d->visible;
        if (d->mask&YR_UI_ENABLED) v.enabled=d->enabled;
        if (d->mask&YR_UI_BORDER) { v.border=d->border; v.border_rgb=d->border_rgb; v.hover_border=d->hover_border; }
        if (d->mask&YR_UI_COLORS) {
            v.normal_rgb=d->normal_rgb; v.hover_rgb=d->hover_rgb; v.disabled_rgb=d->disabled_rgb;
            v.text_rgb=d->text_rgb; v.opacity=d->opacity;
        }
        if (!Size(v.width) || !Size(v.height) || !Offset(v.x) || !Offset(v.y) ||
            v.anchor>YR_UI_BOTTOM_RIGHT || v.opacity>100 || (v.enabled|v.visible|v.border|v.hover_border)>1) return 0;
        // A provider may repeat its layout every tick. Identical writes do
        // not invalidate a click on the previous, still visible frame.
        const auto& old=n->view;
        if (v.x!=old.x || v.y!=old.y || v.width!=old.width || v.height!=old.height ||
            v.anchor!=old.anchor || v.visible!=old.visible || v.enabled!=old.enabled)
            n->owner->scene->Invalidate();
        n->view=v;
        return 1;
    }
    static int32_t __cdecl Text(void* ctx,YR_Control id,const YR_ControlTextV1* d) {
        auto* n=Find(ctx,id);
        if (!n || !Valid(d) || d->delegate_tip>1 || d->tip_width>16384 ||
            !String(d->text) || !String(d->tip_title) || !String(d->tip)) return 0;
        n->text=d->text?d->text:L"";
        n->delegate=d->delegate_tip!=0;
        n->tipWidth=int(d->tip_width);
        n->tip=d->tip_title?d->tip_title:L"";
        if (d->tip && *d->tip) {
            if (!n->tip.empty()) n->tip+=L'\n';
            n->tip+=d->tip;
        }
        return 1;
    }
    static int32_t __cdecl Skin(void* ctx,YR_Control id,const YR_ControlSkinV1* d) {
        auto* n=Find(ctx,id);
        if (!n || !Valid(d) || (!n->Button() && n->kind>YR_UI_DIALOG) ||
            d->anchor>YR_UI_BOTTOM_RIGHT || !Offset(d->x) || !Offset(d->y) ||
            !File(d->file) || !File(d->palette)) return 0;
        auto validate=n->owner->scene->check;
        if (d->file && *d->file && (!validate || !validate(*d))) return 0;
        n->file=d->file?d->file:""; n->palette=d->palette?d->palette:"";
        n->frame=int(d->frame); n->align=d->anchor; n->dx=d->x; n->dy=d->y;
        return 1;
    }
    static bool Accept(const Node& n,unsigned event) {
        if (event==YR_UI_TOGGLE) return n.kind==YR_UI_CHECKBOX;
        if (event==YR_UI_CLOSE) return n.kind==YR_UI_DIALOG;
        return event<=YR_UI_RIGHT_CLICK && n.Button();
    }
    static int32_t __cdecl BindInput(void* ctx,YR_Control id,uint32_t event,uint32_t vk,
                                    YR_ControlEventV1 call,void* user) {
        auto* n=Find(ctx,id);
        if (!n || !Accept(*n,event) || vk>254 || (vk && vk<8)) return 0;
        n->actions[event]=call?Binding{vk,call,user}:Binding{};
        return 1;
    }
    bool Fire(Node& n,unsigned event) {
        if (dispatching || !Accept(n,event)) return false;
        const auto binding=n.actions[event];
        if (event==YR_UI_TOGGLE) n.checked=!n.checked;
        if (!binding.call) return event==YR_UI_TOGGLE;
        dispatching=true;
        binding.call(binding.user,n.id,event,n.checked);
        dispatching=false;
        retired.clear();
        return true;
    }
    static int32_t __cdecl Activate(void* ctx,YR_Control id,uint32_t right) {
        auto* n=Find(ctx,id);
        if (!n || !n->Button() || right>1) return 0;
        auto& s=*n->owner->scene;
        Node* root=n;
        for (Node* a=n;a;a=a->parent) {
            if (!a->view.enabled || !a->view.visible) return 0;
            root=a;
            auto* p=a->parent;
            if (p && p->kind==YR_UI_PAGES) {
                const auto pos=std::find(p->children.begin(),p->children.end(),a)-p->children.begin();
                if (int(pos)/p->PerPage()!=p->page) return 0;
            }
        }
        if (!root->open) return 0;
        for (auto i=s.roots.rbegin();i!=s.roots.rend() && *i!=root;++i)
            if ((*i)->view.visible && Blocks(**i,true)) return 0;
        return s.Fire(*n,right?YR_UI_RIGHT_CLICK:YR_UI_CLICK);
    }
    static int32_t __cdecl Checked(void* ctx,YR_Control id,uint32_t value) {
        auto* n=Find(ctx,id);
        if (!n || n->kind!=YR_UI_CHECKBOX || value>1) return 0;
        return n->checked==bool(value) || n->owner->scene->Fire(*n,YR_UI_TOGGLE);
    }
    static int32_t __cdecl Layout(void* ctx,YR_Control id,const YR_ControlLayoutV1* d) {
        auto* n=Find(ctx,id);
        if (!n || !Valid(d) || d->mode>YR_UI_GRID || d->gap_x<0 || d->gap_y<0 ||
            !Offset(d->gap_x) || !Offset(d->gap_y) ||
            (n->kind==YR_UI_PAGES && d->mode!=YR_UI_GRID) ||
            (n->kind==YR_UI_STRIP && d->mode!=YR_UI_ROW && d->mode!=YR_UI_COLUMN) ||
            (n->kind==YR_UI_LIST && d->mode!=YR_UI_GRID)) return 0;
        if (d->mode!=YR_UI_FREE && (!Size(d->width) || !Size(d->height))) return 0;
        if (d->mode==YR_UI_GRID && (!d->columns || d->columns>32 || !d->rows || d->rows>Limit)) return 0;
        if (d->widths) {
            if (n->kind!=YR_UI_LIST) return 0;
            for (unsigned i=0;i<d->columns;++i) if (!Size(d->widths[i])) return 0;
            n->widths.assign(d->widths,d->widths+d->columns);
        } else n->widths.clear();
        n->grid=*d;
        n->grid.widths=nullptr;
        if (d->mode!=YR_UI_GRID) n->grid.columns=n->grid.rows=1;
        n->Clamp();
        n->owner->scene->Invalidate();
        return 1;
    }
    static int32_t __cdecl Select(void* ctx,YR_Control id,int32_t index,uint32_t relative) {
        auto* n=Find(ctx,id);
        if (!n || n->kind!=YR_UI_PAGES || relative>1) return 0;
        const auto page=int64_t(index)+(relative?n->page:0);
        if (page<0 || page>=n->Pages()) return 0;
        if (page!=n->page) n->owner->scene->Invalidate();
        n->page=int(page);
        return 1;
    }
    static int32_t __cdecl Info(void* ctx,YR_Control id,int32_t* index,int32_t* count) {
        auto* n=Find(ctx,id);
        if (!n || n->kind!=YR_UI_PAGES || !index || !count || index==count) return 0;
        *index=n->page;
        *count=n->Pages();
        return 1;
    }
    static int32_t __cdecl Refresh(void* ctx,YR_Control id) {
        auto* n=Find(ctx,id);
        if (!n || (n->kind!=YR_UI_LIST && n->kind!=YR_UI_STRIP)) return 0;
        // Structural changes already schedule a rebuild. An explicit refresh
        // with unchanged order can recompute just this visible collection.
        auto& s=*n->owner->scene;
        if (!s.dirty && n->paintIndex<s.visible.size() && s.visible[n->paintIndex]==n) {
            s.Children(*n,false);
            s.hitDirty=true;
            ++s.layoutRevision;
        }
        return 1;
    }
    // Cache the clipped paint order. Hidden trees and non-current pages
    // do not participate. No per-frame collection rebuild or DLL polling.
    void Place(Node& n,Box parent,Box clip,bool enabled,bool append=true) {
        const auto& v=n.view;
        if (!v.visible) return;
        auto b=Anchor(parent,{parent.x+v.x,parent.y+v.y,v.width,v.height},v.anchor);
        n.bounds=b;
        const int x=(std::max)(b.x,clip.x),y=(std::max)(b.y,clip.y);
        n.clip={x,y,(std::min)(b.x+b.w,clip.x+clip.w)-x,(std::min)(b.y+b.h,clip.y+clip.h)-y};
        if (n.clip.w<=0 || n.clip.h<=0) return;
        n.enabled=enabled && v.enabled;
        if (append) {
            n.paintIndex=visible.size();
            visible.push_back(&n);
        }
        Children(n,append);
    }
    void Children(Node& n,bool append) {
        const auto& g=n.grid;
        const bool pages=n.kind==YR_UI_PAGES;
        const int start=pages?n.page*n.PerPage():0;
        const int end=(std::min)(int(n.children.size()),pages?start+n.PerPage():int(Limit));
        int left=0;
        for (int i=start;i<end;++i) {
            auto cell=n.bounds;
            if (g.mode!=YR_UI_FREE) {
                const int cols=g.mode==YR_UI_ROW?int(Limit):int(g.columns);
                const int col=(i-start)%cols;
                if (!col) left=0;
                cell.x+=left;
                cell.y+=((i-start)/cols)*(g.height+g.gap_y);
                cell.w=n.widths.empty()?g.width:n.widths[col];
                cell.h=g.height;
                left+=cell.w+g.gap_x;
            }
            Place(*n.children[i],cell,n.clip,n.enabled,append);
        }
    }
    void Ensure(int w,int h) {
        if (!dirty && w==width && h==height) return;
        if (w!=width || h!=height) ++layoutRevision;
        dirty=false;
        hitDirty=true;
        width=w; height=h;
        visible.clear();
        const Box box{0,0,w,h};
        for (auto* n:roots) Place(*n,box,box,true);
    }
    static bool Blocks(const Node& n,bool tactical) {
        return !n.parent && (n.modal==YR_UI_SCREEN || (tactical && n.modal==YR_UI_TACTICAL));
    }
    void Hit() {
        if (!hitDirty) return;
        hitDirty=false;
        hovered=target=nullptr;
        blocked=false;
        for (auto i=visible.rbegin();i!=visible.rend();++i) {
            auto* n=*i;
            if (n->clip.Contains(mx,my)) {
                if (!hovered) hovered=n;
                if (n->Button() || n->kind==YR_UI_CHECKBOX) { target=n; return; }
                if (!n->parent && n->modal>=YR_UI_AREA) { blocked=true; return; }
            }
            if (Blocks(*n,overTactical)) { blocked=true; return; }
        }
    }
public:
    YR_ControlsV1 api{sizeof(api),&native,Create,Open,Close,Parent,View,Text,Skin,
                      BindInput,Activate,Checked,Layout,Select,Info,Refresh};
    explicit Scene(SkinCheck fn):check(fn) { Bind(native); }
    Scene(const Scene&)=delete;
    Scene& operator=(const Scene&)=delete;
    const YR_ControlsV1* Bind(Client& c) {
        c.scene=this;
        c.api=api;
        c.api.context=&c;
        return &c.api;
    }
    void Clear() {
        roots.clear(); visible.clear(); nodes.clear(); painted.Reset(); painting=nullptr; Invalidate();
        mx=my=-1;
        hovered=target=nullptr;
        hitDirty=true;
    }
    void Shutdown() { active=false; Clear(); }
    bool Empty() const { return roots.empty(); }
    size_t Count() const { return nodes.size(); }
    const std::vector<Node*>& DrawList(int w,int h) {
        Ensure(w,h);
        return visible;
    }
    // Native battlefield input follows the geometry actually drawn. Keep
    // values rather than node pointers: close/unload may release a node
    // before the next draw. Public Input/Shortcut retain eager layout.
    void BeginBattleDraw() {
        painting=&painted.Begin();
        painting->nodes.clear();
        painting->revision=layoutRevision;
        painting->known=false;
        painting->width=width; painting->height=height;
    }
    void BattleDrawn(const Node& n,Box clip) {
        if (painting) painting->nodes.push_back({n.id,clip,n.modal,n.Button() || n.kind==YR_UI_CHECKBOX,!n.parent});
    }
    bool BattleInput(int w,int h,int x,int y,int button,bool tactical) {
        auto* shown=painted.Shown();
        mx=x; my=y; overTactical=tactical;
        hovered=target=nullptr;
        blocked=false;
        hitDirty=true;
        if (!shown) return false;
        // Cache geometry and IDs inside its own displayed bank. Candidate
        // painting and Hover() must not replace this completed hit.
        if (!shown->known || shown->x!=x || shown->y!=y || shown->tactical!=tactical) {
            shown->known=true;
            shown->x=x; shown->y=y; shown->tactical=tactical;
            shown->hit=shown->hover=0;
            shown->blocked=false;
            for (auto i=shown->nodes.rbegin();i!=shown->nodes.rend();++i) {
                if (i->clip.Contains(x,y)) {
                    if (!shown->hover) shown->hover=i->id;
                    if (i->target) { shown->hit=i->id; break; }
                    if (i->root && i->modal>=YR_UI_AREA) { shown->blocked=true; break; }
                }
                if (i->root && (i->modal==YR_UI_SCREEN || (tactical && i->modal==YR_UI_TACTICAL))) {
                    shown->blocked=true; break;
                }
            }
        }
        blocked=shown->blocked;
        const bool consumed=shown->hit || shown->blocked;
        const bool current=shown->revision==layoutRevision && shown->width==w && shown->height==h;
        if (current) {
            hitDirty=false;
            if (shown->hover) {
                const auto found=nodes.find(shown->hover);
                if (found!=nodes.end()) hovered=&found->second;
            }
            if (shown->hit) {
                const auto found=nodes.find(shown->hit);
                if (found!=nodes.end()) {
                    target=&found->second;
                    const bool toggle=target->kind==YR_UI_CHECKBOX;
                    if (button && target->enabled && !(toggle && button==2))
                        Fire(*target,toggle?YR_UI_TOGGLE:button==2?YR_UI_RIGHT_CLICK:YR_UI_CLICK);
                }
            }
        }
        return consumed;
    }
    bool BattleShortcut(int w,int h,unsigned vk) {
        const auto* shown=painted.Shown();
        if (!vk || vk>254 || !shown || shown->revision!=layoutRevision || shown->width!=w || shown->height!=h) return false;
        for (auto i=shown->nodes.rbegin();i!=shown->nodes.rend();++i) {
            const auto found=nodes.find(i->id);
            if (found==nodes.end()) continue;
            auto& n=found->second;
            if (n.enabled) for (unsigned e=0;e<4;++e) {
                const auto& b=n.actions[e];
                if (b.call && (b.vk==vk || (!b.vk && e==YR_UI_CLOSE && vk==27))) return Fire(n,e);
            }
            if (i->root && (i->modal==YR_UI_SCREEN || i->modal==YR_UI_TACTICAL)) break;
        }
        return false;
    }
    const Node* Hover() {
        if (dirty) return nullptr;
        Hit();
        return hovered;
    }
    // Only the last completed hit can occlude the battlefield tooltip.
    // A dirty layout must wait for normal input/drawing to resolve it.
    bool BlocksTip(int w,int h,int x,int y,bool tactical) const noexcept {
        return active && !dirty && !hitDirty && width==w && height==h &&
            mx==x && my==y && overTactical==tactical && (target || blocked);
    }
    bool Input(int w,int h,int x,int y,int button,bool tactical) {
        if (Empty()) return false;
        Ensure(w,h);
        if (mx!=x || my!=y || overTactical!=tactical) hitDirty=true;
        mx=x; my=y; overTactical=tactical;
        Hit();
        if (!target) return blocked;
        const bool toggle=target->kind==YR_UI_CHECKBOX;
        if (button && target->enabled && !(toggle && button==2))
            Fire(*target,toggle?YR_UI_TOGGLE:button==2?YR_UI_RIGHT_CLICK:YR_UI_CLICK);
        return true;
    }
    bool Shortcut(int w,int h,unsigned vk) {
        if (Empty() || !vk || vk>254) return false;
        Ensure(w,h);
        for (auto i=visible.rbegin();i!=visible.rend();++i) {
            auto& n=**i;
            if (n.enabled) {
                for (unsigned e=0;e<4;++e) {
                    const auto& b=n.actions[e];
                    if (b.call && (b.vk==vk || (!b.vk && e==YR_UI_CLOSE && vk==27))) return Fire(n,e);
                }
            }
            if (Blocks(n,true)) break;
        }
        return false;
    }
};
} // namespace GameExtensions::Controls
