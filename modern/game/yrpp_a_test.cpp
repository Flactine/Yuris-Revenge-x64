// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/yrpp_a_modules.h"
#include "extensions/choice_command.h"
#include "extensions/yrpp_ini.hpp"
#include "brief_format.h"
#include <cstdio>
#include <cstdlib>

using namespace GameExtensions::Modules;
static unsigned checks;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("failed %d: %s\n",__LINE__,#x); std::exit(1); } } while(0)
static int32_t __cdecl Bind(YR_SavedActorV1,YR_TechnoRefV1*) { return 0; }
static int32_t __cdecl Read(void*,uint32_t source,const char* section,const char* key,char* buf,uint32_t) {
    if (!std::strcmp(section,"JumpjetControls")) {
        if (std::strcmp(key,"Crash")) return 0;
        *buf=source==YR_INI_RULES?'4':'7';
        return 1;
    }
    if (!std::strcmp(section,"Aircraft")) {
        if (std::strcmp(key,"JumpjetCrash")) return 0;
        *buf=source==YR_INI_RULES?'9':'?';
        return 1;
    }
    char value=*section=='G' ? (source==YR_INI_RULES?'1':'2') : (source==YR_INI_RULES?'3':'!');
    buf[0]=value;
    return 1;
}
int main() {
    int brief=41;
    auto fallback=[](bool money,int32_t& out){ out=money?90:70; return true; };
    YR_BriefVariablesV1 external{sizeof(external),[](const uint16_t*,int32_t* out) {
        *out=-11;
        return int32_t(1);
    }};
    using YR::Text::ReadBriefVariable;
    CHECK(ReadBriefVariable(&external,YR_BRIEF_NATIVE_FRAME,brief,fallback) && brief==-11);
    --external.struct_size;
    CHECK(ReadBriefVariable(&external,YR_BRIEF_NATIVE_FRAME,brief,fallback) && brief==70);
    ++external.struct_size;
    external.read=nullptr;
    CHECK(ReadBriefVariable(&external,YR_BRIEF_NATIVE_CREDITS,brief,fallback) && brief==90);
    external.read=[](const uint16_t*,int32_t* out){ *out=1; return int32_t(0); };
    CHECK(!ReadBriefVariable(&external,L"absent",brief,fallback) && brief==90);
    CHECK(!ReadBriefVariable(nullptr,L"unloaded",brief,fallback) && brief==90);
    Hub h;
    int32_t local=7;
    YR_SimModuleV1 a{sizeof(a),2,11,19,1,1,&local};
    a.dispatch=[](void*,uint64_t,const YR_SimNoticeV1*) {};
    a.save=[](void* ctx,uint8_t* dst,uint32_t){ *dst=uint8_t(*static_cast<int*>(ctx));return 1; };
    a.validate=[](void*,const uint8_t* src,uint32_t){return int(*src<10);};
    a.restore=[](void* ctx,const uint8_t* src,uint32_t,YR_RebindActorV1){
        *static_cast<int*>(ctx)=*src;
        return int(*src!=9);
    };
    a.clear=[](void* ctx){ *static_cast<int*>(ctx)=0; };
    CHECK(!h.Subscribe(&a));
    h.connecting=true;
    --a.struct_size;
    CHECK(!h.Subscribe(&a));
    ++a.struct_size;
    CHECK(h.Subscribe(&a));
    CHECK(!h.Subscribe(&a));
    h.subscribed=false;
    CHECK(!h.Subscribe(&a));
    a.key=3; a.state_size=0; a.clear=nullptr;
    CHECK(h.Subscribe(&a));
    h.connecting=false;
    h.enabled=true;
    int calls=0;
    h.Tick(1,[&](const auto& api,const auto& n){
        CHECK(api.key==(calls++ ? 11u:3u) && !n.event);
        h.Tick(2,[](auto&,const auto&){CHECK(false);});
        int32_t value=int32_t(api.key);
        CHECK(h.Variable(YR_DYNAMIC_WRITE,-3,&value)==YR_SIM_REJECTED);
        CHECK(h.Variable(YR_DYNAMIC_DEFINE,-3,&value)==1);
        CHECK(h.Variable(YR_DYNAMIC_DEFINE,-3,&value)==YR_SIM_REJECTED);
        CHECK(h.Queue(2,nullptr,0)==YR_SIM_BAD_ARGUMENT);
        CHECK(h.Queue(1,nullptr,1)==YR_SIM_BAD_ARGUMENT);
        int32_t localValue=17,globalValue=-7,missing=123;
        CHECK(h.Access(2,YR_DYNAMIC_PUT,1,&localValue)==YR_SIM_BAD_ARGUMENT);
        CHECK(h.Access(0,YR_DYNAMIC_READ,99,&missing)==YR_SIM_REJECTED && missing==123);
        CHECK(h.Access(1,YR_DYNAMIC_WRITE,99,&missing)==YR_SIM_REJECTED);
        CHECK(h.Access(1,YR_DYNAMIC_GET_OR_ZERO,INT32_MAX,&missing)==YR_SIM_REJECTED && !missing);
        CHECK(h.Access(0,YR_DYNAMIC_PUT,INT32_MIN,&localValue)==1);
        CHECK(h.Access(1,YR_DYNAMIC_PUT,INT32_MIN,&globalValue)==1);
        CHECK(h.Access(1,YR_DYNAMIC_DEFINE,INT32_MIN,&globalValue)==YR_SIM_REJECTED);
        uint8_t byte=0;
        CHECK(h.Queue(1,&byte,65)==YR_SIM_BAD_ARGUMENT);
        for (;byte<64;++byte) CHECK(h.Queue(1,&byte,1)==YR_SIM_QUEUED);
        CHECK(h.Queue(1,nullptr,0)==YR_SIM_QUEUE_FULL);
    });
    CHECK(calls==2);
    h.Tick(1,[](auto&,const auto&){CHECK(false);});
    Bytes bytes;
    CHECK(h.Capture(bytes) && h.Decode(bytes,true) && !h.Decode(bytes,false));
    CHECK(!h.Decode({},true));
    for (size_t n=0;n<bytes.size();++n) CHECK(!h.Decode(Bytes(bytes.begin(),bytes.begin()+n),true));
    for (int pos:{0,4,12,24,36,44,180,184,188,196,204,208,212,216}) {
        auto other=bytes;
        other[pos]^=1;
        CHECK(!h.Decode(other,true));
    }
    CHECK(local==7);
    h.Clear();
    CHECK(!local && h.Restore(bytes,true,Bind) && local==7);
    h.enabled=true;
    h.Tick(1,[](auto&,const auto&){CHECK(false);});
    unsigned count=0;
    h.Tick(2,[&](const auto& api,const auto& n){
        int32_t v=0;
        CHECK(h.Variable(YR_DYNAMIC_READ,-3,&v)==1 && v==int(api.key));
        CHECK(h.Access(0,YR_DYNAMIC_READ,INT32_MIN,&v)==1 && v==17);
        CHECK(h.Access(1,YR_DYNAMIC_READ,INT32_MIN,&v)==1 && v==-7);
        if (n.event) {
            CHECK(n.size==1 && *n.data==count%64);
            ++count;
            CHECK(h.Queue(1,nullptr,0)==YR_SIM_QUEUED);
        }
    });
    CHECK(count==128);
    bytes.back()=9;
    CHECK(h.Decode(bytes,true) && !h.Restore(bytes,true,Bind));
    CHECK(!local && !h.enabled && h.slots.begin()->second.live.queue.empty() && h.shared[0].empty() && h.shared[1].empty());
    bytes.back()=10;
    CHECK(!h.Decode(bytes,true));
    Hub left,right;
    for (auto* peer:{&left,&right}) {
        peer->connecting=true;
        for (int k:{1,2}) {
            a.key=peer==&left?k:3-k;
            peer->subscribed=false;
            CHECK(peer->Subscribe(&a));
            YR_SyncOptionsV1 opt{sizeof(opt),1,a.key,71};
            CHECK(!peer->Fingerprint(5));
            --opt.struct_size;
            CHECK(!peer->Enable(&opt));
            ++opt.struct_size;
            ++opt.provider;
            CHECK(!peer->Enable(&opt));
            --opt.provider;
            CHECK(peer->Enable(&opt) && !peer->Enable(&opt));
        }
        peer->connecting=false;
        peer->enabled=true;
        peer->manifest=peer->Fingerprint(5);
    }
    CHECK(left.manifest && left.manifest==right.manifest && right.Fingerprint(4)!=left.manifest);
    right.slots.at(2).sync.configuration++;
    CHECK(right.Fingerprint(5)!=left.manifest);
    right.slots.at(2).sync.configuration--;
    {
        using namespace GameExtensions::ChoiceCommand;
        Hub panel;
        panel.connecting=true;
        a.key=27;
        CHECK(panel.Subscribe(&a));
        YR_SyncOptionsV1 options{sizeof(options),1,a.key,71};
        CHECK(panel.Enable(&options));
        panel.connecting=false;
        panel.enabled=true;
        panel.manifest=panel.Fingerprint(5);
        GameExtensions::ModuleProtocol::Wire order{a.key,panel.manifest,1,1,0,4};
        char id[60]{};
        std::memset(id,'Q',59);
        CHECK(!Encode(order.bytes,0,0,id));
        id[58]=0;
        CHECK(!Encode(order.bytes,4096,0,id) && !Encode(order.bytes,0,-1,id));
        order.size=Encode(order.bytes,4095,3,id);
        CHECK(order.size==64 && panel.Accept(order,1,3,false) && panel.Accept(order,1,3,true));
        CHECK(!panel.Accept(order,1,3,true));
        unsigned picks=0;
        panel.Tick(4,[&](const auto&,const auto& n) {
            if (!n.event) return;
            Selection item;
            CHECK(!item.read(n.data,6) && !item.read(n.data,65));
            CHECK(item.read(n.data,n.size) && item.index==4095 && item.matches(id,3));
            CHECK(!item.matches(id,4) && !item.matches("stale",3));
            ++picks;
        });
        CHECK(picks==1);
    }
    GameExtensions::ModuleProtocol::Wire w{2,left.manifest,1,1,1,4,{17}};
    CHECK(!left.Accept(w,-1,3,true) && !left.Accept(w,32,3,true));
    w.bytes[63]=1;
    CHECK(!left.Accept(w,1,3,true));
    w.bytes[63]=0;
    ++w.manifest;
    CHECK(!left.Accept(w,1,3,true));
    --w.manifest;
    w.size=65;
    CHECK(!left.Accept(w,1,3,true));
    w.size=1;
    w.kind=1;
    CHECK(!left.Accept(w,1,3,false));
    w.actor=-1;
    CHECK(!left.Accept(w,1,3,true));
    w.actor=42;
    w.kind=4;
    CHECK(!left.Accept(w,1,3,false));
    w.kind=1;
    CHECK(left.Accept(w,1,3,false) && left.Accept(w,1,3,true) && !left.Accept(w,1,3,true));
    CHECK(left.claims.Replace(1,{1,2,3,4,{0,1,2}}));
    CHECK(!left.claims.Replace(2,{2,2,3,4,{2,5}}) && !left.claims.At(5));
    CHECK(!left.claims.Replace(1,{2,2,3,4,{5}}) && left.claims.At(2)==1);
    CHECK(!left.claims.Replace(1,{1,2,3,4,{3,3}}));
    constexpr int edge=ClaimCells::Pitch-1;
    constexpr auto top=ClaimCells::Encode({edge,edge,1});
    static_assert(top+1==ClaimCells::Limit);
    static_assert(ClaimCells::Decode(top).x==edge && ClaimCells::Decode(top).y==edge &&
        ClaimCells::Decode(top).layer==1);
    static_assert(ClaimCells::Encode({512,0,0})!=ClaimCells::Encode({0,1,0}));
    CHECK(left.claims.Replace(1,{1,2,3,4,{2,4,top}}) && !left.claims.At(1));
    Dock lane{1,7,0,8,3,3,1,2};
    CHECK(left.claims.Docking(lane,false) && !left.claims.Docking(lane,false));
    auto otherLane=lane;
    otherLane.client=10;
    CHECK(!left.claims.Docking(otherLane,false) && !left.claims.Docking(otherLane,true));
    ++otherLane.slot;
    CHECK(left.claims.Docking(otherLane,false));
    lane.slot=1;
    CHECK(!left.claims.Docking(lane,false) && left.claims.Holder(7,0)==8);
    lane.slot=3;
    CHECK(left.claims.Docking(lane,false) && !left.claims.Holder(7,0));
    CHECK(left.Capture(bytes) && right.Decode(bytes,true) && right.Restore(bytes,true,Bind));
    CHECK(right.claims.At(top)==1 && right.claims.At(4)==1 && right.claims.At(2)==1 && !right.claims.At(0));
    CHECK(left.SyncWord()==right.SyncWord() && right.claims.Holder(7,3)==8);
    const auto beforeCells=right.claims.digest;
    CHECK(right.claims.Replace(8,{1,2,3,4,{262144,262145}}));
    right.claims.ReleaseCells(right.claims.At(262145));
    CHECK(right.claims.Holder(7,3)==8 && !right.claims.At(262144) && right.claims.digest==beforeCells);
    CHECK(right.claims.Replace(7,{1,2,3,4,{262144}}));
    right.claims.ReleaseCells(7);
    CHECK(right.claims.Holder(7,1)==10 && right.claims.Holder(7,3)==8 && right.claims.digest==beforeCells);
    right.claims.Forget(8);
    CHECK(!right.claims.Holder(7,3) && right.claims.Holder(7,1)==10);
    right.claims.Forget(7);
    CHECK(right.claims.docks.empty() && right.claims.clients.empty());
    right.claims.Forget(1);
    CHECK(right.claims.Empty() && !right.claims.digest);
    CHECK(!right.Accept(w,1,4,true));
    int deliveries=0;
    right.Tick(4,[&](const auto& api,const auto& n) {
        CHECK(n.struct_size==sizeof(YR_SyncNoticeV1));
        auto& ext=reinterpret_cast<const YR_SyncNoticeV1&>(n);
        if (n.event) {
            CHECK(api.key==2 && n.size==1 && n.data[0]==17);
            CHECK(ext.accepted_frame==3 && ext.source_slot==1 && ext.source_id==4 && ext.sequence==1);
            CHECK(ext.selected.id==42 && ext.selected.kind==1 && ext.selected.registration==900);
            ++deliveries;
        }
    },[](const Event& ev,YR_TechnoRefV1& dst) noexcept {
        dst={3,900,ev.selected.id,ev.selected.kind};
        return true;
    });
    w.actor=w.kind=0;
    CHECK(deliveries==1 && !right.wires);
    right.current=&right.slots.at(2);
    for (unsigned i=0;i<YR_MODULE_QUEUE;++i) CHECK(right.Queue(1,nullptr,0)==YR_SIM_QUEUED);
    CHECK(right.Queue(1,nullptr,0)==YR_SIM_QUEUE_FULL);
    right.current=nullptr;
    for (uint32_t i=0;i<WireLimit;++i) {
        ++w.sequence;
        if (i==WireLimit-2) {
            CHECK(right.Accept(w,1,5,false,1));
            CHECK(!right.Accept(w,1,5,false,2));
            CHECK(!right.Accept(w,1,5,false,UINT32_MAX));
            CHECK(right.wires==i && right.received[1]==w.sequence-1);
        }
        CHECK(right.Accept(w,1,5,true));
    }
    ++w.sequence;
    CHECK(!right.Accept(w,1,5,false) && !right.Accept(w,1,5,true));
    CHECK(right.Capture(bytes) && left.Decode(bytes,true) && left.Restore(bytes,true,Bind));
    CHECK(left.wires==WireLimit && left.received[1]==w.sequence-1);
    deliveries=0;
    left.Tick(6,[&](const auto&,const auto& n) {
        if (!n.event) return;
        auto& item=reinterpret_cast<const YR_SyncNoticeV1&>(n);
        if (deliveries<YR_MODULE_QUEUE) CHECK(item.source_slot==-1);
        else CHECK(item.sequence==deliveries-YR_MODULE_QUEUE+2);
        ++deliveries;
    });
    CHECK(deliveries==YR_MODULE_QUEUE+WireLimit && !left.wires);
    CHECK(left.Accept(w,1,6,true));
    left.Clear();
    CHECK(!left.wires);
    right.Clear();
    CHECK(!right.received[1] && !right.Accept(w,1,5,true));
    std::array<double,3> rates{};
    uint32_t countRates{};
    CHECK(YRpp::Ini::List("12.25, 0.5",rates,countRates,YRpp::Ini::Decimal) &&
        countRates==2 && rates[0]==12.25 && rates[1]==0.5);
    CHECK(!YRpp::Ini::List("1,nan",rates,countRates,YRpp::Ini::Decimal) && countRates==2 && rates[0]==12.25);
    CHECK(!YRpp::Ini::List("1,2,3,4",rates,countRates,YRpp::Ini::Decimal));
    CHECK(!YRpp::Ini::List("1,",rates,countRates,YRpp::Ini::Decimal));
    YR_SidebarConfigV2 cfg{nullptr,nullptr,Read};
    int32_t value=0;
    auto layers=YRpp::Ini::TypeLayers(cfg,"General","Type","Key",[&](auto text){
        return YRpp::Ini::Integer(text,value);
    });
    CHECK(layers.global==YRpp::Ini::Result::Applied && layers.type==layers.global && value==3);
    auto parse=[&](auto text){ return YRpp::Ini::Integer(text,value); };
    layers=YRpp::Ini::TypeLayers(cfg,"JumpjetControls","Aircraft","Crash","JumpjetCrash",parse);
    CHECK(layers.global==YRpp::Ini::Result::Applied && layers.type==layers.global && value==9);
    layers=YRpp::Ini::TypeLayers(cfg,"JumpjetControls","Aircraft","Crash","Other",parse);
    CHECK(layers.global==YRpp::Ini::Result::Applied && layers.type==YRpp::Ini::Result::Missing && value==7);
    layers=YRpp::Ini::TypeLayers(cfg,"JumpjetControls","Aircraft","Crash",nullptr,parse);
    CHECK(layers.global==YRpp::Ini::Result::Invalid && layers.type==layers.global && value==7);
    std::printf("PASS %u module checks\n",checks);
}
