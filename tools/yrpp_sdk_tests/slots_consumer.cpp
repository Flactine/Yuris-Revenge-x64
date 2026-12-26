// SPDX-License-Identifier: GPL-3.0-or-later
#include <yrpp_catalog.hpp>
#include <cassert>
#include <cstring>
#include <cstddef>

YR_CounterPolicyV1 Provider(uint32_t, bool);
YR_WorldRulesV1 World(unsigned);
static_assert(sizeof(void*) == 8 && sizeof(YR_CounterSlotsV1)==32 && sizeof(YR_SeatPolicyV1)==40);
static_assert(offsetof(YR_ScenarioRulesDataV1,keep_defenses)==128 &&
    offsetof(YR_ScenarioRulesDataV1,fire_sale_delay)==144 &&
    offsetof(YR_ScenarioRulesDataV1,gather_mcv)==148 && sizeof(YR_ScenarioRulesDataV1)==152);

static int Consume(const YR_CounterPolicyV1* p, int used=0) {
    if (!p || p->struct_size < sizeof(*p) || !p->slots) return -1;
    const auto* s = p->slots();
    if (!s || s->struct_size < sizeof(*s) || !s->count || !s->describe) return -1;
    YR_CounterSlotV1 slot{};
    slot.struct_size = sizeof(slot);
    assert(s->count("M",YR_SLOT_SOURCE)==2 && s->count("C",YR_SLOT_SEAT)==1);
    assert(s->describe("M",YR_SLOT_SOURCE,1,nullptr,0,0,&slot) && slot.strength==3);
    assert(!s->describe("M",YR_SLOT_SOURCE,2,nullptr,0,0,&slot));
    assert(s->allows && s->allows("W","S"));
    if (s->struct_size < sizeof(YR_SeatPolicyV1)) return 2;
    auto* seat = reinterpret_cast<const YR_SeatPolicyV1*>(s);
    return seat->select("C","P",0,1,1,0,0,-1,&used,[](void* ctx,uint32_t,const YR_CounterSlotV1* v) {
        return int(*static_cast<int*>(ctx) < v->maximum);
    });
}
int main() {
    auto p = Provider(0,true);
    assert(Consume(&p)==-1);
    p=Provider(31,true);
    assert(Consume(&p)==-1);
    p=Provider(32,false);
    assert(Consume(&p)==-1);
    p=Provider(32,true);
    assert(Consume(&p)==2);
    p=Provider(39,true);
    assert(Consume(&p)==2);
    p=Provider(40,true);
    assert(Consume(&p)==0 && Consume(&p,4)==-1);
    --p.struct_size;
    assert(Consume(&p)==-1);
    ++p.struct_size;
    p.slots=nullptr;
    assert(Consume(&p)==-1 && Consume(nullptr)==-1);

    struct Guard { YR_ScenarioRulesDataV1 data; unsigned char extra[16]; };
    for (unsigned writer : {128u,144u,152u}) for (unsigned n=0;n<=sizeof(Guard);++n) {
        Guard g;
        std::memset(&g,0xa5,sizeof(g));
        assert(World(writer).scenario(nullptr,&g.data,n)==(n>=128));
        const unsigned capacity=n<writer ? n : writer;
        const unsigned fields=capacity<128 ? 0 : (capacity-128)/4;
        if (n>=128) assert(g.data.present==(((1u<<fields)-1)<<8));
        if (fields>0) assert(g.data.keep_defenses==1);
        if (fields>1) assert(g.data.keep_infantry==0);
        if (fields>2) assert(g.data.keep_units==1);
        if (fields>3) assert(g.data.keep_aircraft==0);
        if (fields>4) assert(g.data.fire_sale_delay==87);
        if (fields>5) assert(g.data.gather_mcv==1);
        for (unsigned i=n>=128 ? 128+4*fields : 0;i<sizeof(g);++i)
            assert(reinterpret_cast<const unsigned char*>(&g)[i]==0xa5);
    }
}
