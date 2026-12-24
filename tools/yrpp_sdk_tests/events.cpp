// SPDX-License-Identifier: GPL-3.0-or-later
// Reuse the individual test-provider cases, never the engine dispatcher.
// Compile with the extracted SDK plus copies of the peer fragments only.
#include <yrpp_catalog.hpp>
#include <cassert>
#include <cstring>

static YR_BOperationsV1 operations{};
static const auto* ops=&operations;
struct Stamp {
    int x{},y{},part{},tick{};
    bool set{};
};
static int32_t __cdecl Callback(void* context,const YR_BEventV1* e,YR_BReplyV1* r) {
    if (!e || e->struct_size<sizeof(*e) || !r || r->struct_size<sizeof(*r)) return YR_B_PASS;
#include "yrpp_b3_rig_peer.inc"
#include "yrpp_b3_wreck_peer.inc"
#include "yrpp_b3_slots_peer.inc"
    switch (e->stage) {
#include "yrpp_b3_expiry_peer.inc"
#include "yrpp_b3_death_peer.inc"
#include "yrpp_b3_fire_peer.inc"
#include "yrpp_b3_delivery_peer.inc"
#include "yrpp_b3_special_peer.inc"
#include "yrpp_b3_mount_peer.inc"
#include "yrpp_b3_air_peer.inc"
#include "yrpp_b3_delay_peer.inc"
#include "yrpp_b3_art_peer.inc"
#include "yrpp_b3_pod_peer.inc"
    case YR_B_SMUDGE_STAMP:
        if (context && e->kind==7 && e->position.x>=0 && e->position.y>=0)
            *static_cast<Stamp*>(context)={e->position.x,e->position.y,e->data.scene.frame,e->tick,true};
        return YR_B_PASS;
    default: return YR_B_PASS;
    }
}

static_assert(YR_B_RULE_FRENZY_NAV==20 && YR_B_RULE_ABDUCT_DRIVER==21 &&
              YR_B_RULE_SCATTER_DEFAULT==22);

// The extracted headers must also compile the peer used in the native checks.
struct PeerCase { int selection, blocked; };
static int32_t __cdecl RulePeer(void* context,const YR_BEventV1* e,YR_BReplyV1* r) {
    if (!context || !e || e->struct_size<sizeof(*e) || !r || r->struct_size<sizeof(*r))
        return YR_B_PASS;
    const auto [selection,blocked]=*static_cast<const PeerCase*>(context);
#include "yrpp_b3_final_peer.inc"
    return YR_B_PASS;
}

static void CheckRulePeer() {
    YR_BCallbackV1 call=RulePeer;
    YR_BEventV1 e{sizeof(e)};
    YR_BReplyV1 r{sizeof(r)};
    PeerCase driver{188,3},scatter{414,1};
    e.stage=YR_B_UNIT_RULE;
    e.kind=YR_B_RULE_ABDUCT_DRIVER;
    e.data.unit_rule.high=3;
    assert(call(nullptr,&e,&r)==YR_B_PASS);
    --e.struct_size;
    assert(call(&driver,&e,&r)==YR_B_PASS);
    ++e.struct_size;
    assert(call(&driver,&e,&r)==YR_B_SET && r.value==3);
    assert(call(&scatter,&e,&r)==YR_B_PASS);
    e.kind=YR_B_RULE_SCATTER_DEFAULT;
    e.data.unit_rule.high=1;
    r={sizeof(r)};
    assert(call(&scatter,&e,&r)==YR_B_SET && r.value==1);
    e.data.unit_rule.a=-1;
    assert(call(&scatter,&e,&r)==YR_B_PASS);

    auto trajectory=[&](uint32_t stage) {
        PeerCase peer{44045,2};
        e={sizeof(e)};
        e.stage=stage;
        e.position.x=4;
        r={sizeof(r)};
        assert(call(&peer,&e,&r)==YR_B_STOP && r.value==YR_B_REQUEST_ROLLS &&
               r.count==2 && !r.selection);
        const double samples[]={0.25,0.75};
        e.current=YR_B_ROLLS_READY;
        e.data.rolls={{},1,samples};
        r={sizeof(r)};
        assert(call(&peer,&e,&r)==YR_B_PASS);
        e.data.rolls.count=2;
        assert(call(&peer,&e,&r)==YR_B_STOP && r.value==YR_B_MANAGED &&
               r.dx==23 && r.vx==samples[0] && r.vy==samples[1]);
        e.data.rolls.samples=nullptr;
        assert(call(&peer,&e,&r)==YR_B_PASS);
    };
    trajectory(YR_B_INITIAL);
    trajectory(YR_B_PATH);
}

int main() {
    CheckRulePeer();
    operations.struct_size=sizeof(operations);
    operations.asset=[](uint64_t,int32_t,const char*,int32_t) { return 17; };
    YR_BCallbackV1 call=Callback;
    YR_BEventV1 e{};
    YR_BReplyV1 r{};
    Stamp stamp{};
    auto& s=e.data.scene;
    auto ask=[&](unsigned stage,int kind,const char* name) {
        e.stage=stage;
        e.kind=kind;
        s.type_name=name;
        r={sizeof(r)};
        return call(&stamp,&e,&r);
    };
    assert(ask(YR_B_MUZZLE,1,"B_B3_FIRE")==YR_B_PASS);
    e.struct_size=sizeof(e);
    --r.struct_size;
    assert(call(&stamp,&e,&r)==YR_B_PASS);
    assert(ask(YR_B_MUZZLE,1,"B_B3_FIRE")==YR_B_SET && r.value==35);
    assert(ask(YR_B_MUZZLE,3,"B_B3_FIRE")==YR_B_SET && r.value>32767);
    assert(ask(YR_B_EXPIRY_FX,0,"B_BURN")==YR_B_PASS);
    e.target.registration=1;
    assert(ask(YR_B_EXPIRY_FX,0,"B_BURN")==YR_B_SET && r.value==3);
    s.flags=2;
    assert(ask(YR_B_EXPIRY_FX,0,"B_BURN")==YR_B_SET && r.value>64);
    assert(ask(YR_B_DEATH_ART,3,"B_B3_DEATH")==YR_B_SET && r.value==2);
    assert(ask(YR_B_DEATH_ART,4,"B_B3_DEATH")==YR_B_SET && r.value==1);
    assert(ask(YR_B_DEATH_ART,5,"B_B3_DEATH")==YR_B_PASS);
    assert(ask(YR_B_DEPLOY_ART,2,"B_B3_DEATH")==YR_B_SET && r.value==2);
    assert(ask(YR_B_DEPLOY_ART,2,"OTHER")==YR_B_PASS);
    e.position={17,21,0};
    assert(ask(YR_B_DELIVERY,1,"B_ROOT")==YR_B_SET && r.value==(1<<YR_TECHNO_UNIT));
    assert(ask(YR_B_DELIVERY,2,"B_B3_FROM")==YR_B_PASS);
    s.flags=6;
    assert(ask(YR_B_DELIVERY,2,"B_B3_FROM")==YR_B_SET && r.value==17);
    e.actor.registration=7;
    e.actor.generation=3;
    assert(ask(YR_B_DELIVERY,11,"B_B3_HULK")==YR_B_PASS);
    ++e.actor.generation;
    assert(ask(YR_B_DELIVERY,12,"B_B3_HULK")==YR_B_PASS);
    --e.actor.generation;
    assert(ask(YR_B_DELIVERY,12,"B_B3_HULK")==YR_B_SET && r.value==YR_TECHNO_UNIT);
    assert(ask(YR_B_DELIVERY,12,"B_B3_HULK")==YR_B_PASS);
    s.frame=2;
    assert(ask(YR_B_SPECIAL_RULE,21,"B_B3_SLOTS")==YR_B_SET && !r.value);
    assert(ask(YR_B_SPECIAL_RULE,7,"B_B3_RULE")==YR_B_SET && r.value>1);
    assert(ask(YR_B_SPECIAL_RULE,5,"B_B3_RULE")==YR_B_SET && !r.value);
    assert(ask(YR_B_ROTATION,17,"B_B3_RIG")==YR_B_SET && r.value==32768);
    assert(ask(YR_B_ROTATION,18,"B_B3_RIG")==YR_B_SET && r.value>65535);
    assert(ask(YR_B_MOUNT_DRAW,10,"B_B3_RIG")==YR_B_SET && r.value==514);
    s.frame=4;
    assert(ask(YR_B_MOUNT_DRAW,10,"B_B3_RIG")==YR_B_SET && (r.value&255)*(1+(r.value>>8))>256);
    assert(ask(YR_B_ATTACHED_ART,1,"B_UNIT")==YR_B_SET && r.value==INT32_MAX);
    assert(ask(YR_B_ATTACHED_ART,2,"B_UNIT")==YR_B_SET && r.value==-1);
    e.original=777;
    assert(ask(YR_B_AIR_DRAW,2,"B_UNIT")==YR_B_SET && r.value==123);
    e.original=222;
    assert(ask(YR_B_AIR_DRAW,2,"B_UNIT")==YR_B_SET && r.value<0);
    assert(ask(YR_B_DISTANCE,1,"B_B3_FIRE")==YR_B_SET && r.value<0);
    assert(ask(YR_B_DISTANCE,2,"B_B3_FIRE")==YR_B_SET && r.value==286);
    assert(ask(YR_B_AREA_POINT,3,"B_B3_FIRE")==YR_B_SET && r.value==(17|(21<<15)));
    assert(ask(YR_B_AREA_POINT,3,"OTHER")==YR_B_PASS);
    assert(ask(YR_B_POD_RULE,1,"B_B3_POD")==YR_B_SET && r.value==1000000);
    assert(ask(YR_B_POD_RULE,3,"B_B3_POD")==YR_B_SET && r.value<1);
    e.instance=42;
    assert(ask(YR_B_PRE_FIRE,8,"B_B3_START")==YR_B_PASS);
    ++s.layer;
    assert(ask(YR_B_PRE_FIRE,9,nullptr)==YR_B_SET && !r.value);
    --s.layer;
    assert(ask(YR_B_PRE_FIRE,9,nullptr)==YR_B_SET && r.value==1);
    assert(ask(YR_B_PRE_FIRE,9,nullptr)==YR_B_PASS);
    e.tick=70;
    assert(ask(YR_B_SMUDGE_STAMP,7,"B_B3_STAMP")==YR_B_PASS && stamp.set && stamp.tick==70);
    e.tick=90;
    assert(ask(YR_B_SMUDGE_STAMP,7,"B_B3_STAMP")==YR_B_PASS && stamp.tick==90);
    stamp={};
    assert(ask(YR_B_SMUDGE_STAMP,6,"B_B3_STAMP")==YR_B_PASS && !stamp.set);
    assert(ask(YR_B_ART_LOCAL,7,"B_B3_STAMP")==YR_B_SET && r.value==4 && !stamp.set);
    assert(ask(YR_B_ART_LOCAL,1,"B_B3_PALETTE")==YR_B_SET && r.count==65535);
    assert(ask(YR_B_ART_LOCAL,2,"B_B3_PALETTE")==YR_B_SET && r.count==YR_B_PALETTE_FILE &&
           !std::strcmp(r.palette_file,"../bad.pal"));
    assert(ask(YR_B_ART_LOCAL,7,"OTHER")==YR_B_PASS);
}
