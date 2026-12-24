// SPDX-License-Identifier: GPL-3.0-or-later
void CheckPortSDK() {
    using namespace YRpp;
    struct Layers {
        const char* rules;
        const char* map;
        int reads{};
        static int32_t __cdecl Read(void* context,uint32_t source,const char*,const char*,char* out,uint32_t bytes) {
            auto& self=*static_cast<Layers*>(context);
            ++self.reads;
            const auto* text=source==YR_INI_RULES ? self.rules : self.map;
            if (!text) return 0;
            const auto size=std::strlen(text);
            const auto n=size<bytes ? size : bytes-1;
            std::memcpy(out,text,n);
            out[n]=0;
            return int32_t(n);
        }
    } layers{"$2A","bad"};
    YR_SidebarConfigV2 cfg{nullptr,&layers,Layers::Read,nullptr};
    int32_t number=11;
    const auto load=[&](uint32_t last=YR_INI_MAP) {
        return Ini::Read(cfg,"Unit","Ammo",YR_INI_RULES,last,
            [&](auto token){ return Ini::Integer(token,number); });
    };
    Verify(load()==Ini::Result::Applied && number==42 && layers.reads==2,
        "S10 bad map override preserves valid rules");
    layers={nullptr," -80000000H "};
    Verify(load()==Ini::Result::Applied && number==INT32_MIN &&
        !Ini::Integer("-2147483649",number) && !Ini::Integer("+2147483648",number) &&
        !Ini::Integer("$",number) && !Ini::Integer("4.5",number) && number==INT32_MIN,
        "S10 signed and hex extremes, no output on failure");
    layers={nullptr,nullptr};
    Verify(load(YR_INI_RULES)==Ini::Result::Missing && layers.reads==1 && number==INT32_MIN,
        "S10 missing key distinct from zero and no duplicate lookup");
    layers={"9","0"};
    Verify(load()==Ini::Result::Applied && number==0,"S10 explicit zero override");
    layers={nullptr,"1234567"};
    Verify(Ini::Read<8>(cfg,"u","k",2,3,[](auto){return true;})==Ini::Result::Invalid,
        "S10 potentially truncated buffer rejected");
    uint32_t flag=0;
    layers={"yellow","on"};
    Verify(Ini::RulesFlag(cfg,"u","k",false) && !Ini::Boolean("yellow",flag) &&
        Ini::Boolean(" ON ",flag) && flag && !Ini::Boolean("none",flag) && flag,
        "S10 strict words and untrimmed first-byte booleans remain distinct");
    layers={"true","nope"};
    Verify(!Ini::RulesFlag(cfg,"u","k",true) && !Ini::Boolean("nope",flag) && flag,
        "S10 first letter map override, invalid full word");
    std::array<int32_t,3> values{};
    Verify(Ini::Integers("1, $a, -Fh",values) && values==std::array<int32_t,3>{1,10,-15} &&
        !Ini::Integers("0,,3",values) && !Ini::Integers("0,1",values) &&
        !Ini::Integers("0,1,2,",values) && values==std::array<int32_t,3>{1,10,-15},
        "S10 fixed order list commits only a complete value");
    for (int cap=-1; cap<=8; ++cap) for (int n=-1; n<=9; ++n) {
        const AmmoView ammo{n,cap};
        Verify(ammo.NeedsReload()==!(cap<=0 || n>=cap) && ammo.Empty()==(cap>0 && n<=0),
            "S11/S15 wait-for-ammo and aircraft predicates");
    }
    struct Data { std::vector<int> rows; };
    std::unique_ptr<Data> storage;
    ExtensionSlot slot(storage);
    Verify(!slot.Find() && &slot.Ensure()==&slot.Ensure() &&
        !slot.Restore([](Data&){return true;}),"S12 one owner, one slot, no replacement");
    slot.Clear();
    const auto restore=[&](bool fail) {
        return slot.Restore([&](Data& data){
            return LoadRecords(data.rows,3,3,[&](auto& rows){
                rows.push_back(int(rows.size())+1);
                return !fail || rows.size()!=2;
            });
        });
    };
    Verify(!restore(true) && !slot.Find() && restore(false) && slot.Find()->rows==std::vector<int>{1,2,3},
        "S12 rollback before publication and successful retry");
    int count=0;
    Verify(!SaveRecords(slot.Find()->rows,2,[&](int){++count;return true;}) && !count &&
        !SaveRecords(slot.Find()->rows,3,[&](int){return ++count!=2;}) && count==2,
        "S12 excessive count or short write stops serialization");
    std::map<int,int64_t> clocks;
    Verify(!LoadRecords(clocks,2,2,[](auto& staged){staged.emplace(1,55);return true;}) &&
        clocks.empty() && !LoadRecords(clocks,3,2,[](auto&){return true;}) &&
        LoadRecords(clocks,1,2,[](auto& staged){return staged.emplace(4,77).second;}) &&
        clocks.at(4)==77,"S12 duplicate clock keys rejected without partial publication");
    slot.Clear();
    Verify(!slot.Find(),"S12 clear drops local extension");
    struct Ops {
        int calls=0;
        void* context=this;
        int (*next)(void*,int,int*)=[](void*,int restart,int* value){*value=7;return restart;};
        void (*issue)(void*,int)=[](void* ctx,int){++static_cast<Ops*>(ctx)->calls;};
    } ops;
    int m=0;
    MemberOrders<Ops,int> cursor(ops);
    Verify(!cursor.Issue(0) && cursor.Next(true,m) && m==7 && cursor.Issue(1) &&
        !cursor.Issue(1) && !cursor.Next(false,m) && !m && !cursor.Issue(1) &&
        cursor.Next(true,m) && cursor.Issue(2) && ops.calls==2,
        "S13 decision at most once per current member, independent second pass");
    int64_t next=888;
    Verify(!ShotReceipt{0,5,10,20,true}.NextReady(next) && next==888 &&
        ShotReceipt{1,5,10,20,true}.NextReady(next) && next==20 &&
        ShotReceipt{1,55,10,20,false}.NextReady(next) && next==20 &&
        ShotReceipt{1,INT32_MAX,10,20,true}.NextReady(next) && next==int64_t(INT32_MAX)+10,
        "S13 dry fire, burst deadline, bypass and widened ROF");
    YR_CounterEventV1 event{};
    event.struct_size=sizeof(event);
    event.amount=5.25;
    for (uint32_t kind=0; kind<=YR_CT_REBATE; ++kind) {
        event.event=kind;
        CounterEvent view(event);
        const auto key=kind==YR_CT_CAN_FIRE ? uint32_t(YR_CT_SHOT) :
            kind==YR_CT_SUPER_CHECK ? uint32_t(YR_CT_SUPER) : kind;
        Verify(view.RuleKind()==key && view.Preflight()==(kind==YR_CT_CAN_FIRE || kind==YR_CT_SUPER_CHECK) &&
            view.ChargesResources()==(key==YR_CT_SHOT || key==YR_CT_SUPER) &&
            view.CombatQuantity()==(kind==YR_CT_DAMAGE || kind==YR_CT_HEAL ? event.amount : 0.),
            "S13/S15 preflight, resource kind and combat quantity match native policy");
    }
    int requests=0;
    event.context=&requests;
    event.sample=[](void*,uint32_t,uint32_t,const char*,int32_t slot,double* result) {
        *result=17.;
        return int32_t(slot==1);
    };
    event.reply=[](void* p,int32_t,int32_t,int32_t,int32_t,const char*) {
        return int32_t(++*static_cast<int*>(p)>1);
    };
    double sampled=-5.;
    event.event=YR_CT_CAN_FIRE;
    {
        CounterEvent view(event);
        Verify(!view.Sample(0,0,"",0,sampled) && sampled==-5. &&
            view.Sample(0,0,"",1,sampled)==1 && sampled==17. &&
            view.Reply(1,0,0,1,"")==-1 && requests==0,"S13 preflight may read but cannot enqueue");
    }
    event.event=YR_CT_RECOVER;
    event.struct_size=offsetof(YR_CounterEventV1,reply);
    Verify(!CounterEvent(event).Sample(0,0,"",1,sampled) &&
        CounterEvent(event).Reply(1,0,0,1,"")==-1 && !requests,"S13 truncated optional callbacks");
    event.struct_size=sizeof(event);
    CounterEvent recover(event);
    Verify(!recover.Reply(1,0,0,1,"") && recover.Reply(1,0,0,1,"")==1 &&
        !recover.Reply(1,0,0,1,"") && requests==2,"S13 busy retry and duplicate suppression");
}
